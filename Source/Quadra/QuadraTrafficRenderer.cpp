#include "QuadraTrafficRenderer.h"
#include "QuadraCitySubsystem.h"
#include "QuadraSimLog.h"
#include "QuadraWorldVisuals.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 VehicleColorFloats = 3;
}

AQuadraTrafficRenderer::AQuadraTrafficRenderer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Cube = CubeMesh.Object;
}

void AQuadraTrafficRenderer::BeginPlay()
{
	Super::BeginPlay();
	Vehicles = NewObject<UInstancedStaticMeshComponent>(this, TEXT("Veiculos"));
	Vehicles->SetupAttachment(RootComponent);
	Vehicles->SetStaticMesh(Cube);
	Vehicles->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Vehicles->SetNumCustomDataFloats(VehicleColorFloats);
	Vehicles->SetMobility(EComponentMobility::Movable);
	Vehicles->SetCastShadow(true);
	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, AQuadraWorldVisuals::SolidMaterialPath))
	{
		Vehicles->SetMaterial(0, Material);
	}
	else
	{
		UE_LOG(LogTraffic, Error, TEXT("Material %s não existe: rode o preparar.ps1."), AQuadraWorldVisuals::SolidMaterialPath);
	}
	Vehicles->RegisterComponent();
}

void AQuadraTrafficRenderer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>();
	if (!City || !City->IsReady() || !Vehicles)
	{
		return;
	}
	const double Start = FPlatformTime::Seconds();
	const FCitySimulation& Sim = City->GetSim();
	const FTrafficSystem& Traffic = Sim.GetTraffic();
	const FQuadraVisualConfig& Visual = City->GetPresentation().Visual;
	const int32 Slots = Traffic.GetSlotCount();

	// Vaga nova ganha instância e cor uma vez só; a cor fica presa à vaga.
	const int32 Existing = Vehicles->GetInstanceCount();
	if (Slots > Existing)
	{
		TArray<FTransform> Added;
		Added.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), Slots - Existing);
		Vehicles->AddInstances(Added, false, false, false);
		for (int32 Slot = Existing; Slot < Slots; ++Slot)
		{
			const FLinearColor Color = Visual.VehicleColors.Num() > 0
				? Visual.VehicleColors[HashCombine(::GetTypeHash(Slot), 0x2545F491u) % Visual.VehicleColors.Num()]
				: FLinearColor::White;
			Vehicles->SetCustomDataValue(Slot, 0, Color.R, false);
			Vehicles->SetCustomDataValue(Slot, 1, Color.G, false);
			Vehicles->SetCustomDataValue(Slot, 2, Color.B, Slot == Slots - 1);
		}
	}

	const double Alpha = Sim.GetClock().GetAlpha();
	const double Length = Sim.GetData().Traffic.VehicleLengthM;
	const FVector Scale = FVector(Length, Visual.VehicleWidthM, Visual.VehicleHeightM) * QuadraUnitsPerMeter / QuadraBasicShapeSizeUU;
	const double Lift = Visual.RoadHeightM + Visual.VehicleHeightM * 0.5;
	const FRoadGraph& Roads = Sim.GetRoads();
	const bool bRelief = !Sim.GetTerrain().IsFlat();
	Transforms.SetNum(Vehicles->GetInstanceCount());
	VisibleVehicles = 0;
	for (int32 Slot = 0; Slot < Transforms.Num(); ++Slot)
	{
		if (!Traffic.IsAlive(Slot))
		{
			Transforms[Slot] = FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
			continue;
		}
		const FTrafficSystem::FVehicleView View = Traffic.GetView(Slot);
		const FVector2D XY = FMath::Lerp(View.PrevXY, View.XY, Alpha);
		const float Yaw = View.PrevYawDeg + FMath::FindDeltaAngleDegrees(View.PrevYawDeg, View.YawDeg) * static_cast<float>(Alpha);
		// No relevo, a altura do tabuleiro onde o carro é desenhado (o perfil do trecho já está guardado).
		double DeckM = 0.0;
		if (bRelief)
		{
			const FDirectedEdge Edge = Traffic.GetEdgeOf(Slot);
			const FRoadProfile* Profile = Roads.IsAlive(Edge.Edge) ? City->GetRoadProfile(Edge.Edge) : nullptr;
			DeckM = Profile ? Profile->DeckAt(Traffic.GetDrawnAlongA(Roads, Sim.GetData(), Slot)) : City->GroundM(XY);
		}
		Transforms[Slot] = FTransform(FRotator(0.0, Yaw, 0.0), FVector(XY.X, XY.Y, DeckM + Lift) * QuadraUnitsPerMeter, Scale);
		++VisibleVehicles;
	}
	if (Transforms.Num() > 0)
	{
		Vehicles->BatchUpdateInstancesTransforms(0, Transforms, false, true, true);
	}
	LastUpdateMs = (FPlatformTime::Seconds() - Start) * 1000.0;
}
