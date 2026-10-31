#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySimulation.h"
#include "Robot.h"
#include "Misc/Paths.h"

/**
 * Jogador-robô do ciclo de melhoria (fora da suíte normal: filtro QuadraRobo). Cada cenário joga os anos dele com
 * os dados de verdade e grava CSV mensal, resumo e save em Saved/QuadraRobo/atual; o Ferramentas/robo.ps1 copia
 * para a pasta do ciclo e compara com o anterior.
 */
BEGIN_DEFINE_SPEC(FQuadraRobotSpec, "QuadraRobo", QUADRA_TEST_FLAGS)
END_DEFINE_SPEC(FQuadraRobotSpec)

void FQuadraRobotSpec::Define()
{
	for (const FRobotScenario& Scenario : FRobotScenario::All())
	{
		It(*Scenario.Id, [this, Scenario]()
		{
			FCityData Data;
			TArray<FString> Errors;
			if (!FCityData::LoadFromDirectory(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")), Data, Errors))
			{
				AddError(FString::Join(Errors, TEXT(" | ")));
				return;
			}
			const FString OutDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("QuadraRobo"), TEXT("atual"));
			const FRobotResult R = FQuadraRobot::Play(Data, Scenario, OutDir, TEXT("robo"));
			AddInfo(FString::Printf(TEXT("%s: %d dias, população %lld (pico %lld), caixa %lld, anel %d, felicidade %.0f%%, desemprego %.0f%%, %.2f ms/dia, %d avisos, %d erros"),
				*R.Scenario, R.Days, R.Population, R.PeakPopulation, R.Money, R.Ring, R.Happiness * 100.0, R.Unemployment * 100.0, R.MsPerDay, R.Warnings, R.Errors));
		});
	}
}

#endif
