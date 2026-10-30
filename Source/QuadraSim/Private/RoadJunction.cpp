#include "RoadJunction.h"
#include "CityData.h"

namespace
{
	/** Dois trechos quase alinhados passam reto pelo nó, sem polígono de cruzamento. */
	constexpr double StraightThroughDeg = 170.0;

	double HalfWidthOf(const FRoadsConfig& Roads, int32 Type)
	{
		return Roads.Types.IsValidIndex(Type) ? Roads.Types[Type].WidthM * 0.5 : 4.0;
	}

	double WidestHalfAt(const FRoadGraph& Graph, const FRoadsConfig& Roads, const FRoadNode& Node)
	{
		double Half = 0.0;
		for (const FRoadEdgeId EdgeId : Node.Edges)
		{
			Half = FMath::Max(Half, HalfWidthOf(Roads, Graph.GetEdge(EdgeId).Type));
		}
		return Half;
	}

	/** Largura do anel: a pista de um sentido da via mais larga que chega (sem o canteiro), mais um metro. */
	double RingWidthAt(const FRoadGraph& Graph, const FRoadsConfig& Roads, const FRoadNode& Node)
	{
		double Ring = 0.0;
		for (const FRoadEdgeId EdgeId : Node.Edges)
		{
			const int32 Type = Graph.GetEdge(EdgeId).Type;
			const double Median = Roads.Types.IsValidIndex(Type) ? Roads.Types[Type].MedianM : 0.0;
			Ring = FMath::Max(Ring, HalfWidthOf(Roads, Type) - Median * 0.5);
		}
		return Ring + 1.0;
	}

	/** Raio do disco de asfalto da rotatória: ilha mais anel, sempre mais largo que a via mais larga. */
	double RoundaboutDiscM(const FRoadGraph& Graph, const FRoadsConfig& Roads, const FRoadNode& Node, double Island)
	{
		return FMath::Max(Island + RingWidthAt(Graph, Roads, Node), WidestHalfAt(Graph, Roads, Node) + 1.0);
	}
}

namespace RoadJunction
{
	double IslandRadiusM(const FRoadRules& Rules, ENodeControl Control)
	{
		switch (Control)
		{
		case ENodeControl::RoundaboutS: return Rules.RoundaboutIslandM[0];
		case ENodeControl::RoundaboutM: return Rules.RoundaboutIslandM[1];
		case ENodeControl::RoundaboutL: return Rules.RoundaboutIslandM[2];
		default: return 0.0;
		}
	}

	double TrimAt(const FRoadGraph& Graph, const FRoadsConfig& Roads, FRoadNodeId NodeId)
	{
		const FRoadNode& Node = Graph.GetNode(NodeId);
		if (Node.Edges.Num() < 2)
		{
			return 0.0;
		}
		const double Half = WidestHalfAt(Graph, Roads, Node);
		double ShortestEdge = TNumericLimits<double>::Max();
		TArray<double> Angles;
		for (const FRoadEdgeId EdgeId : Node.Edges)
		{
			ShortestEdge = FMath::Min(ShortestEdge, Graph.GetEdge(EdgeId).Length);
			const FVector2D Direction = Graph.DirectionFrom(EdgeId, NodeId);
			Angles.Add(FMath::Atan2(Direction.Y, Direction.X));
		}
		Angles.Sort();
		double SmallestGap = UE_DOUBLE_TWO_PI;
		for (int32 i = 0; i < Angles.Num(); ++i)
		{
			const double Next = i + 1 < Angles.Num() ? Angles[i + 1] : Angles[0] + UE_DOUBLE_TWO_PI;
			SmallestGap = FMath::Min(SmallestGap, Next - Angles[i]);
		}
		const double Island = IslandRadiusM(Roads.Rules, Node.Control);
		if (Island > 0.0)
		{
			// Rotatória: o cruzamento é um disco; cada trecho começa onde a borda dele encontra o disco,
			// para não sobrar chão entre o trecho e o anel.
			const double Disc = RoundaboutDiscM(Graph, Roads, Node, Island);
			return FMath::Min(FMath::Sqrt(FMath::Max(0.0, Disc * Disc - Half * Half)), ShortestEdge * 0.45);
		}
		if (Node.Edges.Num() == 2 && FMath::RadiansToDegrees(SmallestGap) >= StraightThroughDeg)
		{
			return 0.0;
		}
		// Recuo para as bordas de dois trechos vizinhos não se cruzarem antes do polígono.
		double Trim = Half / FMath::Tan(FMath::Max(SmallestGap, 0.1) * 0.5);
		Trim = FMath::Clamp(Trim, Half * 0.75, Half * 4.0);
		return FMath::Min(Trim, ShortestEdge * 0.45);
	}

	double RoundaboutOuterM(const FRoadGraph& Graph, const FRoadsConfig& Roads, FRoadNodeId NodeId)
	{
		if (!Graph.IsAlive(NodeId))
		{
			return 0.0;
		}
		const FRoadNode& Node = Graph.GetNode(NodeId);
		const double Island = IslandRadiusM(Roads.Rules, Node.Control);
		if (Island <= 0.0 || Node.Edges.Num() < 2)
		{
			return 0.0;
		}
		return RoundaboutDiscM(Graph, Roads, Node, Island);
	}
}
