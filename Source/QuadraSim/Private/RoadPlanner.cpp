#include "RoadPlanner.h"
#include "RoadGeometry.h"
#include "RoadProfile.h"
#include "Terrain.h"
#include "LandPlots.h"
#include "QuadraSimLog.h"

#define LOCTEXT_NAMESPACE "Quadra.Estradas"

namespace
{
	/** Dois cruzamentos a menos que isso são o mesmo ponto (metros). */
	constexpr double SamePointM = 0.05;

	struct FHit
	{
		FRoadEdgeId Edge;
		double AlongNew = 0.0;
		double AlongEdge = 0.0;
		double EdgeLength = 0.0;
		FVector2D Point = FVector2D::ZeroVector;
		FVector2D TangentNew = FVector2D(1.0, 0.0);
		FVector2D TangentEdge = FVector2D(1.0, 0.0);
	};

	FRoadPlan Fail(FRoadPlan& Plan, const FText& Reason)
	{
		Plan.bOk = false;
		Plan.Reason = Reason;
		return Plan;
	}

	FVector2D SnapToGrid(const FVector2D& Point, const FGeneralConfig& General)
	{
		const double Half = General.MapSizeM() * 0.5;
		const double Cell = General.CellSizeM;
		return FVector2D(FMath::RoundToDouble((Point.X + Half) / Cell) * Cell - Half, FMath::RoundToDouble((Point.Y + Half) / Cell) * Cell - Half);
	}

	/** Nenhum trecho do nó pode sair num ângulo menor que o mínimo em relação à direção dada. */
	bool AnglesOkAtNode(const FRoadGraph& Graph, FRoadNodeId Node, const FVector2D& Direction, double MinAngle)
	{
		for (const FRoadEdgeId E : Graph.GetNode(Node).Edges)
		{
			if (RoadGeometry::DirectionAngleDeg(Direction, Graph.DirectionFrom(E, Node)) < MinAngle)
			{
				return false;
			}
		}
		return true;
	}

	bool AttachedTo(const FRoadGraph& Graph, const FRoadAnchor& Anchor, FRoadEdgeId Edge)
	{
		if (Anchor.Kind == ERoadAnchorKind::Edge)
		{
			return Anchor.Edge == Edge;
		}
		if (Anchor.Kind == ERoadAnchorKind::Node)
		{
			const FRoadEdge& E = Graph.GetEdge(Edge);
			return E.A == Anchor.Node || E.B == Anchor.Node;
		}
		return false;
	}

	FRoadWaypoint WaypointFromAnchor(const FRoadAnchor& Anchor, double AlongNew)
	{
		FRoadWaypoint Waypoint;
		Waypoint.Point = Anchor.Point;
		Waypoint.AlongNew = AlongNew;
		if (Anchor.Kind == ERoadAnchorKind::Node)
		{
			Waypoint.Node = Anchor.Node;
		}
		else if (Anchor.Kind == ERoadAnchorKind::Edge)
		{
			Waypoint.SplitEdge = Anchor.Edge;
			Waypoint.SplitAlong = Anchor.Along;
		}
		return Waypoint;
	}
}

int64 FRoadPlanner::CostOf(const FRoadType& Type, double LengthM)
{
	return FMath::RoundToInt64(Type.CostPerM * LengthM);
}

FRoadAnchor FRoadPlanner::Snap(const FRoadGraph& Graph, const FCityData& Data, const FVector2D& Point)
{
	const FRoadRules& Rules = Data.Roads.Rules;
	FRoadAnchor Anchor;

	const FRoadNodeId Node = Graph.FindNearestNode(Point, Rules.NodeSnapM);
	if (Node.IsSet())
	{
		Anchor.Kind = ERoadAnchorKind::Node;
		Anchor.Node = Node;
		Anchor.Point = Graph.GetNode(Node).Position;
		return Anchor;
	}

	double Along = 0.0;
	const FRoadEdgeId Edge = Graph.FindNearestEdge(Point, Rules.EdgeSnapM, &Along);
	if (Edge.IsSet())
	{
		const FRoadEdge& E = Graph.GetEdge(Edge);
		// Perto demais da ponta, um corte criaria um trecho curto: encaixa no nó da ponta.
		if (Along < Rules.MinLengthM || E.Length - Along < Rules.MinLengthM)
		{
			Anchor.Kind = ERoadAnchorKind::Node;
			Anchor.Node = Along < E.Length * 0.5 ? E.A : E.B;
			Anchor.Point = Graph.GetNode(Anchor.Node).Position;
			return Anchor;
		}
		Anchor.Kind = ERoadAnchorKind::Edge;
		Anchor.Edge = Edge;
		Anchor.Along = Along;
		Anchor.Point = RoadGeometry::PointAt(E.Points, Along).Point;
		return Anchor;
	}

	Anchor.Point = SnapToGrid(Point, Data.General);
	return Anchor;
}

FRoadPlan FRoadPlanner::Plan(const FRoadGraph& Graph, const FCityData& Data, const FRoadRequest& Request, const FTerrain* Terrain, const FLandPlots* Plots)
{
	FRoadPlan Result;
	const FRoadRules& Rules = Data.Roads.Rules;
	if (!Data.Roads.Types.IsValidIndex(Request.Type))
	{
		return Fail(Result, LOCTEXT("TipoDesconhecido", "tipo de estrada desconhecido"));
	}
	const FRoadType& Type = Data.Roads.Types[Request.Type];
	Result.Type = Request.Type;
	Result.bCurved = Request.bCurved;
	Result.Control = Request.Control;

	Result.Start = Snap(Graph, Data, Request.From);
	Result.End = Snap(Graph, Data, Request.To);
	if (Result.End.Kind == ERoadAnchorKind::Free && !Request.bCurved)
	{
		// Ponta solta de reta: ângulo e comprimento arredondados a partir do começo.
		FVector2D Delta = Request.To - Result.Start.Point;
		double Length = Delta.Size();
		FVector2D Direction = Length > UE_DOUBLE_SMALL_NUMBER ? Delta / Length : FVector2D(1.0, 0.0);
		if (Rules.AngleSnapDeg > 0.0)
		{
			const double Step = FMath::DegreesToRadians(Rules.AngleSnapDeg);
			const double Angle = FMath::RoundToDouble(FMath::Atan2(Direction.Y, Direction.X) / Step) * Step;
			Direction = FVector2D(FMath::Cos(Angle), FMath::Sin(Angle));
		}
		if (Rules.bRoundLength)
		{
			Length = FMath::RoundToDouble(Length / Data.General.CellSizeM) * Data.General.CellSizeM;
		}
		Result.End.Point = Result.Start.Point + Direction * Length;
	}

	if (Result.Start.Kind == ERoadAnchorKind::Node && Result.End.Kind == ERoadAnchorKind::Node && Result.Start.Node == Result.End.Node)
	{
		return Fail(Result, LOCTEXT("MesmoCruzamento", "começa e termina no mesmo cruzamento"));
	}
	if (FVector2D::Distance(Result.Start.Point, Result.End.Point) < SamePointM)
	{
		return Fail(Result, LOCTEXT("Arraste", "arraste para desenhar a estrada"));
	}

	if (Request.bCurved)
	{
		RoadGeometry::SampleQuadratic(Result.Start.Point, Request.Control, Result.End.Point, Rules.CurveSampleM, Result.Points);
	}
	else
	{
		Result.Points = { Result.Start.Point, Result.End.Point };
	}
	Result.Length = RoadGeometry::PolylineLength(Result.Points);
	Result.Cost = CostOf(Type, Result.Length);

	if (Result.Length < Rules.MinLengthM)
	{
		return Fail(Result, FText::Format(LOCTEXT("Curta", "curta demais (mínimo {0} m)"), FText::AsNumber(FMath::RoundToInt32(Rules.MinLengthM))));
	}
	if (Result.Length > Rules.MaxLengthM)
	{
		return Fail(Result, FText::Format(LOCTEXT("Longa", "longa demais (máximo {0} m)"), FText::AsNumber(FMath::RoundToInt32(Rules.MaxLengthM))));
	}
	const double Half = Data.General.MapSizeM() * 0.5;
	for (const FVector2D& P : Result.Points)
	{
		if (FMath::Abs(P.X) > Half || FMath::Abs(P.Y) > Half)
		{
			return Fail(Result, LOCTEXT("SaiDoMapa", "sai do mapa"));
		}
	}

	// Tangentes da estrada nova nas pontas, saindo do começo e saindo do fim.
	const FVector2D StartDirection = (Result.Points[1] - Result.Points[0]).GetSafeNormal();
	const FVector2D EndDirection = (Result.Points[Result.Points.Num() - 2] - Result.Points.Last()).GetSafeNormal();

	// Cruzamentos com o que já existe.
	TArray<FRoadEdgeId> Nearby;
	Graph.QueryEdges(RoadGeometry::Bounds(Result.Points, Data.Roads.MaxWidthM()), Nearby);
	TArray<FHit> Hits;
	for (const FRoadEdgeId EdgeId : Nearby)
	{
		const FRoadEdge& E = Graph.GetEdge(EdgeId);
		const bool bAtStart = AttachedTo(Graph, Result.Start, EdgeId);
		const bool bAtEnd = AttachedTo(Graph, Result.End, EdgeId);
		bool bCrossed = false;

		double WalkedNew = 0.0;
		for (int32 a = 1; a < Result.Points.Num(); ++a)
		{
			const double SegmentNew = FVector2D::Distance(Result.Points[a - 1], Result.Points[a]);
			double WalkedEdge = 0.0;
			for (int32 b = 1; b < E.Points.Num(); ++b)
			{
				const double SegmentEdge = FVector2D::Distance(E.Points[b - 1], E.Points[b]);
				RoadGeometry::FSegmentHit SegmentHit;
				const RoadGeometry::ESegmentRelation Relation = RoadGeometry::IntersectSegments(Result.Points[a - 1], Result.Points[a], E.Points[b - 1], E.Points[b], SegmentHit);
				if (Relation == RoadGeometry::ESegmentRelation::Overlap)
				{
					return Fail(Result, LOCTEXT("PorCima", "passa por cima de uma estrada"));
				}
				if (Relation == RoadGeometry::ESegmentRelation::Cross)
				{
					FHit Hit;
					Hit.Edge = EdgeId;
					Hit.AlongNew = WalkedNew + SegmentHit.Ta * SegmentNew;
					Hit.AlongEdge = WalkedEdge + SegmentHit.Tb * SegmentEdge;
					Hit.EdgeLength = E.Length;
					Hit.Point = SegmentHit.Point;
					Hit.TangentNew = (Result.Points[a] - Result.Points[a - 1]).GetSafeNormal();
					Hit.TangentEdge = (E.Points[b] - E.Points[b - 1]).GetSafeNormal();
					const bool bIsStartAttachment = bAtStart && Hit.AlongNew < SamePointM;
					const bool bIsEndAttachment = bAtEnd && Hit.AlongNew > Result.Length - SamePointM;
					// Cruzamento bem num vértice de uma das polilinhas aparece nos dois segmentos vizinhos: conta uma vez.
					const bool bDuplicate = Hits.ContainsByPredicate([&Hit](const FHit& Other)
					{
						return Other.Edge == Hit.Edge && FMath::Abs(Other.AlongNew - Hit.AlongNew) < SamePointM;
					});
					if (!bIsStartAttachment && !bIsEndAttachment && !bDuplicate)
					{
						Hits.Add(Hit);
						bCrossed = true;
					}
				}
				WalkedEdge += SegmentEdge;
			}
			WalkedNew += SegmentNew;
		}

		// Sem cruzar e sem estar presa nela: não pode correr colada.
		if (!bCrossed && !bAtStart && !bAtEnd)
		{
			const double Clearance = (Type.WidthM + Data.Roads.Types[E.Type].WidthM) * 0.5;
			if (RoadGeometry::PolylineDistance(Result.Points, E.Points) < Clearance)
			{
				return Fail(Result, LOCTEXT("Encosta", "encosta em outra estrada"));
			}
		}
	}

	Hits.Sort([](const FHit& L, const FHit& R) { return L.AlongNew < R.AlongNew; });

	Result.Waypoints.Add(WaypointFromAnchor(Result.Start, 0.0));
	for (int32 i = 0; i < Hits.Num();)
	{
		// Junta os cruzamentos no mesmo ponto (passar num nó cruza todos os trechos dele).
		int32 GroupEnd = i + 1;
		while (GroupEnd < Hits.Num() && Hits[GroupEnd].AlongNew - Hits[i].AlongNew < SamePointM)
		{
			++GroupEnd;
		}

		FRoadWaypoint Waypoint;
		Waypoint.Point = Hits[i].Point;
		Waypoint.AlongNew = Hits[i].AlongNew;
		for (int32 k = i; k < GroupEnd; ++k)
		{
			const FHit& H = Hits[k];
			const FRoadEdge& E = Graph.GetEdge(H.Edge);
			if (H.AlongEdge < SamePointM)
			{
				Waypoint.Node = E.A;
			}
			else if (H.AlongEdge > H.EdgeLength - SamePointM)
			{
				Waypoint.Node = E.B;
			}
		}

		if (Waypoint.Node.IsSet())
		{
			Waypoint.Point = Graph.GetNode(Waypoint.Node).Position;
			const FVector2D Through = Hits[i].TangentNew;
			if (!AnglesOkAtNode(Graph, Waypoint.Node, Through, Rules.MinAngleDeg) || !AnglesOkAtNode(Graph, Waypoint.Node, -Through, Rules.MinAngleDeg))
			{
				return Fail(Result, LOCTEXT("AnguloCruzamento", "ângulo muito fechado no cruzamento"));
			}
		}
		else
		{
			if (GroupEnd - i > 1)
			{
				return Fail(Result, LOCTEXT("DuasNoMesmoPonto", "cruza duas estradas no mesmo ponto"));
			}
			const FHit& H = Hits[i];
			if (H.AlongEdge < Rules.MinLengthM || H.EdgeLength - H.AlongEdge < Rules.MinLengthM)
			{
				return Fail(Result, LOCTEXT("PertoDeCruzamento", "cruza perto demais de outro cruzamento"));
			}
			if (RoadGeometry::LineAngleDeg(H.TangentNew, H.TangentEdge) < Rules.MinAngleDeg)
			{
				return Fail(Result, LOCTEXT("AnguloOutra", "ângulo muito fechado com outra estrada"));
			}
			Waypoint.SplitEdge = H.Edge;
			Waypoint.SplitAlong = H.AlongEdge;
		}
		Result.Waypoints.Add(Waypoint);
		i = GroupEnd;
	}
	Result.Waypoints.Add(WaypointFromAnchor(Result.End, Result.Length));

	// Encaixes nas pontas.
	if (Result.Start.Kind == ERoadAnchorKind::Node && !AnglesOkAtNode(Graph, Result.Start.Node, StartDirection, Rules.MinAngleDeg))
	{
		return Fail(Result, LOCTEXT("AnguloComeco", "ângulo muito fechado no começo"));
	}
	if (Result.End.Kind == ERoadAnchorKind::Node && !AnglesOkAtNode(Graph, Result.End.Node, EndDirection, Rules.MinAngleDeg))
	{
		return Fail(Result, LOCTEXT("AnguloFim", "ângulo muito fechado no fim"));
	}
	for (const FRoadAnchor* Anchor : { &Result.Start, &Result.End })
	{
		if (Anchor->Kind == ERoadAnchorKind::Edge)
		{
			const FRoadEdge& E = Graph.GetEdge(Anchor->Edge);
			const FVector2D EdgeTangent = RoadGeometry::PointAt(E.Points, Anchor->Along).Tangent;
			const FVector2D Direction = Anchor == &Result.Start ? StartDirection : EndDirection;
			if (RoadGeometry::LineAngleDeg(Direction, EdgeTangent) < Rules.MinAngleDeg)
			{
				return Fail(Result, Anchor == &Result.Start ? LOCTEXT("AnguloComeco", "ângulo muito fechado no começo") : LOCTEXT("AnguloFim", "ângulo muito fechado no fim"));
			}
		}
	}

	// Acesso controlado (M13): rodovia só se liga a outra via por rampa, salvo onde ela termina (a ponta
	// da rodovia vira rua, como a rodovia de fora chegando na cidade). Rampa liga qualquer uma.
	auto CanJoin = [&Data](int32 NewType, bool bNewEnds, int32 OldType, bool bOldEnds)
	{
		const FRoadType& N = Data.Roads.Types[NewType];
		const FRoadType& O = Data.Roads.Types[OldType];
		if (NewType == OldType || N.Access == ERoadAccess::Ramp || O.Access == ERoadAccess::Ramp)
		{
			return true;
		}
		const bool bNewNeedsRamp = N.Access == ERoadAccess::RampOnly && !bNewEnds;
		const bool bOldNeedsRamp = O.Access == ERoadAccess::RampOnly && !bOldEnds;
		return !bNewNeedsRamp && !bOldNeedsRamp;
	};
	for (int32 i = 0; i < Result.Waypoints.Num(); ++i)
	{
		const FRoadWaypoint& W = Result.Waypoints[i];
		const bool bNewEnds = i == 0 || i == Result.Waypoints.Num() - 1;
		if (W.Node.IsSet())
		{
			const FRoadNode& Node = Graph.GetNode(W.Node);
			for (const FRoadEdgeId EdgeId : Node.Edges)
			{
				const int32 OldType = Graph.GetEdge(EdgeId).Type;
				const int32 SameType = Node.Edges.FilterByPredicate([&Graph, OldType](const FRoadEdgeId& Other) { return Graph.GetEdge(Other).Type == OldType; }).Num();
				if (!CanJoin(Request.Type, bNewEnds, OldType, SameType == 1))
				{
					return Fail(Result, LOCTEXT("SoRampa", "rodovia só se liga a outra via por rampa (ou na ponta dela)"));
				}
			}
		}
		else if (W.SplitEdge.IsSet() && !CanJoin(Request.Type, bNewEnds, Graph.GetEdge(W.SplitEdge).Type, false))
		{
			return Fail(Result, LOCTEXT("SoRampa", "rodovia só se liga a outra via por rampa (ou na ponta dela)"));
		}
	}

	// Trechos entre cruzamentos e repetições.
	TSet<FRoadNodeId> UsedNodes;
	for (int32 i = 0; i < Result.Waypoints.Num(); ++i)
	{
		FRoadWaypoint& W = Result.Waypoints[i];
		W.T = Request.bCurved ? RoadGeometry::ParameterAt(Result.Points, W.AlongNew) : W.AlongNew / Result.Length;
		if (W.Node.IsSet())
		{
			bool bRepeated = false;
			UsedNodes.Add(W.Node, &bRepeated);
			if (bRepeated)
			{
				return Fail(Result, LOCTEXT("DuasVezes", "passa duas vezes pelo mesmo cruzamento"));
			}
		}
		if (i == 0)
		{
			continue;
		}
		const FRoadWaypoint& Previous = Result.Waypoints[i - 1];
		if (W.AlongNew - Previous.AlongNew < Rules.MinLengthM)
		{
			return Fail(Result, LOCTEXT("CruzamentosPerto", "cruzamentos perto demais um do outro"));
		}
		if (Previous.Node.IsSet() && W.Node.IsSet() && Graph.FindStraightBetween(Previous.Node, W.Node).IsSet())
		{
			return Fail(Result, LOCTEXT("JaExiste", "essa estrada já existe"));
		}
	}

	if (Plots && !Plots->AllOwned())
	{
		// Terrenos (M8): a estrada inteira dentro do que é do jogador.
		const double Length = RoadGeometry::PolylineLength(Result.Points);
		for (double S = 0.0; S <= Length + 0.01; S += 4.0)
		{
			if (!Plots->IsOwnedAt(RoadGeometry::PointAt(Result.Points, FMath::Min(S, Length)).Point))
			{
				return Fail(Result, LOCTEXT("ForaDosTerrenos", "fora dos seus terrenos (compre o terreno antes)"));
			}
		}
	}

	if (Terrain && Terrain->IsReady() && !Terrain->IsFlat())
	{
		// Relevo: as pontas e os cruzamentos são chão; a estrada respeita a rampa do tipo e vira ponte onde precisa.
		for (const FRoadWaypoint& W : Result.Waypoints)
		{
			if (Terrain->IsWaterAt(W.Point))
			{
				return Fail(Result, LOCTEXT("NoNaAgua", "a ponta ou o cruzamento cairia na água"));
			}
		}
		const FRoadProfile Profile = FRoadProfile::Build(Result.Points, *Terrain, Rules, Type);
		if (Profile.bEndOnWater)
		{
			return Fail(Result, LOCTEXT("NoNaAgua", "a ponta ou o cruzamento cairia na água"));
		}
		if (Profile.bEndsTooSteep || Profile.DeepestCutM > Rules.MaxCutM)
		{
			return Fail(Result, FText::Format(LOCTEXT("Ingreme", "íngreme demais (rampa máxima {0}%)"), FMath::RoundToInt32(Type.MaxGrade * 100.0)));
		}
		if (Profile.LongestBridgeM > Rules.BridgeMaxLengthM)
		{
			return Fail(Result, FText::Format(LOCTEXT("PonteLonga", "ponte longa demais (máximo {0} m)"), FMath::RoundToInt32(Rules.BridgeMaxLengthM)));
		}
		if (Profile.TallestBridgeM > Rules.BridgeMaxHeightM)
		{
			return Fail(Result, LOCTEXT("ValeFundo", "vale fundo demais para ponte"));
		}
		Result.BridgeLengthM = Profile.BridgeLengthM;
		Result.Cost += FMath::RoundToInt64(Profile.BridgeLengthM * Type.CostPerM * (Rules.BridgeCostFactor - 1.0));
	}

	Result.bOk = true;
	return Result;
}

void FRoadPlanner::Apply(FRoadGraph& Graph, const FCityData& Data, const FRoadPlan& ToApply)
{
	if (!ToApply.bOk)
	{
		return;
	}
	TArray<FRoadNodeId> Path;
	for (const FRoadWaypoint& W : ToApply.Waypoints)
	{
		if (W.Node.IsSet() && Graph.IsAlive(W.Node))
		{
			Path.Add(W.Node);
			continue;
		}
		if (W.SplitEdge.IsSet())
		{
			// Um corte anterior deste mesmo plano pode ter trocado o trecho: acha de novo pelo ponto.
			double Along = 0.0;
			const FRoadEdgeId Edge = Graph.FindNearestEdge(W.Point, SamePointM * 2.0, &Along);
			if (Edge.IsSet())
			{
				const FRoadEdge& E = Graph.GetEdge(Edge);
				if (Along < SamePointM)
				{
					Path.Add(E.A);
				}
				else if (Along > E.Length - SamePointM)
				{
					Path.Add(E.B);
				}
				else
				{
					Path.Add(Graph.SplitEdge(Edge, Along));
				}
				continue;
			}
			UE_LOG(LogRoads, Warning, TEXT("Corte em (%.2f, %.2f) não achou o trecho; criando nó solto"), W.Point.X, W.Point.Y);
		}
		Path.Add(Graph.AddNode(W.Point));
	}

	const FVector2D A = ToApply.Points[0];
	const FVector2D B = ToApply.Points.Last();
	// Mão única (M13): nasce no sentido em que foi desenhada, do começo para o fim.
	const ERoadOneway Oneway = Data.Roads.Types.IsValidIndex(ToApply.Type) && Data.Roads.Types[ToApply.Type].bOneway ? ERoadOneway::AtoB : ERoadOneway::Both;
	for (int32 i = 1; i < Path.Num(); ++i)
	{
		if (ToApply.bCurved)
		{
			const FVector2D Control = RoadGeometry::QuadraticSubControl(A, ToApply.Control, B, ToApply.Waypoints[i - 1].T, ToApply.Waypoints[i].T);
			Graph.AddEdge(Path[i - 1], Path[i], ToApply.Type, &Control, Oneway);
		}
		else
		{
			Graph.AddEdge(Path[i - 1], Path[i], ToApply.Type, nullptr, Oneway);
		}
	}
}

#undef LOCTEXT_NAMESPACE
