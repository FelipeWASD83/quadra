#pragma once

#include "CoreMinimal.h"
#include "CityCommands.h"

/**
 * Põe um prédio público (usina, estação de água, delegacia...) com a frente
 * na estrada, a partir da célula que contém o ponto. As células que ele ocupa
 * perdem a zona.
 */
class QUADRASIM_API FCmdPlacePublicBuilding final : public FCityCommand
{
public:
	FCmdPlacePublicBuilding(const FVector2D& InPoint, int32 InType) : Point(InPoint), Type(InType) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

	/** As células que o prédio ocuparia; vazio, com o motivo, se não couber (a prévia da ferramenta usa). */
	static TArray<int32> FootprintAt(const FCitySimulation& Sim, const FVector2D& Point, int32 Type, FString& OutReason);

private:
	FVector2D Point;
	int32 Type;
};

/** Demole um prédio público e devolve parte do custo (o mesmo reembolso_demolicao das estradas). */
class QUADRASIM_API FCmdDemolishPublicBuilding final : public FCityCommand
{
public:
	explicit FCmdDemolishPublicBuilding(int32 InBuilding) : Building(InBuilding) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

	static int64 RefundOf(const FCitySimulation& Sim, int32 Building);

private:
	int32 Building;
};
