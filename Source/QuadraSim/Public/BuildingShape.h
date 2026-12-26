#pragma once

#include "CoreMinimal.h"

/** Forma de uma peça de prédio gerado (M11). Corpo tem janelas; o resto é sólido. */
enum class EShapeKind : uint8
{
	/** Caixa com janelas (as paredes acendem à noite). */
	Body,
	/** Caixa lisa: platibanda, toldo, chaminé quadrada, laje, faixa de plantação. */
	Solid,
	/** Prisma de telhado de duas águas: a cumeeira corre ao longo do X da peça. */
	Gable,
	/** Prisma de uma água (telhado em serra): sobe de -Y até +Y da peça. */
	Shed,
	/** Cilindro em pé (X e Y = diâmetro, Z = altura): silo, tanque, chaminé redonda, tora deitada. */
	Cylinder,
	/** Parked car (13.0): the size is the room it takes; whoever draws picks the mesh. */
	Car,
	/** Garden bush (13.0): X and Y are the width of the crown. */
	Shrub,
	Count
};

/** Papel da cor: quem desenha escolhe o tom de cada papel (parede pela zona, telhado pela paleta...). */
enum class EShapeColor : uint8
{
	Wall,
	Roof,
	Trim,
	Accent,
	Dark,
	Glass,
	Pavement,
	Crop,
	Wood,
	Metal,
	/** Clipped hedge (13.0). */
	Leaf,
	Count
};

/**
 * Uma peça no espaço do prédio, em metros: X ao longo da frente, Y para longe da
 * estrada (a frente fica em Y = -Profundidade/2), Z para cima a partir do térreo.
 */
struct QUADRASIM_API FShapePiece
{
	EShapeKind Kind = EShapeKind::Body;
	EShapeColor Color = EShapeColor::Wall;
	FVector Center = FVector::ZeroVector;
	/** Tamanho antes de girar. */
	FVector Size = FVector::OneVector;
	FRotator Rotation = FRotator::ZeroRotator;
	/** Janelas do corpo: 0 nenhuma, 1 comuns, 2 pele de vidro. */
	float Windows = 1.f;
	/** Tom dentro do papel (0..1): o mesmo em todas as peças do papel, menos plantação e madeira. */
	float Shade = 0.f;

	/** Os oito cantos já girados, para conferir limites. */
	void GetCorners(FVector OutCorners[8]) const;
	double Bottom() const;
	double Top() const;
};

struct FShapeInput
{
	/** Um de FBuildingGrammar::Styles(); estilo desconhecido vira caixa. */
	FString Style;
	int32 Level = 1;
	double WidthM = 8.0;
	double DepthM = 16.0;
	double HeightM = 6.0;
	uint32 Seed = 0;
	/** Yard, parked cars and fences around the building (13.0). */
	bool bYard = true;
};

/**
 * Gramática de forma dos prédios (M11): cada estilo divide o terreno do prédio em
 * blocos (corpo, recuo, pódio e torre, anexo, quintal) e enfeita cada um (telhado,
 * platibanda, varanda, toldo, chaminé, silo...), com as escolhas sorteadas pela
 * semente. A mesma entrada dá sempre as mesmas peças; não depende da engine.
 */
class QUADRASIM_API FBuildingGrammar
{
public:
	static const TArray<FString>& Styles();
	static bool IsStyle(const FString& Style);

	static void Generate(const FShapeInput& Input, TArray<FShapePiece>& Out);

	/** Impressão digital das peças (posição e tamanho no milímetro): mesma semente, mesmo hash. */
	static uint32 Hash(const TArray<FShapePiece>& Pieces);

	/** Semente estável de um prédio: lugar (no centímetro) e tipo. Não muda ao salvar e carregar. */
	static uint32 SeedFor(const FVector2D& CenterM, int32 TypeIndex);
};
