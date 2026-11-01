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
	if (Sim.GetData().Roads.Types.IsValidIndex(Request.Type) && !Sim.IsUnlocked(EUnlockKind::Road, Request.Type))
	{
		const FRoadType& Type = Sim.GetData().Roads.Types[Request.Type];
		return FCommandResult::Fail(FText::Format(LOCTEXT("TipoBloqueado", "{0}: {1}"), QuadraText::Name(TEXT("estradas"), Type.Id, Type.Name),
			Sim.UnlockReason(EUnlockKind::Road, Request.Type)));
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

int64 FCmdConvertRoad::CostOf(const FCitySimulation& Sim, FRoadEdgeId InEdge, int32 InType)
{
	const FRoadsConfig& Config = Sim.GetData().Roads;
	if (!Sim.GetRoads().IsAlive(InEdge) || !Config.Types.IsValidIndex(InType))
	{
		return 0;
	}
	const double Length = Sim.GetRoads().GetEdge(InEdge).Length;
	return FMath::Max<int64>(0, FMath::RoundToInt64(FRoadPlanner::CostOf(Config.Types[InType], Length)) - FCmdDemolishRoad::RefundOf(Sim, InEdge));
}

FString FCmdConvertRoad::Describe() const
{
	return FString::Printf(TEXT("converter trecho %d para o tipo %d"), Edge.Index, Type);
}

FCommandResult FCmdConvertRoad::Validate(const FCitySimulation& Sim) const
{
	const FRoadsConfig& Config = Sim.GetData().Roads;
	if (!Sim.GetRoads().IsAlive(Edge))
	{
		return FCommandResult::Fail(LOCTEXT("TrechoSumiu", "o trecho não existe mais"));
	}
	if (!Config.Types.IsValidIndex(Type))
	{
		return FCommandResult::Fail(LOCTEXT("TipoNaoExiste", "esse tipo de via não existe"));
	}
	const FRoadEdge& E = Sim.GetRoads().GetEdge(Edge);
	if (Config.Types.IsValidIndex(E.Type) && !Config.Types[E.Type].bPlayerBuildable)
	{
		return FCommandResult::Fail(LOCTEXT("RodoviaNaoConverte", "a rodovia de fora não pode ser convertida"));
	}
	if (!Config.Types[Type].bPlayerBuildable)
	{
		return FCommandResult::Fail(LOCTEXT("NaoDoJogador", "esse tipo de via não é construído pela cidade"));
	}
	if (!Sim.IsUnlocked(EUnlockKind::Road, Type))
	{
		return FCommandResult::Fail(FText::Format(LOCTEXT("TipoBloqueado", "{0}: {1}"), QuadraText::Name(TEXT("estradas"), Config.Types[Type].Id, Config.Types[Type].Name),
			Sim.UnlockReason(EUnlockKind::Road, Type)));
	}
	if (E.Type == Type)
	{
		return FCommandResult::Fail(LOCTEXT("JaEDesseTipo", "o trecho já é desse tipo"));
	}
	// A rampa do tipo novo: a mesma conta de subida do planejador, entre as pontas.
	const double Rise = FMath::Abs(Sim.GetTerrain().HeightAt(Sim.GetRoads().GetNode(E.B).Position) - Sim.GetTerrain().HeightAt(Sim.GetRoads().GetNode(E.A).Position));
	if (E.Length > 0.0 && Rise / E.Length > Config.Types[Type].MaxGrade)
	{
		return FCommandResult::Fail(LOCTEXT("RampaDemais", "subida forte demais para esse tipo de via"));
	}
	return FCommandResult::Ok(CostOf(Sim, Edge, Type));
}

void FCmdConvertRoad::Apply(FCitySimulation& Sim) const
{
	const FRoadsConfig& Config = Sim.GetData().Roads;
	const FRoadEdge& E = Sim.GetRoads().GetEdge(Edge);
	const FRoadType& Old = Config.Types[E.Type];
	const FRoadType& New = Config.Types[Type];
	const double Delta = (New.WidthM - Old.WidthM) * 0.5;
	if (!FMath::IsNearlyZero(Delta))
	{
		Sim.GetZonesMutable().ShiftOnNextSync(Edge, Delta);
		Sim.GetBuildingsMutable().ShiftFrontedBy(Sim.GetZones(), Edge, Delta);
	}
	const ERoadOneway Oneway = New.bOneway ? (E.Oneway == ERoadOneway::Both ? ERoadOneway::AtoB : E.Oneway) : ERoadOneway::Both;
	const double Reach = Config.MaxWidthM() * 0.5 + Sim.GetData().Zones.MaxDepthCells * Sim.GetData().General.CellSizeM;
	UE_LOG(LogRoads, Log, TEXT("Estrada: trecho %d de %s para %s (%.0f m)"), Edge.Index, *Old.Id, *New.Id, E.Length);
	Sim.GetRoadsMutable().SetType(Edge, Type, Oneway, Reach);
}

#undef LOCTEXT_NAMESPACE
