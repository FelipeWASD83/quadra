#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuadraTransitRenderer.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

/**
 * Pontos de ônibus (M16): abrigo, poste e a placa com a cor da primeira linha
 * que para ali (cinza sem linha). Refaz tudo quando um ponto, uma linha ou a
 * estrada muda; os ônibus quem desenha é o AQuadraTrafficRenderer.
 */
UCLASS()
class QUADRA_API AQuadraTransitRenderer : public AActor
{
	GENERATED_BODY()

public:
	AQuadraTransitRenderer();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	int32 GetDrawnStops() const { return DrawnStops; }

private:
	UPROPERTY()
	TObjectPtr<UStaticMesh> Cube;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> Material;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Parts;

	int32 SeenVersion = -1;
	int64 SeenRoads = -1;
	int32 DrawnStops = 0;
};
