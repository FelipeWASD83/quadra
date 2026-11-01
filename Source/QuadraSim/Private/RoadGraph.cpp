#include "RoadGraph.h"
#include "RoadGeometry.h"
#include "QuadraSimLog.h"
#include "Serialization/Archive.h"

namespace
{
	constexpr int32 MaxChangeHistory = 4096;
	/** Duas retas viram uma só na demolição quando o ângulo entre elas passa disso. */
	constexpr double MergeStraightDeg = 179.5;
	constexpr double EndpointToleranceM = 0.01;
}

void FRoadGraph::Reset(double InIndexCellM, double InCurveSampleM)
{
	Nodes.Reset();
	Edges.Reset();
	FreeNodes.Reset();
	FreeEdges.Reset();
	AliveNodes = 0;
	AliveEdges = 0;
	EdgeCells.Reset();
	NodeCells.Reset();
	IndexCellM = InIndexCellM;
	CurveSampleM = InCurveSampleM;
	// Quem desenha e tem versão antiga não acha mais o histórico e refaz tudo.
	++Version;
	Changes.Reset();
}

FIntPoint FRoadGraph::CellOf(const FVector2D& Point) const
{
	return FIntPoint(FMath::FloorToInt32(Point.X / IndexCellM), FMath::FloorToInt32(Point.Y / IndexCellM));
}

FRoadNodeId FRoadGraph::AddNode(const FVector2D& Position)
{
	int32 Index;
	if (FreeNodes.Num() > 0)
	{
		Index = FreeNodes.Pop(EAllowShrinking::No);
	}
	else
	{
		Index = Nodes.AddDefaulted();
	}
	FRoadNode& Node = Nodes[Index];
	Node.Position = Position;
	Node.Edges.Reset();
	Node.bAlive = true;
	Node.Control = ENodeControl::Auto;
	Node.SignalCycleS = 0.f;
	Node.SignalSplit = 0.f;
	++AliveNodes;
	const FRoadNodeId Id{ Index, Node.Generation };
	IndexNode(Id, true);
	MarkChanged(FBox2D(Position, Position));
	return Id;
}

void FRoadGraph::BuildGeometry(FRoadEdge& Edge) const
{
	const FVector2D PA = Nodes[Edge.A.Index].Position;
	const FVector2D PB = Nodes[Edge.B.Index].Position;
	if (Edge.bCurved)
	{
		RoadGeometry::SampleQuadratic(PA, Edge.Control, PB, CurveSampleM, Edge.Points);
	}
	else
	{
		Edge.Points = { PA, PB };
	}
	Edge.Length = RoadGeometry::PolylineLength(Edge.Points);
	Edge.Bounds = RoadGeometry::Bounds(Edge.Points, 0.0);
}

const TCHAR* NodeControlId(ENodeControl Control)
{
	static const TCHAR* Ids[NodeControlCount] = { TEXT("auto"), TEXT("nenhum"), TEXT("sinal"), TEXT("pare"), TEXT("preferencia"),
		TEXT("rotatoria_p"), TEXT("rotatoria_m"), TEXT("rotatoria_g") };
	return Control < ENodeControl::Count ? Ids[static_cast<int32>(Control)] : TEXT("");
}

int32 FindNodeControl(const FString& Id)
{
	for (int32 i = 0; i < NodeControlCount; ++i)
	{
		if (Id == NodeControlId(static_cast<ENodeControl>(i)))
		{
			return i;
		}
	}
	return INDEX_NONE;
}

FRoadEdgeId FRoadGraph::AddEdge(FRoadNodeId A, FRoadNodeId B, int32 Type, const FVector2D* Control, ERoadOneway Oneway)
{
	if (!IsAlive(A) || !IsAlive(B) || A == B)
	{
		UE_LOG(LogRoads, Error, TEXT("AddEdge com nó inválido (%d, %d)"), A.Index, B.Index);
		return FRoadEdgeId();
	}
	int32 Index;
	if (FreeEdges.Num() > 0)
	{
		Index = FreeEdges.Pop(EAllowShrinking::No);
	}
	else
	{
		Index = Edges.AddDefaulted();
	}
	FRoadEdge& Edge = Edges[Index];
	Edge.A = A;
	Edge.B = B;
	Edge.Type = Type;
	Edge.bCurved = Control != nullptr;
	Edge.Control = Control ? *Control : FVector2D::ZeroVector;
	Edge.bAlive = true;
	// O lugar pode ser de uma aresta morta: o que é do M13 volta ao padrão.
	Edge.Oneway = Oneway;
	Edge.bCrossA = false;
	Edge.bCrossB = false;
	Edge.MidCrossings.Reset();
	BuildGeometry(Edge);
	++AliveEdges;

	const FRoadEdgeId Id{ Index, Edge.Generation };
	Nodes[A.Index].Edges.Add(Id);
	Nodes[B.Index].Edges.Add(Id);
	IndexEdge(Id, true);
	MarkNodeChanged(A);
	MarkNodeChanged(B);
	return Id;
}

FRoadNodeId FRoadGraph::SplitEdge(FRoadEdgeId Id, double Along)
{
	if (!IsAlive(Id))
	{
		return FRoadNodeId();
	}
	const FRoadEdge Old = Edges[Id.Index];
	const double Cut = FMath::Clamp(Along, EndpointToleranceM, Old.Length - EndpointToleranceM);
	const FVector2D PA = Nodes[Old.A.Index].Position;
	const FVector2D PB = Nodes[Old.B.Index].Position;

	FVector2D Point;
	FVector2D ControlA, ControlB;
	if (Old.bCurved)
	{
		const double T = RoadGeometry::ParameterAt(Old.Points, Cut);
		Point = RoadGeometry::QuadraticPoint(PA, Old.Control, PB, T);
		ControlA = RoadGeometry::QuadraticSubControl(PA, Old.Control, PB, 0.0, T);
		ControlB = RoadGeometry::QuadraticSubControl(PA, Old.Control, PB, T, 1.0);
	}
	else
	{
		Point = RoadGeometry::PointAt(Old.Points, Cut).Point;
	}

	// Tira a aresta velha sem limpar os nós das pontas: eles continuam ligados às metades.
	IndexEdge(Id, false);
	Nodes[Old.A.Index].Edges.Remove(Id);
	Nodes[Old.B.Index].Edges.Remove(Id);
	MarkChanged(Old.Bounds);
	FRoadEdge& Dead = Edges[Id.Index];
	Dead.bAlive = false;
	++Dead.Generation;
	FreeEdges.Add(Id.Index);
	--AliveEdges;

	const FRoadNodeId Middle = AddNode(Point);
	const FRoadEdgeId First = AddEdge(Old.A, Middle, Old.Type, Old.bCurved ? &ControlA : nullptr, Old.Oneway);
	const FRoadEdgeId Second = AddEdge(Middle, Old.B, Old.Type, Old.bCurved ? &ControlB : nullptr, Old.Oneway);
	// As faixas de pedestres ficam onde estavam: as das pontas nas metades certas, as do meio pela posição.
	Edges[First.Index].bCrossA = Old.bCrossA;
	Edges[Second.Index].bCrossB = Old.bCrossB;
	const double FirstLength = Edges[First.Index].Length;
	for (const double Mid : Old.MidCrossings)
	{
		if (Mid < FirstLength - 1.0)
		{
			Edges[First.Index].MidCrossings.Add(Mid);
		}
		else if (Mid > FirstLength + 1.0)
		{
			Edges[Second.Index].MidCrossings.Add(Mid - FirstLength);
		}
	}
	return Middle;
}

void FRoadGraph::RemoveEdge(FRoadEdgeId Id)
{
	if (!IsAlive(Id))
	{
		return;
	}
	const FRoadEdge Old = Edges[Id.Index];
	MarkNodeChanged(Old.A);
	MarkNodeChanged(Old.B);
	IndexEdge(Id, false);
	Nodes[Old.A.Index].Edges.Remove(Id);
	Nodes[Old.B.Index].Edges.Remove(Id);
	FRoadEdge& Dead = Edges[Id.Index];
	Dead.bAlive = false;
	++Dead.Generation;
	FreeEdges.Add(Id.Index);
	--AliveEdges;

	for (const FRoadNodeId End : { Old.A, Old.B })
	{
		if (!IsAlive(End))
		{
			continue;
		}
		if (Nodes[End.Index].Edges.Num() == 0)
		{
			RemoveNodeIfEmpty(End);
		}
		else
		{
			TryMergeAt(End);
		}
	}
}

void FRoadGraph::RemoveNodeIfEmpty(FRoadNodeId Id)
{
	if (!IsAlive(Id) || Nodes[Id.Index].Edges.Num() > 0)
	{
		return;
	}
	IndexNode(Id, false);
	FRoadNode& Node = Nodes[Id.Index];
	MarkChanged(FBox2D(Node.Position, Node.Position));
	Node.bAlive = false;
	++Node.Generation;
	FreeNodes.Add(Id.Index);
	--AliveNodes;
}

void FRoadGraph::TryMergeAt(FRoadNodeId Id)
{
	if (!IsAlive(Id) || Nodes[Id.Index].Edges.Num() != 2)
	{
		return;
	}
	const FRoadEdgeId E1 = Nodes[Id.Index].Edges[0];
	const FRoadEdgeId E2 = Nodes[Id.Index].Edges[1];
	const FRoadEdge& Edge1 = Edges[E1.Index];
	const FRoadEdge& Edge2 = Edges[E2.Index];
	if (Edge1.bCurved || Edge2.bCurved || Edge1.Type != Edge2.Type)
	{
		return;
	}
	// Mão única só funde no mesmo sentido; faixa de pedestres no nó do meio sumiria, então não funde.
	auto FlowsTowardId = [Id](const FRoadEdge& E) { return E.Oneway == ERoadOneway::Both ? 0 : ((E.Oneway == ERoadOneway::AtoB) == (E.B == Id) ? 1 : -1); };
	const int32 Flow1 = FlowsTowardId(Edge1);
	const int32 Flow2 = FlowsTowardId(Edge2);
	if (Flow1 != -Flow2 || (Edge1.A == Id ? Edge1.bCrossA : Edge1.bCrossB) || (Edge2.A == Id ? Edge2.bCrossA : Edge2.bCrossB))
	{
		return;
	}
	if (RoadGeometry::DirectionAngleDeg(DirectionFrom(E1, Id), DirectionFrom(E2, Id)) < MergeStraightDeg)
	{
		return;
	}
	const FRoadNodeId Far1 = OtherEnd(E1, Id);
	const FRoadNodeId Far2 = OtherEnd(E2, Id);
	if (Far1 == Far2 || FindStraightBetween(Far1, Far2).IsSet())
	{
		return;
	}
	const int32 Type = Edge1.Type;
	// Sentido da fundida: de Far1 para Far2 se a primeira corre para o nó do meio.
	const ERoadOneway MergedOneway = Flow1 == 0 ? ERoadOneway::Both : (Flow1 > 0 ? ERoadOneway::AtoB : ERoadOneway::BtoA);
	const bool bFarCrossA = Edge1.A == Far1 ? Edge1.bCrossA : Edge1.bCrossB;
	const bool bFarCrossB = Edge2.A == Far2 ? Edge2.bCrossA : Edge2.bCrossB;
	TArray<double> Mids;
	const double Length1 = Edge1.Length;
	for (const double Along : Edge1.MidCrossings)
	{
		Mids.Add(Edge1.A == Far1 ? Along : Length1 - Along);
	}
	for (const double Along : Edge2.MidCrossings)
	{
		Mids.Add(Length1 + (Edge2.A == Id ? Along : Edge2.Length - Along));
	}
	for (const FRoadEdgeId E : { E1, E2 })
	{
		const FRoadEdge& Edge = Edges[E.Index];
		IndexEdge(E, false);
		Nodes[Edge.A.Index].Edges.Remove(E);
		Nodes[Edge.B.Index].Edges.Remove(E);
		MarkChanged(Edge.Bounds);
		FRoadEdge& Dead = Edges[E.Index];
		Dead.bAlive = false;
		++Dead.Generation;
		FreeEdges.Add(E.Index);
		--AliveEdges;
	}
	RemoveNodeIfEmpty(Id);
	const FRoadEdgeId Merged = AddEdge(Far1, Far2, Type, nullptr, MergedOneway);
	if (Merged.IsSet())
	{
		Edges[Merged.Index].bCrossA = bFarCrossA;
		Edges[Merged.Index].bCrossB = bFarCrossB;
		Edges[Merged.Index].MidCrossings = MoveTemp(Mids);
	}
}

void FRoadGraph::SetType(FRoadEdgeId Edge, int32 Type, ERoadOneway Oneway, double ReachM)
{
	if (!IsAlive(Edge))
	{
		return;
	}
	FRoadEdge& E = Edges[Edge.Index];
	E.Type = Type;
	E.Oneway = Oneway;
	MarkChanged(E.Bounds.ExpandBy(ReachM));
	MarkNodeChanged(E.A);
	MarkNodeChanged(E.B);
}

void FRoadGraph::SetOneway(FRoadEdgeId Edge, ERoadOneway Oneway)
{
	if (IsAlive(Edge) && Edges[Edge.Index].Oneway != Oneway)
	{
		Edges[Edge.Index].Oneway = Oneway;
		MarkChanged(Edges[Edge.Index].Bounds);
	}
}

void FRoadGraph::SetCrossingAtEnd(FRoadEdgeId Edge, bool bAtA, bool bOn)
{
	if (!IsAlive(Edge))
	{
		return;
	}
	bool& Flag = bAtA ? Edges[Edge.Index].bCrossA : Edges[Edge.Index].bCrossB;
	if (Flag != bOn)
	{
		Flag = bOn;
		MarkChanged(Edges[Edge.Index].Bounds);
	}
}

bool FRoadGraph::ToggleMidCrossing(FRoadEdgeId Edge, double AlongA, double Tolerance)
{
	if (!IsAlive(Edge))
	{
		return false;
	}
	TArray<double>& Mids = Edges[Edge.Index].MidCrossings;
	const int32 Near = Mids.IndexOfByPredicate([AlongA, Tolerance](double Along) { return FMath::Abs(Along - AlongA) < Tolerance; });
	bool bNow = false;
	if (Near != INDEX_NONE)
	{
		Mids.RemoveAt(Near);
	}
	else
	{
		Mids.Add(AlongA);
		Mids.Sort();
		bNow = true;
	}
	MarkChanged(Edges[Edge.Index].Bounds);
	return bNow;
}

void FRoadGraph::SetControl(FRoadNodeId Node, ENodeControl Control)
{
	if (IsAlive(Node) && Nodes[Node.Index].Control != Control)
	{
		Nodes[Node.Index].Control = Control;
		MarkNodeChanged(Node);
	}
}

void FRoadGraph::SetSignalTiming(FRoadNodeId Node, float CycleS, float Split)
{
	if (IsAlive(Node))
	{
		Nodes[Node.Index].SignalCycleS = FMath::Max(0.f, CycleS);
		Nodes[Node.Index].SignalSplit = FMath::Clamp(Split, 0.f, 0.9f);
		MarkNodeChanged(Node);
	}
}

void FRoadGraph::SerializeExtras(FArchive& Ar)
{
	int32 EdgeCount = Edges.Num();
	int32 NodeCount = Nodes.Num();
	Ar << EdgeCount << NodeCount;
	if (Ar.IsLoading() && (EdgeCount != Edges.Num() || NodeCount != Nodes.Num()))
	{
		// Seção de outro grafo: fica o padrão (não deve acontecer, as duas seções saem juntas).
		Ar.SetError();
		return;
	}
	for (FRoadEdge& E : Edges)
	{
		uint8 Way = static_cast<uint8>(E.Oneway);
		Ar << Way << E.bCrossA << E.bCrossB << E.MidCrossings;
		E.Oneway = static_cast<ERoadOneway>(FMath::Min<uint8>(Way, 2));
	}
	for (FRoadNode& N : Nodes)
	{
		uint8 Control = static_cast<uint8>(N.Control);
		Ar << Control << N.SignalCycleS << N.SignalSplit;
		N.Control = static_cast<ENodeControl>(FMath::Min<uint8>(Control, NodeControlCount - 1));
	}
	if (Ar.IsLoading())
	{
		++Version;
		Changes.Reset();
	}
}

FRoadNodeId FRoadGraph::OtherEnd(FRoadEdgeId Edge, FRoadNodeId From) const
{
	const FRoadEdge& E = Edges[Edge.Index];
	return E.A == From ? E.B : E.A;
}

FVector2D FRoadGraph::DirectionFrom(FRoadEdgeId Edge, FRoadNodeId From) const
{
	const FRoadEdge& E = Edges[Edge.Index];
	const int32 Last = E.Points.Num() - 1;
	const FVector2D Direction = E.A == From ? E.Points[1] - E.Points[0] : E.Points[Last - 1] - E.Points[Last];
	return Direction.GetSafeNormal();
}

FRoadEdgeId FRoadGraph::FindStraightBetween(FRoadNodeId A, FRoadNodeId B) const
{
	if (!IsAlive(A))
	{
		return FRoadEdgeId();
	}
	for (const FRoadEdgeId E : Nodes[A.Index].Edges)
	{
		if (!Edges[E.Index].bCurved && OtherEnd(E, A) == B)
		{
			return E;
		}
	}
	return FRoadEdgeId();
}

void FRoadGraph::IndexEdge(FRoadEdgeId Id, bool bAdd)
{
	const FBox2D& Box = Edges[Id.Index].Bounds;
	const FIntPoint Min = CellOf(Box.Min);
	const FIntPoint Max = CellOf(Box.Max);
	for (int32 X = Min.X; X <= Max.X; ++X)
	{
		for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
		{
			const FIntPoint Cell(X, Y);
			if (bAdd)
			{
				EdgeCells.FindOrAdd(Cell).Add(Id);
			}
			else if (TArray<FRoadEdgeId>* List = EdgeCells.Find(Cell))
			{
				List->RemoveSingleSwap(Id, EAllowShrinking::No);
				if (List->Num() == 0)
				{
					EdgeCells.Remove(Cell);
				}
			}
		}
	}
}

void FRoadGraph::IndexNode(FRoadNodeId Id, bool bAdd)
{
	const FIntPoint Cell = CellOf(Nodes[Id.Index].Position);
	if (bAdd)
	{
		NodeCells.FindOrAdd(Cell).Add(Id);
	}
	else if (TArray<FRoadNodeId>* List = NodeCells.Find(Cell))
	{
		List->RemoveSingleSwap(Id, EAllowShrinking::No);
		if (List->Num() == 0)
		{
			NodeCells.Remove(Cell);
		}
	}
}

void FRoadGraph::QueryEdges(const FBox2D& Area, TArray<FRoadEdgeId>& Out) const
{
	Out.Reset();
	const FIntPoint Min = CellOf(Area.Min);
	const FIntPoint Max = CellOf(Area.Max);
	for (int32 X = Min.X; X <= Max.X; ++X)
	{
		for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
		{
			if (const TArray<FRoadEdgeId>* List = EdgeCells.Find(FIntPoint(X, Y)))
			{
				for (const FRoadEdgeId Id : *List)
				{
					if (Edges[Id.Index].Bounds.Intersect(Area))
					{
						Out.AddUnique(Id);
					}
				}
			}
		}
	}
}

void FRoadGraph::QueryNodes(const FBox2D& Area, TArray<FRoadNodeId>& Out) const
{
	Out.Reset();
	const FIntPoint Min = CellOf(Area.Min);
	const FIntPoint Max = CellOf(Area.Max);
	for (int32 X = Min.X; X <= Max.X; ++X)
	{
		for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
		{
			if (const TArray<FRoadNodeId>* List = NodeCells.Find(FIntPoint(X, Y)))
			{
				for (const FRoadNodeId Id : *List)
				{
					if (Area.IsInsideOrOn(Nodes[Id.Index].Position))
					{
						Out.Add(Id);
					}
				}
			}
		}
	}
}

FRoadNodeId FRoadGraph::FindNearestNode(const FVector2D& Point, double MaxDistance) const
{
	TArray<FRoadNodeId> Found;
	QueryNodes(FBox2D(Point, Point).ExpandBy(MaxDistance), Found);
	FRoadNodeId Best;
	double BestDistance = MaxDistance;
	for (const FRoadNodeId Id : Found)
	{
		const double Distance = FVector2D::Distance(Point, Nodes[Id.Index].Position);
		if (Distance <= BestDistance)
		{
			BestDistance = Distance;
			Best = Id;
		}
	}
	return Best;
}

FRoadEdgeId FRoadGraph::FindNearestEdge(const FVector2D& Point, double MaxDistance, double* OutAlong, double* OutDistance) const
{
	TArray<FRoadEdgeId> Found;
	QueryEdges(FBox2D(Point, Point).ExpandBy(MaxDistance), Found);
	FRoadEdgeId Best;
	double BestDistance = MaxDistance;
	double BestAlong = 0.0;
	for (const FRoadEdgeId Id : Found)
	{
		const RoadGeometry::FPolylinePoint Hit = RoadGeometry::Closest(Edges[Id.Index].Points, Point);
		if (Hit.Distance <= BestDistance)
		{
			BestDistance = Hit.Distance;
			BestAlong = Hit.Along;
			Best = Id;
		}
	}
	if (OutAlong)
	{
		*OutAlong = BestAlong;
	}
	if (OutDistance)
	{
		*OutDistance = BestDistance;
	}
	return Best;
}

double FRoadGraph::TotalLength() const
{
	double Total = 0.0;
	ForEachEdge([&Total](FRoadEdgeId, const FRoadEdge& Edge) { Total += Edge.Length; });
	return Total;
}

void FRoadGraph::MarkChanged(const FBox2D& Area)
{
	++Version;
	Changes.Add({ Version, Area });
	if (Changes.Num() > MaxChangeHistory)
	{
		Changes.RemoveAt(0, MaxChangeHistory / 4);
	}
}

void FRoadGraph::MarkNodeChanged(FRoadNodeId Id)
{
	if (!IsAlive(Id))
	{
		return;
	}
	// O nó mexe no acabamento de todas as arestas dele (o recuo do cruzamento muda).
	FBox2D Area(Nodes[Id.Index].Position, Nodes[Id.Index].Position);
	for (const FRoadEdgeId E : Nodes[Id.Index].Edges)
	{
		Area += Edges[E.Index].Bounds;
	}
	MarkChanged(Area);
}

bool FRoadGraph::GetChangesSince(int64 SinceVersion, TArray<FBox2D>& OutAreas) const
{
	OutAreas.Reset();
	if (SinceVersion >= Version)
	{
		return true;
	}
	if (Changes.Num() == 0 || Changes[0].Version > SinceVersion + 1)
	{
		return false;
	}
	for (const FRoadChange& Change : Changes)
	{
		if (Change.Version > SinceVersion)
		{
			OutAreas.Add(Change.Area);
		}
	}
	return true;
}

TArray<FString> FRoadGraph::Validate(double MinEdgeLength) const
{
	TArray<FString> Problems;
	int32 CountedNodes = 0;
	int32 CountedEdges = 0;

	for (int32 i = 0; i < Edges.Num(); ++i)
	{
		const FRoadEdge& E = Edges[i];
		if (!E.bAlive)
		{
			continue;
		}
		++CountedEdges;
		const FRoadEdgeId Id{ i, E.Generation };
		if (!IsAlive(E.A) || !IsAlive(E.B))
		{
			Problems.Add(FString::Printf(TEXT("trecho %d aponta para nó morto"), i));
			continue;
		}
		if (E.A == E.B)
		{
			Problems.Add(FString::Printf(TEXT("trecho %d liga o nó %d a ele mesmo"), i, E.A.Index));
		}
		if (!Nodes[E.A.Index].Edges.Contains(Id) || !Nodes[E.B.Index].Edges.Contains(Id))
		{
			Problems.Add(FString::Printf(TEXT("trecho %d não está na lista dos seus nós"), i));
		}
		if (E.Points.Num() < 2
			|| FVector2D::Distance(E.Points[0], Nodes[E.A.Index].Position) > EndpointToleranceM
			|| FVector2D::Distance(E.Points.Last(), Nodes[E.B.Index].Position) > EndpointToleranceM)
		{
			Problems.Add(FString::Printf(TEXT("trecho %d: geometria não começa e termina nos nós"), i));
		}
		if (!FMath::IsNearlyEqual(E.Length, RoadGeometry::PolylineLength(E.Points), 0.001))
		{
			Problems.Add(FString::Printf(TEXT("trecho %d: comprimento guardado errado"), i));
		}
		if (E.Length < MinEdgeLength - 0.01)
		{
			Problems.Add(FString::Printf(TEXT("trecho %d tem %.2f m, menos que o mínimo de %.2f m"), i, E.Length, MinEdgeLength));
		}
		TArray<FRoadEdgeId> Indexed;
		QueryEdges(E.Bounds, Indexed);
		if (!Indexed.Contains(Id))
		{
			Problems.Add(FString::Printf(TEXT("trecho %d fora do índice espacial"), i));
		}

		// Cruzamento sem nó: outro trecho que corta este fora de um nó compartilhado.
		for (const FRoadEdgeId OtherId : Indexed)
		{
			if (OtherId.Index <= i)
			{
				continue;
			}
			const FRoadEdge& O = Edges[OtherId.Index];
			for (int32 a = 1; a < E.Points.Num(); ++a)
			{
				for (int32 b = 1; b < O.Points.Num(); ++b)
				{
					RoadGeometry::FSegmentHit Hit;
					const RoadGeometry::ESegmentRelation Relation = RoadGeometry::IntersectSegments(E.Points[a - 1], E.Points[a], O.Points[b - 1], O.Points[b], Hit);
					if (Relation == RoadGeometry::ESegmentRelation::Overlap)
					{
						Problems.Add(FString::Printf(TEXT("trechos %d e %d se sobrepõem"), i, OtherId.Index));
						continue;
					}
					if (Relation != RoadGeometry::ESegmentRelation::Cross)
					{
						continue;
					}
					bool bAtSharedNode = false;
					for (const FRoadNodeId N : { E.A, E.B })
					{
						if ((N == O.A || N == O.B) && FVector2D::Distance(Hit.Point, Nodes[N.Index].Position) < 0.05)
						{
							bAtSharedNode = true;
						}
					}
					if (!bAtSharedNode)
					{
						Problems.Add(FString::Printf(TEXT("trechos %d e %d se cruzam sem nó em (%.1f, %.1f)"), i, OtherId.Index, Hit.Point.X, Hit.Point.Y));
					}
				}
			}
		}
	}

	for (int32 i = 0; i < Nodes.Num(); ++i)
	{
		const FRoadNode& N = Nodes[i];
		if (!N.bAlive)
		{
			continue;
		}
		++CountedNodes;
		const FRoadNodeId Id{ i, N.Generation };
		if (N.Edges.Num() == 0)
		{
			Problems.Add(FString::Printf(TEXT("nó %d solto, sem trecho"), i));
		}
		// Dois trechos para o mesmo vizinho podem existir (uma reta e uma curva fazendo
		// um "olho"); duas retas para o mesmo vizinho são a mesma estrada repetida.
		TSet<FRoadNodeId> StraightNeighbours;
		for (const FRoadEdgeId E : N.Edges)
		{
			if (!IsAlive(E))
			{
				Problems.Add(FString::Printf(TEXT("nó %d lista o trecho morto %d"), i, E.Index));
				continue;
			}
			if (Edges[E.Index].A != Id && Edges[E.Index].B != Id)
			{
				Problems.Add(FString::Printf(TEXT("nó %d lista o trecho %d, que não passa nele"), i, E.Index));
				continue;
			}
			if (!Edges[E.Index].bCurved)
			{
				bool bAlreadyThere = false;
				StraightNeighbours.Add(OtherEnd(E, Id), &bAlreadyThere);
				if (bAlreadyThere)
				{
					Problems.Add(FString::Printf(TEXT("nó %d tem duas retas para o mesmo vizinho"), i));
				}
			}
		}
		const TArray<FRoadNodeId>* Cell = NodeCells.Find(CellOf(N.Position));
		if (!Cell || !Cell->Contains(Id))
		{
			Problems.Add(FString::Printf(TEXT("nó %d fora do índice espacial"), i));
		}
	}

	if (CountedNodes != AliveNodes || CountedEdges != AliveEdges)
	{
		Problems.Add(FString::Printf(TEXT("contagem errada: %d nós e %d trechos vivos, contador diz %d e %d"), CountedNodes, CountedEdges, AliveNodes, AliveEdges));
	}
	return Problems;
}

void FRoadGraph::WriteState(FArchive& Ar) const
{
	int32 NodeCount = AliveNodes;
	int32 EdgeCount = AliveEdges;
	Ar << NodeCount << EdgeCount;
	for (int32 i = 0; i < Nodes.Num(); ++i)
	{
		if (Nodes[i].bAlive)
		{
			int32 Index = i;
			uint32 Generation = Nodes[i].Generation;
			FVector2D Position = Nodes[i].Position;
			Ar << Index << Generation << Position;
		}
	}
	for (int32 i = 0; i < Edges.Num(); ++i)
	{
		const FRoadEdge& E = Edges[i];
		if (E.bAlive)
		{
			int32 Index = i;
			int32 A = E.A.Index;
			int32 B = E.B.Index;
			int32 Type = E.Type;
			bool bCurved = E.bCurved;
			FVector2D Control = E.Control;
			Ar << Index << A << B << Type << bCurved << Control;
			// M13: só entra no hash quando difere do padrão, para o hash de cidade sem nada disso não mudar.
			if (E.Oneway != ERoadOneway::Both || E.bCrossA || E.bCrossB || E.MidCrossings.Num() > 0)
			{
				uint8 Way = static_cast<uint8>(E.Oneway);
				bool bA = E.bCrossA;
				bool bB = E.bCrossB;
				TArray<double> Mids = E.MidCrossings;
				Ar << Way << bA << bB << Mids;
			}
		}
	}
}

static FArchive& operator<<(FArchive& Ar, FRoadNode& Node)
{
	Ar << Node.Position << Node.Edges << Node.Generation << Node.bAlive;
	return Ar;
}

static FArchive& operator<<(FArchive& Ar, FRoadEdge& Edge)
{
	Ar << Edge.A << Edge.B << Edge.Type << Edge.bCurved << Edge.Control << Edge.Points << Edge.Length << Edge.Bounds << Edge.Generation << Edge.bAlive;
	return Ar;
}

void FRoadGraph::SerializeSave(FArchive& Ar)
{
	Ar << Nodes << Edges << FreeNodes << FreeEdges << AliveNodes << AliveEdges << IndexCellM << CurveSampleM << EdgeCells << NodeCells;
	if (Ar.IsLoading())
	{
		// A versão não vai no arquivo: quem desenha precisa ver uma versão nova e sem histórico para refazer tudo.
		++Version;
		Changes.Reset();
	}
}
