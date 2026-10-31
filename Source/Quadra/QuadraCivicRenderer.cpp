#include "QuadraCivicRenderer.h"
#include "Condo.h"
#include "QuadraCitySubsystem.h"
#include "QuadraWorldVisuals.h"
#include "RoadGeometry.h"
#include "RoadProfile.h"
#include "Traffic.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AQuadraCivicRenderer::AQuadraCivicRenderer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Cube = CubeMesh.Object;
}

void AQuadraCivicRenderer::BeginPlay()
{
	Super::BeginPlay();
	Material = LoadObject<UMaterialInterface>(nullptr, AQuadraWorldVisuals::SolidMaterialPath);
	Parts = NewObject<UInstancedStaticMeshComponent>(this, TEXT("PedagioECondominio"));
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

void AQuadraCivicRenderer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>();
	if (!City || !City->IsReady() || !Parts)
	{
		return;
	}
	const FCitySimulation& Sim = City->GetSim();
	const FRoadGraph& Roads = Sim.GetRoads();
	const TMap<int32, FTrafficSystem::FTollBooth>& Booths = Sim.GetTraffic().GetBooths();
	// As cabines não têm versão: a assinatura é o trecho, a geração e a posição de cada uma.
	uint32 BoothHash = static_cast<uint32>(Booths.Num());
	for (const TPair<int32, FTrafficSystem::FTollBooth>& B : Booths)
	{
		BoothHash = HashCombineFast(BoothHash, HashCombineFast(GetTypeHash(B.Key), HashCombineFast(B.Value.Generation, GetTypeHash(B.Value.AlongA))));
	}
	const FCondominiums& Condos = Sim.GetCondos();
	if (BoothHash == SeenBooths && Condos.GetVersion() == SeenCondos && Roads.GetVersion() == SeenRoads)
	{
		return;
	}
	SeenBooths = BoothHash;
	SeenCondos = Condos.GetVersion();
	SeenRoads = Roads.GetVersion();
	const FQuadraVisualConfig& Visual = City->GetPresentation().Visual;
	const FCityData& Data = Sim.GetData();

	TArray<FTransform> Transforms;
	TArray<float> Colors;
	const double U = 1.0 / 100.0 * QuadraUnitsPerMeter;
	auto Add = [&](const FVector2D& At, double Z, const FVector& SizeM, float Yaw, const FLinearColor& Color)
	{
		Transforms.Add(FTransform(FRotator(0.0, Yaw, 0.0), FVector(At.X, At.Y, Z) * QuadraUnitsPerMeter, SizeM * U));
		Colors.Append({ Color.R, Color.G, Color.B });
	};

	// Cabines: cobertura na largura da via com a faixa amarela, dois pilares, a ilha do meio com a guarita e uma cancela por sentido.
	DrawnBooths = 0;
	for (const TPair<int32, FTrafficSystem::FTollBooth>& B : Booths)
	{
		const FRoadEdgeId Edge{ B.Key, B.Value.Generation };
		if (!Roads.IsAlive(Edge))
		{
			continue;
		}
		const FRoadEdge& E = Roads.GetEdge(Edge);
		const RoadGeometry::FPolylinePoint P = RoadGeometry::PointAt(E.Points, B.Value.AlongA);
		const FVector2D Across(-P.Tangent.Y, P.Tangent.X);
		const double Half = Data.Roads.Types.IsValidIndex(E.Type) ? Data.Roads.Types[E.Type].WidthM * 0.5 : 4.0;
		const FRoadProfile* Profile = City->GetRoadProfile(Edge);
		const double Deck = Profile ? Profile->DeckAt(B.Value.AlongA) : City->GroundM(P.Point);
		const float Yaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(P.Tangent.Y, P.Tangent.X)));
		const FLinearColor Frame = Visual.TollFrameColor;
		const FLinearColor Stripe = Visual.TollStripeColor;
		const double Span = Half * 2.0 + 2.0;
		Add(P.Point, Deck + 5.6, FVector(4.0, Span, 0.35), Yaw, Frame);
		Add(P.Point - P.Tangent * 2.0, Deck + 5.25, FVector(0.08, Span, 0.45), Yaw, Stripe);
		Add(P.Point + P.Tangent * 2.0, Deck + 5.25, FVector(0.08, Span, 0.45), Yaw, Stripe);
		for (const double Side : { -1.0, 1.0 })
		{
			Add(P.Point + Across * Side * (Half + 0.6), Deck + 2.8, FVector(0.5, 0.5, 5.6), Yaw, Frame * 0.8f);
			// Cancela: braço listrado no meio de cada sentido, parado na altura do para-choque.
			Add(P.Point + Across * Side * Half * 0.5 + P.Tangent * Side * 1.2, Deck + 1.0, FVector(0.08, Half * 0.8, 0.1), Yaw, Stripe);
		}
		Add(P.Point, Deck + 0.12, FVector(4.4, 1.4, 0.24), Yaw, Frame * 0.7f);
		Add(P.Point, Deck + 1.4, FVector(1.6, 1.0, 2.4), Yaw, Frame);
		Add(P.Point, Deck + 1.7, FVector(1.62, 1.02, 0.7), Yaw, Visual.TollGlassColor);
		++DrawnBooths;
	}

	// Muros: o contorno em pedaços. Rua correndo junto do lado empurra o muro para dentro, até a calçada; rua que
	// atravessa o lado abre o muro, e cada ponta da abertura ganha um pilar de portaria.
	DrawnGates = 0;
	DrawnWalls = 0;
	const double Step = Visual.CondoWallStepM;
	const double Clear = Data.Roads.MaxWidthM() * 0.5 + 1.0;
	// Onde fica o pedaço de muro no ponto P do lado (Dir ao longo, Inward para dentro): false se ali é abertura.
	auto Place = [&](FVector2D& Point, const FVector2D& Dir, const FVector2D& Inward) -> bool
	{
		double Along = 0.0, Distance = TNumericLimits<double>::Max();
		const FRoadEdgeId Near = Roads.FindNearestEdge(Point, Clear, &Along, &Distance);
		if (!Near.IsSet())
		{
			return true;
		}
		const FRoadEdge& E = Roads.GetEdge(Near);
		const double HalfRoad = Data.Roads.Types.IsValidIndex(E.Type) ? Data.Roads.Types[E.Type].WidthM * 0.5 : 4.0;
		if (Distance >= HalfRoad + 0.6)
		{
			return true;
		}
		const RoadGeometry::FPolylinePoint R = RoadGeometry::PointAt(E.Points, Along);
		if (FMath::Abs(FVector2D::DotProduct(R.Tangent, Dir)) < 0.7)
		{
			return false;
		}
		// Paralela: o muro vai para a calçada do lado de dentro.
		const double Side = FVector2D::DotProduct(Point - R.Point, Inward);
		Point += Inward * (HalfRoad + 0.6 - Side);
		return true;
	};
	for (int32 C = 0; C < Condos.NumSlots(); ++C)
	{
		if (!Condos.IsAlive(C))
		{
			continue;
		}
		const FBox2D& Box = Condos.Get(C).Box;
		const FVector2D Middle = Box.GetCenter();
		const FVector2D Corners[] = { Box.Min, FVector2D(Box.Max.X, Box.Min.Y), Box.Max, FVector2D(Box.Min.X, Box.Max.Y) };
		for (int32 Side = 0; Side < 4; ++Side)
		{
			const FVector2D A = Corners[Side];
			const FVector2D Bc = Corners[(Side + 1) % 4];
			const double Length = FVector2D::Distance(A, Bc);
			const FVector2D Dir = (Bc - A) / FMath::Max(Length, 0.01);
			FVector2D Inward(-Dir.Y, Dir.X);
			if (FVector2D::DotProduct(Middle - A, Inward) < 0.0)
			{
				Inward = -Inward;
			}
			const float Yaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)));
			const int32 Pieces = FMath::Max(1, FMath::CeilToInt32(Length / Step));
			const double PieceM = Length / Pieces;
			bool bLastOpen = false;
			FVector2D LastPoint = A;
			for (int32 i = 0; i < Pieces; ++i)
			{
				FVector2D Mid = A + Dir * (PieceM * (i + 0.5));
				const bool bOpen = !Place(Mid, Dir, Inward);
				if (bOpen != bLastOpen && i > 0)
				{
					// Pilar da portaria na divisa entre muro e abertura, no alinhamento do muro de antes.
					const FVector2D Post = (bOpen ? LastPoint : Mid) - Dir * (PieceM * 0.5) * (bOpen ? -1.0 : 1.0);
					Add(Post, City->GroundM(Post) + 1.6, FVector(0.7, 0.7, 3.2), Yaw, Visual.CondoGateColor);
					DrawnGates += bOpen ? 1 : 0;
				}
				bLastOpen = bOpen;
				if (!bOpen)
				{
					const double Ground = City->GroundM(Mid);
					Add(Mid, Ground + Visual.CondoWallHeightM * 0.5, FVector(PieceM + 0.05, 0.25, Visual.CondoWallHeightM), Yaw, Visual.CondoWallColor);
					Add(Mid, Ground + Visual.CondoWallHeightM + 0.05, FVector(PieceM + 0.05, 0.35, 0.1), Yaw, Visual.CondoWallColor * 0.8f);
					LastPoint = Mid;
					++DrawnWalls;
				}
			}
			// Pilar no canto, quando o canto não caiu em cima de uma rua.
			FVector2D Corner = A;
			if (Place(Corner, Dir, Inward) && FVector2D::Distance(Corner, A) < 0.01)
			{
				Add(A, City->GroundM(A) + Visual.CondoWallHeightM * 0.5 + 0.1, FVector(0.45, 0.45, Visual.CondoWallHeightM + 0.2), Yaw, Visual.CondoWallColor * 0.8f);
			}
		}
	}

	Parts->ClearInstances();
	if (Transforms.Num() > 0)
	{
		Parts->AddInstances(Transforms, false, true, false);
		Parts->SetCustomData(0, Transforms.Num() - 1, Colors, true);
	}
}
