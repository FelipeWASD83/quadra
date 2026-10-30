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
 * Pedestres (M11): só desenho, sem lugar na simulação. Andam nas calçadas das
 * ruas com prédio perto da câmera, viram nas esquinas, e quem fica longe da
 * câmera reaparece perto dela. Estado em SoA, uma instância por pedestre no
 * componente da aparência dele, o passo pela textura de vértices (nunca
 * esqueleto). Mais gente com cidade maior e de dia, menos de madrugada.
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
	void RefreshStreets(const UQuadraCitySubsystem& City, const FVector2D& Pivot);
	bool Spawn(const UQuadraCitySubsystem& City, int32 Index);
	bool IsWalkable(const UQuadraCitySubsystem& City, FRoadEdgeId Edge) const;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> Meshes;

	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> Vats;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Components;

	/** Por pedestre (SoA). */
	TArray<FRoadEdgeId> Edge;
	TArray<double> Along;
	TArray<double> Speed;
	TArray<double> Phase;
	TArray<int8> Dir;
	TArray<int8> Side;
	TArray<bool> bAlive;
	TArray<int32> Mesh;
	TArray<int32> Instance;
	TArray<FLinearColor> Shirt;
	TArray<FLinearColor> Pants;

	/** Ruas com prédio perto da câmera, refeitas quando a câmera anda ou a cidade muda. */
	TArray<FRoadEdgeId> Streets;
	FVector2D StreetsPivot = FVector2D(TNumericLimits<double>::Max());
	int64 StreetsRoadVersion = -1;
	int64 StreetsBuildingVersion = -1;

	TArray<TArray<FTransform>> Transforms;
	TArray<TArray<float>> CustomData;
	FRandomStream Random;
	int32 Active = 0;
	int32 DrawnTarget = -1;
	FVector2D DrawnPivot = FVector2D(TNumericLimits<double>::Max());
	double LastUpdateMs = 0.0;
};
