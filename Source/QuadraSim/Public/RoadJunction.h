#pragma once

#include "CoreMinimal.h"
#include "RoadGraph.h"

struct FRoadsConfig;
struct FRoadRules;

/**
 * Tamanho do cruzamento no chão: até onde os trechos recuam do nó e o anel da
 * rotatória. A malha da estrada e as faixas de zona usam a mesma conta, senão
 * célula de zona nasce em cima do asfalto do anel.
 */
namespace RoadJunction
{
	/** Raio da ilha da rotatória (P, M, G), do estradas.json; zero fora de rotatória. */
	QUADRASIM_API double IslandRadiusM(const FRoadRules& Rules, ENodeControl Control);

	/** Quanto cada trecho recua do nó para dar lugar ao polígono do cruzamento (0 = reta ou ponta solta). */
	QUADRASIM_API double TrimAt(const FRoadGraph& Graph, const FRoadsConfig& Roads, FRoadNodeId Node);

	/** Raio do asfalto da rotatória (o anel inteiro, até os cantos dos trechos); zero fora de rotatória. */
	QUADRASIM_API double RoundaboutOuterM(const FRoadGraph& Graph, const FRoadsConfig& Roads, FRoadNodeId Node);
}
