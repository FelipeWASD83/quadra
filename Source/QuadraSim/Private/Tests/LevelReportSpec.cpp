#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySimulation.h"
#include "RoadCommands.h"
#include "ZoneCommands.h"

/** O que falta para subir (ciclo 14): o painel do prédio lê isto, a mesma conta da subida de nível. */
BEGIN_DEFINE_SPEC(FQuadraLevelReportSpec, "Quadra.Sim.RelatorioDeNivel", QUADRA_TEST_FLAGS)
	int32 FirstHouse(const FCitySimulation& City) const
	{
		int32 Found = INDEX_NONE;
		City.GetBuildings().ForEach([&Found](int32 Index, const FBuilding& B) { Found = Found == INDEX_NONE && !B.IsPublic() ? Index : Found; });
		return Found;
	}
END_DEFINE_SPEC(FQuadraLevelReportSpec)

void FQuadraLevelReportSpec::Define()
{
	It(TEXT("sem energia e água, falta a rede; com elas, ela sai da lista"), [this]()
	{
		const FCityData Data = QuadraTest::LoadFixture(*this);
		FCitySimulation City;
		City.StartNew(Data);
		City.AddMoney(1000000);
		FRoadRequest Request;
		Request.From = FVector2D(-96, 0);
		Request.To = FVector2D(96, 0);
		City.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		const int32 Housing = Data.Zones.FindType(TEXT("residencial"));
		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-40, 1), FVector2D(90, 40)), Housing));
		City.Enqueue(MakeUnique<FCmdGrowBuildings>(10, Housing));
		City.ApplyPendingCommands();
		City.RefreshServices();
		const int32 House = FirstHouse(City);
		if (!TestTrue(TEXT("nasceu casa"), House != INDEX_NONE))
		{
			return;
		}
		const FCitySimulation::FLevelReport NoNetwork = City.DescribeLevel(House);
		TestTrue(TEXT("o relatório vale"), NoNetwork.bValid);
		TestEqual(TEXT("nível 1"), NoNetwork.Level, 1);
		TestFalse(TEXT("sem energia"), NoNetwork.bPower);
		TestFalse(TEXT("e não está pronto"), NoNetwork.Ready());

		QuadraTest::PlaceUtilities(City, FVector2D(-80, -6), FVector2D(-60, -6));
		const FCitySimulation::FLevelReport WithNetwork = City.DescribeLevel(House);
		TestTrue(TEXT("com a usina e a estação, tem energia e água"), WithNetwork.bPower && WithNetwork.bWater);
		TestEqual(TEXT("o valor é o da grade"), WithNetwork.Value, City.GetLandValue().BuildingValue(City.GetBuildings().Get(House), Data), 0.001);
		TestEqual(TEXT("e o mínimo é o do nível"), WithNetwork.ValueNeeded, Data.LandValue.LevelMinimum.IsValidIndex(1) ? Data.LandValue.LevelMinimum[1] : 0.0, 0.001);
	});

	It(TEXT("prédio público e índice inválido não têm relatório"), [this]()
	{
		const FCityData Data = QuadraTest::LoadFixture(*this);
		FCitySimulation City;
		City.StartNew(Data);
		TestFalse(TEXT("índice inválido"), City.DescribeLevel(12345).bValid);
	});
}

#endif
