#include "QuadraTrafficRenderer.h"
#include "QuadraIndirectLight.h"
#include "Transit.h"
#include "QuadraAgentMeshes.h"
#include "QuadraCitySubsystem.h"
#include "QuadraConfig.h"
#include "QuadraMeshBuilder.h"
#include "QuadraSimLog.h"
#include "QuadraWorldVisuals.h"
#include "RoadProfile.h"
#include "Traffic.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	/** Por instância: cor 1 (3), fase da animação (1), cor 2 (3). O M_Animado lê nessa ordem. */
	constexpr int32 AgentFloats = 7;

	uint32 SlotHash(int32 Slot, uint32 Salt)
	{
		uint32 Hash = HashCombine(::GetTypeHash(Slot), Salt);
		Hash ^= Hash >> 15;
		Hash *= 0x2C1B3C6Du;
		Hash ^= Hash >> 12;
		return Hash;
	}
}

AQuadraTrafficRenderer::AQuadraTrafficRenderer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
}

void AQuadraTrafficRenderer::BeginPlay()
{
	Super::BeginPlay();
}

void AQuadraTrafficRenderer::BuildMeshes(const UQuadraCitySubsystem& City)
{
	const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Quadra/Materiais/M_Animado.M_Animado"));
	if (!Base)
	{
		UE_LOG(LogTraffic, Error, TEXT("Material M_Animado não existe: rode o preparar.ps1."));
	}
	const double Start = FPlatformTime::Seconds();
	for (int32 Kind = 0; Kind < Visual.VehicleKinds.Num(); ++Kind)
	{
		const FQuadraVehicleKind& K = Visual.VehicleKinds[Kind];
		const FQuadraAssetSlot* Slot = City.GetPresentation().Assets.FindVehicle(K.Id);
		UStaticMesh* Custom = QuadraAssets::LoadMesh(Slot);
		const int32 Variants = Custom ? 1 : (Slot && Slot->Variants > 0 ? Slot->Variants : K.Variants);
		for (int32 Variant = 0; Variant < Variants; ++Variant)
		{
			const uint32 Seed = HashCombine(GetTypeHash(K.Id), ::GetTypeHash(Variant));
			QuadraAgentMeshes::FAnimatedMesh Animated;
			if (Custom)
			{
				// Vaga preenchida no assets.json: a malha de lá, parada (a roda só gira na gerada).
				Animated.Mesh = Custom;
			}
			else
			{
				Animated = QuadraAgentMeshes::BuildAnimated(this, FName(*FString::Printf(TEXT("Veiculo_%s_%d"), *K.Id, Variant)),
					Visual.VehicleVatFrames, [&K, Seed](double Phase, FQuadraMeshBuilder& Out) { QuadraAgentMeshes::BuildVehicle(K.Spec, Seed, Phase, Out); });
			}
			if (!Animated.Mesh)
			{
				UE_LOG(LogTraffic, Error, TEXT("Veículo %s %d: a malha não montou."), *K.Id, Variant);
				continue;
			}
			UMaterialInstanceDynamic* Material = Base && !Custom ? UMaterialInstanceDynamic::Create(Base, this) : nullptr;
			if (Material)
			{
				Material->SetTextureParameterValue(TEXT("VAT"), Animated.Vat);
				Material->SetScalarParameterValue(TEXT("Quadros"), static_cast<float>(Animated.Frames));
			}
			UInstancedStaticMeshComponent* Instances = NewObject<UInstancedStaticMeshComponent>(this, FName(*FString::Printf(TEXT("Veiculos_%s_%d"), *K.Id, Variant)));
			Instances->SetupAttachment(RootComponent);
			Instances->SetStaticMesh(Animated.Mesh);
			Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Instances->SetNumCustomDataFloats(AgentFloats);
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
			MeshKind.Add(Kind);
			MeshWheelTurnM.Add(UE_TWO_PI * QuadraAgentMeshes::WheelRadiusM(K.Spec));
		}
	}
	Transforms.SetNum(Components.Num());
	CustomData.SetNum(Components.Num());
	BusMesh = INDEX_NONE;
	for (int32 Mesh = 0; Mesh < MeshKind.Num() && BusMesh == INDEX_NONE; ++Mesh)
	{
		BusMesh = Visual.VehicleKinds[MeshKind[Mesh]].Id == TEXT("onibus") ? Mesh : INDEX_NONE;
	}
	UE_LOG(LogTraffic, Display, TEXT("Veículos: %d malhas animadas geradas em %.1f ms."), Meshes.Num(), (FPlatformTime::Seconds() - Start) * 1000.0);
}

void AQuadraTrafficRenderer::AssignSlot(const UQuadraCitySubsystem& City, int32 Slot)
{
	const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
	// Tipo pelo peso, aparência e cores pelo sorteio da vaga: a vaga fica com o mesmo carro a partida toda.
	// Com ônibus de linha (M16), carro comum não sorteia ônibus: ônibus na rua é só o de linha.
	const bool bLines = City.GetSim().GetData().Traffic.Bus.bEnabled;
	auto Excluded = [bLines](const FQuadraVehicleKind& K) { return K.bService || (bLines && K.Id == TEXT("onibus")); };
	double Total = 0.0;
	for (const FQuadraVehicleKind& K : Visual.VehicleKinds)
	{
		Total += Excluded(K) ? 0.0 : K.Weight;
	}
	double Pick = (SlotHash(Slot, 0x6A09E667u) & 0xFFFFFF) / double(0x1000000) * Total;
	int32 Kind = 0;
	int32 LastNormal = 0;
	for (int32 k = 0; k < Visual.VehicleKinds.Num(); ++k)
	{
		LastNormal = Excluded(Visual.VehicleKinds[k]) ? LastNormal : k;
	}
	for (; Kind < LastNormal; ++Kind)
	{
		if (Excluded(Visual.VehicleKinds[Kind]))
		{
			continue;
		}
		Pick -= Visual.VehicleKinds[Kind].Weight;
		if (Pick < 0.0)
		{
			break;
		}
	}
	TArray<int32> Candidates;
	for (int32 Mesh = 0; Mesh < MeshKind.Num(); ++Mesh)
	{
		if (MeshKind[Mesh] == Kind)
		{
			Candidates.Add(Mesh);
		}
	}
	const int32 Mesh = Candidates.Num() ? Candidates[SlotHash(Slot, 0xBB67AE85u) % Candidates.Num()] : 0;
	const FQuadraVehicleKind& K = Visual.VehicleKinds[MeshKind.IsValidIndex(Mesh) ? MeshKind[Mesh] : 0];
	const TArray<FLinearColor>& Palette = K.Colors.Num() ? K.Colors : Visual.VehicleColors;
	SlotMesh[Slot] = Mesh;
	SlotColor[Slot] = Palette.Num() ? Palette[SlotHash(Slot, 0x3C6EF372u) % Palette.Num()] : FLinearColor::White;
	SlotColor2[Slot] = K.Colors2.Num() ? K.Colors2[SlotHash(Slot, 0xA54FF53Au) % K.Colors2.Num()] : FLinearColor::Gray;
	SlotPhase[Slot] = (SlotHash(Slot, 0x510E527Fu) & 0xFFFF) / 65536.0;
	SlotIndex[Slot] = Components[Mesh]->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), false);
	SlotLastXY[Slot] = FVector2D(TNumericLimits<double>::Max());
	Transforms[Mesh].SetNum(Components[Mesh]->GetInstanceCount());
	CustomData[Mesh].SetNumZeroed(Components[Mesh]->GetInstanceCount() * AgentFloats);
	// A instância de serviço (ambulância, viatura, lixo, bombeiro): sorteada entre os tipos de serviço.
	TArray<int32> ServiceMeshes;
	for (int32 m = 0; m < MeshKind.Num(); ++m)
	{
		if (Visual.VehicleKinds[MeshKind[m]].bService)
		{
			ServiceMeshes.Add(m);
		}
	}
	SlotServiceMesh[Slot] = INDEX_NONE;
	if (ServiceMeshes.Num() > 0)
	{
		const int32 ServiceMesh = ServiceMeshes[SlotHash(Slot, 0x1F83D9ABu) % ServiceMeshes.Num()];
		SlotServiceMesh[Slot] = ServiceMesh;
		SlotServiceIndex[Slot] = Components[ServiceMesh]->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), false);
		Transforms[ServiceMesh].SetNum(Components[ServiceMesh]->GetInstanceCount());
		CustomData[ServiceMesh].SetNumZeroed(Components[ServiceMesh]->GetInstanceCount() * AgentFloats);
	}
	SlotBusIndex[Slot] = INDEX_NONE;
	if (bLines && Components.IsValidIndex(BusMesh))
	{
		SlotBusIndex[Slot] = Components[BusMesh]->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), false);
		Transforms[BusMesh].SetNum(Components[BusMesh]->GetInstanceCount());
		CustomData[BusMesh].SetNumZeroed(Components[BusMesh]->GetInstanceCount() * AgentFloats);
	}
}

TArray<int32> AQuadraTrafficRenderer::CountByKind() const
{
	TArray<int32> Counts;
	for (const int32 Mesh : SlotMesh)
	{
		if (MeshKind.IsValidIndex(Mesh))
		{
			const int32 Kind = MeshKind[Mesh];
			if (Counts.Num() <= Kind)
			{
				Counts.SetNumZeroed(Kind + 1);
			}
			++Counts[Kind];
		}
	}
	return Counts;
}

TArray<AQuadraTrafficRenderer::FCarMesh> AQuadraTrafficRenderer::GetCarMeshes(const FQuadraVisualConfig& Visual) const
{
	TArray<FCarMesh> Cars;
	for (int32 Mesh = 0; Mesh < MeshKind.Num(); ++Mesh)
	{
		const FQuadraVehicleKind* Kind = Visual.VehicleKinds.IsValidIndex(MeshKind[Mesh]) ? &Visual.VehicleKinds[MeshKind[Mesh]] : nullptr;
		if (Kind && !Kind->bService && Kind->Spec.Shape == QuadraAgentMeshes::EVehicleShape::Car && Meshes[Mesh])
		{
			Cars.Add({ Meshes[Mesh], Materials[Mesh] ? static_cast<UMaterialInterface*>(Materials[Mesh]) : Meshes[Mesh]->GetMaterial(0), Kind->Colors2.Num() ? Kind->Colors2[0] : FLinearColor(0.03f, 0.03f, 0.04f) });
		}
	}
	return Cars;
}

void AQuadraTrafficRenderer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>();
	if (!City || !City->IsReady())
	{
		return;
	}
	if (Components.Num() == 0)
	{
		BuildMeshes(*City);
		if (Components.Num() == 0)
		{
			return;
		}
	}
	const double Start = FPlatformTime::Seconds();
	const FCitySimulation& Sim = City->GetSim();
	const FTrafficSystem& Traffic = Sim.GetTraffic();
	const FQuadraVisualConfig& Visual = City->GetPresentation().Visual;
	const int32 Slots = Traffic.GetSlotCount();

	// Vaga nova ganha tipo, malha, instância e cor uma vez só.
	for (int32 Slot = SlotMesh.Num(); Slot < Slots; ++Slot)
	{
		SlotMesh.Add(0);
		SlotIndex.Add(0);
		SlotServiceMesh.Add(INDEX_NONE);
		SlotServiceIndex.Add(0);
		SlotBusIndex.Add(INDEX_NONE);
		SlotColor.Add(FLinearColor::White);
		SlotColor2.Add(FLinearColor::White);
		SlotPhase.Add(0.0);
		SlotLastXY.Add(FVector2D::ZeroVector);
		AssignSlot(*City, Slot);
	}

	const double Alpha = Sim.GetClock().GetAlpha();
	// Cidade parada e nada novo: não reenvia as instâncias (o path tracer da foto Ultra zera a soma a cada envio).
	const bool bNewSlots = SlotMesh.Num() != DrawnSlots;
	if (!bNewSlots && Sim.GetClock().GetStepIndex() == DrawnStep && Alpha == DrawnAlpha)
	{
		return;
	}
	DrawnSlots = SlotMesh.Num();
	DrawnStep = Sim.GetClock().GetStepIndex();
	DrawnAlpha = Alpha;
	const double Lift = Visual.RoadHeightM;
	const FRoadGraph& Roads = Sim.GetRoads();
	const bool bRelief = !Sim.GetTerrain().IsFlat();
	VisibleVehicles = 0;
	for (int32 Slot = 0; Slot < SlotMesh.Num(); ++Slot)
	{
		// Das instâncias da vaga (carro, serviço e, desde o M16, ônibus de linha), uma aparece e as outras ficam escondidas (escala zero).
		const bool bBus = Traffic.IsAlive(Slot) && Traffic.GetTagOf(Slot) != INDEX_NONE && SlotBusIndex[Slot] != INDEX_NONE;
		const bool bService = !bBus && Traffic.IsAlive(Slot) && Traffic.GetView(Slot).Class == EVehicleClass::Service && SlotServiceMesh[Slot] != INDEX_NONE;
		auto Hide = [this](int32 HideMesh, int32 HideIndex)
		{
			if (Transforms.IsValidIndex(HideMesh) && Transforms[HideMesh].IsValidIndex(HideIndex))
			{
				Transforms[HideMesh][HideIndex] = FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
			}
		};
		if (!bBus)
		{
			Hide(BusMesh, SlotBusIndex[Slot]);
		}
		if (bBus || bService)
		{
			Hide(SlotMesh[Slot], SlotIndex[Slot]);
		}
		if (!bService)
		{
			Hide(SlotServiceMesh[Slot], SlotServiceIndex[Slot]);
		}
		const int32 Mesh = bBus ? BusMesh : bService ? SlotServiceMesh[Slot] : SlotMesh[Slot];
		const int32 Index = bBus ? SlotBusIndex[Slot] : bService ? SlotServiceIndex[Slot] : SlotIndex[Slot];
		if (!Transforms.IsValidIndex(Mesh) || !Transforms[Mesh].IsValidIndex(Index))
		{
			continue;
		}
		float* Data = CustomData[Mesh].GetData() + Index * AgentFloats;
		if (!Traffic.IsAlive(Slot))
		{
			Transforms[Mesh][Index] = FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
			SlotLastXY[Slot] = FVector2D(TNumericLimits<double>::Max());
			continue;
		}
		const FTrafficSystem::FVehicleView View = Traffic.GetView(Slot);
		const FVector2D XY = FMath::Lerp(View.PrevXY, View.XY, Alpha);
		const float Yaw = View.PrevYawDeg + FMath::FindDeltaAngleDegrees(View.PrevYawDeg, View.YawDeg) * static_cast<float>(Alpha);
		// A roda gira o quanto o carro andou na tela desde o quadro anterior (parado no congestionamento, para).
		const double Moved = SlotLastXY[Slot].X == TNumericLimits<double>::Max() ? 0.0 : FVector2D::Distance(XY, SlotLastXY[Slot]);
		if (Moved < 20.0)
		{
			SlotPhase[Slot] = FMath::Fmod(SlotPhase[Slot] + Moved / MeshWheelTurnM[Mesh], 1.0);
		}
		SlotLastXY[Slot] = XY;
		double DeckM = 0.0;
		if (bRelief)
		{
			const FDirectedEdge Edge = Traffic.GetEdgeOf(Slot);
			const FRoadProfile* Profile = Roads.IsAlive(Edge.Edge) ? City->GetRoadProfile(Edge.Edge) : nullptr;
			DeckM = Profile ? Profile->DeckAt(Traffic.GetDrawnAlongA(Roads, Sim.GetData(), Slot)) : City->GroundM(XY);
		}
		Transforms[Mesh][Index] = FTransform(FRotator(0.0, Yaw, 0.0), FVector(XY.X, XY.Y, DeckM + Lift) * QuadraUnitsPerMeter);
		// Serviço: a pintura do próprio tipo (branca e vermelha na ambulância, verde no lixo...).
		const FQuadraVehicleKind* ServiceKind = bService && MeshKind.IsValidIndex(Mesh) ? &Visual.VehicleKinds[MeshKind[Mesh]] : nullptr;
		FLinearColor C1 = ServiceKind && ServiceKind->Colors.Num() ? ServiceKind->Colors[0] : SlotColor[Slot];
		FLinearColor C2 = ServiceKind && ServiceKind->Colors2.Num() ? ServiceKind->Colors2[0] : SlotColor2[Slot];
		if (bBus && Visual.BusLineColors.Num() > 0)
		{
			// Ônibus de linha: a cor da linha, com o teto claro.
			const int32 LineColor = Sim.GetTransit().ColorOfBus(Traffic.GetTagOf(Slot));
			C1 = Visual.BusLineColors[FMath::Max(0, LineColor) % Visual.BusLineColors.Num()];
			C2 = FLinearColor(0.92f, 0.92f, 0.9f);
		}
		Data[0] = C1.R; Data[1] = C1.G; Data[2] = C1.B;
		Data[3] = static_cast<float>(SlotPhase[Slot]);
		Data[4] = C2.R; Data[5] = C2.G; Data[6] = C2.B;
		++VisibleVehicles;
	}
	// Ônibus parados no ponto (M16): o trânsito não os tem, o transporte diz onde estão.
	if (Components.IsValidIndex(BusMesh) && Sim.GetData().Traffic.Bus.bEnabled)
	{
		TArray<FTransitSystem::FParkedBus> Parked;
		Sim.GetTransit().GetParkedBuses(Roads, Sim.GetData(), Parked);
		while (ParkedIndex.Num() < Parked.Num())
		{
			ParkedIndex.Add(Components[BusMesh]->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), false));
			Transforms[BusMesh].SetNum(Components[BusMesh]->GetInstanceCount());
			CustomData[BusMesh].SetNumZeroed(Components[BusMesh]->GetInstanceCount() * AgentFloats);
		}
		for (int32 i = 0; i < ParkedIndex.Num(); ++i)
		{
			const int32 Index = ParkedIndex[i];
			if (i >= Parked.Num())
			{
				Transforms[BusMesh][Index] = FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
				continue;
			}
			const FTransitSystem::FParkedBus& P = Parked[i];
			const double DeckM = bRelief ? City->GroundM(P.XY) : 0.0;
			Transforms[BusMesh][Index] = FTransform(FRotator(0.0, P.YawDeg, 0.0), FVector(P.XY.X, P.XY.Y, DeckM + Lift) * QuadraUnitsPerMeter);
			const FLinearColor C1 = Visual.BusLineColors.Num() ? Visual.BusLineColors[FMath::Max(0, P.Color) % Visual.BusLineColors.Num()] : FLinearColor::White;
			float* Data = CustomData[BusMesh].GetData() + Index * AgentFloats;
			Data[0] = C1.R; Data[1] = C1.G; Data[2] = C1.B;
			Data[3] = 0.f;
			Data[4] = 0.92f; Data[5] = 0.92f; Data[6] = 0.9f;
			++VisibleVehicles;
		}
	}
	for (int32 Mesh = 0; Mesh < Components.Num(); ++Mesh)
	{
		if (Transforms[Mesh].Num() > 0)
		{
			Components[Mesh]->BatchUpdateInstancesTransforms(0, Transforms[Mesh], false, false, true);
			Components[Mesh]->SetCustomData(0, Transforms[Mesh].Num() - 1, CustomData[Mesh], true);
		}
	}
	LastUpdateMs = (FPlatformTime::Seconds() - Start) * 1000.0;
}
