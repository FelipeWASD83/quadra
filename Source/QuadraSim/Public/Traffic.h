#pragma once

#include "CoreMinimal.h"
#include "CityData.h"
#include "RoadGraph.h"
#include "Math/RandomStream.h"

class FBuildingSet;
class FZoneGrid;
class FTransitSystem;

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
	/** Veículo de serviço público (M13): lixo, ambulância, bombeiro, polícia; só carga no trânsito. */
	Service,
	/** Ônibus de linha (M16) indo para o próximo ponto; quem anda nele está no FTransitSystem. */
	Bus,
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
	/** Viagens que chegaram (menos ônibus e teste): quantas, a soma do tempo e a do tempo com a rua livre (não entram no estado; o robô mede o congestionamento). */
	int64 TimedTrips = 0;
	double TripSeconds = 0.0;
	double TripFreeSeconds = 0.0;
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
	FTrafficRoute FindRoute(const FRoadGraph& Roads, const FCityData& Data, FRoadEdgeId From, double FromAlongA, FRoadEdgeId To, double ToAlongA, int32 ForcedDir = INDEX_NONE,
		EVehicleClass Class = EVehicleClass::Car, int32 TimeClass = 1);
	/** Põe um veículo na estrada já com a rota; INDEX_NONE se não há caminho ou não há espaço. */
	int32 Spawn(const FRoadGraph& Roads, const FCityData& Data, FRoadEdgeId From, double FromAlongA, FRoadEdgeId To, double ToAlongA, ETripKind Kind,
		EVehicleClass Class = EVehicleClass::Car, int32 Tag = INDEX_NONE, int32 TimeClass = 1);
	/** Conta uma viagem de trabalho ou de compras na eficiência (o ônibus conta as dele quando descem). */
	void RecordTrip(ETripKind Kind, bool bSuccess, const FCityData& Data);
	/** Tira o veículo sem contar viagem nem avisar ninguém (linha de ônibus apagada). */
	void RemoveSilently(int32 Slot) { Despawn(Slot, true); }
	/** Ônibus que saíram da rua neste passo: a marca dele e se chegou ao ponto. O transporte lê e esvazia. */
	TArray<TPair<int32, bool>> TakeBusEvents() { return MoveTemp(BusEvents); }
	int32 GetTagOf(int32 Slot) const { return VTag.IsValidIndex(Slot) ? VTag[Slot] : INDEX_NONE; }
	/** Pedágio (M18): uma cabine por trecho, numa posição dele; o veículo paga e espera a vez ao entrar no trecho. */
	struct FTollBooth
	{
		uint32 Generation = 0;
		double AlongA = 0.0;
		FVector2D Point = FVector2D::ZeroVector;
		/** Quando a cabine atende o próximo (a fila é o tempo até lá). */
		double NextFree = 0.0;
		int64 Passages = 0;
		friend FArchive& operator<<(FArchive& Ar, FTollBooth& B) { Ar << B.Generation << B.AlongA << B.Point << B.NextFree << B.Passages; return Ar; }
	};
	/** Põe ou tira a cabine no trecho (tirar se já tem); false se não deu. */
	bool ToggleToll(const FRoadGraph& Roads, FRoadEdgeId Edge, double AlongA);
	const TMap<int32, FTollBooth>& GetBooths() const { return Booths; }
	/** Tarifa do dia: média dos últimos dias (o mês projeta) e o total recebido na partida. */
	double GetTollPerDay() const { return TollAvgDay; }
	double GetTollTotal() const { return TollTotal; }
	/** Fim do dia: a média anda e o dia zera. */
	void OnNewDay();
	/** Segundos que o veículo ainda espera na cabine (0 se não espera). */
	double GetHoldLeft(int32 Slot) const { return VHoldUntil.IsValidIndex(Slot) ? FMath::Max(0.0, VHoldUntil[Slot] - Now) : 0.0; }
	/** Ônibus (M16): com ele ligado nos dados, cada viagem escolhe entre a pé, carro e ônibus. */
	void SetTransit(FTransitSystem* InTransit) { Transit = InTransit; }
	/** Condomínio (M18): a rua de dentro só serve a quem sai ou chega nele. */
	void SetCondos(const class FCondominiums* InCondos) { Condos = InCondos; }

	/** Controle que vale no nó: o escolhido, ou o automático pelo tipo das vias (DESIGN.md, seção 23). */
	static ENodeControl EffectiveControl(const FRoadGraph& Roads, const FCityData& Data, FRoadNodeId Node);
	/** Fase do sinal do braço (0 ou 1): braços alinhados com o de menor índice abrem juntos. */
	static int32 SignalPhaseOf(const FRoadGraph& Roads, FRoadNodeId Node, FRoadEdgeId Arm);
	/** O braço tem verde agora (fora de sinal, sempre). Pedestre atravessa um braço quando ele está fechado. */
	bool IsArmGreen(const FRoadGraph& Roads, const FCityData& Data, FRoadNodeId Node, FRoadEdgeId Arm) const;
	/** Luz do sinal para o braço (desenho): 0 vermelho, 1 amarelo, 2 verde; fora de sinal, verde. */
	int32 GetArmLight(const FRoadGraph& Roads, const FCityData& Data, FRoadNodeId Node, FRoadEdgeId Arm) const;
	/** Ciclo e verde da fase 0 do sinal agora (automático pelo fluxo, ou o que o jogador fixou). */
	void GetSignalTiming(const FRoadGraph& Roads, const FCityData& Data, FRoadNodeId Node, double& OutCycle, double& OutGreen0) const;
	/** Braço de cruzamento (trecho e ponta) e a chave dele nos bloqueios de pedestre. */
	static uint64 ArmKey(int32 EdgeIndex, bool bAtA) { return (static_cast<uint64>(EdgeIndex) << 1) | (bAtA ? 0u : 1u); }
	/** Pedestres atravessando agora (M13): o carro não entra nem sai do cruzamento por esses braços e para antes da faixa do meio. */
	void SetCrossingBlocks(TSet<uint64>&& Arms, TMap<int32, TArray<double>>&& Mid) { BlockedArms = MoveTemp(Arms); BlockedMid = MoveTemp(Mid); }
	/** Dinheiro para passar no trecho (pedágio, M18); entra no custo generalizado da rota. Zero tira. */
	void SetEdgeToll(int32 EdgeIndex, double Money);
	double GetEdgeToll(int32 EdgeIndex) const { const double* Found = EdgeToll.Find(EdgeIndex); return Found ? *Found : 0.0; }
	double GetNow() const { return Now; }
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
		EVehicleClass Class;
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
	/** Save (M7): grava e lê o estado inteiro; o que é calculado a partir do resto é refeito na leitura. 2 (M13) com a classe do veículo, 3 (M16) com o ônibus, 4 (M18) com o pedágio. */
	void SerializeSave(FArchive& Ar, int32 Version = 4);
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
	/** Rota entre dois trechos com sentido (estado = índice x 2 + sentido), já com os dois nas pontas. */
	FPathResult FindPath(const FRoadGraph& Roads, const FCityData& Data, int32 StartState, int32 TargetState, EVehicleClass Class, int32 TimeClass = 1);
	/** Espera típica para passar o nó vindo de In (custo da conversão na rota). */
	double TurnSeconds(const FRoadGraph& Roads, const FCityData& Data, int32 NodeIndex, FRoadEdgeId In) const;
	void SpawnServiceTrips(double Dt, const FRoadGraph& Roads, const FBuildingSet& Buildings, const FZoneGrid& Zones, const FCityData& Data);
	FRoadNodeId EndNode(const FRoadGraph& Roads, const FDirectedEdge& Step) const;
	/** Zera o cache e mede o grafo quando a versão dele muda. */
	void EnsureGraph(const FRoadGraph& Roads);
	int32 AllocateSlot();
	/** bQuiet: sem aviso ao transporte (o ônibus saiu de linha); senão o ônibus que sai da rua vira evento. */
	void Despawn(int32 Slot, bool bQuiet = false);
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
	TArray<EVehicleClass> VClass;
	/** Marca do veículo (M16): o índice do ônibus no transporte; INDEX_NONE nos outros. */
	TArray<int32> VTag;
	/** M18: até quando o veículo fica parado na cabine do pedágio, e se já passou pela cabine do trecho de agora. */
	TArray<double> VHoldUntil;
	TArray<uint8> VBoothDone;
	/** Segundos que a cabine do trecho custa a quem anda nele de From a To (no sentido), pelo valor do tempo da classe. */
	double BoothSeconds(const FCityData& Data, FRoadEdgeId Edge, uint8 Dir, double Length, double FromInDir, double ToInDir, EVehicleClass Class, int32 TimeClass) const;
	TMap<int32, FTollBooth> Booths;
	double TollToday = 0.0;
	double TollAvgDay = 0.0;
	double TollTotal = 0.0;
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
	/** M13: pedestres na faixa, pedágios, passagens por braço (fluxo do sinal) e o que cada nó vale no cálculo de rota. */
	TSet<uint64> BlockedArms;
	TMap<int32, TArray<double>> BlockedMid;
	TMap<int32, double> EdgeToll;
	TMap<uint64, int32> ArmCount;
	TMap<uint64, double> ArmFlow;
	TArray<uint8> NodeControlCache;
	TArray<double> NodeMaxSpeed;
	TMap<int32, double> ServiceCarry;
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
	/** Parte de quem mora em cada casa de Homes que tem carro (M16, pela classe). */
	TArray<double> HomeCarShare;
	/** Classe de quem mora em cada casa de Homes (M18: o valor do tempo na escolha da rota com pedágio). */
	TArray<uint8> HomeClass;
	TArray<TPair<int32, bool>> BusEvents;
	bool bBusArrived = false;
	FTransitSystem* Transit = nullptr;
	const class FCondominiums* Condos = nullptr;
	/** Condomínio de cada trecho (por índice), refeito quando a estrada ou os condomínios mudam. */
	TArray<int32> EdgeCondo;
	int64 EdgeCondoRoads = -1;
	int32 EdgeCondoVersion = -1;
	void RefreshEdgeCondos(const FRoadGraph& Roads);
	/** A viagem sorteada escolhe o modo (M16); true se ela já foi resolvida aqui (a pé, ônibus, sem modo). */
	bool ChooseMode(const FRoadGraph& Roads, const FCityData& Data, int32 Home, const FTripPoint& Dest, ETripKind Kind);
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
	TArray<int32> SearchPrev;
	int32 StateSlots = 0;
	int32 SearchCounter = 0;
	double HourOfDay = 12.0;
	double WeatherSpeed = 1.0;
};
