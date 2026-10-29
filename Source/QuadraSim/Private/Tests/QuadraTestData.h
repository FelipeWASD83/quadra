#pragma once

#include "CoreMinimal.h"
#include "CityData.h"

class FCitySimulation;
#include "Dom/JsonObject.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

/** Flags de todo teste do Quadra: roda no editor sem tela (-nullrhi) e no jogo. */
#define QUADRA_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

/**
 * Dados próprios dos testes (Tests/Dados), separados de Data/ para um ajuste de
 * balanço não quebrar teste de lógica.
 */
namespace QuadraTest
{
	FString FixtureDirectory();
	FString FixtureGeneralText();
	/** Carrega os dados de teste; se falhar, registra o erro no teste. */
	FCityData LoadFixture(FAutomationTestBase& Test);
	/** Lê o geral.json de teste, deixa a função mudar o JSON e devolve o texto. */
	FString MutateGeneral(TFunctionRef<void(const TSharedPtr<FJsonObject>& Root)> Change);
	/** Uma linha de erro contém o trecho? */
	bool AnyErrorContains(const TArray<FString>& Errors, const FString& Fragment);
	/** Usina e estação de água com frente para a estrada nos dois pontos, aplicadas na hora. */
	void PlaceUtilities(FCitySimulation& Sim, const FVector2D& PowerAt, const FVector2D& WaterAt);
}

#endif
