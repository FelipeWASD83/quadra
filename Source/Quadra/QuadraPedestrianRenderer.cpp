#include "QuadraPedestrianRenderer.h"
#include "QuadraIndirectLight.h"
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
}

AQuadraPedestrianRenderer::AQuadraPedestrianRenderer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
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
		QuadraIndirectLight::LeaveOut(Instances);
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
	// Estoque fixo de instâncias, dividido pelas aparências; cada quadro usa as primeiras de cada uma.
	const int32 Count = Visual.PedestrianCount;
	Transforms.SetNum(Components.Num());
	CustomData.SetNum(Components.Num());
	for (int32 m = 0; m < Components.Num(); ++m)
	{
		const int32 PerMesh = Count / Components.Num() + (m < Count % Components.Num() ? 1 : 0);
		Transforms[m].Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), PerMesh);
		Components[m]->AddInstances(Transforms[m], false, false, false);
		CustomData[m].SetNumZeroed(Transforms[m].Num() * WalkerFloats);
	}
	UE_LOG(LogTraffic, Display, TEXT("Pedestres: %d aparências animadas, %d vagas."), Components.Num(), Count);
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
	const FPedestrianSystem& Walkers = Sim.GetPedestrians();
	const FRoadGraph& Roads = Sim.GetRoads();
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	const AQuadraCameraPawn* Camera = Controller ? Cast<AQuadraCameraPawn>(Controller->GetPawn()) : nullptr;
	const FVector2D Pivot = Camera ? Camera->GetPivotM() : FVector2D::ZeroVector;
	const bool bClose = !Camera || Camera->GetEffectiveDistanceM() < WalkerMaxCameraM;
	const double Alpha = Sim.GetClock().GetAlpha();
	// Cidade parada e a câmera no lugar: ninguém anda, não reenvia nada (a foto Ultra precisa da cena quieta).
	if (Sim.GetClock().GetStepIndex() == DrawnStep && Alpha == DrawnAlpha && FVector2D::Distance(Pivot, DrawnPivot) < 1.0)
	{
		LastUpdateMs = 0.0;
		return;
	}
	DrawnStep = Sim.GetClock().GetStepIndex();
	DrawnAlpha = Alpha;
	DrawnPivot = Pivot;
	const double Radius = Visual.PedestrianRadiusM * 1.2;
	const bool bRelief = !Sim.GetTerrain().IsFlat();
	TArray<int32> Used;
	Used.SetNumZeroed(Components.Num());
	Active = 0;
	for (int32 Slot = 0; bClose && Slot < Walkers.GetSlotCount(); ++Slot)
	{
		if (!Walkers.IsAlive(Slot))
		{
			continue;
		}
		const FPedestrianSystem::FView View = Walkers.GetView(Slot);
		const FVector2D XY = FMath::Lerp(View.PrevXY, View.XY, Alpha);
		if (FVector2D::Distance(XY, Pivot) > Radius)
		{
			continue;
		}
		double GroundM = 0.0;
		if (bRelief && Roads.IsAlive(View.Edge))
		{
			const FRoadProfile* Profile = City->GetRoadProfile(View.Edge);
			GroundM = Profile ? Profile->DeckAt(RoadGeometry::Closest(Roads.GetEdge(View.Edge).Points, XY).Along) : City->GroundM(XY);
		}
		const FVector2D Forward(FMath::Cos(FMath::DegreesToRadians(View.YawDeg)), FMath::Sin(FMath::DegreesToRadians(View.YawDeg)));
		const FVector2D Right(-Forward.Y, Forward.X);
		const int32 People = FMath::Clamp(View.Group, 1, 4);
		for (int32 k = 0; k < People; ++k)
		{
			const uint32 Who = HashCombine(::GetTypeHash(Slot), ::GetTypeHash(k));
			const int32 M = static_cast<int32>(Who % static_cast<uint32>(Components.Num()));
			if (!Transforms[M].IsValidIndex(Used[M]))
			{
				continue;
			}
			const int32 Index = Used[M]++;
			// Em dupla, uma atrás da outra: a calçada é estreita.
			const FVector2D At = XY + Right * ((k % 2) * 0.6 - 0.3) - Forward * ((k / 2) * 0.9);
			Transforms[M][Index] = FTransform(FRotator(0.0, View.YawDeg, 0.0), FVector(At.X, At.Y, GroundM + Visual.RoadHeightM) * QuadraUnitsPerMeter);
			const FLinearColor Shirt = Visual.ShirtColors.Num() ? Visual.ShirtColors[(Who >> 3) % Visual.ShirtColors.Num()] : FLinearColor::White;
			const FLinearColor Pants = Visual.PantsColors.Num() ? Visual.PantsColors[(Who >> 11) % Visual.PantsColors.Num()] : FLinearColor::Gray;
			float* Data = CustomData[M].GetData() + Index * WalkerFloats;
			Data[0] = Shirt.R; Data[1] = Shirt.G; Data[2] = Shirt.B;
			Data[3] = static_cast<float>(FMath::Fmod(View.Walked / Visual.PedestrianStrideM + k * 0.27, 1.0));
			Data[4] = Pants.R; Data[5] = Pants.G; Data[6] = Pants.B;
			++Active;
		}
	}
	for (int32 m = 0; m < Components.Num(); ++m)
	{
		// O resto do estoque some (escala zero).
		for (int32 i = Used[m]; i < Transforms[m].Num(); ++i)
		{
			Transforms[m][i] = FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
		}
		if (Transforms[m].Num() > 0)
		{
			Components[m]->BatchUpdateInstancesTransforms(0, Transforms[m], false, false, true);
			Components[m]->SetCustomData(0, Transforms[m].Num() - 1, CustomData[m], true);
		}
	}
	LastUpdateMs = (FPlatformTime::Seconds() - Start) * 1000.0;
}
