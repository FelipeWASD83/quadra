#pragma once

#include "CoreMinimal.h"
#include "CityData.h"

/**
 * Marcos de população (progressao.json). O marco alcançado nunca volta: a
 * cidade que encolhe não perde o que já liberou.
 */
class QUADRASIM_API FProgression
{
public:
	void Reset();

	/** Confere a população; devolve os marcos alcançados agora (quase sempre nenhum). */
	TArray<int32> Update(int64 Residents, const FCityData& Data);

	int32 GetReached() const { return Reached; }
	int64 GetBestPopulation() const { return BestPopulation; }
	/** O próximo marco; INDEX_NONE se já alcançou todos. */
	int32 GetNext(const FCityData& Data) const { return Data.Progression.Milestones.IsValidIndex(Reached + 1) ? Reached + 1 : INDEX_NONE; }

	bool IsRoadUnlocked(const FCityData& Data, int32 Type) const;
	bool IsPublicUnlocked(const FCityData& Data, int32 Type) const;
	/** "Rua, Usina e Estação de água" (os nomes do que o marco libera). */
	static FText DescribeUnlocks(const FCityData& Data, int32 Milestone);
	/** Motivo de recusa de um tipo ainda bloqueado: "liberada no marco Bairro (800 habitantes)". */
	static FText LockedReason(const FCityData& Data, int32 Milestone);
	static FText MilestoneName(const FCityData& Data, int32 Milestone);

	void WriteState(FArchive& Ar) const;
	/** Save (M7): grava e lê o estado inteiro; o que é calculado a partir do resto é refeito na leitura. */
	void SerializeSave(FArchive& Ar) { Ar << Reached << BestPopulation; }

private:
	int32 Reached = 0;
	int64 BestPopulation = 0;
};
