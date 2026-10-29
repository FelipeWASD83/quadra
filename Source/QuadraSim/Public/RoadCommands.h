#pragma once

#include "CoreMinimal.h"
#include "CityCommands.h"
#include "RoadPlanner.h"

/** Constrói uma estrada. Validate e Apply planejam de novo sobre o estado atual. */
class QUADRASIM_API FCmdBuildRoad final : public FCityCommand
{
public:
	explicit FCmdBuildRoad(const FRoadRequest& InRequest) : Request(InRequest) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	FRoadRequest Request;
};

/** Demole um trecho e devolve parte do custo (reembolso_demolicao). */
class QUADRASIM_API FCmdDemolishRoad final : public FCityCommand
{
public:
	explicit FCmdDemolishRoad(FRoadEdgeId InEdge) : Edge(InEdge) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

	/** Quanto volta para o caixa ao demolir este trecho. */
	static int64 RefundOf(const FCitySimulation& Sim, FRoadEdgeId Edge);

private:
	FRoadEdgeId Edge;
};
