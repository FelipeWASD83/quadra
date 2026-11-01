#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySimulation.h"
#include "EconomyCommands.h"
#include "Politics.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "ZoneCommands.h"

/** Doença (ciclo 8): sai da base, da poluição e do ruído; a saúde corta, e tira felicidade. */
BEGIN_DEFINE_SPEC(FQuadraDiseaseSpec, "Quadra.Sim.Doenca", QUADRA_TEST_FLAGS)
END_DEFINE_SPEC(FQuadraDiseaseSpec)

namespace
{
	/** Os dados de teste não têm doença: liga com os números do Data/. */
	void EnableDisease(FCityData& Data)
	{
		Data.LandValue.SickBase = 0.02;
		Data.LandValue.SickPerPollution = 0.03;
		Data.LandValue.SickPerNoise = 0.02;
		Data.LandValue.SickMax = 0.6;
		Data.LandValue.SickHealthCut = 0.8;
		Data.LandValue.SickHappiness = 0.35;
	}

	/** Uma rua de 400 m com as utilidades e um bairro cheio de moradores. */
	void BuildNeighborhood(FCitySimulation& Sim, const FCityData& Data)
	{
		Sim.StartNew(Data);
		Sim.AddMoney(1000000000);
		auto Run = [&Sim](TUniquePtr<FCityCommand> Command)
		{
			Sim.Enqueue(MoveTemp(Command));
			Sim.ApplyPendingCommands();
		};
		FRoadRequest Request;
		Request.From = FVector2D(-200, 0);
		Request.To = FVector2D(200, 0);
		Run(MakeUnique<FCmdBuildRoad>(Request));
		QuadraTest::PlaceUtilities(Sim, FVector2D(-180, -6), FVector2D(-140, -6));
		Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-120, 0), FVector2D(200, 40)), 0));
		Run(MakeUnique<FCmdGrowBuildings>(100, 0));
		Run(MakeUnique<FCmdAddResidents>(100000));
		Sim.RefreshServices();
	}
}

void FQuadraDiseaseSpec::Define()
{
	It(TEXT("bairro sem posto tem doentes; o posto de saúde corta, e a felicidade cai com a doença"), [this]()
	{
		FCityData Data = QuadraTest::LoadFixture(*this);
		EnableDisease(Data);
		FCitySimulation Sim;
		BuildNeighborhood(Sim, Data);
		const double Without = Sim.GetLandValue().MeanSick();
		if (!TestTrue(FString::Printf(TEXT("com moradores e sem posto há doentes (%.3f)"), Without), Without >= Data.LandValue.SickBase))
		{
			return;
		}
		TestTrue(TEXT("a doença nunca passa do teto"), Without <= Data.LandValue.SickMax);
		TestTrue(TEXT("a felicidade da casa cai com a doença"),
			FPolitics::HouseHappiness(true, true, 0, 0.0, 0.0, 0, 0.0, Sim.GetData(), 0.0, 0.2) < FPolitics::HouseHappiness(true, true, 0, 0.0, 0.0, 0, 0.0, Sim.GetData(), 0.0, 0.0));

		Sim.Enqueue(MakeUnique<FCmdPlacePublicBuilding>(FVector2D(40, -6), Data.Services.FindType(TEXT("posto_saude"))));
		Sim.ApplyPendingCommands();
		Sim.RefreshServices();
		const double With = Sim.GetLandValue().MeanSick();
		TestTrue(FString::Printf(TEXT("o posto de saúde corta a doença (%.3f -> %.3f)"), Without, With), With < Without * 0.6);
	});

	It(TEXT("abaixo da população mínima (a vila, que ainda não paga posto) ninguém adoece"), [this]()
	{
		FCityData Data = QuadraTest::LoadFixture(*this);
		EnableDisease(Data);
		Data.LandValue.SickMinPopulation = 10000000;
		FCitySimulation Sim;
		BuildNeighborhood(Sim, Data);
		TestTrue(TEXT("o bairro tem moradores"), Sim.GetPopulation() > 0);
		TestEqual(TEXT("e nenhum doente"), Sim.GetLandValue().MeanSick(), 0.0);
	});

	It(TEXT("sem o bloco de doença nos dados, ninguém fica doente"), [this]()
	{
		const FCityData Data = QuadraTest::LoadFixture(*this);
		TestEqual(TEXT("os dados de teste não têm doença"), Data.LandValue.SickBase, 0.0);
		TestEqual(TEXT("nem felicidade por doença"), Data.LandValue.SickHappiness, 0.0);
	});
}

#endif
