#pragma once

#include "CoreMinimal.h"

/** Jeito de crescer de uma espécie de árvore (M11). */
enum class ETreeForm : uint8
{
	/** Galhos que se dividem a cada nível (copa redonda, como ipê e mangueira). */
	Branching,
	/** Tronco reto e andares de galhos que encurtam para cima (copa em cone). */
	Conifer,
	/** Tronco curvo sem galho e um leque de folhas compridas no alto. */
	Palm
};

/** Parâmetros de uma espécie, do visual.json. Metros e graus. */
struct FTreeSpecies
{
	FString Id;
	ETreeForm Form = ETreeForm::Branching;
	double HeightM = 10.0;
	double TrunkRadiusM = 0.25;
	/** Níveis de divisão (galhos) ou andares (conífera, dobrados). */
	int32 Depth = 4;
	int32 Children = 3;
	double AngleDeg = 35.0;
	double LengthRatio = 0.72;
	double LeafSizeM = 1.6;
	int32 LeavesPerTip = 2;
	/** Quanto o galho procura o céu (0 a 1). */
	double Upward = 0.3;
};

/** Um pedaço de galho ou de tronco: tronco de cone entre dois pontos. */
struct FTreeBranch
{
	FVector Start = FVector::ZeroVector;
	FVector End = FVector::ZeroVector;
	float StartRadius = 0.1f;
	float EndRadius = 0.1f;
	/** 0 = tronco; sobe a cada divisão. */
	uint8 Depth = 0;
};

/** Cartão de folhas: um retângulo com a textura de folhas, visto dos dois lados. */
struct FTreeLeaf
{
	FVector Center = FVector::ZeroVector;
	FVector Normal = FVector::ForwardVector;
	/** O "para cima" da textura no cartão. */
	FVector Up = FVector::UpVector;
	FVector2D Size = FVector2D(1.0, 1.0);
	/** Região da textura: 0 tufo de folhas, 3 folha de palmeira. */
	uint8 Region = 0;
};

struct FTreeModel
{
	TArray<FTreeBranch> Branches;
	TArray<FTreeLeaf> Leaves;
	/** Caixa da copa (só as folhas), para o cartão cruzado de longe. */
	FBox Crown = FBox(ForceInit);
	double HeightM = 0.0;
};

/**
 * Gerador procedural de árvores (M11). Um L-system simples: cada galho vira
 * filhos girados em volta dele, mais curtos e finos, até o nível das folhas;
 * conífera e palmeira têm regra própria. A mesma espécie com a mesma semente
 * dá a mesma árvore; não depende da engine.
 */
class QUADRASIM_API FTreeGenerator
{
public:
	static bool ParseForm(const FString& Text, ETreeForm& Out);
	static void Generate(const FTreeSpecies& Species, uint32 Seed, FTreeModel& Out);
	/** Impressão digital (posições no milímetro): mesma semente, mesmo hash. */
	static uint32 Hash(const FTreeModel& Model);
};
