#include "RoadCommands.h"
#include "CitySimulation.h"
#include "QuadraSimLog.h"
#include "QuadraText.h"

#define LOCTEXT_NAMESPACE "Quadra.Estradas"

FString FCmdBuildRoad::Describe() const
{
	return FString::Printf(TEXT("estrada de (%.0f, %.0f) a (%.0f, %.0f)%s"), Request.From.X, Request.From.Y, Request.To.X, Request.To.Y, Request.bCurved ? TEXT(" em curva") : TEXT(""));
}

FCommandResult FCmdBuildRoad::Validate(const FCitySimulation& Sim) const
{
	if (Sim.GetData().Roads.Types.IsValidIndex(Request.Type) && !Sim.GetData().Roads.Types[Request.Type].bPlayerBuildable)
	{
		return FCommandResult::Fail(LOCTEXT("NaoDoJogador", "esse tipo de via não é construído pela cidade"));
	}
	if (Sim.GetData().Roads.Types.IsValidIndex(Request.Type) && !Sim.GetProgression().IsRoadUnlocked(Sim.GetData(), Request.Type))
	{
		const FRoadType& Type = Sim.GetData().Roads.Types[Request.Type];
		return FCommandResult::Fail(FText::Format(LOCTEXT("TipoBloqueado", "{0}: {1}"), QuadraText::Name(TEXT("estradas"), Type.Id, Type.Name),
			FProgression::LockedReason(Sim.GetData(), Sim.GetData().Progression.RoadMilestone[Request.Type])));
	}
	const FRoadPlan Plan = FRoadPlanner::Plan(Sim.GetRoads(), Sim.GetData(), Request, &Sim.GetTerrain(), &Sim.GetPlots());
	return Plan.bOk ? FCommandResult::Ok(Plan.Cost) : FCommandResult::Fail(Plan.Reason);
}

void FCmdBuildRoad::Apply(FCitySimulation& Sim) const
{
	const FRoadPlan Plan = FRoadPlanner::Plan(Sim.GetRoads(), Sim.GetData(), Request, &Sim.GetTerrain(), &Sim.GetPlots());
	FRoadPlanner::Apply(Sim.GetRoadsMutable(), Sim.GetData(), Plan);
	UE_LOG(LogRoads, Log, TEXT("Estrada: %.0f m em %d trecho(s), %d cruzamento(s) no caminho"),
		Plan.Length, Plan.Waypoints.Num() - 1, FMath::Max(0, Plan.Waypoints.Num() - 2));
}

int64 FCmdDemolishRoad::RefundOf(const FCitySimulation& Sim, FRoadEdgeId InEdge)
{
	const FRoadGraph& Roads = Sim.GetRoads();
	if (!Roads.IsAlive(InEdge))
	{
		return 0;
	}
	const FRoadEdge& E = Roads.GetEdge(InEdge);
	const FRoadsConfig& Config = Sim.GetData().Roads;
	if (!Config.Types.IsValidIndex(E.Type))
	{
		return 0;
	}
	return FMath::RoundToInt64(FRoadPlanner::CostOf(Config.Types[E.Type], E.Length) * Config.Rules.DemolishRefund);
}

FString FCmdDemolishRoad::Describe() const
{
	return FString::Printf(TEXT("demolir trecho %d"), Edge.Index);
}

FCommandResult FCmdDemolishRoad::Validate(const FCitySimulation& Sim) const
{
	if (!Sim.GetRoads().IsAlive(Edge))
	{
		return FCommandResult::Fail(LOCTEXT("TrechoSumiu", "o trecho não existe mais"));
	}
	const int32 Type = Sim.GetRoads().GetEdge(Edge).Type;
	if (Sim.GetData().Roads.Types.IsValidIndex(Type) && !Sim.GetData().Roads.Types[Type].bPlayerBuildable)
	{
		return FCommandResult::Fail(LOCTEXT("RodoviaFica", "a rodovia de fora não pode ser demolida"));
	}
	// Custo negativo: o reembolso entra no caixa.
	return FCommandResult::Ok(-RefundOf(Sim, Edge));
}

void FCmdDemolishRoad::Apply(FCitySimulation& Sim) const
{
	Sim.GetRoadsMutable().RemoveEdge(Edge);
}

#undef LOCTEXT_NAMESPACE
