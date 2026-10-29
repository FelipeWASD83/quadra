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

/**
 * Energia, água e serviços de raio. Energia e água correm pela rede de
 * estradas: cada usina ou estação atende os prédios do mesmo componente
 * conexo, do mais perto (distância pela estrada) para o mais longe, até a
 * capacidade. Polícia, bombeiro, saúde e lixo cobrem por raio em linha reta,
 * também do mais perto para o mais longe, até a capacidade. O resultado fica
 * gravado em cada prédio (FBuilding::bPower, bWater, Coverage).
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

	/** Prédio novo só cresce onde a rede da estrada tem energia e água sobrando. */
	bool CanGrowAt(const FZoneCell& Front) const;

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
	TArray<double> SparePower;
	TArray<double> SpareWater;
	FServiceTotals Totals[ServiceKindCount];
	int32 Abandoned = 0;
};
