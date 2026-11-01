#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySimulation.h"
#include "EconomyCommands.h"
#include "Politics.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "ZoneCommands.h"

/** Crime (ciclo 6): sai de quem mora, a polícia corta, e tira valor e felicidade. */
BEGIN_DEFINE_SPEC(FQuadraCrimeSpec, "Quadra.Sim.Crime", QUADRA_TEST_FLAGS)
END_DEFINE_SPEC(FQuadraCrimeSpec)

void FQuadraCrimeSpec::Define()
{
	It(TEXT("bairro sem polícia tem crime; a delegacia corta, e o valor e a felicidade sobem"), [this]()
	{
		FCityData Data = QuadraTest::LoadFixture(*this);
		// Os dados de teste não têm crime: liga aqui, com os números do Data/.
		Data.LandValue.CrimePerResident[0] = 0.012;
		Data.LandValue.CrimePerResident[1] = 0.007;
		Data.LandValue.CrimePerResident[2] = 0.003;
		Data.LandValue.CrimePerJob = 0.002;
		Data.LandValue.CrimePoliceCut = 0.85;
		Data.LandValue.ValuePerCrime = 2.0;
		Data.Politics.HappinessPerCrime = 0.02;
		FCitySimulation Sim;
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
		const double Without = Sim.GetLandValue().MeanCrime();
		const FVector2D Probe(40, 10);
		const double ValueWithout = Sim.GetLandValue().ValueAt(Probe);
		if (!TestTrue(FString::Printf(TEXT("com moradores e sem polícia há crime (%.3f)"), Without), Without > 0.0))
		{
			return;
		}
		TestTrue(TEXT("a felicidade da casa cai com o crime"),
			FPolitics::HouseHappiness(true, true, 0, 0.0, 0.0, 0, 0.0, Sim.GetData(), 1.0) < FPolitics::HouseHappiness(true, true, 0, 0.0, 0.0, 0, 0.0, Sim.GetData(), 0.0));

		Run(MakeUnique<FCmdPlacePublicBuilding>(FVector2D(40, -6), Data.Services.FindType(TEXT("delegacia"))));
		Sim.RefreshServices();
		const double With = Sim.GetLandValue().MeanCrime();
		TestTrue(FString::Printf(TEXT("a delegacia corta o crime (%.3f -> %.3f)"), Without, With), With < Without * 0.5);
		TestTrue(FString::Printf(TEXT("e o valor do terreno sobe (%.1f -> %.1f)"), ValueWithout, Sim.GetLandValue().ValueAt(Probe)),
			Sim.GetLandValue().ValueAt(Probe) > ValueWithout);
	});

	It(TEXT("sem o bloco de crime nos dados, nada muda"), [this]()
	{
		const FCityData Data = QuadraTest::LoadFixture(*this);
		TestEqual(TEXT("os dados de teste não têm crime"), Data.LandValue.CrimePerResident[0], 0.0);
		TestEqual(TEXT("nem felicidade por crime"), Data.Politics.HappinessPerCrime, 0.0);
	});
}

#endif
