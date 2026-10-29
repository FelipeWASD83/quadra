#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CitySimulation.h"
#include "QuadraConfig.h"
#include "QuadraCitySubsystem.generated.h"

/**
 * Dono da simulação no mundo do jogo. Só faz três coisas: avança o relógio no
 * Tick, entrega comandos à simulação e expõe o estado para quem desenha.
 * Toda regra de jogo mora no FCitySimulation (módulo QuadraSim).
 */
UCLASS()
class QUADRA_API UQuadraCitySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Os dados carregaram e a partida está rodando. */
	bool IsReady() const { return Sim.IsValid(); }
	const TArray<FString>& GetDataErrors() const { return DataErrors; }

	FCitySimulation& GetSim() { return *Sim; }
	const FCitySimulation& GetSim() const { return *Sim; }
	const FQuadraPresentationConfig& GetPresentation() const { return Presentation; }

	void Enqueue(TUniquePtr<FCityCommand> Command);

	void SetSpeedIndex(int32 Index);
	void TogglePause();
	void ChangeSpeed(int32 Delta);

	bool SaveGame(const FString& Slot, FString& OutMessage);
	bool LoadGame(const FString& Slot, FString& OutMessage);
	/** Relê todos os JSON. Com erro, nada muda e a mensagem diz o quê. */
	bool ReloadData(FString& OutMessage);
	/** Estado em JSON; com bToFile grava em Saved/QuadraDebug e devolve o caminho. */
	FString DumpState(bool bToFile, FString& OutPath) const;

	bool IsOverlayVisible() const { return bOverlay; }
	void SetOverlayVisible(bool bVisible) { bOverlay = bVisible; }

	double GetSimMsPerFrame() const { return SimMsSmoothed; }
	double GetStepsPerSecond() const { return StepsPerSecond; }
	double GetTargetStepsPerSecond() const;
	int32 GetStepsLastFrame() const { return StepsLastFrame; }

	/** Dispara depois de uma recarga de dados bem-sucedida, para câmera, entrada e HUD relerem. */
	FSimpleMulticastDelegate OnDataReloaded;

	static FString DataDirectory();
	static FString SaveDirectory();
	static FString GameVersion();

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	TUniquePtr<FCitySimulation> Sim;
	FQuadraPresentationConfig Presentation;
	TArray<FString> DataErrors;

	int32 LastRunningSpeed = INDEX_NONE;
	bool bOverlay = false;

	double SimMsSmoothed = 0.0;
	int32 StepsLastFrame = 0;
	double StepsPerSecond = 0.0;
	double RateWindowSeconds = 0.0;
	int64 RateWindowSteps = 0;
};
