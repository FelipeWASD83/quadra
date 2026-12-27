#pragma once

#include "CoreMinimal.h"
#include "RoadGraph.h"

/**
 * Distância andando pela rede de estradas (M15): os serviços e, desde o M17, a
 * matrícula nas escolas usam a mesma conta.
 */
namespace RoadReach
{
	/** Distância pela estrada de um ponto (com frente para Start) até cada nó; para além de MaxDistance. */
	QUADRASIM_API void NodeDistances(const FRoadGraph& Roads, FRoadEdgeId Start, const FVector2D& From, int32 NodeSlots, TArray<double>& OutDistance,
		double MaxDistance = TNumericLimits<double>::Max());

	/** Do ponto de partida (trecho e centro) até um prédio (trecho e centro), pelas distâncias dos nós; Max se não chega. */
	QUADRASIM_API double DistanceTo(const FRoadGraph& Roads, const TArray<double>& NodeDistance, FRoadEdgeId StartEdge, const FVector2D& StartCenter,
		FRoadEdgeId Edge, const FVector2D& Center);

	/** Access of a place to the network: the two ends of its edge and the straight distance to each. Built once, used against every origin. */
	struct FAccess
	{
		FRoadEdgeId Edge;
		FVector2D Center = FVector2D::ZeroVector;
		int32 Nodes[2] = { INDEX_NONE, INDEX_NONE };
		double ToNode[2] = { 0.0, 0.0 };
	};
	/** The edge must be alive. */
	QUADRASIM_API FAccess AccessOf(const FRoadGraph& Roads, FRoadEdgeId Edge, const FVector2D& Center);

	/** Same answer as the version above, without reading the graph. Max when it does not arrive (Max plus a street is still Max). */
	inline double DistanceTo(const TArray<double>& NodeDistance, FRoadEdgeId StartEdge, const FVector2D& StartCenter, const FAccess& To)
	{
		if (To.Edge == StartEdge)
		{
			return FVector2D::Distance(StartCenter, To.Center);
		}
		return FMath::Min(NodeDistance[To.Nodes[0]] + To.ToNode[0], NodeDistance[To.Nodes[1]] + To.ToNode[1]);
	}

	/** Changes whenever the network that the distances walk on changes (nodes, ends and lengths). */
	QUADRASIM_API uint64 NetworkHash(const FRoadGraph& Roads);

	/** Quantos índices de nó o grafo usa (o tamanho das listas de distância). */
	QUADRASIM_API int32 NodeSlots(const FRoadGraph& Roads);
}
