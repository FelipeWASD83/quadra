#include "QuadraTestRunner.h"
#include "QuadraCameraPawn.h"
#include "QuadraCitySubsystem.h"
#include "QuadraPlayerController.h"
#include "QuadraSimLog.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RHI.h"
#include "RenderCore.h"
#include "UnrealClient.h"

namespace
{
	FString OutputDirectory()
	{
		return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("QuadraTeste")));
	}

	float Median(TArray<float> Values)
	{
		if (Values.Num() == 0)
		{
			return 0.f;
		}
		Values.Sort();
		return Values[Values.Num() / 2];
	}
}

AQuadraTestRunner::AQuadraTestRunner()
{
	PrimaryActorTick.bCanEverTick = true;
	FParse::Value(FCommandLine::Get(), TEXT("QuadraTeste="), Scene);
}

bool AQuadraTestRunner::IsRequested()
{
	FString Requested;
	return FParse::Value(FCommandLine::Get(), TEXT("QuadraTeste="), Requested) && !Requested.IsEmpty();
}

void AQuadraTestRunner::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;
	if (AQuadraPlayerController* PC = Controller())
	{
		PC->SetEdgeScrollAllowed(false);
	}

	if (Scene == TEXT("hud"))
	{
		TickHud();
	}
	else if (Scene == TEXT("camera"))
	{
		TickCamera();
	}
	else if (Scene == TEXT("fps"))
	{
		TickFps(DeltaSeconds);
	}
	else if (Phase == 0)
	{
		Check(false, FString::Printf(TEXT("cena de teste \"%s\" não existe (hud, camera, fps)"), *Scene));
		Quit();
		Phase = 1;
	}
}

void AQuadraTestRunner::TickHud()
{
	UQuadraCitySubsystem* CitySubsystem = City();
	if (!CitySubsystem || !CitySubsystem->IsReady())
	{
		if (Phase == 0 && Clock > 3.0)
		{
			Check(false, TEXT("a simulação não ficou pronta (dados com erro?)"));
			Quit();
			Phase = 99;
		}
		return;
	}
	FCitySimulation& Sim = CitySubsystem->GetSim();

	if (At(0, 1.0))
	{
		if (AQuadraPlayerController* PC = Controller())
		{
			PC->SetActiveTool(EQuadraTool::Road);
		}
		++Phase;
	}
	if (At(1, 2.5))
	{
		Photo(TEXT("hud"));
		CitySubsystem->SetOverlayVisible(true);
		CitySubsystem->SetSpeedIndex(Sim.GetClock().FindSpeed(TEXT("4x")));
		++Phase;
	}
	if (At(2, 5.0))
	{
		Photo(TEXT("overlay-4x"));
		Check(Sim.GetClock().GetDayIndex() > 0, FString::Printf(TEXT("o tempo andou em 4x (dia %lld, passo %lld)"), Sim.GetClock().GetDayIndex(), Sim.GetClock().GetStepIndex()));
		FString Message;
		const bool bSaved = CitySubsystem->SaveGame(TEXT("teste-auto"), Message);
		Check(bSaved, FString::Printf(TEXT("salvar (%s)"), *Message));
		SavedMoney = Sim.GetMoney();
		MoneyBeforeCommand = Sim.GetMoney();
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("quadra.Dinheiro 12345"), *GLog, GetWorld());
		++Phase;
	}
	if (At(3, 5.3))
	{
		Check(Sim.GetMoney() == MoneyBeforeCommand + 12345, FString::Printf(TEXT("quadra.Dinheiro pela fila (%lld -> %lld)"), MoneyBeforeCommand, Sim.GetMoney()));
		FString Message;
		const bool bLoaded = CitySubsystem->LoadGame(TEXT("teste-auto"), Message);
		Check(bLoaded && Sim.GetMoney() == SavedMoney, FString::Printf(TEXT("carregar volta o dinheiro (%s, %lld)"), *Message, Sim.GetMoney()));
		FString Path;
		CitySubsystem->DumpState(true, Path);
		Check(FPaths::FileExists(Path), FString::Printf(TEXT("quadra.Estado arquivo gravou %s"), *Path));
		++Phase;
	}
	if (At(4, 6.0))
	{
		Quit();
		++Phase;
	}
}

void AQuadraTestRunner::TickCamera()
{
	AQuadraCameraPawn* Pawn = Camera();
	if (!Pawn)
	{
		return;
	}
	const UQuadraCitySubsystem* CitySubsystem = City();
	const double Half = CitySubsystem && CitySubsystem->IsReady() ? CitySubsystem->GetSim().GetData().General.MapSizeM() * 0.5 : 4000.0;

	AQuadraPlayerController* PC = Controller();
	if (At(0, 1.0))
	{
		// Perto, com o cursor de zona numa célula ao lado do centro: confere cursor, cor da ferramenta e material sólido.
		Pawn->SetView(FVector2D::ZeroVector, 30.0, 1.0);
		if (PC)
		{
			PC->SetActiveTool(EQuadraTool::Zone);
			PC->SetTestCursor(FVector2D(12.0, 4.0));
		}
		++Phase;
	}
	if (At(1, 2.0)) { Photo(TEXT("perto")); ++Phase; }
	if (At(2, 2.2))
	{
		if (PC)
		{
			PC->SetTestCursor(TOptional<FVector2D>());
		}
		Pawn->SetView(FVector2D::ZeroVector, 120.0, 1e6);
		++Phase;
	}
	if (At(3, 3.2)) { Photo(TEXT("longe")); ++Phase; }
	if (At(4, 3.4)) { Pawn->SetView(FVector2D(Half, Half), 45.0, 900.0); ++Phase; }
	if (At(5, 4.4))
	{
		Photo(TEXT("borda"));
		Check(FMath::IsNearlyEqual(Pawn->GetPivotM().X, Half), TEXT("pivô preso na borda do mapa"));
		++Phase;
	}
	if (At(6, 5.0)) { Quit(); ++Phase; }
}

void AQuadraTestRunner::TickFps(float DeltaSeconds)
{
	if (Phase == 0 && GEngine)
	{
		// Sem trava de quadro, para medir o que a máquina aguenta de verdade.
		GEngine->bSmoothFrameRate = false;
		GEngine->SetMaxFPS(0.f);
		GEngine->Exec(GetWorld(), TEXT("r.VSync 0"));
		GEngine->Exec(GetWorld(), TEXT("t.MaxFPS 0"));
		if (UQuadraCitySubsystem* CitySubsystem = City(); CitySubsystem && CitySubsystem->IsReady())
		{
			CitySubsystem->SetOverlayVisible(true);
			CitySubsystem->SetSpeedIndex(CitySubsystem->GetSim().GetClock().FindSpeed(TEXT("4x")));
		}
		++Phase;
	}

	// Câmera passeando: gira, anda em círculo e muda o zoom, como alguém jogando.
	if (AQuadraCameraPawn* Pawn = Camera())
	{
		const double Angle = Clock * 0.25;
		const double Distance = FMath::Exp(FMath::Lerp(FMath::Loge(150.0), FMath::Loge(2500.0), 0.5 + 0.5 * FMath::Sin(Clock * 0.6)));
		Pawn->SetView(FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * 1500.0, Clock * 20.0, Distance);
	}

	if (Clock > 4.0 && Clock <= 19.0)
	{
		FrameSeconds.Add(DeltaSeconds);
		GameThreadMs.Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
		RenderThreadMs.Add(FPlatformTime::ToMilliseconds(GRenderThreadTime));
		GpuMs.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0)));
	}
	if (At(1, 19.0))
	{
		Photo(TEXT("fps"));
		TArray<float> Sorted = FrameSeconds;
		Sorted.Sort();
		// Média = quadros / tempo. No modo escondido os quadros alternam curto e longo, e a mediana engana.
		double TotalSeconds = 0.0;
		for (const float Frame : FrameSeconds)
		{
			TotalSeconds += Frame;
		}
		const double MeanFps = TotalSeconds > 0.0 ? FrameSeconds.Num() / TotalSeconds : 0.0;
		const float Worst1 = Sorted.Num() ? Sorted[FMath::Min(Sorted.Num() - 1, static_cast<int32>(Sorted.Num() * 0.99f))] : 0.f;
		const FIntPoint Size = GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport ? GEngine->GameViewport->Viewport->GetSizeXY() : FIntPoint::ZeroValue;
		const IConsoleVariable* ScreenPercentage = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
		const UQuadraCitySubsystem* CitySubsystem = City();
		const FString Report = FString::Printf(
			TEXT("resolucao=%dx%d quadros=%d fps_media=%.1f ms_pior1=%.1f ms_jogo=%.2f ms_render=%.2f ms_gpu=%.2f ms_simulacao=%.3f tela=%.0f%%\n"),
			Size.X, Size.Y, Sorted.Num(), MeanFps, Worst1 * 1000.f,
			Median(GameThreadMs), Median(RenderThreadMs), Median(GpuMs), CitySubsystem ? CitySubsystem->GetSimMsPerFrame() : 0.0,
			ScreenPercentage ? ScreenPercentage->GetFloat() : 0.f);
		FFileHelper::SaveStringToFile(Report, *FPaths::Combine(OutputDirectory(), TEXT("fps.txt")));
		UE_LOG(LogCity, Display, TEXT("QUADRA: %s"), *Report.TrimEnd());
		++Phase;
	}
	if (At(2, 20.0))
	{
		Quit();
		++Phase;
	}
}

void AQuadraTestRunner::Photo(const FString& Name) const
{
	const FString Path = FPaths::Combine(OutputDirectory(), Name + TEXT(".png"));
	FScreenshotRequest::RequestScreenshot(Path, true, false);
	UE_LOG(LogCity, Display, TEXT("QUADRA: foto %s"), *Path);
}

void AQuadraTestRunner::Check(bool bOk, const FString& What) const
{
	if (bOk)
	{
		UE_LOG(LogCity, Display, TEXT("QUADRA: ok %s"), *What);
	}
	else
	{
		UE_LOG(LogCity, Error, TEXT("QUADRA: FALHA %s"), *What);
	}
}

void AQuadraTestRunner::Quit()
{
	UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false);
}

UQuadraCitySubsystem* AQuadraTestRunner::City() const
{
	return GetWorld()->GetSubsystem<UQuadraCitySubsystem>();
}

AQuadraPlayerController* AQuadraTestRunner::Controller() const
{
	return Cast<AQuadraPlayerController>(GetWorld()->GetFirstPlayerController());
}

AQuadraCameraPawn* AQuadraTestRunner::Camera() const
{
	const AQuadraPlayerController* PC = Controller();
	return PC ? Cast<AQuadraCameraPawn>(PC->GetPawn()) : nullptr;
}
