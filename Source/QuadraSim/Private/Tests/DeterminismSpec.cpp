#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySimulation.h"

BEGIN_DEFINE_SPEC(FQuadraDeterminismSpec, "Quadra.Sim.Determinism", QUADRA_TEST_FLAGS)
	FCityData Data;

	/** Mil passos com comandos sorteados pela própria simulação. */
	uint32 RunScenario(int32 Seed)
	{
		FCityData Seeded = Data;
		Seeded.General.Seed = Seed;
		FCitySimulation Sim;
		Sim.StartNew(Seeded);
		for (int32 i = 0; i < 1000; ++i)
		{
			if (i % 50 == 0)
			{
				Sim.Enqueue(MakeUnique<FCmdAdjustMoney>(Sim.GetRandom().RandRange(-100, 100) | 1));
			}
			Sim.ApplyPendingCommands();
			Sim.Step();
		}
		return Sim.ComputeStateHash();
	}
END_DEFINE_SPEC(FQuadraDeterminismSpec)

void FQuadraDeterminismSpec::Define()
{
	BeforeEach([this]() { Data = QuadraTest::LoadFixture(*this); });

	It(TEXT("mesma semente e mesmos comandos dão o mesmo estado"), [this]()
	{
		TestEqual(TEXT("duas rodadas"), RunScenario(7), RunScenario(7));
	});

	It(TEXT("semente diferente muda o resultado"), [this]()
	{
		TestNotEqual(TEXT("sementes 7 e 8"), RunScenario(7), RunScenario(8));
	});

	It(TEXT("o estado depende dos passos, não dos quadros"), [this]()
	{
		FCitySimulation Direct;
		Direct.StartNew(Data);
		for (int32 i = 0; i < 200; ++i)
		{
			Direct.Step();
		}

		// Quadros de duração irregular, como num jogo de verdade, até dar os mesmos 200 passos.
		FCitySimulation ByFrames;
		ByFrames.StartNew(Data);
		FRandomStream Frames(99);
		while (ByFrames.GetClock().GetStepIndex() < 200)
		{
			const int64 Missing = 200 - ByFrames.GetClock().GetStepIndex();
			const double Frame = FMath::Min(Frames.FRandRange(0.004, 0.04), Missing * Data.General.StepSeconds);
			ByFrames.Advance(Frame);
		}
		TestEqual(TEXT("passos"), ByFrames.GetClock().GetStepIndex(), int64(200));
		TestEqual(TEXT("hash"), ByFrames.ComputeStateHash(), Direct.ComputeStateHash());
	});
}

#endif
