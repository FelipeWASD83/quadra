#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuadraRoadRenderer.generated.h"

class UMaterialInterface;
class UProceduralMeshComponent;
class UQuadraCitySubsystem;
struct FQuadraToolPreview;

/**
 * Desenha as estradas do grafo. Só lê a simulação: a cada quadro olha o
 * registro de mudanças do grafo e refaz os pedaços do mapa que mudaram. Também
 * desenha a prévia da ferramenta e, com quadra.DesenharGrafo, o grafo cru.
 */
UCLASS()
class QUADRA_API AQuadraRoadRenderer : public AActor
{
	GENERATED_BODY()

public:
	AQuadraRoadRenderer();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void SetPreview(const FQuadraToolPreview& Preview);

	int32 GetChunkCount() const { return Chunks.Num(); }
	double GetLastRebuildMs() const { return LastRebuildMs; }
	int32 GetLastRebuiltChunks() const { return LastRebuiltChunks; }
	double GetWorstChunkMs() const { return WorstChunkMs; }

	static const TCHAR* MaterialPath;

private:
	void Sync(const UQuadraCitySubsystem& City);
	void RebuildChunk(const UQuadraCitySubsystem& City, const FIntPoint& Chunk);
	UProceduralMeshComponent* MakeMeshComponent(const TCHAR* Prefix);
	void DrawGraph(const UQuadraCitySubsystem& City) const;

	UPROPERTY()
	TMap<FIntPoint, TObjectPtr<UProceduralMeshComponent>> Chunks;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> PreviewMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> Material;

	int64 SeenVersion = -1;
	double SeenChunkM = 0.0;
	double LastRebuildMs = 0.0;
	int32 LastRebuiltChunks = 0;
	double WorstChunkMs = 0.0;
	int32 MeshCounter = 0;
};
