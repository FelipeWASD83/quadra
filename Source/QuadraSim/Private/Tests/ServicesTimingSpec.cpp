#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySave.h"
#include "CitySimulation.h"
#include "Services.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"

/**
 * Sonda de desempenho (fora da suíte normal: filtro QuadraDiag). Carrega a cidade grande do jogador-robô
 * (Saved/QuadraRobo/atual/grande-sandbox.quadra, ou o -QuadraSaveServicos=) e mede o cálculo de serviços, por parte.
 */
BEGIN_DEFINE_SPEC(FQuadraServicesTimingSpec, "QuadraDiag.Servicos", QUADRA_TEST_FLAGS)
END_DEFINE_SPEC(FQuadraServicesTimingSpec)

void FQuadraServicesTimingSpec::Define()
{
	It(TEXT("tempo do cálculo de serviços na cidade grande do robô"), [this]()
	{
		FString Path = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("QuadraRobo"), TEXT("atual"), TEXT("grande-sandbox.quadra"));
		FParse::Value(FCommandLine::Get(), TEXT("QuadraSaveServicos="), Path);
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
		double Parts[6] = {};
		double Total = 0.0;
		constexpr int32 Runs = 5;
		for (int32 i = 0; i < Runs; ++i)
		{
			const double Start = FPlatformTime::Seconds();
			Sim.RefreshServices();
			Total += (FPlatformTime::Seconds() - Start) * 1000.0;
			for (int32 p = 0; p < 6; ++p)
			{
				Parts[p] += Sim.GetServices().GetUpdateMs()[p];
			}
		}
		AddInfo(FString::Printf(TEXT("%lld moradores, %d prédios: RefreshServices %.1f ms; Update: montar %.1f, rede %.1f, atendimento %.1f (utilidade %.1f, alcance %.1f), fechar %.1f"),
			Sim.GetPopulation(), Sim.GetBuildings().Num(), Total / Runs, Parts[0] / Runs, Parts[1] / Runs, Parts[2] / Runs, Parts[4] / Runs, Parts[5] / Runs, Parts[3] / Runs));
	});
}

#endif
