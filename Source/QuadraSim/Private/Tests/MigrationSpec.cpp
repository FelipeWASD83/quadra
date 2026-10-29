#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySimulation.h"
#include "EconomyCommands.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "Trade.h"
#include "ZoneCommands.h"

/**
 * Migração e conexões externas (M10). Nos dados de teste a migração é quase
 * livre (sem conexão passa qualquer um, ninguém vai embora), para os testes
 * antigos encherem as casas como antes; cada teste aqui aperta o que precisa.
 */
BEGIN_DEFINE_SPEC(FQuadraMigrationSpec, "Quadra.Sim.Migration", QUADRA_TEST_FLAGS)
	FCityData Data;

	/** Rua, energia e água e casas vazias dos dois lados. */
	void BuildHomes(FCitySimulation& City)
	{
		City.Enqueue(MakeUnique<FCmdAdjustMoney>(10000000));
		FRoadRequest Request;
		Request.From = FVector2D(-96, 0);
		Request.To = FVector2D(96, 0);
		City.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		City.ApplyPendingCommands();
		QuadraTest::PlaceUtilities(City, FVector2D(-80, -6), FVector2D(-40, -6));
		const int32 Homes = City.GetData().Zones.FindType(TEXT("residencial"));
		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-100, 1), FVector2D(100, 40)), Homes));
		City.Enqueue(MakeUnique<FCmdGrowBuildings>(40, Homes));
		City.ApplyPendingCommands();
		City.RefreshServices();
	}

	void Days(FCitySimulation& City, int32 Count)
	{
		for (int32 i = 0; i < Count * City.GetData().General.StepsPerDay; ++i)
		{
			City.Step();
		}
	}

	int64 Residents(const FCitySimulation& City) const
	{
		int64 Total = 0;
		City.GetBuildings().ForEach([&Total](int32, const FBuilding& B) { Total += B.IsPublic() ? 0 : B.Occupants; });
		return Total;
	}
END_DEFINE_SPEC(FQuadraMigrationSpec)

void FQuadraMigrationSpec::Define()
{
	BeforeEach([this]()
	{
		Data = QuadraTest::LoadFixture(*this);
	});

	It(TEXT("sem conexão ninguém chega"), [this]()
	{
		Data.Economy.NoConnectionMigrationPerDay = 0.0;
		FCitySimulation City;
		City.StartNew(Data);
		BuildHomes(City);
		Days(City, 10);
		TestTrue(TEXT("tem casa vazia"), City.GetBuildings().Num() > 2);
		TestEqual(TEXT("ninguém mora"), Residents(City), int64(0));
		TestEqual(TEXT("capacidade zero"), City.GetEconomy().GetMigration().Capacity, 0.0);
	});

	It(TEXT("a vazão para no limite das conexões"), [this]()
	{
		Data.Economy.NoConnectionMigrationPerDay = 7.0;
		FCitySimulation City;
		City.StartNew(Data);
		BuildHomes(City);
		Days(City, 1);
		TestEqual(TEXT("um dia: sete chegam"), Residents(City), int64(7));
		Days(City, 3);
		TestEqual(TEXT("quatro dias: 28"), Residents(City), int64(28));
		TestEqual(TEXT("o dia conta quem chegou"), City.GetEconomy().GetMigration().Arrived, 7);
	});

	It(TEXT("conexão externa soma gente e carga"), [this]()
	{
		Data.Economy.NoConnectionMigrationPerDay = 0.0;
		FCitySimulation City;
		City.StartNew(Data);
		BuildHomes(City);
		const int32 Heliport = City.GetData().Services.FindType(TEXT("heliporto"));
		City.Enqueue(MakeUnique<FCmdPlacePublicBuilding>(FVector2D(40, -6), Heliport));
		City.ApplyPendingCommands();
		City.RefreshServices();
		Days(City, 1);
		const double PerDay = City.GetData().Services.Types[Heliport].MigrationPerDay;
		TestEqual(TEXT("a capacidade é a do heliporto"), City.GetEconomy().GetMigration().Capacity, PerDay);
		TestEqual(FString::Printf(TEXT("chegam até %.0f por dia"), PerDay), Residents(City), static_cast<int64>(PerDay));

		// O porto só na beira da água (os dados de teste são secos).
		const FCommandResult Port = FCmdPlacePublicBuilding(FVector2D(8, -6), City.GetData().Services.FindType(TEXT("porto"))).Validate(City);
		TestFalse(TEXT("porto longe da água é recusado"), Port.bOk);
		TestTrue(FString::Printf(TEXT("motivo fala da água (%s)"), *Port.Reason.ToString()), Port.Reason.ToString().Contains(TEXT("beira")));

		// Carga: sem rodovia, a capacidade das conexões liga o comércio sozinha.
		FCityData Trade = City.GetData();
		Trade.Trade.bEnabled = true;
		FTrade& Goods = const_cast<FTrade&>(City.GetTrade());
		Goods.DailyUpdate(City.GetBuildingsMutable(), City.GetZones(), City.GetRoads(), Trade, 1.0, 200.0);
		TestTrue(TEXT("com capacidade de fora, o comércio liga"), Goods.GetFigures().bConnected);
	});

	It(TEXT("cidade infeliz perde gente e para de receber"), [this]()
	{
		FCitySimulation City;
		City.StartNew(Data);
		BuildHomes(City);
		City.Enqueue(MakeUnique<FCmdAddResidents>(100000));
		City.ApplyPendingCommands();
		const int64 Full = Residents(City);
		TestTrue(TEXT("casas cheias"), Full > 50);
		FCityData Sad = City.GetData();
		Sad.Economy.MigrationHappyMin = 0.95;
		Sad.Economy.MigrationHappyFull = 1.0;
		Sad.Economy.LeaveBelowHappiness = 0.95;
		Sad.Economy.LeavePerDay = 0.05;
		City.ReplaceData(Sad);
		Days(City, 10);
		const int64 After = Residents(City);
		TestTrue(FString::Printf(TEXT("infeliz, a cidade encolhe (%lld para %lld)"), Full, After), After < Full);
		TestEqual(TEXT("e ninguém chega"), City.GetEconomy().GetMigration().Arrived, 0);
		TestTrue(TEXT("e alguém saiu hoje"), City.GetEconomy().GetMigration().Left > 0);
	});
}

#endif
