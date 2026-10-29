#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuadraTrafficRenderer.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

/**
 * Desenha os veículos: uma instância por vaga do tráfego (vaga vazia fica com
 * escala zero), transformações atualizadas em lote uma vez por quadro e
 * interpoladas entre o passo anterior e o atual da simulação.
 */
UCLASS()
class QUADRA_API AQuadraTrafficRenderer : public AActor
{
	GENERATED_BODY()

public:
	AQuadraTrafficRenderer();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	int32 GetVisibleVehicles() const { return VisibleVehicles; }
	double GetLastUpdateMs() const { return LastUpdateMs; }

private:
	UPROPERTY()
	TObjectPtr<UStaticMesh> Cube;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Vehicles;

	TArray<FTransform> Transforms;
	int32 VisibleVehicles = 0;
	double LastUpdateMs = 0.0;
};
