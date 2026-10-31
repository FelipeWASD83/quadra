#include "QuadraTransitRenderer.h"
#include "QuadraCitySubsystem.h"
#include "QuadraWorldVisuals.h"
#include "RoadGeometry.h"
#include "Transit.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AQuadraTransitRenderer::AQuadraTransitRenderer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Cube = CubeMesh.Object;
}

void AQuadraTransitRenderer::BeginPlay()
{
	Super::BeginPlay();
	Material = LoadObject<UMaterialInterface>(nullptr, AQuadraWorldVisuals::SolidMaterialPath);
	Parts = NewObject<UInstancedStaticMeshComponent>(this, TEXT("PontosDeOnibus"));
	Parts->SetupAttachment(RootComponent);
	Parts->SetStaticMesh(Cube);
	Parts->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Parts->SetMobility(EComponentMobility::Movable);
	Parts->SetNumCustomDataFloats(3);
	if (Material)
	{
		Parts->SetMaterial(0, Material);
	}
	Parts->RegisterComponent();
}

void AQuadraTransitRenderer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>();
	if (!City || !City->IsReady() || !Parts)
	{
		return;
	}
	const FCitySimulation& Sim = City->GetSim();
	const FTransitSystem& Transit = Sim.GetTransit();
	if (Transit.GetVersion() == SeenVersion && Sim.GetRoads().GetVersion() == SeenRoads)
	{
		return;
	}
	SeenVersion = Transit.GetVersion();
	SeenRoads = Sim.GetRoads().GetVersion();
	const FQuadraVisualConfig& Visual = City->GetPresentation().Visual;
	const FCityData& Data = Sim.GetData();

	// A cor de cada ponto: a da primeira linha que passa nele.
	TMap<int32, int32> StopColor;
	for (int32 L = 0; L < Transit.NumLineSlots(); ++L)
	{
		if (Transit.IsLineAlive(L))
		{
			for (const int32 Stop : Transit.GetLine(L).Stops)
			{
				StopColor.FindOrAdd(Stop, Transit.GetLine(L).Color);
			}
		}
	}
	TArray<FTransform> Transforms;
	TArray<float> Colors;
	const double U = 1.0 / 100.0 * QuadraUnitsPerMeter;
	auto Add = [&](const FVector2D& At, double Z, const FVector& SizeM, float Yaw, const FLinearColor& Color)
	{
		Transforms.Add(FTransform(FRotator(0.0, Yaw, 0.0), FVector(At.X, At.Y, Z) * QuadraUnitsPerMeter, SizeM * U));
		Colors.Append({ Color.R, Color.G, Color.B });
	};
	DrawnStops = 0;
	for (int32 i = 0; i < Transit.NumStopSlots(); ++i)
	{
		if (!Transit.IsStopAlive(i) || !Sim.GetRoads().IsAlive(Transit.GetStop(i).Edge))
		{
			continue;
		}
		const FBusStop& Stop = Transit.GetStop(i);
		const FRoadEdge& E = Sim.GetRoads().GetEdge(Stop.Edge);
		const RoadGeometry::FPolylinePoint P = RoadGeometry::PointAt(E.Points, Stop.AlongA);
		const FVector2D Right = FVector2D(P.Tangent.Y, -P.Tangent.X) * Stop.Side;
		const double Half = Data.Roads.Types.IsValidIndex(E.Type) ? Data.Roads.Types[E.Type].WidthM * 0.5 : 4.0;
		// A célula de zona começa na beira da via: o abrigo fica colado no meio-fio, em 1,3 m de calçada.
		const FVector2D Shelter = P.Point + Right * (Half + 0.7);
		const float Yaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(P.Tangent.Y, P.Tangent.X)));
		const double Ground = City->GroundM(Shelter);
		const int32* Color = StopColor.Find(i);
		const FLinearColor Sign = Color && Visual.BusLineColors.Num() ? Visual.BusLineColors[*Color % Visual.BusLineColors.Num()] : Visual.StopIdleColor;
		const FLinearColor Frame = Visual.StopShelterColor;
		const FLinearColor Dark = Frame * 0.6f;
		// Abrigo: teto com faixa da cor da linha, painel de trás, dois pés e o banco.
		Add(Shelter, Ground + 2.5, FVector(3.2, 1.3, 0.12), Yaw, Frame);
		Add(Shelter - Right * 0.62, Ground + 2.38, FVector(3.2, 0.06, 0.18), Yaw, Sign);
		Add(Shelter + Right * 0.55, Ground + 1.25, FVector(3.2, 0.06, 2.4), Yaw, Frame * 0.85f);
		Add(Shelter - P.Tangent * 1.5 - Right * 0.45, Ground + 1.25, FVector(0.1, 0.1, 2.5), Yaw, Dark);
		Add(Shelter + P.Tangent * 1.5 - Right * 0.45, Ground + 1.25, FVector(0.1, 0.1, 2.5), Yaw, Dark);
		Add(Shelter + Right * 0.3, Ground + 0.45, FVector(2.4, 0.4, 0.08), Yaw, Dark);
		// Poste com a placa da cor da linha, na beira do meio-fio.
		const FVector2D Pole = P.Point + Right * (Half + 0.25) + P.Tangent * 2.4;
		Add(Pole, Ground + 1.5, FVector(0.08, 0.08, 3.0), Yaw, Dark);
		Add(Pole, Ground + 2.85, FVector(0.08, 0.7, 0.5), Yaw, Sign);
		++DrawnStops;
	}
	Parts->ClearInstances();
	if (Transforms.Num() > 0)
	{
		Parts->AddInstances(Transforms, false, true, false);
		Parts->SetCustomData(0, Transforms.Num() - 1, Colors, true);
	}
}
