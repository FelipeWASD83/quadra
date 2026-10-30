#include "QuadraPedestrianRenderer.h"
#include "QuadraAgentMeshes.h"
#include "QuadraCameraPawn.h"
#include "QuadraCitySubsystem.h"
#include "QuadraConfig.h"
#include "QuadraMeshBuilder.h"
#include "QuadraSimLog.h"
#include "RoadGeometry.h"
#include "RoadProfile.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	/** Mesma ordem dos veículos: cor 1 (camisa), fase do passo, cor 2 (calça). */
	constexpr int32 WalkerFloats = 7;
	/** Com a câmera mais longe que isto o pedestre tem um ou dois pixels: ninguém anda. */
	constexpr double WalkerMaxCameraM = 1400.0;
	/** A câmera andou isto e a lista de ruas é refeita. */
	constexpr double WalkerRefreshM = 120.0;
}

AQuadraPedestrianRenderer::AQuadraPedestrianRenderer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	Random.Initialize(0x9ED5);
}

void AQuadraPedestrianRenderer::BuildMeshes(const UQuadraCitySubsystem& City)
{
	const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Quadra/Materiais/M_Animado.M_Animado"));
	const FQuadraAssetSlot* Slot = &City.GetPresentation().Assets.Pedestrian;
	UStaticMesh* Custom = QuadraAssets::LoadMesh(Slot);
	const int32 Variants = Custom ? 1 : (Slot->Variants > 0 ? Slot->Variants : Visual.PedestrianVariants);
	for (int32 Variant = 0; Variant < Variants; ++Variant)
	{
		const uint32 Seed = HashCombine(0x5EEDu, ::GetTypeHash(Variant));
		const FLinearColor Skin = Visual.SkinColors.Num() ? Visual.SkinColors[Variant % Visual.SkinColors.Num()] : FLinearColor(0.8f, 0.6f, 0.45f);
		QuadraAgentMeshes::FAnimatedMesh Animated;
		if (Custom)
		{
			Animated.Mesh = Custom;
		}
		else
		{
			Animated = QuadraAgentMeshes::BuildAnimated(this, FName(*FString::Printf(TEXT("Pedestre_%d"), Variant)),
				Visual.PedestrianVatFrames, [Seed, Skin](double P, FQuadraMeshBuilder& Out) { QuadraAgentMeshes::BuildPedestrian(Seed, P, Skin, Out); });
		}
		if (!Animated.Mesh)
		{
			continue;
		}
		UMaterialInstanceDynamic* Material = Base && !Custom ? UMaterialInstanceDynamic::Create(Base, this) : nullptr;
		if (Material)
		{
			Material->SetTextureParameterValue(TEXT("VAT"), Animated.Vat);
			Material->SetScalarParameterValue(TEXT("Quadros"), static_cast<float>(Animated.Frames));
		}
		UInstancedStaticMeshComponent* Instances = NewObject<UInstancedStaticMeshComponent>(this, FName(*FString::Printf(TEXT("Pedestres_%d"), Variant)));
		Instances->SetupAttachment(RootComponent);
		Instances->SetStaticMesh(Animated.Mesh);
		Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Instances->SetNumCustomDataFloats(WalkerFloats);
		Instances->SetMobility(EComponentMobility::Movable);
		Instances->SetCastShadow(true);
		if (Material)
		{
			Instances->SetMaterial(0, Material);
		}
		QuadraAssets::ApplyMaterials(Slot, Instances);
		Instances->RegisterComponent();
		Meshes.Add(Animated.Mesh);
		Vats.Add(Animated.Vat);
		Materials.Add(Material);
		Components.Add(Instances);
	}
	if (Components.Num() == 0)
	{
		return;
	}
	// Um pedestre por vaga, distribuídos pelas aparências; a vaga nunca troca de aparência.
	const int32 Count = Visual.PedestrianCount;
	Transforms.SetNum(Components.Num());
	CustomData.SetNum(Components.Num());
	Edge.SetNum(Count);
	Along.SetNumZeroed(Count);
	Speed.SetNumZeroed(Count);
	Phase.SetNumZeroed(Count);
	Dir.SetNumZeroed(Count);
	Side.SetNumZeroed(Count);
	bAlive.SetNumZeroed(Count);
	Mesh.SetNumZeroed(Count);
	Instance.SetNumZeroed(Count);
	Shirt.SetNum(Count);
	Pants.SetNum(Count);
	for (int32 i = 0; i < Count; ++i)
	{
		Mesh[i] = i % Components.Num();
		Instance[i] = Transforms[Mesh[i]].Add(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector));
		Shirt[i] = Visual.ShirtColors.Num() ? Visual.ShirtColors[Random.RandHelper(Visual.ShirtColors.Num())] : FLinearColor::White;
		Pants[i] = Visual.PantsColors.Num() ? Visual.PantsColors[Random.RandHelper(Visual.PantsColors.Num())] : FLinearColor::Gray;
	}
	for (int32 m = 0; m < Components.Num(); ++m)
	{
		Components[m]->AddInstances(Transforms[m], false, false, false);
		CustomData[m].SetNumZeroed(Transforms[m].Num() * WalkerFloats);
	}
	UE_LOG(LogTraffic, Display, TEXT("Pedestres: %d aparências animadas, %d vagas."), Components.Num(), Count);
}

bool AQuadraPedestrianRenderer::IsWalkable(const UQuadraCitySubsystem& City, FRoadEdgeId EdgeId) const
{
	const FRoadGraph& Roads = City.GetSim().GetRoads();
	if (!Roads.IsAlive(EdgeId))
	{
		return false;
	}
	const FRoadEdge& E = Roads.GetEdge(EdgeId);
	const TArray<FRoadType>& Types = City.GetSim().GetData().Roads.Types;
	// Na rodovia de fora ninguém anda a pé.
	return Types.IsValidIndex(E.Type) && Types[E.Type].bPlayerBuildable;
}

void AQuadraPedestrianRenderer::RefreshStreets(const UQuadraCitySubsystem& City, const FVector2D& Pivot)
{
	const FCitySimulation& Sim = City.GetSim();
	const FRoadGraph& Roads = Sim.GetRoads();
	const FZoneGrid& Zones = Sim.GetZones();
	const double Radius = City.GetPresentation().Visual.PedestrianRadiusM;
	TArray<FRoadEdgeId> Near;
	Roads.QueryEdges(FBox2D(Pivot - FVector2D(Radius), Pivot + FVector2D(Radius)), Near);
	Streets.Reset();
	TArray<int32> Cells;
	for (const FRoadEdgeId Id : Near)
	{
		if (!IsWalkable(City, Id))
		{
			continue;
		}
		// Rua com prédio dos lados: confere três pontos ao longo dela.
		const FRoadEdge& E = Roads.GetEdge(Id);
		bool bBusy = false;
		for (int32 k = 0; k < 3 && !bBusy; ++k)
		{
			const FVector2D P = RoadGeometry::PointAt(E.Points, E.Length * (k + 0.5) / 3.0).Point;
			Cells.Reset();
			Zones.QueryCells(FBox2D(P - FVector2D(16.0), P + FVector2D(16.0)), Cells);
			for (const int32 Cell : Cells)
			{
				if (Zones.GetCell(Cell).Building != INDEX_NONE)
				{
					bBusy = true;
					break;
				}
			}
		}
		if (bBusy)
		{
			Streets.Add(Id);
		}
	}
	StreetsPivot = Pivot;
	StreetsRoadVersion = Roads.GetVersion();
	StreetsBuildingVersion = Sim.GetBuildings().GetChanges().GetVersion();
}

bool AQuadraPedestrianRenderer::Spawn(const UQuadraCitySubsystem& City, int32 Index)
{
	if (Streets.Num() == 0)
	{
		return false;
	}
	const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
	const FRoadEdgeId Id = Streets[Random.RandHelper(Streets.Num())];
	const FRoadEdge& E = City.GetSim().GetRoads().GetEdge(Id);
	Edge[Index] = Id;
	Along[Index] = Random.FRand() * E.Length;
	Dir[Index] = Random.FRand() < 0.5f ? 1 : -1;
	Side[Index] = Random.FRand() < 0.5f ? 1 : -1;
	Speed[Index] = FMath::Lerp(Visual.PedestrianMinSpeedMs, Visual.PedestrianMaxSpeedMs, static_cast<double>(Random.FRand()));
	Phase[Index] = Random.FRand();
	bAlive[Index] = true;
	return true;
}

void AQuadraPedestrianRenderer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>();
	if (!City || !City->IsReady())
	{
		return;
	}
	const FQuadraVisualConfig& Visual = City->GetPresentation().Visual;
	if (Components.Num() == 0)
	{
		if (Visual.PedestrianCount <= 0 || Visual.PedestrianVariants <= 0)
		{
			return;
		}
		BuildMeshes(*City);
		if (Components.Num() == 0)
		{
			return;
		}
	}
	const double Start = FPlatformTime::Seconds();
	const FCitySimulation& Sim = City->GetSim();
	const FRoadGraph& Roads = Sim.GetRoads();

	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	const AQuadraCameraPawn* Camera = Controller ? Cast<AQuadraCameraPawn>(Controller->GetPawn()) : nullptr;
	const FVector2D Pivot = Camera ? Camera->GetPivotM() : FVector2D::ZeroVector;
	const bool bClose = !Camera || Camera->GetEffectiveDistanceM() < WalkerMaxCameraM;
	if (FVector2D::Distance(Pivot, StreetsPivot) > WalkerRefreshM || Roads.GetVersion() != StreetsRoadVersion
		|| Sim.GetBuildings().GetChanges().GetVersion() != StreetsBuildingVersion)
	{
		RefreshStreets(*City, Pivot);
	}

	// Quanta gente na rua: o tamanho da cidade e a curva do trânsito por hora.
	double MaxHourly = 0.0;
	for (const double H : Sim.GetData().Traffic.HourlyTrips)
	{
		MaxHourly = FMath::Max(MaxHourly, H);
	}
	const double Hour = Sim.GetClock().GetHourOfDay(Sim.GetClock().GetAlpha());
	const int32 H0 = FMath::FloorToInt32(Hour) % 24;
	const double HourFactor = MaxHourly > 0.0
		? FMath::Lerp(Sim.GetData().Traffic.HourlyTrips[H0], Sim.GetData().Traffic.HourlyTrips[(H0 + 1) % 24], Hour - FMath::Floor(Hour)) / MaxHourly : 1.0;
	const double CityFactor = FMath::Clamp(Sim.GetPopulation() / 5000.0, 0.0, 1.0);
	const int32 Target = bClose && Streets.Num() > 0 ? FMath::RoundToInt32(Edge.Num() * HourFactor * CityFactor) : 0;

	const double SimDt = DeltaSeconds * Sim.GetClock().GetMultiplier();
	// Cidade parada e a mesma gente: ninguém anda, não reenvia nada (a foto Ultra precisa da cena quieta).
	if (SimDt <= 0.0 && Target == DrawnTarget && FVector2D::Distance(Pivot, DrawnPivot) < 1.0)
	{
		LastUpdateMs = 0.0;
		return;
	}
	DrawnTarget = Target;
	DrawnPivot = Pivot;
	const double Radius = Visual.PedestrianRadiusM * 1.2;
	const bool bRelief = !Sim.GetTerrain().IsFlat();
	const TArray<FRoadType>& Types = Sim.GetData().Roads.Types;
	Active = 0;
	for (int32 i = 0; i < Edge.Num(); ++i)
	{
		FTransform& Out = Transforms[Mesh[i]][Instance[i]];
		if (i >= Target)
		{
			bAlive[i] = false;
			Out = FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
			continue;
		}
		if (!bAlive[i] || !Roads.IsAlive(Edge[i]))
		{
			if (!Spawn(*City, i))
			{
				Out = FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
				continue;
			}
		}
		const FRoadEdge* E = &Roads.GetEdge(Edge[i]);
		Along[i] += Dir[i] * Speed[i] * SimDt;
		Phase[i] = FMath::Fmod(Phase[i] + Speed[i] * SimDt / Visual.PedestrianStrideM, 1.0);
		if (Along[i] < 0.0 || Along[i] > E->Length)
		{
			// Na esquina: segue por outra rua do cruzamento; sem saída, dá meia-volta.
			const FRoadNodeId Node = Along[i] < 0.0 ? E->A : E->B;
			TArray<FRoadEdgeId> Options;
			for (const FRoadEdgeId Next : Roads.GetNode(Node).Edges)
			{
				if (!(Next == Edge[i]) && IsWalkable(*City, Next))
				{
					Options.Add(Next);
				}
			}
			if (Options.Num() == 0)
			{
				Dir[i] = -Dir[i];
				Along[i] = FMath::Clamp(Along[i], 0.0, E->Length);
			}
			else
			{
				Edge[i] = Options[Random.RandHelper(Options.Num())];
				E = &Roads.GetEdge(Edge[i]);
				const bool bFromA = E->A == Node;
				Along[i] = bFromA ? 0.0 : E->Length;
				Dir[i] = bFromA ? 1 : -1;
			}
		}
		const RoadGeometry::FPolylinePoint P = RoadGeometry::PointAt(E->Points, Along[i]);
		const double Half = Types.IsValidIndex(E->Type) ? Types[E->Type].WidthM * 0.5 : 4.0;
		// O lado da calçada é em relação a quem anda: na esquina ele continua do mesmo lado do corpo.
		const FVector2D Facing = P.Tangent * Dir[i];
		const FVector2D Normal = FVector2D(-Facing.Y, Facing.X) * Side[i];
		const FVector2D XY = P.Point + Normal * (Half + Visual.PedestrianSidewalkM);
		if (FVector2D::Distance(XY, Pivot) > Radius)
		{
			bAlive[i] = false;
			Out = FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
			continue;
		}
		double GroundM = 0.0;
		if (bRelief)
		{
			const FRoadProfile* Profile = City->GetRoadProfile(Edge[i]);
			GroundM = Profile ? Profile->DeckAt(Along[i]) : City->GroundM(XY);
		}
		Out = FTransform(FRotator(0.0, FMath::RadiansToDegrees(FMath::Atan2(Facing.Y, Facing.X)), 0.0), FVector(XY.X, XY.Y, GroundM + Visual.RoadHeightM) * QuadraUnitsPerMeter);
		float* Data = CustomData[Mesh[i]].GetData() + Instance[i] * WalkerFloats;
		Data[0] = Shirt[i].R; Data[1] = Shirt[i].G; Data[2] = Shirt[i].B;
		Data[3] = static_cast<float>(Phase[i]);
		Data[4] = Pants[i].R; Data[5] = Pants[i].G; Data[6] = Pants[i].B;
		++Active;
	}
	for (int32 m = 0; m < Components.Num(); ++m)
	{
		if (Transforms[m].Num() > 0)
		{
			Components[m]->BatchUpdateInstancesTransforms(0, Transforms[m], false, false, true);
			Components[m]->SetCustomData(0, Transforms[m].Num() - 1, CustomData[m], true);
		}
	}
	LastUpdateMs = (FPlatformTime::Seconds() - Start) * 1000.0;
}
