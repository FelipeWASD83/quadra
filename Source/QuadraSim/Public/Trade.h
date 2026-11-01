#pragma once

#include "CoreMinimal.h"
#include "Terrain.h"

class FBuildingSet;
class FLandValueGrid;
class FRoadGraph;
class FZoneGrid;
struct FCityData;

/** Data/comercio.json */
struct FTradeConfig
{
	/** Falso nos dados de teste: sem comércio, a indústria rende como antes do M8. */
	bool bEnabled = false;
	/** Cria a rodovia de fora na partida nova. */
	bool bCreateConnection = false;
	FString ConnectionType;
	/** Onde a rodovia termina, contado do centro do mapa (dentro do terreno do meio). */
	double ConnectionEndFromCenterM = 500.0;
	/** Unidades por dia que a rodovia leva, somando o que entra e o que sai. */
	double CapacityPerDay = 2000.0;
	/** Camada mínima do recurso para uma indústria extrativa nascer ali. */
	double MinResource = 0.3;
	double InputPerJobDay = 0.5;
	/** Fração de cada recurso no insumo da indústria comum (soma 1). */
	double InputMix[ResourceCount] = { 0.25, 0.25, 0.3, 0.2, 0.0 };
	/** Valor de uma unidade de cada recurso. */
	double Price[ResourceCount] = { 1.0, 1.0, 1.5, 2.0, 0.0 };
	/** Parte do valor exportado que vira receita da cidade. */
	double ExportShare = 0.3;
	/** Quanto o insumo importado rende menos que o local. */
	double ImportPenalty = 0.3;
	/** Quanto a indústria comum rende sem insumo nenhum. */
	double NoInputYield = 0.4;
	/** Estoque de uma célula de recurso com camada 1; 0 = não se esgota (fertilidade, água). */
	double StockPerCell[ResourceCount] = { 0.0, 8000.0, 20000.0, 30000.0, 0.0 };
	/** Quanto do estoque cheio volta por dia (a madeira renova devagar). */
	double RegrowPerDay[ResourceCount] = { 0.0, 0.004, 0.0, 0.0, 0.0 };
	/** Poluição em que a fertilidade chega a zero. */
	double PollutionKillsFertility = 6.0;
	/** Dias sem recurso até a extrativa ser abandonada. */
	int32 DaysToAbandonDepleted = 30;
	/**
	 * Mercadorias (ciclo 9): a indústria comum faz (por vaga, vezes o que o insumo dela rende), o comércio vende (por
	 * vaga). O que falta vem de fora e rende menos; o que sobra sai, no que os recursos deixaram livre da rodovia.
	 * Sem o bloco `mercadorias` (produção zero), o comércio rende como antes.
	 */
	double GoodsPerIndustryJobDay = 0.0;
	double GoodsPerCommerceJobDay = 0.0;
	double GoodsPrice = 0.0;
	double GoodsImportPenalty = 0.0;
	double NoGoodsYield = 1.0;
	bool HasGoods() const { return GoodsPerIndustryJobDay > 0.0 && GoodsPerCommerceJobDay > 0.0; }

	static bool Parse(const FString& Text, FTradeConfig& Out, TArray<FString>& OutErrors);
};

/** As mercadorias de um dia (ciclo 9), em unidades por dia. */
struct FGoodsFigures
{
	double Produced = 0.0;
	double Demand = 0.0;
	double Local = 0.0;
	double Imported = 0.0;
	double Exported = 0.0;
	double Stuck = 0.0;
	/** Fração do que o comércio pede que chegou (local mais importado). */
	double Satisfaction = 1.0;
	/** Fração do que o comércio pede que veio de fora. */
	double ImportShare = 0.0;

	friend FArchive& operator<<(FArchive& Ar, FGoodsFigures& G)
	{
		Ar << G.Produced << G.Demand << G.Local << G.Imported << G.Exported << G.Stuck << G.Satisfaction << G.ImportShare;
		return Ar;
	}
};

/** O comércio de um dia, por recurso (unidades por dia). */
struct FTradeFigures
{
	double Produced[ResourceCount] = {};
	double Demand[ResourceCount] = {};
	double Local[ResourceCount] = {};
	double Imported[ResourceCount] = {};
	double Exported[ResourceCount] = {};
	double Stuck[ResourceCount] = {};
	/** Fração do insumo da indústria comum que chegou (local mais importado). */
	double Satisfaction = 1.0;
	/** Fração do insumo que veio de fora. */
	double ImportShare = 0.0;
	double ExportIncomePerDay = 0.0;
	bool bConnected = false;
	int32 Extractors = 0;
	int32 Depleted = 0;
	/** Fora do operator<< (os saves de antes não têm): cada seção que guarda as figuras guarda isto com versão. */
	FGoodsFigures Goods;

	static double Sum(const double (&Values)[ResourceCount])
	{
		double Total = 0.0;
		for (const double V : Values)
		{
			Total += V;
		}
		return Total;
	}
	friend FArchive& operator<<(FArchive& Ar, FTradeFigures& F);
};

/**
 * Recursos e comércio (M8). O estoque de minério e petróleo acaba, a madeira
 * volta devagar, a fertilidade não acaba mas cai com a poluição. As
 * extrativas produzem; a indústria comum consome; o que falta vem de fora e o
 * que sobra vai para fora, pela rodovia, até a capacidade dela. Tudo agregado
 * por dia, sem caminhão: o transporte de verdade fica para o M10.
 */
class QUADRASIM_API FTrade
{
public:
	void Reset(const FCityData& Data, const FTerrain& Terrain);
	/** A simulação aponta o relevo e a poluição dela (refeito depois de carregar). */
	void SetSources(const FTerrain* InTerrain, const FLandValueGrid* InLandValue) { Terrain = InTerrain; LandValue = InLandValue; }

	void SetConnection(const FVector2D& OuterM, const FVector2D& InnerM) { Outer = OuterM; Inner = InnerM; bHasConnection = true; }
	bool HasConnection() const { return bHasConnection; }
	FVector2D GetConnectionOuter() const { return Outer; }
	FVector2D GetConnectionInner() const { return Inner; }

	/** Quanto do recurso dá para tirar ali, de 0 a 1: camada vezes o que sobra do estoque (e a poluição, na fertilidade). */
	double Available(EResource Resource, const FVector2D& PointM) const;
	/** Estoque que sobra na célula de recurso do ponto (unidades; -1 se o recurso não se esgota). */
	double StockAt(EResource Resource, const FVector2D& PointM) const;
	/** O recurso mais forte no ponto que tem extrativa nos dados e passa do mínimo; INDEX_NONE se nenhum. */
	int32 BestResourceAt(const FVector2D& PointM, const FCityData& Data) const;

	/** O dia: estoque volta, extrativas produzem, indústria consome, o resto entra e sai pela rodovia. */
	void DailyUpdate(FBuildingSet& Buildings, const FZoneGrid& Zones, const FRoadGraph& Roads, const FCityData& Data, double FilledShare, double ExtraCapacity = 0.0);
	/** A rodovia chega, pela rede de estradas, em algum prédio da zona com este papel? */
	bool IsConnectedToRole(const FBuildingSet& Buildings, const FZoneGrid& Zones, const FRoadGraph& Roads, const FCityData& Data, int32 Role) const;
	const FTradeFigures& GetFigures() const { return Figures; }

	uint32 Hash() const;
	/** Versão 2 (ciclo 9) guarda as mercadorias do dia. */
	void SerializeSave(FArchive& Ar, int32 Version);

private:
	int32 CellOf(const FVector2D& PointM) const;


	const FTerrain* Terrain = nullptr;
	const FLandValueGrid* LandValue = nullptr;
	/** Estoque por célula da grade de recurso; vazio para recurso que não se esgota. */
	TArray<float> Stock[ResourceCount];
	TArray<float> StockMax[ResourceCount];
	int32 CellsPerSide = 0;
	double GridM = 64.0;
	double HalfSizeM = 0.0;
	double PollutionKillsFertility = 6.0;
	FVector2D Outer = FVector2D::ZeroVector;
	FVector2D Inner = FVector2D::ZeroVector;
	bool bHasConnection = false;
	FTradeFigures Figures;
};
