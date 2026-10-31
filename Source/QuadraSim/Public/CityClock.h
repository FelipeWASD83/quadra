#pragma once

#include "CoreMinimal.h"
#include "CityData.h"

/**
 * Relógio da simulação: passo fixo independente do framerate, calendário em
 * dias e as velocidades do geral.json. Não roda nada sozinho; diz quantos
 * passos cabem no tempo real que passou e conta os que foram concluídos.
 */
class QUADRASIM_API FCityClock
{
public:
	/** Aplica os números do JSON sem perder a data nem o passo atual. */
	void Configure(const FGeneralConfig& Config);
	/** Volta ao começo da partida (passo 0, data inicial, velocidade inicial). */
	void ResetProgress();

	/**
	 * Soma tempo real e devolve quantos passos rodar agora. Acima do limite por
	 * quadro o excesso é jogado fora e IsLagging() fica true até o próximo quadro.
	 */
	int32 ConsumeRealTime(double RealSeconds);
	/** Fecha um passo. Devolve true quando esse passo virou o dia. */
	bool CompleteStep();
	/** Quanto do próximo passo já passou (0 a 1), para a apresentação interpolar. */
	double GetAlpha() const;

	void SetSpeedIndex(int32 Index);
	int32 GetSpeedIndex() const { return SpeedIndex; }
	int32 GetSpeedCount() const { return Speeds.Num(); }
	int32 FindSpeed(const FString& Id) const;
	int32 FindPauseSpeed() const;
	const FSpeedDef& GetSpeed(int32 Index) const { return Speeds[Index]; }
	double GetMultiplier() const;
	bool IsPaused() const { return GetMultiplier() <= 0.0; }

	int64 GetStepIndex() const { return StepIndex; }
	int64 GetDayIndex() const { return DayIndex; }
	int32 GetStepInDay() const { return StepInDay; }
	FDateTime GetDate() const;
	double GetStepSeconds() const { return StepSeconds; }
	int32 GetStepsPerDay() const { return StepsPerDay; }

	/** Hora do ciclo de luz (0 a 24), com Alpha do passo em andamento para a luz andar liso. */
	double GetHourOfDay(double Alpha = 0.0) const
	{
		const double Cycle = FMath::Max(1, LightCycleSteps);
		return FMath::Fmod(StartHour + HourOffset + (StepIndex + Alpha) / Cycle * 24.0 + 240.0, 24.0);
	}
	/** Sandbox com clima (11.3): horas somadas à hora da luz (fica no save, nas opções do mundo). */
	void SetHourOffset(double Hours) { HourOffset = FMath::Fmod(Hours, 24.0); }
	double GetHourOffset() const { return HourOffset; }

	bool IsLagging() const { return bLagging; }
	int64 GetDroppedStepsTotal() const { return DroppedStepsTotal; }
	/** Passos já tirados do acumulador que não couberam no orçamento de tempo do quadro: viram descartados. */
	void DropSteps(int32 Count);

	/** Usado pelo load: os valores vêm de um save já validado. */
	void RestoreProgress(int64 InStepIndex, int64 InDayIndex, int32 InStepInDay, int32 InSpeedIndex);

private:
	double StepSeconds = 0.05;
	int32 StepsPerDay = 60;
	int32 LightCycleSteps = 9600;
	double StartHour = 9.0;
	double HourOffset = 0.0;
	int32 MaxStepsPerFrame = 8;
	FDateTime StartDate = FDateTime(2000, 1, 1);
	TArray<FSpeedDef> Speeds;
	int32 InitialSpeedIndex = 0;

	int32 SpeedIndex = 0;
	double Accumulator = 0.0;
	int64 StepIndex = 0;
	int64 DayIndex = 0;
	int32 StepInDay = 0;
	bool bLagging = false;
	int64 DroppedStepsTotal = 0;
};
