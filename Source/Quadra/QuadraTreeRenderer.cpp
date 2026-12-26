#include "QuadraTreeRenderer.h"
#include "QuadraIndirectLight.h"
#include "QuadraCitySubsystem.h"
#include "QuadraConfig.h"
#include "QuadraRoadMesh.h"
#include "QuadraSimLog.h"
#include "QuadraTreeMesh.h"
#include "QuadraWorldVisuals.h"
#include "RoadGeometry.h"
#include "Terrain.h"
#include "TreeShape.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

namespace
{
	/** Pedaços refeitos por quadro: o mapa inteiro aparece em alguns segundos sem travar o começo. */
	constexpr int32 TreeChunksPerTick = 3;

	uint32 TreeHash(int64 X, int64 Y, uint32 Salt)
	{
		uint32 Hash = 2166136261u ^ Salt;
		for (const int64 Value : { X, Y })
		{
			for (int32 i = 0; i < 8; ++i)
			{
				Hash = (Hash ^ static_cast<uint8>(Value >> (i * 8))) * 16777619u;
			}
		}
		// Mistura final: os bits baixos do FNV puro andam juntos em pontos vizinhos.
		Hash ^= Hash >> 15;
		Hash *= 0x2C1B3C6Du;
		Hash ^= Hash >> 12;
		return Hash;
	}

	double TreeUnit(uint32 Hash)
	{
		return (Hash & 0xFFFFFF) / double(0x1000000);
	}
}

AQuadraTreeRenderer::AQuadraTreeRenderer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
}

void AQuadraTreeRenderer::BeginPlay()
{
	Super::BeginPlay();
	BarkMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Quadra/Materiais/M_Vertice.M_Vertice"));
	LeafMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Quadra/Materiais/M_Folha.M_Folha"));
	if (!LeafMaterial)
	{
		UE_LOG(LogZoning, Error, TEXT("Material M_Folha não existe: rode o preparar.ps1."));
	}
}

void AQuadraTreeRenderer::BuildMeshes(const UQuadraCitySubsystem& City)
{
	const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
	Meshes.Reset();
	const double Start = FPlatformTime::Seconds();
	int32 Triangles = 0;
	for (int32 Kind = 0; Kind < Visual.TreeKinds.Num(); ++Kind)
	{
		const FQuadraTreeKind& Tree = Visual.TreeKinds[Kind];
		// Vaga preenchida no assets.json: a malha de lá em todas as variações da espécie (o sorteio da variação continua igual).
		UStaticMesh* Custom = QuadraAssets::LoadMesh(City.GetPresentation().Assets.FindTree(Tree.Species.Id));
		for (int32 Variant = 0; Variant < Visual.TreeVariants; ++Variant)
		{
			FTreeModel Model;
			UStaticMesh* Mesh = Custom;
			if (!Mesh)
			{
				FTreeGenerator::Generate(Tree.Species, TreeHash(Kind, Variant, 0xA7B0u), Model);
				Mesh = QuadraTreeMesh::Build(this, FName(*FString::Printf(TEXT("Arvore_%s_%d"), *Tree.Species.Id, Variant)), Model, Tree.Species.Form,
					Visual.BarkColor, { Visual.TreeLod1Screen, Visual.TreeLod2Screen });
			}
			Meshes.Add(Mesh);
			if (Mesh && Mesh->GetRenderData() && Mesh->GetRenderData()->LODResources.Num() > 0)
			{
				Triangles += Mesh->GetRenderData()->LODResources[0].GetNumTriangles();
			}
		}
	}
	UE_LOG(LogZoning, Display, TEXT("Árvores: %d malhas geradas em %.1f ms (%d triângulos no LOD 0, somadas)."), Meshes.Num(), (FPlatformTime::Seconds() - Start) * 1000.0, Triangles);
}

void AQuadraTreeRenderer::ClearAll()
{
	for (UHierarchicalInstancedStaticMeshComponent* Component : AllComponents)
	{
		if (Component)
		{
			Component->DestroyComponent();
		}
	}
	AllComponents.Reset();
	Chunks.Reset();
	Pending.Reset();
	Retiring.Reset();
}

int32 AQuadraTreeRenderer::GetTreeCount() const
{
	int32 Total = 0;
	for (const TPair<FIntPoint, TArray<UHierarchicalInstancedStaticMeshComponent*>>& Pair : Chunks)
	{
		for (const UHierarchicalInstancedStaticMeshComponent* Component : Pair.Value)
		{
			Total += Component ? Component->GetInstanceCount() : 0;
		}
	}
	return Total;
}

bool AQuadraTreeRenderer::PickCityTree(const FQuadraVisualConfig& Visual, uint32 Hash, int32& OutMesh, FLinearColor& OutLeaf) const
{
	TArray<int32, TInlineAllocator<8>> Round;
	for (int32 Kind = 0; Kind < Visual.TreeKinds.Num(); ++Kind)
	{
		if (Visual.TreeKinds[Kind].Species.Form == ETreeForm::Branching)
		{
			Round.Add(Kind);
		}
	}
	if (Round.Num() == 0 || Meshes.Num() == 0)
	{
		return false;
	}
	const uint32 H = TreeHash(Hash, 0, 0x0C17u);
	const int32 KindIndex = Round[H % Round.Num()];
	const int32 Variants = FMath::Max(1, Visual.TreeVariants);
	OutMesh = KindIndex * Variants + static_cast<int32>((H >> 5) % Variants);
	const TArray<FLinearColor>& Leaves = Visual.TreeKinds[KindIndex].LeafColors;
	OutLeaf = (Leaves.Num() ? Leaves[(H >> 9) % Leaves.Num()] : FLinearColor::Green) * (0.9f + 0.3f * static_cast<float>(TreeUnit(H >> 7)));
	return Meshes.IsValidIndex(OutMesh);
}

void AQuadraTreeRenderer::Retire()
{
	// Uns segundos no máximo: se a montagem nunca avisar que acabou, o velho sai assim mesmo.
	constexpr int32 MaxFrames = 240;
	for (int32 i = Retiring.Num() - 1; i >= 0; --i)
	{
		FRetiring& Entry = Retiring[i];
		bool bReady = ++Entry.Frames > MaxFrames;
		if (!bReady && Entry.Frames > 1)
		{
			bReady = true;
			for (const UHierarchicalInstancedStaticMeshComponent* New : Entry.New)
			{
				bReady &= !IsValid(New) || New->IsTreeFullyBuilt();
			}
		}
		if (!bReady)
		{
			continue;
		}
		for (UHierarchicalInstancedStaticMeshComponent* Old : Entry.Old)
		{
			AllComponents.Remove(Old);
			if (IsValid(Old))
			{
				Old->DestroyComponent();
			}
		}
		Retiring.RemoveAtSwap(i);
	}
}

void AQuadraTreeRenderer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>();
	if (City && City->IsReady())
	{
		Sync(*City);
	}
	Retire();
}

void AQuadraTreeRenderer::MarkArea(const FBox2D& Area)
{
	const FIntPoint Min = QuadraRoadMesh::ChunkOf(Area.Min, ChunkM);
	const FIntPoint Max = QuadraRoadMesh::ChunkOf(Area.Max, ChunkM);
	for (int32 X = Min.X; X <= Max.X; ++X)
	{
		for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
		{
			Pending.Add(FIntPoint(X, Y));
		}
	}
}

void AQuadraTreeRenderer::Sync(const UQuadraCitySubsystem& City)
{
	const FCitySimulation& Sim = City.GetSim();
	const FTerrain& Terrain = Sim.GetTerrain();
	const FRoadGraph& Roads = Sim.GetRoads();
	const FZoneGrid& Zones = Sim.GetZones();
	const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;

	if (Meshes.Num() == 0 && Visual.TreeKinds.Num() > 0)
	{
		BuildMeshes(City);
	}
	if (Terrain.GetVersion() != SeenTerrainVersion || Visual.TreeChunkM != ChunkM)
	{
		// Mapa novo (partida nova, carga): tudo de novo, do centro para fora.
		ClearAll();
		ChunkM = Visual.TreeChunkM;
		const double Half = Terrain.GetCellsPerSide() * Terrain.GetCellSizeM() * 0.5;
		MarkArea(FBox2D(FVector2D(-Half, -Half), FVector2D(Half, Half)));
		SeenTerrainVersion = Terrain.GetVersion();
		SeenRoadVersion = Roads.GetVersion();
		SeenZoneVersion = Zones.GetChanges().GetVersion();
	}
	else
	{
		const double Margin = Visual.TreeRoadClearanceM + 30.0;
		TArray<FBox2D> Areas;
		if (Roads.GetVersion() != SeenRoadVersion)
		{
			if (Roads.GetChangesSince(SeenRoadVersion, Areas))
			{
				for (const FBox2D& Area : Areas)
				{
					MarkArea(Area.ExpandBy(Margin));
				}
			}
			else
			{
				for (const TPair<FIntPoint, TArray<UHierarchicalInstancedStaticMeshComponent*>>& Pair : Chunks)
				{
					Pending.Add(Pair.Key);
				}
			}
			SeenRoadVersion = Roads.GetVersion();
		}
		if (Zones.GetChanges().GetVersion() != SeenZoneVersion)
		{
			Areas.Reset();
			if (Zones.GetChanges().GetChangesSince(SeenZoneVersion, Areas))
			{
				for (const FBox2D& Area : Areas)
				{
					MarkArea(Area.ExpandBy(Zones.GetCellSize()));
				}
			}
			SeenZoneVersion = Zones.GetChanges().GetVersion();
		}
	}

	if (Pending.Num() == 0)
	{
		return;
	}
	// Mais perto do centro primeiro: é onde a câmera começa.
	TArray<FIntPoint> Order = Pending.Array();
	Order.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.SizeSquared() < B.SizeSquared(); });
	for (int32 i = 0; i < Order.Num() && i < TreeChunksPerTick; ++i)
	{
		RebuildChunk(City, Order[i]);
		Pending.Remove(Order[i]);
	}
}

void AQuadraTreeRenderer::RebuildChunk(const UQuadraCitySubsystem& City, const FIntPoint& Chunk)
{
	const FCitySimulation& Sim = City.GetSim();
	const FTerrain& Terrain = Sim.GetTerrain();
	const FRoadGraph& Roads = Sim.GetRoads();
	const FZoneGrid& Zones = Sim.GetZones();
	const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
	const int32 Variants = FMath::Max(1, Visual.TreeVariants);
	const double Spacing = Visual.TreeSpacingM;
	const double Half = Terrain.GetCellsPerSide() * Terrain.GetCellSizeM() * 0.5;
	const double HeightSpan = FMath::Max(1.0, Terrain.GetMaxHeight() - Terrain.GetMinHeight());
	const double CellSize = Zones.GetCellSize();

	const FBox2D Bounds = QuadraRoadMesh::ChunkBounds(Chunk, ChunkM);
	double WidestHalf = 0.0;
	for (const FRoadType& Type : Sim.GetData().Roads.Types)
	{
		WidestHalf = FMath::Max(WidestHalf, Type.WidthM * 0.5);
	}
	TArray<FRoadEdgeId> Edges;
	Roads.QueryEdges(Bounds.ExpandBy(WidestHalf + Visual.TreeRoadClearanceM), Edges);

	TArray<TArray<FTransform>> Transforms;
	TArray<TArray<float>> Colors;
	Transforms.SetNum(Meshes.Num());
	Colors.SetNum(Meshes.Num());
	TArray<int32> Cells;
	TArray<FRoadEdgeId> NearEdges;
	const int64 FirstX = FMath::FloorToInt64(Bounds.Min.X / Spacing);
	const int64 FirstY = FMath::FloorToInt64(Bounds.Min.Y / Spacing);
	const int64 LastX = FMath::CeilToInt64(Bounds.Max.X / Spacing);
	const int64 LastY = FMath::CeilToInt64(Bounds.Max.Y / Spacing);
	for (int64 GX = FirstX; GX < LastX; ++GX)
	{
		for (int64 GY = FirstY; GY < LastY; ++GY)
		{
			const uint32 H = TreeHash(GX, GY, 0x7EE5u);
			const FVector2D P((GX + 0.5 + (TreeUnit(H * 2654435761u) - 0.5) * 0.9) * Spacing, (GY + 0.5 + (TreeUnit(H * 2246822519u) - 0.5) * 0.9) * Spacing);
			if (!Bounds.IsInside(P) || FMath::Abs(P.X) > Half - 4.0 || FMath::Abs(P.Y) > Half - 4.0)
			{
				continue;
			}
			const double Wood = Terrain.ResourceAt(EResource::Wood, P);
			const double Chance = FMath::SmoothStep(Visual.ForestThreshold, Visual.ForestThreshold + 0.3, Wood) * 0.85 + Visual.MeadowChance;
			if (TreeUnit(H) >= Chance)
			{
				continue;
			}
			if (Terrain.IsWaterAt(P) || Terrain.SlopeDegAt(P) > Visual.TreeMaxSlopeDeg)
			{
				continue;
			}
			// Fora da estrada (com folga) e de célula pintada ou com prédio.
			bool bBlocked = false;
			for (const FRoadEdgeId EdgeId : Edges)
			{
				const FRoadEdge& Edge = Roads.GetEdge(EdgeId);
				const double Clear = Sim.GetData().Roads.Types.IsValidIndex(Edge.Type) ? Sim.GetData().Roads.Types[Edge.Type].WidthM * 0.5 + Visual.TreeRoadClearanceM : WidestHalf;
				if (RoadGeometry::Closest(Edge.Points, P).Distance < Clear)
				{
					bBlocked = true;
					break;
				}
			}
			if (bBlocked)
			{
				continue;
			}
			Cells.Reset();
			Zones.QueryCells(FBox2D(P - FVector2D(CellSize), P + FVector2D(CellSize)), Cells);
			for (const int32 Cell : Cells)
			{
				const FZoneCell& C = Zones.GetCell(Cell);
				if ((C.Zone != INDEX_NONE || C.Building != INDEX_NONE) && FVector2D::DistSquared(C.Center, P) < FMath::Square(CellSize * 0.75))
				{
					bBlocked = true;
					break;
				}
			}
			if (bBlocked)
			{
				continue;
			}

			// Espécie pela altura do terreno e pelo peso; a variação e o tamanho pelo sorteio do ponto.
			const double Ground = Terrain.HeightAt(P);
			const double Level = (Ground - Terrain.GetMinHeight()) / HeightSpan;
			double Total = 0.0;
			for (const FQuadraTreeKind& Kind : Visual.TreeKinds)
			{
				Total += (Level >= Kind.TerrainMin && Level <= Kind.TerrainMax) ? Kind.Weight : 0.0;
			}
			if (Total <= 0.0)
			{
				continue;
			}
			double Pick = TreeUnit(H * 0x9E3779B1u) * Total;
			int32 KindIndex = 0;
			for (; KindIndex < Visual.TreeKinds.Num(); ++KindIndex)
			{
				const FQuadraTreeKind& Kind = Visual.TreeKinds[KindIndex];
				Pick -= (Level >= Kind.TerrainMin && Level <= Kind.TerrainMax) ? Kind.Weight : 0.0;
				if (Pick <= 0.0)
				{
					break;
				}
			}
			KindIndex = FMath::Min(KindIndex, Visual.TreeKinds.Num() - 1);
			const FQuadraTreeKind& Kind = Visual.TreeKinds[KindIndex];
			const uint32 H2 = TreeHash(GX, GY, 0x51D5u);
			const int32 MeshIndex = KindIndex * Variants + static_cast<int32>(H2 % Variants);
			if (!Meshes.IsValidIndex(MeshIndex))
			{
				continue;
			}
			const double Scale = FMath::Lerp(0.75, 1.25, TreeUnit(H2 >> 3));
			const double Yaw = TreeUnit(H2 * 747796405u) * 360.0;
			Transforms[MeshIndex].Add(FTransform(FRotator(0.0, Yaw, 0.0), FVector(P.X, P.Y, Ground - 0.15) * QuadraUnitsPerMeter, FVector(Scale)));
			const FLinearColor Leaf = Kind.LeafColors.Num() ? Kind.LeafColors[(H2 >> 7) % Kind.LeafColors.Num()] : FLinearColor::Green;
			const float Light = 0.85f + 0.3f * static_cast<float>(TreeUnit(H2 >> 11));
			Colors[MeshIndex].Append({ Leaf.R * Light, Leaf.G * Light, Leaf.B * Light });
		}
	}

	// Street trees (13.0): on both sidewalks, away from the corners and the lamps, never on a bridge.
	if (Visual.StreetTreeEveryM > 0.0)
	{
		constexpr double CornerM = 7.0;
		constexpr double LampClearM = 5.0;
		for (const FRoadEdgeId EdgeId : Edges)
		{
			const FRoadEdge& Edge = Roads.GetEdge(EdgeId);
			if (!Sim.GetData().Roads.Types.IsValidIndex(Edge.Type))
			{
				continue;
			}
			const FRoadType& Type = Sim.GetData().Roads.Types[Edge.Type];
			if (!Type.bSidewalk || !Type.Allows(EVehicleClass::Car))
			{
				continue;
			}
			const FRoadProfile* Profile = City.GetRoadProfile(EdgeId);
			const double From = QuadraRoadMesh::TrimAt(Roads, Sim.GetData().Roads, Edge.A) + CornerM;
			const double To = Edge.Length - QuadraRoadMesh::TrimAt(Roads, Sim.GetData().Roads, Edge.B) - CornerM;
			int32 Step = 0;
			for (double S = From; S < To; S += Visual.StreetTreeEveryM, ++Step)
			{
				const double ToLamp = FMath::Abs(FMath::Fmod(S, Visual.LampEveryM) - Visual.LampEveryM * 0.5);
				const RoadGeometry::FPolylinePoint At = RoadGeometry::PointAt(Edge.Points, S);
				for (const double Side : { 1.0, -1.0 })
				{
					const FVector2D P = At.Point + FVector2D(-At.Tangent.Y, At.Tangent.X) * Side * (Type.WidthM * 0.5 + 0.35);
					if (ToLamp < LampClearM || !Bounds.IsInside(P))
					{
						continue;
					}
					const double Ground = Terrain.HeightAt(P);
					const double Deck = Profile ? Profile->DeckAt(S) : Ground;
					const uint32 H = TreeHash(EdgeId.Index, Step * 2 + (Side > 0.0 ? 1 : 0), 0x57EEu);
					int32 MeshIndex = 0;
					FLinearColor Leaf;
					// One in eight is missing: nobody plants a perfect row.
					if (Deck > Ground + 0.6 || H % 8 == 0 || !PickCityTree(Visual, H, MeshIndex, Leaf))
					{
						continue;
					}
					const double Scale = FMath::Lerp(0.42, 0.58, TreeUnit(H >> 4));
					Transforms[MeshIndex].Add(FTransform(FRotator(0.0, TreeUnit(H * 747796405u) * 360.0, 0.0), FVector(P.X, P.Y, FMath::Max(Ground, Deck)) * QuadraUnitsPerMeter, FVector(Scale)));
					Colors[MeshIndex].Append({ Leaf.R, Leaf.G, Leaf.B });
				}
			}
		}
	}

	// Buffer duplo: o HISM some até montar a árvore interna dele. Os componentes velhos do pedaço
	// ficam na tela até os novos estarem prontos (Retire, no Tick), e o pedaço não pisca vazio.
	TArray<UHierarchicalInstancedStaticMeshComponent*>& Slots = Chunks.FindOrAdd(Chunk);
	FRetiring& Retire = Retiring.AddDefaulted_GetRef();
	for (UHierarchicalInstancedStaticMeshComponent* Old : Slots)
	{
		if (Old)
		{
			Retire.Old.Add(Old);
		}
	}
	Slots.Reset();
	Slots.SetNumZeroed(Meshes.Num());
	for (int32 MeshIndex = 0; MeshIndex < Meshes.Num(); ++MeshIndex)
	{
		UHierarchicalInstancedStaticMeshComponent*& Instances = Slots[MeshIndex];
		if (Transforms[MeshIndex].Num() == 0)
		{
			continue;
		}
		{
			Instances = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, FName(*FString::Printf(TEXT("Arvores_%d"), Counter++)));
			Instances->SetupAttachment(RootComponent);
			Instances->SetStaticMesh(Meshes[MeshIndex]);
			Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			const FQuadraTreeKind& TreeKind = Visual.TreeKinds[MeshIndex / Variants];
			const FQuadraAssetSlot* Slot = City.GetPresentation().Assets.FindTree(TreeKind.Species.Id);
			Instances->SetCastShadow(Visual.bTreeShadows);
			Instances->SetMobility(EComponentMobility::Movable);
			Instances->SetNumCustomDataFloats(3);
			Instances->SetCullDistances(0, static_cast<int32>(Visual.TreeCullM * QuadraUnitsPerMeter));
			if (BarkMaterial)
			{
				Instances->SetMaterial(0, BarkMaterial);
			}
			if (LeafMaterial)
			{
				Instances->SetMaterial(1, LeafMaterial);
			}
			if (Slot && Slot->HasMesh())
			{
				// Malha de fora: os materiais dela, ou os da vaga.
				Instances->EmptyOverrideMaterials();
				QuadraAssets::ApplyMaterials(Slot, Instances);
			}
			QuadraIndirectLight::LeaveOut(Instances);
			Instances->RegisterComponent();
			AllComponents.Add(Instances);
		}
		Instances->AddInstances(Transforms[MeshIndex], false, true, false);
		Retire.New.Add(Instances);
		// Uma por uma: a gravação em lote do ISM não passa pela ordem interna do HISM e a cor não chega.
		const TArray<float>& Data = Colors[MeshIndex];
		for (int32 i = 0; i < Transforms[MeshIndex].Num(); ++i)
		{
			Instances->SetCustomData(i, MakeArrayView(Data.GetData() + i * 3, 3), false);
		}
		Instances->MarkRenderStateDirty();
	}
}
