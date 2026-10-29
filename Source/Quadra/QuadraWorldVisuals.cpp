#include "QuadraWorldVisuals.h"
#include "QuadraSimLog.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

const TCHAR* AQuadraWorldVisuals::GroundMaterialPath = TEXT("/Game/Quadra/Materiais/M_Chao.M_Chao");
const TCHAR* AQuadraWorldVisuals::SolidMaterialPath = TEXT("/Game/Quadra/Materiais/M_Solido.M_Solido");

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
	PrimaryActorTick.bCanEverTick = false;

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

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosfera"));
	Atmosphere->SetupAttachment(RootComponent);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("LuzDoCeu"));
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->SetRealTimeCapture(true);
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
