#pragma once

#include "CoreMinimal.h"

struct FCityData;
class FArchive;

/**
 * Uma dificuldade (11.3, Data/dificuldade.json): multiplicadores sobre os dados de verdade. 1 em tudo é o jogo
 * como os JSON dizem (Normal). Limiar de revolta multiplica a aprovação abaixo da qual a agitação cresce.
 */
struct QUADRASIM_API FDifficulty
{
	FString Id = TEXT("normal");
	FString Name = TEXT("Normal");
	double TaxIncome = 1.0;
	double Immigration = 1.0;
	double Emigration = 1.0;
	double BuildCost = 1.0;
	double Upkeep = 1.0;
	double StartMoney = 1.0;
	double PlotCost = 1.0;
	double Happiness = 1.0;
	double UnrestThreshold = 1.0;
	double LoanInterest = 1.0;

	static constexpr int32 FieldCount = 10;
	/** Campo por índice (a tela de Personalizado anda por eles), com id do JSON e limites. */
	double& Field(int32 Index);
	double Field(int32 Index) const { return const_cast<FDifficulty*>(this)->Field(Index); }
	static const TCHAR* FieldId(int32 Index);
	static double FieldMin(int32 Index);
	static double FieldMax(int32 Index);
	bool SameValues(const FDifficulty& Other) const;
	friend FArchive& operator<<(FArchive& Ar, FDifficulty& D);
};

/** Data/dificuldade.json: as predefinições na ordem da tela e a padrão. Sem o arquivo, só a Normal. */
struct QUADRASIM_API FDifficultyConfig
{
	TArray<FDifficulty> Presets;
	int32 Default = 0;

	static bool Parse(const FString& Text, FDifficultyConfig& Out, TArray<FString>& OutErrors);
	int32 Find(const FString& Id) const { return Presets.IndexOfByPredicate([&Id](const FDifficulty& D) { return D.Id == Id; }); }
	FDifficulty DefaultPreset() const { return Presets.IsValidIndex(Default) ? Presets[Default] : FDifficulty(); }
};

/** Modo sandbox (11.3): escolhido ao criar o mundo, cada chave sozinha; mundo sandbox não vira carreira nem o contrário. */
struct QUADRASIM_API FSandboxOptions
{
	bool bEnabled = false;
	bool bInfiniteMoney = true;
	bool bAllUnlocked = true;
	bool bAllPlots = true;
	bool bNoGameOver = true;
	bool bWeatherControl = true;
	/** Clima e hora controlados (só com bWeatherControl): horas somadas à hora da luz. */
	double HourOffset = 0.0;

	bool InfiniteMoney() const { return bEnabled && bInfiniteMoney; }
	bool AllUnlocked() const { return bEnabled && bAllUnlocked; }
	bool AllPlots() const { return bEnabled && bAllPlots; }
	bool NoGameOver() const { return bEnabled && bNoGameOver; }
	bool WeatherControl() const { return bEnabled && bWeatherControl; }
	friend FArchive& operator<<(FArchive& Ar, FSandboxOptions& S);
};

/** Tipo de relevo do mundo (11.4): o que o gerador sabe fazer, pelo terreno.json. */
enum class EReliefKind : uint8
{
	Normal,
	Plains,
	Mountains,
	River,
	Lakes,
	Count
};

/**
 * Tudo que se escolhe ao criar o mundo (11.3 e 11.4) e vai no save (seção MUND). Os dados de verdade ficam como os
 * JSON dizem; ApplyTo multiplica uma cópia deles.
 */
struct QUADRASIM_API FWorldOptions
{
	FString CityName;
	int32 Seed = 0;
	/** Terrenos por lado do mapa (3, 5 ou 7); 0 = o do terrenos.json. */
	int32 PlotsPerSide = 0;
	EReliefKind Relief = EReliefKind::Normal;
	double Resources = 1.0;
	/** Clima: duração do ciclo de dia e noite (vezes o do geral.json), parte da noite, chuva e neve (vezes as de agora). */
	double DayLength = 1.0;
	double NightShare = -1.0;
	double Rain = 1.0;
	double Snow = 1.0;
	FDifficulty Difficulty;
	FSandboxOptions Sandbox;
	/** Terreno inicial na grade; INDEX_NONE = o do meio. */
	int32 StartPlot = INDEX_NONE;

	/** O padrão de uma partida nova (Normal, carreira, semente do geral.json). */
	static FWorldOptions Defaults(const FCityData& Data);
	/** Multiplica os dados pela dificuldade e aplica o clima, o mapa, o relevo e os recursos. */
	void ApplyTo(FCityData& Data) const;
	void Serialize(FArchive& Ar, int32 Version);
	static const TCHAR* ReliefId(EReliefKind Kind);
};
