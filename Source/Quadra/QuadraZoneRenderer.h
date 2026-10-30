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
	static constexpr int32 PartKinds = static_cast<int32>(EShapeKind::Count);

	struct FChunk
	{
		TObjectPtr<UInstancedStaticMeshComponent> Zoned;
		TObjectPtr<UInstancedStaticMeshComponent> Unzoned;
		/** As peças dos prédios (M11), um componente por forma de peça. */
		TObjectPtr<UInstancedStaticMeshComponent> Parts[PartKinds];
		/** Prédios com malha própria no assets.json: um componente por malha. */
		TMap<UStaticMesh*, UInstancedStaticMeshComponent*> Custom;
	};

	void Sync(const UQuadraCitySubsystem& City);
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

	/** Prédios (M11): o material com as janelas que acendem à noite. */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> BuildingMaterial;

	/** Os componentes ficam aqui para o coletor de lixo enxergar; o mapa abaixo só aponta para eles. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> AllComponents;

	TMap<FIntPoint, FChunk> Chunks;
	int64 SeenZoneVersion = -1;
	int64 SeenBuildingVersion = -1;
	double SeenChunkM = 0.0;
	bool bShowUnzoned = false;
	bool bShowZoned = true;
	double WorstChunkMs = 0.0;
	int32 Counter = 0;
};
