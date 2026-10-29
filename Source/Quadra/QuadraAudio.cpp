#include "QuadraAudio.h"
#include "QuadraPlayerController.h"
#include "QuadraSimLog.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

namespace
{
	const TCHAR* SoundAsset(EQuadraSound Sound)
	{
		static const TCHAR* Paths[static_cast<int32>(EQuadraSound::Count)] = {
			TEXT("/Game/Quadra/Sons/S_Clique.S_Clique"),
			TEXT("/Game/Quadra/Sons/S_Construir.S_Construir"),
			TEXT("/Game/Quadra/Sons/S_Demolir.S_Demolir"),
			TEXT("/Game/Quadra/Sons/S_Recusado.S_Recusado"),
			TEXT("/Game/Quadra/Sons/S_Marco.S_Marco"),
		};
		return Paths[static_cast<int32>(Sound)];
	}

	EQuadraVolume SoundGroup(EQuadraSound Sound)
	{
		return Sound == EQuadraSound::Click || Sound == EQuadraSound::Refused ? EQuadraVolume::Interface : EQuadraVolume::Effects;
	}
}

AQuadraAudio::AQuadraAudio()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	Ambience = CreateDefaultSubobject<UAudioComponent>(TEXT("Ambiente"));
	Ambience->bAutoActivate = false;
	Ambience->bAllowSpatialization = false;
	Ambience->bIsUISound = false;
	RootComponent = Ambience;
}

void AQuadraAudio::BeginPlay()
{
	Super::BeginPlay();
	Sounds.SetNum(static_cast<int32>(EQuadraSound::Count));
	bLoaded = true;
	for (int32 i = 0; i < Sounds.Num(); ++i)
	{
		Sounds[i] = LoadObject<USoundWave>(nullptr, SoundAsset(static_cast<EQuadraSound>(i)), nullptr, LOAD_NoWarn | LOAD_Quiet);
		bLoaded &= Sounds[i] != nullptr;
	}
	USoundWave* AmbienceWave = LoadObject<USoundWave>(nullptr, TEXT("/Game/Quadra/Sons/S_Ambiente.S_Ambiente"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	bLoaded &= AmbienceWave != nullptr;
	if (!bLoaded)
	{
		UE_LOG(LogCity, Warning, TEXT("Sons não encontrados em /Game/Quadra/Sons: rode o preparar.ps1. O jogo segue sem som."));
	}
	if (UQuadraCitySubsystem* CitySubsystem = City())
	{
		CitySubsystem->RegisterAudio(this);
		SettingsHandle = CitySubsystem->OnSettingsChanged.AddUObject(this, &AQuadraAudio::ApplyVolumes);
	}
	if (AmbienceWave)
	{
		Ambience->SetSound(AmbienceWave);
		ApplyVolumes();
		Ambience->Play();
	}
}

void AQuadraAudio::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UQuadraCitySubsystem* CitySubsystem = City())
	{
		CitySubsystem->OnSettingsChanged.Remove(SettingsHandle);
	}
	Super::EndPlay(Reason);
}

UQuadraCitySubsystem* AQuadraAudio::City() const
{
	return GetWorld() ? GetWorld()->GetSubsystem<UQuadraCitySubsystem>() : nullptr;
}

void AQuadraAudio::ApplyVolumes()
{
	const UQuadraCitySubsystem* CitySubsystem = City();
	if (CitySubsystem && Ambience)
	{
		Ambience->SetVolumeMultiplier(FMath::Max(0.001f, CitySubsystem->GetUserSettings().Effective(EQuadraVolume::Ambience)));
	}
}

void AQuadraAudio::Play(EQuadraSound Sound)
{
	++PlayCounts[static_cast<int32>(Sound)];
	const UQuadraCitySubsystem* CitySubsystem = City();
	USoundWave* Wave = Sounds.IsValidIndex(static_cast<int32>(Sound)) ? Sounds[static_cast<int32>(Sound)].Get() : nullptr;
	if (!Wave || !CitySubsystem)
	{
		return;
	}
	const float Volume = CitySubsystem->GetUserSettings().Effective(SoundGroup(Sound));
	if (Volume > 0.f)
	{
		UGameplayStatics::PlaySound2D(this, Wave, Volume);
	}
}

void AQuadraAudio::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UQuadraCitySubsystem* CitySubsystem = City();
	if (!CitySubsystem || !CitySubsystem->IsReady())
	{
		return;
	}
	const FCitySimulation& Sim = CitySubsystem->GetSim();
	const int32 Milestone = Sim.GetProgression().GetReached();
	// Partida carregada ou nova: o contador anda para trás e nada deve tocar.
	if (!bPrimed || Sim.GetAppliedCount() < LastApplied || Sim.GetRejectedCount() < LastRejected || Milestone < LastMilestone)
	{
		bPrimed = true;
		LastApplied = Sim.GetAppliedCount();
		LastRejected = Sim.GetRejectedCount();
		LastMilestone = Milestone;
		return;
	}
	if (Sim.GetRejectedCount() > LastRejected)
	{
		Play(EQuadraSound::Refused);
	}
	if (Sim.GetAppliedCount() > LastApplied)
	{
		const AQuadraPlayerController* Controller = Cast<AQuadraPlayerController>(GetWorld()->GetFirstPlayerController());
		const bool bDemolish = Controller && Controller->GetActiveTool() == EQuadraTool::Demolish;
		Play(bDemolish ? EQuadraSound::Demolish : EQuadraSound::Build);
	}
	if (Milestone > LastMilestone)
	{
		Play(EQuadraSound::Milestone);
	}
	LastApplied = Sim.GetAppliedCount();
	LastRejected = Sim.GetRejectedCount();
	LastMilestone = Milestone;
}
