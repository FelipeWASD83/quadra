#include "QuadraAudio.h"
#include "QuadraCameraPawn.h"
#include "QuadraPlayerController.h"
#include "QuadraSimLog.h"
#include "QuadraWorldVisuals.h"
#include "Components/AudioComponent.h"
#include "EngineUtils.h"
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

	USoundWave* LoadWave(const FString& Folder, const FString& Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/Quadra/%s/%s.%s"), *Folder, *Name, *Name);
		return LoadObject<USoundWave>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	UAudioComponent* MakeLoop(AActor* Owner, const TCHAR* Name)
	{
		UAudioComponent* Component = NewObject<UAudioComponent>(Owner, Name);
		Component->bAutoActivate = false;
		Component->bAllowSpatialization = false;
		Component->bIsUISound = false;
		Component->SetupAttachment(Owner->GetRootComponent());
		Component->RegisterComponent();
		return Component;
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
	Random.Initialize(0x7A0D);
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
	UQuadraCitySubsystem* CitySubsystem = City();
	const FQuadraAudioConfig* Audio = CitySubsystem ? &CitySubsystem->GetPresentation().Audio : nullptr;
	if (Audio)
	{
		// As camadas começam caladas e tocam o tempo todo; o mixer só mexe no volume.
		AmbienceLayers.SetNum(QuadraAmbienceCount);
		for (int32 i = 0; i < QuadraAmbienceCount; ++i)
		{
			USoundWave* Wave = LoadWave(TEXT("Sons"), Audio->LayerSound[i]);
			bLoaded &= Wave != nullptr;
			UAudioComponent* Layer = i == 0 ? Ambience.Get() : MakeLoop(this, *FString::Printf(TEXT("Camada_%s"), FQuadraAudioConfig::LayerId(static_cast<EQuadraAmbience>(i))));
			AmbienceLayers[i] = Layer;
			if (Wave)
			{
				Layer->SetSound(Wave);
				Layer->SetVolumeMultiplier(0.001f);
				Layer->Play();
			}
		}
		Thunder = LoadWave(TEXT("Sons"), Audio->ThunderSound);
		for (const FString& Id : Audio->Tracks)
		{
			// Vaga do assets.json com som: ele entra no lugar da faixa gerada.
			const FQuadraAssetSlot* Slot = CitySubsystem->GetPresentation().Assets.FindMusic(Id);
			USoundWave* Replacement = Slot && !Slot->Sound.IsEmpty() ? LoadObject<USoundWave>(nullptr, *Slot->Sound) : nullptr;
			if (USoundWave* Wave = Replacement ? Replacement : LoadWave(TEXT("Musica"), Id))
			{
				Tracks.Add(Id, Wave);
			}
			else
			{
				bLoaded = false;
			}
		}
		MusicA = MakeLoop(this, TEXT("MusicaA"));
		MusicB = MakeLoop(this, TEXT("MusicaB"));
	}
	if (!bLoaded)
	{
		UE_LOG(LogCity, Warning, TEXT("Sons ou músicas não encontrados em /Game/Quadra: rode o preparar.ps1. O jogo segue com o que tiver."));
	}
	if (CitySubsystem)
	{
		CitySubsystem->RegisterAudio(this);
		SettingsHandle = CitySubsystem->OnSettingsChanged.AddUObject(this, &AQuadraAudio::ApplyVolumes);
	}
	ApplyVolumes();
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
	if (!CitySubsystem)
	{
		return;
	}
	const FQuadraUserSettings& Settings = CitySubsystem->GetUserSettings();
	const FQuadraAudioConfig& Audio = CitySubsystem->GetPresentation().Audio;
	for (int32 i = 0; i < AmbienceLayers.Num(); ++i)
	{
		if (AmbienceLayers[i])
		{
			AmbienceLayers[i]->SetVolumeMultiplier(FMath::Max(0.001f, LayerLevel[i] * Audio.LayerGain[i] * Settings.Effective(EQuadraVolume::Ambience)));
		}
	}
	const float Music = FMath::Max(0.001f, Settings.Effective(EQuadraVolume::Music));
	for (UAudioComponent* Component : { MusicA.Get(), MusicB.Get() })
	{
		if (Component)
		{
			Component->SetVolumeMultiplier(Music);
		}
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

void AQuadraAudio::UpdateLayers(const UQuadraCitySubsystem& CitySubsystem, float DeltaSeconds)
{
	const FCitySimulation& Sim = CitySubsystem.GetSim();
	const FQuadraAudioConfig& Audio = CitySubsystem.GetPresentation().Audio;
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	const AQuadraCameraPawn* Camera = Controller ? Cast<AQuadraCameraPawn>(Controller->GetPawn()) : nullptr;
	const FVector2D Pivot = Camera ? Camera->GetPivotM() : FVector2D::ZeroVector;
	const double Distance = Camera ? Camera->GetEffectiveDistanceM() : Audio.FarM;
	// 1 com a câmera na rua, 0 lá no alto.
	const double Near = 1.0 - FMath::SmoothStep(Audio.NearM, Audio.FarM, Distance);

	// O que tem em volta da câmera: casa e comércio fazem cidade, indústria faz fábrica, nada faz campo.
	int32 Urban = 0, Industrial = 0;
	const double RadiusSq = FMath::Square(Audio.ZoneRadiusM + Distance * 0.3);
	const int32 IndustryRole = static_cast<int32>(EZoneRole::Industry);
	Sim.GetBuildings().ForEach([&](int32, const FBuilding& B)
	{
		if (FVector2D::DistSquared(B.Center, Pivot) > RadiusSq || B.bAbandoned)
		{
			return;
		}
		const bool bIndustry = !B.IsPublic() && Sim.GetData().Zones.Types.IsValidIndex(B.Zone) && static_cast<int32>(Sim.GetData().Zones.Types[B.Zone].Role) == IndustryRole;
		(bIndustry ? Industrial : Urban)++;
	});
	const double CityAmount = FMath::Clamp(Urban / Audio.FullCityBuildings, 0.0, 1.0);
	const double IndustryAmount = FMath::Clamp(Industrial / Audio.FullIndustryBuildings, 0.0, 1.0);
	const double Wild = 1.0 - FMath::Max(CityAmount, IndustryAmount);

	double Night = 0.0;
	int32 Lightning = 0;
	for (TActorIterator<AQuadraWorldVisuals> It(GetWorld()); It; ++It)
	{
		Night = It->GetNight();
		Lightning = It->GetLightningCount();
	}
	const FWeatherMix Weather = Sim.GetWeatherMix();
	const double Dry = 1.0 - Weather.Rain;

	double Target[QuadraAmbienceCount];
	Target[static_cast<int32>(EQuadraAmbience::City)] = CityAmount * (0.35 + 0.65 * Near) * (1.0 - 0.45 * Night) * (1.0 - 0.4 * Weather.Rain);
	Target[static_cast<int32>(EQuadraAmbience::Industry)] = IndustryAmount * (0.3 + 0.7 * Near) * (1.0 - 0.3 * Night);
	Target[static_cast<int32>(EQuadraAmbience::Nature)] = (Wild * 0.8 + 0.2 * (1.0 - Near)) * (1.0 - Night) * Dry * (1.0 - Weather.Snow);
	Target[static_cast<int32>(EQuadraAmbience::Night)] = Night * (0.3 + 0.7 * Wild) * Dry * (1.0 - Weather.Snow);
	Target[static_cast<int32>(EQuadraAmbience::Rain)] = Weather.Rain;
	Target[static_cast<int32>(EQuadraAmbience::Wind)] = FMath::Max3(Weather.Snow * 0.8, (1.0 - Near) * 0.3, Weather.Lightning > 0.0 ? 0.6 : 0.0);
	const float Step = DeltaSeconds / FMath::Max(0.01f, static_cast<float>(Audio.LayerFadeS));
	for (int32 i = 0; i < QuadraAmbienceCount; ++i)
	{
		LayerLevel[i] = FMath::FInterpConstantTo(LayerLevel[i], static_cast<float>(FMath::Clamp(Target[i], 0.0, 1.0)), 1.f, Step);
	}

	// Trovão: chega um pouco depois do clarão, como de verdade.
	if (Lightning > LastLightning)
	{
		for (int32 k = LastLightning; k < Lightning; ++k)
		{
			ThunderAt.Add(Clock + Random.FRandRange(static_cast<float>(Audio.ThunderMinDelayS), static_cast<float>(Audio.ThunderMaxDelayS)));
		}
	}
	LastLightning = Lightning;
	for (int32 k = ThunderAt.Num() - 1; k >= 0; --k)
	{
		if (Clock >= ThunderAt[k])
		{
			ThunderAt.RemoveAtSwap(k);
			++ThunderCount;
			const float Volume = CitySubsystem.GetUserSettings().Effective(EQuadraVolume::Effects);
			if (Thunder && Volume > 0.f)
			{
				UGameplayStatics::PlaySound2D(this, Thunder, Volume * Random.FRandRange(0.6f, 1.f));
			}
		}
	}
	ApplyVolumes();
}

FString AQuadraAudio::ChoosePlaylist(const UQuadraCitySubsystem& CitySubsystem) const
{
	const FWeatherMix Weather = CitySubsystem.GetSim().GetWeatherMix();
	double Night = 0.0;
	for (TActorIterator<AQuadraWorldVisuals> It(GetWorld()); It; ++It)
	{
		Night = It->GetNight();
	}
	if (Weather.Lightning > 0.5) { return TEXT("tempestade"); }
	if (Weather.Snow > 0.5) { return TEXT("neve"); }
	if (Weather.Rain > 0.4) { return TEXT("chuva"); }
	return Night > 0.5 ? TEXT("noite") : TEXT("dia");
}

void AQuadraAudio::StartTrack(const UQuadraCitySubsystem& CitySubsystem, const FString& Id)
{
	const FQuadraAudioConfig& Audio = CitySubsystem.GetPresentation().Audio;
	const TObjectPtr<USoundWave>* Wave = Tracks.Find(Id);
	UAudioComponent* Old = bMusicOnA ? MusicA.Get() : MusicB.Get();
	UAudioComponent* New = bMusicOnA ? MusicB.Get() : MusicA.Get();
	if (Old && Old->IsPlaying())
	{
		Old->FadeOut(static_cast<float>(Audio.CrossfadeS), 0.f);
	}
	Track = Id;
	TrackStarted = Clock;
	// A faixa é um laço (a cauda volta para o começo): toca Repeats voltas e sai em fade.
	const double Length = Wave ? (*Wave)->Duration : 60.0;
	TrackEnds = Clock + Length * Audio.Repeats;
	NextTrackAt = 0.0;
	bMusicOnA = !bMusicOnA;
	if (New && Wave)
	{
		New->SetSound(*Wave);
		New->FadeIn(static_cast<float>(Audio.CrossfadeS), FMath::Max(0.001f, CitySubsystem.GetUserSettings().Effective(EQuadraVolume::Music)));
	}
}

void AQuadraAudio::UpdateMusic(const UQuadraCitySubsystem& CitySubsystem, float DeltaSeconds)
{
	const FQuadraAudioConfig& Audio = CitySubsystem.GetPresentation().Audio;
	const FString Wanted = ChoosePlaylist(CitySubsystem);
	const TArray<FString>* List = Audio.Playlists.Find(Wanted);
	if (!List || List->Num() == 0)
	{
		return;
	}
	if (Wanted != Playlist)
	{
		// Mudou o momento (anoiteceu, começou a chover): cruza já para a playlist nova.
		Playlist = Wanted;
		TrackInPlaylist = 0;
		StartTrack(CitySubsystem, (*List)[0]);
		return;
	}
	if (NextTrackAt == 0.0 && Clock >= TrackEnds - Audio.CrossfadeS)
	{
		UAudioComponent* Current = bMusicOnA ? MusicA.Get() : MusicB.Get();
		if (Current && Current->IsPlaying())
		{
			Current->FadeOut(static_cast<float>(Audio.CrossfadeS), 0.f);
		}
		NextTrackAt = Clock + Audio.CrossfadeS + Audio.PauseS;
	}
	if (NextTrackAt > 0.0 && Clock >= NextTrackAt)
	{
		TrackInPlaylist = (TrackInPlaylist + 1) % List->Num();
		StartTrack(CitySubsystem, (*List)[TrackInPlaylist]);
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
	Clock += DeltaSeconds;
	UpdateLayers(*CitySubsystem, DeltaSeconds);
	UpdateMusic(*CitySubsystem, DeltaSeconds);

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
