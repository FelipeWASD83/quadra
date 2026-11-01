#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySimulation.h"
#include "Robot.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "ZoneCommands.h"
#include "Misc/Paths.h"

/**
 * Sonda do balanço com os dados de verdade (Data/, não os de teste): uma
 * cidade inicial montada como um jogador faria, com o dinheiro inicial, o
 * imposto padrão e sem nenhum atalho de crescimento, rodando dois anos. O
 * relatório leva o mês a mês; os testes conferem só o que tem que valer para
 * qualquer ajuste razoável dos JSON.
 */
BEGIN_DEFINE_SPEC(FQuadraBalanceSpec, "Quadra.Sim.Balance", QUADRA_TEST_FLAGS)
END_DEFINE_SPEC(FQuadraBalanceSpec)

void FQuadraBalanceSpec::Define()
{
	It(TEXT("cidade inicial com o dinheiro do começo cresce e não quebra em dois anos"), [this]()
	{
		FCityData Data;
		TArray<FString> Errors;
		if (!FCityData::LoadFromDirectory(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")), Data, Errors))
		{
			AddError(FString::Join(Errors, TEXT(" | ")));
			return;
		}
		FCitySimulation City;
		City.StartNew(Data);
		const int64 StartMoney = City.GetMoney();
		int32 Rejected = 0;
		auto Run = [this, &City, &Rejected](TUniquePtr<FCityCommand> Command)
		{
			const FCommandResult Check = Command->Validate(City);
			if (!Check.bOk)
			{
				AddInfo(FString::Printf(TEXT("recusado: %s, %s"), *Command->Describe(), *Check.Reason.ToString()));
			}
			const int64 Before = City.GetRejectedCount();
			City.Enqueue(MoveTemp(Command));
			City.ApplyPendingCommands();
			Rejected += static_cast<int32>(City.GetRejectedCount() - Before);
		};

		// Grade de 4 x 4 ruas a cada 80 m: o primeiro bairro de quem começa.
		for (int32 Axis = 0; Axis < 2; ++Axis)
		{
			for (int32 i = 0; i < 4; ++i)
			{
				FRoadRequest Request;
				const double Line = -120.0 + i * 80.0;
				Request.From = Axis == 0 ? FVector2D(-120.0, Line) : FVector2D(Line, -120.0);
				Request.To = Axis == 0 ? FVector2D(120.0, Line) : FVector2D(Line, 120.0);
				Run(MakeUnique<FCmdBuildRoad>(Request));
			}
		}
		// A rodovia de fora (M8): o bairro liga nela, ou a indústria fica sem insumo e sem para onde vender.
		TestTrue(TEXT("a partida nasce com a rodovia de fora"), City.GetTrade().HasConnection());
		{
			const FVector2D Inner = City.GetTrade().GetConnectionInner();
			FRoadRequest Request;
			Request.From = FVector2D(FMath::Clamp(Inner.X, -120.0, 120.0), FMath::Clamp(Inner.Y, -120.0, 120.0));
			Request.To = Inner;
			Run(MakeUnique<FCmdBuildRoad>(Request));
		}
		const int64 AfterRoads = City.GetMoney();
		QuadraTest::PlaceUtilities(City, FVector2D(-100.0, -126.0), FVector2D(-20.0, -126.0));
		// M17: a escola fundamental, que é do primeiro marco (sem ela as crianças crescem sem estudo e a renda cai).
		if (Data.Services.FindType(TEXT("escola_fundamental")) != INDEX_NONE)
		{
			Run(MakeUnique<FCmdPlacePublicBuilding>(FVector2D(60.0, -126.0), Data.Services.FindType(TEXT("escola_fundamental"))));
		}
		const int64 AfterUtilities = City.GetMoney();
		Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-130.0, -130.0), FVector2D(0.0, 130.0)), 0));
		Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(0.0, 0.0), FVector2D(130.0, 130.0)), 1));
		Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(0.0, -130.0), FVector2D(130.0, 0.0)), 2));
		AddInfo(FString::Printf(TEXT("começo %lld; estradas custaram %lld, energia e água %lld, zonas %lld; recusados %d"),
			StartMoney, StartMoney - AfterRoads, AfterRoads - AfterUtilities, AfterUtilities - City.GetMoney(), Rejected));
		TestEqual(TEXT("nada do bairro inicial foi recusado"), Rejected, 0);

		int64 LowestMoney = City.GetMoney();
		const int32 Days = 730;
		for (int32 Day = 1; Day <= Days; ++Day)
		{
			for (int32 s = 0; s < Data.General.StepsPerDay; ++s)
			{
				City.Step();
			}
			LowestMoney = FMath::Min(LowestMoney, City.GetMoney());
			if (Day % 60 == 0)
			{
				const FCityStats& Stats = City.GetEconomy().GetStats();
				AddInfo(FString::Printf(TEXT("dia %3d: caixa %8lld, mês passado %+6lld, moradores %5lld, vagas %5lld, desemprego %3.0f%%, prédios %4d, marco %d"),
					Day, City.GetMoney(), City.GetEconomy().GetLastMonth().Balance(), Stats.Residents, Stats.Jobs, Stats.UnemploymentRate() * 100.0,
					City.GetBuildings().Num(), City.GetProgression().GetReached()));
				const FEducationStats& Edu = City.GetEducation().GetStats();
				const FMonthReport& Last = City.GetEconomy().GetLastMonth();
				int64 Tax = 0;
				for (const int64 V : Last.TaxIncome)
				{
					Tax += V;
				}
				AddInfo(FString::Printf(TEXT("         educação: adultos %.0f/%.0f/%.0f/%.0f/%.0f, alunos %.0f/%.0f/%.0f/%.0f, empregados %lld de %lld vagas, nível médio %.2f; mês: impostos %lld, trânsito -%lld, insumo -%lld, manutenção %lld+%lld+%lld"),
					Edu.Adults[0], Edu.Adults[1], Edu.Adults[2], Edu.Adults[3], Edu.Adults[4], Edu.Enrolled[0], Edu.Enrolled[1], Edu.Enrolled[2], Edu.Enrolled[3],
					Stats.Employed, Stats.Jobs, Stats.MeanEmployedEducation, Tax, Last.TrafficLoss, Last.IndustryLoss, Last.RoadUpkeep, Last.BuildingUpkeep, Last.ServiceUpkeep));
				const FTradeFigures& Trade = City.GetEconomy().GetTrade();
				AddInfo(FString::Printf(TEXT("         comércio: ligado %d, insumo atendido %3.0f%%, importado %5.0f/dia, exportado %5.0f/dia, extrativas %d, exportação %+lld/mês"),
					Trade.bConnected, Trade.Satisfaction * 100.0, FTradeFigures::Sum(Trade.Imported), FTradeFigures::Sum(Trade.Exported), Trade.Extractors,
					City.GetEconomy().GetLastMonth().ExportIncome));
			}
		}
		const FCityStats& Stats = City.GetEconomy().GetStats();
		// Classes (M14): a sonda de dois anos mostra quem mora e se pelo menos duas classes aparecem.
		AddInfo(FString::Printf(TEXT("classes: baixa %lld, média %lld, alta %lld moradores; desemprego %.0f%% / %.0f%% / %.0f%%; com carro %lld"),
			Stats.ResidentsByClass[0], Stats.ResidentsByClass[1], Stats.ResidentsByClass[2], Stats.UnemploymentRateOf(0) * 100.0, Stats.UnemploymentRateOf(1) * 100.0,
			Stats.UnemploymentRateOf(2) * 100.0, Stats.CarOwners));
		int32 Classes = 0;
		for (int32 Class = 0; Class < CitizenClassCount; ++Class)
		{
			Classes += Stats.ResidentsByClass[Class] > 0 ? 1 : 0;
		}
		TestTrue(FString::Printf(TEXT("mais de uma classe mora na cidade (%d)"), Classes), Classes >= 2);
		TestFalse(TEXT("não faliu"), City.GetEconomy().IsBankrupt());
		TestTrue(FString::Printf(TEXT("o caixa nunca ficou negativo (menor %lld)"), LowestMoney), LowestMoney >= 0);
		TestTrue(FString::Printf(TEXT("passou do primeiro marco (%lld moradores)"), Stats.Residents), City.GetProgression().GetReached() >= 1);
		TestTrue(FString::Printf(TEXT("o bairro se paga: o mês fecha no azul (%+lld)"), City.GetEconomy().GetLastMonth().Balance()),
			City.GetEconomy().GetLastMonth().Balance() > 0);
		TestTrue(FString::Printf(TEXT("o caixa não explode (%lld, começo %lld)"), City.GetMoney(), StartMoney), City.GetMoney() < StartMoney * 20);
	});

	// Ciclo 1 (lixo): o aterro enchia em 5 meses numa vila de mil pessoas e o lixo para fora custava mais que o
	// imposto do prédio; o Normal falia no dia 273 com qualquer jogo.
	It(TEXT("um aterro aguenta uma vila de mil pessoas por dois anos, e o lixo para fora custa menos que o imposto"), [this]()
	{
		FCityData Data;
		TArray<FString> Errors;
		if (!FCityData::LoadFromDirectory(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")), Data, Errors))
		{
			AddError(FString::Join(Errors, TEXT(" | ")));
			return;
		}
		const int32 Landfill = Data.Services.FindType(TEXT("aterro"));
		if (!TestTrue(TEXT("tem aterro"), Landfill != INDEX_NONE))
		{
			return;
		}
		// Mil pessoas moram em uns 260 prédios de nível 1 e 2 (a vila do robô no ciclo 0).
		const double PerDay = 260.0 * Data.Services.GarbagePerBuildingDay;
		const double Days = Data.Services.Types[Landfill].Storage / FMath::Max(PerDay, 0.001);
		TestTrue(FString::Printf(TEXT("o aterro dura %.0f dias"), Days), Days >= 720.0);
		const double ExportPerBuildingMonth = Data.Services.GarbagePerBuildingDay * Data.Services.GarbageExportCostPerUnit * 30.0;
		const double TaxPerHouseholdMonth = Data.Economy.TaxableIncomePerHousehold * Data.Economy.DefaultTax / 100.0;
		TestTrue(FString::Printf(TEXT("lixo para fora %.1f por prédio por mês contra %.1f de imposto por domicílio"), ExportPerBuildingMonth, TaxPerHouseholdMonth),
			ExportPerBuildingMonth < TaxPerHouseholdMonth);
	});

	It(TEXT("o jogador-robô no Normal passa de mil habitantes em dois anos sem falir"), [this]()
	{
		FCityData Data;
		TArray<FString> Errors;
		if (!FCityData::LoadFromDirectory(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")), Data, Errors))
		{
			AddError(FString::Join(Errors, TEXT(" | ")));
			return;
		}
		FRobotScenario Scenario;
		Scenario.Id = TEXT("teste-normal-2-anos");
		Scenario.Years = 2;
		Scenario.MaxRing = 4;
		const FRobotResult R = FQuadraRobot::Play(Data, Scenario, FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("QuadraRobo"), TEXT("teste")), TEXT("teste"));
		TestFalse(FString::Printf(TEXT("sem fim de jogo (%s)"), *R.Notes), R.bGameOver);
		TestTrue(FString::Printf(TEXT("população %lld"), R.Population), R.Population > 1000);
	});

	// Ciclo 4: a vila do Difícil, sem serviço, ficava com 33% de felicidade e a imigração pedia 35%; parava em 400.
	It(TEXT("o jogador-robô no Difícil passa de mil habitantes em três anos sem falir"), [this]()
	{
		FCityData Data;
		TArray<FString> Errors;
		if (!FCityData::LoadFromDirectory(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")), Data, Errors))
		{
			AddError(FString::Join(Errors, TEXT(" | ")));
			return;
		}
		FRobotScenario Scenario;
		Scenario.Id = TEXT("teste-dificil-3-anos");
		Scenario.Difficulty = TEXT("dificil");
		Scenario.Years = 3;
		Scenario.MaxRing = 4;
		const FRobotResult R = FQuadraRobot::Play(Data, Scenario, FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("QuadraRobo"), TEXT("teste")), TEXT("teste"));
		TestFalse(FString::Printf(TEXT("sem fim de jogo (%s)"), *R.Notes), R.bGameOver);
		TestTrue(FString::Printf(TEXT("população %lld (pico %lld)"), R.Population, R.PeakPopulation), R.Population > 1000);
	});
}

#endif
