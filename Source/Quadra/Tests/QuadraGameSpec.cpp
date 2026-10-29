#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "QuadraCitySubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

BEGIN_DEFINE_SPEC(FQuadraGameSpec, "Quadra.Jogo.Subsystem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
	UWorld* World = nullptr;
	UQuadraCitySubsystem* City = nullptr;
END_DEFINE_SPEC(FQuadraGameSpec)

void FQuadraGameSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("QuadraTesteMundo"));
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		City = World->GetSubsystem<UQuadraCitySubsystem>();
	});

	AfterEach([this]()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		World->RemoveFromRoot();
		World = nullptr;
		City = nullptr;
	});

	It(TEXT("nasce no mundo de jogo com os dados de Data/ carregados"), [this]()
	{
		if (!TestNotNull(TEXT("subsystem existe"), City))
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("pronto (erros: %s)"), *FString::Join(City->GetDataErrors(), TEXT(" | "))), City->IsReady());
	});

	It(TEXT("um segundo de quadros em 1x dá 20 passos"), [this]()
	{
		if (!City || !City->IsReady())
		{
			AddError(TEXT("subsystem não ficou pronto"));
			return;
		}
		City->SetSpeedIndex(City->GetSim().GetClock().FindSpeed(TEXT("1x")));
		for (int32 i = 0; i < 60; ++i)
		{
			City->Tick(1.f / 60.f);
		}
		const int64 Steps = City->GetSim().GetClock().GetStepIndex();
		TestTrue(FString::Printf(TEXT("passos em 1 s: %lld"), Steps), Steps >= 19 && Steps <= 20);
	});

	It(TEXT("quadra.Dinheiro pelo console passa pela fila e chega na simulação"), [this]()
	{
		if (!City || !City->IsReady())
		{
			AddError(TEXT("subsystem não ficou pronto"));
			return;
		}
		const int64 Before = City->GetSim().GetMoney();
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("quadra.Dinheiro 500"), *GLog, World);
		TestEqual(TEXT("ainda na fila"), City->GetSim().GetMoney(), Before);
		City->Tick(0.f);
		TestEqual(TEXT("depois do quadro"), City->GetSim().GetMoney(), Before + 500);
	});

	It(TEXT("pausa pelo subsystem volta para a velocidade de antes"), [this]()
	{
		if (!City || !City->IsReady())
		{
			AddError(TEXT("subsystem não ficou pronto"));
			return;
		}
		const FCityClock& Clock = City->GetSim().GetClock();
		City->SetSpeedIndex(Clock.FindSpeed(TEXT("4x")));
		City->TogglePause();
		TestTrue(TEXT("pausou"), Clock.IsPaused());
		City->TogglePause();
		TestEqual(TEXT("voltou para 4x"), Clock.GetSpeed(Clock.GetSpeedIndex()).Id, FString(TEXT("4x")));
	});
}

#endif
