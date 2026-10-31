#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuadraCivicRenderer.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

/**
 * Pedágio e condomínio (M18): a cabine atravessando a pista (cobertura, pilares,
 * ilha com a guarita e as cancelas) e o muro de cada condomínio, aberto onde uma
 * rua cruza, com os pilares da portaria dos dois lados da abertura. Refaz tudo
 * quando uma cabine, um condomínio ou a estrada muda.
 */
UCLASS()
class QUADRA_API AQuadraCivicRenderer : public AActor
{
	GENERATED_BODY()

public:
	AQuadraCivicRenderer();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	int32 GetDrawnBooths() const { return DrawnBooths; }
	int32 GetDrawnGates() const { return DrawnGates; }
	int32 GetDrawnWalls() const { return DrawnWalls; }

private:
	UPROPERTY()
	TObjectPtr<UStaticMesh> Cube;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> Material;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Parts;

	uint32 SeenBooths = 0;
	int32 SeenCondos = -1;
	int64 SeenRoads = -1;
	int32 DrawnBooths = 0;
	int32 DrawnGates = 0;
	int32 DrawnWalls = 0;
};
