#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuadraWeatherRenderer.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UQuadraCitySubsystem;
class UStaticMesh;

/**
 * Chuva e neve (M11) sem Niagara: uma malha com centenas de gotas (ou flocos)
 * numa caixa, repetida em instâncias numa grade em volta da câmera, presa ao
 * mundo (a grade anda de caixa em caixa). A queda, o balanço e a inclinação
 * saem do material (M_Precipitacao); a quantidade vem do tempo da simulação.
 */
UCLASS()
class QUADRA_API AQuadraWeatherRenderer : public AActor
{
	GENERATED_BODY()

public:
	AQuadraWeatherRenderer();

	virtual void Tick(float DeltaSeconds) override;

	/** Para o roteiro: o quanto de chuva e de neve está aparecendo agora. */
	double GetRainShown() const { return RainShown; }
	double GetSnowShown() const { return SnowShown; }

private:
	void Build(const UQuadraCitySubsystem& City);
	UInstancedStaticMeshComponent* MakeLayer(UStaticMesh* Mesh, UMaterialInstanceDynamic* Material, const TCHAR* Name);

	UPROPERTY()
	TObjectPtr<UStaticMesh> RainMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> SnowMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> RainMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SnowMaterial;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Rain;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Snow;

	FIntVector LastCell = FIntVector(MAX_int32);
	double RainShown = 0.0;
	double SnowShown = 0.0;
	double BoxM = 24.0;
};
