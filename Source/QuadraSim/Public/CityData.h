#pragma once

#include "CoreMinimal.h"

struct FSpeedDef
{
	FString Id;
	double Multiplier = 0.0;
};

/** Data/geral.json: mapa, tempo e partida. */
struct FGeneralConfig
{
	double CellSizeM = 0.0;
	int32 CellsPerSide = 0;

	double StepSeconds = 0.0;
	int32 StepsPerDay = 0;
	int32 MaxStepsPerFrame = 0;
	FDateTime StartDate;
	TArray<FSpeedDef> Speeds;
	int32 InitialSpeedIndex = 0;

	int64 StartMoney = 0;
	FString Currency;
	int32 Seed = 0;

	double MapSizeM() const { return CellSizeM * CellsPerSide; }
};

/**
 * Tudo que a simulação lê dos JSON de Data/. Somente leitura depois de
 * carregado; cada marco acrescenta o arquivo do seu sistema aqui.
 */
struct QUADRASIM_API FCityData
{
	FGeneralConfig General;

	/** Carrega os JSON da simulação de uma pasta. Com qualquer erro devolve false e Out fica como estava. */
	static bool LoadFromDirectory(const FString& Directory, FCityData& Out, TArray<FString>& OutErrors);

	/** Lê o conteúdo de um geral.json. Separado para os testes passarem texto direto. */
	static bool ParseGeneral(const FString& Text, FGeneralConfig& Out, TArray<FString>& OutErrors);
};
