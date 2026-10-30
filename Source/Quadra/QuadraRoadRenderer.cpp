#include "QuadraRoadRenderer.h"
#include "QuadraCitySubsystem.h"
#include "QuadraRoadMesh.h"
#include "QuadraSimLog.h"
#include "QuadraTools.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "RoadGeometry.h"
#include "Terrain.h"
#include "QuadraWorldVisuals.h"
#include "RoadProfile.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

const TCHAR* AQuadraRoadRenderer::MaterialPath = TEXT("/Game/Quadra/Materiais/M_Vertice.M_Vertice");

namespace
{
	/** A prévia fica acima da estrada para aparecer por cima dela. */
	constexpr double PreviewLiftM = 0.08;
	/** O desenho do grafo cru fica bem acima do chão para não sumir dentro do asfalto. */
	constexpr double DebugLiftM = 1.5;

	void Upload(UProceduralMeshComponent* Mesh, const FQuadraMeshData& Data)
	{
		if (Data.IsEmpty())
		{
			Mesh->ClearAllMeshSections();
			return;
		}
		Mesh->CreateMeshSection_LinearColor(0, Data.Vertices, Data.Triangles, Data.Normals, TArray<FVector2D>(), Data.Colors, TArray<FProcMeshTangent>(), false);
	}
}

AQuadraRoadRenderer::AQuadraRoadRenderer()
{
	PrimaryActorTick.bCanEverTick = true;
	// Depois da simulação andar (o subsystem roda no começo do quadro), para desenhar o estado novo.
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Cube = CubeMesh.Object;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	Plane = PlaneMesh.Object;
}

void AQuadraRoadRenderer::BeginPlay()
{
	Super::BeginPlay();
	Material = LoadObject<UMaterialInterface>(nullptr, MaterialPath);
	if (!Material)
	{
		UE_LOG(LogRoads, Error, TEXT("Material %s não existe: rode o preparar.ps1 (ele gera os materiais)."), MaterialPath);
	}
	PoleMaterial = LoadObject<UMaterialInterface>(nullptr, AQuadraWorldVisuals::SolidMaterialPath);
	HeadMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Quadra/Materiais/M_Lampada.M_Lampada"));
	PoolMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Quadra/Materiais/M_PocaDeLuz.M_PocaDeLuz"));
	PreviewMesh = MakeMeshComponent(TEXT("Previa"));
	PreviewMesh->SetRelativeLocation(FVector(0.0, 0.0, PreviewLiftM * QuadraUnitsPerMeter));
}

UProceduralMeshComponent* AQuadraRoadRenderer::MakeMeshComponent(const TCHAR* Prefix)
{
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this, FName(*FString::Printf(TEXT("%s_%d"), Prefix, MeshCounter++)));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCastShadow(false);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->bUseAsyncCooking = false;
	Mesh->RegisterComponent();
	if (Material)
	{
		Mesh->SetMaterial(0, Material);
	}
	return Mesh;
}

void AQuadraRoadRenderer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>();
	if (!City || !City->IsReady())
	{
		return;
	}
	Sync(*City);
	UpdateTrafficColors(*City, DeltaSeconds);
	if (City->IsGraphDrawn())
	{
		DrawGraph(*City);
	}
}

void AQuadraRoadRenderer::Sync(const UQuadraCitySubsystem& City)
{
	const FRoadGraph& Graph = City.GetSim().GetRoads();
	const double ChunkM = City.GetPresentation().Visual.RoadChunkM;
	LastRebuiltChunks = 0;
	const int64 TerrainVersion = City.GetSim().GetTerrain().GetVersion();
	if (Graph.GetVersion() == SeenVersion && ChunkM == SeenChunkM && TerrainVersion == SeenTerrainVersion)
	{
		return;
	}

	const double Start = FPlatformTime::Seconds();
	TSet<FIntPoint> Dirty;
	TArray<FBox2D> Areas;
	const bool bIncremental = ChunkM == SeenChunkM && TerrainVersion == SeenTerrainVersion && Graph.GetChangesSince(SeenVersion, Areas);
	if (bIncremental)
	{
		for (const FBox2D& Area : Areas)
		{
			const FIntPoint Min = QuadraRoadMesh::ChunkOf(Area.Min, ChunkM);
			const FIntPoint Max = QuadraRoadMesh::ChunkOf(Area.Max, ChunkM);
			for (int32 X = Min.X; X <= Max.X; ++X)
			{
				for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
				{
					Dirty.Add(FIntPoint(X, Y));
				}
			}
		}
	}
	else
	{
		// Histórico não alcança (partida nova, recarga): refaz todos os pedaços que têm estrada.
		for (const TPair<FIntPoint, TObjectPtr<UProceduralMeshComponent>>& Pair : Chunks)
		{
			Pair.Value->DestroyComponent();
		}
		Chunks.Reset();
		for (TMap<FIntPoint, TObjectPtr<UInstancedStaticMeshComponent>>* Lamps : { &LampPoles, &LampHeads, &LampPools })
		{
			for (const TPair<FIntPoint, TObjectPtr<UInstancedStaticMeshComponent>>& Pair : *Lamps)
			{
				Pair.Value->DestroyComponent();
			}
			Lamps->Reset();
		}
		Graph.ForEachEdge([&](FRoadEdgeId, const FRoadEdge& Edge)
		{
			Dirty.Add(QuadraRoadMesh::ChunkOf(RoadGeometry::PointAt(Edge.Points, Edge.Length * 0.5).Point, ChunkM));
		});
		Graph.ForEachNode([&](FRoadNodeId, const FRoadNode& Node)
		{
			Dirty.Add(QuadraRoadMesh::ChunkOf(Node.Position, ChunkM));
		});
	}

	for (const FIntPoint& Chunk : Dirty)
	{
		const double ChunkStart = FPlatformTime::Seconds();
		RebuildChunk(City, Chunk);
		RebuildLamps(City, Chunk);
		WorstChunkMs = FMath::Max(WorstChunkMs, (FPlatformTime::Seconds() - ChunkStart) * 1000.0);
	}
	LastRebuiltChunks = Dirty.Num();
	LastRebuildMs = (FPlatformTime::Seconds() - Start) * 1000.0;
	SeenVersion = Graph.GetVersion();
	SeenChunkM = ChunkM;
	SeenTerrainVersion = TerrainVersion;
	UE_LOG(LogRoads, Verbose, TEXT("Malha: %d pedaço(s) refeito(s) em %.2f ms"), LastRebuiltChunks, LastRebuildMs);
}

UInstancedStaticMeshComponent* AQuadraRoadRenderer::MakeLampComponent(UStaticMesh* InMesh, UMaterialInterface* InMaterial, bool bCastShadow)
{
	UInstancedStaticMeshComponent* Instances = NewObject<UInstancedStaticMeshComponent>(this, FName(*FString::Printf(TEXT("Postes_%d"), MeshCounter++)));
	Instances->SetupAttachment(RootComponent);
	Instances->SetStaticMesh(InMesh);
	Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Instances->SetCastShadow(bCastShadow);
	Instances->SetMobility(EComponentMobility::Movable);
	Instances->SetNumCustomDataFloats(3);
	if (InMaterial)
	{
		Instances->SetMaterial(0, InMaterial);
	}
	Instances->RegisterComponent();
	return Instances;
}

void AQuadraRoadRenderer::RebuildLamps(const UQuadraCitySubsystem& City, const FIntPoint& Chunk)
{
	const FRoadGraph& Graph = City.GetSim().GetRoads();
	const FCityData& Data = City.GetSim().GetData();
	const FQuadraVisualConfig& V = City.GetPresentation().Visual;
	const double ChunkM = V.RoadChunkM;
	TArray<FRoadEdgeId> Edges;
	Graph.QueryEdges(QuadraRoadMesh::ChunkBounds(Chunk, ChunkM), Edges);
	TArray<FTransform> Poles, Heads, Pools;
	const double U = QuadraUnitsPerMeter / QuadraBasicShapeSizeUU;
	for (const FRoadEdgeId EdgeId : Edges)
	{
		const FRoadEdge& Edge = Graph.GetEdge(EdgeId);
		if (QuadraRoadMesh::ChunkOf(RoadGeometry::PointAt(Edge.Points, Edge.Length * 0.5).Point, ChunkM) != Chunk || !Data.Roads.Types.IsValidIndex(Edge.Type))
		{
			continue;
		}
		const double Half = Data.Roads.Types[Edge.Type].WidthM * 0.5;
		const FRoadProfile* Profile = City.GetRoadProfile(EdgeId);
		// Um poste a cada tanto, um lado e o outro, longe das pontas (o cruzamento fica livre).
		int32 Index = 0;
		for (double S = V.LampEveryM * 0.5; S < Edge.Length - V.LampEveryM * 0.25; S += V.LampEveryM, ++Index)
		{
			const RoadGeometry::FPolylinePoint P = RoadGeometry::PointAt(Edge.Points, S);
			const double Side = (Index % 2 == 0) ? 1.0 : -1.0;
			const FVector2D Normal = FVector2D(-P.Tangent.Y, P.Tangent.X) * Side;
			const FVector2D Base = P.Point + Normal * (Half + 0.6);
			const double Ground = Profile ? Profile->DeckAt(S) : City.GroundM(Base);
			const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(-Normal.Y, -Normal.X));
			Poles.Add(FTransform(FRotator(0.0, Yaw, 0.0), FVector(Base.X, Base.Y, Ground + V.LampHeightM * 0.5) * QuadraUnitsPerMeter, FVector(0.18, 0.18, V.LampHeightM) * U));
			// A cabeça se debruça sobre a pista.
			const FVector2D HeadAt = Base - Normal * 1.1;
			Heads.Add(FTransform(FRotator(0.0, Yaw, 0.0), FVector(HeadAt.X, HeadAt.Y, Ground + V.LampHeightM - 0.1) * QuadraUnitsPerMeter, FVector(2.2, 0.45, 0.22) * U));
			const FVector2D PoolAt = Base - Normal * 2.5;
			const double PoolM = V.LampHeightM * 2.0;
			Pools.Add(FTransform(FRotator(0.0, Yaw, 0.0), FVector(PoolAt.X, PoolAt.Y, Ground + 0.06) * QuadraUnitsPerMeter, FVector(PoolM, PoolM, 1.0) * U));
		}
	}
	auto Fill = [&](TMap<FIntPoint, TObjectPtr<UInstancedStaticMeshComponent>>& Map, const TArray<FTransform>& Transforms, UStaticMesh* InMesh, UMaterialInterface* InMaterial, bool bShadow)
	{
		TObjectPtr<UInstancedStaticMeshComponent>* Found = Map.Find(Chunk);
		if (Transforms.Num() == 0)
		{
			if (Found)
			{
				(*Found)->DestroyComponent();
				Map.Remove(Chunk);
			}
			return;
		}
		UInstancedStaticMeshComponent* Instances = Found ? Found->Get() : Map.Add(Chunk, MakeLampComponent(InMesh, InMaterial, bShadow)).Get();
		Instances->ClearInstances();
		Instances->AddInstances(Transforms, false, true, false);
		TArray<float> Colors;
		for (int32 i = 0; i < Transforms.Num(); ++i)
		{
			Colors.Append({ V.LampColor.R, V.LampColor.G, V.LampColor.B });
		}
		Instances->SetCustomData(0, Transforms.Num() - 1, Colors, true);
	};
	Fill(LampPoles, Poles, Cube, PoleMaterial, true);
	Fill(LampHeads, Heads, Cube, HeadMaterial, false);
	Fill(LampPools, Pools, Plane, PoolMaterial, false);
}

void AQuadraRoadRenderer::RebuildChunk(const UQuadraCitySubsystem& City, const FIntPoint& Chunk)
{
	FQuadraMeshData Data;
	FQuadraRoadRelief Relief;
	Relief.Terrain = &City.GetSim().GetTerrain();
	const UQuadraCitySubsystem* CityPtr = &City;
	Relief.Profile = [CityPtr](FRoadEdgeId Edge) { return CityPtr->GetRoadProfile(Edge); };
	QuadraRoadMesh::BuildChunk(City.GetSim().GetRoads(), City.GetSim().GetData().Roads, City.GetPresentation().Visual, Chunk, Data, bTrafficColors ? &EdgeColor : nullptr, &Relief);
	TObjectPtr<UProceduralMeshComponent>* Existing = Chunks.Find(Chunk);
	if (Data.IsEmpty())
	{
		if (Existing)
		{
			(*Existing)->DestroyComponent();
			Chunks.Remove(Chunk);
		}
		return;
	}
	UProceduralMeshComponent* Mesh = Existing ? Existing->Get() : Chunks.Add(Chunk, MakeMeshComponent(TEXT("Pedaco"))).Get();
	Upload(Mesh, Data);
}

void AQuadraRoadRenderer::UpdateTrafficColors(const UQuadraCitySubsystem& City, float DeltaSeconds)
{
	// A ocupação é lida pela simulação a cada poucos segundos; repintar mais que isso não mostra nada novo.
	constexpr double RecolorEveryS = 2.0;
	constexpr int32 ChunksPerFrame = 6;
	const bool bWant = City.GetMapMode() == EQuadraMap::Traffic;
	if (bWant != bTrafficColors)
	{
		bTrafficColors = bWant;
		if (bWant)
		{
			const FTrafficSystem* Traffic = &City.GetSim().GetTraffic();
			const FRoadGraph* Graph = &City.GetSim().GetRoads();
			const FQuadraRamp Ramp = City.GetPresentation().Visual.TrafficRamp;
			EdgeColor = [Traffic, Graph, Ramp](FRoadEdgeId Edge, FLinearColor& Out)
			{
				const double Occupancy = FMath::Max(Traffic->GetOccupancy(Edge.Index, 0), Traffic->GetOccupancy(Edge.Index, 1));
				Out = Ramp.Eval(Occupancy);
				return true;
			};
		}
		RecolorQueue.Reset();
		Chunks.GetKeys(RecolorQueue);
		RecolorClock = 0.0;
	}
	if (bTrafficColors)
	{
		RecolorClock += DeltaSeconds;
		if (RecolorClock >= RecolorEveryS && RecolorQueue.Num() == 0)
		{
			RecolorClock = 0.0;
			Chunks.GetKeys(RecolorQueue);
		}
	}
	for (int32 i = 0; i < ChunksPerFrame && RecolorQueue.Num() > 0; ++i)
	{
		RebuildChunk(City, RecolorQueue.Pop(EAllowShrinking::No));
	}
}

const FQuadraVisualConfig& AQuadraRoadRenderer::Visual() const
{
	static const FQuadraVisualConfig Defaults{};
	const UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>();
	return City ? City->GetPresentation().Visual : Defaults;
}

void AQuadraRoadRenderer::SetPreview(const FQuadraToolPreview& Preview)
{
	if (!PreviewMesh)
	{
		return;
	}
	FQuadraMeshData Data;
	const UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>();
	const FTerrain* Terrain = City && City->IsReady() ? &City->GetSim().GetTerrain() : nullptr;
	const bool bRelief = Terrain && Terrain->IsReady() && !Terrain->IsFlat();
	// No relevo a prévia deita sobre o chão (ou a água), cortada a cada poucos metros.
	constexpr double DrapeStepM = 4.0;
	for (const FQuadraPreviewShape& Shape : Preview.Shapes)
	{
		if (bRelief)
		{
			QuadraRoadMesh::AppendRibbonOn(Data, Shape.Points, 0.0, RoadGeometry::PolylineLength(Shape.Points), Shape.WidthM, Visual().RoadHeightM, Shape.Color,
				[Terrain](const FVector2D& Point, double) { return Terrain->SurfaceAt(Point); }, DrapeStepM);
			continue;
		}
		QuadraRoadMesh::AppendRibbon(Data, Shape.Points, 0.0, RoadGeometry::PolylineLength(Shape.Points), Shape.WidthM, 0.0, Shape.Color);
	}
	Upload(PreviewMesh, Data);
}

void AQuadraRoadRenderer::DrawGraph(const UQuadraCitySubsystem& City) const
{
	const FRoadGraph& Graph = City.GetSim().GetRoads();
	const double Z = DebugLiftM * QuadraUnitsPerMeter;
	UWorld* World = GetWorld();
	auto At = [&City, Z](const FVector2D& PointM) { return FVector(PointM * QuadraUnitsPerMeter, City.GroundM(PointM) * QuadraUnitsPerMeter + Z); };
	Graph.ForEachEdge([&](FRoadEdgeId, const FRoadEdge& Edge)
	{
		for (int32 i = 1; i < Edge.Points.Num(); ++i)
		{
			DrawDebugLine(World, At(Edge.Points[i - 1]), At(Edge.Points[i]), FColor::Yellow, false, -1.f, 0, 20.f);
		}
	});
	Graph.ForEachNode([&](FRoadNodeId, const FRoadNode& Node)
	{
		const int32 Degree = Node.Edges.Num();
		const FColor Color = Degree <= 1 ? FColor::Red : (Degree == 2 ? FColor::White : FColor::Cyan);
		DrawDebugPoint(World, At(Node.Position), 14.f, Color, false, -1.f, 0);
	});
}
