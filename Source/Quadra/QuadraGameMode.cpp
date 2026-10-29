#include "QuadraGameMode.h"
#include "QuadraCameraPawn.h"
#include "QuadraHUD.h"
#include "QuadraPlayerController.h"
#include "QuadraTestRunner.h"
#include "QuadraWorldVisuals.h"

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

	if (AQuadraTestRunner::IsRequested())
	{
		GetWorld()->SpawnActor<AQuadraTestRunner>(AQuadraTestRunner::StaticClass(), FTransform::Identity, Params);
	}
}

void AQuadraGameMode::RestartPlayer(AController* NewPlayer)
{
	RestartPlayerAtTransform(NewPlayer, FTransform::Identity);
}
