#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuadraTreeRenderer.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInterface;
class UQuadraCitySubsystem;
class UStaticMesh;

struct FQuadraVisualConfig;

/**
 * Árvores (M11): gera as malhas das espécies do visual.json no começo (algumas
 * variações de cada, por semente) e planta florestas onde o terreno tem
 * madeira, mais árvores soltas no campo, longe de estrada, zona e água. Um
 * componente hierárquico de instâncias por malha em cada pedaço grande do
 * mapa; estrada ou zona nova refaz só os pedaços que ela toca.
 */
UCLASS()
class QUADRA_API AQuadraTreeRenderer : public AActor
{
	GENERATED_BODY()

public:
	AQuadraTreeRenderer();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	int32 GetTreeCount() const;
	/** Meshes and leaf colours for the garden trees of the lots (AQuadraZoneRenderer): round crowns only. False until they are built. */
	bool PickCityTree(const FQuadraVisualConfig& Visual, uint32 Hash, int32& OutMesh, FLinearColor& OutLeaf) const;
	UStaticMesh* GetMesh(int32 Index) const { return Meshes.IsValidIndex(Index) ? Meshes[Index].Get() : nullptr; }
	UMaterialInterface* GetBarkMaterial() const { return BarkMaterial; }
	UMaterialInterface* GetLeafMaterial() const { return LeafMaterial; }
	int32 GetMeshCount() const { return Meshes.Num(); }
	int32 GetPendingChunks() const { return Pending.Num(); }

private:
	void BuildMeshes(const UQuadraCitySubsystem& City);
	void Sync(const UQuadraCitySubsystem& City);
	void MarkArea(const FBox2D& Area);
	void RebuildChunk(const UQuadraCitySubsystem& City, const FIntPoint& Chunk);
	void ClearAll();

	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> Meshes;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BarkMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> LeafMaterial;

	/** Os componentes ficam aqui para o coletor de lixo enxergar; o mapa abaixo só aponta para eles. */
	UPROPERTY()
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> AllComponents;

	/** Por pedaço: um componente por malha (nulo onde a malha não aparece). */
	TMap<FIntPoint, TArray<UHierarchicalInstancedStaticMeshComponent*>> Chunks;
	/** Componentes de um pedaço refeito: os velhos saem quando os novos terminam de montar. */
	struct FRetiring
	{
		TArray<UHierarchicalInstancedStaticMeshComponent*> Old;
		TArray<UHierarchicalInstancedStaticMeshComponent*> New;
		int32 Frames = 0;
	};
	TArray<FRetiring> Retiring;
	void Retire();

	/** Pedaços para refazer; o começo do mapa vai aos poucos, alguns por quadro. */
	TSet<FIntPoint> Pending;
	int64 SeenTerrainVersion = -1;
	int64 SeenRoadVersion = -1;
	int64 SeenZoneVersion = -1;
	double ChunkM = 1024.0;
	int32 Counter = 0;
};
