#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuadraCitySubsystem.h"
#include "QuadraAudio.generated.h"

class UAudioComponent;
class USoundWave;

/**
 * Sons do jogo. Não muda nada na simulação, só olha para ela.
 * - Tiros únicos: comando aceito ou recusado, marco novo, trovão da tempestade.
 * - Ambiente em camadas (M11): cidade, indústria, natureza, noite, chuva e
 *   vento, cada uma num laço, com o volume vindo do zoom da câmera, das zonas
 *   em volta dela, da hora e do clima (Data/audio.json).
 * - Música (M11): faixas geradas (gerar_musica.py), em playlists por momento
 *   (dia, noite, chuva, neve, tempestade); cada faixa repete algumas vezes, e a
 *   troca de faixa ou de momento é por fade cruzado (Data/musica.json).
 * Os sons vêm do preparar.ps1; sem eles o jogo roda calado e avisa uma vez no log.
 */
UCLASS()
class QUADRA_API AQuadraAudio : public AActor
{
	GENERATED_BODY()

public:
	AQuadraAudio();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	void Play(EQuadraSound Sound);
	/** Quantas vezes cada som tocou (o roteiro de teste confere). */
	int32 GetPlayCount(EQuadraSound Sound) const { return PlayCounts[static_cast<int32>(Sound)]; }
	bool HasSounds() const { return bLoaded; }

	/** Para o roteiro e o F3: volume de cada camada agora (0 a 1, antes do volume do jogador), a playlist e a faixa. */
	float GetLayerLevel(EQuadraAmbience Layer) const { return LayerLevel[static_cast<int32>(Layer)]; }
	const FString& GetPlaylist() const { return Playlist; }
	const FString& GetTrack() const { return Track; }
	int32 GetThunderCount() const { return ThunderCount; }
	/** Trovões já marcados para depois do clarão (o atraso é sorteado). */
	int32 GetPendingThunders() const { return ThunderAt.Num(); }

private:
	void ApplyVolumes();
	UQuadraCitySubsystem* City() const;
	void UpdateLayers(const UQuadraCitySubsystem& City, float DeltaSeconds);
	void UpdateMusic(const UQuadraCitySubsystem& City, float DeltaSeconds);
	void StartTrack(const UQuadraCitySubsystem& City, const FString& Id);
	FString ChoosePlaylist(const UQuadraCitySubsystem& City) const;

	UPROPERTY()
	TObjectPtr<UAudioComponent> Ambience;

	UPROPERTY()
	TArray<TObjectPtr<USoundWave>> Sounds;

	/** Uma por camada (a da cidade é o Ambience). */
	UPROPERTY()
	TArray<TObjectPtr<UAudioComponent>> AmbienceLayers;

	/** Duas, para o fade cruzado da música. */
	UPROPERTY()
	TObjectPtr<UAudioComponent> MusicA;

	UPROPERTY()
	TObjectPtr<UAudioComponent> MusicB;

	UPROPERTY()
	TObjectPtr<USoundWave> Thunder;

	UPROPERTY()
	TMap<FString, TObjectPtr<USoundWave>> Tracks;

	bool bLoaded = false;
	bool bPrimed = false;
	int64 LastApplied = 0;
	int64 LastRejected = 0;
	int32 LastMilestone = 0;
	int32 PlayCounts[static_cast<int32>(EQuadraSound::Count)] = {};
	FDelegateHandle SettingsHandle;

	float LayerLevel[QuadraAmbienceCount] = {};
	int32 LastLightning = 0;
	TArray<double> ThunderAt;
	int32 ThunderCount = 0;
	double Clock = 0.0;

	FString Playlist;
	FString Track;
	int32 TrackInPlaylist = 0;
	double TrackStarted = 0.0;
	double TrackEnds = 0.0;
	/** Quando a próxima faixa começa (depois da pausa); 0 = tocando. */
	double NextTrackAt = 0.0;
	bool bMusicOnA = true;
	FRandomStream Random;
};
