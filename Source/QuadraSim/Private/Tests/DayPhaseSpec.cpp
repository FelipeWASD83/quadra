#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySave.h"
#include "CitySimulation.h"
#include "EconomyCommands.h"
#include "RoadCommands.h"
#include "ZoneCommands.h"

/** P1 (01/11/2026): o dia em fases (duas antes da virada, o resto nela) e o save no meio delas. */
BEGIN_DEFINE_SPEC(FQuadraDayPhaseSpec, "Quadra.Sim.FasesDoDia", QUADRA_TEST_FLAGS)
END_DEFINE_SPEC(FQuadraDayPhaseSpec)

void FQuadraDayPhaseSpec::Define()
{
	It(TEXT("os serviços e o valor saem antes da virada, o dia fica pronto nela, e o save no meio continua igual"), [this]()
	{
		const FCityData Data = QuadraTest::LoadFixture(*this);
		FCitySimulation City;
		City.StartNew(Data);
		City.AddMoney(1000000);
		FRoadRequest Request;
		Request.From = FVector2D(-96, 0);
		Request.To = FVector2D(96, 0);
		City.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		QuadraTest::PlaceUtilities(City, FVector2D(-80, -6), FVector2D(-40, -6));
		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-20, 1), FVector2D(90, 40)), Data.Zones.FindType(TEXT("residencial"))));
		City.ApplyPendingCommands();
		// Até o último passo do dia: os serviços (fase 1) e o valor (fase 2) já rodaram, falta a virada.
		while (City.GetClock().GetStepInDay() != Data.General.StepsPerDay - 1)
		{
			City.Step();
		}
		TestEqual(TEXT("no último passo do dia, falta a virada (fases 3 e 4)"), City.GetDayPhase(), 3);

		TArray<uint8> Bytes;
		QuadraSave::Write(City, TEXT("12.15.0"), Bytes);
		FCitySimulation Loaded;
		Loaded.StartNew(Data);
		FText Error;
		TestTrue(FString::Printf(TEXT("leu (%s)"), *Error.ToString()), QuadraSave::Read(Loaded, Bytes, Error));
		TestEqual(TEXT("a fase pendente veio no save"), Loaded.GetDayPhase(), 3);
		TestEqual(TEXT("mesmo estado"), QuadraSave::HashState(Loaded), QuadraSave::HashState(City));

		Loaded.Step();
		TestEqual(TEXT("o save do meio carrega e fecha o dia na virada"), Loaded.GetDayPhase(), 0);

		// O save do jogo assenta o dia antes de gravar, e aí a cidade lida segue igual à que continuou.
		City.SettleDay();
		TestEqual(TEXT("assentado, sem fase pendente"), City.GetDayPhase(), 0);
		QuadraSave::Write(City, TEXT("12.15.0"), Bytes);
		FCitySimulation Settled;
		Settled.StartNew(Data);
		TestTrue(TEXT("leu o assentado"), QuadraSave::Read(Settled, Bytes, Error));
		for (int32 i = 0; i < 3 * Data.General.StepsPerDay; ++i)
		{
			City.Step();
			Settled.Step();
		}
		TestEqual(TEXT("e as duas cidades seguem iguais"), Settled.ComputeStateHash(), City.ComputeStateHash());
	});
}

#endif
