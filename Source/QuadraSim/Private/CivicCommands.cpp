#include "CivicCommands.h"
#include "CitySimulation.h"
#include "RoadGeometry.h"

#define LOCTEXT_NAMESPACE "Quadra.Civico"

bool FCmdToggleToll::Locate(const FCitySimulation& Sim, const FVector2D& At, FRoadEdgeId& OutEdge, double& OutAlongA, FText& OutReason)
{
	const FCityData& Data = Sim.GetData();
	double Distance = 0.0;
	OutEdge = Sim.GetRoads().FindNearestEdge(At, Data.Roads.MaxWidthM() * 0.5 + 2.0, &OutAlongA, &Distance);
	if (!OutEdge.IsSet())
	{
		OutReason = LOCTEXT("PedagioSemRua", "aponte para uma estrada");
		return false;
	}
	const FRoadEdge& E = Sim.GetRoads().GetEdge(OutEdge);
	if (Data.Roads.Types.IsValidIndex(E.Type) && !Data.Roads.Types[E.Type].Allows(EVehicleClass::Car))
	{
		OutReason = LOCTEXT("PedagioSemCarro", "carro não passa nesta via");
		return false;
	}
	// A cabine fica longe das pontas: o carro para nela depois de entrar no trecho.
	OutAlongA = FMath::Clamp(OutAlongA, FMath::Min(14.0, E.Length * 0.3), E.Length - FMath::Min(14.0, E.Length * 0.3));
	return true;
}

bool FCmdToggleToll::HasBooth(const FCitySimulation& Sim, FRoadEdgeId Edge)
{
	const FTrafficSystem::FTollBooth* Booth = Sim.GetTraffic().GetBooths().Find(Edge.Index);
	return Booth && Booth->Generation == Edge.Generation;
}

FCommandResult FCmdToggleToll::Validate(const FCitySimulation& Sim) const
{
	if (!Sim.GetData().Traffic.Toll.bEnabled)
	{
		return FCommandResult::Fail(LOCTEXT("SemPedagio", "esta partida não tem pedágio"));
	}
	FRoadEdgeId Edge;
	double Along = 0.0;
	FText Reason;
	if (!Locate(Sim, Point, Edge, Along, Reason))
	{
		return FCommandResult::Fail(Reason);
	}
	// Pôr custa a cabine; tirar não.
	return FCommandResult::Ok(HasBooth(Sim, Edge) ? 0 : FMath::RoundToInt64(Sim.GetData().Traffic.Toll.Cost));
}

void FCmdToggleToll::Apply(FCitySimulation& Sim) const
{
	FRoadEdgeId Edge;
	double Along = 0.0;
	FText Reason;
	if (Locate(Sim, Point, Edge, Along, Reason))
	{
		Sim.GetTrafficMutable().ToggleToll(Sim.GetRoads(), Edge, Along);
	}
}

FBox2D FCmdCreateCondo::Snap(const FCitySimulation& Sim, const FBox2D& Box)
{
	if (!Box.bIsValid)
	{
		return Box;
	}
	const FCityData& Data = Sim.GetData();
	const FRoadGraph& Roads = Sim.GetRoads();
	const double Reach = Data.Roads.MaxWidthM() * 0.5 + Data.Zones.MaxDepthCells * Data.General.CellSizeM;
	FBox2D Out = Box;
	// Lado 0: x mínimo, 1: x máximo, 2: y mínimo, 3: y máximo. Mede pelo meio de cada lado, na área pedida.
	for (int32 Side = 0; Side < 4; ++Side)
	{
		const bool bX = Side < 2;
		const bool bMax = Side % 2 == 1;
		const FVector2D Along = bX ? FVector2D(0.0, 1.0) : FVector2D(1.0, 0.0);
		const FVector2D Inward = bX ? FVector2D(bMax ? -1.0 : 1.0, 0.0) : FVector2D(0.0, bMax ? -1.0 : 1.0);
		const FVector2D From = bX ? FVector2D(bMax ? Box.Max.X : Box.Min.X, Box.Min.Y) : FVector2D(Box.Min.X, bMax ? Box.Max.Y : Box.Min.Y);
		const double Length = bX ? Box.GetSize().Y : Box.GetSize().X;
		// Vários pontos do lado: a rua que atravessa (a da portaria) não serve, a paralela mais perto sim.
		FRoadEdgeId Best;
		double BestDistance = TNumericLimits<double>::Max();
		RoadGeometry::FPolylinePoint P;
		for (const double T : { 0.1, 0.25, 0.4, 0.6, 0.75, 0.9 })
		{
			double AlongA = 0.0, Distance = 0.0;
			const FRoadEdgeId Near = Roads.FindNearestEdge(From + Along * (Length * T), Reach, &AlongA, &Distance);
			if (!Near.IsSet() || Distance >= BestDistance)
			{
				continue;
			}
			const RoadGeometry::FPolylinePoint Here = RoadGeometry::PointAt(Roads.GetEdge(Near).Points, AlongA);
			if (FMath::Abs(FVector2D::DotProduct(Here.Tangent, Along)) >= 0.95)
			{
				Best = Near;
				BestDistance = Distance;
				P = Here;
			}
		}
		if (!Best.IsSet())
		{
			continue;
		}
		const FRoadEdge& E = Roads.GetEdge(Best);
		const double Half = Data.Roads.Types.IsValidIndex(E.Type) ? Data.Roads.Types[E.Type].WidthM * 0.5 : 4.0;
		// A calçada de dentro: meia via mais um pouco, do lado do centro da área.
		const FVector2D Edge = P.Point + Inward * (Half + 0.3);
		if (bX)
		{
			(bMax ? Out.Max.X : Out.Min.X) = Edge.X;
		}
		else
		{
			(bMax ? Out.Max.Y : Out.Min.Y) = Edge.Y;
		}
	}
	if (Out.Min.X >= Out.Max.X || Out.Min.Y >= Out.Max.Y)
	{
		return Box;
	}
	return Out;
}

int64 FCmdCreateCondo::CostOf(const FCitySimulation& Sim, const FBox2D& Box)
{
	const FEconomyConfig& E = Sim.GetData().Economy;
	const FVector2D Size = Box.GetSize();
	return FMath::RoundToInt64(E.CondoBaseCost + 2.0 * (Size.X + Size.Y) * E.CondoWallCostPerM);
}

FCommandResult FCmdCreateCondo::Validate(const FCitySimulation& Sim) const
{
	const FEconomyConfig& E = Sim.GetData().Economy;
	if (!E.bCondos)
	{
		return FCommandResult::Fail(LOCTEXT("SemCondominio", "esta partida não tem condomínio"));
	}
	const double Cell = Sim.GetData().General.CellSizeM;
	const FBox2D Area = Snap(Sim, Box);
	if (!Area.bIsValid || Area.GetSize().X < Cell * 4.0 || Area.GetSize().Y < Cell * 4.0)
	{
		return FCommandResult::Fail(LOCTEXT("CondominioPequeno", "o condomínio precisa de pelo menos 32 m de cada lado"));
	}
	const FCondominiums& Condos = Sim.GetCondos();
	for (int32 i = 0; i < Condos.NumSlots(); ++i)
	{
		if (Condos.IsAlive(i) && Condos.Get(i).Box.Intersect(Area))
		{
			return FCommandResult::Fail(LOCTEXT("CondominioJunto", "encosta em outro condomínio"));
		}
	}
	return FCommandResult::Ok(CostOf(Sim, Area));
}

void FCmdCreateCondo::Apply(FCitySimulation& Sim) const
{
	Sim.GetCondosMutable().Add(Snap(Sim, Box), Sim.GetData().Economy.CondoDefaultFee);
	Sim.RefreshServices();
}

FCommandResult FCmdRemoveCondo::Validate(const FCitySimulation& Sim) const
{
	return Sim.GetCondos().IsAlive(Condo) ? FCommandResult::Ok(0) : FCommandResult::Fail(LOCTEXT("CondominioSumiu", "o condomínio não existe mais"));
}

void FCmdRemoveCondo::Apply(FCitySimulation& Sim) const
{
	Sim.GetCondosMutable().Remove(Condo);
	Sim.RefreshServices();
}

FCommandResult FCmdSetCondoFee::Validate(const FCitySimulation& Sim) const
{
	if (!Sim.GetCondos().IsAlive(Condo))
	{
		return FCommandResult::Fail(LOCTEXT("CondominioSumiu", "o condomínio não existe mais"));
	}
	if (Fee < 0.0 || Fee > 10000.0)
	{
		return FCommandResult::Fail(LOCTEXT("MensalidadeFora", "a mensalidade vai de 0 a 10.000"));
	}
	return FCommandResult::Ok(0);
}

void FCmdSetCondoFee::Apply(FCitySimulation& Sim) const
{
	Sim.GetCondosMutable().SetFee(Condo, Fee);
	Sim.RefreshServices();
}

#undef LOCTEXT_NAMESPACE
