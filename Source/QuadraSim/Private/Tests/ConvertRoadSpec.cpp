#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySimulation.h"
#include "EconomyCommands.h"
#include "RoadCommands.h"
#include "ZoneCommands.h"

/** Converter via no lugar (ciclo 12): troca o tipo do trecho sem demolir; prédios e zona dos lados andam junto. */
BEGIN_DEFINE_SPEC(FQuadraConvertRoadSpec, "Quadra.Sim.ConverterVia", QUADRA_TEST_FLAGS)
	FCityData Data;

	FRoadEdgeId Street(FCitySimulation& City)
	{
		FRoadRequest Request;
		Request.From = FVector2D(-160, 0);
		Request.To = FVector2D(160, 0);
		City.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		City.ApplyPendingCommands();
		return City.GetRoads().FindNearestEdge(FVector2D(0, 0), 5.0);
	}

	int32 CountBuildings(const FCitySimulation& City) const
	{
		int32 Count = 0;
		City.GetBuildings().ForEach([&Count](int32, const FBuilding& B) { Count += B.IsPublic() ? 0 : 1; });
		return Count;
	}
END_DEFINE_SPEC(FQuadraConvertRoadSpec)

void FQuadraConvertRoadSpec::Define()
{
	BeforeEach([this]()
	{
		Data = QuadraTest::LoadFixture(*this);
	});

	It(TEXT("rua vira avenida com os prédios dos lados no lugar, recuados meia diferença de largura"), [this]()
	{
		FCitySimulation City;
		City.StartNew(Data);
		City.AddMoney(1000000);
		const FRoadEdgeId Edge = Street(City);
		if (!TestTrue(TEXT("a rua existe"), Edge.IsSet()))
		{
			return;
		}
		QuadraTest::PlaceUtilities(City, FVector2D(-140, -6), FVector2D(-110, -6));
		const int32 Housing = Data.Zones.FindType(TEXT("residencial"));
		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-80, 1), FVector2D(80, 40)), Housing));
		City.Enqueue(MakeUnique<FCmdGrowBuildings>(40, Housing));
		City.ApplyPendingCommands();
		City.RefreshServices();
		const int32 Before = CountBuildings(City);
		const int32 ZonedBefore = City.GetZones().CountZoned(Housing);
		double MinYBefore = TNumericLimits<double>::Max();
		City.GetBuildings().ForEach([&](int32, const FBuilding& B) { MinYBefore = B.IsPublic() ? MinYBefore : FMath::Min(MinYBefore, B.Center.Y); });
		if (!TestTrue(FString::Printf(TEXT("cresceu (%d prédios)"), Before), Before > 0))
		{
			return;
		}

		const int32 Avenue = Data.Roads.FindType(TEXT("avenida"));
		const FCmdConvertRoad Convert(Edge, Avenue);
		const FCommandResult Check = City.Preview(Convert);
		TestTrue(FString::Printf(TEXT("dá para converter (%s)"), *Check.Reason.ToString()), Check.bOk);
		TestEqual(TEXT("custa a avenida menos o reembolso da rua"), Check.Cost, FCmdConvertRoad::CostOf(City, Edge, Avenue));
		const int64 MoneyBefore = City.GetMoney();
		City.Enqueue(MakeUnique<FCmdConvertRoad>(Edge, Avenue));
		City.ApplyPendingCommands();
		City.RefreshServices();

		TestTrue(TEXT("o trecho é o mesmo e virou avenida"), City.GetRoads().IsAlive(Edge) && City.GetRoads().GetEdge(Edge).Type == Avenue);
		TestEqual(TEXT("o dinheiro saiu"), City.GetMoney(), MoneyBefore - Check.Cost);
		TestEqual(TEXT("nenhum prédio demolido"), CountBuildings(City), Before);
		TestEqual(TEXT("a zona continua pintada"), City.GetZones().CountZoned(Housing), ZonedBefore);
		double MinYAfter = TNumericLimits<double>::Max();
		City.GetBuildings().ForEach([&](int32, const FBuilding& B) { MinYAfter = B.IsPublic() ? MinYAfter : FMath::Min(MinYAfter, B.Center.Y); });
		const double Shift = (Data.Roads.Types[Avenue].WidthM - Data.Roads.Types[Data.Roads.FindType(TEXT("rua"))].WidthM) * 0.5;
		TestEqual(TEXT("os prédios recuaram meia diferença de largura"), MinYAfter - MinYBefore, Shift, 0.01);
		int32 Lost = 0;
		City.GetBuildings().ForEach([&](int32, const FBuilding& B)
		{
			for (const int32 Cell : B.Cells)
			{
				Lost += City.GetZones().IsAlive(Cell) && City.GetZones().GetCell(Cell).Building == INDEX_NONE ? 1 : 0;
			}
		});
		TestEqual(TEXT("e cada prédio está nas células novas"), Lost, 0);

		// E de volta: a rua estreita, os prédios voltam para a beira.
		City.Enqueue(MakeUnique<FCmdConvertRoad>(Edge, Data.Roads.FindType(TEXT("rua"))));
		City.ApplyPendingCommands();
		TestEqual(TEXT("de volta a rua, nenhum prédio demolido"), CountBuildings(City), Before);
	});

	It(TEXT("recusa o mesmo tipo, a rodovia de fora e trecho que não existe"), [this]()
	{
		FCitySimulation City;
		City.StartNew(Data);
		City.AddMoney(1000000);
		const FRoadEdgeId Edge = Street(City);
		TestFalse(TEXT("o mesmo tipo"), City.Preview(FCmdConvertRoad(Edge, City.GetRoads().GetEdge(Edge).Type)).bOk);
		TestFalse(TEXT("virar rodovia de fora"), City.Preview(FCmdConvertRoad(Edge, Data.Roads.FindType(TEXT("rodovia")))).bOk);
		TestFalse(TEXT("trecho que não existe"), City.Preview(FCmdConvertRoad(FRoadEdgeId(), Data.Roads.FindType(TEXT("avenida")))).bOk);
	});

	It(TEXT("rua de mão dupla vira mão única no sentido do desenho, e volta"), [this]()
	{
		FCitySimulation City;
		City.StartNew(Data);
		City.AddMoney(1000000);
		const FRoadEdgeId Edge = Street(City);
		City.Enqueue(MakeUnique<FCmdConvertRoad>(Edge, Data.Roads.FindType(TEXT("rua_mao_unica"))));
		City.ApplyPendingCommands();
		TestEqual(TEXT("mão única de A para B"), City.GetRoads().GetEdge(Edge).Oneway, ERoadOneway::AtoB);
		City.Enqueue(MakeUnique<FCmdConvertRoad>(Edge, Data.Roads.FindType(TEXT("rua"))));
		City.ApplyPendingCommands();
		TestEqual(TEXT("de volta a mão dupla"), City.GetRoads().GetEdge(Edge).Oneway, ERoadOneway::Both);
	});
}

#endif
