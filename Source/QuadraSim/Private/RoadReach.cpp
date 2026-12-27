#include "RoadReach.h"

/** Distância pela estrada de um ponto (com frente para Start) até cada nó do componente; para além de MaxDistance. */
void RoadReach::NodeDistances(const FRoadGraph& Roads, FRoadEdgeId Start, const FVector2D& From, int32 NodeSlots, TArray<double>& OutDistance,
	double MaxDistance)
{
	OutDistance.Init(TNumericLimits<double>::Max(), NodeSlots);
	TArray<TPair<double, int32>> Heap;
	const auto Less = [](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; };
	const FRoadEdge& Edge = Roads.GetEdge(Start);
	for (const FRoadNodeId End : { Edge.A, Edge.B })
	{
		const double Distance = FVector2D::Distance(From, Roads.GetNode(End).Position);
		if (Distance < OutDistance[End.Index])
		{
			OutDistance[End.Index] = Distance;
			Heap.HeapPush({ Distance, End.Index }, Less);
		}
	}
	while (Heap.Num() > 0)
	{
		TPair<double, int32> Top;
		Heap.HeapPop(Top, Less, EAllowShrinking::No);
		if (Top.Key > OutDistance[Top.Value] || Top.Key > MaxDistance)
		{
			continue;
		}
		const FRoadNode& Node = Roads.GetNode(FRoadNodeId{ Top.Value, 0 });
		const FRoadNodeId NodeId{ Top.Value, Node.Generation };
		for (const FRoadEdgeId EdgeId : Node.Edges)
		{
			const FRoadNodeId Next = Roads.OtherEnd(EdgeId, NodeId);
			const double Distance = Top.Key + Roads.GetEdge(EdgeId).Length;
			if (Next.IsSet() && Distance < OutDistance[Next.Index])
			{
				OutDistance[Next.Index] = Distance;
				Heap.HeapPush({ Distance, Next.Index }, Less);
			}
		}
	}
}

double RoadReach::DistanceTo(const FRoadGraph& Roads, const TArray<double>& NodeDistance, FRoadEdgeId ProviderEdge, const FVector2D& ProviderCenter,
	FRoadEdgeId Edge, const FVector2D& Center)
{
	if (Edge == ProviderEdge)
	{
		return FVector2D::Distance(ProviderCenter, Center);
	}
	const FRoadEdge& E = Roads.GetEdge(Edge);
	double Best = TNumericLimits<double>::Max();
	for (const FRoadNodeId End : { E.A, E.B })
	{
		if (NodeDistance[End.Index] < TNumericLimits<double>::Max())
		{
			Best = FMath::Min(Best, NodeDistance[End.Index] + FVector2D::Distance(Roads.GetNode(End).Position, Center));
		}
	}
	return Best;
}

RoadReach::FAccess RoadReach::AccessOf(const FRoadGraph& Roads, FRoadEdgeId Edge, const FVector2D& Center)
{
	FAccess Access;
	Access.Edge = Edge;
	Access.Center = Center;
	const FRoadEdge& E = Roads.GetEdge(Edge);
	const FRoadNodeId Ends[2] = { E.A, E.B };
	for (int32 i = 0; i < 2; ++i)
	{
		Access.Nodes[i] = Ends[i].Index;
		Access.ToNode[i] = FVector2D::Distance(Roads.GetNode(Ends[i]).Position, Center);
	}
	return Access;
}

uint64 RoadReach::NetworkHash(const FRoadGraph& Roads)
{
	uint64 Hash = 14695981039346656037ull;
	auto Mix = [&Hash](uint64 Value)
	{
		Hash = (Hash ^ Value) * 1099511628211ull;
		Hash ^= Hash >> 32;
	};
	auto Bits = [](double Value)
	{
		uint64 Out;
		FMemory::Memcpy(&Out, &Value, sizeof(Out));
		return Out;
	};
	Roads.ForEachNode([&](FRoadNodeId Id, const FRoadNode& Node)
	{
		Mix((static_cast<uint64>(static_cast<uint32>(Id.Index)) << 32) | static_cast<uint32>(Id.Generation));
		Mix(Bits(Node.Position.X));
		Mix(Bits(Node.Position.Y));
	});
	Roads.ForEachEdge([&](FRoadEdgeId Id, const FRoadEdge& Edge)
	{
		Mix((static_cast<uint64>(static_cast<uint32>(Id.Index)) << 32) | static_cast<uint32>(Id.Generation));
		Mix((static_cast<uint64>(static_cast<uint32>(Edge.A.Index)) << 32) | static_cast<uint32>(Edge.B.Index));
		Mix(Bits(Edge.Length));
	});
	return Hash;
}

int32 RoadReach::NodeSlots(const FRoadGraph& Roads)
{
	int32 Slots = 0;
	Roads.ForEachNode([&Slots](FRoadNodeId Id, const FRoadNode&) { Slots = FMath::Max(Slots, Id.Index + 1); });
	return Slots;
}
