#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySave.h"
#include "CitySimulation.h"
#include "EconomyCommands.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "ZoneCommands.h"

/** Lixo acumulado (ciclo 18): sem coleta, o prédio conta os dias, fica sujo, perde valor e felicidade. */
BEGIN_DEFINE_SPEC(FQuadraTrashSpec, "Quadra.Sim.Lixo", QUADRA_TEST_FLAGS)
	FCityData Data;

	void Build(FCitySimulation& City)
	{
		City.StartNew(Data);
		City.AddMoney(1000000000);
		FRoadRequest Request;
		Request.From = FVector2D(-200, 0);
		Request.To = FVector2D(200, 0);
		City.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		QuadraTest::PlaceUtilities(City, FVector2D(-180, -6), FVector2D(-120, -6));
		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-100, 1), FVector2D(200, 40)), Data.Zones.FindType(TEXT("residencial"))));
		City.Enqueue(MakeUnique<FCmdGrowBuildings>(100, Data.Zones.FindType(TEXT("residencial"))));
		City.ApplyPendingCommands();
		City.Enqueue(MakeUnique<FCmdAddResidents>(100000));
		City.ApplyPendingCommands();
		City.RefreshServices();
	}

	int32 FirstHouse(const FCitySimulation& City) const
	{
		int32 Found = INDEX_NONE;
		City.GetBuildings().ForEach([&Found](int32 Index, const FBuilding& B) { Found = Found == INDEX_NONE && !B.IsPublic() ? Index : Found; });
		return Found;
	}
END_DEFINE_SPEC(FQuadraTrashSpec)

void FQuadraTrashSpec::Define()
{
	BeforeEach([this]()
	{
		Data = QuadraTest::LoadFixture(*this);
		// Os dados de teste não acumulam lixo: liga aqui, sem população mínima.
		Data.Services.TrashDaysToDirty = 10;
		Data.Services.TrashValue = 12.0;
		Data.Services.TrashHappiness = 0.04;
		Data.Services.TrashMinPopulation = 0;
	});

	It(TEXT("sem coleta o prédio suja em dias, perde valor e felicidade; com coleta volta a zero"), [this]()
	{
		FCitySimulation City;
		Build(City);
		const int32 House = FirstHouse(City);
		if (!TestTrue(TEXT("nasceu casa"), House != INDEX_NONE))
		{
			return;
		}
		const double CleanValue = City.GetLandValue().BuildingValue(City.GetBuildings().Get(House), City.GetData());
		for (int32 i = 0; i < 12 * Data.General.StepsPerDay; ++i)
		{
			City.Step();
		}
		const FBuilding& Dirty = City.GetBuildings().Get(House);
		TestTrue(FString::Printf(TEXT("contou os dias sem coleta (%d)"), Dirty.TrashDays), Dirty.TrashDays >= 10);
		TestEqual(TEXT("sujo de vez"), City.TrashDirtOf(Dirty), 1.0, 0.0001);
		FBuilding Clean = Dirty;
		Clean.TrashDays = 0;
		TestEqual(TEXT("perde o valor do lixo"), City.GetLandValue().BuildingValue(Clean, City.GetData()) - City.GetLandValue().BuildingValue(Dirty, City.GetData()),
			Data.Services.TrashValue, 0.0001);
		TestTrue(FString::Printf(TEXT("vale menos que limpo (%.1f contra %.1f)"), City.GetLandValue().BuildingValue(Dirty, City.GetData()), CleanValue),
			City.GetLandValue().BuildingValue(Dirty, City.GetData()) < CleanValue);

		City.Enqueue(MakeUnique<FCmdPlacePublicBuilding>(FVector2D(40, -6), City.GetData().Services.FindType(TEXT("coleta_lixo"))));
		City.ApplyPendingCommands();
		for (int32 i = 0; i < 2 * Data.General.StepsPerDay; ++i)
		{
			City.Step();
		}
		TestEqual(TEXT("com coleta, o lixo some"), City.GetBuildings().Get(House).TrashDays, 0);
	});

	It(TEXT("o save guarda os dias de lixo, e sem o bloco ninguém suja"), [this]()
	{
		FCitySimulation City;
		Build(City);
		for (int32 i = 0; i < 5 * Data.General.StepsPerDay; ++i)
		{
			City.Step();
		}
		TArray<uint8> Bytes;
		QuadraSave::Write(City, TEXT("12.13.0"), Bytes);
		FCitySimulation Loaded;
		Loaded.StartNew(Data);
		FText Error;
		TestTrue(FString::Printf(TEXT("leu (%s)"), *Error.ToString()), QuadraSave::Read(Loaded, Bytes, Error));
		const int32 House = FirstHouse(City);
		TestEqual(TEXT("mesmos dias de lixo"), Loaded.GetBuildings().Get(House).TrashDays, City.GetBuildings().Get(House).TrashDays);
		TestEqual(TEXT("os dados de teste não acumulam lixo"), QuadraTest::LoadFixture(*this).Services.TrashDaysToDirty, 0);
	});
}

#endif
