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

	/** Quantos índices de nó o grafo usa (o tamanho das listas de distância). */
	QUADRASIM_API int32 NodeSlots(const FRoadGraph& Roads);
}
