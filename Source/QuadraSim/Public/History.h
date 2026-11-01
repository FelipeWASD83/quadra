#pragma once

#include "CoreMinimal.h"

/** Um mês fechado da cidade (ciclo 15): o que os gráficos do orçamento mostram. */
struct FHistorySample
{
	int32 Year = 0;
	int32 Month = 0;
	int64 Population = 0;
	int64 Money = 0;
	int64 Income = 0;
	int64 Expenses = 0;
	float Unemployment = 0.f;
	float Happiness = 0.f;
	float Approval = 0.f;
	/** Demanda de moradia, comércio e indústria (a primeira zona de cada papel), de -1 a 1. */
	float Demand[3] = { 0.f, 0.f, 0.f };

	friend FArchive& operator<<(FArchive& Ar, FHistorySample& S)
	{
		Ar << S.Year << S.Month << S.Population << S.Money << S.Income << S.Expenses << S.Unemployment << S.Happiness << S.Approval;
		for (float& D : S.Demand)
		{
			Ar << D;
		}
		return Ar;
	}
};

/** O histórico mês a mês, até MaxSamples (os mais velhos saem). Vai no save (seção HIST). */
class QUADRASIM_API FCityHistory
{
public:
	/** 50 anos de meses: o bastante para a partida inteira e pequeno no save. */
	static constexpr int32 MaxSamples = 600;

	void Reset() { Samples.Reset(); }
	/** Guarda o mês (o mesmo mês duas vezes troca o último, para a carga no meio do mês não duplicar). */
	void Add(const FHistorySample& Sample);
	const TArray<FHistorySample>& GetSamples() const { return Samples; }
	void SerializeSave(FArchive& Ar);

private:
	TArray<FHistorySample> Samples;
};
