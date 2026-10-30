#pragma once

#include "CoreMinimal.h"
#include "CityData.h"
#include "RoadGraph.h"
#include "Math/RandomStream.h"

class FBuildingSet;
class FTrafficSystem;
class FZoneGrid;

/** Um pedaço da caminhada: um trecho num sentido, de uma posição a outra, e o que atravessa no fim. */
struct FWalkLeg
{
	FRoadEdgeId Edge;
	uint8 Dir = 0;
	/** Posições medidas no sentido da caminhada. */
	double From = 0.0;
	double To = 0.0;
	/** Atravessa no fim: nada, um braço de cruzamento (trecho e ponta) ou a faixa do meio deste trecho. */
	enum class ECross : uint8 { None, Arm, Mid } Cross = ECross::None;
	FRoadEdgeId CrossEdge;
	bool bCrossAtA = false;
	FRoadNodeId CrossNode;
	double CrossAlongA = 0.0;

	friend FArchive& operator<<(FArchive& Ar, FWalkLeg& Leg)
	{
		uint8 Cross = static_cast<uint8>(Leg.Cross);
		Ar << Leg.Edge << Leg.Dir << Leg.From << Leg.To << Cross << Leg.CrossEdge << Leg.bCrossAtA << Leg.CrossNode << Leg.CrossAlongA;
		Leg.Cross = static_cast<ECross>(FMath::Min<uint8>(Cross, 2));
		return Ar;
	}
};

struct FPedestrianStats
{
	int32 Agents = 0;
	int64 Spawned = 0;
	int64 Arrived = 0;
	int64 NoWalk = 0;
	int64 Crossings = 0;
	double LastStepMs = 0.0;
};

/**
 * Pedestres (M13), em arrays como o trânsito: cada agente é um grupo de
 * pessoas (trafego.json, pedestres) que anda pela calçada do lado direito de
 * quem anda e atravessa nos cruzamentos. Rua local se atravessa em qualquer
 * cruzamento; avenida e maior só com faixa ou sinal (no sinal, espera o braço
 * fechar). Quem atravessa bloqueia o braço (ou a faixa do meio): o carro não
 * passa (DESIGN.md, seção 23). Viagens curtas, de casa até o comércio perto.
 */
class QUADRASIM_API FPedestrianSystem
{
public:
	void Reset(int32 Seed);
	/** Um passo: cria as viagens a pé da população, anda, atravessa, e monta os bloqueios para o trânsito. */
	void Step(double Dt, const FRoadGraph& Roads, const FBuildingSet& Buildings, const FZoneGrid& Zones, const FCityData& Data,
		const FTrafficSystem& Traffic, int64 Residents, double HourOfDay);
	/**
	 * Caminho a pé de um ponto de um trecho a outro (posições de A para B), pelas calçadas, só por
	 * travessias permitidas. Vazio se não há. Público para os testes e o console.
	 */
	TArray<FWalkLeg> FindWalk(const FRoadGraph& Roads, const FCityData& Data, const FTrafficSystem* Traffic, FRoadEdgeId From, double FromAlongA,
		FRoadEdgeId To, double ToAlongA, bool bToOtherSide = false) const;
	/** Põe um grupo andando; INDEX_NONE se não há caminho ou passou do teto. */
	int32 Spawn(const FRoadGraph& Roads, const FCityData& Data, const FTrafficSystem* Traffic, FRoadEdgeId From, double FromAlongA, FRoadEdgeId To, double ToAlongA,
		bool bToOtherSide = false);
	/** quadra.Pedestres: caminhadas de teste entre pontos sorteados perto uns dos outros. */
	int32 SpawnRandom(int32 Count, const FRoadGraph& Roads, const FCityData& Data, const FTrafficSystem* Traffic);

	/** Braços e faixas do meio com gente atravessando neste passo (o trânsito lê). */
	TSet<uint64> GetBlockedArms() const { return BlockedArms; }
	TMap<int32, TArray<double>> GetBlockedMid() const { return BlockedMid; }
	/** O braço pode ser atravessado a pé (rua local, faixa ou sinal)? */
	static bool CanCross(const FRoadGraph& Roads, const FCityData& Data, FRoadNodeId Node, FRoadEdgeId Arm);

	const FPedestrianStats& GetStats() const { return Stats; }
	int32 Num() const { return Stats.Agents; }

	struct FView
	{
		FVector2D PrevXY;
		FVector2D XY;
		float YawDeg;
		/** Metros andados (o passo da animação). */
		double Walked;
		int32 Group;
		bool bCrossing;
		/** Trecho onde está (o desenho pega a altura da ponte por ele). */
		FRoadEdgeId Edge;
	};
	int32 GetSlotCount() const { return Alive.Num(); }
	bool IsAlive(int32 Slot) const { return Alive.IsValidIndex(Slot) && Alive[Slot]; }
	FView GetView(int32 Slot) const;

	void WriteState(FArchive& Ar) const;
	void SerializeSave(FArchive& Ar);

private:
	int32 AllocateSlot();
	void Despawn(int32 Slot);
	void RebuildPoints(const FRoadGraph& Roads, const FBuildingSet& Buildings, const FZoneGrid& Zones, const FCityData& Data);
	FVector2D PositionOf(const FRoadGraph& Roads, const FCityData& Data, int32 Slot, float& OutYaw) const;
	/** Segundos para atravessar o braço e a espera típica antes (para o custo do caminho). */
	static double CrossSeconds(const FRoadGraph& Roads, const FCityData& Data, FRoadNodeId Node, FRoadEdgeId Arm);

	TArray<bool> Alive;
	TArray<TArray<FWalkLeg>> Legs;
	TArray<int32> LegIndex;
	TArray<double> Pos;
	/** 0 andando, 1 esperando para atravessar, 2 atravessando. */
	TArray<uint8> State;
	TArray<double> Timer;
	TArray<double> Walked;
	TArray<double> Age;
	TArray<FVector2D> PrevXY;
	TArray<FVector2D> XY;
	TArray<float> Yaw;
	TArray<int32> FreeSlots;

	/** Casas e comércio com o trecho da frente e o lado da rua (1 à direita de A para B, -1 à esquerda). */
	struct FPoint
	{
		FRoadEdgeId Edge;
		double AlongA = 0.0;
		int8 Side = 1;
		FVector2D Where = FVector2D::ZeroVector;
		double Weight = 0.0;

		friend FArchive& operator<<(FArchive& Ar, FPoint& P) { Ar << P.Edge << P.AlongA << P.Side << P.Where << P.Weight; return Ar; }
	};
	TArray<FPoint> Homes;
	TArray<FPoint> Shops;
	TArray<double> HomeWeights;
	/** Comércio por quadrado de MaxWalkM de lado, para achar o mais perto sem olhar a cidade toda. */
	TMap<FIntPoint, TArray<int32>> ShopCells;
	double PointsClock = TNumericLimits<double>::Max();
	double TripCarry = 0.0;

	TSet<uint64> BlockedArms;
	TMap<int32, TArray<double>> BlockedMid;
	FRandomStream Random;
	FPedestrianStats Stats;
};
