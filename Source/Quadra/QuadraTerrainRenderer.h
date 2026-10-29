#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuadraTerrainRenderer.generated.h"

class FTerrain;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
class UQuadraCitySubsystem;
class UTexture;
struct FQuadraMeshData;
struct FQuadraVisualConfig;

/**
 * Desenha o relevo e a água da simulação em pedaços de malha. A cor de cada
 * vértice sai da inclinação, da umidade e da beira da água (paleta do
 * visual.json); a grade e o mapa no chão ficam no material M_Terreno. A
 * borda do mapa ganha uma parede até o plano de fora. Só refaz quando o
 * terreno muda (partida nova ou carga).
 */
UCLASS()
class QUADRA_API AQuadraTerrainRenderer : public AActor
{
	GENERATED_BODY()

public:
	AQuadraTerrainRenderer();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Mapa no chão: a mesma textura que o plano de fora recebe. */
	void SetOverlay(UTexture* Texture, float Strength, double HalfExtentUU);

	int32 GetChunkCount() const { return Chunks.Num(); }
	double GetLastRebuildMs() const { return LastRebuildMs; }
	int32 GetTriangleCount() const { return Triangles; }

	static const TCHAR* TerrainMaterialPath;
	static const TCHAR* WaterMaterialPath;

private:
	void Rebuild(const UQuadraCitySubsystem& City);
	void BuildChunk(const FTerrain& Terrain, const FQuadraVisualConfig& Visual, int32 X0, int32 Y0, int32 X1, int32 Y1, double FloorM,
		FQuadraMeshData& Ground, FQuadraMeshData& Water) const;
	FLinearColor GroundColor(const FTerrain& Terrain, const FQuadraVisualConfig& Visual, int32 X, int32 Y, const FVector& Normal) const;

	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> Chunks;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> TerrainMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> WaterMaterial;

	int64 SeenTerrainVersion = -1;
	double LastRebuildMs = 0.0;
	int32 Triangles = 0;
};
