#pragma once

#include "CoreMinimal.h"
#include "CityCommands.h"

/**
 * Pinta (ou apaga, com Zone = INDEX_NONE) as células cujo centro cai no
 * retângulo. Prédio em célula que muda de zona some. Zonear não custa nada.
 */
class QUADRASIM_API FCmdPaintZone final : public FCityCommand
{
public:
	FCmdPaintZone(const FBox2D& InArea, int32 InZone) : Area(InArea), Zone(InZone) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

	/** Quantas células mudariam (o preview da ferramenta mostra). */
	static int32 CountChanges(const FCitySimulation& Sim, const FBox2D& Area, int32 Zone);

private:
	FBox2D Area;
	int32 Zone;
};

/** Depuração (quadra.CrescerPredios): tenta pôr até Count prédios na zona agora (INDEX_NONE = em cada zona). */
class QUADRASIM_API FCmdGrowBuildings final : public FCityCommand
{
public:
	FCmdGrowBuildings(int32 InCount, int32 InZone) : Count(InCount), Zone(InZone) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Count;
	int32 Zone;
};
