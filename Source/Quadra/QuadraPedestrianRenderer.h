#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RoadGraph.h"
#include "QuadraPedestrianRenderer.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UQuadraCitySubsystem;
class UStaticMesh;
class UTexture2D;

/**
 * Desenho dos pedestres. Desde o M13 eles são agentes da simulação
 * (FPedestrianSystem): cada agente é um grupo, desenhado como até quatro
 * pessoas andando juntas perto da câmera. As instâncias são um estoque fixo
 * por aparência; quem aparece em cada quadro pega as primeiras livres, e a
 * aparência e as cores de cada pessoa saem do número do agente (não trocam
 * enquanto ela anda). O passo vem da textura de vértices (nunca esqueleto).
 */
UCLASS()
class QUADRA_API AQuadraPedestrianRenderer : public AActor
{
	GENERATED_BODY()

public:
	AQuadraPedestrianRenderer();

	virtual void Tick(float DeltaSeconds) override;

	int32 GetActiveCount() const { return Active; }
	int32 GetMeshCount() const { return Meshes.Num(); }
	double GetLastUpdateMs() const { return LastUpdateMs; }

private:
	void BuildMeshes(const UQuadraCitySubsystem& City);

	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> Meshes;

	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> Vats;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Components;


	TArray<TArray<FTransform>> Transforms;
	TArray<TArray<float>> CustomData;
	int32 Active = 0;
	int64 DrawnStep = -1;
	double DrawnAlpha = -1.0;
	FVector2D DrawnPivot = FVector2D(TNumericLimits<double>::Max());
	double LastUpdateMs = 0.0;
};
