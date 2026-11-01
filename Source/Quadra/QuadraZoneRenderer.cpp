#include "QuadraZoneRenderer.h"
#include "QuadraCitySubsystem.h"
#include "QuadraRoadMesh.h"
#include "QuadraSimLog.h"
#include "QuadraWorldVisuals.h"
#include "Terrain.h"
#include "QuadraMeshBuilder.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** A célula pintada ocupa quase a célula inteira, para a grade aparecer entre elas. */
	constexpr double TileFill = 0.9;
	constexpr int32 ColorFloats = 3;
	/** Corpo de prédio: cor, janelas (0, 1, 2) e luz acesa (0 ou 1). */
	constexpr int32 BodyFloats = 5;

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
	Added.Zoned = MakeInstances(false);
	Added.Unzoned = MakeInstances(false);
	Added.Unzoned->SetVisibility(bShowUnzoned);
	Added.Zoned->SetVisibility(bShowZoned);
	UStaticMesh* const PartMeshes[PartKinds] = { Cube, Cube, GableMesh, ShedMesh, Cylinder };
	for (int32 Kind = 0; Kind < PartKinds; ++Kind)
	{
		const bool bBody = Kind == static_cast<int32>(EShapeKind::Body);
		Added.Parts[Kind] = MakeInstances(true, PartMeshes[Kind], bBody ? BodyFloats : ColorFloats);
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
	TArray<FTransform> Zoned, Unzoned;
	TArray<float> ZonedColors, UnzonedColors;
	TArray<FTransform> PartTransforms[PartKinds];
	TArray<float> PartData[PartKinds];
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

	// Prédios (M11): a gramática de forma devolve as peças no espaço do prédio; aqui elas vão para o mundo.
	const double U = QuadraUnitsPerMeter / QuadraBasicShapeSizeUU;
	TArray<FShapePiece> Pieces;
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
		FBuildingGrammar::Generate(Input, Pieces);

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
