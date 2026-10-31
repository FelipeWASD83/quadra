#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySimulation.h"
#include "CitySave.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "ZoneCommands.h"
#include "EconomyCommands.h"
#include "Misc/Paths.h"

/** Dificuldade e sandbox (11.3): os multiplicadores, o modo e o save. */
BEGIN_DEFINE_SPEC(FQuadraWorldOptionsSpec, "Quadra.Sim.Mundo", QUADRA_TEST_FLAGS)
	bool LoadReal(FCityData& Out)
	{
		TArray<FString> Errors;
		if (!FCityData::LoadFromDirectory(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")), Out, Errors))
		{
			AddError(FString::Join(Errors, TEXT(" | ")));
			return false;
		}
		return true;
	}

	/** Uma rua de casas cheias, com usina e água: a receita do mês sai das casas. */
	void SmallTown(FCitySimulation& City)
	{
		FRoadRequest Request;
		Request.From = FVector2D(-160, 0);
		Request.To = FVector2D(160, 0);
		City.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		City.ApplyPendingCommands();
		QuadraTest::PlaceUtilities(City, FVector2D(-150, 6), FVector2D(-150, -6));
		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-130, 0.1), FVector2D(160, 50)), 0));
		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-130, -50), FVector2D(160, -0.1)), 1));
		City.Enqueue(MakeUnique<FCmdGrowBuildings>(60, INDEX_NONE));
		City.ApplyPendingCommands();
		City.Enqueue(MakeUnique<FCmdAddResidents>(100000));
		City.ApplyPendingCommands();
	}
END_DEFINE_SPEC(FQuadraWorldOptionsSpec)

void FQuadraWorldOptionsSpec::Define()
{
	It(TEXT("as dificuldades do dificuldade.json multiplicam os dados; a Normal deixa tudo igual"), [this]()
	{
		FCityData Data;
		if (!LoadReal(Data))
		{
			return;
		}
		TestTrue(TEXT("tem Fácil, Normal e Difícil"), Data.Difficulty.Find(TEXT("facil")) != INDEX_NONE && Data.Difficulty.Find(TEXT("normal")) != INDEX_NONE
			&& Data.Difficulty.Find(TEXT("dificil")) != INDEX_NONE);
		TestEqual(TEXT("a padrão é a Normal"), Data.Difficulty.DefaultPreset().Id, FString(TEXT("normal")));
		FWorldOptions Normal = FWorldOptions::Defaults(Data);
		FCityData Same = Data;
		Normal.ApplyTo(Same);
		TestEqual(TEXT("Normal: imposto igual"), Same.Economy.TaxableIncomePerHousehold, Data.Economy.TaxableIncomePerHousehold);
		TestEqual(TEXT("Normal: dinheiro igual"), Same.General.StartMoney, Data.General.StartMoney);
		TestEqual(TEXT("Normal: rua custa igual"), Same.Roads.Types[0].CostPerM, Data.Roads.Types[0].CostPerM);

		FWorldOptions Easy = Normal;
		Easy.Difficulty = Data.Difficulty.Presets[Data.Difficulty.Find(TEXT("facil"))];
		FCityData E = Data;
		Easy.ApplyTo(E);
		const FDifficulty& X = Easy.Difficulty;
		TestEqual(TEXT("receita"), E.Economy.TaxableIncomePerHousehold, Data.Economy.TaxableIncomePerHousehold * X.TaxIncome, 1e-6);
		TestEqual(TEXT("imigração"), E.Economy.MoveInPerDay, FMath::Min(1.0, Data.Economy.MoveInPerDay * X.Immigration), 1e-6);
		TestEqual(TEXT("emigração"), E.Economy.LeavePerDay, Data.Economy.LeavePerDay * X.Emigration, 1e-9);
		TestEqual(TEXT("obra da rua"), E.Roads.Types[0].CostPerM, Data.Roads.Types[0].CostPerM * X.BuildCost, 1e-6);
		TestEqual(TEXT("manutenção da rua"), E.Roads.Types[0].UpkeepPerMMonth, Data.Roads.Types[0].UpkeepPerMMonth * X.Upkeep, 1e-9);
		const int32 Plant = Data.Services.FindType(TEXT("usina"));
		TestEqual(TEXT("obra da usina"), E.Services.Types[Plant].Cost, FMath::RoundToInt64(Data.Services.Types[Plant].Cost * X.BuildCost));
		TestEqual(TEXT("dinheiro do começo"), E.General.StartMoney, FMath::RoundToInt64(Data.General.StartMoney * X.StartMoney));
		TestEqual(TEXT("terreno"), E.Plots.BasePrice, FMath::RoundToInt64(Data.Plots.BasePrice * X.PlotCost));
		TestEqual(TEXT("felicidade"), E.Politics.HappinessPerService, Data.Politics.HappinessPerService * X.Happiness, 1e-9);
		TestEqual(TEXT("revolta"), E.Politics.Governments[0].UnrestBelow, FMath::Clamp(Data.Politics.Governments[0].UnrestBelow * X.UnrestThreshold, 0.0, 0.95), 1e-9);
		TestEqual(TEXT("juros"), E.Economy.LoanOptions[0].MonthlyRate, Data.Economy.LoanOptions[0].MonthlyRate * X.LoanInterest, 1e-12);
	});

	It(TEXT("a receita do mês e o dinheiro do começo seguem a dificuldade"), [this]()
	{
		const FCityData Data = QuadraTest::LoadFixture(*this);
		FCitySimulation Normal, Rich;
		FWorldOptions Options = FWorldOptions::Defaults(Data);
		Normal.StartNewWorld(Data, Options);
		Options.Difficulty.TaxIncome = 2.0;
		Options.Difficulty.StartMoney = 3.0;
		Rich.StartNewWorld(Data, Options);
		TestEqual(TEXT("três vezes o dinheiro"), Rich.GetMoney(), Normal.GetMoney() * 3);
		Normal.AddMoney(100000000);
		Rich.AddMoney(100000000);
		SmallTown(Normal);
		SmallTown(Rich);
		auto Taxes = [](const FCitySimulation& City)
		{
			int64 Sum = 0;
			for (const int64 V : City.GetEconomy().GetProjection().TaxIncome)
			{
				Sum += V;
			}
			return Sum;
		};
		AddInfo(FString::Printf(TEXT("imposto do mês: %lld na Normal, %lld com receita em dobro"), Taxes(Normal), Taxes(Rich)));
		TestTrue(TEXT("a cidade paga imposto"), Taxes(Normal) > 0);
		TestEqual(TEXT("o dobro do imposto"), static_cast<double>(Taxes(Rich)), Taxes(Normal) * 2.0, Taxes(Normal) * 0.02 + 2.0);
	});

	It(TEXT("sandbox: dinheiro parado, tudo liberado, todos os terrenos e nenhuma falência"), [this]()
	{
		FCityData Data;
		if (!LoadReal(Data))
		{
			return;
		}
		FWorldOptions Options = FWorldOptions::Defaults(Data);
		Options.Sandbox.bEnabled = true;
		FCitySimulation City;
		City.StartNewWorld(Data, Options);
		TestEqual(TEXT("caixa do sandbox"), City.GetMoney(), FCitySimulation::SandboxMoney);
		TestEqual(TEXT("todos os terrenos"), City.GetPlots().NumOwned(), City.GetPlots().Num());
		TestTrue(TEXT("a avenida larga está liberada logo de cara"), City.IsUnlocked(EUnlockKind::Road, Data.Roads.FindType(TEXT("avenida_larga"))));
		TestTrue(TEXT("o escritório também"), City.IsUnlocked(EUnlockKind::Zone, Data.Zones.FindType(TEXT("escritorio"))));
		FRoadRequest Request;
		Request.From = FVector2D(-200, 0);
		Request.To = FVector2D(200, 0);
		City.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		City.ApplyPendingCommands();
		TestEqual(TEXT("a obra não tira dinheiro"), City.GetMoney(), FCitySimulation::SandboxMoney);
		TestTrue(TEXT("o clima obedece"), City.SandboxWeather(Data.Weather.Find(TEXT("neve"))));
		const double Before = City.GetClock().GetHourOfDay();
		TestTrue(TEXT("a hora obedece"), City.SandboxHourOffset(6.0));
		TestEqual(TEXT("seis horas depois"), FMath::Fmod(City.GetClock().GetHourOfDay() - Before + 24.0, 24.0), 6.0, 1e-6);

		// Sem dinheiro infinito mas sem fim de jogo: no vermelho por meses, a cidade não fale.
		FWorldOptions Broke = Options;
		Broke.Sandbox.bInfiniteMoney = false;
		FCitySimulation Poor;
		Poor.StartNewWorld(Data, Broke);
		Poor.AddMoney(-1000000000);
		for (int32 Step = 0; Step < 130 * Data.General.StepsPerDay; ++Step)
		{
			Poor.Step();
		}
		TestTrue(TEXT("meses no vermelho"), Poor.GetEconomy().GetMonthsInRed() >= Data.Economy.BankruptMonths);
		TestFalse(TEXT("e não faliu"), Poor.GetEconomy().IsBankrupt());
		TestFalse(TEXT("nem acabou o jogo"), Poor.IsGameOver());

		// Carreira não mexe no clima.
		FCitySimulation Career;
		Career.StartNew(Data);
		TestFalse(TEXT("na carreira o clima não obedece"), Career.SandboxWeather(0));
	});

	It(TEXT("mapa 3 x 3 com o terreno do canto: o planalto, a rodovia e o save vão com ele"), [this]()
	{
		FCityData Data;
		if (!LoadReal(Data))
		{
			return;
		}
		FWorldOptions Options = FWorldOptions::Defaults(Data);
		Options.Seed = 4321;
		Options.PlotsPerSide = 3;
		Options.StartPlot = 8;
		Options.Relief = EReliefKind::Mountains;
		FCitySimulation City;
		City.StartNewWorld(Data, Options);
		const FLandPlots& Plots = City.GetPlots();
		TestEqual(TEXT("3 x 3 terrenos"), Plots.GetSide(), 3);
		TestEqual(TEXT("mesmo tamanho de terreno"), Plots.GetPlotSizeM(), Data.General.MapSizeM() / Data.Plots.Side, 1e-6);
		TestTrue(TEXT("só o do canto é seu"), Plots.NumOwned() == 1 && Plots.IsOwned(8));
		TestTrue(TEXT("o centro do terreno inicial é o do canto"), City.GetHomeCenter().Equals(Plots.Center(8), 1e-3));
		TestTrue(TEXT("a rodovia de fora chega nele"), City.GetTrade().HasConnection() && Plots.PlotAt(City.GetTrade().GetConnectionInner()) == 8);
		// Planalto em volta dele: o relevo perto do centro do terreno inicial varia pouco, mesmo montanhoso.
		const FTerrain& T = City.GetTerrain();
		const FVector2D Home = City.GetHomeCenter();
		double Low = TNumericLimits<double>::Max(), High = TNumericLimits<double>::Lowest();
		for (int32 i = 0; i < 16; ++i)
		{
			const double H = T.HeightAt(Home + FVector2D(FMath::Cos(i * 0.39), FMath::Sin(i * 0.39)) * 150.0);
			Low = FMath::Min(Low, H);
			High = FMath::Max(High, H);
		}
		AddInfo(FString::Printf(TEXT("planalto em volta do inicial: %.1f m de diferença em 150 m"), High - Low));
		TestTrue(FString::Printf(TEXT("planalto perto do inicial (%.1f m)"), High - Low), High - Low < 25.0);

		TArray<uint8> Bytes;
		QuadraSave::Write(City, TEXT("teste"), Bytes);
		FCitySimulation Loaded;
		Loaded.StartNew(Data);
		FText Error;
		TestTrue(FString::Printf(TEXT("leu o save do mapa 3 x 3 (%s)"), *Error.ToString()), QuadraSave::Read(Loaded, Bytes, Error));
		TestEqual(TEXT("o mapa lido é 3 x 3"), Loaded.GetPlots().GetSide(), 3);
		TestTrue(TEXT("e começa no canto"), Loaded.GetHomeCenter().Equals(Plots.Center(8), 1e-3));
		TestEqual(TEXT("mesmo estado"), QuadraSave::HashState(Loaded), QuadraSave::HashState(City));
	});

	It(TEXT("as opções do mundo vão no save; save antigo abre como Normal e carreira"), [this]()
	{
		const FCityData Data = QuadraTest::LoadFixture(*this);
		FWorldOptions Options = FWorldOptions::Defaults(Data);
		Options.CityName = TEXT("Vila Teste");
		Options.Seed = 777;
		Options.Difficulty.Id = TEXT("dificil");
		Options.Difficulty.BuildCost = 1.3;
		Options.Difficulty.TaxIncome = 0.85;
		Options.Sandbox.bEnabled = true;
		Options.Sandbox.bInfiniteMoney = false;
		Options.Sandbox.HourOffset = 3.0;
		Options.DayLength = 1.5;
		FCitySimulation City;
		City.StartNewWorld(Data, Options);
		TArray<uint8> Bytes;
		QuadraSave::Write(City, TEXT("teste"), Bytes);
		FCitySimulation Loaded;
		Loaded.StartNew(Data);
		FText Error;
		TestTrue(TEXT("leu"), QuadraSave::Read(Loaded, Bytes, Error));
		const FWorldOptions& O = Loaded.GetOptions();
		TestEqual(TEXT("nome"), O.CityName, Options.CityName);
		TestEqual(TEXT("semente"), O.Seed, 777);
		TestEqual(TEXT("dificuldade"), O.Difficulty.Id, FString(TEXT("dificil")));
		TestTrue(TEXT("valores da dificuldade"), O.Difficulty.SameValues(Options.Difficulty));
		TestTrue(TEXT("sandbox"), O.Sandbox.bEnabled && !O.Sandbox.bInfiniteMoney);
		TestEqual(TEXT("hora do sandbox"), O.Sandbox.HourOffset, 3.0, 1e-9);
		TestEqual(TEXT("os dados lidos levam a dificuldade"), Loaded.GetData().Roads.Types[0].CostPerM, Data.Roads.Types[0].CostPerM * 1.3, 1e-6);
		TestEqual(TEXT("e o ciclo"), Loaded.GetData().General.LightCycleSteps, FMath::Max(600, FMath::RoundToInt32(Data.General.LightCycleSteps * 1.5)));
		TestEqual(TEXT("mesmo estado"), QuadraSave::HashState(Loaded), QuadraSave::HashState(City));

		// Formato 1 (sem a seção do mundo): Normal e carreira, e os dados como os JSON dizem.
		TArray<uint8> Old;
		QuadraSave::WriteFormat1(City, TEXT("antigo"), Old);
		FCitySimulation FromOld;
		FromOld.StartNewWorld(Data, Options);
		TestTrue(TEXT("leu o antigo"), QuadraSave::Read(FromOld, Old, Error));
		TestFalse(TEXT("antigo: carreira"), FromOld.GetOptions().Sandbox.bEnabled);
		TestTrue(TEXT("antigo: Normal"), FromOld.GetOptions().Difficulty.SameValues(Data.Difficulty.DefaultPreset()));
		TestEqual(TEXT("antigo: rua com o custo dos JSON"), FromOld.GetData().Roads.Types[0].CostPerM, Data.Roads.Types[0].CostPerM, 1e-9);
	});
}

#endif
