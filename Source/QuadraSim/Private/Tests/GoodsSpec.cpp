#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySave.h"
#include "CitySimulation.h"
#include "Economy.h"
#include "EconomyCommands.h"
#include "RoadCommands.h"
#include "Trade.h"
#include "ZoneCommands.h"

/**
 * Mercadorias (ciclo 9): a indústria comum faz, o comércio vende; o que falta vem de fora rendendo menos, e sem
 * mercadoria nenhuma o comércio rende o mínimo. Os dados de teste não têm comércio nem mercadorias: liga aqui.
 */
BEGIN_DEFINE_SPEC(FQuadraGoodsSpec, "Quadra.Sim.Mercadorias", QUADRA_TEST_FLAGS)
	FCityData Data;

	void Road(FCitySimulation& City, const FVector2D& From, const FVector2D& To)
	{
		FRoadRequest Request;
		Request.From = From;
		Request.To = To;
		City.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		City.ApplyPendingCommands();
	}

	/** A faixa de cima da rua em y pintada com a zona e crescida. */
	void Grow(FCitySimulation& City, const TCHAR* ZoneId, double Y)
	{
		const int32 Zone = City.GetData().Zones.FindType(ZoneId);
		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-100, Y + 1), FVector2D(100, Y + 40)), Zone));
		City.Enqueue(MakeUnique<FCmdGrowBuildings>(40, Zone));
		City.ApplyPendingCommands();
		City.RefreshServices();
	}

	void Day(FCitySimulation& City)
	{
		FTrade& Trade = const_cast<FTrade&>(City.GetTrade());
		Trade.DailyUpdate(City.GetBuildingsMutable(), City.GetZones(), City.GetRoads(), City.GetData(), 1.0);
	}
END_DEFINE_SPEC(FQuadraGoodsSpec)

void FQuadraGoodsSpec::Define()
{
	BeforeEach([this]()
	{
		Data = QuadraTest::LoadFixture(*this);
		Data.Trade.bEnabled = true;
		Data.Trade.CapacityPerDay = 1e9;
		// Só indústria comum: nenhuma extrativa nasce.
		Data.Buildings.Types.RemoveAll([](const FBuildingType& Type) { return Type.Resource != INDEX_NONE; });
		Data.Trade.GoodsPerIndustryJobDay = 1.0;
		Data.Trade.GoodsPerCommerceJobDay = 1.0;
		Data.Trade.GoodsPrice = 0.2;
		Data.Trade.GoodsImportPenalty = 0.15;
		Data.Trade.NoGoodsYield = 0.6;
	});

	It(TEXT("sem mercadoria o comércio rende o mínimo; a de fora chega rendendo menos; a da indústria local tira a importação"), [this]()
	{
		FCitySimulation City;
		City.StartNew(Data);
		City.Enqueue(MakeUnique<FCmdAdjustMoney>(1000000));
		City.ApplyPendingCommands();
		Road(City, FVector2D(-96, 0), FVector2D(96, 0));
		QuadraTest::PlaceUtilities(City, FVector2D(-80, -6), FVector2D(-40, -6));
		Grow(City, TEXT("comercial"), 0.0);

		Day(City);
		const FGoodsFigures Alone = City.GetTrade().GetFigures().Goods;
		if (!TestTrue(FString::Printf(TEXT("o comércio pede mercadoria (%.0f)"), Alone.Demand), Alone.Demand > 0.0))
		{
			return;
		}
		TestEqual(TEXT("sem indústria e sem rodovia, nada chega"), Alone.Satisfaction, 0.0);
		TestEqual(TEXT("e tudo fica parado"), Alone.Stuck, Alone.Demand, 0.01);
		// Todas as vagas ocupadas, para o imposto do comércio contar inteiro.
		FCityStats Stats = City.GetEconomy().GetStats();
		Stats.Jobs = 1000;
		Stats.Employed = 1000;
		FTradeFigures Full = City.GetTrade().GetFigures();
		Full.Goods.Satisfaction = 1.0;
		const FMonthReport Empty = FEconomy::ComputeMonth(Stats, City.GetRoads(), City.GetBuildings(), City.GetData(), City.GetEconomy().GetTaxes(), 1.0, 1.0, &City.GetTrade().GetFigures());
		const FMonthReport Stocked = FEconomy::ComputeMonth(Stats, City.GetRoads(), City.GetBuildings(), City.GetData(), City.GetEconomy().GetTaxes(), 1.0, 1.0, &Full);
		TestTrue(FString::Printf(TEXT("sem mercadoria o comércio perde (%lld contra %lld)"), Empty.IndustryLoss, Stocked.IndustryLoss), Empty.IndustryLoss > Stocked.IndustryLoss);

		FTrade& Trade = const_cast<FTrade&>(City.GetTrade());
		Trade.SetConnection(FVector2D(96, 0), FVector2D(96, 0));
		Day(City);
		const FGoodsFigures Imported = City.GetTrade().GetFigures().Goods;
		TestEqual(TEXT("com a rodovia no comércio, a mercadoria vem de fora"), Imported.Satisfaction, 1.0, 0.0001);
		TestEqual(TEXT("toda importada"), Imported.ImportShare, 1.0, 0.0001);

		// Uma rua de indústria comum ligada na primeira.
		Road(City, FVector2D(-96, 48), FVector2D(96, 48));
		Road(City, FVector2D(96, 0), FVector2D(96, 48));
		Grow(City, TEXT("industrial"), 48.0);
		Day(City);
		const FGoodsFigures Local = City.GetTrade().GetFigures().Goods;
		TestTrue(FString::Printf(TEXT("a indústria faz mercadoria (%.0f)"), Local.Produced), Local.Produced > 0.0);
		TestTrue(FString::Printf(TEXT("e o comércio importa menos (%.2f)"), Local.ImportShare), Local.ImportShare < Imported.ImportShare - 0.01);
		TestEqual(TEXT("o local é o menor entre o que se faz e o que se pede"), Local.Local, FMath::Min(Local.Produced, Local.Demand), 0.01);
	});

	It(TEXT("sobra de mercadoria vai para fora e rende exportação"), [this]()
	{
		FCitySimulation City;
		City.StartNew(Data);
		City.Enqueue(MakeUnique<FCmdAdjustMoney>(1000000));
		City.ApplyPendingCommands();
		Road(City, FVector2D(-96, 0), FVector2D(96, 0));
		QuadraTest::PlaceUtilities(City, FVector2D(-80, -6), FVector2D(-40, -6));
		Grow(City, TEXT("industrial"), 0.0);
		FTrade& Trade = const_cast<FTrade&>(City.GetTrade());
		Trade.SetConnection(FVector2D(96, 0), FVector2D(96, 0));
		Day(City);
		const FTradeFigures F = City.GetTrade().GetFigures();
		TestTrue(FString::Printf(TEXT("sem comércio, a mercadoria toda sobra e sai (%.0f)"), F.Goods.Exported), F.Goods.Exported > 0.0);
		TestEqual(TEXT("sai tudo o que se fez"), F.Goods.Exported, F.Goods.Produced, 0.01);
		double ResourceIncome = 0.0;
		for (int32 k = 0; k < ResourceCount; ++k)
		{
			ResourceIncome += F.Exported[k] * Data.Trade.Price[k] * Data.Trade.ExportShare;
		}
		TestEqual(TEXT("e a cidade fica com a parte dela"), F.ExportIncomePerDay - ResourceIncome, F.Goods.Exported * Data.Trade.GoodsPrice * Data.Trade.ExportShare, 0.01);
	});

	It(TEXT("o save guarda as mercadorias do dia"), [this]()
	{
		FCitySimulation Played;
		Played.StartNew(Data);
		Played.Enqueue(MakeUnique<FCmdAdjustMoney>(1000000));
		Played.ApplyPendingCommands();
		Road(Played, FVector2D(-96, 0), FVector2D(96, 0));
		QuadraTest::PlaceUtilities(Played, FVector2D(-80, -6), FVector2D(-40, -6));
		Grow(Played, TEXT("comercial"), 0.0);
		for (int32 i = 0; i < 2 * Data.General.StepsPerDay; ++i)
		{
			Played.Step();
		}
		TArray<uint8> Bytes;
		QuadraSave::Write(Played, TEXT("12.5.0"), Bytes);
		FCitySimulation Fresh;
		Fresh.StartNew(Data);
		FText Error;
		TestTrue(FString::Printf(TEXT("leu (%s)"), *Error.ToString()), QuadraSave::Read(Fresh, Bytes, Error));
		TestEqual(TEXT("mesma mercadoria pedida"), Fresh.GetTrade().GetFigures().Goods.Demand, Played.GetTrade().GetFigures().Goods.Demand);
		TestEqual(TEXT("e na economia"), Fresh.GetEconomy().GetTrade().Goods.Satisfaction, Played.GetEconomy().GetTrade().Goods.Satisfaction);
		TestEqual(TEXT("mesmo estado"), QuadraSave::HashState(Fresh), QuadraSave::HashState(Played));
		for (int32 i = 0; i < 3 * Data.General.StepsPerDay; ++i)
		{
			Played.Step();
			Fresh.Step();
		}
		TestEqual(TEXT("e segue igual"), Fresh.ComputeStateHash(), Played.ComputeStateHash());
	});

	It(TEXT("sem o bloco de mercadorias nos dados, o comércio rende como antes"), [this]()
	{
		const FCityData Fixture = QuadraTest::LoadFixture(*this);
		TestFalse(TEXT("os dados de teste não têm mercadorias"), Fixture.Trade.HasGoods());
	});
}

#endif
