#include "TransitCommands.h"
#include "CitySimulation.h"
#include "RoadGeometry.h"

#define LOCTEXT_NAMESPACE "Quadra.Onibus"

namespace
{
	FCommandResult TransitDisabled()
	{
		return FCommandResult::Fail(LOCTEXT("SemOnibus", "esta partida não tem ônibus"));
	}
}

bool FCmdPlaceBusStop::Locate(const FCitySimulation& Sim, const FVector2D& At, FRoadEdgeId& OutEdge, double& OutAlongA, int8& OutSide, FText& OutReason)
{
	const FCityData& Data = Sim.GetData();
	const FRoadGraph& Roads = Sim.GetRoads();
	double Distance = 0.0;
	OutEdge = Roads.FindNearestEdge(At, Data.Roads.MaxWidthM() * 0.5 + 6.0, &OutAlongA, &Distance);
	if (!OutEdge.IsSet())
	{
		OutReason = LOCTEXT("PontoSemRua", "aponte para a calçada de uma rua");
		return false;
	}
	const FRoadEdge& E = Roads.GetEdge(OutEdge);
	if (Data.Roads.Types.IsValidIndex(E.Type))
	{
		const FRoadType& Type = Data.Roads.Types[E.Type];
		if (!Type.Allows(EVehicleClass::Bus) || !Type.bSidewalk || !Type.bPlayerBuildable)
		{
			OutReason = LOCTEXT("PontoViaErrada", "ônibus não para nesta via (precisa de calçada e de ônibus passando)");
			return false;
		}
	}
	// Longe das pontas: o ônibus para no meio do quarteirão, não dentro do cruzamento.
	const double Margin = FMath::Min(12.0, E.Length * 0.3);
	OutAlongA = FMath::Clamp(OutAlongA, Margin, E.Length - Margin);
	const RoadGeometry::FPolylinePoint P = RoadGeometry::PointAt(E.Points, OutAlongA);
	OutSide = FVector2D::CrossProduct(P.Tangent, At - P.Point) < 0.0 ? 1 : -1;
	if (Sim.GetTransit().FindStopNear(P.Point, MinSpacingM) != INDEX_NONE)
	{
		OutReason = LOCTEXT("PontoPerto", "já tem um ponto aqui perto");
		return false;
	}
	return true;
}

FCommandResult FCmdPlaceBusStop::Validate(const FCitySimulation& Sim) const
{
	if (!FTransitSystem::IsEnabled(Sim.GetData()))
	{
		return TransitDisabled();
	}
	FRoadEdgeId Edge;
	double Along = 0.0;
	int8 Side = 1;
	FText Reason;
	if (!Locate(Sim, Point, Edge, Along, Side, Reason))
	{
		return FCommandResult::Fail(Reason);
	}
	return FCommandResult::Ok(FMath::RoundToInt64(Sim.GetData().Traffic.Bus.StopCost));
}

void FCmdPlaceBusStop::Apply(FCitySimulation& Sim) const
{
	FRoadEdgeId Edge;
	double Along = 0.0;
	int8 Side = 1;
	FText Reason;
	if (Locate(Sim, Point, Edge, Along, Side, Reason))
	{
		Sim.GetTransitMutable().AddStop(Sim.GetRoads(), Edge, Along, Side);
	}
}

FCommandResult FCmdRemoveBusStop::Validate(const FCitySimulation& Sim) const
{
	return Sim.GetTransit().IsStopAlive(Stop) ? FCommandResult::Ok(0) : FCommandResult::Fail(LOCTEXT("PontoSumiu", "o ponto não existe mais"));
}

void FCmdRemoveBusStop::Apply(FCitySimulation& Sim) const
{
	Sim.GetTransitMutable().RemoveStop(Stop, Sim.GetTrafficMutable(), Sim.GetData());
}

int32 FCmdCreateBusLine::FindDepot(const FCitySimulation& Sim, const FVector2D& Near)
{
	int32 Best = INDEX_NONE;
	double BestDist = TNumericLimits<double>::Max();
	Sim.GetBuildings().ForEach([&](int32 Index, const FBuilding& B)
	{
		if (B.IsPublic() && !B.bAbandoned && Sim.GetData().Services.Types[B.PublicType].bBusDepot)
		{
			const double D = FVector2D::DistSquared(B.Center, Near);
			if (D < BestDist)
			{
				Best = Index;
				BestDist = D;
			}
		}
	});
	return Best;
}

FCommandResult FCmdCreateBusLine::Validate(const FCitySimulation& Sim) const
{
	const FCityData& Data = Sim.GetData();
	if (!FTransitSystem::IsEnabled(Data))
	{
		return TransitDisabled();
	}
	const FBusConfig& B = Data.Traffic.Bus;
	const FTransitSystem& Transit = Sim.GetTransit();
	if (Stops.Num() < 2)
	{
		return FCommandResult::Fail(LOCTEXT("LinhaCurta", "a linha precisa de pelo menos dois pontos"));
	}
	if (Stops.Num() > B.MaxStopsPerLine)
	{
		return FCommandResult::Fail(FText::Format(LOCTEXT("LinhaLonga", "a linha tem no máximo {0} pontos"), B.MaxStopsPerLine));
	}
	TSet<int32> Seen;
	for (const int32 Stop : Stops)
	{
		if (!Transit.IsStopAlive(Stop))
		{
			return FCommandResult::Fail(LOCTEXT("LinhaPontoSumiu", "um dos pontos não existe mais"));
		}
		bool bAgain = false;
		Seen.Add(Stop, &bAgain);
		if (bAgain)
		{
			return FCommandResult::Fail(LOCTEXT("LinhaPontoRepetido", "a linha passa uma vez só por cada ponto (ela já faz ida e volta)"));
		}
	}
	if (Buses < 1 || Buses > B.MaxBusesPerLine)
	{
		return FCommandResult::Fail(FText::Format(LOCTEXT("OnibusFora", "a linha tem de 1 a {0} ônibus"), B.MaxBusesPerLine));
	}
	const int32 Depot = FindDepot(Sim, Transit.GetStop(Stops[0]).Point);
	if (Depot == INDEX_NONE)
	{
		return FCommandResult::Fail(LOCTEXT("SemGaragem", "falta uma garagem de ônibus na cidade"));
	}
	const double Room = Data.Services.Types[Sim.GetBuildings().Get(Depot).PublicType].Capacity - Transit.BusesAtDepot(Depot);
	if (Buses > Room)
	{
		return FCommandResult::Fail(FText::Format(LOCTEXT("GaragemCheia", "a garagem mais perto só cabe mais {0} ônibus"), FMath::Max(0, FMath::FloorToInt32(Room))));
	}
	return FCommandResult::Ok(FMath::RoundToInt64(B.LineCost));
}

void FCmdCreateBusLine::Apply(FCitySimulation& Sim) const
{
	const int32 Depot = FindDepot(Sim, Sim.GetTransit().GetStop(Stops[0]).Point);
	Sim.GetTransitMutable().AddLine(Stops, Depot, Buses);
}

FCommandResult FCmdSetLineBuses::Validate(const FCitySimulation& Sim) const
{
	const FTransitSystem& Transit = Sim.GetTransit();
	if (!Transit.IsLineAlive(Line))
	{
		return FCommandResult::Fail(LOCTEXT("LinhaSumiu", "a linha não existe mais"));
	}
	const FBusConfig& B = Sim.GetData().Traffic.Bus;
	if (Buses < 1 || Buses > B.MaxBusesPerLine)
	{
		return FCommandResult::Fail(FText::Format(LOCTEXT("OnibusFora", "a linha tem de 1 a {0} ônibus"), B.MaxBusesPerLine));
	}
	const int32 Depot = Transit.GetLine(Line).Depot;
	if (Sim.GetBuildings().IsAlive(Depot) && Sim.GetBuildings().Get(Depot).IsPublic())
	{
		const double Room = Sim.GetData().Services.Types[Sim.GetBuildings().Get(Depot).PublicType].Capacity - Transit.BusesAtDepot(Depot) + Transit.GetLine(Line).WantedBuses;
		if (Buses > Room)
		{
			return FCommandResult::Fail(FText::Format(LOCTEXT("GaragemCheiaLinha", "a garagem da linha só cabe {0} ônibus dela"), FMath::Max(0, FMath::FloorToInt32(Room))));
		}
	}
	// O ônibus custa por mês, não na hora.
	return FCommandResult::Ok(0);
}

void FCmdSetLineBuses::Apply(FCitySimulation& Sim) const
{
	Sim.GetTransitMutable().SetWantedBuses(Line, Buses);
}

FCommandResult FCmdRemoveBusLine::Validate(const FCitySimulation& Sim) const
{
	return Sim.GetTransit().IsLineAlive(Line) ? FCommandResult::Ok(0) : FCommandResult::Fail(LOCTEXT("LinhaSumiu", "a linha não existe mais"));
}

void FCmdRemoveBusLine::Apply(FCitySimulation& Sim) const
{
	Sim.GetTransitMutable().RemoveLine(Line, Sim.GetTrafficMutable(), Sim.GetData());
}

#undef LOCTEXT_NAMESPACE
