#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySave.h"
#include "CitySimulation.h"
#include "Services.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"

/**
 * Performance probe (outside the normal suite: filter QuadraDiag). Runs whole days of the robot's big city step by
 * step and reports the slowest steps of the day, the time per section and the hash of the final state. The hash must
 * stay the same after any change that is only supposed to be faster. -QuadraDays=90 -QuadraSave=<path>.
 */
BEGIN_DEFINE_SPEC(FQuadraDayTimingSpec, "QuadraDiag.Dia", QUADRA_TEST_FLAGS)
END_DEFINE_SPEC(FQuadraDayTimingSpec)

void FQuadraDayTimingSpec::Define()
{
	It(TEXT("tempo de cada passo do dia na cidade grande do robô"), [this]()
	{
		FString Path = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("QuadraRobo"), TEXT("atual"), TEXT("grande-sandbox.quadra"));
		FParse::Value(FCommandLine::Get(), TEXT("QuadraSave="), Path);
		int32 Days = 90;
		FParse::Value(FCommandLine::Get(), TEXT("QuadraDays="), Days);
		FCitySimulation Sim;
		FCityData Data;
		TArray<FString> Errors;
		if (!FCityData::LoadFromDirectory(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")), Data, Errors))
		{
			AddError(FString::Join(Errors, TEXT(" | ")));
			return;
		}
		Sim.StartNew(Data);
		FText Error;
		if (!QuadraSave::LoadFromFile(Sim, Path, Error))
		{
			AddError(FString::Printf(TEXT("%s: %s"), *Path, *Error.ToString()));
			return;
		}
		const int32 PerDay = Sim.GetClock().GetStepsPerDay();
		TArray<TArray<double>> StepMs;
		StepMs.SetNum(PerDay);
		using FProfile = FCitySimulation::FDayProfile;
		TArray<double> Section[FProfile::Count];
		TArray<double> Service[6];
		for (int32 i = 0; i < Days * PerDay; ++i)
		{
			const double Start = FPlatformTime::Seconds();
			Sim.Step();
			const int32 At = Sim.GetClock().GetStepInDay();
			StepMs[At].Add((FPlatformTime::Seconds() - Start) * 1000.0);
			if (At == PerDay - 2)
			{
				for (int32 p = 0; p < 6; ++p)
				{
					Service[p].Add(Sim.GetServices().GetUpdateMs()[p]);
				}
			}
			if (At == 0)
			{
				for (int32 s = 0; s < FProfile::Count; ++s)
				{
					Section[s].Add(Sim.GetDayProfile().Ms[s]);
				}
			}
		}
		auto Describe = [](TArray<double> V)
		{
			V.Sort();
			return V.Num() == 0 ? FString(TEXT("-")) : FString::Printf(TEXT("mediana %.2f pior %.2f"), V[V.Num() / 2], V.Last());
		};
		AddInfo(FString::Printf(TEXT("%lld moradores, %d prédios, %d dias"), Sim.GetPopulation(), Sim.GetBuildings().Num(), Days));
		TArray<double> Common;
		for (int32 At = 1; At < PerDay - 2; ++At)
		{
			Common.Append(StepMs[At]);
		}
		AddInfo(TEXT("passo comum: ") + Describe(Common));
		for (const int32 At : { PerDay - 2, PerDay - 1, 0 })
		{
			AddInfo(FString::Printf(TEXT("passo %d do dia: %s"), At, *Describe(StepMs[At])));
		}
		for (int32 s = 0; s < FProfile::Count; ++s)
		{
			AddInfo(FString::Printf(TEXT("  %s: %s"), FProfile::Name(s), *Describe(Section[s])));
		}
		const TCHAR* Parts[6] = { TEXT("montar"), TEXT("rede"), TEXT("atendimento"), TEXT("fechar"), TEXT("utilidade mais lenta"), TEXT("alcance mais lento") };
		for (int32 p = 0; p < 6; ++p)
		{
			AddInfo(FString::Printf(TEXT("  servicos/%s: %s"), Parts[p], *Describe(Service[p])));
		}
		AddInfo(FString::Printf(TEXT("hash do estado: %u"), static_cast<uint32>(QuadraSave::HashState(Sim))));
	});
}

#endif
