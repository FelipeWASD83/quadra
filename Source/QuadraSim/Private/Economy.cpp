#include "Economy.h"
#include "Wards.h"
#include "Education.h"
#include "Condo.h"
#include "BuildingSet.h"
#include "RoadGraph.h"
#include "ZoneGrid.h"
#include "QuadraSimLog.h"
#include "Math/RandomStream.h"
#include "Serialization/Archive.h"

namespace
{
	EZoneRole RoleOf(const FCityData& Data, int32 Zone)
	{
		return Data.Zones.Types.IsValidIndex(Zone) ? Data.Zones.Types[Zone].Role : EZoneRole::Housing;
	}

	int32 CapacityOf(const FBuildingType& Type, const FEconomyConfig& Economy)
	{
		return FMath::FloorToInt32(Type.Households * Economy.PeoplePerHousehold);
	}
}

void FEconomy::Reset(const FCityData& Data, const FDateTime& Today)
{
	Taxes.Init(Data.Economy.DefaultTax, Data.Zones.Types.Num());
	Loans.Reset();
	Demand.Init(0.0, Data.Zones.Types.Num());
	GrowthCarry.Init(0.0, Data.Zones.Types.Num());
	// Antes do primeiro dia, cada classe quer o que a cidade vazia quer.
	for (double& Value : ClassDemand)
	{
		Value = Data.Economy.DemandBase[0];
	}
	Stats = FCityStats();
	LastMonth = FMonthReport();
	LastMonth.TaxIncome.Init(0, Data.Zones.Types.Num());
	Projection = LastMonth;
	MonthsInRed = 0;
	bBankrupt = false;
	CommuteEfficiency = 1.0;
	ShoppingEfficiency = 1.0;
	CurrentMonth = Today.GetMonth();
	CurrentYear = Today.GetYear();
}

void FEconomy::OnDataChanged(const FCityData& Data)
{
	const int32 Zones = Data.Zones.Types.Num();
	const int32 OldCount = Taxes.Num();
	Taxes.SetNum(Zones);
	for (int32 i = 0; i < Zones; ++i)
	{
		Taxes[i] = i < OldCount ? FMath::Clamp(Taxes[i], Data.Economy.MinTax, Data.Economy.MaxTax) : Data.Economy.DefaultTax;
	}
	Demand.SetNumZeroed(Zones);
	GrowthCarry.SetNumZeroed(Zones);
}

int64 FEconomy::LoanPaymentOf(int64 Amount, double MonthlyRate, int32 Months)
{
	if (Months <= 0)
	{
		return Amount;
	}
	if (MonthlyRate <= 0.0)
	{
		return FMath::CeilToInt64(static_cast<double>(Amount) / Months);
	}
	const double Factor = FMath::Pow(1.0 + MonthlyRate, Months);
	return FMath::CeilToInt64(Amount * MonthlyRate * Factor / (Factor - 1.0));
}

void FEconomy::TakeLoan(const FEconomyConfig::FLoanOption& Option)
{
	FLoan Loan;
	Loan.Remaining = static_cast<double>(Option.Amount);
	Loan.MonthlyRate = Option.MonthlyRate;
	Loan.MonthsLeft = Option.Months;
	Loan.Payment = LoanPaymentOf(Option.Amount, Option.MonthlyRate, Option.Months);
	Loans.Add(Loan);
}

FCityStats FEconomy::ComputeStats(const FBuildingSet& Buildings, const FCityData& Data, const FEducationSystem* Education)
{
	FCityStats S;
	Buildings.ForEach([&](int32, const FBuilding& Building)
	{
		if (Building.IsPublic() || Building.bAbandoned)
		{
			return;
		}
		const FBuildingType& Type = Data.Buildings.Types[Building.Type];
		const int32 Class = FMath::Clamp(Building.Class, 0, CitizenClassCount - 1);
		S.Residents += Building.Occupants;
		S.Households += Type.Households;
		S.HousingCapacity += CapacityOf(Type, Data.Economy);
		const int32 Role = static_cast<int32>(RoleOf(Data, Building.Zone));
		S.JobsByRole[Role] += Type.Jobs;
		S.Jobs += Type.Jobs;
		S.ResidentsByClass[Class] += Type.Households > 0 ? Building.Occupants : 0;
		S.CapacityByClass[Class] += CapacityOf(Type, Data.Economy);
		S.JobsByClass[Class] += Type.Jobs;
	});
	S.OccupiedHouseholds = FMath::Min<int64>(S.Households, FMath::CeilToInt64(S.Residents / Data.Economy.PeoplePerHousehold));
	S.Workforce = FMath::RoundToInt64(S.Residents * Data.Economy.WorkingShare);
	// Emprego por classe (M14), de cima para baixo: a vaga de alta só para a alta; a de média para a média e a alta
	// que sobrou; a de baixa para a baixa e quem sobrou de cima. Ninguém pega vaga acima da classe.
	int64 Available[CitizenClassCount];
	for (int32 Class = 0; Class < CitizenClassCount; ++Class)
	{
		S.WorkforceByClass[Class] = FMath::RoundToInt64(S.ResidentsByClass[Class] * Data.Economy.WorkingShare);
		Available[Class] = S.WorkforceByClass[Class];
		S.CarOwners += FMath::RoundToInt64(S.ResidentsByClass[Class] * Data.Economy.Classes[Class].CarShare);
	}
	S.Employed = 0;
	if (Education)
	{
		// M17: a vaga pede classe e educação mínimas. A força de trabalho de cada classe se divide pela educação
		// dos adultos dela; a contratação vai da vaga mais exigente para a menos, com quem tem o mínimo mais perto.
		double AdultsByClassLevel[CitizenClassCount][EducationLevelCount] = {};
		int64 JobsByClassLevel[CitizenClassCount][EducationLevelCount] = {};
		Buildings.ForEach([&](int32 Index, const FBuilding& B)
		{
			if (B.IsPublic() || B.bAbandoned)
			{
				return;
			}
			const FBuildingType& Type = Data.Buildings.Types[B.Type];
			const int32 Class = FMath::Clamp(B.Class, 0, CitizenClassCount - 1);
			if (const FCohort* C = Education->Find(Index))
			{
				for (int32 l = 0; l < EducationLevelCount; ++l)
				{
					AdultsByClassLevel[Class][l] += C->Adults(l);
				}
			}
			if (Type.Jobs > 0)
			{
				const int32 Role = FMath::Clamp(static_cast<int32>(RoleOf(Data, B.Zone)), 0, 3);
				const int32 Minimum = FMath::Clamp(Data.Education.MinEducation[Role][FMath::Clamp(Type.Level, 1, 5) - 1], 0, EducationLevelCount - 1);
				JobsByClassLevel[Class][Minimum] += Type.Jobs;
				S.JobsByLevel[Minimum] += Type.Jobs;
			}
		});
		int64 Free[CitizenClassCount][EducationLevelCount];
		for (int32 c = 0; c < CitizenClassCount; ++c)
		{
			double Adults = 0.0;
			for (int32 l = 0; l < EducationLevelCount; ++l)
			{
				Adults += AdultsByClassLevel[c][l];
			}
			// Maior resto: a soma dos níveis é a força de trabalho da classe (com pouca gente, arredondar nível a nível zerava todo mundo).
			double Exact[EducationLevelCount];
			int64 Given = 0;
			for (int32 l = 0; l < EducationLevelCount; ++l)
			{
				const double Share = Adults > 0.0 ? AdultsByClassLevel[c][l] / Adults : (l == 2 ? 1.0 : 0.0);
				Exact[l] = S.WorkforceByClass[c] * Share;
				Free[c][l] = FMath::FloorToInt64(Exact[l]);
				Given += Free[c][l];
			}
			for (int64 Left = S.WorkforceByClass[c] - Given; Left > 0; --Left)
			{
				int32 Best = 0;
				for (int32 l = 1; l < EducationLevelCount; ++l)
				{
					Best = Exact[l] - Free[c][l] > Exact[Best] - Free[c][Best] ? l : Best;
				}
				++Free[c][Best];
				Exact[Best] = static_cast<double>(Free[c][Best]);
			}
			for (int32 l = 0; l < EducationLevelCount; ++l)
			{
				S.WorkforceByLevel[l] += Free[c][l];
			}
		}
		double LevelSum = 0.0;
		for (int32 JobClass = CitizenClassCount - 1; JobClass >= 0; --JobClass)
		{
			for (int32 JobLevel = EducationLevelCount - 1; JobLevel >= 0; --JobLevel)
			{
				int64 Open = JobsByClassLevel[JobClass][JobLevel];
				for (int32 Worker = JobClass; Worker < CitizenClassCount && Open > 0; ++Worker)
				{
					for (int32 Level = JobLevel; Level < EducationLevelCount && Open > 0; ++Level)
					{
						const int64 Taken = FMath::Min(Open, Free[Worker][Level]);
						Free[Worker][Level] -= Taken;
						S.EmployedByClass[Worker] += Taken;
						S.EmployedByLevel[Level] += Taken;
						LevelSum += static_cast<double>(Taken) * Level;
						Open -= Taken;
					}
				}
				S.FreeJobsByClass[JobClass] += Open;
				S.FreeJobsByLevel[JobLevel] += Open;
			}
		}
		int64 Employed = 0;
		for (int32 l = 0; l < EducationLevelCount; ++l)
		{
			Employed += S.EmployedByLevel[l];
		}
		S.MeanEmployedEducation = Employed > 0 ? LevelSum / Employed : -1.0;
	}
	for (int32 JobClass = CitizenClassCount - 1; JobClass >= 0 && !Education; --JobClass)
	{
		int64 Open = S.JobsByClass[JobClass];
		for (int32 Worker = JobClass; Worker < CitizenClassCount && Open > 0; ++Worker)
		{
			const int64 Taken = FMath::Min(Open, Available[Worker]);
			Available[Worker] -= Taken;
			S.EmployedByClass[Worker] += Taken;
			Open -= Taken;
		}
		S.FreeJobsByClass[JobClass] = Open;
	}
	for (int32 Class = 0; Class < CitizenClassCount; ++Class)
	{
		S.Employed += S.EmployedByClass[Class];
	}
	// Morador que não é de classe nenhuma (save velho sem classe) cai na conta antiga.
	S.Employed = FMath::Min(S.Workforce, S.Employed);
	S.Unemployed = S.Workforce - S.Employed;
	S.FreeJobs = S.Jobs - S.Employed;
	return S;
}

void FEconomy::ComputeDemand(const FCityStats& S, const FCityData& Data, const TArray<int32>& InTaxes, TArray<double>& OutDemand, const FEconomyExtras* Extras,
	double* OutDemandByClass)
{
	const FEconomyConfig& E = Data.Economy;
	const double Unemployment = S.Unemployed / FMath::Max(static_cast<double>(S.Workforce), E.MinScale);
	const double FreeJobs = S.FreeJobs / FMath::Max(static_cast<double>(S.Jobs), E.MinScale);

	// Zona travada (11.2): o papel dela não tem demanda; o escritório travado passa as vagas dele pela metade ao
	// comércio e à indústria, senão a demanda apontava só para o que não dá para pintar e a cidade parava.
	bool bOfficeLocked = false;
	if (Extras)
	{
		for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
		{
			bOfficeLocked |= Data.Zones.Types[Zone].Role == EZoneRole::Office && Extras->LockedZones.IsValidIndex(Zone) && Extras->LockedZones[Zone];
		}
	}
	const double UpperWorkforce = static_cast<double>(S.WorkforceByClass[1] + S.WorkforceByClass[2]);
	const double UpperUnemployed = UpperWorkforce - (S.EmployedByClass[1] + S.EmployedByClass[2]);
	const double WantedOfficeJobs = UpperWorkforce * E.OfficeShareOfJobs;
	const double MovedFromOffice = bOfficeLocked ? FMath::Max(0.0, WantedOfficeJobs - S.JobsByRole[3]) * 0.5 : 0.0;

	// Moradia: sobe com vaga sobrando, cai com desemprego.
	double ByRole[ZoneRoleCount];
	ByRole[0] = E.DemandBase[0] + E.FreeJobsWeight * FreeJobs - E.UnemploymentWeight * Unemployment;
	// Comércio: falta de loja para os moradores, e emprego para quem está sem.
	const double WantedCommerceJobs = S.Residents / E.ResidentsPerCommercialJob + MovedFromOffice;
	const double CommerceGap = (WantedCommerceJobs - S.JobsByRole[1]) / FMath::Max(WantedCommerceJobs, E.MinScale);
	ByRole[1] = E.DemandBase[1] + CommerceGap + E.UnemploymentWeight * Unemployment - E.FreeJobsWeight * FreeJobs;
	// Indústria: a parte das vagas que a força de trabalho quer na indústria.
	const double WantedIndustryJobs = S.Workforce * E.IndustryShareOfJobs + MovedFromOffice;
	const double IndustryGap = (WantedIndustryJobs - S.JobsByRole[2]) / FMath::Max(WantedIndustryJobs, E.MinScale);
	ByRole[2] = E.DemandBase[2] + IndustryGap + E.UnemploymentWeight * Unemployment - E.FreeJobsWeight * FreeJobs;
	// Escritório (M14): a parte das vagas que a média e a alta querem nele, e quem delas está sem vaga.
	const double OfficeGap = (WantedOfficeJobs - S.JobsByRole[3]) / FMath::Max(WantedOfficeJobs, E.MinScale);
	ByRole[3] = E.DemandBase[3] + OfficeGap + E.UnemploymentWeight * UpperUnemployed / FMath::Max(UpperWorkforce, E.MinScale);

	// Moradia por classe (M14): vaga livre que a classe pode pegar (a dela e as de baixo) contra o desemprego
	// dela. A moradia da zona continua a conta da cidade inteira; a da classe decide quem nasce em cada lugar
	// e se o prédio dela sobe de nível.
	double ByClass[CitizenClassCount];
	for (int32 Class = 0; Class < CitizenClassCount; ++Class)
	{
		double Free = static_cast<double>(S.FreeJobsByClass[Class]);
		double Jobs = static_cast<double>(S.JobsByClass[Class]);
		for (int32 Below = 0; Below < Class; ++Below)
		{
			Free += S.FreeJobsByClass[Below];
			Jobs += S.JobsByClass[Below];
		}
		const double ClassUnemployment = (S.WorkforceByClass[Class] - S.EmployedByClass[Class]) / FMath::Max(static_cast<double>(S.WorkforceByClass[Class]), E.MinScale);
		ByClass[Class] = E.DemandBase[0] + E.FreeJobsWeight * Free / FMath::Max(Jobs, E.MinScale) - E.UnemploymentWeight * ClassUnemployment;
	}

	if (Extras)
	{
		// Política e impostos novos: a política soma na demanda do papel; faixa alta espanta morador; exportar caro espanta indústria.
		const double Brackets = Extras->Education ? Extras->EduBracketMean() : (Extras->Brackets[0] + Extras->Brackets[1] + Extras->Brackets[2]) / 3.0;
		for (int32 Role = 0; Role < PoliticsRoleCount && Role < ZoneRoleCount; ++Role)
		{
			ByRole[Role] += Extras->Policy.Demand[Role];
		}
		ByRole[0] -= Brackets * E.DemandPerTaxPoint;
		ByRole[2] -= Extras->ExportTax * Data.Politics.ExportTaxDemandPerPoint;
		for (int32 Class = 0; Class < CitizenClassCount; ++Class)
		{
			ByClass[Class] += Extras->Policy.Demand[0] - (Extras->Education ? Extras->EduBracketMean() : Extras->Brackets[Class]) * E.DemandPerTaxPoint;
		}
	}
	if (OutDemandByClass)
	{
		const int32 HousingZone = Data.Zones.Types.IndexOfByPredicate([](const FZoneType& Z) { return Z.Role == EZoneRole::Housing; });
		const int32 HousingTax = InTaxes.IsValidIndex(HousingZone) ? InTaxes[HousingZone] : E.DefaultTax;
		for (int32 Class = 0; Class < CitizenClassCount; ++Class)
		{
			OutDemandByClass[Class] = FMath::Clamp(S.Residents > 0 ? ByClass[Class] - (HousingTax - E.DefaultTax) * E.DemandPerTaxPoint : ByRole[0], -1.0, 1.0);
		}
	}
	OutDemand.SetNum(Data.Zones.Types.Num());
	for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
	{
		const int32 Tax = InTaxes.IsValidIndex(Zone) ? InTaxes[Zone] : E.DefaultTax;
		const double TaxEffect = (Tax - E.DefaultTax) * E.DemandPerTaxPoint;
		const bool bLocked = Extras && Extras->LockedZones.IsValidIndex(Zone) && Extras->LockedZones[Zone];
		OutDemand[Zone] = bLocked ? 0.0 : FMath::Clamp(ByRole[static_cast<int32>(RoleOf(Data, Zone))] - TaxEffect, -1.0, 1.0);
	}
}

FMonthReport FEconomy::ComputeMonth(const FCityStats& S, const FRoadGraph& Roads, const FBuildingSet& Buildings, const FCityData& Data, const TArray<int32>& InTaxes,
	double CommuteEfficiency, double ShoppingEfficiency, const FTradeFigures* Trade, const FEconomyExtras* Extras)
{
	static const FEconomyExtras NoExtras;
	const FEconomyExtras& X = Extras ? *Extras : NoExtras;
	double UnrestLoss = 0.0;
	// O mês do comércio é o dia de hoje vezes 30, como o resto da projeção.
	constexpr double DaysPerMonth = 30.0;
	const FTradeConfig& T = Data.Trade;
	const bool bTrade = T.bEnabled && Trade;
	// Indústria comum: rende cheio com todo o insumo local; importado rende menos; sem insumo, o mínimo.
	// A tarifa de importação encarece o insumo de fora.
	const double ImportLoss = T.ImportPenalty + X.ImportTariff * Data.Politics.TariffInputLossPerPoint;
	const double InputYield = bTrade
		? T.NoInputYield + (1.0 - T.NoInputYield) * FMath::Clamp(Trade->Satisfaction - Trade->ImportShare * ImportLoss, 0.0, 1.0)
		: 1.0;
	// Ciclo 9: o comércio rende cheio com mercadoria local; a de fora rende menos; sem nenhuma, o mínimo.
	const double GoodsYield = bTrade && T.HasGoods()
		? T.NoGoodsYield + (1.0 - T.NoGoodsYield) * FMath::Clamp(Trade->Goods.Satisfaction - Trade->Goods.ImportShare * T.GoodsImportPenalty, 0.0, 1.0)
		: 1.0;
	double IndustryLoss = 0.0;
	const FEconomyConfig& E = Data.Economy;
	FMonthReport Report;
	Report.TaxIncome.Init(0, Data.Zones.Types.Num());
	// Vaga ocupada em proporção: com metade dos empregos preenchidos, cada prédio paga metade.
	const double FilledShare = S.Jobs > 0 ? static_cast<double>(S.Employed) / S.Jobs : 0.0;
	TArray<double> Income;
	Income.Init(0.0, Data.Zones.Types.Num());
	double BuildingUpkeep = 0.0;
	double ServiceUpkeep = 0.0;
	double TrafficLoss = 0.0;
	// M18: o imposto da cidade sobre a mensalidade de cada domicílio ocupado dentro de condomínio.
	double CondoTax = 0.0;
	// M17: a indústria e o escritório rendem mais com gente mais estudada.
	const double Productivity = X.Education && S.MeanEmployedEducation >= 0.0 ? FMath::Max(0.2, 1.0 + Data.Education.ProductivityPerLevel * (S.MeanEmployedEducation - 1.0)) : 1.0;
	Buildings.ForEach([&](int32 Index, const FBuilding& Building)
	{
		if (Building.IsPublic())
		{
			const FPublicBuildingType& Type = Data.Services.Types[Building.PublicType];
			ServiceUpkeep += Type.UpkeepPerMonth * (Type.bPrivateSchool ? 1.0 : X.FundingShare(Type.Service));
			return;
		}
		if (Building.bAbandoned)
		{
			// Abandonado não paga imposto nem custa manutenção: ninguém mais cuida dele.
			return;
		}
		const FBuildingType& Type = Data.Buildings.Types[Building.Type];
		// Ciclo 16: o distrito soma pontos ao imposto da zona e as políticas dele mexem na renda de quem está dentro.
		const FWardEffects Ward = X.Wards ? X.Wards->EffectsAt(Building.Center, Data) : FWardEffects();
		const double Tax = ((InTaxes.IsValidIndex(Building.Zone) ? InTaxes[Building.Zone] : E.DefaultTax) + Ward.TaxDelta) / 100.0;
		const double OccupiedHouseholds = FMath::Min<double>(Type.Households, Building.Occupants / E.PeoplePerHousehold);
		// Faixa de renda (M9; desde o M14 a classe de quem mora diz a faixa), e ela soma pontos ao imposto da zona.
		const int32 Class = FMath::Clamp(Building.Class, 0, CitizenClassCount - 1);
		// M17: com educação, a faixa é o nível de quem mora e a renda acompanha o salário desse nível.
		const double HouseTax = FMath::Max(0.0, Tax + (X.Education ? X.Education->BracketPointsOf(Index, X.EduBrackets) : X.Brackets[Class]) / 100.0);
		const double Salary = X.Education ? X.Education->SalaryFactorOf(Index, Data) : 1.0;
		Income[Building.Zone] += OccupiedHouseholds * E.TaxableIncomePerHousehold * E.Classes[Class].IncomeFactor * Salary * (Type.Households > 0 ? HouseTax : Tax) * Ward.TaxIncomeScale;
		if (X.Condos && Type.Households > 0)
		{
			const int32 Condo = X.Condos->Find(Building.Center);
			CondoTax += Condo != INDEX_NONE ? OccupiedHouseholds * X.Condos->Get(Condo).Fee * X.CondoTax / 100.0 : 0.0;
		}
		const EZoneRole ZoneRole = RoleOf(Data, Building.Zone);
		const double JobIncome = Type.Jobs * FilledShare * E.TaxableIncomePerJob * Tax * (ZoneRole == EZoneRole::Industry || ZoneRole == EZoneRole::Office ? Productivity : 1.0);
		const double Reach = ZoneRole == EZoneRole::Commerce ? CommuteEfficiency * ShoppingEfficiency : CommuteEfficiency;
		const double Input = ZoneRole == EZoneRole::Industry && Type.Resource == INDEX_NONE ? InputYield : ZoneRole == EZoneRole::Commerce ? GoodsYield : 1.0;
		// O escritório (M14) segue o que a política faz com o comércio.
		const int32 Role = FMath::Clamp(static_cast<int32>(ZoneRole == EZoneRole::Office ? EZoneRole::Commerce : ZoneRole), 0, PoliticsRoleCount - 1);
		const double Work = X.Policy.WorkScale[Role];
		Income[Building.Zone] += JobIncome * Reach * Input * Work * Ward.TaxIncomeScale;
		TrafficLoss += JobIncome * (1.0 - Reach);
		IndustryLoss += JobIncome * Reach * (1.0 - Input);
		UnrestLoss += JobIncome * Reach * Input * (1.0 - Work);
		BuildingUpkeep += Type.UpkeepPerMonth;
	});
	for (int32 Zone = 0; Zone < Income.Num(); ++Zone)
	{
		Report.TaxIncome[Zone] = FMath::RoundToInt64(Income[Zone] * X.Policy.TaxIncomeScale);
	}
	double RoadUpkeep = 0.0;
	Roads.ForEachEdge([&](FRoadEdgeId, const FRoadEdge& Edge)
	{
		if (Data.Roads.Types.IsValidIndex(Edge.Type))
		{
			RoadUpkeep += Edge.Length * Data.Roads.Types[Edge.Type].UpkeepPerMMonth;
		}
	});
	Report.RoadUpkeep = FMath::RoundToInt64(RoadUpkeep);
	Report.CondoTaxIncome = FMath::RoundToInt64(CondoTax);
	Report.BuildingUpkeep = FMath::RoundToInt64(BuildingUpkeep);
	Report.ServiceUpkeep = FMath::RoundToInt64(ServiceUpkeep * X.Policy.ServiceUpkeepScale);
	Report.PolicyCost = X.Policy.PolicyCost + (X.Wards ? X.Wards->PolicyCost(Buildings, Data) : 0);
	Report.ArmyCost = X.Policy.ArmyCost;
	Report.UnrestLoss = FMath::RoundToInt64(UnrestLoss);
	Report.TrafficLoss = FMath::RoundToInt64(TrafficLoss);
	Report.IndustryLoss = FMath::RoundToInt64(IndustryLoss);
	if (bTrade)
	{
		// O imposto de exportação soma à parte da cidade; a tarifa cobra sobre o valor importado.
		double ExportValue = 0.0, ImportValue = 0.0;
		for (int32 k = 0; k < ResourceCount; ++k)
		{
			ExportValue += Trade->Exported[k] * T.Price[k];
			ImportValue += Trade->Imported[k] * T.Price[k];
		}
		ExportValue += Trade->Goods.Exported * T.GoodsPrice;
		ImportValue += Trade->Goods.Imported * T.GoodsPrice;
		Report.ExportIncome = FMath::RoundToInt64((Trade->ExportIncomePerDay + ExportValue * X.ExportTax / 100.0) * DaysPerMonth);
		Report.TariffIncome = FMath::RoundToInt64(ImportValue * X.ImportTariff / 100.0 * DaysPerMonth);
		Report.ImportedUnits = FMath::RoundToInt64((FTradeFigures::Sum(Trade->Imported) + Trade->Goods.Imported) * DaysPerMonth);
		Report.ExportedUnits = FMath::RoundToInt64((FTradeFigures::Sum(Trade->Exported) + Trade->Goods.Exported) * DaysPerMonth);
		Report.StuckUnits = FMath::RoundToInt64((FTradeFigures::Sum(Trade->Stuck) + Trade->Goods.Stuck) * DaysPerMonth);
	}
	return Report;
}

void FEconomy::Refresh(const FBuildingSet& Buildings, const FRoadGraph& Roads, const FCityData& Data)
{
	Stats = ComputeStats(Buildings, Data, Extras.Education);
	ComputeDemand(Stats, Data, Taxes, Demand, &Extras, ClassDemand);
	Projection = ComputeMonth(Stats, Roads, Buildings, Data, Taxes, CommuteEfficiency, ShoppingEfficiency, &Trade, &Extras);
	Projection.GarbageCost = FMath::RoundToInt64(GarbageExportPerDay * Data.Services.GarbageExportCostPerUnit * 30.0);
	Projection.FareIncome = FMath::RoundToInt64(TransitFarePerDay * 30.0);
	Projection.BusCost = FMath::RoundToInt64(TransitBuses * Data.Traffic.Bus.BusCostPerMonth);
	Projection.TollIncome = FMath::RoundToInt64(TollPerDay * 30.0);
	Projection.LoanPayment = 0;
	for (const FLoan& Loan : Loans)
	{
		Projection.LoanPayment += Loan.Payment;
	}
	Projection.Year = CurrentYear;
	Projection.Month = CurrentMonth;
}

void FEconomy::DailyUpdate(FBuildingSet& Buildings, FZoneGrid& Zones, const FRoadGraph& Roads, const FCityData& Data, FRandomStream& Random, const FDateTime& Today, int64& Money,
	TFunctionRef<bool(const FZoneCell& Front)> CanGrowAt, const FGrowRules* Rules)
{
	const FEconomyConfig& E = Data.Economy;

	// Migração (M10): cada casa com vaga recebe parte dela (pelo menos uma pessoa), vezes a atração da cidade,
	// até a capacidade das conexões no dia. Depois, quem quer ir embora sai, também até a capacidade.
	TArray<TPair<int32, int32>> MoveIns;
	double Budget = Migration.Capacity;
	// Os desalojados do dia já procuraram casa antes da migração (11.2); quem não achou já conta como saída.
	Migration.Arrived = 0;
	Migration.Left = Migration.Displaced;
	if (Migration.Attraction > 0.0)
	{
		Buildings.ForEach([&](int32 Index, const FBuilding& Building)
		{
			if (Building.IsPublic() || Building.bAbandoned || Budget < 1.0)
			{
				return;
			}
			const int32 Capacity = CapacityOf(Data.Buildings.Types[Building.Type], E);
			// A classe da casa (M14) vem ou não pelo que ela procura (vaga para ela, sobretudo).
			const double ClassPull = Migration.ClassAttraction[FMath::Clamp(Building.Class, 0, CitizenClassCount - 1)];
			if (Building.Occupants < Capacity && ClassPull > 0.0)
			{
				int32 Arriving = FMath::Max(1, FMath::FloorToInt32((Capacity - Building.Occupants) * E.MoveInPerDay * Migration.Attraction * ClassPull));
				Arriving = FMath::Min3(Arriving, Capacity - Building.Occupants, FMath::FloorToInt32(FMath::Min(Budget, 1e9)));
				Budget -= Arriving;
				Migration.Arrived += Arriving;
				MoveIns.Add({ Index, Building.Occupants + Arriving });
			}
		});
	}
	for (const TPair<int32, int32>& MoveIn : MoveIns)
	{
		Buildings.SetOccupants(MoveIn.Key, MoveIn.Value);
	}
	int32 Leaving = FMath::FloorToInt32(FMath::Min(Migration.Leaving, FMath::Min(Migration.Capacity, 1e9)));
	if (Leaving > 0)
	{
		// Sai de cada casa ocupada uma parte igual, na ordem dos prédios (determinístico).
		int64 People = 0;
		Buildings.ForEach([&](int32, const FBuilding& B) { People += !B.IsPublic() && !B.bAbandoned ? B.Occupants : 0; });
		const double Share = People > 0 ? FMath::Min(1.0, static_cast<double>(Leaving) / People) : 0.0;
		TArray<TPair<int32, int32>> MoveOuts;
		Buildings.ForEach([&](int32 Index, const FBuilding& B)
		{
			if (B.IsPublic() || B.bAbandoned || B.Occupants <= 0 || Leaving <= 0)
			{
				return;
			}
			const int32 Out = FMath::Min3(Leaving, B.Occupants, FMath::Max(1, FMath::RoundToInt32(B.Occupants * Share)));
			Leaving -= Out;
			Migration.Left += Out;
			MoveOuts.Add({ Index, B.Occupants - Out });
		});
		for (const TPair<int32, int32>& MoveOut : MoveOuts)
		{
			Buildings.SetOccupants(MoveOut.Key, MoveOut.Value);
		}
	}

	Stats = ComputeStats(Buildings, Data, Extras.Education);
	ComputeDemand(Stats, Data, Taxes, Demand, &Extras, ClassDemand);

	// Crescimento pela demanda: com demanda cheia, BuildingsPerDayAtFullDemand prédios por dia.
	for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
	{
		GrowthCarry[Zone] += FMath::Max(0.0, Demand[Zone]) * E.BuildingsPerDayAtFullDemand;
		const int32 Wanted = FMath::FloorToInt32(GrowthCarry[Zone]);
		GrowthCarry[Zone] -= Wanted;
		if (Wanted > 0)
		{
			Buildings.Grow(Zones, Data, Random, Zone, Wanted, CanGrowAt, Rules);
		}
	}

	Refresh(Buildings, Roads, Data);
	if (Today.GetMonth() != CurrentMonth || Today.GetYear() != CurrentYear)
	{
		CloseMonth(Money, Today, E.BankruptMonths);
	}
}

void FEconomy::CloseMonth(int64& Money, const FDateTime& Today, int32 BankruptMonths)
{
	// A projeção do dia que virou é o mês que fechou.
	LastMonth = Projection;
	Money += LastMonth.Balance();
	// A parcela paga os juros do mês e amortiza o resto; acabados os meses, o empréstimo sai.
	for (int32 i = Loans.Num() - 1; i >= 0; --i)
	{
		FLoan& Loan = Loans[i];
		const double Interest = Loan.Remaining * Loan.MonthlyRate;
		Loan.Remaining = FMath::Max(0.0, Loan.Remaining - (Loan.Payment - Interest));
		--Loan.MonthsLeft;
		if (Loan.MonthsLeft <= 0 || Loan.Remaining <= 0.5)
		{
			Loans.RemoveAt(i);
		}
	}
	MonthsInRed = Money < 0 ? MonthsInRed + 1 : 0;
	UE_LOG(LogEconomy, Log, TEXT("Mês %02d/%d fechado: receita %lld, despesas %lld, saldo %lld, caixa %lld%s"),
		LastMonth.Month, LastMonth.Year, LastMonth.Income(), LastMonth.Expenses(), LastMonth.Balance(), Money,
		MonthsInRed > 0 ? *FString::Printf(TEXT(", %d mês(es) no vermelho"), MonthsInRed) : TEXT(""));
	if (!bBankrupt && bBankruptcyAllowed && MonthsInRed >= BankruptMonths)
	{
		bBankrupt = true;
		UE_LOG(LogEconomy, Warning, TEXT("A cidade faliu: %d meses seguidos no vermelho"), MonthsInRed);
	}
	CurrentMonth = Today.GetMonth();
	CurrentYear = Today.GetYear();
	Projection.Year = CurrentYear;
	Projection.Month = CurrentMonth;
}

int32 FEconomy::AddResidents(FBuildingSet& Buildings, const FCityData& Data, int32 Count)
{
	int32 Placed = 0;
	TArray<TPair<int32, int32>> Changes;
	Buildings.ForEach([&](int32 Index, const FBuilding& Building)
	{
		if (Placed >= Count || Building.IsPublic() || Building.bAbandoned)
		{
			return;
		}
		const int32 Free = CapacityOf(Data.Buildings.Types[Building.Type], Data.Economy) - Building.Occupants;
		if (Free > 0)
		{
			const int32 Moving = FMath::Min(Free, Count - Placed);
			Changes.Add({ Index, Building.Occupants + Moving });
			Placed += Moving;
		}
	});
	for (const TPair<int32, int32>& Change : Changes)
	{
		Buildings.SetOccupants(Change.Key, Change.Value);
	}
	return Placed;
}

int32 FEconomy::Rehouse(FBuildingSet& Buildings, const FCityData& Data, int32 Class, int32 Count, const TSet<int32>& Except)
{
	int32 Placed = 0;
	// Primeiro uma casa da classe; quem sobra (11.2) pega qualquer casa vaga da cidade antes de ir embora.
	for (const bool bSameClass : { true, false })
	{
		TArray<TPair<int32, int32>> Changes;
		Buildings.ForEach([&](int32 Index, const FBuilding& Building)
		{
			if (Placed >= Count || Building.IsPublic() || Building.bAbandoned || (bSameClass && Building.Class != Class) || Except.Contains(Index))
			{
				return;
			}
			const int32 Free = CapacityOf(Data.Buildings.Types[Building.Type], Data.Economy) - Building.Occupants;
			if (Free > 0)
			{
				const int32 Moving = FMath::Min(Free, Count - Placed);
				Changes.Add({ Index, Building.Occupants + Moving });
				Placed += Moving;
			}
		});
		for (const TPair<int32, int32>& Change : Changes)
		{
			Buildings.SetOccupants(Change.Key, Change.Value);
		}
	}
	Migration.Left += Count - Placed;
	Migration.Displaced += Count - Placed;
	return Placed;
}

void FEconomy::SetTax(int32 Zone, int32 Percent)
{
	if (Taxes.IsValidIndex(Zone))
	{
		Taxes[Zone] = Percent;
	}
}

void FEconomy::ResetAfterLoad(const FDateTime& Today)
{
	MonthsInRed = 0;
	bBankrupt = false;
	CurrentMonth = Today.GetMonth();
	CurrentYear = Today.GetYear();
}

void FEconomy::WriteState(FArchive& Ar) const
{
	TArray<int32> T = Taxes;
	int32 Red = MonthsInRed;
	bool bBroke = bBankrupt;
	int32 Month = CurrentMonth;
	int32 Year = CurrentYear;
	TArray<double> Carry = GrowthCarry;
	Ar << T << Red << bBroke << Month << Year << Carry;
}

static void SerializeMonth(FArchive& Ar, FMonthReport& R, int32 Version)
{
	Ar << R.Year << R.Month << R.TaxIncome << R.RoadUpkeep << R.BuildingUpkeep << R.ServiceUpkeep << R.TrafficLoss;
	if (Version >= 3)
	{
		Ar << R.ExportIncome << R.IndustryLoss << R.ImportedUnits << R.ExportedUnits << R.StuckUnits;
	}
	if (Version >= 4)
	{
		Ar << R.TariffIncome << R.PolicyCost << R.ArmyCost << R.UnrestLoss;
	}
	if (Version >= 5)
	{
		Ar << R.GarbageCost;
	}
	if (Version >= 6)
	{
		Ar << R.FareIncome << R.BusCost;
	}
}

void FEconomy::SerializeSave(FArchive& Ar, int32 Version)
{
	// Números da cidade e projeção do mês saem dos prédios: quem lê chama Refresh depois.
	Ar << Taxes << Demand << GrowthCarry;
	SerializeMonth(Ar, LastMonth, Version);
	Ar << MonthsInRed << bBankrupt << CommuteEfficiency << ShoppingEfficiency << CurrentMonth << CurrentYear;
	if (Version >= 3)
	{
		Ar << Trade;
	}
	else if (Ar.IsLoading())
	{
		Trade = FTradeFigures();
	}
	if (Version >= 4)
	{
		Ar << Extras.Brackets[0] << Extras.Brackets[1] << Extras.Brackets[2] << Extras.ImportTariff << Extras.ExportTax << Extras.Policy;
	}
	else if (Ar.IsLoading())
	{
		Extras = FEconomyExtras();
	}
	if (Version >= 5)
	{
		Ar << GarbageExportPerDay;
	}
	else if (Ar.IsLoading())
	{
		GarbageExportPerDay = 0.0;
	}
	if (Version >= 6)
	{
		Ar << TransitFarePerDay << TransitBuses;
	}
	else if (Ar.IsLoading())
	{
		TransitFarePerDay = 0.0;
		TransitBuses = 0;
	}
	if (Version >= 7)
	{
		for (int32& Points : Extras.EduBrackets)
		{
			Ar << Points;
		}
	}
	else if (Ar.IsLoading())
	{
		// Save de antes do M17: a faixa por nível de educação começa no padrão (zero).
		for (int32& Points : Extras.EduBrackets)
		{
			Points = 0;
		}
	}
	if (Version >= 8)
	{
		Ar << Loans << TollPerDay << Extras.CondoTax;
	}
	else if (Ar.IsLoading())
	{
		// Save de antes do M18: sem empréstimo, sem pedágio e o imposto do condomínio no padrão.
		Loans.Reset();
		TollPerDay = 0.0;
		Extras.CondoTax = FEconomyExtras().CondoTax;
	}
	if (Version >= 9)
	{
		// Ciclo 5: a verba de cada serviço, com a contagem antes (serviço novo no fim lê o padrão).
		int32 Count = ServiceKindCount;
		Ar << Count;
		for (int32 Kind = 0; Kind < Count; ++Kind)
		{
			int32 Percent = Kind < ServiceKindCount ? Extras.Funding[Kind] : 100;
			Ar << Percent;
			if (Ar.IsLoading() && Kind < ServiceKindCount)
			{
				Extras.Funding[Kind] = Percent;
			}
		}
		for (int32 Kind = Count; Ar.IsLoading() && Kind < ServiceKindCount; ++Kind)
		{
			Extras.Funding[Kind] = 100;
		}
	}
	else if (Ar.IsLoading())
	{
		// Save de antes do ciclo 5: todo serviço com a verba normal.
		for (int32& Percent : Extras.Funding)
		{
			Percent = 100;
		}
	}
	if (Version >= 10)
	{
		Ar << Trade.Goods;
	}
	else if (Ar.IsLoading())
	{
		// Save de antes do ciclo 9: sem mercadorias até o próximo dia (o comércio rende cheio).
		Trade.Goods = FGoodsFigures();
	}
}
