#pragma once

#include "CoreMinimal.h"
#include "AreaChangeLog.h"
#include "ZoneGrid.h"

struct FCityData;
struct FRandomStream;
class FTrade;

/** Um prédio: ocupa um retângulo de células de uma faixa só, com a frente na estrada. */
struct FBuilding
{
	int32 Type = 0;
	int32 Zone = 0;
	/** Classe (M14): de quem mora, ou a mínima das vagas. Vem do tipo; save antigo marca -1 até FillMissingClasses. */
	int32 Class = 1;
	TArray<int32> Cells;
	/** Centro de cada célula, para achar a célula nova quando a faixa é refeita. */
	TArray<FVector2D> CellCenters;
	FVector2D Center = FVector2D::ZeroVector;
	FVector2D Forward = FVector2D(1.0, 0.0);
	FVector2D Right = FVector2D(0.0, 1.0);
	double WidthM = 8.0;
	double DepthM = 8.0;
	double HeightM = 6.0;
	/** Moradores (prédio residencial); nasce vazio e enche aos poucos. */
	int32 Occupants = 0;
	bool bAlive = false;

	/** Prédio público (índice em FServicesConfig::Types); INDEX_NONE = prédio de zona. */
	int32 PublicType = INDEX_NONE;
	bool bPower = false;
	bool bWater = false;
	/** Um bit por serviço de alcance (EServiceKind), ligado quando algum prédio público cobre este (16 bits desde o M15). */
	uint16 Coverage = 0;
	/** Esgoto (M15): a rede tem tratamento para este prédio. */
	bool bSewage = false;
	/** Aterro (M15): quanto lixo já guarda. */
	double Stored = 0.0;
	/** Quanto da capacidade o prédio público usou no último cálculo. */
	double UsedCapacity = 0.0;
	int32 DaysUnserved = 0;
	bool bAbandoned = false;
	int32 DaysAbandoned = 0;
	/** Extrativa (M8): dias seguidos sem recurso embaixo dela. */
	int32 DaysDepleted = 0;

	/** Valor do terreno do último dia (valor_terreno.json). */
	double LandValue = 0.0;
	/** Ciclo 7: dias pegando fogo (0 = sem fogo). */
	int32 FireDays = 0;
	/** Ciclo 18: dias sem coleta de lixo (para no dobro do prazo de sujar). */
	int32 TrashDays = 0;
	/** Dias seguidos com valor para subir (ou para descer) de nível. */
	int32 DaysToLevelUp = 0;
	int32 DaysToLevelDown = 0;

	bool IsPublic() const { return PublicType != INDEX_NONE; }
	bool HasCoverage(int32 Kind) const { return (Coverage & (1u << Kind)) != 0; }
};

/** O que a cidade decide quando um prédio nasce (M14); sem regras, nasce nível 1 de qualquer classe. */
struct FGrowRules
{
	/** Classe de quem vai morar perto da célula da frente (só moradia); INDEX_NONE deixa o tipo decidir. */
	TFunction<int32(int32 Zone, const FZoneCell& Front)> PickClass;
	/** Nível em que a zona e a classe nascem (marco da cidade). */
	TFunction<int32(int32 Zone, int32 Class)> BirthLevel;
	/** Valor do terreno no ponto: tipo com valor mínimo (arranha-céu) só nasce acima dele. */
	TFunction<double(const FVector2D& Point)> ValueAt;
	/** Peso de um tipo nesse lugar (M15: comércio pelo cliente em volta); 0 não nasce ali. Sem a função, todos iguais. */
	TFunction<double(int32 Type, const FZoneCell& Front)> TypeWeight;
	/**
	 * Quanto o lote atrai prédio novo (11.2): menos onde já é denso, para a ocupação se espalhar. Sem a função, todos
	 * iguais (sorteio puro, como antes).
	 */
	TFunction<double(const FZoneCell& Front)> FrontWeight;
	/**
	 * Folga de energia e água para o tipo (11.2): antes, um ponto de folga deixava nascer o dia inteiro de prédios, a
	 * rede estourava e os do fim eram abandonados. HasRoom confere, OnPlaced desconta o que o prédio novo pede.
	 */
	TFunction<bool(const FZoneCell& Front, int32 Type)> HasRoom;
	TFunction<void(const FZoneCell& Front, int32 Type)> OnPlaced;
};

/**
 * Os prédios da cidade. Crescem sozinhos nas células de zona livres com
 * frente para a estrada; somem quando perdem a célula (estrada demolida) ou
 * quando a zona embaixo muda.
 */
class QUADRASIM_API FBuildingSet
{
public:
	void Reset();

	/**
	 * Tenta pôr até Count prédios de nível 1 na zona. Escolhe as células na sorte
	 * da simulação (determinístico) e o tipo que couber. CanGrowAt filtra a célula
	 * da frente (sem energia e água na rede, nada cresce). Devolve quantos pôs.
	 */
	int32 Grow(FZoneGrid& Zones, const FCityData& Data, FRandomStream& Random, int32 Zone, int32 Count,
		TFunctionRef<bool(const FZoneCell& Front)> CanGrowAt = [](const FZoneCell&) { return true; }, const FGrowRules* Rules = nullptr);

	/**
	 * Troca o prédio por outro tipo noutro tamanho (M14: subir de nível num lote maior, descer num menor):
	 * procura na mesma faixa um lote do tamanho novo que cubra o atual, com células livres ou dele, da mesma
	 * zona; achando, demole e constrói o novo vazio. Devolve o índice novo, ou INDEX_NONE se não coube.
	 * OutDisplaced recebe quantos moravam lá (voltam para a fila de moradia da classe).
	 */
	int32 Rebuild(int32 Building, int32 NewType, FZoneGrid& Zones, const FCityData& Data, int32& OutDisplaced);
	/** Põe um tipo escolhido com a frente nessa célula (quadra.Predio): zona igual, células livres. Índice ou INDEX_NONE. */
	int32 PlaceType(FZoneGrid& Zones, const FCityData& Data, int32 FrontCell, int32 TypeIndex)
	{
		const int32 Before = AliveCount;
		return TryPlace(Zones, Data, FrontCell, TypeIndex) && AliveCount > Before ? Zones.GetCell(FrontCell).Building : INDEX_NONE;
	}
	/** Save de antes do M14: a classe sai do tipo. */
	void FillMissingClasses(const FCityData& Data);
	/** quadra.Classe: troca a classe de um prédio de moradia para um tipo da classe nova no mesmo nível (reconstrói se precisar). */
	void SetClassForTests(int32 Building, int32 Class) { if (IsAlive(Building)) { Buildings[Building].Class = Class; } }

	/**
	 * Células de um retângulo Width x Depth com a frente na célula da coluna e da
	 * faixa de Cell. Vazio, com o motivo, se não couber.
	 */
	static TArray<int32> FindFootprint(const FZoneGrid& Zones, int32 Cell, int32 Width, int32 Depth, FText& OutReason);
	/** Põe um prédio público no lugar: as células perdem a zona. */
	int32 AddPublic(FZoneGrid& Zones, const FCityData& Data, int32 PublicType, const TArray<int32>& Footprint);

	/** Energia, água e cobertura de um cálculo de serviços; marca mudança só quando muda o que aparece na tela. */
	void SetServiceState(int32 Building, bool bPower, bool bWater, uint16 Coverage, double UsedCapacity);
	void SetSewage(int32 Building, bool bOn) { if (IsAlive(Building)) { Buildings[Building].bSewage = bOn; } }
	void SetStored(int32 Building, double Amount) { if (IsAlive(Building)) { Buildings[Building].Stored = Amount; } }
	/** Ciclo 7: começa, anda ou apaga o fogo; a tela refaz o pedaço (o prédio muda de cor). */
	void SetFireDays(int32 Building, int32 Days);
	void SetTrashDays(int32 Building, int32 Days) { if (IsAlive(Building)) { Buildings[Building].TrashDays = Days; } }
	/** Ciclo 7 (carga do save): troca o índice do tipo público pelo de hoje; Map[índice gravado] = índice novo. */
	void RemapPublicTypes(const TArray<int32>& Map);
	/** Conta um dia sem energia ou água (ou zera); devolve true se o prédio acabou de ser abandonado. */
	bool CountUnservedDay(int32 Building, bool bUnserved, int32 DaysToAbandon);
	/** Extrativa: conta um dia sem recurso (ou zera); devolve true se ela acabou de ser abandonada. */
	bool CountDepletedDay(int32 Building, bool bDepleted, int32 DaysToAbandon);
	/** A simulação aponta o comércio dela: a indústria que nasce onde há recurso vira extrativa. */
	void SetTrade(const FTrade* InTrade) { Trade = InTrade; }
	/** Conta um dia de abandono; devolve true quando é hora de sumir. */
	bool CountAbandonedDay(int32 Building, int32 DaysToVanish);

	void SetLandValue(int32 Building, double Value)
	{
		if (IsAlive(Building))
		{
			Buildings[Building].LandValue = Value;
		}
	}
	void SetLandState(int32 Building, double Value, int32 DaysUp, int32 DaysDown);
	/** Sobe ou desce de nível: troca o tipo no mesmo lugar (mesmo tamanho), com a altura nova. */
	void ChangeType(int32 Building, int32 NewType, const FCityData& Data);

	/** Depois de as faixas serem refeitas: prédio acha as células novas no mesmo lugar ou some. */
	void Relink(FZoneGrid& Zones, const TArray<FRemovedZoneCell>& Removed);
	/** Ciclo 12: os prédios com frente para o trecho andam DeltaM na profundidade (a via mudou de largura). */
	void ShiftFrontedBy(const FZoneGrid& Zones, FRoadEdgeId Edge, double DeltaM);

	void Remove(int32 Building, FZoneGrid& Zones);
	void SetOccupants(int32 Building, int32 Count)
	{
		if (IsAlive(Building))
		{
			Buildings[Building].Occupants = FMath::Max(0, Count);
		}
	}

	bool IsAlive(int32 Building) const { return Buildings.IsValidIndex(Building) && Buildings[Building].bAlive; }
	const FBuilding& Get(int32 Building) const { return Buildings[Building]; }
	int32 Num() const { return AliveCount; }
	int32 CountInZone(int32 Zone) const { const int32* Count = ZoneCounts.Find(Zone); return Count ? *Count : 0; }

	template <typename TFunc>
	void ForEach(TFunc&& Func) const
	{
		for (int32 i = 0; i < Buildings.Num(); ++i)
		{
			if (Buildings[i].bAlive)
			{
				Func(i, Buildings[i]);
			}
		}
	}

	const FAreaChangeLog& GetChanges() const { return Changes; }
	TArray<FString> Validate(const FZoneGrid& Zones) const;
	void WriteState(FArchive& Ar) const;
	/** Save (M7): grava e lê o estado inteiro; o que é calculado a partir do resto é refeito na leitura. Versão 2 (M8) com os dias sem recurso, 3 (M14) com a classe, 4 (M15) com esgoto, lixo guardado e cobertura de 16 bits. */
	void SerializeSave(FArchive& Ar, int32 Version = 4);

private:
	bool TryPlace(FZoneGrid& Zones, const FCityData& Data, int32 FrontCell, int32 TypeIndex);
	int32 Insert(FBuilding&& Building, FZoneGrid& Zones);
	FBox2D BoundsOf(const FBuilding& Building) const;

	TArray<FBuilding> Buildings;
	TArray<int32> FreeSlots;
	int32 AliveCount = 0;
	TMap<int32, int32> ZoneCounts;
	FAreaChangeLog Changes;
	const FTrade* Trade = nullptr;
};
