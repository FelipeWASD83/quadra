#pragma once

#include "CoreMinimal.h"
#include "CityData.h"
#include "RoadGraph.h"

class FTrafficSystem;
class FBuildingSet;
class FZoneGrid;

/** Ponto de ônibus (M16): um lugar num trecho, do lado da calçada onde foi posto. */
struct FBusStop
{
	bool bAlive = false;
	FRoadEdgeId Edge;
	double AlongA = 0.0;
	/** +1: do lado direito de quem vai de A para B; -1: do outro. */
	int8 Side = 1;
	FVector2D Point = FVector2D::ZeroVector;

	friend FArchive& operator<<(FArchive& Ar, FBusStop& S) { Ar << S.bAlive << S.Edge << S.AlongA << S.Side << S.Point; return Ar; }
};

/** Um grupo de gente esperando no ponto ou dentro do ônibus, com o ponto onde desce. */
struct FBusRiders
{
	int32 ToStop = INDEX_NONE;
	/** ETripKind de quem viaja (trabalho ou compras), como byte. */
	uint8 Kind = 0;
	double People = 0.0;
	double WaitedS = 0.0;

	friend FArchive& operator<<(FArchive& Ar, FBusRiders& R) { Ar << R.ToStop << R.Kind << R.People << R.WaitedS; return Ar; }
};

/** Linha: pontos em sequência, feita em ida e volta, com a garagem de onde os ônibus saem. */
struct FBusLine
{
	bool bAlive = false;
	TArray<int32> Stops;
	int32 Depot = INDEX_NONE;
	int32 WantedBuses = 1;
	int32 Color = 0;
	/** Quem espera em cada ponto da linha (mesma ordem de Stops). */
	TArray<TArray<FBusRiders>> Waiting;
	/** O dia de hoje andando e o último dia fechado: passageiros, tarifa e lotação média ao sair do ponto. */
	double PeopleToday = 0.0;
	double FareToday = 0.0;
	double LoadSum = 0.0;
	int32 LoadSamples = 0;
	double PeopleDay = 0.0;
	double FareDay = 0.0;
	double LoadDay = 0.0;
	double LeftBehindDay = 0.0;
	double LeftBehindToday = 0.0;
	/** Média dos últimos dias (cerca de um mês): o dia de jogo é curto e o ônibus chega aos saltos. */
	double PeopleAvgDay = 0.0;
	double FareAvgDay = 0.0;

	friend FArchive& operator<<(FArchive& Ar, FBusLine& L)
	{
		Ar << L.bAlive << L.Stops << L.Depot << L.WantedBuses << L.Color << L.Waiting << L.PeopleToday << L.FareToday << L.LoadSum << L.LoadSamples;
		Ar << L.PeopleDay << L.FareDay << L.LoadDay << L.LeftBehindDay << L.LeftBehindToday << L.PeopleAvgDay << L.FareAvgDay;
		return Ar;
	}
};

/**
 * Um ônibus. Andando, é um veículo do trânsito (classe ônibus) com a rota até
 * o próximo ponto; parado no ponto ou esperando para sair, só existe aqui.
 */
struct FBus
{
	bool bAlive = false;
	int32 Line = INDEX_NONE;
	/** Posição na ida e volta da linha: vai para (ou está em) Stops[StopAt(Leg)]. */
	int32 Leg = 0;
	/** Vaga do veículo no trânsito enquanto anda; INDEX_NONE parado. */
	int32 Slot = INDEX_NONE;
	bool bAtDepot = true;
	bool bAtStop = false;
	double DwellLeftS = 0.0;
	/** Espera antes de tentar sair de novo (rua cheia ou sem caminho). */
	double RetryS = 0.0;
	double Load = 0.0;
	TArray<FBusRiders> Riders;

	friend FArchive& operator<<(FArchive& Ar, FBus& B)
	{
		Ar << B.bAlive << B.Line << B.Leg << B.Slot << B.bAtDepot << B.bAtStop << B.DwellLeftS << B.RetryS << B.Load << B.Riders;
		return Ar;
	}
};

/** A melhor linha para uma viagem: os pontos (posição na linha) e o tempo estimado de porta a porta. */
struct FTransitChoice
{
	int32 Line = INDEX_NONE;
	int32 From = INDEX_NONE;
	int32 To = INDEX_NONE;
	double Seconds = 0.0;
};

struct FTransitStats
{
	int64 Boarded = 0;
	int64 Arrived = 0;
	/** Desistiram de esperar no ponto (ônibus cheio ou demorado). */
	int64 GaveUp = 0;
	int64 Walked = 0;
	int64 ByCar = 0;
	int64 ByBus = 0;
	/** Sem carro, longe e sem ônibus: chegaram (carona, bicicleta) ou não. */
	int64 NoModeReached = 0;
	int64 NoModeLost = 0;
	/** Tarifa recebida desde o começo da partida. */
	double FareTotal = 0.0;

	friend FArchive& operator<<(FArchive& Ar, FTransitStats& S)
	{
		Ar << S.Boarded << S.Arrived << S.GaveUp << S.Walked << S.ByCar << S.ByBus << S.NoModeReached << S.NoModeLost << S.FareTotal;
		return Ar;
	}
};

/** Ônibus e linhas (DESIGN.md, seção 26). Quem sorteia a viagem é o trânsito; aqui ela espera, embarca e desce. */
class QUADRASIM_API FTransitSystem
{
public:
	void Reset();
	static bool IsEnabled(const FCityData& Data) { return Data.Traffic.Bus.bEnabled; }

	// Edição (pelos comandos).
	int32 AddStop(const FRoadGraph& Roads, FRoadEdgeId Edge, double AlongA, int8 Side);
	void RemoveStop(int32 Stop, FTrafficSystem& Traffic, const FCityData& Data);
	int32 AddLine(const TArray<int32>& StopIds, int32 Depot, int32 WantedBuses);
	void SetWantedBuses(int32 Line, int32 Count) { if (IsLineAlive(Line)) { Lines[Line].WantedBuses = Count; ++Version; } }
	void RemoveLine(int32 Line, FTrafficSystem& Traffic, const FCityData& Data);

	int32 NumStopSlots() const { return Stops.Num(); }
	int32 NumLineSlots() const { return Lines.Num(); }
	int32 NumBusSlots() const { return Buses.Num(); }
	bool IsStopAlive(int32 Stop) const { return Stops.IsValidIndex(Stop) && Stops[Stop].bAlive; }
	bool IsLineAlive(int32 Line) const { return Lines.IsValidIndex(Line) && Lines[Line].bAlive; }
	const FBusStop& GetStop(int32 Stop) const { return Stops[Stop]; }
	const FBusLine& GetLine(int32 Line) const { return Lines[Line]; }
	const FBus& GetBus(int32 Bus) const { return Buses[Bus]; }
	int32 CountLines() const;
	int32 CountStops() const;
	/** Ponto vivo mais perto, até MaxM. */
	int32 FindStopNear(const FVector2D& Point, double MaxM) const;
	/** Ônibus vivos de uma linha (rodando, parados ou saindo da garagem). */
	int32 CountBuses(int32 Line) const;
	int32 TotalBuses() const;
	/** Ônibus que uma garagem já tem (somando as linhas que saem dela). */
	int32 BusesAtDepot(int32 Depot) const;
	double WaitingAt(int32 Line) const;
	/** Ponto da ida e volta: 0..n-1 na ida, n..2n-3 na volta. */
	static int32 StopAt(int32 StopCount, int32 Leg) { return Leg < StopCount ? Leg : 2 * (StopCount - 1) - Leg; }
	static int32 LegCount(int32 StopCount) { return StopCount <= 1 ? 1 : 2 * (StopCount - 1); }
	/** Volta inteira estimada (ida e volta, com as paradas) e a frequência com os ônibus que a linha tem. */
	double LoopSeconds(int32 Line, const FCityData& Data) const;
	double HeadwaySeconds(int32 Line, const FCityData& Data) const;

	/** A melhor linha para ir de From a To, com caminhada, espera e tempo a bordo; false se nenhuma serve. */
	bool ChooseBus(const FVector2D& From, const FVector2D& To, const FCityData& Data, FTransitChoice& Out) const;
	void AddWaiting(const FTransitChoice& Choice, uint8 Kind, double People);
	/** O trânsito conta como cada viagem foi (a pé, carro, ônibus, sem modo). */
	FTransitStats& GetStatsMutable() { return Stats; }
	const FTransitStats& GetStats() const { return Stats; }

	/** Um passo: estradas mudadas, ônibus que chegaram, paradas, saídas e quem desiste de esperar. */
	void Step(double Dt, const FRoadGraph& Roads, const FBuildingSet& Buildings, const FZoneGrid& Zones, const FCityData& Data, FTrafficSystem& Traffic);
	void OnNewDay();
	double GetFarePerDay() const;

	/** Desenho: cor da linha de um veículo do trânsito (pela marca do ônibus); INDEX_NONE se não é ônibus de linha. */
	int32 ColorOfBus(int32 Tag) const { return Buses.IsValidIndex(Tag) && Buses[Tag].bAlive && IsLineAlive(Buses[Tag].Line) ? Lines[Buses[Tag].Line].Color : INDEX_NONE; }
	struct FParkedBus
	{
		FVector2D XY;
		float YawDeg;
		int32 Color;
	};
	/** Ônibus parados no ponto (os que andam o trânsito desenha). */
	void GetParkedBuses(const FRoadGraph& Roads, const FCityData& Data, TArray<FParkedBus>& Out) const;
	/** Muda a cada ponto ou linha posta, tirada ou mexida (o desenho refaz). */
	int32 GetVersion() const { return Version; }

	TArray<FString> Validate(const FRoadGraph& Roads) const;
	void SerializeSave(FArchive& Ar, int32 SaveVersion = 1);

private:
	int32 SpawnBusOnRoad(int32 BusIndex, FRoadEdgeId FromEdge, double FromAlongA, const FBusStop& To, const FRoadGraph& Roads, const FCityData& Data, FTrafficSystem& Traffic);
	void ArriveAtStop(int32 BusIndex, const FCityData& Data, FTrafficSystem& Traffic);
	/** Linha mudou de forma: ônibus voltam para um ponto dela, e quem ia para ponto que sumiu desiste. */
	void ResetLineBuses(int32 Line, FTrafficSystem& Traffic, const FCityData& Data);
	void Revalidate(const FRoadGraph& Roads, FTrafficSystem& Traffic, const FCityData& Data);
	void FailRiders(TArray<FBusRiders>& Group, FTrafficSystem& Traffic, const FCityData& Data, FBusLine* Line);

	TArray<FBusStop> Stops;
	TArray<FBusLine> Lines;
	TArray<FBus> Buses;
	FTransitStats Stats;
	int32 Version = 0;
	int64 SeenRoadVersion = -1;
};
