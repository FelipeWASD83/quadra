#include "QuadraZoneRenderer.h"
#include "QuadraIndirectLight.h"
#include "QuadraCameraPawn.h"
#include "GameFramework/PlayerController.h"
#include "QuadraCitySubsystem.h"
#include "QuadraRoadMesh.h"
#include "QuadraSimLog.h"
#include "QuadraTrafficRenderer.h"
#include "QuadraTreeRenderer.h"
#include "QuadraWorldVisuals.h"
#include "EngineUtils.h"
#include "Terrain.h"
#include "QuadraMeshBuilder.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** The tile covers the whole cell: the seam between cells is drawn by M_Lote, only with a build tool in hand. */
	constexpr double TileFill = 1.0;
	/** Lot tile: zone colour plus what the ground is made of (ELotGround). */
	constexpr int32 LotFloats = 4;
	constexpr int32 ColorFloats = 3;
	/** Corpo de prédio: cor, janelas (0, 1, 2) e luz acesa (0 ou 1). */
	constexpr int32 BodyFloats = 5;
	/** What M_Animado reads: colour 1, wheel phase, colour 2. */
	constexpr int32 CarFloats = 7;
	/** A parked car is a few pixels past this. */
	constexpr double CarCullM = 1400.0;
	/** A bush is a small city tree with part of the trunk in the ground. */
	constexpr double ShrubSunk = 0.34;

	FTransform BoxTransform(const FVector2D& CenterM, const FVector2D& Forward, double LengthM, double WidthM, double HeightM, double BaseM)
	{
		const FRotator Rotation(0.0, FMath::RadiansToDegrees(FMath::Atan2(Forward.Y, Forward.X)), 0.0);
		const FVector Location = FVector(CenterM.X, CenterM.Y, BaseM + HeightM * 0.5) * QuadraUnitsPerMeter;
		const FVector Scale = FVector(LengthM, WidthM, HeightM) * QuadraUnitsPerMeter / QuadraBasicShapeSizeUU;
		return FTransform(Rotation, Location, Scale);
	}

	void Fill(UInstancedStaticMeshComponent* Instances, const TArray<FTransform>& Transforms, const TArray<float>& Colors)
	{
		Instances->ClearInstances();
		if (Transforms.Num() == 0)
		{
			return;
		}
		Instances->AddInstances(Transforms, false, true, false);
		Instances->SetCustomData(0, Transforms.Num() - 1, Colors, true);
	}

	FLinearColor PickColor(const TArray<FLinearColor>& Palette, float Shade, const FLinearColor& Fallback)
	{
		return Palette.Num() == 0 ? Fallback : Palette[FMath::Clamp(FMath::FloorToInt32(Shade * Palette.Num()), 0, Palette.Num() - 1)];
	}

	/** What a lot is covered with; the numbers are the ones M_Lote reads. */
	enum class ELotGround : uint8 { Wild, Lawn, Paved, Yard };

	ELotGround GroundOf(const FZoneCell& Cell, const FString& ZoneId)
	{
		if (Cell.Building == INDEX_NONE)
		{
			return ELotGround::Wild;
		}
		if (ZoneId == TEXT("residencial") || ZoneId == TEXT("residencial_baixo"))
		{
			return ELotGround::Lawn;
		}
		return ZoneId == TEXT("industrial") ? ELotGround::Yard : ELotGround::Paved;
	}

	void AddColor(TArray<float>& Out, const FLinearColor& Color)
	{
		Out.Add(Color.R);
		Out.Add(Color.G);
		Out.Add(Color.B);
	}
}

AQuadraZoneRenderer::AQuadraZoneRenderer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Cube = CubeMesh.Object;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Cylinder = CylinderMesh.Object;
}

void AQuadraZoneRenderer::BeginPlay()
{
	Super::BeginPlay();
	Material = LoadObject<UMaterialInterface>(nullptr, AQuadraWorldVisuals::SolidMaterialPath);
	LotMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Quadra/Materiais/M_Lote.M_Lote"));
	BuildingMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Quadra/Materiais/M_Predio.M_Predio"));
	// Prismas de 1 m (100 uu) com a base no meio, como o cubo da engine: a escala da peça vale igual.
	{
		FQuadraMeshBuilder Gable;
		Gable.AddPrism({ FVector2D(-50.0, -50.0), FVector2D(50.0, -50.0), FVector2D(0.0, 50.0) }, 50.0);
		GableMesh = Gable.Build(this, TEXT("PrismaDuasAguas"));
		FQuadraMeshBuilder Shed;
		Shed.AddPrism({ FVector2D(-50.0, -50.0), FVector2D(50.0, -50.0), FVector2D(50.0, 50.0) }, 50.0);
		ShedMesh = Shed.Build(this, TEXT("PrismaUmaAgua"));
	}
	if (!Material)
	{
		UE_LOG(LogZoning, Error, TEXT("Material %s não existe: rode o preparar.ps1."), AQuadraWorldVisuals::SolidMaterialPath);
	}
}

UInstancedStaticMeshComponent* AQuadraZoneRenderer::MakeInstances(bool bCastShadow, UStaticMesh* InMesh, int32 CustomFloats)
{
	UInstancedStaticMeshComponent* Instances = NewObject<UInstancedStaticMeshComponent>(this, FName(*FString::Printf(TEXT("Instancias_%d"), Counter++)));
	Instances->SetupAttachment(RootComponent);
	Instances->SetStaticMesh(InMesh ? InMesh : Cube.Get());
	Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Instances->SetCastShadow(bCastShadow);
	Instances->SetNumCustomDataFloats(CustomFloats);
	Instances->SetMobility(EComponentMobility::Movable);
	if (Material)
	{
		Instances->SetMaterial(0, Material);
	}
	Instances->RegisterComponent();
	AllComponents.Add(Instances);
	return Instances;
}

AQuadraZoneRenderer::FChunk& AQuadraZoneRenderer::GetOrAddChunk(const FIntPoint& Chunk)
{
	if (FChunk* Existing = Chunks.Find(Chunk))
	{
		return *Existing;
	}
	FChunk& Added = Chunks.Add(Chunk);
	Added.Zoned = MakeInstances(false, nullptr, LotFloats);
	Added.Unzoned = MakeInstances(false, nullptr, LotFloats);
	QuadraIndirectLight::LeaveOut(Added.Zoned);
	QuadraIndirectLight::LeaveOut(Added.Unzoned);
	if (LotMaterial)
	{
		Added.Zoned->SetMaterial(0, LotMaterial);
		Added.Unzoned->SetMaterial(0, LotMaterial);
	}
	Added.Unzoned->SetVisibility(bShowUnzoned);
	Added.Zoned->SetVisibility(bShowZoned);
	UStaticMesh* const PartMeshes[PartKinds] = { Cube, Cube, GableMesh, ShedMesh, Cylinder };
	for (int32 Kind = 0; Kind < PartKinds; ++Kind)
	{
		const bool bBody = Kind == static_cast<int32>(EShapeKind::Body);
		Added.Parts[Kind] = MakeInstances(true, PartMeshes[Kind], bBody ? BodyFloats : ColorFloats);
		if (Kind == static_cast<int32>(EShapeKind::Solid))
		{
			QuadraIndirectLight::LeaveOut(Added.Parts[Kind]);
		}
		if (bBody && BuildingMaterial)
		{
			Added.Parts[Kind]->SetMaterial(0, BuildingMaterial);
		}
	}
	return Added;
}

void AQuadraZoneRenderer::SetShowUnzoned(bool bShow)
{
	if (bShow == bShowUnzoned)
	{
		return;
	}
	bShowUnzoned = bShow;
	for (TPair<FIntPoint, FChunk>& Pair : Chunks)
	{
		Pair.Value.Unzoned->SetVisibility(bShow);
	}
}

void AQuadraZoneRenderer::SetShowZoned(bool bShow)
{
	if (bShow == bShowZoned)
	{
		return;
	}
	bShowZoned = bShow;
	for (TPair<FIntPoint, FChunk>& Pair : Chunks)
	{
		Pair.Value.Zoned->SetVisibility(bShow);
	}
}

int32 AQuadraZoneRenderer::GetBuildingInstances() const
{
	int32 Total = 0;
	for (const TPair<FIntPoint, FChunk>& Pair : Chunks)
	{
		for (const TObjectPtr<UInstancedStaticMeshComponent>& Part : Pair.Value.Parts)
		{
			Total += Part->GetInstanceCount();
		}
	}
	return Total;
}

void AQuadraZoneRenderer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>();
	if (City && City->IsReady())
	{
		Sync(*City);
	}
}

void AQuadraZoneRenderer::AddGardenTree(const UQuadraCitySubsystem& City, const FVector2D& Cell, TMap<int32, TArray<FTransform>>& Out, TMap<int32, TArray<float>>& OutColors) const
{
	const AQuadraTreeRenderer* Trees = TreeSource.Get();
	const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
	if (!Trees)
	{
		return;
	}
	FRandomStream Random(static_cast<int32>(HashCombine(::GetTypeHash(FMath::RoundToInt32(Cell.X * 4.0)), ::GetTypeHash(FMath::RoundToInt32(Cell.Y * 4.0)))));
	int32 MeshIndex = 0;
	FLinearColor Leaf;
	if (Random.GetFraction() >= Visual.GardenTreeChance || !Trees->PickCityTree(Visual, Random.GetUnsignedInt(), MeshIndex, Leaf))
	{
		return;
	}
	const FVector2D P = Cell + FVector2D(Random.FRandRange(-2.0f, 2.0f), Random.FRandRange(-2.0f, 2.0f));
	const double Scale = Random.FRandRange(0.5f, 0.85f);
	Out.FindOrAdd(MeshIndex).Add(FTransform(FRotator(0.0, Random.FRandRange(0.f, 360.f), 0.0), FVector(P.X, P.Y, City.GroundM(P)) * QuadraUnitsPerMeter, FVector(Scale)));
	AddColor(OutColors.FindOrAdd(MeshIndex), Leaf);
}

const TArray<FShapePiece>& AQuadraZoneRenderer::ShapeOf(const FShapeInput& Input)
{
	// Buildings that are gone stay here until the table is this big; then it starts over.
	constexpr int32 MaxKnownShapes = 40000;
	uint32 Key = HashCombine(GetTypeHash(Input.Style), GetTypeHash(Input.Seed));
	Key = HashCombine(Key, HashCombine(GetTypeHash(Input.Level), GetTypeHash(Input.HeightM)));
	Key = HashCombine(Key, HashCombine(GetTypeHash(Input.WidthM), GetTypeHash(Input.DepthM)));
	if (KnownShapes.Num() >= MaxKnownShapes && !KnownShapes.Contains(Key))
	{
		KnownShapes.Reset();
	}
	FKnownShape& Known = KnownShapes.FindOrAdd(Key);
	const FShapeInput& Last = Known.Input;
	if (Known.Pieces.IsEmpty() || Last.Seed != Input.Seed || Last.Level != Input.Level || Last.WidthM != Input.WidthM
		|| Last.DepthM != Input.DepthM || Last.HeightM != Input.HeightM || Last.Style != Input.Style)
	{
		Known.Input = Input;
		FBuildingGrammar::Generate(Input, Known.Pieces);
	}
	return Known.Pieces;
}

void AQuadraZoneRenderer::Sync(const UQuadraCitySubsystem& City)
{
	if (!TreeSource.IsValid())
	{
		for (TActorIterator<AQuadraTreeRenderer> It(GetWorld()); It; ++It)
		{
			TreeSource = *It;
			break;
		}
	}
	const FZoneGrid& Zones = City.GetSim().GetZones();
	const FBuildingSet& Buildings = City.GetSim().GetBuildings();
	const double ChunkM = City.GetPresentation().Visual.RoadChunkM;
	// The tree meshes are built after the first lots: once they exist, the lots are redone with the trees.
	if (!CarSource.IsValid())
	{
		for (TActorIterator<AQuadraTrafficRenderer> It(GetWorld()); It; ++It)
		{
			CarSource = *It;
			break;
		}
	}
	if (CarMeshes.IsEmpty() && CarSource.IsValid())
	{
		for (const AQuadraTrafficRenderer::FCarMesh& Car : CarSource->GetCarMeshes(City.GetPresentation().Visual))
		{
			UMaterialInstanceDynamic* Parked = Car.Material ? UMaterialInstanceDynamic::Create(Car.Material, this) : nullptr;
			if (const UMaterialInstanceDynamic* Moving = Cast<UMaterialInstanceDynamic>(Car.Material))
			{
				Parked = UMaterialInstanceDynamic::Create(Moving->Parent, this);
				Parked->CopyParameterOverrides(const_cast<UMaterialInstanceDynamic*>(Moving));
			}
			if (Parked)
			{
				Parked->SetScalarParameterValue(TEXT("Farol"), 0.f);
			}
			CarMeshes.Add(Car.Mesh);
			CarMaterials.Add(Parked);
			CarSecond.Add(Car.Second);
		}
	}
	const bool bTreesReady = TreeSource.IsValid() && TreeSource->GetMesh(0) != nullptr && !CarMeshes.IsEmpty();
	const bool bChunkChanged = ChunkM != SeenChunkM || bTreesReady != bSeenTrees;
	bSeenTrees = bTreesReady;
	if (!bChunkChanged && Pending.IsEmpty() && Zones.GetChanges().GetVersion() == SeenZoneVersion && Buildings.GetChanges().GetVersion() == SeenBuildingVersion)
	{
		return;
	}

	TSet<FIntPoint> Dirty = MoveTemp(Pending);
	Pending.Reset();
	TArray<FBox2D> ZoneAreas, BuildingAreas;
	const bool bIncremental = !bChunkChanged
		&& Zones.GetChanges().GetChangesSince(SeenZoneVersion, ZoneAreas)
		&& Buildings.GetChanges().GetChangesSince(SeenBuildingVersion, BuildingAreas);
	if (bIncremental)
	{
		ZoneAreas.Append(BuildingAreas);
		for (const FBox2D& Area : ZoneAreas)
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
		for (TPair<FIntPoint, FChunk>& Pair : Chunks)
		{
			Dirty.Add(Pair.Key);
		}
		Zones.ForEachCell([&](int32, const FZoneCell& Cell) { Dirty.Add(QuadraRoadMesh::ChunkOf(Cell.Center, ChunkM)); });
	}

	// Prédios agrupados por pedaço uma vez só (o conjunto de prédios não tem índice espacial).
	TMap<FIntPoint, TArray<int32>> BuildingsByChunk;
	Buildings.ForEach([&](int32 Index, const FBuilding& Building)
	{
		const FIntPoint Chunk = QuadraRoadMesh::ChunkOf(Building.Center, ChunkM);
		if (Dirty.Contains(Chunk))
		{
			BuildingsByChunk.FindOrAdd(Chunk).Add(Index);
		}
	});

	// What is near the camera goes first: a lot the player has just painted cannot wait for the other side of the city.
	TArray<FIntPoint> Order = Dirty.Array();
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (const AQuadraCameraPawn* Pawn = Player ? Cast<AQuadraCameraPawn>(Player->GetPawn()) : nullptr)
	{
		const FVector2D Eye = Pawn->GetPivotM() / ChunkM - FVector2D(0.5, 0.5);
		Order.Sort([&Eye](const FIntPoint& A, const FIntPoint& B)
		{
			return FVector2D::DistSquared(FVector2D(A), Eye) < FVector2D::DistSquared(FVector2D(B), Eye);
		});
	}
	constexpr double FrameBudgetMs = 4.0;
	const double Begin = FPlatformTime::Seconds();
	static const TArray<int32> None;
	for (const FIntPoint& Chunk : Order)
	{
		const double Start = FPlatformTime::Seconds();
		// A city that has just been loaded is drawn whole at once.
		if (bIncremental && (Start - Begin) * 1000.0 > FrameBudgetMs)
		{
			Pending.Add(Chunk);
			continue;
		}
		const TArray<int32>* List = BuildingsByChunk.Find(Chunk);
		RebuildChunk(City, Chunk, List ? *List : None);
		WorstChunkMs = FMath::Max(WorstChunkMs, (FPlatformTime::Seconds() - Start) * 1000.0);
	}
	SeenZoneVersion = Zones.GetChanges().GetVersion();
	SeenBuildingVersion = Buildings.GetChanges().GetVersion();
	SeenChunkM = ChunkM;
}

void AQuadraZoneRenderer::RebuildChunk(const UQuadraCitySubsystem& City, const FIntPoint& Chunk, const TArray<int32>& ChunkBuildings)
{
	const FCitySimulation& Sim = City.GetSim();
	const FZoneGrid& Zones = Sim.GetZones();
	const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
	const double ChunkM = Visual.RoadChunkM;
	const double Cell = Zones.GetCellSize();

	const FTerrain& Terrain = Sim.GetTerrain();
	const bool bRelief = !Terrain.IsFlat();
	// Menor e maior altura do chão nos cantos de um retângulo girado: a célula e o prédio assentam no mais
	// baixo e sobem até o mais alto (fica uma base, como fundação, no lado da descida).
	auto Footing = [&Terrain, bRelief](const FVector2D& Center, const FVector2D& Forward, double Length, double Width, double& OutLow, double& OutHigh)
	{
		OutLow = OutHigh = 0.0;
		if (!bRelief)
		{
			return;
		}
		const FVector2D Right(-Forward.Y, Forward.X);
		OutLow = TNumericLimits<double>::Max();
		OutHigh = TNumericLimits<double>::Lowest();
		for (const FVector2D& C : { Center + Forward * Length * 0.5 + Right * Width * 0.5, Center + Forward * Length * 0.5 - Right * Width * 0.5,
			Center - Forward * Length * 0.5 + Right * Width * 0.5, Center - Forward * Length * 0.5 - Right * Width * 0.5, Center })
		{
			const double H = Terrain.HeightAt(C);
			OutLow = FMath::Min(OutLow, H);
			OutHigh = FMath::Max(OutHigh, H);
		}
	};

	TArray<int32> Cells;
	Zones.QueryCells(QuadraRoadMesh::ChunkBounds(Chunk, ChunkM), Cells);
	TArray<FTransform> Zoned, Unzoned;
	TArray<float> ZonedColors, UnzonedColors;
	TMap<int32, TArray<FTransform>> TreeTransforms;
	TMap<int32, TArray<float>> TreeColors;
	TMap<int32, TArray<FTransform>> CarTransforms;
	TMap<int32, TArray<float>> CarData;
	TArray<FTransform> PartTransforms[PartKinds];
	TArray<float> PartData[PartKinds];
	for (const int32 Index : Cells)
	{
		const FZoneCell& C = Zones.GetCell(Index);
		if (QuadraRoadMesh::ChunkOf(C.Center, ChunkM) != Chunk)
		{
			continue;
		}
		// Never on the cell that faces the street: that is where the next house goes, and the sidewalk has its own trees.
		if (C.Building == INDEX_NONE && C.Depth > 0)
		{
			AddGardenTree(City, C.Center, TreeTransforms, TreeColors);
		}
		double Low, High;
		Footing(C.Center, C.Forward, Cell * TileFill, Cell * TileFill, Low, High);
		const double Base = bRelief ? Low - Visual.ZoneTileHeightM : 0.0;
		const FTransform Tile = BoxTransform(C.Center, C.Forward, Cell * TileFill, Cell * TileFill, High - Base + Visual.ZoneTileHeightM, Base);
		if (C.Zone == INDEX_NONE)
		{
			// Under a public building the lot is paved and always visible.
			const bool bBuilt = C.Building != INDEX_NONE;
			(bBuilt ? Zoned : Unzoned).Add(Tile);
			TArray<float>& Colors = bBuilt ? ZonedColors : UnzonedColors;
			AddColor(Colors, Visual.UnzonedCell);
			Colors.Add(static_cast<float>(GroundOf(C, FString())));
		}
		else
		{
			const FString& ZoneId = Sim.GetData().Zones.Types[C.Zone].Id;
			const FLinearColor* Color = Visual.ZoneCellColors.Find(ZoneId);
			Zoned.Add(Tile);
			AddColor(ZonedColors, Color ? *Color : FLinearColor::White);
			ZonedColors.Add(static_cast<float>(GroundOf(C, ZoneId)));
		}
	}

	// Prédios (M11): a gramática de forma devolve as peças no espaço do prédio; aqui elas vão para o mundo.
	const double U = QuadraUnitsPerMeter / QuadraBasicShapeSizeUU;
	TMap<UStaticMesh*, TArray<FTransform>> CustomTransforms;
	TMap<UStaticMesh*, TArray<float>> CustomData;
	TMap<UStaticMesh*, const FQuadraAssetSlot*> CustomSlots;
	for (const int32 Index : ChunkBuildings)
	{
		const FBuilding& B = Sim.GetBuildings().Get(Index);
		const double Length = B.WidthM - Visual.BuildingGapM * 2.0;
		const double Width = B.DepthM - Visual.BuildingGapM * 2.0;
		double Low, High;
		Footing(B.Center, B.Forward, Length, Width, Low, High);
		const double Bottom = bRelief ? Low - Visual.ZoneTileHeightM : Visual.ZoneTileHeightM;
		const double Floor = bRelief ? High + Visual.ZoneTileHeightM : Visual.ZoneTileHeightM;

		const FBuildingType* Type = !B.IsPublic() && Sim.GetData().Buildings.Types.IsValidIndex(B.Type) ? &Sim.GetData().Buildings.Types[B.Type] : nullptr;
		FShapeInput Input;
		const FString* Style = Type ? Visual.BuildingStyles.Find(Type->Id) : nullptr;
		const FString* PublicStyle = B.IsPublic() && Sim.GetData().Services.Types.IsValidIndex(B.PublicType) ? Visual.PublicStyles.Find(Sim.GetData().Services.Types[B.PublicType].Id) : nullptr;
		Input.Style = B.IsPublic() ? (PublicStyle ? *PublicStyle : Visual.PublicStyle) : (Style ? *Style : FString(TEXT("caixa")));
		Input.Level = Type ? Type->Level : 1;
		Input.WidthM = Length;
		Input.DepthM = Width;
		Input.HeightM = B.HeightM;
		Input.Seed = FBuildingGrammar::SeedFor(B.Center, B.IsPublic() ? 1000 + B.PublicType : B.Type);

		// Vaga preenchida no assets.json: a malha de lá esticada no terreno e na altura do prédio, no lugar da gramática.
		const FQuadraAssetSlot* Slot = Type ? City.GetPresentation().Assets.FindBuilding(Type->Id) : nullptr;
		if (UStaticMesh* Custom = Slot && Slot->HasMesh() ? QuadraAssets::LoadMesh(Slot) : nullptr)
		{
			const FBox Bounds = Custom->GetBoundingBox();
			const FVector Size = Bounds.GetSize().ComponentMax(FVector(1.0));
			const double TotalH = Floor - Bottom + B.HeightM;
			const FVector Scale(Length * QuadraUnitsPerMeter / Size.X, Width * QuadraUnitsPerMeter / Size.Y, TotalH * QuadraUnitsPerMeter / Size.Z);
			const FVector2D AxisX(B.Right.Y, -B.Right.X);
			const FRotator Rotation(0.0, FMath::RadiansToDegrees(FMath::Atan2(AxisX.Y, AxisX.X)), 0.0);
			const FVector Pivot = Rotation.RotateVector(FVector(-Bounds.GetCenter().X, -Bounds.GetCenter().Y, -Bounds.Min.Z) * Scale);
			CustomTransforms.FindOrAdd(Custom).Add(FTransform(Rotation, FVector(B.Center.X, B.Center.Y, Bottom) * QuadraUnitsPerMeter + Pivot, Scale));
			const FLinearColor* Base = Visual.ZoneBuildingColors.Find(Sim.GetData().Zones.Types.IsValidIndex(B.Zone) ? Sim.GetData().Zones.Types[B.Zone].Id : FString());
			AddColor(CustomData.FindOrAdd(Custom), B.FireDays > 0 ? Visual.Burning : B.bAbandoned ? Visual.Abandoned : (Base ? *Base : FLinearColor::Gray));
			CustomSlots.Add(Custom, Slot);
			continue;
		}
		const TArray<FShapePiece>& Pieces = ShapeOf(Input);

		// Cor de cada papel neste prédio.
		// Prédio público não tem zona (Zone = INDEX_NONE).
		const FString ZoneId = Sim.GetData().Zones.Types.IsValidIndex(B.Zone) ? Sim.GetData().Zones.Types[B.Zone].Id : FString();
		auto ColorOf = [&](const FShapePiece& P) -> FLinearColor
		{
			switch (P.Color)
			{
			case EShapeColor::Wall:
			{
				if (B.IsPublic())
				{
					const FLinearColor* Color = Visual.ServiceColors.Find(Sim.GetData().Services.Types[B.PublicType].Id);
					return Color ? *Color : FLinearColor::White;
				}
				const FLinearColor* Base = Visual.ZoneBuildingColors.Find(ZoneId);
				const TArray<FLinearColor>* Palette = Visual.WallPalettes.Find(ZoneId);
				const FLinearColor Picked = Palette ? PickColor(*Palette, P.Shade, Base ? *Base : FLinearColor::Gray) : (Base ? *Base : FLinearColor::Gray);
				// Cada prédio um pouco mais claro ou mais escuro, sempre o mesmo para o mesmo prédio.
				const float Tint = 1.f + static_cast<float>(Visual.BuildingTint) * ((Input.Seed % 1000u) / 500.f - 1.f);
				return Picked * Tint;
			}
			case EShapeColor::Roof: return PickColor(Visual.RoofPalette, P.Shade, Visual.DarkColor);
			case EShapeColor::Trim: return Visual.TrimColor;
			case EShapeColor::Accent: return PickColor(Visual.AccentPalette, P.Shade, Visual.TrimColor);
			case EShapeColor::Dark: return Visual.DarkColor;
			case EShapeColor::Glass: return Visual.GlassColor;
			case EShapeColor::Pavement: return Visual.PavementColor;
			case EShapeColor::Crop: return PickColor(Visual.CropPalette, P.Shade, Visual.WoodColor);
			case EShapeColor::Wood: return Visual.WoodColor * (0.8f + 0.4f * P.Shade);
			case EShapeColor::Metal: return Visual.MetalColor;
			case EShapeColor::Leaf: return Visual.TreeKinds.Num() ? PickColor(Visual.TreeKinds[0].LeafColors, P.Shade * 0.7f, FLinearColor::Green) * 0.8f : FLinearColor::Green;
			default: return FLinearColor::Gray;
			}
		};
		// Abandonado puxa tudo para o cinza; sem energia ou água só a parede avisa. À noite só acende com energia.
		const bool bLit = B.bPower && !B.bAbandoned;
		const FLinearColor Alert = !B.bPower ? Visual.NoPower : Visual.NoWater;
		const bool bAlert = !B.bAbandoned && (!B.bPower || !B.bWater);

		const FVector2D AxisX(B.Right.Y, -B.Right.X);
		const FQuat BaseQuat = FRotator(0.0, FMath::RadiansToDegrees(FMath::Atan2(AxisX.Y, AxisX.X)), 0.0).Quaternion();
		for (const FShapePiece& P : Pieces)
		{
			FVector Center = P.Center;
			FVector Size = P.Size;
			// Peça que pisa no chão desce até a fundação no lado da descida (como a caixa antiga).
			if (Bottom < Floor - 0.001 && P.Rotation.Pitch == 0.0 && P.Rotation.Roll == 0.0 && P.Center.Z - P.Size.Z * 0.5 < 0.01)
			{
				const double Extra = Floor - Bottom;
				Size.Z += Extra;
				Center.Z -= Extra * 0.5;
			}
			const FVector2D At = B.Center + AxisX * Center.X + B.Right * Center.Y;
			const int32 Kind = static_cast<int32>(P.Kind);
			if (P.Kind == EShapeKind::Car || P.Kind == EShapeKind::Shrub)
			{
				// Nobody parks at a building that was left or is on fire.
				const uint32 Hash = HashCombine(Input.Seed, ::GetTypeHash(FMath::RoundToInt32(P.Center.X * 100.0) * 7919 + FMath::RoundToInt32(P.Center.Y * 100.0)));
				if (P.Kind == EShapeKind::Car && !CarMeshes.IsEmpty() && !B.bAbandoned && B.FireDays == 0 && Visual.VehicleColors.Num() > 0)
				{
					const int32 Mesh = (HashCombine(::GetTypeHash(Chunk.X), ::GetTypeHash(Chunk.Y)) + Hash % CarsPerChunk) % CarMeshes.Num();
					CarTransforms.FindOrAdd(Mesh).Add(FTransform(BaseQuat * P.Rotation.Quaternion(), FVector(At.X, At.Y, Floor + 0.05) * QuadraUnitsPerMeter));
					TArray<float>& Data = CarData.FindOrAdd(Mesh);
					AddColor(Data, Visual.VehicleColors[(Hash >> 8) % Visual.VehicleColors.Num()]);
					Data.Add(0.f);
					AddColor(Data, CarSecond[Mesh]);
				}
				int32 TreeMesh = 0;
				FLinearColor Leaf;
				if (P.Kind == EShapeKind::Shrub && TreeSource.IsValid() && TreeSource->PickCityTree(Visual, Hash, TreeMesh, Leaf) && TreeSource->GetMesh(TreeMesh))
				{
					const FVector TreeSize = TreeSource->GetMesh(TreeMesh)->GetBounds().BoxExtent * 2.0 / QuadraUnitsPerMeter;
					const double Scale = P.Size.X / FMath::Max(1.0, FMath::Min(TreeSize.X, TreeSize.Y));
					TreeTransforms.FindOrAdd(TreeMesh).Add(FTransform(FRotator(0.0, Hash % 360u, 0.0), FVector(At.X, At.Y, Floor - TreeSize.Z * Scale * ShrubSunk) * QuadraUnitsPerMeter, FVector(Scale)));
					AddColor(TreeColors.FindOrAdd(TreeMesh), Leaf * 0.85f);
				}
				continue;
			}
			PartTransforms[Kind].Add(FTransform(BaseQuat * P.Rotation.Quaternion(), FVector(At.X, At.Y, Floor + Center.Z) * QuadraUnitsPerMeter, Size * U));
			FLinearColor Color = ColorOf(P);
			if (B.FireDays > 0)
			{
				// Ciclo 7: queimando, a cor escurece e avermelha a cada dia de fogo.
				Color = FMath::Lerp(Color, Visual.Burning, FMath::Min(0.9f, 0.5f + 0.15f * B.FireDays));
			}
			else if (B.bAbandoned)
			{
				Color = FMath::Lerp(Color, Visual.Abandoned, 0.75f);
			}
			else if (bAlert && P.Color == EShapeColor::Wall)
			{
				Color = FMath::Lerp(Color, Alert, static_cast<float>(Visual.AlertMix));
			}
			AddColor(PartData[Kind], Color);
			if (P.Kind == EShapeKind::Body)
			{
				PartData[Kind].Add(P.Windows);
				PartData[Kind].Add(bLit ? 1.f : 0.f);
			}
		}
	}

	bool bAnyPart = false;
	for (const TArray<FTransform>& Transforms : PartTransforms)
	{
		bAnyPart |= Transforms.Num() > 0;
	}
	bAnyPart |= CustomTransforms.Num() > 0;
	if (Zoned.Num() == 0 && Unzoned.Num() == 0 && !bAnyPart && !Chunks.Contains(Chunk))
	{
		return;
	}
	FChunk& Target = GetOrAddChunk(Chunk);
	Fill(Target.Zoned, Zoned, ZonedColors);
	Fill(Target.Unzoned, Unzoned, UnzonedColors);
	for (int32 Kind = 0; Kind < PartKinds; ++Kind)
	{
		Fill(Target.Parts[Kind], PartTransforms[Kind], PartData[Kind]);
	}
	for (TPair<int32, UInstancedStaticMeshComponent*>& Pair : Target.Trees)
	{
		if (!TreeTransforms.Contains(Pair.Key))
		{
			Pair.Value->ClearInstances();
		}
	}
	for (const TPair<int32, TArray<FTransform>>& Pair : TreeTransforms)
	{
		UInstancedStaticMeshComponent*& Instances = Target.Trees.FindOrAdd(Pair.Key);
		if (!Instances)
		{
			Instances = MakeInstances(Visual.bTreeShadows, TreeSource->GetMesh(Pair.Key), ColorFloats);
			QuadraIndirectLight::LeaveOut(Instances);
			Instances->SetMaterial(0, TreeSource->GetBarkMaterial());
			Instances->SetMaterial(1, TreeSource->GetLeafMaterial());
			Instances->SetCullDistances(0, static_cast<int32>(Visual.TreeCullM * QuadraUnitsPerMeter));
		}
		Fill(Instances, Pair.Value, TreeColors[Pair.Key]);
	}
	for (TPair<int32, UInstancedStaticMeshComponent*>& Pair : Target.Cars)
	{
		if (!CarTransforms.Contains(Pair.Key))
		{
			Pair.Value->ClearInstances();
		}
	}
	for (const TPair<int32, TArray<FTransform>>& Pair : CarTransforms)
	{
		UInstancedStaticMeshComponent*& Instances = Target.Cars.FindOrAdd(Pair.Key);
		if (!Instances)
		{
			Instances = MakeInstances(true, CarMeshes[Pair.Key], CarFloats);
			QuadraIndirectLight::LeaveOut(Instances);
			Instances->SetMaterial(0, CarMaterials[Pair.Key]);
			// Parked: the wheels do not turn, and the shadow of the car can stay in the cache.
			Instances->SetEvaluateWorldPositionOffset(false);
			Instances->SetCullDistances(0, static_cast<int32>(CarCullM * QuadraUnitsPerMeter));
		}
		Fill(Instances, Pair.Value, CarData[Pair.Key]);
	}
	for (TPair<UStaticMesh*, UInstancedStaticMeshComponent*>& Pair : Target.Custom)
	{
		if (!CustomTransforms.Contains(Pair.Key))
		{
			Pair.Value->ClearInstances();
		}
	}
	for (TPair<UStaticMesh*, TArray<FTransform>>& Pair : CustomTransforms)
	{
		UInstancedStaticMeshComponent*& Instances = Target.Custom.FindOrAdd(Pair.Key);
		if (!Instances)
		{
			Instances = MakeInstances(true, Pair.Key, ColorFloats);
			// Os materiais da própria malha, ou os da vaga; nunca o sólido de cor por instância.
			Instances->EmptyOverrideMaterials();
			QuadraAssets::ApplyMaterials(CustomSlots.FindRef(Pair.Key), Instances);
		}
		Fill(Instances, Pair.Value, CustomData[Pair.Key]);
	}
}
