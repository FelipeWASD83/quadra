#pragma once

#include "CoreMinimal.h"

class FTerrain;
struct FRoadRules;
struct FRoadType;

/** Um ponto do perfil: posição no plano, chão embaixo e altura do tabuleiro. */
struct FRoadProfileSample
{
	/** Metros desde o começo da polilinha. */
	double S = 0.0;
	FVector2D Point = FVector2D::ZeroVector;
	/** Chão, ou a superfície da água por cima dele, no eixo. */
	double Ground = 0.0;
	/** O mais alto entre o eixo e as duas bordas: o tabuleiro não fica abaixo disto (o terreno não atravessa o asfalto). */
	double GroundMax = 0.0;
	double Deck = 0.0;
	bool bWater = false;
	bool bBridge = false;
};

/**
 * Estrada sobre o relevo. A estrada continua sendo um grafo no plano; a
 * altura é função pura dos pontos e do terreno, e o planejador, a malha e os
 * carros usam a mesma função. O tabuleiro segue o chão suavizado, respeita a
 * rampa máxima do tipo, passa por cima da água com folga e vira ponte onde
 * fica alto demais sobre o chão. As pontas ficam no platô do nó, e o
 * tabuleiro nunca fica abaixo do chão na largura toda (só sobe: aterro).
 */
struct QUADRASIM_API FRoadProfile
{
	TArray<FRoadProfileSample> Samples;
	double Length = 0.0;
	double BridgeLengthM = 0.0;
	double LongestBridgeM = 0.0;
	double TallestBridgeM = 0.0;
	/** O chão passa mais alto que o tabuleiro do que isto (corte), em metros. */
	double DeepestCutM = 0.0;
	/** A rampa que as pontas pedem não cabe no comprimento. */
	bool bEndsTooSteep = false;
	bool bEndOnWater = false;

	/** Tabuleiro na distância S (interpolado). */
	double DeckAt(double S) const;
	bool IsBridgeAt(double S) const;

	static FRoadProfile Build(const TArray<FVector2D>& Points, const FTerrain& Terrain, const FRoadRules& Rules, const FRoadType& Type);
	/** Altura do nó: o ponto mais alto do platô em volta dele. Só depende da posição, então todo trecho que chega concorda. */
	static double NodeHeight(const FTerrain& Terrain, const FVector2D& Point, const FRoadRules& Rules);
};
