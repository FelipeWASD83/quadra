#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CityClock.h"

BEGIN_DEFINE_SPEC(FQuadraClockSpec, "Quadra.Sim.Clock", QUADRA_TEST_FLAGS)
	FCityData Data;
	FCityClock Clock;

	int64 RunFrames(double Seconds, double Fps)
	{
		int64 Total = 0;
		const int32 Frames = FMath::RoundToInt32(Seconds * Fps);
		for (int32 i = 0; i < Frames; ++i)
		{
			Total += Clock.ConsumeRealTime(1.0 / Fps);
		}
		return Total;
	}
END_DEFINE_SPEC(FQuadraClockSpec)

void FQuadraClockSpec::Define()
{
	BeforeEach([this]()
	{
		Data = QuadraTest::LoadFixture(*this);
		Clock = FCityClock();
		Clock.Configure(Data.General);
		Clock.ResetProgress();
	});

	Describe(TEXT("velocidades"), [this]()
	{
		It(TEXT("em 1x roda 20 passos por segundo real"), [this]()
		{
			Clock.SetSpeedIndex(Clock.FindSpeed(TEXT("1x")));
			const int64 Steps = RunFrames(10.0, 60.0);
			TestTrue(FString::Printf(TEXT("10 s em 1x deram %lld passos (esperado 200)"), Steps), Steps >= 199 && Steps <= 200);
		});

		It(TEXT("2x e 4x multiplicam os passos"), [this]()
		{
			Clock.SetSpeedIndex(Clock.FindSpeed(TEXT("2x")));
			const int64 Double = RunFrames(10.0, 60.0);
			TestTrue(FString::Printf(TEXT("2x deu %lld (esperado 400)"), Double), Double >= 399 && Double <= 400);

			Clock.SetSpeedIndex(Clock.FindSpeed(TEXT("4x")));
			const int64 Quadruple = RunFrames(10.0, 60.0);
			TestTrue(FString::Printf(TEXT("4x deu %lld (esperado 800)"), Quadruple), Quadruple >= 799 && Quadruple <= 800);
		});

		It(TEXT("o número de passos não depende do framerate"), [this]()
		{
			Clock.SetSpeedIndex(Clock.FindSpeed(TEXT("1x")));
			const int64 At30 = RunFrames(10.0, 30.0);
			const int64 At144 = RunFrames(10.0, 144.0);
			TestTrue(FString::Printf(TEXT("30 fps deu %lld, 144 fps deu %lld"), At30, At144), FMath::Abs(At30 - At144) <= 1 && At30 >= 199);
		});

		It(TEXT("pausa não anda nem mexe na interpolação"), [this]()
		{
			Clock.SetSpeedIndex(Clock.FindSpeed(TEXT("1x")));
			Clock.ConsumeRealTime(0.02);
			const double Alpha = Clock.GetAlpha();
			Clock.SetSpeedIndex(Clock.FindPauseSpeed());
			TestTrue(TEXT("está pausado"), Clock.IsPaused());
			TestEqual(TEXT("passos em 10 s pausado"), RunFrames(10.0, 60.0), int64(0));
			TestEqual(TEXT("alpha parado"), Clock.GetAlpha(), Alpha);
		});

		It(TEXT("índice de velocidade inválido é ignorado"), [this]()
		{
			const int32 Before = Clock.GetSpeedIndex();
			Clock.SetSpeedIndex(99);
			Clock.SetSpeedIndex(-1);
			TestEqual(TEXT("velocidade"), Clock.GetSpeedIndex(), Before);
		});
	});

	Describe(TEXT("calendário"), [this]()
	{
		It(TEXT("vira o dia a cada passos_por_dia, atravessando o mês"), [this]()
		{
			int32 DayChanges = 0;
			for (int32 i = 0; i < 9; ++i)
			{
				DayChanges += Clock.CompleteStep() ? 1 : 0;
			}
			TestEqual(TEXT("9 passos ainda no primeiro dia"), DayChanges, 0);
			TestTrue(TEXT("o 10º passo vira o dia"), Clock.CompleteStep());
			TestEqual(TEXT("dia 1 é 31/01"), Clock.GetDate(), FDateTime(2031, 1, 31));
			for (int32 i = 0; i < 10; ++i)
			{
				Clock.CompleteStep();
			}
			TestEqual(TEXT("dia 2 é 01/02"), Clock.GetDate(), FDateTime(2031, 2, 1));
			TestEqual(TEXT("passo"), Clock.GetStepIndex(), int64(20));
		});
	});

	Describe(TEXT("hora do dia"), [this]()
	{
		It(TEXT("a luz dá a volta em passos_por_ciclo_de_luz, sem depender do calendário"), [this]()
		{
			FGeneralConfig General = Data.General;
			General.LightCycleSteps = 240;
			General.StartHour = 9.0;
			Clock = FCityClock();
			Clock.Configure(General);
			TestEqual(TEXT("começa na hora inicial"), Clock.GetHourOfDay(), 9.0, 1e-9);
			for (int32 i = 0; i < 120; ++i)
			{
				Clock.CompleteStep();
			}
			TestEqual(TEXT("meio ciclo depois são 21 h"), Clock.GetHourOfDay(), 21.0, 1e-9);
			TestEqual(TEXT("a interpolação anda entre passos"), Clock.GetHourOfDay(0.5), 21.05, 1e-9);
			for (int32 i = 0; i < 120; ++i)
			{
				Clock.CompleteStep();
			}
			TestEqual(TEXT("um ciclo inteiro volta à hora inicial"), Clock.GetHourOfDay(), 9.0, 1e-9);
		});
	});

	Describe(TEXT("limite por quadro"), [this]()
	{
		It(TEXT("corta o excesso, avisa o atraso e volta ao normal"), [this]()
		{
			Clock.SetSpeedIndex(Clock.FindSpeed(TEXT("4x")));
			const int32 Steps = Clock.ConsumeRealTime(10.0);
			TestEqual(TEXT("passos num quadro de 10 s"), Steps, Data.General.MaxStepsPerFrame);
			TestTrue(TEXT("marcou atraso"), Clock.IsLagging());
			TestEqual(TEXT("passos descartados"), Clock.GetDroppedStepsTotal(), int64(800 - Data.General.MaxStepsPerFrame));

			const int32 Next = Clock.ConsumeRealTime(1.0 / 60.0);
			TestEqual(TEXT("quadro normal depois"), Next, 1);
			TestFalse(TEXT("atraso some no quadro seguinte"), Clock.IsLagging());
		});
	});
}

#endif
