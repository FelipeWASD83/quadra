#include "QuadraWorldVisuals.h"
#include "QuadraPhotoMode.h"
#include "QuadraSimLog.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/PostProcessComponent.h"
#include "QuadraCitySubsystem.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

const TCHAR* AQuadraWorldVisuals::GroundMaterialPath = TEXT("/Game/Quadra/Materiais/M_Chao.M_Chao");
const TCHAR* AQuadraWorldVisuals::SolidMaterialPath = TEXT("/Game/Quadra/Materiais/M_Solido.M_Solido");
const TCHAR* AQuadraWorldVisuals::CollectionPath = TEXT("/Game/Quadra/Materiais/MPC_Quadra.MPC_Quadra");

namespace
{
	/** O chão cobre três vezes o mapa, para a borda não acabar no vazio quando a câmera olha longe. */
	constexpr double GroundScaleOverMap = 3.0;

	UMaterialInstanceDynamic* MakeMaterial(UStaticMeshComponent* Component, const TCHAR* Path, UObject* Outer)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, Path);
		if (!Base)
		{
			UE_LOG(LogCity, Error, TEXT("Material %s não existe: rode o preparar.ps1 (ele gera os materiais)."), Path);
			return nullptr;
		}
		UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Base, Outer);
		Component->SetMaterial(0, Instance);
		return Instance;
	}
}

AQuadraWorldVisuals::AQuadraWorldVisuals()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));

	Ground = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Chao"));
	Ground->SetupAttachment(RootComponent);
	Ground->SetStaticMesh(PlaneMesh.Object);
	Ground->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ground->SetCastShadow(false);
	// Móvel porque o tamanho só é conhecido quando o geral.json carrega.
	Ground->SetMobility(EComponentMobility::Movable);

	Cursor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cursor"));
	Cursor->SetupAttachment(RootComponent);
	Cursor->SetStaticMesh(CubeMesh.Object);
	Cursor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Cursor->SetCastShadow(false);
	Cursor->SetMobility(EComponentMobility::Movable);
	Cursor->SetVisibility(false);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sol"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetAtmosphereSunLight(true);
	Sun->SetAtmosphereSunLightIndex(0);
	// Sol e lua são duas luzes direcionais: o sol manda na translucidez e na névoa.
	Sun->ForwardShadingPriority = 1;

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosfera"));
	Atmosphere->SetupAttachment(RootComponent);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("LuzDoCeu"));
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->SetRealTimeCapture(true);

	// Lua: segunda luz da atmosfera, fraca e azulada; acende quando o sol se põe.
	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Lua"));
	Moon->SetupAttachment(RootComponent);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetAtmosphereSunLight(true);
	Moon->SetAtmosphereSunLightIndex(1);
	// Luar quase não marca sombra e uma segunda sombra direcional custa caro.
	Moon->SetCastShadows(false);
	Moon->ForwardShadingPriority = 0;

	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Nuvens"));
	Clouds->SetupAttachment(RootComponent);

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Nevoa"));
	Fog->SetupAttachment(RootComponent);

	Lightning = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Raio"));
	Lightning->SetupAttachment(RootComponent);
	Lightning->SetCastShadows(false);
	Lightning->SetIntensity(0.f);
	Lightning->SetVisibility(false);
	Lightning->ForwardShadingPriority = 0;
	Lightning->SetWorldRotation(FRotator(-70.0, 20.0, 0.0));
	FlashRandom.Initialize(0x4A10);

	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Exposicao"));
	PostProcess->SetupAttachment(RootComponent);
	PostProcess->bUnbound = true;
	PostProcess->Settings.bOverride_AutoExposureBias = true;
	PostProcess->Settings.AutoExposureBias = 0.f;
	PostProcess->Settings.bOverride_AutoExposureMinBrightness = true;
	// Grade (13.0): warmer lights, cool but not blue shadows, a little more contrast and colour, soft glow on the lamps.
	FPostProcessSettings& Look = PostProcess->Settings;
	Look.bOverride_ColorSaturation = true;
	Look.ColorSaturation = FVector4(1.0, 1.0, 1.0, 1.06);
	Look.bOverride_ColorContrast = true;
	Look.ColorContrast = FVector4(1.0, 1.0, 1.0, 1.05);
	Look.bOverride_ColorGainHighlights = true;
	Look.ColorGainHighlights = FVector4(1.04, 1.01, 0.95, 1.0);
	Look.bOverride_ColorSaturationShadows = true;
	Look.ColorSaturationShadows = FVector4(1.0, 1.0, 1.0, 0.72);
	Look.bOverride_BloomIntensity = true;
	Look.BloomIntensity = 0.55f;
	Look.bOverride_VignetteIntensity = true;
	Look.VignetteIntensity = 0.18f;
	Look.bOverride_AmbientOcclusionIntensity = true;
	Look.AmbientOcclusionIntensity = 0.8f;
	Look.bOverride_AmbientOcclusionRadius = true;
	Look.AmbientOcclusionRadius = 220.f;
}

void AQuadraWorldVisuals::SetStreetLightArea(const FVector2D& CenterM, double RadiusM)
{
	if (Collection)
	{
		UKismetMaterialLibrary::SetVectorParameterValue(this, Collection, TEXT("Postes"),
			FLinearColor(static_cast<float>(CenterM.X * QuadraUnitsPerMeter), static_cast<float>(CenterM.Y * QuadraUnitsPerMeter), static_cast<float>(RadiusM * QuadraUnitsPerMeter), 0.f));
	}
}

void AQuadraWorldVisuals::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (AQuadraPhotoMode::IsCapturing())
	{
		return;
	}
	const UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>();
	if (!City || !City->IsReady())
	{
		return;
	}
	const FCityClock& Clock = City->GetSim().GetClock();
	Hour = HourOverride.IsSet() ? HourOverride.GetValue() : Clock.GetHourOfDay(Clock.GetAlpha());

	// Sol: sobe do leste no nascer, passa a inclinação máxima ao meio-dia, desce no pôr; de noite, embaixo.
	const double DayLength = FMath::Max(1.0, SunsetHour - SunriseHour);
	const double DayT = (Hour - SunriseHour) / DayLength;
	const double Elevation = FMath::Sin(DayT * UE_DOUBLE_PI) * SunMaxElevationDeg;
	const double Yaw = SunYawDeg + (DayT - 0.5) * 160.0;
	Sun->SetWorldRotation(FRotator(-Elevation, Yaw, 0.0));
	// A noite chega com o sol uns graus abaixo do horizonte (crepúsculo).
	Night = FMath::Clamp((4.0 - Elevation) / 10.0, 0.0, 1.0);

	// Clima (M11): céu fechado tira sol, a neblina engrossa, o chão molha depressa e seca devagar,
	// a neve cobre e derrete ainda mais devagar; tudo no tempo de jogo (em 4x molha quatro vezes mais rápido).
	const FWeatherMix Mix = City->GetSim().GetWeatherMix();
	const double GameDt = DeltaSeconds * Clock.GetMultiplier();
	auto Approach = [GameDt](double Value, double Target, double UpSeconds, double DownSeconds)
	{
		const double Seconds = Target > Value ? UpSeconds : DownSeconds;
		const double Step = GameDt / FMath::Max(0.01, Seconds);
		return Target > Value ? FMath::Min(Target, Value + Step) : FMath::Max(Target, Value - Step);
	};
	Wetness = Approach(Wetness, FMath::Max(Mix.Rain, Mix.Snow * 0.3), WeatherLook.WetSeconds, WeatherLook.DrySeconds);
	SnowCover = Approach(SnowCover, Mix.Snow, WeatherLook.SnowCoverSeconds, WeatherLook.SnowMeltSeconds);
	// Na neblina a névoa quase não afina com a altura: o planalto da cidade fica bem acima do chão do mapa.
	const double FogAmount = FMath::Max(Mix.Fog, Mix.Rain * 0.25);
	Fog->SetFogDensity(static_cast<float>(BaseFogDensity + WeatherLook.WeatherFogDensity * FogAmount));
	Fog->SetFogHeightFalloff(static_cast<float>(FMath::Lerp(0.2, 0.01, FogAmount)));
	// Neblina é cinza clara, não o azul do céu; escurece junto com a noite.
	Fog->SetFogInscatteringColor(FMath::Lerp(BaseFogColor, FLinearColor(0.42f, 0.44f, 0.46f) * static_cast<float>(1.0 - 0.85 * Night), static_cast<float>(FogAmount)));
	const double Overcast = 1.0 - WeatherLook.CloudsDimSun * Mix.Clouds;
	// Raio: chance por segundo de jogo vinda dos raios por minuto; dois clarões rápidos cada.
	if (FlashLeft <= 0.0 && Mix.Lightning > 0.0 && FlashRandom.GetFraction() < Mix.Lightning / 60.0 * GameDt)
	{
		FlashLength = FlashRandom.FRandRange(0.25f, 0.45f);
		FlashLeft = FlashLength;
		++LightningCount;
	}
	double Flash = 0.0;
	if (FlashLeft > 0.0)
	{
		FlashLeft -= DeltaSeconds;
		const double T = 1.0 - FlashLeft / FlashLength;
		Flash = FMath::Max(0.0, FMath::Sin(T * UE_DOUBLE_PI * 3.0)) * (1.0 - T);
	}
	Lightning->SetIntensity(static_cast<float>(WeatherLook.LightningLux * Flash));
	Lightning->SetVisibility(Flash > 0.001);

	Sun->SetIntensity(SunLux * (1.0 - Night) * Overcast);
	Sun->SetVisibility(Night < 0.999);
	// Lua do outro lado do céu.
	Moon->SetWorldRotation(FRotator(-FMath::Max(20.0, -Elevation), Yaw + 180.0, 0.0));
	Moon->SetIntensity(MoonLux * Night);
	Moon->SetVisibility(Night > 0.001);
	// A exposição automática compensa a noite inteira; o viés tira essa compensação aos poucos.
	PostProcess->Settings.AutoExposureBias = static_cast<float>(NightExposureBias * Night);
	// By day the exposure has a floor, lower under clouds: a street of lawns does not turn white, and rain looks like rain.
	constexpr double NightFloor = -10.0;
	PostProcess->Settings.AutoExposureMinBrightness = static_cast<float>(FMath::Lerp(DayMinEv + FMath::Log2(FMath::Max(0.05, Overcast)) * 0.7, NightFloor, FMath::Square(Night)));

	if (!Collection)
	{
		Collection = LoadObject<UMaterialParameterCollection>(nullptr, CollectionPath);
	}
	if (Collection)
	{
		UKismetMaterialLibrary::SetScalarParameterValue(this, Collection, TEXT("Noite"), static_cast<float>(Night));
		UKismetMaterialLibrary::SetScalarParameterValue(this, Collection, TEXT("Chuva"), static_cast<float>(Wetness));
		UKismetMaterialLibrary::SetScalarParameterValue(this, Collection, TEXT("Neve"), static_cast<float>(SnowCover));
		BuildView = FMath::FInterpConstantTo(BuildView, bBuildView ? 1.0 : 0.0, DeltaSeconds, 6.0);
		UKismetMaterialLibrary::SetScalarParameterValue(this, Collection, TEXT("Obra"), static_cast<float>(BuildView));
	}
}

void AQuadraWorldVisuals::ApplyConfig(const FQuadraVisualConfig& Visual, double InCellSizeM, int32 CellsPerSide)
{
	CellSizeM = InCellSizeM;
	CursorHeightM = Visual.CursorHeightM;
	for (int32 i = 0; i < QuadraToolCount; ++i)
	{
		CursorColors[i] = Visual.CursorColors[i];
	}

	const double MapSizeUU = CellSizeM * CellsPerSide * QuadraUnitsPerMeter;
	const double GroundSizeUU = MapSizeUU * GroundScaleOverMap;
	Ground->SetWorldScale3D(FVector(GroundSizeUU / QuadraBasicShapeSizeUU, GroundSizeUU / QuadraBasicShapeSizeUU, 1.0));
	Ground->SetWorldLocation(FVector(0.0, 0.0, GroundHeightM * QuadraUnitsPerMeter));

	if (!GroundMaterial)
	{
		GroundMaterial = MakeMaterial(Ground, GroundMaterialPath, this);
	}
	if (GroundMaterial)
	{
		GroundMaterial->SetVectorParameterValue(TEXT("CorChao"), Visual.Ground);
		GroundMaterial->SetVectorParameterValue(TEXT("CorLinha"), Visual.GridLine);
		GroundMaterial->SetVectorParameterValue(TEXT("CorLinhaForte"), Visual.GridLineMajor);
		GroundMaterial->SetVectorParameterValue(TEXT("CorFora"), Visual.OutsideMap);
		GroundMaterial->SetScalarParameterValue(TEXT("TamanhoPlano"), GroundSizeUU);
		GroundMaterial->SetScalarParameterValue(TEXT("TamanhoCelula"), CellSizeM * QuadraUnitsPerMeter);
		GroundMaterial->SetScalarParameterValue(TEXT("CelulasLinhaForte"), Visual.CellsPerMajorLine);
		GroundMaterial->SetScalarParameterValue(TEXT("MeioMapa"), MapSizeUU * 0.5);
		GroundMaterial->SetScalarParameterValue(TEXT("EspessuraPx"), Visual.GridLinePixels);
	}

	if (!CursorMaterial)
	{
		CursorMaterial = MakeMaterial(Cursor, SolidMaterialPath, this);
	}
	const double CellUU = CellSizeM * QuadraUnitsPerMeter;
	Cursor->SetWorldScale3D(FVector(CellUU / QuadraBasicShapeSizeUU, CellUU / QuadraBasicShapeSizeUU, CursorHeightM * QuadraUnitsPerMeter / QuadraBasicShapeSizeUU));

	SunLux = Visual.SunLux;
	SunMaxElevationDeg = -Visual.SunPitchDeg;
	SunYawDeg = Visual.SunYawDeg;
	SunriseHour = Visual.SunriseHour;
	SunsetHour = Visual.SunsetHour;
	MoonLux = Visual.MoonLux;
	NightExposureBias = Visual.NightExposureBias;
	DayMinEv = Visual.DayMinEv;
	Moon->SetLightColor(Visual.MoonColor);
	Clouds->SetVisibility(Visual.bClouds);
	Fog->SetFogDensity(static_cast<float>(Visual.FogDensity));
	BaseFogDensity = Visual.FogDensity;
	BaseFogColor = Fog->FogInscatteringLuminance;
	WeatherLook = Visual;
	Lightning->SetLightColor(Visual.LightningColor);
	Sun->SetIntensity(Visual.SunLux);
	Sun->SetWorldRotation(FRotator(Visual.SunPitchDeg, Visual.SunYawDeg, 0.0));
	SkyLight->SetIntensity(Visual.SkyIntensity);
	SkyLight->RecaptureSky();
}

void AQuadraWorldVisuals::SetOverlay(UTexture* Texture, float Strength, double HalfExtentUU)
{
	if (!GroundMaterial)
	{
		return;
	}
	if (Texture)
	{
		GroundMaterial->SetTextureParameterValue(TEXT("Overlay"), Texture);
	}
	GroundMaterial->SetScalarParameterValue(TEXT("OverlayForca"), Strength);
	GroundMaterial->SetScalarParameterValue(TEXT("MeioOverlay"), HalfExtentUU);
}

void AQuadraWorldVisuals::SetGroundHeight(double HeightM)
{
	GroundHeightM = HeightM;
	Ground->SetWorldLocation(FVector(0.0, 0.0, GroundHeightM * QuadraUnitsPerMeter));
}

void AQuadraWorldVisuals::ShowCursor(bool bVisible, const FVector2D& CellCenterM, double LowM, double HighM, EQuadraTool Tool)
{
	if (AQuadraPhotoMode::IsCapturing())
	{
		return;
	}
	Cursor->SetVisibility(bVisible);
	if (!bVisible)
	{
		return;
	}
	// O cubo básico tem o centro no meio: vai do chão mais baixo da célula até a altura do cursor acima do mais alto.
	const double CellUU = CellSizeM * QuadraUnitsPerMeter;
	const double Tall = HighM - LowM + CursorHeightM;
	Cursor->SetWorldScale3D(FVector(CellUU / QuadraBasicShapeSizeUU, CellUU / QuadraBasicShapeSizeUU, Tall * QuadraUnitsPerMeter / QuadraBasicShapeSizeUU));
	Cursor->SetWorldLocation(FVector(CellCenterM.X, CellCenterM.Y, LowM + Tall * 0.5) * QuadraUnitsPerMeter);
	if (CursorMaterial)
	{
		CursorMaterial->SetVectorParameterValue(TEXT("Cor"), CursorColors[static_cast<int32>(Tool)]);
	}
}
