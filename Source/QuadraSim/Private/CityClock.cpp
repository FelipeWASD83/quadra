#include "CityClock.h"

void FCityClock::Configure(const FGeneralConfig& Config)
{
	StepSeconds = Config.StepSeconds;
	StepsPerDay = Config.StepsPerDay;
	MaxStepsPerFrame = Config.MaxStepsPerFrame;
	StartDate = Config.StartDate;
	Speeds = Config.Speeds;
	InitialSpeedIndex = Config.InitialSpeedIndex;
	LightCycleSteps = Config.LightCycleSteps;
	StartHour = Config.StartHour;

	SpeedIndex = FMath::Clamp(SpeedIndex, 0, FMath::Max(0, Speeds.Num() - 1));
	StepInDay = FMath::Clamp(StepInDay, 0, StepsPerDay - 1);
	Accumulator = FMath::Min(Accumulator, StepSeconds);
}

void FCityClock::ResetProgress()
{
	SpeedIndex = FMath::Clamp(InitialSpeedIndex, 0, FMath::Max(0, Speeds.Num() - 1));
	Accumulator = 0.0;
	StepIndex = 0;
	DayIndex = 0;
	StepInDay = 0;
	bLagging = false;
	DroppedStepsTotal = 0;
}

int32 FCityClock::ConsumeRealTime(double RealSeconds)
{
	bLagging = false;
	const double Multiplier = GetMultiplier();
	if (RealSeconds <= 0.0 || Multiplier <= 0.0)
	{
		return 0;
	}

	Accumulator += RealSeconds * Multiplier;
	// O epsilon evita perder um passo por erro de arredondamento (0.05 * 20 = 0.9999...).
	int64 Steps = FMath::FloorToInt64(Accumulator / StepSeconds + 1e-6);
	if (Steps > MaxStepsPerFrame)
	{
		const int64 Dropped = Steps - MaxStepsPerFrame;
		DroppedStepsTotal += Dropped;
		Accumulator -= Dropped * StepSeconds;
		Steps = MaxStepsPerFrame;
		bLagging = true;
	}
	Accumulator = FMath::Max(0.0, Accumulator - Steps * StepSeconds);
	return static_cast<int32>(Steps);
}

void FCityClock::DropSteps(int32 Count)
{
	if (Count > 0)
	{
		DroppedStepsTotal += Count;
		bLagging = true;
	}
}

bool FCityClock::CompleteStep()
{
	++StepIndex;
	if (++StepInDay >= StepsPerDay)
	{
		StepInDay = 0;
		++DayIndex;
		return true;
	}
	return false;
}

double FCityClock::GetAlpha() const
{
	return StepSeconds > 0.0 ? FMath::Clamp(Accumulator / StepSeconds, 0.0, 1.0) : 0.0;
}

void FCityClock::SetSpeedIndex(int32 Index)
{
	if (Speeds.IsValidIndex(Index))
	{
		SpeedIndex = Index;
	}
}

int32 FCityClock::FindSpeed(const FString& Id) const
{
	return Speeds.IndexOfByPredicate([&Id](const FSpeedDef& Speed) { return Speed.Id == Id; });
}

int32 FCityClock::FindPauseSpeed() const
{
	return Speeds.IndexOfByPredicate([](const FSpeedDef& Speed) { return Speed.Multiplier <= 0.0; });
}

double FCityClock::GetMultiplier() const
{
	return Speeds.IsValidIndex(SpeedIndex) ? Speeds[SpeedIndex].Multiplier : 0.0;
}

FDateTime FCityClock::GetDate() const
{
	return StartDate + FTimespan::FromDays(static_cast<double>(DayIndex));
}

void FCityClock::RestoreProgress(int64 InStepIndex, int64 InDayIndex, int32 InStepInDay, int32 InSpeedIndex)
{
	StepIndex = FMath::Max<int64>(0, InStepIndex);
	DayIndex = FMath::Max<int64>(0, InDayIndex);
	StepInDay = FMath::Clamp(InStepInDay, 0, StepsPerDay - 1);
	SpeedIndex = FMath::Clamp(InSpeedIndex, 0, FMath::Max(0, Speeds.Num() - 1));
	Accumulator = 0.0;
	bLagging = false;
}
