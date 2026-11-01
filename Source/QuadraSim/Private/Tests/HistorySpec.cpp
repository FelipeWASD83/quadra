#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySave.h"
#include "CitySimulation.h"
#include "RoadCommands.h"
#include "ZoneCommands.h"

/** Histórico dos gráficos (ciclo 15): um ponto por mês fechado, no save. */
BEGIN_DEFINE_SPEC(FQuadraHistorySpec, "Quadra.Sim.Historico", QUADRA_TEST_FLAGS)
END_DEFINE_SPEC(FQuadraHistorySpec)

void FQuadraHistorySpec::Define()
{
	It(TEXT("cada mês fechado vira um ponto, e o save guarda os pontos"), [this]()
	{
		const FCityData Data = QuadraTest::LoadFixture(*this);
		FCitySimulation City;
		City.StartNew(Data);
		City.AddMoney(1000000);
		FRoadRequest Request;
		Request.From = FVector2D(-96, 0);
		Request.To = FVector2D(96, 0);
		City.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		QuadraTest::PlaceUtilities(City, FVector2D(-80, -6), FVector2D(-60, -6));
		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-40, 1), FVector2D(90, 40)), Data.Zones.FindType(TEXT("residencial"))));
		City.ApplyPendingCommands();
		TestEqual(TEXT("partida nova sem histórico"), City.GetHistory().GetSamples().Num(), 0);
		for (int32 i = 0; i < 65 * Data.General.StepsPerDay; ++i)
		{
			City.Step();
		}
		const TArray<FHistorySample>& Samples = City.GetHistory().GetSamples();
		if (!TestTrue(FString::Printf(TEXT("dois meses ou mais fechados (%d pontos)"), Samples.Num()), Samples.Num() >= 2))
		{
			return;
		}
		TestEqual(TEXT("o último ponto é o mês fechado do orçamento"), Samples.Last().Month, City.GetEconomy().GetLastMonth().Month);
		TestEqual(TEXT("com a receita dele"), Samples.Last().Income, City.GetEconomy().GetLastMonth().Income());
		TestTrue(TEXT("meses em ordem, sem repetir"), Samples[1].Year * 12 + Samples[1].Month > Samples[0].Year * 12 + Samples[0].Month);

		TArray<uint8> Bytes;
		QuadraSave::Write(City, TEXT("12.10.0"), Bytes);
		FCitySimulation Loaded;
		Loaded.StartNew(Data);
		FText Error;
		TestTrue(FString::Printf(TEXT("leu (%s)"), *Error.ToString()), QuadraSave::Read(Loaded, Bytes, Error));
		TestEqual(TEXT("os mesmos pontos depois de carregar"), Loaded.GetHistory().GetSamples().Num(), Samples.Num());
		TestEqual(TEXT("mesmo estado"), QuadraSave::HashState(Loaded), QuadraSave::HashState(City));
	});

	It(TEXT("o mesmo mês duas vezes troca o ponto, e o histórico tem teto"), [this]()
	{
		FCityHistory History;
		FHistorySample Sample;
		Sample.Year = 2030;
		Sample.Month = 1;
		Sample.Population = 10;
		History.Add(Sample);
		Sample.Population = 20;
		History.Add(Sample);
		TestEqual(TEXT("um ponto só"), History.GetSamples().Num(), 1);
		TestEqual(TEXT("com o valor novo"), History.GetSamples()[0].Population, static_cast<int64>(20));
		for (int32 i = 0; i < FCityHistory::MaxSamples + 10; ++i)
		{
			Sample.Year = 2031 + i / 12;
			Sample.Month = i % 12 + 1;
			History.Add(Sample);
		}
		TestEqual(TEXT("no máximo o teto"), History.GetSamples().Num(), FCityHistory::MaxSamples);
	});
}

#endif
