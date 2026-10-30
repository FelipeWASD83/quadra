#include "QuadraPhotoMode.h"
#include "Kismet/GameplayStatics.h"
#include "QuadraCitySubsystem.h"
#include "QuadraHUD.h"
#include "QuadraSimLog.h"
#include "SQuadraHud.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "RenderUtils.h"
#include "UnrealClient.h"

#define LOCTEXT_NAMESPACE "Quadra.Foto"

namespace
{
	int32 PhotoCVar(const TCHAR* Name)
	{
		const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
		return Variable ? Variable->GetInt() : 0;
	}

	void SetPhotoCVar(const TCHAR* Name, int32 Value)
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			// Por código: o r.RayTracing.Enable vem do DefaultEngine.ini com prioridade de projeto.
			Variable->Set(Value, ECVF_SetByCode);
		}
	}

	void Notice(UWorld* World, const FText& Message, double Seconds)
	{
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		const AQuadraHUD* Hud = Controller ? Cast<AQuadraHUD>(Controller->GetHUD()) : nullptr;
		if (const TSharedPtr<SQuadraHud> Widget = Hud ? Hud->GetHudWidget() : nullptr)
		{
			Widget->ShowNotice(LOCTEXT("TituloFoto", "Foto em path tracing (Ultra)"), Message, Seconds);
		}
	}
}

bool AQuadraPhotoMode::bCapturing = false;

AQuadraPhotoMode::AQuadraPhotoMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
}

bool AQuadraPhotoMode::IsSupported()
{
	return GRHISupportsRayTracing && IsRayTracingAllowed();
}

bool AQuadraPhotoMode::Start()
{
	UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>();
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (IsBusy() || !City || !City->IsReady() || !Viewport)
	{
		return false;
	}
	if (!IsSupported())
	{
		Notice(GetWorld(), LOCTEXT("SemRayTracing", "Esta placa de vídeo não faz ray tracing."), 5.0);
		return false;
	}
	// Tudo parado: o path tracer soma amostras da mesma imagem.
	SavedSpeed = City->GetSim().GetClock().GetSpeedIndex();
	City->SetSpeedIndex(City->GetSim().GetClock().FindPauseSpeed());
	SavedRayTracing = PhotoCVar(TEXT("r.RayTracing.Enable"));
	SetPhotoCVar(TEXT("r.RayTracing.Enable"), 1);
	const int32 Samples = FMath::Max(1, City->GetPresentation().Graphics.PhotoSamples);
	SetPhotoCVar(TEXT("r.PathTracing.SamplesPerPixel"), Samples);
	// Parâmetro de material mudando (mapa, cursor, água) não pode zerar a soma das amostras.
	SetPhotoCVar(TEXT("r.PathTracing.InvalidateOnMaterialParameterChange"), 0);
	Viewport->EngineShowFlags.SetPathTracing(true);
	bCapturing = true;
	// O mundo da engine para também: o tempo dos materiais (chuva, rodas) e quem tica todo quadro.
	UGameplayStatics::SetGamePaused(this, true);
	// Uma amostra por quadro, mais uns quadros para o ray tracing montar a cena.
	FramesLeft = Samples + 12;
	Stage = EStage::Accumulating;
	const FString Folder = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Fotos"));
	Pending = FPaths::ConvertRelativePathToFull(FPaths::Combine(Folder, FString::Printf(TEXT("Quadra_%s.png"), *FDateTime::Now().ToString(TEXT("%Y-%m-%d_%H-%M-%S")))));
	UE_LOG(LogCity, Display, TEXT("Foto em path tracing: %d amostras, vai para %s"), Samples, *Pending);
	return true;
}

void AQuadraPhotoMode::Finish()
{
	UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>();
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		Viewport->EngineShowFlags.SetPathTracing(false);
	}
	SetPhotoCVar(TEXT("r.RayTracing.Enable"), SavedRayTracing);
	bCapturing = false;
	UGameplayStatics::SetGamePaused(this, false);
	SetPhotoCVar(TEXT("r.PathTracing.InvalidateOnMaterialParameterChange"), 1);
	if (City)
	{
		City->SetSpeedIndex(SavedSpeed);
	}
	LastPhoto = Pending;
	++PhotoCount;
	Stage = EStage::Idle;
	Notice(GetWorld(), FText::Format(LOCTEXT("FotoSalva", "Foto salva em {0}"), FText::AsCultureInvariant(LastPhoto)), 8.0);
	UE_LOG(LogCity, Display, TEXT("Foto em path tracing gravada: %s"), *LastPhoto);
}

void AQuadraPhotoMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	switch (Stage)
	{
	case EStage::Accumulating:
	{
		const int32 Samples = FMath::Max(1, PhotoCVar(TEXT("r.PathTracing.SamplesPerPixel")));
		const int32 Done = FMath::Clamp(Samples + 12 - FramesLeft, 0, Samples);
		Notice(GetWorld(), FText::Format(LOCTEXT("Acumulando", "Juntando a luz: {0}%"), FText::AsNumber(Done * 100 / Samples)), 1.0);
		if (--FramesLeft <= 0)
		{
			// Sem a interface: só a cidade.
			FScreenshotRequest::RequestScreenshot(Pending, false, false);
			Stage = EStage::Saving;
			FramesLeft = 3;
		}
		break;
	}
	case EStage::Saving:
		if (--FramesLeft <= 0)
		{
			Stage = EStage::Restoring;
		}
		break;
	case EStage::Restoring:
		Finish();
		break;
	default:
		break;
	}
}

#undef LOCTEXT_NAMESPACE
