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
 * O cenário fixo: o plano de fora do mapa (o relevo é do
 * AQuadraTerrainRenderer), sol, céu e o marcador da célula sob o mouse. Tudo
 * montado em código com as cores do visual.json; o mapa do editor é um mundo
 * vazio.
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
	/** O cursor vai do chão mais baixo da célula até a altura do cursor acima do mais alto. */
	void ShowCursor(bool bVisible, const FVector2D& CellCenterM, double LowM, double HighM, EQuadraTool Tool);
	/** Altura do plano de fora do mapa (o terreno põe no pé da parede da borda). */
	void SetGroundHeight(double HeightM);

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
	double GroundHeightM = 0.0;
};
