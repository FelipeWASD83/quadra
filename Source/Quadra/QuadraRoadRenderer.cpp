#include "QuadraRoadRenderer.h"
#include "QuadraIndirectLight.h"
#include "GameFramework/PlayerController.h"
#include "QuadraCameraPawn.h"
#include "Components/SpotLightComponent.h"
#include "EngineUtils.h"
#include "QuadraCitySubsystem.h"
#include "QuadraRoadMesh.h"
#include "QuadraSimLog.h"
#include "QuadraTools.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "RoadGeometry.h"
#include "RoadJunction.h"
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
	// M13: sem o material novo (Content antigo), a luz do sinal usa o sólido (não brilha, mas a cor aparece).
	SignalMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Quadra/Materiais/M_Sinal.M_Sinal"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!SignalMaterial)
	{
		SignalMaterial = PoleMaterial;
	}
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
	UpdateSignalLights(*City);
	UpdateStreetLights(*City);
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
		SignalLightRefs.Reset();
		LampAt.Reset();
		bLampsChanged = true;
		for (TMap<FIntPoint, TObjectPtr<UInstancedStaticMeshComponent>>* Lamps : { &LampPoles, &LampHeads, &LampPools, &SignalPoles, &SignalLights })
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
		RebuildSignals(City, Chunk);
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
	QuadraIndirectLight::LeaveOut(Instances);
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
	TArray<FVector> Lamps;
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
		// O disco da rotatória (M13) passa da largura do trecho: poste ali ficaria no asfalto.
		const double DiscA = RoadJunction::RoundaboutOuterM(Graph, Data.Roads, Edge.A);
		const double DiscB = RoadJunction::RoundaboutOuterM(Graph, Data.Roads, Edge.B);
		const FVector2D PosA = Graph.GetNode(Edge.A).Position;
		const FVector2D PosB = Graph.GetNode(Edge.B).Position;
		// Um poste a cada tanto, um lado e o outro, longe das pontas (o cruzamento fica livre).
		int32 Index = 0;
		for (double S = V.LampEveryM * 0.5; S < Edge.Length - V.LampEveryM * 0.25; S += V.LampEveryM, ++Index)
		{
			const RoadGeometry::FPolylinePoint P = RoadGeometry::PointAt(Edge.Points, S);
			const double Side = (Index % 2 == 0) ? 1.0 : -1.0;
			const FVector2D Normal = FVector2D(-P.Tangent.Y, P.Tangent.X) * Side;
			const FVector2D Base = P.Point + Normal * (Half + 0.6);
			if ((DiscA > 0.0 && FVector2D::Distance(Base, PosA) < DiscA + 1.0) || (DiscB > 0.0 && FVector2D::Distance(Base, PosB) < DiscB + 1.0))
			{
				continue;
			}
			const double Ground = Profile ? Profile->DeckAt(S) : City.GroundM(Base);
			const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(-Normal.Y, -Normal.X));
			Poles.Add(FTransform(FRotator(0.0, Yaw, 0.0), FVector(Base.X, Base.Y, Ground + V.LampHeightM * 0.5) * QuadraUnitsPerMeter, FVector(0.18, 0.18, V.LampHeightM) * U));
			// A cabeça se debruça sobre a pista.
			const FVector2D HeadAt = Base - Normal * 1.1;
			Heads.Add(FTransform(FRotator(0.0, Yaw, 0.0), FVector(HeadAt.X, HeadAt.Y, Ground + V.LampHeightM - 0.1) * QuadraUnitsPerMeter, FVector(2.2, 0.45, 0.22) * U));
			const FVector2D PoolAt = Base - Normal * 2.5;
			const double PoolM = V.LampHeightM * 2.6;
			Lamps.Add(FVector(HeadAt.X, HeadAt.Y, Ground + V.LampHeightM - 0.35));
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
	bLampsChanged = true;
	if (Lamps.Num() > 0)
	{
		LampAt.Add(Chunk, MoveTemp(Lamps));
	}
	else
	{
		LampAt.Remove(Chunk);
	}
}

void AQuadraRoadRenderer::UpdateStreetLights(const UQuadraCitySubsystem& City)
{
	if (!VisualsActor.IsValid())
	{
		for (TActorIterator<AQuadraWorldVisuals> It(GetWorld()); It; ++It)
		{
			VisualsActor = *It;
			break;
		}
	}
	const FQuadraVisualConfig& V = City.GetPresentation().Visual;
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const AQuadraCameraPawn* Pawn = Player ? Cast<AQuadraCameraPawn>(Player->GetPawn()) : nullptr;
	if (!VisualsActor.IsValid() || !Pawn)
	{
		return;
	}
	constexpr double DarkEnough = 0.02;
	const double Night = V.LampLights > 0 ? VisualsActor->GetNight() : 0.0;
	if (Night < DarkEnough)
	{
		if (LitNight != 0.0)
		{
			for (USpotLightComponent* Light : StreetLights)
			{
				Light->SetVisibility(false);
			}
			VisualsActor->SetStreetLightArea(FVector2D::ZeroVector, 0.0);
			LitNight = 0.0;
		}
		return;
	}
	// The farther the camera, the wider the area; past what the pool of lights reaches, the painted pools do it.
	constexpr double MinRadius = 150.0, MaxRadius = 520.0, MoveStep = 10.0;
	const FVector2D Center = Pawn->GetPivotM();
	const double Wanted = FMath::Clamp(Pawn->GetDistanceM() * 1.5, MinRadius, MaxRadius);
	if (!bLampsChanged && FVector2D::Distance(Center, LitCenter) < MoveStep && FMath::Abs(Wanted - LitRadius) < LitRadius * 0.1 && FMath::Abs(Night - LitNight) < 0.01)
	{
		return;
	}
	bLampsChanged = false;
	LitCenter = Center;
	LitRadius = Wanted;
	LitNight = Night;

	struct FNear { double Distance; FVector At; };
	TArray<FNear> Near;
	const double Reach = Wanted + V.RoadChunkM;
	for (const TPair<FIntPoint, TArray<FVector>>& Pair : LampAt)
	{
		if (QuadraRoadMesh::ChunkBounds(Pair.Key, V.RoadChunkM).ComputeSquaredDistanceToPoint(Center) > Reach * Reach)
		{
			continue;
		}
		for (const FVector& At : Pair.Value)
		{
			const double Distance = FVector2D::Distance(FVector2D(At), Center);
			if (Distance < Wanted)
			{
				Near.Add({ Distance, At });
			}
		}
	}
	double Radius = Wanted;
	if (Near.Num() > V.LampLights)
	{
		Near.Sort([](const FNear& A, const FNear& B) { return A.Distance < B.Distance; });
		Near.SetNum(V.LampLights);
		Radius = Near.Last().Distance;
	}
	while (StreetLights.Num() < Near.Num())
	{
		USpotLightComponent* Light = NewObject<USpotLightComponent>(this, FName(*FString::Printf(TEXT("LuzDePoste_%d"), StreetLights.Num())));
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetCastShadows(false);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetAttenuationRadius(static_cast<float>(V.LampReachM * QuadraUnitsPerMeter));
		Light->SetOuterConeAngle(80.f);
		Light->SetInnerConeAngle(38.f);
		Light->SetSourceRadius(30.f);
		Light->SetLightColor(V.LampLightColor);
		Light->SetWorldRotation(FRotator(-90.0, 0.0, 0.0));
		Light->RegisterComponent();
		StreetLights.Add(Light);
	}
	// A lamp that already has a light keeps it: only the ones that came in or went out move when the camera walks.
	TMap<FVector, int32> LightOf;
	for (int32 i = 0; i < LightAt.Num(); ++i)
	{
		LightOf.Add(LightAt[i], i);
	}
	TArray<int32> Taken;
	TArray<bool> Busy;
	Taken.Init(INDEX_NONE, Near.Num());
	Busy.Init(false, StreetLights.Num());
	for (int32 i = 0; i < Near.Num(); ++i)
	{
		if (const int32* Same = LightOf.Find(Near[i].At))
		{
			Taken[i] = *Same;
			Busy[*Same] = true;
		}
	}
	LightAt.SetNum(StreetLights.Num());
	int32 Free = 0;
	for (int32 i = 0; i < Near.Num(); ++i)
	{
		if (Taken[i] == INDEX_NONE)
		{
			while (Busy[Free])
			{
				++Free;
			}
			Taken[i] = Free;
			Busy[Free] = true;
			LightAt[Free] = Near[i].At;
			StreetLights[Free]->SetWorldLocation(Near[i].At * QuadraUnitsPerMeter);
		}
		// The same fade the painted pool has in M_PocaDeLuz, the other way round.
		const double Fade = 1.0 - FMath::Clamp((Near[i].Distance - Radius * 0.7) / (Radius * 0.3), 0.0, 1.0);
		StreetLights[Taken[i]]->SetIntensity(static_cast<float>(V.LampCandela * Night * Fade));
		StreetLights[Taken[i]]->SetVisibility(true);
	}
	for (int32 i = 0; i < StreetLights.Num(); ++i)
	{
		if (!Busy[i])
		{
			StreetLights[i]->SetVisibility(false);
		}
	}
	VisualsActor->SetStreetLightArea(Center, Radius);
}

void AQuadraRoadRenderer::RebuildSignals(const UQuadraCitySubsystem& City, const FIntPoint& Chunk)
{
	const FRoadGraph& Graph = City.GetSim().GetRoads();
	const FCityData& Data = City.GetSim().GetData();
	const FQuadraVisualConfig& V = City.GetPresentation().Visual;
	const double ChunkM = V.RoadChunkM;
	const double U = QuadraUnitsPerMeter / QuadraBasicShapeSizeUU;
	TArray<FRoadNodeId> Nodes;
	Graph.QueryNodes(QuadraRoadMesh::ChunkBounds(Chunk, ChunkM), Nodes);
	TArray<FTransform> Poles, Lights;
	TArray<float> PoleColors, LightColors;
	TArray<FSignalLight> Refs;
	const FLinearColor PoleGray(0.06f, 0.06f, 0.065f);
	const FLinearColor StopRed(0.55f, 0.03f, 0.02f);
	const FLinearColor White(0.8f, 0.8f, 0.78f);
	auto AddPole = [&](const FTransform& T, const FLinearColor& C) { Poles.Add(T); PoleColors.Append({ C.R, C.G, C.B }); };
	for (const FRoadNodeId NodeId : Nodes)
	{
		const FRoadNode& Node = Graph.GetNode(NodeId);
		if (QuadraRoadMesh::ChunkOf(Node.Position, ChunkM) != Chunk || Node.Edges.Num() < 3)
		{
			continue;
		}
		const ENodeControl Control = FTrafficSystem::EffectiveControl(Graph, Data, NodeId);
		if (Control != ENodeControl::Signal && Control != ENodeControl::Stop && Control != ENodeControl::Yield)
		{
			continue;
		}
		double MaxSpeed = 0.0;
		for (const FRoadEdgeId EdgeId : Node.Edges)
		{
			MaxSpeed = FMath::Max(MaxSpeed, Data.Roads.Types.IsValidIndex(Graph.GetEdge(EdgeId).Type) ? Data.Roads.Types[Graph.GetEdge(EdgeId).Type].SpeedKmh : 0.0);
		}
		const double Trim = QuadraRoadMesh::TrimAt(Graph, Data.Roads, NodeId);
		for (const FRoadEdgeId EdgeId : Node.Edges)
		{
			const FRoadEdge& Edge = Graph.GetEdge(EdgeId);
			if (!Data.Roads.Types.IsValidIndex(Edge.Type))
			{
				continue;
			}
			const bool bMinor = Data.Roads.Types[Edge.Type].SpeedKmh < MaxSpeed - 0.1;
			if (Control != ENodeControl::Signal && !bMinor)
			{
				continue;
			}
			const bool bFromA = Edge.A == NodeId;
			const double S = bFromA ? Trim : Edge.Length - Trim;
			const RoadGeometry::FPolylinePoint P = RoadGeometry::PointAt(Edge.Points, S);
			const FVector2D Away = bFromA ? P.Tangent : -P.Tangent;
			// Quem chega anda contra o Away: a direita dele é a calçada onde o poste fica.
			const FVector2D Approach = -Away;
			const FVector2D Right(-Approach.Y, Approach.X);
			const double Half = Data.Roads.Types[Edge.Type].WidthM * 0.5;
			const FVector2D Base = P.Point + Away * 1.0 + Right * (Half + 0.8);
			const FRoadProfile* Profile = City.GetRoadProfile(EdgeId);
			const double Ground = Profile ? Profile->DeckAt(S) : City.GroundM(Base);
			const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(Away.Y, Away.X));
			if (Control == ENodeControl::Signal)
			{
				AddPole(FTransform(FRotator(0.0, Yaw, 0.0), FVector(Base.X, Base.Y, Ground + 2.4) * QuadraUnitsPerMeter, FVector(0.16, 0.16, 4.8) * U), PoleGray);
				// Caixa do semáforo e a luz na frente dela, virada para quem chega.
				const FVector2D Head = Base - Right * 0.2;
				AddPole(FTransform(FRotator(0.0, Yaw, 0.0), FVector(Head.X, Head.Y, Ground + 4.3) * QuadraUnitsPerMeter, FVector(0.35, 0.4, 1.0) * U), PoleGray);
				const FVector2D Lamp = Head + Away * 0.2;
				Lights.Add(FTransform(FRotator(0.0, Yaw, 0.0), FVector(Lamp.X, Lamp.Y, Ground + 4.3) * QuadraUnitsPerMeter, FVector(0.08, 0.28, 0.28) * U));
				LightColors.Append({ 0.f, 0.f, 0.f });
				Refs.Add({ NodeId, EdgeId, -1 });
			}
			else
			{
				AddPole(FTransform(FRotator(0.0, Yaw, 0.0), FVector(Base.X, Base.Y, Ground + 1.1) * QuadraUnitsPerMeter, FVector(0.08, 0.08, 2.2) * U), PoleGray);
				// Pare: placa vermelha; preferência: branca com borda vermelha (duas placas, a branca menor na frente).
				AddPole(FTransform(FRotator(0.0, Yaw, 0.0), FVector(Base.X, Base.Y, Ground + 2.3) * QuadraUnitsPerMeter, FVector(0.04, 0.75, 0.75) * U), StopRed);
				if (Control == ENodeControl::Yield)
				{
					const FVector2D Front = Base + Away * 0.03;
					AddPole(FTransform(FRotator(0.0, Yaw, 0.0), FVector(Front.X, Front.Y, Ground + 2.3) * QuadraUnitsPerMeter, FVector(0.04, 0.55, 0.55) * U), White);
				}
			}
		}
	}
	auto Fill = [&](TMap<FIntPoint, TObjectPtr<UInstancedStaticMeshComponent>>& Map, const TArray<FTransform>& Transforms, const TArray<float>& Colors, UMaterialInterface* InMaterial)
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
		UInstancedStaticMeshComponent* Instances = Found ? Found->Get() : Map.Add(Chunk, MakeLampComponent(Cube, InMaterial, false)).Get();
		Instances->ClearInstances();
		Instances->AddInstances(Transforms, false, true, false);
		Instances->SetCustomData(0, Transforms.Num() - 1, Colors, true);
	};
	Fill(SignalPoles, Poles, PoleColors, PoleMaterial);
	Fill(SignalLights, Lights, LightColors, SignalMaterial);
	if (Refs.Num() > 0)
	{
		SignalLightRefs.Add(Chunk, MoveTemp(Refs));
	}
	else
	{
		SignalLightRefs.Remove(Chunk);
	}
}

void AQuadraRoadRenderer::UpdateSignalLights(const UQuadraCitySubsystem& City)
{
	const FRoadGraph& Graph = City.GetSim().GetRoads();
	const FCityData& Data = City.GetSim().GetData();
	const FTrafficSystem& Traffic = City.GetSim().GetTraffic();
	static const FLinearColor Colors[3] = { FLinearColor(1.f, 0.05f, 0.03f), FLinearColor(1.f, 0.6f, 0.02f), FLinearColor(0.1f, 1.f, 0.25f) };
	for (TPair<FIntPoint, TArray<FSignalLight>>& Pair : SignalLightRefs)
	{
		TObjectPtr<UInstancedStaticMeshComponent>* Found = SignalLights.Find(Pair.Key);
		if (!Found || !*Found)
		{
			continue;
		}
		bool bChanged = false;
		for (int32 i = 0; i < Pair.Value.Num(); ++i)
		{
			FSignalLight& Light = Pair.Value[i];
			if (!Graph.IsAlive(Light.Node) || !Graph.IsAlive(Light.Arm))
			{
				continue;
			}
			const int32 State = Traffic.GetArmLight(Graph, Data, Light.Node, Light.Arm);
			if (State != Light.Shown)
			{
				Light.Shown = State;
				(*Found)->SetCustomDataValue(i, 0, Colors[State].R, false);
				(*Found)->SetCustomDataValue(i, 1, Colors[State].G, false);
				(*Found)->SetCustomDataValue(i, 2, Colors[State].B, false);
				bChanged = true;
			}
		}
		if (bChanged)
		{
			(*Found)->MarkRenderStateDirty();
		}
	}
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
