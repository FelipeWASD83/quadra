#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySave.h"
#include "CitySimulation.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "ZoneCommands.h"

/** Incêndio (ciclo 7): sem bombeiro o prédio queima até o chão; com bombeiro, apaga; o fogo vai no save. */
BEGIN_DEFINE_SPEC(FQuadraFireSpec, "Quadra.Sim.Fire", QUADRA_TEST_FLAGS)
	TUniquePtr<FCitySimulation> Sim;
	void Build(FCityData& Data, bool bFireStation);
	void Days(int32 Count);
	int32 HousesAlive() const;
END_DEFINE_SPEC(FQuadraFireSpec)

void FQuadraFireSpec::Build(FCityData& Data, bool bFireStation)
{
	Sim = MakeUnique<FCitySimulation>();
	Sim->StartNew(Data);
	Sim->AddMoney(1000000000);
	auto Run = [this](TUniquePtr<FCityCommand> Command)
	{
		Sim->Enqueue(MoveTemp(Command));
		Sim->ApplyPendingCommands();
	};
	FRoadRequest Request;
	Request.From = FVector2D(-200, 0);
	Request.To = FVector2D(200, 0);
	Run(MakeUnique<FCmdBuildRoad>(Request));
	QuadraTest::PlaceUtilities(*Sim, FVector2D(-180, -6), FVector2D(-140, -6));
	if (bFireStation)
	{
		Run(MakeUnique<FCmdPlacePublicBuilding>(FVector2D(40, -6), Data.Services.FindType(TEXT("bombeiros"))));
	}
	Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-120, 0), FVector2D(200, 40)), 0));
	Run(MakeUnique<FCmdGrowBuildings>(100, 0));
	Sim->RefreshServices();
}

void FQuadraFireSpec::Days(int32 Count)
{
	for (int32 i = 0; i < Count * Sim->GetData().General.StepsPerDay; ++i)
	{
		Sim->Step();
	}
}

int32 FQuadraFireSpec::HousesAlive() const
{
	int32 Count = 0;
	Sim->GetBuildings().ForEach([&Count](int32, const FBuilding& B) { Count += B.IsPublic() ? 0 : 1; });
	return Count;
}

void FQuadraFireSpec::Define()
{
	AfterEach([this]() { Sim.Reset(); });

	It(TEXT("sem bombeiro, o prédio pega fogo e queima até o chão"), [this]()
	{
		FCityData Data = QuadraTest::LoadFixture(*this);
		Data.Services.FireChanceUncovered = 1.0;
		Data.Services.FireChanceCovered = 0.0;
		Data.Services.FireDaysToBurn = 3;
		Data.Services.FireSpreadChance = 0.0;
		Build(Data, false);
		const int32 Before = HousesAlive();
		if (!TestTrue(FString::Printf(TEXT("casas na rua (%d)"), Before), Before > 0))
		{
			return;
		}
		Days(1);
		TestEqual(TEXT("no primeiro dia todas pegam fogo"), Sim->GetFireDay().Burning, Before);
		Days(4);
		TestTrue(FString::Printf(TEXT("depois de 3 dias queimando, vão ao chão (%d de %d sobraram)"), HousesAlive(), Before), HousesAlive() < Before);
	});

	It(TEXT("com bombeiro cobrindo, o fogo apaga e o prédio fica"), [this]()
	{
		FCityData Data = QuadraTest::LoadFixture(*this);
		Data.Services.FireChanceUncovered = 0.0;
		Data.Services.FireChanceCovered = 1.0;
		Data.Services.FireDaysToBurn = 3;
		Build(Data, true);
		const int32 Before = HousesAlive();
		int32 Covered = 0;
		Sim->GetBuildings().ForEach([&Covered](int32, const FBuilding& B) { Covered += !B.IsPublic() && B.HasCoverage(static_cast<int32>(EServiceKind::Fire)) ? 1 : 0; });
		if (!TestTrue(FString::Printf(TEXT("o bombeiro cobre casas (%d de %d)"), Covered, Before), Covered > 0))
		{
			return;
		}
		Days(1);
		TestTrue(TEXT("as cobertas pegam fogo"), Sim->GetFireDay().Started > 0);
		Days(1);
		TestTrue(FString::Printf(TEXT("e no dia seguinte o bombeiro apaga (%d)"), Sim->GetFireDay().PutOut), Sim->GetFireDay().PutOut > 0);
		Days(5);
		TestEqual(TEXT("nenhuma casa coberta foi ao chão"), HousesAlive(), Before);
	});

	It(TEXT("o fogo vai no save"), [this]()
	{
		FCityData Data = QuadraTest::LoadFixture(*this);
		Build(Data, false);
		int32 First = INDEX_NONE;
		Sim->GetBuildings().ForEach([&First](int32 Index, const FBuilding& B) { First = First == INDEX_NONE && !B.IsPublic() ? Index : First; });
		if (!TestTrue(TEXT("tem casa"), First != INDEX_NONE))
		{
			return;
		}
		Sim->GetBuildingsMutable().SetFireDays(First, 2);
		TArray<uint8> Bytes;
		QuadraSave::Write(*Sim, TEXT("teste"), Bytes);
		FCitySimulation Loaded;
		Loaded.StartNew(Data);
		FText Error;
		TestTrue(TEXT("carrega"), QuadraSave::Read(Loaded, Bytes, Error));
		TestEqual(TEXT("o fogo voltou do save"), Loaded.GetBuildings().Get(First).FireDays, 2);
		TestEqual(TEXT("o estado voltou igual"), QuadraSave::HashState(Loaded), QuadraSave::HashState(*Sim));
	});
}

#endif
