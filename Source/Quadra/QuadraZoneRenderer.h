#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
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
	struct FChunk
	{
		TObjectPtr<UInstancedStaticMeshComponent> Zoned;
		TObjectPtr<UInstancedStaticMeshComponent> Unzoned;
		TObjectPtr<UInstancedStaticMeshComponent> Buildings;
	};

	void Sync(const UQuadraCitySubsystem& City);
	void RebuildChunk(const UQuadraCitySubsystem& City, const FIntPoint& Chunk, const TArray<int32>& ChunkBuildings);
	UInstancedStaticMeshComponent* MakeInstances(bool bCastShadow);
	FChunk& GetOrAddChunk(const FIntPoint& Chunk);

	UPROPERTY()
	TObjectPtr<UStaticMesh> Cube;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> Material;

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
