#include "QuadraZoneRenderer.h"
#include "QuadraCitySubsystem.h"
#include "QuadraRoadMesh.h"
#include "QuadraSimLog.h"
#include "QuadraWorldVisuals.h"
#include "Terrain.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** A célula pintada ocupa quase a célula inteira, para a grade aparecer entre elas. */
	constexpr double TileFill = 0.9;
	constexpr int32 ColorFloats = 3;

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
}

void AQuadraZoneRenderer::BeginPlay()
{
	Super::BeginPlay();
	Material = LoadObject<UMaterialInterface>(nullptr, AQuadraWorldVisuals::SolidMaterialPath);
	if (!Material)
	{
		UE_LOG(LogZoning, Error, TEXT("Material %s não existe: rode o preparar.ps1."), AQuadraWorldVisuals::SolidMaterialPath);
	}
}

UInstancedStaticMeshComponent* AQuadraZoneRenderer::MakeInstances(bool bCastShadow)
{
	UInstancedStaticMeshComponent* Instances = NewObject<UInstancedStaticMeshComponent>(this, FName(*FString::Printf(TEXT("Instancias_%d"), Counter++)));
	Instances->SetupAttachment(RootComponent);
	Instances->SetStaticMesh(Cube);
	Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Instances->SetCastShadow(bCastShadow);
	Instances->SetNumCustomDataFloats(ColorFloats);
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
	Added.Zoned = MakeInstances(false);
	Added.Unzoned = MakeInstances(false);
	Added.Unzoned->SetVisibility(bShowUnzoned);
	Added.Zoned->SetVisibility(bShowZoned);
	Added.Buildings = MakeInstances(true);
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
		Total += Pair.Value.Buildings->GetInstanceCount();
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

void AQuadraZoneRenderer::Sync(const UQuadraCitySubsystem& City)
{
	const FZoneGrid& Zones = City.GetSim().GetZones();
	const FBuildingSet& Buildings = City.GetSim().GetBuildings();
	const double ChunkM = City.GetPresentation().Visual.RoadChunkM;
	const bool bChunkChanged = ChunkM != SeenChunkM;
	if (!bChunkChanged && Zones.GetChanges().GetVersion() == SeenZoneVersion && Buildings.GetChanges().GetVersion() == SeenBuildingVersion)
	{
		return;
	}

	TSet<FIntPoint> Dirty;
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

	static const TArray<int32> None;
	for (const FIntPoint& Chunk : Dirty)
	{
		const double Start = FPlatformTime::Seconds();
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
	TArray<FTransform> Zoned, Unzoned, Boxes;
	TArray<float> ZonedColors, UnzonedColors, BoxColors;
	for (const int32 Index : Cells)
	{
		const FZoneCell& C = Zones.GetCell(Index);
		if (QuadraRoadMesh::ChunkOf(C.Center, ChunkM) != Chunk)
		{
			continue;
		}
		double Low, High;
		Footing(C.Center, C.Forward, Cell * TileFill, Cell * TileFill, Low, High);
		const double Base = bRelief ? Low - Visual.ZoneTileHeightM : 0.0;
		const FTransform Tile = BoxTransform(C.Center, C.Forward, Cell * TileFill, Cell * TileFill, High - Base + Visual.ZoneTileHeightM, Base);
		if (C.Zone == INDEX_NONE)
		{
			Unzoned.Add(Tile);
			AddColor(UnzonedColors, Visual.UnzonedCell);
		}
		else
		{
			const FLinearColor* Color = Visual.ZoneCellColors.Find(Sim.GetData().Zones.Types[C.Zone].Id);
			Zoned.Add(Tile);
			AddColor(ZonedColors, Color ? *Color : FLinearColor::White);
		}
	}

	for (const int32 Index : ChunkBuildings)
	{
		const FBuilding& B = Sim.GetBuildings().Get(Index);
		const double Length = B.WidthM - Visual.BuildingGapM * 2.0;
		const double Width = B.DepthM - Visual.BuildingGapM * 2.0;
		double Low, High;
		Footing(B.Center, B.Forward, Length, Width, Low, High);
		const double Bottom = bRelief ? Low - Visual.ZoneTileHeightM : Visual.ZoneTileHeightM;
		const double Floor = bRelief ? High + Visual.ZoneTileHeightM : Visual.ZoneTileHeightM;
		Boxes.Add(BoxTransform(B.Center, B.Forward, Length, Width, Floor - Bottom + B.HeightM, Bottom));
		if (B.IsPublic())
		{
			const FLinearColor* Color = Visual.ServiceColors.Find(Sim.GetData().Services.Types[B.PublicType].Id);
			AddColor(BoxColors, Color ? *Color : FLinearColor::White);
			continue;
		}
		if (B.bAbandoned)
		{
			AddColor(BoxColors, Visual.Abandoned);
			continue;
		}
		const FLinearColor* Base = Visual.ZoneBuildingColors.Find(Sim.GetData().Zones.Types[B.Zone].Id);
		// Cada prédio um pouco mais claro ou mais escuro, sempre o mesmo para o mesmo prédio.
		const float Tint = 1.f + static_cast<float>(Visual.BuildingTint) * ((HashCombine(::GetTypeHash(Index), 0x9E3779B9u) % 1000) / 500.f - 1.f);
		FLinearColor Color = (Base ? *Base : FLinearColor::Gray) * Tint;
		// Sem energia pesa mais que sem água: é a cor de alerta que aparece quando faltam as duas.
		if (!B.bPower || !B.bWater)
		{
			Color = FMath::Lerp(Color, !B.bPower ? Visual.NoPower : Visual.NoWater, static_cast<float>(Visual.AlertMix));
		}
		AddColor(BoxColors, Color);
	}

	if (Zoned.Num() == 0 && Unzoned.Num() == 0 && Boxes.Num() == 0 && !Chunks.Contains(Chunk))
	{
		return;
	}
	FChunk& Target = GetOrAddChunk(Chunk);
	Fill(Target.Zoned, Zoned, ZonedColors);
	Fill(Target.Unzoned, Unzoned, UnzonedColors);
	Fill(Target.Buildings, Boxes, BoxColors);
}
