#pragma once

#include "CoreMinimal.h"

class FTerrain;
class FLandPlots;
#include "CityData.h"
#include "RoadGraph.h"

enum class ERoadAnchorKind : uint8
{
	/** Ponto solto, encaixado na grade. */
	Free,
	/** Num nó que já existe. */
	Node,
	/** No meio de um trecho que já existe (vai ser cortado). */
	Edge
};

/** Onde uma ponta da estrada nova encaixa. */
struct FRoadAnchor
{
	ERoadAnchorKind Kind = ERoadAnchorKind::Free;
	FVector2D Point = FVector2D::ZeroVector;
	FRoadNodeId Node;
	FRoadEdgeId Edge;
	double Along = 0.0;
};

/** O que o jogador pediu: pontos crus do mouse (ou do console), em metros. */
struct FRoadRequest
{
	FVector2D From = FVector2D::ZeroVector;
	FVector2D To = FVector2D::ZeroVector;
	int32 Type = 0;
	bool bCurved = false;
	FVector2D Control = FVector2D::ZeroVector;
};

/** Ponto onde a estrada nova encontra o grafo (ou começa e termina). */
struct FRoadWaypoint
{
	FVector2D Point = FVector2D::ZeroVector;
	double AlongNew = 0.0;
	/** Parâmetro da curva nova neste ponto (0 a 1). */
	double T = 0.0;
	FRoadNodeId Node;
	FRoadEdgeId SplitEdge;
	double SplitAlong = 0.0;
};

/** Resultado do planejamento: serve para o preview (pontos, custo, motivo) e para aplicar. */
struct FRoadPlan
{
	bool bOk = false;
	FText Reason;
	int32 Type = 0;
	bool bCurved = false;
	FVector2D Control = FVector2D::ZeroVector;
	FRoadAnchor Start;
	FRoadAnchor End;
	/** A estrada nova inteira, do começo ao fim. */
	TArray<FVector2D> Points;
	double Length = 0.0;
	int64 Cost = 0;
	/** Metros de ponte (sobre água ou vale); já entram no custo. */
	double BridgeLengthM = 0.0;
	TArray<FRoadWaypoint> Waypoints;
};

/**
 * Regras de colocação de estrada. Puro: lê o grafo e os dados e diz o que
 * aconteceria. O preview da ferramenta e o comando usam o mesmo Plan, então o
 * que aparece na tela é o que vale ao confirmar.
 */
class QUADRASIM_API FRoadPlanner
{
public:
	/** Encaixa um ponto: nó perto, depois trecho perto, depois a grade. */
	static FRoadAnchor Snap(const FRoadGraph& Graph, const FCityData& Data, const FVector2D& Point);
	/** Terrain nulo ou plano: estrada no plano, como antes do M7. */
	/** Plots nulo ou com tudo seu: estrada em qualquer lugar do mapa. */
	static FRoadPlan Plan(const FRoadGraph& Graph, const FCityData& Data, const FRoadRequest& Request, const FTerrain* Terrain = nullptr, const FLandPlots* Plots = nullptr);
	/** Aplica um plano válido feito sobre o mesmo estado do grafo. */
	static void Apply(FRoadGraph& Graph, const FCityData& Data, const FRoadPlan& ToApply);
	static int64 CostOf(const FRoadType& Type, double LengthM);
};
