#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuadraCitySubsystem.h"
#include "QuadraAudio.generated.h"

class UAudioComponent;
class USoundWave;

/**
 * Sons do jogo: o ambiente em laço e os tiros únicos. Não muda nada na
 * simulação, só olha os contadores dela (comando aceito ou recusado, marco
 * novo). Os sons vêm do preparar.ps1; sem eles o jogo roda calado e avisa uma
 * vez no log.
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

private:
	void ApplyVolumes();
	UQuadraCitySubsystem* City() const;

	UPROPERTY()
	TObjectPtr<UAudioComponent> Ambience;

	UPROPERTY()
	TArray<TObjectPtr<USoundWave>> Sounds;

	bool bLoaded = false;
	bool bPrimed = false;
	int64 LastApplied = 0;
	int64 LastRejected = 0;
	int32 LastMilestone = 0;
	int32 PlayCounts[static_cast<int32>(EQuadraSound::Count)] = {};
	FDelegateHandle SettingsHandle;
};
