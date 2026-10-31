#include "QuadraGameMode.h"
#include "QuadraAudio.h"
#include "QuadraCameraPawn.h"
#include "QuadraHUD.h"
#include "QuadraPlayerController.h"
#include "QuadraRoadRenderer.h"
#include "QuadraTestRunner.h"
#include "QuadraTrafficRenderer.h"
#include "QuadraTransitRenderer.h"
#include "QuadraCivicRenderer.h"
#include "QuadraPedestrianRenderer.h"
#include "QuadraWeatherRenderer.h"
#include "QuadraPhotoMode.h"
#include "QuadraMapRenderer.h"
#include "QuadraWorldVisuals.h"
#include "QuadraTerrainRenderer.h"
#include "QuadraZoneRenderer.h"
#include "QuadraTreeRenderer.h"

AQuadraGameMode::AQuadraGameMode()
{
	DefaultPawnClass = AQuadraCameraPawn::StaticClass();
	PlayerControllerClass = AQuadraPlayerController::StaticClass();
	HUDClass = AQuadraHUD::StaticClass();
}

void AQuadraGameMode::BeginPlay()
{
	Super::BeginPlay();

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	GetWorld()->SpawnActor<AQuadraWorldVisuals>(AQuadraWorldVisuals::StaticClass(), FTransform::Identity, Params);
	GetWorld()->SpawnActor<AQuadraTerrainRenderer>(AQuadraTerrainRenderer::StaticClass(), FTransform::Identity, Params);
	GetWorld()->SpawnActor<AQuadraRoadRenderer>(AQuadraRoadRenderer::StaticClass(), FTransform::Identity, Params);
	GetWorld()->SpawnActor<AQuadraZoneRenderer>(AQuadraZoneRenderer::StaticClass(), FTransform::Identity, Params);
	GetWorld()->SpawnActor<AQuadraTreeRenderer>(AQuadraTreeRenderer::StaticClass(), FTransform::Identity, Params);
	GetWorld()->SpawnActor<AQuadraTrafficRenderer>(AQuadraTrafficRenderer::StaticClass(), FTransform::Identity, Params);
	GetWorld()->SpawnActor<AQuadraTransitRenderer>(AQuadraTransitRenderer::StaticClass(), FTransform::Identity, Params);
	GetWorld()->SpawnActor<AQuadraCivicRenderer>(AQuadraCivicRenderer::StaticClass(), FTransform::Identity, Params);
	GetWorld()->SpawnActor<AQuadraPedestrianRenderer>(AQuadraPedestrianRenderer::StaticClass(), FTransform::Identity, Params);
	GetWorld()->SpawnActor<AQuadraWeatherRenderer>(AQuadraWeatherRenderer::StaticClass(), FTransform::Identity, Params);
	GetWorld()->SpawnActor<AQuadraPhotoMode>(AQuadraPhotoMode::StaticClass(), FTransform::Identity, Params);
	GetWorld()->SpawnActor<AQuadraMapRenderer>(AQuadraMapRenderer::StaticClass(), FTransform::Identity, Params);
	GetWorld()->SpawnActor<AQuadraAudio>(AQuadraAudio::StaticClass(), FTransform::Identity, Params);

	if (AQuadraTestRunner::IsRequested())
	{
		GetWorld()->SpawnActor<AQuadraTestRunner>(AQuadraTestRunner::StaticClass(), FTransform::Identity, Params);
	}
}

void AQuadraGameMode::RestartPlayer(AController* NewPlayer)
{
	RestartPlayerAtTransform(NewPlayer, FTransform::Identity);
}
