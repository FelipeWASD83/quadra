#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuadraTrafficRenderer.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UQuadraCitySubsystem;
class UStaticMesh;
class UTexture2D;

/**
 * Desenha os veículos: cada vaga do tráfego ganha, uma vez, um tipo (carro,
 * moto, caminhão, ônibus), uma aparência e as cores (M11); uma instância por
 * vaga no componente da malha dela (vaga vazia fica com escala zero),
 * transformações e fase das rodas atualizadas em lote uma vez por quadro e
 * interpoladas entre o passo anterior e o atual da simulação.
 */
UCLASS()
class QUADRA_API AQuadraTrafficRenderer : public AActor
{
	GENERATED_BODY()

public:
	AQuadraTrafficRenderer();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	int32 GetVisibleVehicles() const { return VisibleVehicles; }
	double GetLastUpdateMs() const { return LastUpdateMs; }
	int32 GetMeshCount() const { return Meshes.Num(); }
	/** Quantas vagas caíram em cada tipo do visual.json (para o roteiro conferir a mistura). */
	TArray<int32> CountByKind() const;
	/** The plain cars, for the parked ones (13.0). Empty until the meshes are made. */
	struct FCarMesh { UStaticMesh* Mesh = nullptr; UMaterialInterface* Material = nullptr; FLinearColor Second = FLinearColor::Black; };
	TArray<FCarMesh> GetCarMeshes(const struct FQuadraVisualConfig& Visual) const;

private:
	void BuildMeshes(const UQuadraCitySubsystem& City);
	void AssignSlot(const UQuadraCitySubsystem& City, int32 Slot);

	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> Meshes;

	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> Vats;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	/** Um componente por malha. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Components;

	/** Por malha: o tipo dela e a volta da roda em metros. */
	TArray<int32> MeshKind;
	TArray<double> MeshWheelTurnM;

	/** Por vaga do tráfego (SoA): a malha, a instância dentro dela, as cores, a fase das rodas e onde foi desenhada. */
	TArray<int32> SlotMesh;
	TArray<int32> SlotIndex;
	/** M13: a mesma vaga também tem uma instância de veículo de serviço; aparece a que a classe pedir. */
	TArray<int32> SlotServiceMesh;
	TArray<int32> SlotServiceIndex;
	/** M16: a malha do ônibus de linha, a instância de ônibus de cada vaga e as dos ônibus parados no ponto. */
	int32 BusMesh = INDEX_NONE;
	TArray<int32> SlotBusIndex;
	TArray<int32> ParkedIndex;
	TArray<FLinearColor> SlotColor;
	TArray<FLinearColor> SlotColor2;
	TArray<double> SlotPhase;
	TArray<FVector2D> SlotLastXY;

	TArray<TArray<FTransform>> Transforms;
	TArray<TArray<float>> CustomData;
	int32 VisibleVehicles = 0;
	/** O último quadro desenhado: passo, mistura entre passos e vagas. */
	int32 DrawnSlots = -1;
	int64 DrawnStep = -1;
	double DrawnAlpha = -1.0;
	double LastUpdateMs = 0.0;
};
