#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySave.h"
#include "CitySimulation.h"
#include "EconomyCommands.h"
#include "RoadCommands.h"
#include "ZoneCommands.h"

BEGIN_DEFINE_SPEC(FQuadraDemandSpec, "Quadra.Sim.Demand", QUADRA_TEST_FLAGS)
	FCityData Data;
	TArray<int32> DefaultTaxes;

	TArray<double> DemandFor(int64 Residents, int64 CommerceJobs, int64 IndustryJobs, const TArray<int32>* Taxes = nullptr)
	{
		FCityStats S;
		S.Residents = Residents;
		S.Workforce = FMath::RoundToInt64(Residents * Data.Economy.WorkingShare);
		S.JobsByRole[1] = CommerceJobs;
		S.JobsByRole[2] = IndustryJobs;
		S.Jobs = CommerceJobs + IndustryJobs;
		S.Employed = FMath::Min(S.Workforce, S.Jobs);
		S.Unemployed = S.Workforce - S.Employed;
		S.FreeJobs = S.Jobs - S.Employed;
		TArray<double> Out;
		FEconomy::ComputeDemand(S, Data, Taxes ? *Taxes : DefaultTaxes, Out);
		return Out;
	}

	void ExpectInRange(const TArray<double>& Demand, const TCHAR* What)
	{
		bool bOk = true;
		for (const double D : Demand)
		{
			bOk &= FMath::IsFinite(D) && D >= -1.0 && D <= 1.0;
		}
		TestTrue(FString::Printf(TEXT("%s: demanda entre -1 e 1"), What), bOk);
	}
END_DEFINE_SPEC(FQuadraDemandSpec)

void FQuadraDemandSpec::Define()
{
	BeforeEach([this]()
	{
		Data = QuadraTest::LoadFixture(*this);
		DefaultTaxes.Init(Data.Economy.DefaultTax, Data.Zones.Types.Num());
	});

	It(TEXT("cidade vazia quer moradia"), [this]()
	{
		const TArray<double> D = DemandFor(0, 0, 0);
		TestTrue(TEXT("R positiva"), D[0] > 0.0);
		ExpectInRange(D, TEXT("vazia"));
	});

	It(TEXT("desemprego alto puxa C e I e derruba R"), [this]()
	{
		const TArray<double> Balanced = DemandFor(1000, 110, 330);
		const TArray<double> Unemployed = DemandFor(1000, 20, 40);
		TestTrue(TEXT("R cai"), Unemployed[0] < Balanced[0]);
		TestTrue(TEXT("C sobe"), Unemployed[1] > Balanced[1]);
		TestTrue(TEXT("I sobe"), Unemployed[2] > Balanced[2]);
	});

	It(TEXT("vaga sobrando puxa R e derruba C e I"), [this]()
	{
		const TArray<double> Balanced = DemandFor(1000, 110, 330);
		const TArray<double> Spare = DemandFor(1000, 600, 1500);
		TestTrue(TEXT("R sobe"), Spare[0] > Balanced[0]);
		TestTrue(TEXT("C cai"), Spare[1] < Balanced[1]);
		TestTrue(TEXT("I cai"), Spare[2] < Balanced[2]);
	});

	It(TEXT("imposto alto derruba a demanda, imposto zero levanta, sempre entre -1 e 1"), [this]()
	{
		TArray<int32> Zero, Max;
		Zero.Init(Data.Economy.MinTax, Data.Zones.Types.Num());
		Max.Init(Data.Economy.MaxTax, Data.Zones.Types.Num());
		const TArray<double> Normal = DemandFor(1000, 110, 330);
		const TArray<double> Low = DemandFor(1000, 110, 330, &Zero);
		const TArray<double> High = DemandFor(1000, 110, 330, &Max);
		TestTrue(TEXT("imposto zero levanta R"), Low[0] >= Normal[0]);
		TestTrue(TEXT("imposto máximo derruba R"), High[0] < Normal[0]);
		ExpectInRange(Low, TEXT("imposto zero"));
		ExpectInRange(High, TEXT("imposto máximo"));
		ExpectInRange(DemandFor(1000000, 0, 0, &Max), TEXT("cidade enorme sem vaga"));
		ExpectInRange(DemandFor(0, 100000, 100000, &Zero), TEXT("só vaga, sem gente"));
	});
}

BEGIN_DEFINE_SPEC(FQuadraEconomySpec, "Quadra.Sim.Economy", QUADRA_TEST_FLAGS)
	FCityData Data;
	TUniquePtr<FCitySimulation> Sim;

	void Run(TUniquePtr<FCityCommand> Command)
	{
		Sim->Enqueue(MoveTemp(Command));
		Sim->ApplyPendingCommands();
	}

	void Road(const FVector2D& From, const FVector2D& To)
	{
		FRoadRequest Request;
		Request.From = From;
		Request.To = To;
		Run(MakeUnique<FCmdBuildRoad>(Request));
	}

	/** Um bairro: rua com residencial de um lado e comercial do outro, prédios crescidos, energia e água no meio. */
	void Neighbourhood()
	{
		Road(FVector2D(-160, 0), FVector2D(160, 0));
		QuadraTest::PlaceUtilities(*Sim, FVector2D(0, 6), FVector2D(0, -6));
		Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, 0.1), FVector2D(170, 50)), 0));
		Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, -50), FVector2D(170, -0.1)), 1));
		Run(MakeUnique<FCmdGrowBuildings>(100, INDEX_NONE));
	}

	/** Passa dias até o mês virar; devolve o caixa logo antes do fechamento. */
	int64 StepUntilMonthCloses()
	{
		const int32 StartMonth = Sim->GetClock().GetDate().GetMonth();
		int64 Before = Sim->GetMoney();
		for (int32 Guard = 0; Guard < 100000 && Sim->GetClock().GetDate().GetMonth() == StartMonth; ++Guard)
		{
			Before = Sim->GetMoney();
			Sim->Step();
		}
		return Before;
	}
END_DEFINE_SPEC(FQuadraEconomySpec)

void FQuadraEconomySpec::Define()
{
	BeforeEach([this]()
	{
		Data = QuadraTest::LoadFixture(*this);
		// Sem crescimento sozinho: os testes controlam quantos prédios existem.
		Data.Economy.BuildingsPerDayAtFullDemand = 0.0;
		Sim = MakeUnique<FCitySimulation>();
		Sim->StartNew(Data);
		Sim->AddMoney(1000000);
	});

	AfterEach([this]() { Sim.Reset(); });

	It(TEXT("moradia e emprego somam certo"), [this]()
	{
		Neighbourhood();
		int64 Households = 0, Jobs = 0;
		Sim->GetBuildings().ForEach([&](int32, const FBuilding& Building)
		{
			if (Building.IsPublic())
			{
				return;
			}
			Households += Data.Buildings.Types[Building.Type].Households;
			Jobs += Data.Buildings.Types[Building.Type].Jobs;
		});
		const FCityStats& S = Sim->GetEconomy().GetStats();
		TestTrue(TEXT("tem prédio residencial e comercial"), Households > 0 && Jobs > 0);
		TestEqual(TEXT("domicílios"), S.Households, Households);
		TestEqual(TEXT("vagas"), S.Jobs, Jobs);
		TestEqual(TEXT("ninguém mora ainda"), S.Residents, int64(0));

		Run(MakeUnique<FCmdAddResidents>(100000));
		const FCityStats& Full = Sim->GetEconomy().GetStats();
		TestEqual(TEXT("encheu até a capacidade"), Full.Residents, Full.HousingCapacity);
		TestEqual(TEXT("empregados + desempregados = força de trabalho"), Full.Employed + Full.Unemployed, Full.Workforce);
		TestEqual(TEXT("empregados + vagas livres = vagas"), Full.Employed + Full.FreeJobs, Full.Jobs);
	});

	It(TEXT("as casas enchem aos poucos, um dia de cada vez"), [this]()
	{
		Neighbourhood();
		for (int32 i = 0; i < Data.General.StepsPerDay; ++i)
		{
			Sim->Step();
		}
		const FCityStats& S = Sim->GetEconomy().GetStats();
		TestTrue(FString::Printf(TEXT("chegou gente mas não encheu (%lld de %lld)"), S.Residents, S.HousingCapacity), S.Residents > 0 && S.Residents < S.HousingCapacity);
	});

	It(TEXT("imposto e manutenção batem no fechamento do mês"), [this]()
	{
		Neighbourhood();
		Run(MakeUnique<FCmdAddResidents>(100000));
		Run(MakeUnique<FCmdSetTax>(0, 12));
		const int64 Before = StepUntilMonthCloses();
		const FMonthReport& Month = Sim->GetEconomy().GetLastMonth();

		const FCityStats& S = Sim->GetEconomy().GetStats();
		const double Filled = S.Jobs > 0 ? static_cast<double>(S.Employed) / S.Jobs : 0.0;
		double Residential = 0.0, Commercial = 0.0;
		Sim->GetBuildings().ForEach([&](int32, const FBuilding& Building)
		{
			if (Building.IsPublic())
			{
				return;
			}
			const FBuildingType& Type = Data.Buildings.Types[Building.Type];
			const double Households = FMath::Min<double>(Type.Households, Building.Occupants / Data.Economy.PeoplePerHousehold);
			if (Building.Zone == 0)
			{
				Residential += Households * Data.Economy.TaxableIncomePerHousehold * 0.12;
			}
			else
			{
				Commercial += Type.Jobs * Filled * Data.Economy.TaxableIncomePerJob * Data.Economy.DefaultTax / 100.0;
			}
		});
		double Upkeep = 0.0;
		Sim->GetRoads().ForEachEdge([&](FRoadEdgeId, const FRoadEdge& Edge) { Upkeep += Edge.Length * Data.Roads.Types[Edge.Type].UpkeepPerMMonth; });

		TestEqual(TEXT("receita residencial com 12%"), Month.TaxIncome[0], FMath::RoundToInt64(Residential));
		TestEqual(TEXT("receita comercial com o padrão"), Month.TaxIncome[1], FMath::RoundToInt64(Commercial));
		TestEqual(TEXT("manutenção das estradas"), Month.RoadUpkeep, FMath::RoundToInt64(Upkeep));
		const double Services = Data.Services.Types[Data.Services.FindType(TEXT("usina"))].UpkeepPerMonth + Data.Services.Types[Data.Services.FindType(TEXT("estacao_agua"))].UpkeepPerMonth;
		TestEqual(TEXT("manutenção da usina e da estação"), Month.ServiceUpkeep, FMath::RoundToInt64(Services));
		TestEqual(TEXT("ninguém abandonou com energia e água"), Sim->GetServices().GetAbandoned(), 0);
		TestEqual(TEXT("o saldo entrou no caixa"), Sim->GetMoney() - Before, Month.Balance());
		TestTrue(TEXT("cidade com gente fecha no azul"), Month.Balance() > 0);
	});

	It(TEXT("imposto zero, negativo e máximo não geram número absurdo"), [this]()
	{
		Neighbourhood();
		Run(MakeUnique<FCmdAddResidents>(100000));
		auto SetAll = [this](int32 Percent)
		{
			for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
			{
				Run(MakeUnique<FCmdSetTax>(Zone, Percent));
			}
		};
		const double NormalDemand = Sim->GetEconomy().GetDemand(0);
		SetAll(0);
		TestEqual(TEXT("imposto zero não arrecada"), Sim->GetEconomy().GetProjection().Income(), int64(0));

		// Imposto negativo é subsídio: a cidade paga para morarem e trabalharem nela.
		TestTrue(TEXT("o mínimo do economia.json é negativo"), Data.Economy.MinTax < 0);
		SetAll(Data.Economy.MinTax);
		TestTrue(FString::Printf(TEXT("subsídio vira despesa (%lld)"), Sim->GetEconomy().GetProjection().Income()), Sim->GetEconomy().GetProjection().Income() < 0);
		TestTrue(TEXT("subsídio levanta a demanda"), Sim->GetEconomy().GetDemand(0) > NormalDemand || Sim->GetEconomy().GetDemand(0) == 1.0);
		AddExpectedMessage(TEXT("recusado"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 2);
		Run(MakeUnique<FCmdSetTax>(0, Data.Economy.MinTax - 1));
		TestEqual(TEXT("abaixo do mínimo é recusado"), Sim->GetEconomy().GetTax(0), Data.Economy.MinTax);

		for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
		{
			Run(MakeUnique<FCmdSetTax>(Zone, Data.Economy.MaxTax));
		}
		const FCityStats& S = Sim->GetEconomy().GetStats();
		const double Ceiling = (S.Households * Data.Economy.TaxableIncomePerHousehold + S.Jobs * Data.Economy.TaxableIncomePerJob) * Data.Economy.MaxTax / 100.0;
		const int64 Income = Sim->GetEconomy().GetProjection().Income();
		TestTrue(FString::Printf(TEXT("imposto máximo arrecada mais, mas dentro do teto (%lld de %.0f)"), Income, Ceiling), Income > 0 && Income <= Ceiling + 1.0);
		TestEqual(TEXT("imposto máximo zera a demanda nova"), Sim->GetEconomy().GetDemand(0), -1.0);
		Run(MakeUnique<FCmdSetTax>(0, Data.Economy.MaxTax + 1));
		TestEqual(TEXT("acima do máximo é recusado"), Sim->GetEconomy().GetTax(0), Data.Economy.MaxTax);
	});

	It(TEXT("dinheiro negativo bloqueia construção"), [this]()
	{
		Run(MakeUnique<FCmdAdjustMoney>(-Sim->GetMoney() - 500));
		AddExpectedMessage(TEXT("dinheiro insuficiente"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		Road(FVector2D(-40, 0), FVector2D(40, 0));
		TestEqual(TEXT("nenhuma estrada"), Sim->GetRoads().NumEdges(), 0);
	});

	It(TEXT("falência no prazo certo e não antes"), [this]()
	{
		AddExpectedMessage(TEXT("faliu"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);
		Run(MakeUnique<FCmdAdjustMoney>(-Sim->GetMoney() - 1000));
		for (int32 Month = 1; Month < Data.Economy.BankruptMonths; ++Month)
		{
			StepUntilMonthCloses();
			TestEqual(FString::Printf(TEXT("meses no vermelho depois do mês %d"), Month), Sim->GetEconomy().GetMonthsInRed(), Month);
			TestFalse(FString::Printf(TEXT("ainda não faliu no mês %d"), Month), Sim->GetEconomy().IsBankrupt());
		}
		StepUntilMonthCloses();
		TestTrue(TEXT("faliu no mês do limite"), Sim->GetEconomy().IsBankrupt());

		// Depois da falência o tempo para e só comando de depuração passa.
		const int64 Step = Sim->GetClock().GetStepIndex();
		Sim->Advance(5.0);
		TestEqual(TEXT("o tempo parou"), Sim->GetClock().GetStepIndex(), Step);
		Road(FVector2D(-40, 0), FVector2D(40, 0));
		TestEqual(TEXT("não constrói"), Sim->GetRoads().NumEdges(), 0);
	});

	It(TEXT("sair do vermelho zera a contagem"), [this]()
	{
		Run(MakeUnique<FCmdAdjustMoney>(-Sim->GetMoney() - 1000));
		StepUntilMonthCloses();
		TestEqual(TEXT("um mês no vermelho"), Sim->GetEconomy().GetMonthsInRed(), 1);
		Run(MakeUnique<FCmdAdjustMoney>(100000));
		StepUntilMonthCloses();
		TestEqual(TEXT("contagem zerada"), Sim->GetEconomy().GetMonthsInRed(), 0);
	});

	It(TEXT("carregar um save depois da falência volta a partida"), [this]()
	{
		AddExpectedMessage(TEXT("faliu"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		TArray<uint8> Bytes;
		QuadraSave::Write(*Sim, TEXT("teste"), Bytes);
		Run(MakeUnique<FCmdAdjustMoney>(-Sim->GetMoney() - 1000));
		for (int32 Month = 0; Month < Data.Economy.BankruptMonths; ++Month)
		{
			StepUntilMonthCloses();
		}
		TestTrue(TEXT("faliu"), Sim->GetEconomy().IsBankrupt());
		FString Error;
		TestTrue(TEXT("carregou"), QuadraSave::Read(*Sim, Bytes, Error));
		TestFalse(TEXT("não está mais falida"), Sim->GetEconomy().IsBankrupt());
		TestTrue(TEXT("caixa positivo de novo"), Sim->GetMoney() > 0);
	});

	It(TEXT("quadra.AvancarDias anda o calendário"), [this]()
	{
		const FDateTime Start = Sim->GetClock().GetDate();
		Run(MakeUnique<FCmdAdvanceDays>(30));
		TestEqual(TEXT("30 dias depois"), Sim->GetClock().GetDate(), Start + FTimespan::FromDays(30));
	});

	It(TEXT("o crescimento segue a demanda"), [this]()
	{
		FCityData Growing = QuadraTest::LoadFixture(*this);
		FCitySimulation City;
		City.StartNew(Growing);
		City.AddMoney(1000000);
		FRoadRequest Request;
		Request.From = FVector2D(-160, 0);
		Request.To = FVector2D(160, 0);
		City.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		City.ApplyPendingCommands();
		QuadraTest::PlaceUtilities(City, FVector2D(0, 6), FVector2D(0, -6));
		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, 0.1), FVector2D(170, 50)), 0));
		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, -50), FVector2D(170, -0.1)), 2));
		City.ApplyPendingCommands();
		for (int32 i = 0; i < Growing.General.StepsPerDay * 20; ++i)
		{
			City.Step();
		}
		TestTrue(FString::Printf(TEXT("cresceram casas (%d) e indústria (%d)"), City.GetBuildings().CountInZone(0), City.GetBuildings().CountInZone(2)),
			City.GetBuildings().CountInZone(0) > 0 && City.GetBuildings().CountInZone(2) > 0);
		TestTrue(TEXT("tem morador"), City.GetPopulation() > 0);
	});
}

#endif
