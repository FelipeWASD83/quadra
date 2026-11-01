#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "QuadraCitySubsystem.h"
#include "QuadraUserSettings.h"

/** Salvamento automático (ciclo 13): o padrão do configuracoes.json e o revezamento dos saves. */
BEGIN_DEFINE_SPEC(FQuadraAutosaveSpec, "Quadra.Jogo.SalvamentoAutomatico",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FQuadraAutosaveSpec)

void FQuadraAutosaveSpec::Define()
{
	It(TEXT("o padrão salva a cada 10 minutos em 3 saves"), [this]()
	{
		FQuadraUserSettings Defaults;
		TArray<FString> Errors;
		if (!TestTrue(TEXT("lê o configuracoes.json"), FQuadraUserSettings::LoadDefaults(UQuadraCitySubsystem::DataDirectory(), Defaults, Errors)))
		{
			AddError(FString::Join(Errors, TEXT(" | ")));
			return;
		}
		TestEqual(TEXT("10 minutos"), Defaults.AutosaveMinutes, 10);
		TestEqual(TEXT("3 saves"), Defaults.AutosaveSlots, 3);
		TestEqual(TEXT("o nome do save"), FQuadraUserSettings::AutosaveSlot(2), FString(TEXT("automatico-2")));
	});

	It(TEXT("grava no primeiro que falta; com todos, no mais velho"), [this]()
	{
		const FDateTime None = FDateTime::MinValue();
		const FDateTime Old(2026, 1, 1), Mid(2026, 2, 1), New(2026, 3, 1);
		TestEqual(TEXT("nenhum ainda: o primeiro"), FQuadraUserSettings::PickAutosave({ None, None, None }), 0);
		TestEqual(TEXT("falta o segundo"), FQuadraUserSettings::PickAutosave({ New, None, None }), 1);
		TestEqual(TEXT("todos: o mais velho"), FQuadraUserSettings::PickAutosave({ Mid, New, Old }), 2);
		TestEqual(TEXT("e depois dele, o seguinte mais velho"), FQuadraUserSettings::PickAutosave({ Mid, New, FDateTime(2026, 4, 1) }), 0);
	});
}

#endif
