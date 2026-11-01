#include "Politics.h"
#include "Wards.h"
#include "Economy.h"
#include "Education.h"
#include "BuildingSet.h"
#include "CityData.h"
#include "DataReader.h"
#include "Economy.h"
#include "LandValue.h"
#include "QuadraSimLog.h"

namespace
{
	const TCHAR* PolicyDemandIds[PoliticsRoleCount] = { TEXT("moradia"), TEXT("comercio"), TEXT("industria") };
}

FArchive& operator<<(FArchive& Ar, FPolicyEffects& E)
{
	Ar << E.Happiness << E.Approval << E.PollutionScale << E.TaxIncomeScale << E.ServiceUpkeepScale << E.Repression;
	for (int32 i = 0; i < PoliticsRoleCount; ++i)
	{
		Ar << E.Demand[i] << E.WorkScale[i];
	}
	Ar << E.PolicyCost << E.ArmyCost;
	return Ar;
}

bool FPoliticsConfig::Parse(const FString& Text, FPoliticsConfig& Out, TArray<FString>& OutErrors)
{
	FDataReader R(TEXT("politica.json"), OutErrors);
	const int32 Before = OutErrors.Num();
	const TSharedPtr<FJsonObject> Root = R.ParseText(Text);
	if (!Root.IsValid())
	{
		return false;
	}
	FPoliticsConfig C;
	R.OnlyFields(Root, TEXT(""), { TEXT("governos"), TEXT("governo_inicial"), TEXT("felicidade"), TEXT("aprovacao"), TEXT("agitacao"), TEXT("exercito"),
		TEXT("troca_de_governo"), TEXT("impostos"), TEXT("politicas") });

	TArray<TSharedPtr<FJsonValue>> Items;
	if (R.Array(Root, TEXT(""), TEXT("governos"), 1, 16, Items))
	{
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			const FString P = FString::Printf(TEXT("governos[%d]"), i);
			const TSharedPtr<FJsonObject> Item = Items[i].IsValid() ? Items[i]->AsObject() : nullptr;
			if (!Item.IsValid())
			{
				R.Error(P, TEXT("esperado objeto"));
				continue;
			}
			R.OnlyFields(Item, P, { TEXT("id"), TEXT("nome"), TEXT("aprovacao_base"), TEXT("peso_da_felicidade"), TEXT("inercia_por_dia"), TEXT("agitacao_abaixo_de"),
				TEXT("agitacao_por_dia"), TEXT("calma_por_dia"), TEXT("repressao_do_exercito"), TEXT("custo_da_repressao"), TEXT("golpe_abaixo_de"),
				TEXT("golpe_por_dia"), TEXT("golpe_populacao_minima"), TEXT("exercito_inicial") });
			FGovernmentType G;
			R.String(Item, P, TEXT("id"), G.Id);
			R.String(Item, P, TEXT("nome"), G.Name);
			R.Number(Item, P, TEXT("aprovacao_base"), 0.0, 1.0, G.ApprovalBase);
			R.Number(Item, P, TEXT("peso_da_felicidade"), 0.0, 5.0, G.HappinessWeight);
			R.Number(Item, P, TEXT("inercia_por_dia"), 0.001, 1.0, G.ApprovalInertia);
			R.Number(Item, P, TEXT("agitacao_abaixo_de"), 0.0, 1.0, G.UnrestBelow);
			R.Number(Item, P, TEXT("agitacao_por_dia"), 0.0, 1.0, G.UnrestPerDay);
			R.Number(Item, P, TEXT("calma_por_dia"), 0.0, 1.0, G.CalmPerDay);
			R.Number(Item, P, TEXT("repressao_do_exercito"), 0.0, 1.0, G.RepressionFactor);
			R.Number(Item, P, TEXT("custo_da_repressao"), 0.0, 1.0, G.RepressionApprovalCost);
			R.Number(Item, P, TEXT("golpe_abaixo_de"), 0.0, 2.0, G.CoupBelow);
			R.Number(Item, P, TEXT("golpe_por_dia"), 0.0, 1.0, G.CoupPerDay);
			R.Integer(Item, P, TEXT("golpe_populacao_minima"), 0, 100000000, G.CoupMinPopulation);
			R.Integer32(Item, P, TEXT("exercito_inicial"), 0, 20, G.StartArmyLevel);
			C.Governments.Add(G);
		}
	}
	FString Start;
	if (R.String(Root, TEXT(""), TEXT("governo_inicial"), Start))
	{
		C.StartGovernment = C.FindGovernment(Start);
		if (C.StartGovernment == INDEX_NONE)
		{
			R.Error(TEXT("governo_inicial"), FString::Printf(TEXT("governo \"%s\" não existe"), *Start));
			C.StartGovernment = 0;
		}
	}

	TSharedPtr<FJsonObject> O;
	if (R.Object(Root, TEXT(""), TEXT("felicidade"), O))
	{
		const FString P = TEXT("felicidade");
		R.OnlyFields(O, P, { TEXT("base"), TEXT("por_servico"), TEXT("sem_energia_ou_agua"), TEXT("peso_do_desemprego"), TEXT("teto_do_desemprego"), TEXT("por_ponto_de_imposto"), TEXT("por_poluicao"),
			TEXT("por_crime") });
		R.Number(O, P, TEXT("base"), 0.0, 1.0, C.HappinessBase);
		R.Number(O, P, TEXT("por_servico"), 0.0, 1.0, C.HappinessPerService);
		R.Number(O, P, TEXT("sem_energia_ou_agua"), 0.0, 1.0, C.HappinessNoUtility);
		R.Number(O, P, TEXT("peso_do_desemprego"), 0.0, 5.0, C.HappinessUnemployment);
		R.Number(O, P, TEXT("teto_do_desemprego"), 0.0, 1.0, C.HappinessUnemploymentCap);
		R.Number(O, P, TEXT("por_ponto_de_imposto"), 0.0, 1.0, C.HappinessPerTaxPoint);
		R.Number(O, P, TEXT("por_poluicao"), 0.0, 1.0, C.HappinessPerPollution);
		if (O->HasField(TEXT("por_crime")))
		{
			R.Number(O, P, TEXT("por_crime"), 0.0, 1.0, C.HappinessPerCrime);
		}
	}
	if (R.Object(Root, TEXT(""), TEXT("aprovacao"), O))
	{
		const FString P = TEXT("aprovacao");
		R.OnlyFields(O, P, { TEXT("por_ponto_de_imposto"), TEXT("caixa_no_vermelho") });
		R.Number(O, P, TEXT("por_ponto_de_imposto"), 0.0, 1.0, C.ApprovalPerTaxPoint);
		R.Number(O, P, TEXT("caixa_no_vermelho"), 0.0, 1.0, C.ApprovalInRed);
	}
	if (R.Object(Root, TEXT(""), TEXT("agitacao"), O))
	{
		const FString P = TEXT("agitacao");
		R.OnlyFields(O, P, { TEXT("protesto_em"), TEXT("greve_em"), TEXT("perda_no_protesto"), TEXT("perda_na_greve"), TEXT("aviso_de_golpe_em"), TEXT("populacao_minima") });
		R.Number(O, P, TEXT("protesto_em"), 0.01, 0.99, C.ProtestAt);
		R.Number(O, P, TEXT("greve_em"), 0.01, 0.99, C.StrikeAt);
		R.Number(O, P, TEXT("perda_no_protesto"), 0.0, 1.0, C.ProtestWorkLoss);
		R.Number(O, P, TEXT("perda_na_greve"), 0.0, 1.0, C.StrikeWorkLoss);
		R.Number(O, P, TEXT("aviso_de_golpe_em"), 0.01, 0.99, C.CoupWarnAt);
		R.Integer(O, P, TEXT("populacao_minima"), 0, 100000000, C.UnrestMinPopulation);
		if (C.StrikeAt <= C.ProtestAt)
		{
			R.Error(TEXT("agitacao.greve_em"), TEXT("precisa ser maior que protesto_em"));
		}
	}
	if (R.Object(Root, TEXT(""), TEXT("exercito"), O))
	{
		const FString P = TEXT("exercito");
		R.OnlyFields(O, P, { TEXT("custo_por_nivel_mes"), TEXT("necessario_base"), TEXT("necessario_por_morador") });
		TArray<TSharedPtr<FJsonValue>> Costs;
		if (R.Array(O, P, TEXT("custo_por_nivel_mes"), 1, 20, Costs))
		{
			for (const TSharedPtr<FJsonValue>& Cost : Costs)
			{
				C.ArmyLevelCost.Add(Cost.IsValid() ? static_cast<int64>(Cost->AsNumber()) : 0);
			}
		}
		R.Number(O, P, TEXT("necessario_base"), 1.0, 1e9, C.ArmyNeededBase);
		R.Number(O, P, TEXT("necessario_por_morador"), 0.0, 1e6, C.ArmyNeededPerResident);
	}
	if (R.Object(Root, TEXT(""), TEXT("troca_de_governo"), O))
	{
		const FString P = TEXT("troca_de_governo");
		R.OnlyFields(O, P, { TEXT("custo"), TEXT("perda_de_aprovacao") });
		R.Integer(O, P, TEXT("custo"), 0, 1000000000, C.GovernmentChangeCost);
		R.Number(O, P, TEXT("perda_de_aprovacao"), 0.0, 1.0, C.GovernmentChangeShock);
	}
	if (R.Object(Root, TEXT(""), TEXT("impostos"), O))
	{
		const FString P = TEXT("impostos");
		R.OnlyFields(O, P, { TEXT("faixa_minima"), TEXT("faixa_maxima"), TEXT("comercio_exterior_maximo"), TEXT("demanda_por_ponto_de_exportacao"),
			TEXT("perda_de_insumo_por_ponto_de_tarifa") });
		R.Integer32(O, P, TEXT("faixa_minima"), -100, 0, C.BracketMin);
		R.Integer32(O, P, TEXT("faixa_maxima"), 0, 100, C.BracketMax);
		R.Integer32(O, P, TEXT("comercio_exterior_maximo"), 0, 100, C.TradeTaxMax);
		R.Number(O, P, TEXT("demanda_por_ponto_de_exportacao"), 0.0, 1.0, C.ExportTaxDemandPerPoint);
		R.Number(O, P, TEXT("perda_de_insumo_por_ponto_de_tarifa"), 0.0, 1.0, C.TariffInputLossPerPoint);
	}

	if (R.Array(Root, TEXT(""), TEXT("politicas"), 0, 64, Items))
	{
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			const FString P = FString::Printf(TEXT("politicas[%d]"), i);
			const TSharedPtr<FJsonObject> Item = Items[i].IsValid() ? Items[i]->AsObject() : nullptr;
			if (!Item.IsValid())
			{
				R.Error(P, TEXT("esperado objeto"));
				continue;
			}
			R.OnlyFields(Item, P, { TEXT("id"), TEXT("nome"), TEXT("custo_mes"), TEXT("governos"), TEXT("efeitos"), TEXT("distrito") });
			FPolicyType Policy;
			R.String(Item, P, TEXT("id"), Policy.Id);
			R.String(Item, P, TEXT("nome"), Policy.Name);
			R.Integer(Item, P, TEXT("custo_mes"), 0, 100000000, Policy.CostPerMonth);
			if (Item->HasField(TEXT("distrito")))
			{
				R.Bool(Item, P, TEXT("distrito"), Policy.bWard);
			}
			TArray<FString> Govs;
			R.StringList(Item, P, TEXT("governos"), 1, Govs);
			for (const FString& Id : Govs)
			{
				const int32 Found = C.FindGovernment(Id);
				if (Found == INDEX_NONE)
				{
					R.Error(FDataReader::Join(P, TEXT("governos")), FString::Printf(TEXT("governo \"%s\" não existe"), *Id));
					continue;
				}
				Policy.Governments.Add(Found);
			}
			TSharedPtr<FJsonObject> Fx;
			if (R.Object(Item, P, TEXT("efeitos"), Fx))
			{
				const FString FP = FDataReader::Join(P, TEXT("efeitos"));
				R.OnlyFields(Fx, FP, { TEXT("felicidade"), TEXT("aprovacao"), TEXT("poluicao"), TEXT("renda_dos_impostos"), TEXT("manutencao_dos_servicos"),
					TEXT("repressao"), TEXT("demanda_moradia"), TEXT("demanda_comercio"), TEXT("demanda_industria") });
				// Todo efeito é opcional: a política mexe só no que diz.
				auto Optional = [&](const TCHAR* Field, double Min, double Max, double& Value)
				{
					if (Fx->HasField(Field))
					{
						R.Number(Fx, FP, Field, Min, Max, Value);
					}
				};
				Optional(TEXT("felicidade"), -1.0, 1.0, Policy.Happiness);
				Optional(TEXT("aprovacao"), -1.0, 1.0, Policy.Approval);
				Optional(TEXT("poluicao"), 0.0, 5.0, Policy.PollutionScale);
				Optional(TEXT("renda_dos_impostos"), 0.0, 5.0, Policy.TaxIncomeScale);
				Optional(TEXT("manutencao_dos_servicos"), 0.0, 5.0, Policy.ServiceUpkeepScale);
				Optional(TEXT("repressao"), 0.0, 2.0, Policy.Repression);
				for (int32 Role = 0; Role < PoliticsRoleCount; ++Role)
				{
					Optional(*FString::Printf(TEXT("demanda_%s"), PolicyDemandIds[Role]), -1.0, 1.0, Policy.Demand[Role]);
				}
			}
			if (C.FindPolicy(Policy.Id) != INDEX_NONE)
			{
				R.Error(P, FString::Printf(TEXT("política \"%s\" repetida"), *Policy.Id));
			}
			C.Policies.Add(Policy);
		}
	}
	if (OutErrors.Num() > Before)
	{
		return false;
	}
	Out = MoveTemp(C);
	return true;
}

EArmyAlert FPolitics::ArmyAlert(int64 Residents, double ArmyStrength, double CoupRisk, bool bArmyOpen, const FGovernmentType& Government,
	const FPoliticsConfig& Config)
{
	if (CoupRisk >= Config.CoupWarnAt)
	{
		return bArmyOpen ? EArmyAlert::CoupPay : EArmyAlert::CoupBarracks;
	}
	if (Government.CoupPerDay > 0.0 && Government.CoupMinPopulation > 0 && Residents >= Government.CoupMinPopulation * 0.7
		&& ArmyStrength < Government.CoupBelow)
	{
		return bArmyOpen ? EArmyAlert::SoonPay : EArmyAlert::SoonBarracks;
	}
	return EArmyAlert::None;
}

void FPolitics::Reset(const FCityData& Data)
{
	const FPoliticsConfig& C = Data.Politics;
	Government = C.Governments.IsValidIndex(C.StartGovernment) ? C.StartGovernment : 0;
	Active.Init(0, C.Policies.Num());
	ArmyLevel = C.Governments.IsValidIndex(Government) ? C.Governments[Government].StartArmyLevel : 0;
	ArmyStrength = 0.0;
	Happiness = C.HappinessBase;
	Approval = C.Governments.IsValidIndex(Government) ? C.Governments[Government].ApprovalBase : 0.5;
	ApprovalTarget = Approval;
	Unrest = UnrestTrend = CoupRisk = 0.0;
	Stage = 0;
	bCoupWarned = false;
	GameOver = EGameOver::None;
	WarningCount = 0;
	Effects = FPolicyEffects();
	HappinessGrid.Reset();
}

bool FPolitics::IsPolicyAllowed(int32 Policy, const FCityData& Data) const
{
	return Data.Politics.Policies.IsValidIndex(Policy) && Data.Politics.Policies[Policy].Governments.Contains(Government);
}

void FPolitics::SetGovernment(int32 InGovernment, const FCityData& Data)
{
	if (!Data.Politics.Governments.IsValidIndex(InGovernment) || InGovernment == Government)
	{
		return;
	}
	Government = InGovernment;
	Approval = FMath::Max(0.0, Approval - Data.Politics.GovernmentChangeShock);
	// A política que o governo novo não permite cai.
	for (int32 Policy = 0; Policy < Active.Num(); ++Policy)
	{
		if (Active[Policy] && !IsPolicyAllowed(Policy, Data))
		{
			Active[Policy] = 0;
		}
	}
	UE_LOG(LogCity, Log, TEXT("Governo trocado: %s"), *Data.Politics.Governments[Government].Name);
}

void FPolitics::SetPolicy(int32 Policy, bool bOn)
{
	if (Active.IsValidIndex(Policy))
	{
		Active[Policy] = bOn ? 1 : 0;
	}
}

double FPolitics::HouseHappiness(bool bPower, bool bWater, int32 Services, double Pollution, double Unemployment, int32 TaxPoints, double PolicyHappiness,
	const FCityData& Data, double Crime, double Sick)
{
	const FPoliticsConfig& C = Data.Politics;
	double H = C.HappinessBase + Services * C.HappinessPerService + PolicyHappiness;
	H -= Crime * C.HappinessPerCrime;
	H -= Sick * Data.LandValue.SickHappiness;
	H -= (bPower && bWater) ? 0.0 : C.HappinessNoUtility;
	H -= FMath::Min(Unemployment, C.HappinessUnemploymentCap) * C.HappinessUnemployment;
	H -= FMath::Max(0, TaxPoints) * C.HappinessPerTaxPoint;
	H -= Pollution * C.HappinessPerPollution;
	return FMath::Clamp(H, 0.0, 1.0);
}

void FPolitics::ComputeHappiness(const FBuildingSet& Buildings, const FLandValueGrid& Land, const FCityStats& Stats, const TArray<int32>& Taxes,
	const int32 (&Brackets)[3], const FCityData& Data)
{
	const int32 Size = Land.GetSize();
	TArray<double> Sum, Weight;
	Sum.Init(0.0, Size * Size);
	Weight.Init(0.0, Size * Size);
	double Total = 0.0, People = 0.0;
	double ClassTotal[3] = { 0.0, 0.0, 0.0 }, ClassPeople[3] = { 0.0, 0.0, 0.0 };
	const double Unemployment = Stats.UnemploymentRate();
	Buildings.ForEach([&](int32 Index, const FBuilding& B)
	{
		if (B.IsPublic() || B.bAbandoned || !Data.Zones.Types.IsValidIndex(B.Zone) || Data.Zones.Types[B.Zone].Role != EZoneRole::Housing || B.Occupants <= 0)
		{
			return;
		}
		// Desde o M14 a faixa de imposto e o desemprego são os da classe de quem mora; desde o M17, com educação, a faixa é a dos níveis.
		const int32 Class = FMath::Clamp(B.Class, 0, 2);
		const int32 Bracket = TaxExtras && TaxExtras->Education ? FMath::RoundToInt32(TaxExtras->Education->BracketPointsOf(Index, TaxExtras->EduBrackets)) : Brackets[Class];
		const int32 Tax = (Taxes.IsValidIndex(B.Zone) ? Taxes[B.Zone] : Data.Economy.DefaultTax) + Bracket;
		const double ClassUnemployment = Stats.WorkforceByClass[Class] > 0 ? Stats.UnemploymentRateOf(Class) : Unemployment;
		// Sem esgoto (M15), quem mora fica menos feliz.
		// Ciclo 16: o distrito soma o ajuste de imposto e a felicidade das políticas dele.
		const FWardEffects Ward = Wards ? Wards->EffectsAt(B.Center, Data) : FWardEffects();
		const double H = HouseHappiness(B.bPower, B.bWater, FMath::CountBits(B.Coverage), Land.PollutionAt(B.Center), ClassUnemployment, Tax - Data.Economy.DefaultTax + Ward.TaxDelta,
			Effects.Happiness + Ward.Happiness - (B.bSewage ? 0.0 : Data.Services.NoSewageHappiness) - CemeteryPenalty - Data.Services.TrashHappiness * Land.TrashDirt(B, Data),
			Data, Land.CrimeAt(B.Center), Land.SickAt(B.Center));
		Total += H * B.Occupants;
		People += B.Occupants;
		ClassTotal[Class] += H * B.Occupants;
		ClassPeople[Class] += B.Occupants;
		const int32 Cell = Land.CellOf(B.Center);
		if (Sum.IsValidIndex(Cell))
		{
			Sum[Cell] += H * B.Occupants;
			Weight[Cell] += B.Occupants;
		}
	});
	Happiness = People > 0.0 ? Total / People : Data.Politics.HappinessBase + Effects.Happiness;
	for (int32 Class = 0; Class < 3; ++Class)
	{
		ClassHappiness[Class] = ClassPeople[Class] > 0.0 ? ClassTotal[Class] / ClassPeople[Class] : -1.0;
	}
	HappinessGrid.SetNumUninitialized(Size * Size);
	for (int32 i = 0; i < Size * Size; ++i)
	{
		HappinessGrid[i] = Weight[i] > 0.0 ? static_cast<float>(Sum[i] / Weight[i]) : -1.f;
	}
}

void FPolitics::ComputeEffects(const FCityStats& Stats, const FCityData& Data)
{
	const FPoliticsConfig& C = Data.Politics;
	FPolicyEffects E;
	for (int32 Policy = 0; Policy < Active.Num() && Policy < C.Policies.Num(); ++Policy)
	{
		if (!Active[Policy])
		{
			continue;
		}
		const FPolicyType& P = C.Policies[Policy];
		E.Happiness += P.Happiness;
		E.Approval += P.Approval;
		E.PollutionScale *= P.PollutionScale;
		E.TaxIncomeScale *= P.TaxIncomeScale;
		E.ServiceUpkeepScale *= P.ServiceUpkeepScale;
		E.Repression += P.Repression;
		for (int32 Role = 0; Role < PoliticsRoleCount; ++Role)
		{
			E.Demand[Role] += P.Demand[Role];
		}
		E.PolicyCost += P.CostPerMonth;
	}
	// Exército: o que custa por mês contra o que uma cidade deste tamanho pede.
	E.ArmyCost = C.ArmyLevelCost.IsValidIndex(ArmyLevel) ? C.ArmyLevelCost[ArmyLevel] : 0;
	const double Needed = C.ArmyNeededBase + C.ArmyNeededPerResident * Stats.Residents;
	ArmyStrength = FMath::Clamp(E.ArmyCost / FMath::Max(Needed, 1.0), 0.0, 1.5);
	if (C.Governments.IsValidIndex(Government))
	{
		E.Repression += ArmyStrength * C.Governments[Government].RepressionFactor;
	}
	// Protesto tira um pedaço do comércio; greve, do comércio e da indústria.
	const double Commerce = Stage >= 2 ? C.StrikeWorkLoss : (Stage >= 1 ? C.ProtestWorkLoss : 0.0);
	const double Industry = Stage >= 2 ? C.StrikeWorkLoss : 0.0;
	E.WorkScale[1] = 1.0 - Commerce;
	E.WorkScale[2] = 1.0 - Industry;
	Effects = E;
}

void FPolitics::Refresh(const FBuildingSet& Buildings, const FLandValueGrid& Land, const FCityStats& Stats, const TArray<int32>& Taxes, const int32 (&Brackets)[3],
	const FCityData& Data)
{
	ComputeEffects(Stats, Data);
	ComputeHappiness(Buildings, Land, Stats, Taxes, Brackets, Data);
}

void FPolitics::RebuildGrid(const FBuildingSet& Buildings, const FLandValueGrid& Land, const FCityStats& Stats, const TArray<int32>& Taxes, const int32 (&Brackets)[3],
	const FCityData& Data)
{
	const double Kept = Happiness;
	ComputeHappiness(Buildings, Land, Stats, Taxes, Brackets, Data);
	Happiness = Kept;
}

void FPolitics::DailyUpdate(const FBuildingSet& Buildings, const FLandValueGrid& Land, const FCityStats& Stats, const TArray<int32>& Taxes, const int32 (&Brackets)[3],
	int32 MonthsInRed, const FCityData& Data)
{
	const FPoliticsConfig& C = Data.Politics;
	if (!C.Governments.IsValidIndex(Government) || GameOver != EGameOver::None)
	{
		return;
	}
	const FGovernmentType& G = C.Governments[Government];
	ComputeEffects(Stats, Data);
	ComputeHappiness(Buildings, Land, Stats, Taxes, Brackets, Data);

	// Aprovação: anda para o equilíbrio de hoje.
	double TaxPoints = 0.0;
	for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
	{
		TaxPoints += (Taxes.IsValidIndex(Zone) ? Taxes[Zone] : Data.Economy.DefaultTax) - Data.Economy.DefaultTax;
	}
	TaxPoints = Data.Zones.Types.Num() > 0 ? TaxPoints / Data.Zones.Types.Num() : 0.0;
	ApprovalTarget = FMath::Clamp(G.ApprovalBase + G.HappinessWeight * (Happiness - 0.5) - FMath::Max(0.0, TaxPoints) * C.ApprovalPerTaxPoint
		- (MonthsInRed > 0 ? C.ApprovalInRed : 0.0) - Effects.Repression * G.RepressionApprovalCost + Effects.Approval
		+ (Wards ? Wards->ApprovalEffect(Buildings, Data) : 0.0), 0.0, 1.0);
	Approval += (ApprovalTarget - Approval) * G.ApprovalInertia;

	// Agitação: cresce enquanto a aprovação fica abaixo do limite, mais devagar com repressão.
	const double Before = Unrest;
	if (Approval < G.UnrestBelow && Stats.Residents >= C.UnrestMinPopulation)
	{
		const double Depth = (G.UnrestBelow - Approval) / FMath::Max(G.UnrestBelow, 0.01);
		Unrest += G.UnrestPerDay * (0.5 + Depth) * (1.0 - FMath::Min(0.9, Effects.Repression));
	}
	else
	{
		Unrest -= G.CalmPerDay;
	}
	Unrest = bCalm ? 0.0 : FMath::Clamp(Unrest, 0.0, 1.0);
	UnrestTrend = Unrest - Before;
	const int32 NewStage = Unrest >= C.StrikeAt ? 2 : (Unrest >= C.ProtestAt ? 1 : 0);
	if (NewStage > Stage)
	{
		++WarningCount;
		UE_LOG(LogCity, Warning, TEXT("Agitação: %s (aprovação %.0f%%)"), NewStage == 2 ? TEXT("greve") : TEXT("protesto"), Approval * 100.0);
	}
	Stage = NewStage;
	if (Unrest >= 1.0)
	{
		GameOver = EGameOver::Revolt;
		++WarningCount;
		UE_LOG(LogCity, Warning, TEXT("Revolta: o governo caiu (aprovação %.0f%%)"), Approval * 100.0);
		return;
	}

	// Golpe: exército mal pago numa cidade grande o bastante.
	if (Stats.Residents >= G.CoupMinPopulation && ArmyStrength < G.CoupBelow)
	{
		CoupRisk += G.CoupPerDay * (0.5 + (G.CoupBelow - ArmyStrength) / FMath::Max(G.CoupBelow, 0.01));
	}
	else
	{
		CoupRisk -= G.CoupPerDay;
	}
	CoupRisk = bCalm ? 0.0 : FMath::Clamp(CoupRisk, 0.0, 1.0);
	if (CoupRisk >= C.CoupWarnAt && !bCoupWarned)
	{
		bCoupWarned = true;
		++WarningCount;
		UE_LOG(LogCity, Warning, TEXT("O exército está insatisfeito: risco de golpe"));
	}
	if (CoupRisk < C.CoupWarnAt * 0.5)
	{
		bCoupWarned = false;
	}
	if (CoupRisk >= 1.0)
	{
		GameOver = EGameOver::Coup;
		++WarningCount;
		UE_LOG(LogCity, Warning, TEXT("Golpe militar: o governo caiu"));
	}
}

int32 FPolitics::DaysToNextStage(const FCityData& Data) const
{
	if (UnrestTrend <= 0.0)
	{
		return -1;
	}
	const double Next = Stage == 0 ? Data.Politics.ProtestAt : (Stage == 1 ? Data.Politics.StrikeAt : 1.0);
	return FMath::Max(1, FMath::CeilToInt32((Next - Unrest) / UnrestTrend));
}

double FPolitics::LocalApproval(int32 Cell) const
{
	if (!HappinessGrid.IsValidIndex(Cell) || HappinessGrid[Cell] < 0.f)
	{
		return -1.0;
	}
	// O bairro aprova mais ou menos que a cidade conforme é mais ou menos feliz que ela.
	return FMath::Clamp(Approval + (HappinessGrid[Cell] - Happiness) * 0.8, 0.0, 1.0);
}

uint32 FPolitics::Hash() const
{
	uint32 H = FCrc::MemCrc32(Active.GetData(), Active.Num());
	H = HashCombine(H, GetTypeHash(Government));
	H = HashCombine(H, GetTypeHash(ArmyLevel));
	H = HashCombine(H, GetTypeHash(Approval));
	return HashCombine(H, GetTypeHash(Unrest));
}

void FPolitics::SerializeSave(FArchive& Ar)
{
	uint8 Over = static_cast<uint8>(GameOver);
	Ar << Government << Active << ArmyLevel << ArmyStrength << Happiness << Approval << ApprovalTarget << Unrest << UnrestTrend << CoupRisk << Stage
		<< bCoupWarned << Over << WarningCount << Effects;
	GameOver = static_cast<EGameOver>(Over);
}
