#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuadraConfig.h"
#include "QuadraWorldVisuals.generated.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UPostProcessComponent;
class UMaterialParameterCollection;
class UVolumetricCloudComponent;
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
	virtual void Tick(float DeltaSeconds) override;

	/** Hora do dia que a luz mostra (M11); o roteiro de foto força uma. */
	double GetHour() const { return Hour; }
	void SetHourOverride(TOptional<double> InHour) { HourOverride = InHour; }
	/** 0 de dia, 1 de noite (o sol abaixo do horizonte). */
	double GetNight() const { return Night; }
	/** Clima na tela (M11): o quanto o chão está molhado e coberto de neve agora (0 a 1). */
	double GetWetness() const { return Wetness; }
	double GetSnowCover() const { return SnowCover; }
	int32 GetLightningCount() const { return LightningCount; }
	static const TCHAR* CollectionPath;
	/** Where the lamps have real lights (13.0): the painted pools fade out in there. Radius 0 brings all of them back. */
	void SetStreetLightArea(const FVector2D& CenterM, double RadiusM);

	/** Build tool in hand: the grid and the zone colours fade in over the natural ground. */
	void SetBuildView(bool bOn) { bBuildView = bOn; }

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

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UDirectionalLightComponent> Moon;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UVolumetricCloudComponent> Clouds;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UExponentialHeightFogComponent> Fog;

	/** Exposição (M11): a câmera não pode clarear a noite até virar dia nublado. */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPostProcessComponent> PostProcess;

	/** Clarão do raio na tempestade (M11): luz direcional sem sombra, só por um instante. */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UDirectionalLightComponent> Lightning;

	UPROPERTY()
	TObjectPtr<UMaterialParameterCollection> Collection;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> GroundMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CursorMaterial;

	FLinearColor CursorColors[QuadraToolCount];
	double CellSizeM = 8.0;
	double CursorHeightM = 0.4;
	double GroundHeightM = 0.0;
	double Hour = 9.0;
	double Night = 0.0;
	TOptional<double> HourOverride;
	double SunLux = 8.0;
	double SunMaxElevationDeg = 52.0;
	double SunYawDeg = 35.0;
	double SunriseHour = 6.0;
	double SunsetHour = 18.0;
	double MoonLux = 0.5;
	double NightExposureBias = -3.0;
	double DayMinEv = 1.5;
	double BaseFogDensity = 0.002;
	FLinearColor BaseFogColor = FLinearColor(0.45f, 0.55f, 0.7f);
	double Wetness = 0.0;
	double SnowCover = 0.0;
	double BuildView = 0.0;
	bool bBuildView = false;
	double FlashLeft = 0.0;
	double FlashLength = 0.0;
	int32 LightningCount = 0;
	FRandomStream FlashRandom;
	FQuadraVisualConfig WeatherLook;
	double RecaptureClock = 0.0;
};
