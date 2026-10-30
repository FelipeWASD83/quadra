#pragma once

#include "CoreMinimal.h"
#include "CityData.h"
#include "RoadGraph.h"
#include "Math/RandomStream.h"

class FBuildingSet;
class FZoneGrid;

/** Um trecho num sentido: 0 = de A para B, 1 = de B para A. */
struct FDirectedEdge
{
	FRoadEdgeId Edge;
	uint8 Dir = 0;

	bool operator==(const FDirectedEdge& Other) const { return Edge == Other.Edge && Dir == Other.Dir; }
	friend FArchive& operator<<(FArchive& Ar, FDirectedEdge& Step) { Ar << Step.Edge; Ar << Step.Dir; return Ar; }
};

enum class ETripKind : uint8
{
	Commute,
	Shopping,
	/** quadra.Veiculos e testes: não conta para a economia. */
	Test,
	Count
};

/** Uma rota pronta: os trechos na ordem e quanto tempo levam. */
struct FTrafficRoute
{
	bool bOk = false;
	TArray<FDirectedEdge> Steps;
	/** Posição de chegada no último trecho, medida no sentido dele. */
	double DestAlong = 0.0;
	/** Posição de saída no primeiro trecho, no sentido dele. */
	double StartAlong = 0.0;
	double LengthM = 0.0;
	/** Com o congestionamento do último cálculo. */
	double Seconds = 0.0;
	/** Com a estrada vazia. */
	double FreeSeconds = 0.0;
};

struct FTrafficStats
{
	int32 Vehicles = 0;
	double MeanSpeedKmh = 0.0;
	int64 Spawned = 0;
	int64 Arrived = 0;
	int64 Late = 0;
	/** Desistiram depois de parados tempo demais (impasse). */
	int64 GaveUp = 0;
	/** Viagem que nem saiu: não há caminho pela estrada. */
	int64 NoRoute = 0;
	/** Tirados porque a estrada debaixo ou o destino sumiu. */
	int64 Removed = 0;
	int64 Rerouted = 0;
	int64 NodePasses = 0;
	int64 CacheHits = 0;
	int64 CacheMisses = 0;
	/** Quanto o último passo do tráfego levou (não entra no estado). */
	double LastStepMs = 0.0;
	/** Fração das viagens recentes que chegaram a tempo (1 = trânsito não atrapalha). */
	double CommuteEfficiency = 1.0;
	double ShoppingEfficiency = 1.0;
};

/**
 * Tráfego em estrutura de arrays (DESIGN.md, seção 8). Cada veículo é um grupo
 * de viagens que anda ao longo do trecho numa faixa, segue o da frente, pede
 * passagem no cruzamento (vazão por segundo, prioridade pela via e pela ordem
 * de chegada) e segue a rota do A*. Não sabe de tela: a apresentação lê as
 * posições do passo anterior e do atual e interpola.
 */
class QUADRASIM_API FTrafficSystem
{
public:
	void Reset(int32 Seed);

	/**
	 * Um passo de Dt segundos: refaz o que a estrada mudou, cria as viagens da
	 * população, resolve os cruzamentos e anda. Employed e Residents vêm da economia.
	 */
	void Step(double Dt, const FRoadGraph& Roads, const FBuildingSet& Buildings, const FZoneGrid& Zones, const FCityData& Data, int64 Employed, int64 Residents);

	/**
	 * Melhor rota de um ponto de um trecho até um ponto de outro (posições
	 * medidas de A para B). Sai em qualquer sentido. Usa o cache.
	 */
	FTrafficRoute FindRoute(const FRoadGraph& Roads, const FCityData& Data, FRoadEdgeId From, double FromAlongA, FRoadEdgeId To, double ToAlongA, int32 ForcedDir = INDEX_NONE);
	/** Põe um veículo na estrada já com a rota; INDEX_NONE se não há caminho ou não há espaço. */
	int32 Spawn(const FRoadGraph& Roads, const FCityData& Data, FRoadEdgeId From, double FromAlongA, FRoadEdgeId To, double ToAlongA, ETripKind Kind);
	/** quadra.Veiculos: viagens de teste entre pontos sorteados da malha. Devolve quantas saíram. */
	int32 SpawnRandom(int32 Count, const FRoadGraph& Roads, const FCityData& Data);
	/** Lê a ocupação de cada trecho agora; o A* passa a desviar dela (e o cache zera). */
	void RefreshCongestion(const FRoadGraph& Roads, const FCityData& Data);

	const FTrafficStats& GetStats() const { return Stats; }
	int32 Num() const { return Stats.Vehicles; }
	int64 GetPassesAt(int32 NodeIndex) const { const int64* Found = NodePasses.Find(NodeIndex); return Found ? *Found : 0; }
	/** Ocupação do trecho no sentido (0 a 1,5) da última leitura de congestionamento. */
	double GetOccupancy(int32 EdgeIndex, uint8 Dir) const { const double* Found = Occupancy.Find(OccupancyKey(EdgeIndex, Dir)); return Found ? *Found : 0.0; }

	/** Para desenhar: posição e direção no passo anterior e no atual. */
	struct FVehicleView
	{
		FVector2D PrevXY;
		FVector2D XY;
		float PrevYawDeg;
		float YawDeg;
		double SpeedMs;
		ETripKind Kind;
	};
	int32 GetSlotCount() const { return Alive.Num(); }
	bool IsAlive(int32 Slot) const { return Alive.IsValidIndex(Slot) && Alive[Slot]; }
	FVehicleView GetView(int32 Slot) const;
	FDirectedEdge GetEdgeOf(int32 Slot) const { return FDirectedEdge{ FRoadEdgeId{ VEdge[Slot], VGen[Slot] }, VDir[Slot] }; }
	/** Hora do dia (M11): a simulação avisa antes do passo; de madrugada sai menos gente. */
	void SetHourOfDay(double Hour) { HourOfDay = Hour; }
	/** Tempo (M11): multiplica a velocidade de todo mundo (neve e chuva forte deixam mais devagar). */
	void SetWeatherSpeed(double Scale) { WeatherSpeed = FMath::Clamp(Scale, 0.1, 1.0); }
	double GetAlongOf(int32 Slot) const { return VPos[Slot]; }
	/** Metros desde a ponta A do trecho onde o carro é desenhado (o desenho recua nos cruzamentos). */
	double GetDrawnAlongA(const FRoadGraph& Roads, const FCityData& Data, int32 Slot) const;
	int32 GetLaneOf(int32 Slot) const { return VLane[Slot]; }

	/** Ordem e distância em cada faixa, faixa coerente com o veículo, trecho vivo. Vazio = são. */
	TArray<FString> Validate(const FRoadGraph& Roads, const FCityData& Data) const;
	void WriteState(FArchive& Ar) const;
	/** Save (M7): grava e lê o estado inteiro; o que é calculado a partir do resto é refeito na leitura. */
	void SerializeSave(FArchive& Ar);
	/** Depois de ler um save: rotas e faixas já valem para o grafo lido. */
	void MarkSyncedWith(const FRoadGraph& Roads);

private:
	struct FPathResult
	{
		bool bOk = false;
		TArray<FDirectedEdge> Steps;
		double Seconds = 0.0;
	};

	static uint64 LaneKey(int32 Edge, uint8 Dir, int32 Lane) { return (static_cast<uint64>(Edge) << 8) | (static_cast<uint64>(Dir) << 4) | static_cast<uint64>(Lane); }
	static uint64 OccupancyKey(int32 Edge, uint8 Dir) { return (static_cast<uint64>(Edge) << 1) | Dir; }

	double EdgeSeconds(const FRoadGraph& Roads, const FCityData& Data, FRoadEdgeId Edge, uint8 Dir, double LengthM, bool bWithCongestion) const;
	FPathResult FindPath(const FRoadGraph& Roads, const FCityData& Data, FRoadNodeId Start, FRoadNodeId Target);
	FRoadNodeId EndNode(const FRoadGraph& Roads, const FDirectedEdge& Step) const;
	/** Zera o cache e mede o grafo quando a versão dele muda. */
	void EnsureGraph(const FRoadGraph& Roads);
	void RecordTrip(ETripKind Kind, bool bSuccess, const FCityData& Data);

	int32 AllocateSlot();
	void Despawn(int32 Slot);
	void FinishTrip(int32 Slot, bool bArrived, const FCityData& Data);
	TArray<int32>& GetLane(uint64 Key);
	/** Faixa do trecho com mais espaço no começo; INDEX_NONE se nenhuma cabe um carro. */
	int32 PickEntryLane(const FRoadGraph& Roads, const FCityData& Data, const FDirectedEdge& Step) const;
	bool InsertInLane(int32 Slot, const FCityData& Data, int32 LaneCount);
	void RebuildLanes();

	void Revalidate(const FRoadGraph& Roads, const FCityData& Data);
	void SpawnTrips(double Dt, const FRoadGraph& Roads, const FBuildingSet& Buildings, const FZoneGrid& Zones, const FCityData& Data, int64 Employed, int64 Residents);
	void RebuildTripWeights(const FBuildingSet& Buildings, const FZoneGrid& Zones, const FRoadGraph& Roads, const FCityData& Data);
	void ProcessIntersections(double Dt, const FRoadGraph& Roads, const FCityData& Data);
	void Move(double Dt, const FRoadGraph& Roads, const FCityData& Data);
	void UpdateWorld(const FRoadGraph& Roads, const FCityData& Data, bool bShiftPrevious);
	void ComputeWorld(const FRoadGraph& Roads, const FCityData& Data, int32 Slot, FVector2D& OutXY, float& OutYaw) const;

	// Veículos, um índice por slot.
	TArray<bool> Alive;
	TArray<int32> VEdge;
	TArray<uint32> VGen;
	TArray<uint8> VDir;
	TArray<uint8> VLane;
	TArray<ETripKind> VKind;
	TArray<double> VPos;
	TArray<double> VSpeed;
	TArray<double> VWait;
	TArray<double> VAge;
	TArray<double> VFree;
	/** Momento em que chegou ao fim do trecho (ordem de chegada no cruzamento); negativo = andando. */
	TArray<double> VArrive;
	TArray<int32> VStep;
	TArray<TArray<FDirectedEdge>> VRoute;
	TArray<double> VDestAlong;
	TArray<FVector2D> VDestPoint;
	TArray<FVector2D> VPrevXY;
	TArray<FVector2D> VXY;
	TArray<float> VPrevYaw;
	TArray<float> VYaw;
	TArray<int32> FreeSlots;

	/** Veículos de cada faixa, da frente para trás. */
	TMap<uint64, TArray<int32>> Lanes;
	TArray<uint64> LaneOrder;
	TMap<int32, double> NodeCarry;
	TMap<int32, int64> NodePasses;

	TMap<uint64, double> Occupancy;
	double CongestionClock = 0.0;
	TMap<uint64, FPathResult> PathCache;

	/** Onde as viagens começam e terminam: prédio, trecho e posição, com o peso de cada um. */
	struct FTripPoint
	{
		FRoadEdgeId Edge;
		double AlongA = 0.0;
		double Weight = 0.0;

		friend FArchive& operator<<(FArchive& Ar, FTripPoint& Point) { Ar << Point.Edge; Ar << Point.AlongA; Ar << Point.Weight; return Ar; }
	};
	TArray<FTripPoint> Homes;
	TArray<FTripPoint> Jobs;
	TArray<FTripPoint> Shops;
	/** Pesos acumulados, para sortear por busca binária. */
	TArray<double> HomeWeights;
	TArray<double> JobWeights;
	TArray<double> ShopWeights;
	double TripWeightsClock = TNumericLimits<double>::Max();
	double CommuteCarry = 0.0;
	double ShoppingCarry = 0.0;

	int64 SeenRoadVersion = -1;
	int64 CacheRoadVersion = -1;
	int32 NodeSlots = 0;
	double Now = 0.0;
	FRandomStream Random;
	FTrafficStats Stats;

	// Rascunho do A*, reaproveitado entre buscas.
	TArray<double> SearchCost;
	TArray<int32> SearchStamp;
	TArray<FRoadEdgeId> SearchEdge;
	TArray<int32> SearchPrev;
	int32 SearchCounter = 0;
	double HourOfDay = 12.0;
	double WeatherSpeed = 1.0;
};
