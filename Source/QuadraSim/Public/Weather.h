#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"

/** Um tipo de tempo do clima.json (M11): quanto de cada efeito ele tem e o que faz no trânsito. */
struct FWeatherState
{
	FString Id;
	/** 0 a 1. */
	double Rain = 0.0;
	double Snow = 0.0;
	double Fog = 0.0;
	double Clouds = 0.0;
	/** Raios por minuto de jogo na intensidade cheia. */
	double Lightning = 0.0;
	/** Multiplica a velocidade dos carros (neve e chuva deixam mais devagar). */
	double TrafficSpeed = 1.0;
	/** Peso do sorteio em cada mês (janeiro a dezembro). */
	double MonthWeight[12] = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };
};

/** Data/clima.json */
struct QUADRASIM_API FWeatherConfig
{
	TArray<FWeatherState> States;
	int32 Initial = 0;
	/** Quanto um tempo dura, em passos (o dia da simulação é curto demais: o tempo segue o relógio da luz). */
	int32 MinSteps = 2400;
	int32 MaxSteps = 9600;
	/** Passos para misturar um tempo no outro (a chuva chega aos poucos). */
	int32 TransitionSteps = 300;

	int32 Find(const FString& Id) const { return States.IndexOfByPredicate([&Id](const FWeatherState& S) { return S.Id == Id; }); }

	static bool Parse(const FString& Text, FWeatherConfig& Out, TArray<FString>& OutErrors);
};

/** O tempo de agora já misturado (o anterior indo, o novo chegando). */
struct FWeatherMix
{
	double Rain = 0.0;
	double Snow = 0.0;
	double Fog = 0.0;
	double Clouds = 0.0;
	double Lightning = 0.0;
	double TrafficSpeed = 1.0;
};

/**
 * Tempo da cidade (M11). Cada tempo dura alguns minutos de jogo (sorteados);
 * quando acaba, sorteia o próximo pelo peso do mês (neve só no inverno, chuva
 * no verão...) e mistura do anterior para o novo em alguns passos. Tem sorteio próprio, para não mexer no
 * da simulação; mesma semente, mesmo tempo. Vai no save.
 */
class QUADRASIM_API FWeather
{
public:
	void Reset(const FWeatherConfig& Config, int32 Seed);
	/** Um passo da simulação: anda a mistura, conta o que falta e sorteia o próximo quando acaba. Month de 1 a 12. */
	void Step(const FWeatherConfig& Config, int32 Month);
	/** quadra.Clima: troca agora (com a mesma mistura) e fica o tempo máximo. */
	bool Force(const FWeatherConfig& Config, int32 State);

	FWeatherMix GetMix(const FWeatherConfig& Config) const;
	int32 GetCurrent() const { return Current; }
	int32 GetPrevious() const { return Previous; }
	int32 GetStepsLeft() const { return StepsLeft; }
	/** 0 a 1: quanto o tempo novo já chegou. */
	double GetBlend(const FWeatherConfig& Config) const;

	void SerializeSave(FArchive& Ar);
	void WriteState(FArchive& Ar) const;

private:
	int32 Current = 0;
	int32 Previous = 0;
	int32 BlendStep = 0;
	int32 StepsLeft = 1;
	FRandomStream Random;
};
