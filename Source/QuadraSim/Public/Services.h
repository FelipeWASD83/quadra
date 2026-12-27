#pragma once

#include "CoreMinimal.h"
#include "CityData.h"
#include "RoadGraph.h"

class FBuildingSet;
class FZoneGrid;
struct FZoneCell;
struct FBuilding;

/** Um serviço na cidade inteira, depois do último cálculo. */
struct FServiceTotals
{
	int32 Providers = 0;
	/** Utilidade: pontos de consumo. Serviço: prédios. */
	double Capacity = 0.0;
	double Used = 0.0;
	/** Utilidade: o que os prédios pedem, atendidos ou não. Serviço: prédios que poderiam ser cobertos. */
	double Demand = 0.0;
	int32 Served = 0;
	int32 Unserved = 0;
};

/** O caminho do lixo de um dia (M15). */
struct FGarbageDay
{
	double Collected = 0.0;
	double Recycled = 0.0;
	double Landfilled = 0.0;
	/** Sem aterro com espaço nem reciclagem: vai para fora, e a cidade paga. */
	double Exported = 0.0;
	double LandfillStored = 0.0;
	double LandfillCapacity = 0.0;
};

/**
 * Energia, água, esgoto e serviços de alcance. Energia, água e esgoto correm
 * pela rede de estradas: cada usina ou estação atende os prédios do mesmo
 * componente conexo, do mais perto (distância pela estrada) para o mais longe,
 * até a capacidade. Polícia, bombeiro, saúde, lixo, lazer, correio e biblioteca
 * cobrem até o alcance andando pela rede (M15; antes era linha reta), também do
 * mais perto para o mais longe, até a capacidade; a cadeia soma capacidade às
 * delegacias em volta. O resultado fica gravado em cada prédio (FBuilding::bPower,
 * bWater, bSewage, Coverage) e em cada célula de zona (GetLotCoverage).
 */
class QUADRASIM_API FCityServices
{
public:
	void Reset();

	/** Refaz o atendimento inteiro. Barato o bastante para rodar todo dia e depois de cada comando. */
	void Update(FBuildingSet& Buildings, const FZoneGrid& Zones, const FRoadGraph& Roads, const FCityData& Data);
	/**
	 * O dia: prédio sem energia ou sem água conta mais um dia (no prazo, é
	 * abandonado); abandonado conta mais um dia (no prazo, some). Devolve
	 * quantos sumiram.
	 */
	int32 DailyUpdate(FBuildingSet& Buildings, FZoneGrid& Zones, const FCityData& Data);

	/** Cobertura (bits de EServiceKind) de cada célula de zona pelo alcance pela rede, do último cálculo. */
	uint16 GetLotCoverage(int32 Cell) const { return LotCoverage.IsValidIndex(Cell) ? LotCoverage[Cell] : 0; }
	const TArray<uint16>& GetLotCoverageArray() const { return LotCoverage; }
	/**
	 * Força de cada serviço de raio em cada célula de zona (11.2), de 0 a 255, índice Cell * ServiceKindCount + Kind:
	 * cheia até a fração do alcance do valor_terreno.json e caindo suave até zero na borda. Vazio sem a queda.
	 */
	const TArray<uint8>& GetLotStrengthArray() const { return LotStrength; }
	/** O lixo do último dia (M15). */
	const FGarbageDay& GetGarbage() const { return Garbage; }
	/**
	 * Quanto o último Update levou por parte (ms de parede, fora do estado): montar, distâncias pela rede, atendimento
	 * (todos os serviços ao mesmo tempo), fechar e, dentro do atendimento, a utilidade e o serviço de alcance mais demorados.
	 */
	const double* GetUpdateMs() const { return UpdateMs; }
	/** quadra.Alcance: quantos prédios um prédio público alcança pela rede e quantos atende, do último cálculo. */
	TPair<int32, int32> GetReach(int32 Building) const { const TPair<int32, int32>* Found = Reach.Find(Building); return Found ? *Found : TPair<int32, int32>(0, 0); }

	/** M18: condomínio pago tem segurança e coleta próprias (cobertura de polícia e lixo dentro). */
	void SetCondos(const class FCondominiums* InCondos) { Condos = InCondos; }
	/** Ciclo 5: a verba de cada serviço (da economia); nulo é 100% em tudo. */
	void SetFunding(const struct FEconomyExtras* InExtras) { FundingFrom = InExtras; }
	/** Prédio novo só cresce onde a rede da estrada tem energia e água sobrando. */
	bool CanGrowAt(const FZoneCell& Front) const;
	/** Folga na rede do lote para mais Amount de energia e de água (11.2), e o desconto quando o prédio nasce. */
	bool HasRoomAt(const FZoneCell& Front, double Amount) const;
	void Consume(const FZoneCell& Front, double Amount);
	/** Ciclo 7: o mesmo, pelo componente da rede (a subida de nível desconta daqui). */
	void ConsumeComponent(int32 Component, double Amount);

	const FServiceTotals& GetTotals(EServiceKind Kind) const { return Totals[static_cast<int32>(Kind)]; }
	int32 GetAbandoned() const { return Abandoned; }
	int32 NumComponents() const { return SparePower.Num(); }
	/** Componente conexo do trecho no último cálculo; INDEX_NONE se o trecho é mais novo. */
	int32 ComponentOf(FRoadEdgeId Edge) const { const int32* Found = EdgeComponent.Find(Edge); return Found ? *Found : INDEX_NONE; }
	double GetSpare(int32 Component, EServiceKind Kind) const;

	/** Pontos de energia ou água que um prédio de zona pede. */
	static double ConsumptionOf(const FBuildingType& Type, const FServicesConfig& Config);
	/** Trecho em que o prédio tem frente; inválido se nenhuma célula dele encosta na estrada. */
	static FRoadEdgeId AccessEdgeOf(const FBuilding& Building, const FZoneGrid& Zones);

private:
	void BuildComponents(const FRoadGraph& Roads);

	TMap<FRoadEdgeId, int32> EdgeComponent;
	TArray<uint16> LotCoverage;
	TArray<uint8> LotStrength;
	/**
	 * Ciclo 2: a cobertura das células pelo alcance (antes do condomínio) só muda com a rede, as células e os prédios
	 * públicos. Ela fica guardada com a assinatura disso e não é refeita quando só nasceu ou subiu prédio de zona.
	 */
	TArray<uint16> BaseLotCoverage;
	TArray<uint8> BaseLotStrength;
	uint32 LotSignature = 0;
	bool bLotCacheValid = false;
	TMap<int32, TPair<int32, int32>> Reach;
	/**
	 * Distances from each provider to every node, kept while the network, the place and the reach stay the same. Never
	 * written after it is shared: a copy of the city can keep pointing to the old one.
	 */
	struct FNodeDistances
	{
		FRoadEdgeId Edge;
		FVector2D Center = FVector2D::ZeroVector;
		double MaxDistance = 0.0;
		TArray<double> Distance;
	};
	TMap<int32, TSharedPtr<const FNodeDistances>> DistanceCache;
	uint64 DistanceNetwork = 0;
	FGarbageDay Garbage;
	double UpdateMs[6] = {};
	const class FCondominiums* Condos = nullptr;
	const struct FEconomyExtras* FundingFrom = nullptr;
	double ShareOf(EServiceKind Kind) const;
	TArray<double> SparePower;
	TArray<double> SpareWater;
	FServiceTotals Totals[ServiceKindCount];
	int32 Abandoned = 0;
};
