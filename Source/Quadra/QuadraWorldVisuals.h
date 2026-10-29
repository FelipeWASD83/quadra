#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuadraConfig.h"
#include "QuadraWorldVisuals.generated.h"

class UDirectionalLightComponent;
class UMaterialInstanceDynamic;
class UTexture;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UStaticMeshComponent;

/**
 * O cenário fixo: chão com a grade, sol, céu e o marcador da célula sob o
 * mouse. Tudo montado em código com as cores do visual.json; o mapa do editor
 * é um mundo vazio.
 */
UCLASS()
class QUADRA_API AQuadraWorldVisuals : public AActor
{
	GENERATED_BODY()

public:
	AQuadraWorldVisuals();

	void ApplyConfig(const FQuadraVisualConfig& Visual, double CellSizeM, int32 CellsPerSide);
	/** Mapa no chão: textura da grade, força da mistura (0 apaga) e meia largura da grade em unidades da Unreal. */
	void SetOverlay(UTexture* Texture, float Strength, double HalfExtentUU);
	void ShowCursor(bool bVisible, const FVector2D& CellCenterM, EQuadraTool Tool);

	static const TCHAR* GroundMaterialPath;
	static const TCHAR* SolidMaterialPath;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Ground;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Cursor;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkyAtmosphereComponent> Atmosphere;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> GroundMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CursorMaterial;

	FLinearColor CursorColors[QuadraToolCount];
	double CellSizeM = 8.0;
	double CursorHeightM = 0.4;
};
