#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RoadGraph.h"
#include "QuadraRoadRenderer.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;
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
	void RebuildLamps(const UQuadraCitySubsystem& City, const FIntPoint& Chunk);
	/** Sinais e placas dos cruzamentos do pedaço (M13); as luzes trocam de cor no Tick. */
	void RebuildSignals(const UQuadraCitySubsystem& City, const FIntPoint& Chunk);
	void UpdateSignalLights(const UQuadraCitySubsystem& City);
	/** Real lights on the lamps nearest to the view (13.0): a pool of them that follows the camera at night. */
	void UpdateStreetLights(const UQuadraCitySubsystem& City);
	UInstancedStaticMeshComponent* MakeLampComponent(UStaticMesh* InMesh, UMaterialInterface* InMaterial, bool bCastShadow);
	UProceduralMeshComponent* MakeMeshComponent(const TCHAR* Prefix);
	void DrawGraph(const UQuadraCitySubsystem& City) const;
	const struct FQuadraVisualConfig& Visual() const;
	/** Mapa de trânsito: repinta os pedaços aos poucos, uns por quadro, a cada tanto. */
	void UpdateTrafficColors(const UQuadraCitySubsystem& City, float DeltaSeconds);

	UPROPERTY()
	TMap<FIntPoint, TObjectPtr<UProceduralMeshComponent>> Chunks;

	/** Sinais e placas por pedaço (M13): postes e placas, e as luzes (cor por instância). */
	UPROPERTY()
	TMap<FIntPoint, TObjectPtr<UInstancedStaticMeshComponent>> SignalPoles;

	UPROPERTY()
	TMap<FIntPoint, TObjectPtr<UInstancedStaticMeshComponent>> SignalLights;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> SignalMaterial;

	/** Cada luz de sinal: o nó, o braço que ela comanda e a última cor mostrada. */
	struct FSignalLight
	{
		FRoadNodeId Node;
		FRoadEdgeId Arm;
		int32 Shown = -1;
	};
	TMap<FIntPoint, TArray<FSignalLight>> SignalLightRefs;

	/** Postes de luz por pedaço (M11): corpo e cabeça em instâncias. */
	UPROPERTY()
	TMap<FIntPoint, TObjectPtr<UInstancedStaticMeshComponent>> LampPoles;

	UPROPERTY()
	TMap<FIntPoint, TObjectPtr<UInstancedStaticMeshComponent>> LampHeads;

	/** A mancha de luz no asfalto embaixo de cada poste. */
	UPROPERTY()
	TMap<FIntPoint, TObjectPtr<UInstancedStaticMeshComponent>> LampPools;

	/** Where each lamp head is, in meters, by chunk. */
	TMap<FIntPoint, TArray<FVector>> LampAt;

	UPROPERTY()
	TArray<TObjectPtr<class USpotLightComponent>> StreetLights;

	/** The lamp each light is on. */
	TArray<FVector> LightAt;

	TWeakObjectPtr<class AQuadraWorldVisuals> VisualsActor;
	FVector2D LitCenter = FVector2D::ZeroVector;
	double LitRadius = 0.0;
	double LitNight = -1.0;
	bool bLampsChanged = true;

	UPROPERTY()
	TObjectPtr<UStaticMesh> Plane;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> PoolMaterial;

	UPROPERTY()
	TObjectPtr<UStaticMesh> Cube;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> PoleMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> HeadMaterial;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> PreviewMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> Material;

	int64 SeenVersion = -1;
	int64 SeenTerrainVersion = -1;
	double SeenChunkM = 0.0;
	double LastRebuildMs = 0.0;
	int32 LastRebuiltChunks = 0;
	double WorstChunkMs = 0.0;
	int32 MeshCounter = 0;
	bool bTrafficColors = false;
	double RecolorClock = 0.0;
	TArray<FIntPoint> RecolorQueue;
	TFunction<bool(FRoadEdgeId, FLinearColor&)> EdgeColor;
};
