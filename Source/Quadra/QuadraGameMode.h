#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "QuadraGameMode.generated.h"

UCLASS()
class QUADRA_API AQuadraGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AQuadraGameMode();

	virtual void BeginPlay() override;
	/** Não há PlayerStart: a câmera nasce no centro do mapa. */
	virtual void RestartPlayer(AController* NewPlayer) override;
};
