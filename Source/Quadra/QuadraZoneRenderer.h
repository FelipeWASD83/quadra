#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BuildingShape.h"
#include "QuadraZoneRenderer.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UQuadraCitySubsystem;
class UStaticMesh;

/**
 * Desenha as células de zona e os prédios em instâncias (um componente de
 * instâncias por pedaço do mapa para cada coisa), refazendo só os pedaços que
 * mudaram. As células sem zona só aparecem com a ferramenta de zona na mão.
 */
UCLASS()
class QUADRA_API AQuadraZoneRenderer : public AActor
{
	GENERATED_BODY()

public:
	AQuadraZoneRenderer();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void SetShowUnzoned(bool bShow);
	/** Com um mapa no chão, as células pintadas somem para o mapa aparecer embaixo dos prédios. */
	void SetShowZoned(bool bShow);

	int32 GetBuildingInstances() const;
	double GetWorstChunkMs() const { return WorstChunkMs; }

private:
	/** The kinds drawn with the unit meshes; cars and bushes have meshes of their own. */
	static constexpr int32 PartKinds = static_cast<int32>(EShapeKind::Car);
	/** Different cars in one chunk: each one is one more draw. */
	static constexpr int32 CarsPerChunk = 3;

	struct FChunk
	{
		TObjectPtr<UInstancedStaticMeshComponent> Zoned;
		TObjectPtr<UInstancedStaticMeshComponent> Unzoned;
		/** As peças dos prédios (M11), um componente por forma de peça. */
		TObjectPtr<UInstancedStaticMeshComponent> Parts[PartKinds];
		/** Prédios com malha própria no assets.json: um componente por malha. */
		TMap<UStaticMesh*, UInstancedStaticMeshComponent*> Custom;
		/** Garden trees, one component per tree mesh. */
		TMap<int32, UInstancedStaticMeshComponent*> Trees;
		/** Parked cars, one component per car mesh. */
		TMap<int32, UInstancedStaticMeshComponent*> Cars;
	};

	void Sync(const UQuadraCitySubsystem& City);
	/** Garden trees on the empty lot cells (13.0), drawn here because buildings growing over them rebuild this chunk. */
	void AddGardenTree(const UQuadraCitySubsystem& City, const FVector2D& Cell, TMap<int32, TArray<FTransform>>& Out, TMap<int32, TArray<float>>& OutColors) const;
	void RebuildChunk(const UQuadraCitySubsystem& City, const FIntPoint& Chunk, const TArray<int32>& ChunkBuildings);
	UInstancedStaticMeshComponent* MakeInstances(bool bCastShadow, UStaticMesh* InMesh = nullptr, int32 CustomFloats = 3);
	FChunk& GetOrAddChunk(const FIntPoint& Chunk);

	UPROPERTY()
	TObjectPtr<UStaticMesh> Cube;

	UPROPERTY()
	TObjectPtr<UStaticMesh> Cylinder;

	/** Prismas de telhado gerados por código no BeginPlay. */
	UPROPERTY()
	TObjectPtr<UStaticMesh> GableMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> ShedMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> Material;

	/** Zone cells: grass, lawn, paving or yard, and the zone colour with a build tool in hand. */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> LotMaterial;

	/** Prédios (M11): o material com as janelas que acendem à noite. */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> BuildingMaterial;

	/** Os componentes ficam aqui para o coletor de lixo enxergar; o mapa abaixo só aponta para eles. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> AllComponents;

	TWeakObjectPtr<class AQuadraTreeRenderer> TreeSource;
	TWeakObjectPtr<class AQuadraTrafficRenderer> CarSource;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> CarMeshes;

	/** The traffic material with the lights off. */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInterface>> CarMaterials;

	TArray<FLinearColor> CarSecond;

	TMap<FIntPoint, FChunk> Chunks;
	int64 SeenZoneVersion = -1;
	int64 SeenBuildingVersion = -1;
	double SeenChunkM = 0.0;
	bool bSeenTrees = false;
	bool bShowUnzoned = false;
	bool bShowZoned = true;
	double WorstChunkMs = 0.0;

	/** Chunks waiting for their turn: a day of a big city changes dozens at once, and all in one frame was a hitch. */
	TSet<FIntPoint> Pending;

	/** The shape depends only on the input, so a chunk that is redone does not draw its buildings again. */
	struct FKnownShape
	{
		FShapeInput Input;
		TArray<FShapePiece> Pieces;
	};
	TMap<uint32, FKnownShape> KnownShapes;
	const TArray<FShapePiece>& ShapeOf(const FShapeInput& Input);
	int32 Counter = 0;
};
