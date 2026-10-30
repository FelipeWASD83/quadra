#include "QuadraWeatherRenderer.h"
#include "QuadraPhotoMode.h"
#include "QuadraCitySubsystem.h"
#include "QuadraConfig.h"
#include "QuadraMeshBuilder.h"
#include "QuadraSimLog.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RandomStream.h"

namespace
{
	/** Caixas em volta da câmera: 5 x 5 no chão e 3 de altura. */
	constexpr int32 WeatherSpanXY = 2;
	constexpr int32 WeatherSpanZ = 1;

	/**
	 * Uma caixa de BoxM com Count partículas em cruz (dois retângulos cruzados, visíveis de qualquer lado).
	 * Cor do canto, igual nos quatro cantos da partícula: R sorteio (quem aparece com pouca chuva),
	 * G a altura do meio na caixa (0 a 1, a queda parte daqui), B a fase do balanço.
	 */
	UStaticMesh* BuildParticles(UObject* Outer, FName Name, int32 Count, double BoxM, double WidthM, double HeightM, uint32 Seed)
	{
		FRandomStream Random(static_cast<int32>(Seed));
		FQuadraMeshBuilder Mesh;
		const double Box = BoxM * 100.0;
		for (int32 i = 0; i < Count; ++i)
		{
			const FVector C(Random.FRandRange(-0.5f, 0.5f) * Box, Random.FRandRange(-0.5f, 0.5f) * Box, Random.FRand() * Box);
			const FLinearColor Tag(Random.FRand(), static_cast<float>(C.Z / Box), Random.FRand(), 1.f);
			const double W = WidthM * 50.0, H = HeightM * 50.0;
			const double Yaw = Random.FRand() * UE_PI;
			const FVector A(FMath::Cos(Yaw), FMath::Sin(Yaw), 0.0);
			const FVector B(-A.Y, A.X, 0.0);
			for (const FVector& Side : { A, B })
			{
				const FVector Normal = FVector::CrossProduct(Side, FVector::UpVector);
				Mesh.AddFace({ C - Side * W - FVector(0, 0, H), C + Side * W - FVector(0, 0, H), C + Side * W + FVector(0, 0, H), C - Side * W + FVector(0, 0, H) }, Normal, 0, Tag,
					{ FVector2D(0, 1), FVector2D(1, 1), FVector2D(1, 0), FVector2D(0, 0) });
			}
		}
		return Mesh.Build(Outer, Name, 1);
	}
}

AQuadraWeatherRenderer::AQuadraWeatherRenderer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
}

UInstancedStaticMeshComponent* AQuadraWeatherRenderer::MakeLayer(UStaticMesh* Mesh, UMaterialInstanceDynamic* Material, const TCHAR* Name)
{
	UInstancedStaticMeshComponent* Layer = NewObject<UInstancedStaticMeshComponent>(this, Name);
	Layer->SetupAttachment(RootComponent);
	Layer->SetStaticMesh(Mesh);
	Layer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Layer->SetCastShadow(false);
	Layer->SetMobility(EComponentMobility::Movable);
	if (Material)
	{
		Layer->SetMaterial(0, Material);
	}
	Layer->RegisterComponent();
	TArray<FTransform> Boxes;
	for (int32 X = -WeatherSpanXY; X <= WeatherSpanXY; ++X)
	{
		for (int32 Y = -WeatherSpanXY; Y <= WeatherSpanXY; ++Y)
		{
			for (int32 Z = -WeatherSpanZ; Z <= WeatherSpanZ; ++Z)
			{
				Boxes.Add(FTransform(FVector(X, Y, Z) * BoxM * 100.0));
			}
		}
	}
	Layer->AddInstances(Boxes, false, false, false);
	// A queda sai da caixa pelo material: sem folga nos limites, a borda some na tela.
	Layer->SetBoundsScale(1.5f);
	Layer->SetVisibility(false);
	return Layer;
}

void AQuadraWeatherRenderer::Build(const UQuadraCitySubsystem& City)
{
	const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
	BoxM = Visual.WeatherBoxM;
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Quadra/Materiais/M_Precipitacao.M_Precipitacao"));
	if (!Base)
	{
		UE_LOG(LogCity, Error, TEXT("Material M_Precipitacao não existe: rode o preparar.ps1."));
		return;
	}
	RainMesh = BuildParticles(this, TEXT("Chuva"), Visual.RainDrops, BoxM, Visual.RainWidthM, Visual.RainLengthM, 0xC4u);
	SnowMesh = BuildParticles(this, TEXT("Neve"), Visual.SnowFlakes, BoxM, Visual.SnowSizeM, Visual.SnowSizeM, 0x5Bu);
	RainMaterial = UMaterialInstanceDynamic::Create(Base, this);
	RainMaterial->SetScalarParameterValue(TEXT("Velocidade"), static_cast<float>(Visual.RainSpeedMs * 100.0));
	RainMaterial->SetScalarParameterValue(TEXT("Altura"), static_cast<float>(BoxM * 100.0));
	RainMaterial->SetScalarParameterValue(TEXT("Inclinacao"), static_cast<float>(Visual.RainSlant));
	RainMaterial->SetScalarParameterValue(TEXT("Balanco"), 0.f);
	RainMaterial->SetScalarParameterValue(TEXT("Opacidade"), static_cast<float>(Visual.RainOpacity));
	RainMaterial->SetVectorParameterValue(TEXT("Cor"), Visual.RainColor);
	SnowMaterial = UMaterialInstanceDynamic::Create(Base, this);
	SnowMaterial->SetScalarParameterValue(TEXT("Velocidade"), static_cast<float>(Visual.SnowSpeedMs * 100.0));
	SnowMaterial->SetScalarParameterValue(TEXT("Altura"), static_cast<float>(BoxM * 100.0));
	SnowMaterial->SetScalarParameterValue(TEXT("Inclinacao"), 0.f);
	SnowMaterial->SetScalarParameterValue(TEXT("Balanco"), static_cast<float>(Visual.SnowSwayM * 100.0));
	SnowMaterial->SetScalarParameterValue(TEXT("Opacidade"), static_cast<float>(Visual.SnowOpacity));
	SnowMaterial->SetVectorParameterValue(TEXT("Cor"), Visual.SnowColor);
	Rain = MakeLayer(RainMesh, RainMaterial, TEXT("CamadaChuva"));
	Snow = MakeLayer(SnowMesh, SnowMaterial, TEXT("CamadaNeve"));
}

void AQuadraWeatherRenderer::Tick(float DeltaSeconds)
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
	if (!Rain)
	{
		Build(*City);
		if (!Rain)
		{
			return;
		}
	}
	const FWeatherMix Mix = City->GetSim().GetWeatherMix();
	RainShown = Mix.Rain;
	SnowShown = Mix.Snow;
	Rain->SetVisibility(Mix.Rain > 0.01);
	Snow->SetVisibility(Mix.Snow > 0.01);
	RainMaterial->SetScalarParameterValue(TEXT("Intensidade"), static_cast<float>(Mix.Rain));
	SnowMaterial->SetScalarParameterValue(TEXT("Intensidade"), static_cast<float>(Mix.Snow));
	if (Mix.Rain <= 0.01 && Mix.Snow <= 0.01)
	{
		return;
	}
	// A grade segue a câmera de caixa em caixa: as gotas ficam presas ao mundo e não deslizam com ela.
	FVector Eye = FVector::ZeroVector;
	if (const APlayerController* Controller = GetWorld()->GetFirstPlayerController())
	{
		FRotator Unused;
		Controller->GetPlayerViewPoint(Eye, Unused);
	}
	const double Box = BoxM * 100.0;
	const FIntVector Cell(FMath::FloorToInt32(Eye.X / Box), FMath::FloorToInt32(Eye.Y / Box), FMath::FloorToInt32(Eye.Z / Box));
	if (Cell != LastCell)
	{
		LastCell = Cell;
		const FVector Origin = FVector(Cell.X, Cell.Y, Cell.Z) * Box;
		Rain->SetWorldLocation(Origin);
		Snow->SetWorldLocation(Origin);
	}
}
