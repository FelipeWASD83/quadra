#include "Traffic.h"
#include "BuildingSet.h"
#include "RoadGeometry.h"
#include "Services.h"
#include "ZoneGrid.h"
#include "QuadraSimLog.h"
#include "Algo/BinarySearch.h"
#include "Algo/Reverse.h"
#include "Serialization/Archive.h"

namespace
{
	/** Distâncias até a frente do trecho e comparações de posição (metros). */
	constexpr double EndTolerance = 0.01;
	/** Abaixo disso o veículo conta como parado. */
	constexpr double StoppedMs = 0.5;

	double SpeedMs(const FCityData& Data, int32 Type)
	{
		return Data.Roads.Types.IsValidIndex(Type) ? Data.Roads.Types[Type].SpeedKmh / 3.6 : 10.0;
	}

	int32 LanesOf(const FCityData& Data, int32 Type)
	{
		return Data.Roads.Types.IsValidIndex(Type) ? FMath::Max(1, Data.Roads.Types[Type].LanesPerDirection) : 1;
	}

	double MaxSpeedMs(const FCityData& Data)
	{
		double Max = 1.0;
		for (const FRoadType& Type : Data.Roads.Types)
		{
			Max = FMath::Max(Max, Type.SpeedKmh / 3.6);
		}
		return Max;
	}

	/** Troca entre a posição medida de A para B e a medida no sentido do trecho (a conta é a mesma nos dois jeitos). */
	double AlongInDir(double Along, uint8 Dir, double Length)
	{
		return Dir == 0 ? Along : Length - Along;
	}

	int32 PickWeighted(const TArray<double>& Cumulative, FRandomStream& Random)
	{
		if (Cumulative.Num() == 0 || Cumulative.Last() <= 0.0)
		{
			return INDEX_NONE;
		}
		const double Target = Random.FRand() * Cumulative.Last();
		return FMath::Min(Algo::UpperBound(Cumulative, Target), Cumulative.Num() - 1);
	}
}

void FTrafficSystem::Reset(int32 Seed)
{
	Alive.Reset();
	VEdge.Reset();
	VGen.Reset();
	VDir.Reset();
	VLane.Reset();
	VKind.Reset();
	VPos.Reset();
	VSpeed.Reset();
	VWait.Reset();
	VAge.Reset();
	VFree.Reset();
	VArrive.Reset();
	VStep.Reset();
	VRoute.Reset();
	VDestAlong.Reset();
	VDestPoint.Reset();
	VPrevXY.Reset();
	VXY.Reset();
	VPrevYaw.Reset();
	VYaw.Reset();
	FreeSlots.Reset();
	Lanes.Reset();
	LaneOrder.Reset();
	NodeCarry.Reset();
	NodePasses.Reset();
	Occupancy.Reset();
	PathCache.Reset();
	CongestionClock = 0.0;
	Homes.Reset();
	Jobs.Reset();
	Shops.Reset();
	HomeWeights.Reset();
	JobWeights.Reset();
	ShopWeights.Reset();
	TripWeightsClock = TNumericLimits<double>::Max();
	CommuteCarry = 0.0;
	ShoppingCarry = 0.0;
	SeenRoadVersion = -1;
	CacheRoadVersion = -1;
	NodeSlots = 0;
	Now = 0.0;
	// Sorte própria: ligar o tráfego não muda o crescimento dos prédios de quem já tinha semente.
	Random.Initialize(Seed ^ 0x51ED7A3);
	Stats = FTrafficStats();
}

// ---------------------------------------------------------------------------
// Rotas

void FTrafficSystem::EnsureGraph(const FRoadGraph& Roads)
{
	if (CacheRoadVersion == Roads.GetVersion())
	{
		return;
	}
	CacheRoadVersion = Roads.GetVersion();
	PathCache.Reset();
	NodeSlots = 0;
	Roads.ForEachNode([this](FRoadNodeId Id, const FRoadNode&) { NodeSlots = FMath::Max(NodeSlots, Id.Index + 1); });
	// Ocupação de trecho que mudou de forma não vale mais.
	Occupancy.Reset();
}

FRoadNodeId FTrafficSystem::EndNode(const FRoadGraph& Roads, const FDirectedEdge& Step) const
{
	const FRoadEdge& Edge = Roads.GetEdge(Step.Edge);
	return Step.Dir == 0 ? Edge.B : Edge.A;
}

double FTrafficSystem::EdgeSeconds(const FRoadGraph& Roads, const FCityData& Data, FRoadEdgeId Edge, uint8 Dir, double LengthM, bool bWithCongestion) const
{
	const FRoadEdge& E = Roads.GetEdge(Edge);
	double Seconds = LengthM / SpeedMs(Data, E.Type);
	if (bWithCongestion)
	{
		const double* Occ = Occupancy.Find(OccupancyKey(Edge.Index, Dir));
		Seconds *= 1.0 + Data.Traffic.CongestionWeight * (Occ ? *Occ : 0.0);
	}
	return Seconds;
}

FTrafficSystem::FPathResult FTrafficSystem::FindPath(const FRoadGraph& Roads, const FCityData& Data, FRoadNodeId Start, FRoadNodeId Target)
{
	FPathResult Result;
	if (Start == Target)
	{
		Result.bOk = true;
		return Result;
	}
	const uint64 Key = (static_cast<uint64>(Start.Index) << 32) | static_cast<uint32>(Target.Index);
	if (const FPathResult* Cached = PathCache.Find(Key))
	{
		++Stats.CacheHits;
		return *Cached;
	}
	++Stats.CacheMisses;

	if (SearchCost.Num() < NodeSlots)
	{
		SearchCost.SetNumZeroed(NodeSlots);
		SearchStamp.SetNumZeroed(NodeSlots);
		SearchEdge.SetNum(NodeSlots);
		SearchPrev.SetNumZeroed(NodeSlots);
	}
	++SearchCounter;
	const double InvMaxSpeed = 1.0 / MaxSpeedMs(Data);
	const FVector2D Goal = Roads.GetNode(Target).Position;
	auto Heuristic = [&](int32 Node) { return FVector2D::Distance(Roads.GetNode(FRoadNodeId{ Node, 0 }).Position, Goal) * InvMaxSpeed; };

	struct FOpen
	{
		double F;
		int32 Node;
	};
	// Empate desfeito pelo índice do nó: a mesma pergunta sempre devolve a mesma rota.
	const auto Less = [](const FOpen& A, const FOpen& B) { return A.F < B.F || (A.F == B.F && A.Node < B.Node); };
	TArray<FOpen> Open;
	SearchStamp[Start.Index] = SearchCounter;
	SearchCost[Start.Index] = 0.0;
	SearchPrev[Start.Index] = INDEX_NONE;
	Open.HeapPush({ Heuristic(Start.Index), Start.Index }, Less);
	bool bFound = false;
	while (Open.Num() > 0)
	{
		FOpen Top;
		Open.HeapPop(Top, Less, EAllowShrinking::No);
		const double G = SearchCost[Top.Node];
		if (Top.F > G + Heuristic(Top.Node) + 1e-9)
		{
			continue;
		}
		if (Top.Node == Target.Index)
		{
			bFound = true;
			break;
		}
		const FRoadNode& Node = Roads.GetNode(FRoadNodeId{ Top.Node, 0 });
		const FRoadNodeId NodeId{ Top.Node, Node.Generation };
		for (const FRoadEdgeId EdgeId : Node.Edges)
		{
			const FRoadEdge& Edge = Roads.GetEdge(EdgeId);
			const uint8 Dir = Edge.A == NodeId ? 0 : 1;
			const FRoadNodeId Next = Dir == 0 ? Edge.B : Edge.A;
			const double Cost = G + EdgeSeconds(Roads, Data, EdgeId, Dir, Edge.Length, true);
			if (SearchStamp[Next.Index] != SearchCounter || Cost < SearchCost[Next.Index])
			{
				SearchStamp[Next.Index] = SearchCounter;
				SearchCost[Next.Index] = Cost;
				SearchPrev[Next.Index] = Top.Node;
				SearchEdge[Next.Index] = EdgeId;
				Open.HeapPush({ Cost + Heuristic(Next.Index), Next.Index }, Less);
			}
		}
	}
	if (bFound)
	{
		Result.bOk = true;
		Result.Seconds = SearchCost[Target.Index];
		for (int32 Node = Target.Index; SearchPrev[Node] != INDEX_NONE; Node = SearchPrev[Node])
		{
			const FRoadEdgeId EdgeId = SearchEdge[Node];
			const FRoadEdge& Edge = Roads.GetEdge(EdgeId);
			Result.Steps.Add(FDirectedEdge{ EdgeId, static_cast<uint8>(Edge.B.Index == Node ? 0 : 1) });
		}
		Algo::Reverse(Result.Steps);
	}
	PathCache.Add(Key, Result);
	return Result;
}

FTrafficRoute FTrafficSystem::FindRoute(const FRoadGraph& Roads, const FCityData& Data, FRoadEdgeId From, double FromAlongA, FRoadEdgeId To, double ToAlongA, int32 ForcedDir)
{
	FTrafficRoute Best;
	EnsureGraph(Roads);
	if (!Roads.IsAlive(From) || !Roads.IsAlive(To))
	{
		return Best;
	}
	const FRoadEdge& FromEdge = Roads.GetEdge(From);
	const FRoadEdge& ToEdge = Roads.GetEdge(To);
	FromAlongA = FMath::Clamp(FromAlongA, 0.0, FromEdge.Length);
	ToAlongA = FMath::Clamp(ToAlongA, 0.0, ToEdge.Length);
	double BestSeconds = TNumericLimits<double>::Max();

	auto Consider = [&](double Seconds, TArray<FDirectedEdge>&& Steps, double StartAlong, double DestAlong)
	{
		if (Seconds < BestSeconds)
		{
			BestSeconds = Seconds;
			Best.bOk = true;
			Best.Steps = MoveTemp(Steps);
			Best.StartAlong = StartAlong;
			Best.DestAlong = DestAlong;
		}
	};

	for (uint8 StartDir = 0; StartDir < 2; ++StartDir)
	{
		if (ForcedDir != INDEX_NONE && ForcedDir != StartDir)
		{
			continue;
		}
		const double StartAlong = AlongInDir(FromAlongA, StartDir, FromEdge.Length);
		const double StartSeconds = EdgeSeconds(Roads, Data, From, StartDir, FromEdge.Length - StartAlong, true);
		if (From == To)
		{
			const double DestAlong = AlongInDir(ToAlongA, StartDir, ToEdge.Length);
			if (DestAlong >= StartAlong)
			{
				Consider(EdgeSeconds(Roads, Data, From, StartDir, DestAlong - StartAlong, true), { FDirectedEdge{ From, StartDir } }, StartAlong, DestAlong);
			}
		}
		const FRoadNodeId StartNode = StartDir == 0 ? FromEdge.B : FromEdge.A;
		for (uint8 DestDir = 0; DestDir < 2; ++DestDir)
		{
			const double DestAlong = AlongInDir(ToAlongA, DestDir, ToEdge.Length);
			const FRoadNodeId Entry = DestDir == 0 ? ToEdge.A : ToEdge.B;
			const FPathResult Path = FindPath(Roads, Data, StartNode, Entry);
			if (!Path.bOk)
			{
				continue;
			}
			const double Seconds = StartSeconds + Path.Seconds + EdgeSeconds(Roads, Data, To, DestDir, DestAlong, true);
			if (Seconds >= BestSeconds)
			{
				continue;
			}
			TArray<FDirectedEdge> Steps;
			Steps.Reserve(Path.Steps.Num() + 2);
			Steps.Add(FDirectedEdge{ From, StartDir });
			Steps.Append(Path.Steps);
			Steps.Add(FDirectedEdge{ To, DestDir });
			Consider(Seconds, MoveTemp(Steps), StartAlong, DestAlong);
		}
	}
	if (!Best.bOk)
	{
		return Best;
	}
	Best.Seconds = BestSeconds;
	// Comprimento e tempo de estrada livre, trecho a trecho (o primeiro e o último só em parte).
	for (int32 i = 0; i < Best.Steps.Num(); ++i)
	{
		const FDirectedEdge& Step = Best.Steps[i];
		const double Length = Roads.GetEdge(Step.Edge).Length;
		double Part = Length;
		if (Best.Steps.Num() == 1)
		{
			Part = Best.DestAlong - Best.StartAlong;
		}
		else if (i == 0)
		{
			Part = Length - Best.StartAlong;
		}
		else if (i == Best.Steps.Num() - 1)
		{
			Part = Best.DestAlong;
		}
		Best.LengthM += Part;
		Best.FreeSeconds += EdgeSeconds(Roads, Data, Step.Edge, Step.Dir, Part, false);
	}
	return Best;
}

void FTrafficSystem::RefreshCongestion(const FRoadGraph& Roads, const FCityData& Data)
{
	EnsureGraph(Roads);
	Occupancy.Reset();
	PathCache.Reset();
	CongestionClock = 0.0;
	const double Spacing = Data.Traffic.VehicleLengthM + Data.Traffic.MinGapM;
	TMap<uint64, int32> Counts;
	for (int32 Slot = 0; Slot < Alive.Num(); ++Slot)
	{
		if (Alive[Slot])
		{
			++Counts.FindOrAdd(OccupancyKey(VEdge[Slot], VDir[Slot]));
		}
	}
	for (const TPair<uint64, int32>& Pair : Counts)
	{
		const int32 EdgeIndex = static_cast<int32>(Pair.Key >> 1);
		const FRoadEdge& Edge = Roads.GetEdge(FRoadEdgeId{ EdgeIndex, 0 });
		const double Capacity = FMath::Max(1.0, Edge.Length * LanesOf(Data, Edge.Type) / Spacing);
		Occupancy.Add(Pair.Key, FMath::Min(1.5, Pair.Value / Capacity));
	}
}

// ---------------------------------------------------------------------------
// Veículos e faixas

int32 FTrafficSystem::AllocateSlot()
{
	int32 Slot;
	if (FreeSlots.Num() > 0)
	{
		Slot = FreeSlots.Pop(EAllowShrinking::No);
	}
	else
	{
		Slot = Alive.Add(false);
		VEdge.AddZeroed();
		VGen.AddZeroed();
		VDir.AddZeroed();
		VLane.AddZeroed();
		VKind.Add(ETripKind::Test);
		VPos.AddZeroed();
		VSpeed.AddZeroed();
		VWait.AddZeroed();
		VAge.AddZeroed();
		VFree.AddZeroed();
		VArrive.AddZeroed();
		VStep.AddZeroed();
		VRoute.AddDefaulted();
		VDestAlong.AddZeroed();
		VDestPoint.AddZeroed();
		VPrevXY.AddZeroed();
		VXY.AddZeroed();
		VPrevYaw.AddZeroed();
		VYaw.AddZeroed();
	}
	Alive[Slot] = true;
	++Stats.Vehicles;
	return Slot;
}

void FTrafficSystem::Despawn(int32 Slot)
{
	if (!IsAlive(Slot))
	{
		return;
	}
	Alive[Slot] = false;
	VRoute[Slot].Reset();
	FreeSlots.Add(Slot);
	--Stats.Vehicles;
}

void FTrafficSystem::RecordTrip(ETripKind Kind, bool bSuccess, const FCityData& Data)
{
	const double Alpha = 1.0 / FMath::Max(1, Data.Traffic.EffectWindowTrips);
	const double Value = bSuccess ? 1.0 : 0.0;
	if (Kind == ETripKind::Commute)
	{
		Stats.CommuteEfficiency += (Value - Stats.CommuteEfficiency) * Alpha;
	}
	else if (Kind == ETripKind::Shopping)
	{
		Stats.ShoppingEfficiency += (Value - Stats.ShoppingEfficiency) * Alpha;
	}
}

void FTrafficSystem::FinishTrip(int32 Slot, bool bArrived, const FCityData& Data)
{
	bool bSuccess = false;
	if (bArrived)
	{
		++Stats.Arrived;
		const bool bLate = VAge[Slot] > VFree[Slot] * Data.Traffic.LateFactor + Data.Traffic.LateAllowanceS;
		Stats.Late += bLate ? 1 : 0;
		bSuccess = !bLate;
	}
	else
	{
		++Stats.GaveUp;
	}
	RecordTrip(VKind[Slot], bSuccess, Data);
	Despawn(Slot);
}

TArray<int32>& FTrafficSystem::GetLane(uint64 Key)
{
	if (TArray<int32>* Found = Lanes.Find(Key))
	{
		return *Found;
	}
	// A ordem das faixas decide a ordem de processamento: sempre crescente, para o resultado não depender da memória.
	LaneOrder.Insert(Key, Algo::LowerBound(LaneOrder, Key));
	return Lanes.Add(Key);
}

int32 FTrafficSystem::PickEntryLane(const FRoadGraph& Roads, const FCityData& Data, const FDirectedEdge& Step) const
{
	const FRoadEdge& Edge = Roads.GetEdge(Step.Edge);
	const double Need = Data.Traffic.VehicleLengthM + Data.Traffic.MinGapM;
	int32 BestLane = INDEX_NONE;
	double BestRoom = -1.0;
	for (int32 Lane = 0; Lane < LanesOf(Data, Edge.Type); ++Lane)
	{
		const TArray<int32>* Queue = Lanes.Find(LaneKey(Step.Edge.Index, Step.Dir, Lane));
		const double Room = Queue && Queue->Num() > 0 ? VPos[Queue->Last()] : TNumericLimits<double>::Max();
		if (Room >= Need && Room > BestRoom)
		{
			BestRoom = Room;
			BestLane = Lane;
		}
	}
	return BestLane;
}

bool FTrafficSystem::InsertInLane(int32 Slot, const FCityData& Data, int32 LaneCount)
{
	const double Need = Data.Traffic.VehicleLengthM + Data.Traffic.MinGapM;
	const double Pos = VPos[Slot];
	int32 BestLane = INDEX_NONE;
	int32 BestIndex = 0;
	double BestRoom = -1.0;
	for (int32 Lane = 0; Lane < LaneCount; ++Lane)
	{
		const TArray<int32>* Queue = Lanes.Find(LaneKey(VEdge[Slot], VDir[Slot], Lane));
		int32 Index = 0;
		double Room = TNumericLimits<double>::Max();
		if (Queue)
		{
			// A fila vai da frente (posição maior) para trás.
			while (Index < Queue->Num() && VPos[(*Queue)[Index]] > Pos)
			{
				++Index;
			}
			if (Index > 0)
			{
				Room = FMath::Min(Room, VPos[(*Queue)[Index - 1]] - Pos);
			}
			if (Index < Queue->Num())
			{
				Room = FMath::Min(Room, Pos - VPos[(*Queue)[Index]]);
			}
		}
		if (Room >= Need && Room > BestRoom)
		{
			BestRoom = Room;
			BestLane = Lane;
			BestIndex = Index;
		}
	}
	if (BestLane == INDEX_NONE)
	{
		return false;
	}
	VLane[Slot] = static_cast<uint8>(BestLane);
	GetLane(LaneKey(VEdge[Slot], VDir[Slot], BestLane)).Insert(Slot, BestIndex);
	return true;
}

void FTrafficSystem::RebuildLanes()
{
	Lanes.Reset();
	LaneOrder.Reset();
	for (int32 Slot = 0; Slot < Alive.Num(); ++Slot)
	{
		if (Alive[Slot])
		{
			GetLane(LaneKey(VEdge[Slot], VDir[Slot], VLane[Slot])).Add(Slot);
		}
	}
	for (TPair<uint64, TArray<int32>>& Pair : Lanes)
	{
		Pair.Value.Sort([this](int32 A, int32 B) { return VPos[A] > VPos[B] || (VPos[A] == VPos[B] && A < B); });
	}
}

FTrafficSystem::FVehicleView FTrafficSystem::GetView(int32 Slot) const
{
	FVehicleView View;
	View.PrevXY = VPrevXY[Slot];
	View.XY = VXY[Slot];
	View.PrevYawDeg = VPrevYaw[Slot];
	View.YawDeg = VYaw[Slot];
	View.SpeedMs = VSpeed[Slot];
	View.Kind = VKind[Slot];
	return View;
}

namespace
{
	/**
	 * Quanto da ponta do trecho fica dentro do cruzamento: metade da via mais
	 * larga que chega ao nó. Ponta solta (sem cruzamento) não recua.
	 */
	double Setback(const FRoadGraph& Roads, const FCityData& Data, FRoadNodeId Node)
	{
		const FRoadNode& N = Roads.GetNode(Node);
		if (N.Edges.Num() < 2)
		{
			return 0.0;
		}
		double Half = 0.0;
		for (const FRoadEdgeId EdgeId : N.Edges)
		{
			const int32 Type = Roads.GetEdge(EdgeId).Type;
			Half = FMath::Max(Half, Data.Roads.Types.IsValidIndex(Type) ? Data.Roads.Types[Type].WidthM * 0.5 : 4.0);
		}
		return Half + 0.5;
	}
}

double FTrafficSystem::GetDrawnAlongA(const FRoadGraph& Roads, const FCityData& Data, int32 Slot) const
{
	const FRoadEdge& Edge = Roads.GetEdge(FRoadEdgeId{ VEdge[Slot], VGen[Slot] });
	// Só no desenho: a simulação anda de centro a centro de cruzamento; aqui o carro para
	// antes da via que cruza e sai do outro lado dela, em vez de esperar no meio do cruzamento.
	const FRoadNodeId StartNode = VDir[Slot] == 0 ? Edge.A : Edge.B;
	const FRoadNodeId EndNodeId = VDir[Slot] == 0 ? Edge.B : Edge.A;
	double Start = Setback(Roads, Data, StartNode);
	double End = Setback(Roads, Data, EndNodeId);
	const double MaxShare = 0.35;
	Start = FMath::Min(Start, Edge.Length * MaxShare);
	End = FMath::Min(End, Edge.Length * MaxShare);
	const double Drawn = Start + VPos[Slot] / FMath::Max(Edge.Length, 0.01) * (Edge.Length - Start - End);
	return AlongInDir(Drawn, VDir[Slot], Edge.Length);
}

void FTrafficSystem::ComputeWorld(const FRoadGraph& Roads, const FCityData& Data, int32 Slot, FVector2D& OutXY, float& OutYaw) const
{
	const FRoadEdge& Edge = Roads.GetEdge(FRoadEdgeId{ VEdge[Slot], VGen[Slot] });
	const RoadGeometry::FPolylinePoint Point = RoadGeometry::PointAt(Edge.Points, GetDrawnAlongA(Roads, Data, Slot));
	const FVector2D Forward = (VDir[Slot] == 0 ? Point.Tangent : -Point.Tangent).GetSafeNormal();
	// Anda pela direita do sentido (no plano da Unreal, a direita de X é +Y).
	const FVector2D Right(-Forward.Y, Forward.X);
	const int32 LaneCount = LanesOf(Data, Edge.Type);
	const double LaneWidth = (Data.Roads.Types.IsValidIndex(Edge.Type) ? Data.Roads.Types[Edge.Type].WidthM : 8.0) / (2.0 * LaneCount);
	OutXY = Point.Point + Right * LaneWidth * (VLane[Slot] + 0.5);
	OutYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Forward.Y, Forward.X)));
}

void FTrafficSystem::UpdateWorld(const FRoadGraph& Roads, const FCityData& Data, bool bShiftPrevious)
{
	for (int32 Slot = 0; Slot < Alive.Num(); ++Slot)
	{
		if (!Alive[Slot])
		{
			continue;
		}
		if (bShiftPrevious)
		{
			VPrevXY[Slot] = VXY[Slot];
			VPrevYaw[Slot] = VYaw[Slot];
		}
		ComputeWorld(Roads, Data, Slot, VXY[Slot], VYaw[Slot]);
	}
}

int32 FTrafficSystem::Spawn(const FRoadGraph& Roads, const FCityData& Data, FRoadEdgeId From, double FromAlongA, FRoadEdgeId To, double ToAlongA, ETripKind Kind)
{
	if (Stats.Vehicles >= Data.Traffic.MaxVehicles)
	{
		return INDEX_NONE;
	}
	FTrafficRoute Route = FindRoute(Roads, Data, From, FromAlongA, To, ToAlongA);
	if (!Route.bOk)
	{
		++Stats.NoRoute;
		RecordTrip(Kind, false, Data);
		return INDEX_NONE;
	}
	const int32 Slot = AllocateSlot();
	const FDirectedEdge First = Route.Steps[0];
	VEdge[Slot] = First.Edge.Index;
	VGen[Slot] = First.Edge.Generation;
	VDir[Slot] = First.Dir;
	VKind[Slot] = Kind;
	VPos[Slot] = Route.StartAlong;
	VSpeed[Slot] = 0.0;
	VWait[Slot] = 0.0;
	VAge[Slot] = 0.0;
	VFree[Slot] = Route.FreeSeconds;
	VArrive[Slot] = -1.0;
	VStep[Slot] = 0;
	VDestAlong[Slot] = Route.DestAlong;
	VDestPoint[Slot] = RoadGeometry::PointAt(Roads.GetEdge(To).Points, ToAlongA).Point;
	VRoute[Slot] = MoveTemp(Route.Steps);
	if (!InsertInLane(Slot, Data, LanesOf(Data, Roads.GetEdge(First.Edge).Type)))
	{
		// Sem espaço na rua agora: a viagem não sai, mas também não conta como falha.
		Despawn(Slot);
		return INDEX_NONE;
	}
	ComputeWorld(Roads, Data, Slot, VXY[Slot], VYaw[Slot]);
	VPrevXY[Slot] = VXY[Slot];
	VPrevYaw[Slot] = VYaw[Slot];
	++Stats.Spawned;
	return Slot;
}

int32 FTrafficSystem::SpawnRandom(int32 Count, const FRoadGraph& Roads, const FCityData& Data)
{
	TArray<FRoadEdgeId> Edges;
	Roads.ForEachEdge([&Edges](FRoadEdgeId Id, const FRoadEdge&) { Edges.Add(Id); });
	if (Edges.Num() == 0)
	{
		return 0;
	}
	int32 Spawned = 0;
	for (int32 i = 0; i < Count; ++i)
	{
		const FRoadEdgeId From = Edges[Random.RandRange(0, Edges.Num() - 1)];
		const FRoadEdgeId To = Edges[Random.RandRange(0, Edges.Num() - 1)];
		const double FromAlong = Random.FRand() * Roads.GetEdge(From).Length;
		const double ToAlong = Random.FRand() * Roads.GetEdge(To).Length;
		Spawned += Spawn(Roads, Data, From, FromAlong, To, ToAlong, ETripKind::Test) != INDEX_NONE ? 1 : 0;
	}
	return Spawned;
}

// ---------------------------------------------------------------------------
// O passo

void FTrafficSystem::Step(double Dt, const FRoadGraph& Roads, const FBuildingSet& Buildings, const FZoneGrid& Zones, const FCityData& Data, int64 Employed, int64 Residents)
{
	const double StartTime = FPlatformTime::Seconds();
	Now += Dt;
	EnsureGraph(Roads);
	if (SeenRoadVersion != Roads.GetVersion())
	{
		Revalidate(Roads, Data);
		SeenRoadVersion = Roads.GetVersion();
	}
	CongestionClock += Dt;
	if (CongestionClock >= Data.Traffic.CongestionRefreshS)
	{
		RefreshCongestion(Roads, Data);
	}
	SpawnTrips(Dt, Roads, Buildings, Zones, Data, Employed, Residents);
	ProcessIntersections(Dt, Roads, Data);
	Move(Dt, Roads, Data);
	UpdateWorld(Roads, Data, true);
	Stats.LastStepMs = (FPlatformTime::Seconds() - StartTime) * 1000.0;
}

void FTrafficSystem::Revalidate(const FRoadGraph& Roads, const FCityData& Data)
{
	int32 Removed = 0;
	for (int32 Slot = 0; Slot < Alive.Num(); ++Slot)
	{
		if (!Alive[Slot])
		{
			continue;
		}
		// Onde o veículo está agora, num trecho vivo.
		FRoadEdgeId Current{ VEdge[Slot], VGen[Slot] };
		double AlongA = 0.0;
		int32 Dir = VDir[Slot];
		if (Roads.IsAlive(Current))
		{
			AlongA = AlongInDir(VPos[Slot], VDir[Slot], Roads.GetEdge(Current).Length);
		}
		else
		{
			// O trecho foi cortado ou fundido: acha o trecho novo debaixo do carro, no mesmo sentido.
			Current = Roads.FindNearestEdge(VXY[Slot], Data.Roads.MaxWidthM(), &AlongA);
			if (!Current.IsSet())
			{
				Despawn(Slot);
				++Removed;
				continue;
			}
			const FVector2D Heading(FMath::Cos(FMath::DegreesToRadians(VYaw[Slot])), FMath::Sin(FMath::DegreesToRadians(VYaw[Slot])));
			const FVector2D Tangent = RoadGeometry::PointAt(Roads.GetEdge(Current).Points, AlongA).Tangent;
			Dir = FVector2D::DotProduct(Tangent, Heading) >= 0.0 ? 0 : 1;
		}
		// Destino: o mesmo trecho se ainda existe; senão o trecho novo no mesmo ponto.
		const FDirectedEdge LastStep = VRoute[Slot].Last();
		FRoadEdgeId Dest = LastStep.Edge;
		double DestAlongA = 0.0;
		if (Roads.IsAlive(Dest))
		{
			DestAlongA = AlongInDir(VDestAlong[Slot], LastStep.Dir, Roads.GetEdge(Dest).Length);
		}
		else
		{
			Dest = Roads.FindNearestEdge(VDestPoint[Slot], Data.Roads.MaxWidthM(), &DestAlongA);
		}
		FTrafficRoute Route;
		if (Dest.IsSet())
		{
			Route = FindRoute(Roads, Data, Current, AlongA, Dest, DestAlongA, Dir);
		}
		if (!Route.bOk)
		{
			Despawn(Slot);
			++Removed;
			continue;
		}
		VEdge[Slot] = Route.Steps[0].Edge.Index;
		VGen[Slot] = Route.Steps[0].Edge.Generation;
		VDir[Slot] = Route.Steps[0].Dir;
		VLane[Slot] = static_cast<uint8>(FMath::Min<int32>(VLane[Slot], LanesOf(Data, Roads.GetEdge(Route.Steps[0].Edge).Type) - 1));
		VPos[Slot] = Route.StartAlong;
		VDestAlong[Slot] = Route.DestAlong;
		VArrive[Slot] = -1.0;
		VStep[Slot] = 0;
		VRoute[Slot] = MoveTemp(Route.Steps);
		++Stats.Rerouted;
	}
	RebuildLanes();
	// Dois carros que caíram no mesmo lugar (trechos fundidos): o de trás recua, ou sai se não cabe.
	const double Need = Data.Traffic.VehicleLengthM + Data.Traffic.MinGapM;
	for (const uint64 Key : LaneOrder)
	{
		TArray<int32>& Queue = Lanes[Key];
		for (int32 i = 1; i < Queue.Num(); ++i)
		{
			const double Limit = VPos[Queue[i - 1]] - Need;
			if (VPos[Queue[i]] > Limit)
			{
				if (Limit < 0.0)
				{
					Despawn(Queue[i]);
					++Removed;
					Queue.RemoveAt(i--);
					continue;
				}
				VPos[Queue[i]] = Limit;
			}
		}
	}
	Stats.Removed += Removed;
	UpdateWorld(Roads, Data, false);
	if (Removed > 0)
	{
		UE_LOG(LogTraffic, Log, TEXT("Estrada mudou: %d veículo(s) sem caminho saíram, %d refizeram a rota"), Removed, Stats.Vehicles);
	}
}

void FTrafficSystem::RebuildTripWeights(const FBuildingSet& Buildings, const FZoneGrid& Zones, const FRoadGraph& Roads, const FCityData& Data)
{
	Homes.Reset();
	Jobs.Reset();
	Shops.Reset();
	Buildings.ForEach([&](int32, const FBuilding& Building)
	{
		if (Building.IsPublic() || Building.bAbandoned)
		{
			return;
		}
		const FRoadEdgeId Edge = FCityServices::AccessEdgeOf(Building, Zones);
		if (!Edge.IsSet() || !Roads.IsAlive(Edge))
		{
			return;
		}
		FTripPoint Point;
		Point.Edge = Edge;
		Point.AlongA = RoadGeometry::Closest(Roads.GetEdge(Edge).Points, Building.Center).Along;
		const FBuildingType& Type = Data.Buildings.Types[Building.Type];
		if (Building.Occupants > 0)
		{
			Point.Weight = Building.Occupants;
			Homes.Add(Point);
		}
		if (Type.Jobs > 0)
		{
			Point.Weight = Type.Jobs;
			Jobs.Add(Point);
			if (Data.Zones.Types.IsValidIndex(Building.Zone) && Data.Zones.Types[Building.Zone].Role == EZoneRole::Commerce)
			{
				Shops.Add(Point);
			}
		}
	});
	auto Accumulate = [](const TArray<FTripPoint>& Points, TArray<double>& Out)
	{
		Out.Reset(Points.Num());
		double Sum = 0.0;
		for (const FTripPoint& Point : Points)
		{
			Sum += Point.Weight;
			Out.Add(Sum);
		}
	};
	Accumulate(Homes, HomeWeights);
	Accumulate(Jobs, JobWeights);
	Accumulate(Shops, ShopWeights);
}

void FTrafficSystem::SpawnTrips(double Dt, const FRoadGraph& Roads, const FBuildingSet& Buildings, const FZoneGrid& Zones, const FCityData& Data, int64 Employed, int64 Residents)
{
	const FTrafficConfig& T = Data.Traffic;
	TripWeightsClock += Dt;
	if (TripWeightsClock >= T.CongestionRefreshS)
	{
		RebuildTripWeights(Buildings, Zones, Roads, Data);
		TripWeightsClock = 0.0;
	}
	// Hora do dia: interpola entre as duas horas cheias da curva.
	const int32 H0 = FMath::Clamp(FMath::FloorToInt32(HourOfDay), 0, 23);
	const double Hourly = FMath::Lerp(T.HourlyTrips[H0], T.HourlyTrips[(H0 + 1) % 24], HourOfDay - FMath::FloorToDouble(HourOfDay));
	const double PerPersonPerS = Hourly / (T.SecondsBetweenTrips * T.PeoplePerVehicle);
	CommuteCarry += Employed * PerPersonPerS * Dt;
	ShoppingCarry += Residents * T.ShoppingShare * PerPersonPerS * Dt;

	auto Run = [&](double& Carry, const TArray<FTripPoint>& Destinations, const TArray<double>& DestWeights, ETripKind Kind)
	{
		while (Carry >= 1.0)
		{
			Carry -= 1.0;
			const int32 Home = PickWeighted(HomeWeights, Random);
			const int32 Dest = PickWeighted(DestWeights, Random);
			if (Home == INDEX_NONE || Dest == INDEX_NONE || Stats.Vehicles >= T.MaxVehicles)
			{
				continue;
			}
			Spawn(Roads, Data, Homes[Home].Edge, Homes[Home].AlongA, Destinations[Dest].Edge, Destinations[Dest].AlongA, Kind);
		}
	};
	Run(CommuteCarry, Jobs, JobWeights, ETripKind::Commute);
	Run(ShoppingCarry, Shops, ShopWeights, ETripKind::Shopping);
}

void FTrafficSystem::ProcessIntersections(double Dt, const FRoadGraph& Roads, const FCityData& Data)
{
	const FTrafficConfig& T = Data.Traffic;
	// Quem chegou ao fim do trecho pede passagem ao nó da frente.
	TMap<int32, TArray<int32>> Requests;
	for (const uint64 Key : LaneOrder)
	{
		const TArray<int32>& Queue = Lanes[Key];
		if (Queue.Num() > 0 && VArrive[Queue[0]] >= 0.0)
		{
			const int32 Slot = Queue[0];
			Requests.FindOrAdd(EndNode(Roads, VRoute[Slot][VStep[Slot]]).Index).Add(Slot);
		}
	}
	TArray<int32> Nodes;
	Requests.GetKeys(Nodes);
	Nodes.Sort();
	for (const int32 Node : Nodes)
	{
		TArray<int32>& Waiting = Requests[Node];
		auto Priority = [&](int32 Slot)
		{
			return SpeedMs(Data, Roads.GetEdge(FRoadEdgeId{ VEdge[Slot], VGen[Slot] }).Type);
		};
		// Quem espera há muito passa na frente de tudo (senão a rua pequena nunca entra na avenida).
		const double Promote = T.MaxWaitS * 0.5;
		Waiting.Sort([&](int32 A, int32 B)
		{
			const bool PromotedA = VWait[A] >= Promote;
			const bool PromotedB = VWait[B] >= Promote;
			if (PromotedA != PromotedB)
			{
				return PromotedA;
			}
			const double PriorityA = Priority(A);
			const double PriorityB = Priority(B);
			if (PriorityA != PriorityB)
			{
				return PriorityA > PriorityB;
			}
			if (VArrive[A] != VArrive[B])
			{
				return VArrive[A] < VArrive[B];
			}
			return A < B;
		});
		double& Carry = NodeCarry.FindOrAdd(Node);
		Carry += T.NodeThroughputPerS * Dt;
		int32 Granted = 0;
		for (const int32 Slot : Waiting)
		{
			if (Granted >= FMath::FloorToInt32(Carry))
			{
				break;
			}
			const FDirectedEdge Next = VRoute[Slot][VStep[Slot] + 1];
			if (!Roads.IsAlive(Next.Edge))
			{
				continue;
			}
			const int32 Lane = PickEntryLane(Roads, Data, Next);
			if (Lane == INDEX_NONE)
			{
				continue;
			}
			Lanes[LaneKey(VEdge[Slot], VDir[Slot], VLane[Slot])].RemoveAt(0);
			++VStep[Slot];
			VEdge[Slot] = Next.Edge.Index;
			VGen[Slot] = Next.Edge.Generation;
			VDir[Slot] = Next.Dir;
			VLane[Slot] = static_cast<uint8>(Lane);
			VPos[Slot] = 0.0;
			VArrive[Slot] = -1.0;
			VWait[Slot] = 0.0;
			GetLane(LaneKey(Next.Edge.Index, Next.Dir, Lane)).Add(Slot);
			++Granted;
			++NodePasses.FindOrAdd(Node);
			++Stats.NodePasses;
		}
		// Sobra no máximo um carro de crédito: cruzamento parado não junta passagem para soltar de uma vez.
		Carry = FMath::Min(Carry - Granted, 1.0);
	}
}

void FTrafficSystem::Move(double Dt, const FRoadGraph& Roads, const FCityData& Data)
{
	const FTrafficConfig& T = Data.Traffic;
	const double Need = T.VehicleLengthM + T.MinGapM;
	TArray<TPair<int32, bool>> Done;
	double SpeedSum = 0.0;
	for (const uint64 Key : LaneOrder)
	{
		const TArray<int32>& Queue = Lanes[Key];
		for (int32 i = 0; i < Queue.Num(); ++i)
		{
			const int32 Slot = Queue[i];
			const FRoadEdge& Edge = Roads.GetEdge(FRoadEdgeId{ VEdge[Slot], VGen[Slot] });
			const bool bFinal = VStep[Slot] == VRoute[Slot].Num() - 1;
			double Limit = bFinal ? VDestAlong[Slot] : Edge.Length;
			if (i > 0)
			{
				Limit = FMath::Min(Limit, VPos[Queue[i - 1]] - Need);
			}
			double Speed = FMath::Min(VSpeed[Slot] + T.AccelerationMs2 * WeatherSpeed * Dt, SpeedMs(Data, Edge.Type) * WeatherSpeed);
			const double Room = FMath::Max(0.0, Limit - VPos[Slot]);
			if (Speed * Dt > Room)
			{
				Speed = Room / Dt;
			}
			VPos[Slot] += Speed * Dt;
			VSpeed[Slot] = Speed;
			VAge[Slot] += Dt;
			VWait[Slot] = Speed < StoppedMs ? VWait[Slot] + Dt : 0.0;
			SpeedSum += Speed;
			if (bFinal && VPos[Slot] >= VDestAlong[Slot] - EndTolerance)
			{
				Done.Add({ Slot, true });
			}
			else if (VWait[Slot] > T.MaxWaitS)
			{
				Done.Add({ Slot, false });
			}
			else if (!bFinal && i == 0 && VPos[Slot] >= Edge.Length - EndTolerance && VArrive[Slot] < 0.0)
			{
				VArrive[Slot] = Now;
			}
		}
	}
	Stats.MeanSpeedKmh = Stats.Vehicles > 0 ? SpeedSum / Stats.Vehicles * 3.6 : 0.0;
	int32 GaveUp = 0;
	for (const TPair<int32, bool>& Item : Done)
	{
		const int32 Slot = Item.Key;
		Lanes[LaneKey(VEdge[Slot], VDir[Slot], VLane[Slot])].Remove(Slot);
		GaveUp += Item.Value ? 0 : 1;
		FinishTrip(Slot, Item.Value, Data);
	}
	if (GaveUp > 0)
	{
		UE_LOG(LogTraffic, Verbose, TEXT("%d veículo(s) desistiram depois de %.0f s parados"), GaveUp, T.MaxWaitS);
	}
}

// ---------------------------------------------------------------------------
// Conferência

TArray<FString> FTrafficSystem::Validate(const FRoadGraph& Roads, const FCityData& Data) const
{
	TArray<FString> Problems;
	const double Need = Data.Traffic.VehicleLengthM + Data.Traffic.MinGapM;
	int32 InLanes = 0;
	for (const uint64 Key : LaneOrder)
	{
		const TArray<int32>& Queue = Lanes[Key];
		for (int32 i = 0; i < Queue.Num(); ++i)
		{
			const int32 Slot = Queue[i];
			++InLanes;
			if (!IsAlive(Slot))
			{
				Problems.Add(FString::Printf(TEXT("faixa com veículo morto %d"), Slot));
				continue;
			}
			if (LaneKey(VEdge[Slot], VDir[Slot], VLane[Slot]) != Key)
			{
				Problems.Add(FString::Printf(TEXT("veículo %d na faixa errada"), Slot));
			}
			if (!Roads.IsAlive(FRoadEdgeId{ VEdge[Slot], VGen[Slot] }))
			{
				Problems.Add(FString::Printf(TEXT("veículo %d em trecho morto"), Slot));
				continue;
			}
			const double Length = Roads.GetEdge(FRoadEdgeId{ VEdge[Slot], VGen[Slot] }).Length;
			if (VPos[Slot] < -EndTolerance || VPos[Slot] > Length + EndTolerance)
			{
				Problems.Add(FString::Printf(TEXT("veículo %d fora do trecho (%.2f de %.2f)"), Slot, VPos[Slot], Length));
			}
			if (i > 0 && VPos[Queue[i - 1]] - VPos[Slot] < Need - 1e-6)
			{
				Problems.Add(FString::Printf(TEXT("veículos %d e %d colados ou atravessados (%.2f m)"), Queue[i - 1], Slot, VPos[Queue[i - 1]] - VPos[Slot]));
			}
		}
	}
	if (InLanes != Stats.Vehicles)
	{
		Problems.Add(FString::Printf(TEXT("%d veículo(s) nas faixas, %d vivos"), InLanes, Stats.Vehicles));
	}
	return Problems;
}

void FTrafficSystem::WriteState(FArchive& Ar) const
{
	int32 Count = Stats.Vehicles;
	Ar << Count;
	for (int32 Slot = 0; Slot < Alive.Num(); ++Slot)
	{
		if (!Alive[Slot])
		{
			continue;
		}
		int32 S = Slot;
		int32 Edge = VEdge[Slot];
		uint8 Dir = VDir[Slot];
		uint8 Lane = VLane[Slot];
		double Pos = VPos[Slot];
		double Speed = VSpeed[Slot];
		int32 StepIndex = VStep[Slot];
		int32 RouteLength = VRoute[Slot].Num();
		uint8 Kind = static_cast<uint8>(VKind[Slot]);
		Ar << S << Edge << Dir << Lane << Pos << Speed << StepIndex << RouteLength << Kind;
	}
	int64 Spawned = Stats.Spawned;
	int64 Arrived = Stats.Arrived;
	int64 GaveUp = Stats.GaveUp;
	int64 NoRoute = Stats.NoRoute;
	double Commute = Stats.CommuteEfficiency;
	double Shopping = Stats.ShoppingEfficiency;
	int32 Seed = Random.GetCurrentSeed();
	Ar << Spawned << Arrived << GaveUp << NoRoute << Commute << Shopping << Seed;
}

void FTrafficSystem::SerializeSave(FArchive& Ar)
{
	Ar << Alive << VEdge << VGen << VDir << VLane;
	// O enum vai como byte.
	TArray<uint8> Kinds;
	if (Ar.IsSaving())
	{
		for (const ETripKind Kind : VKind)
		{
			Kinds.Add(static_cast<uint8>(Kind));
		}
	}
	Ar << Kinds;
	if (Ar.IsLoading())
	{
		VKind.Reset(Kinds.Num());
		for (const uint8 Kind : Kinds)
		{
			VKind.Add(static_cast<ETripKind>(FMath::Min<uint8>(Kind, static_cast<uint8>(ETripKind::Test))));
		}
	}
	Ar << VPos << VSpeed << VWait << VAge << VFree << VArrive << VStep << VRoute << VDestAlong << VDestPoint << VPrevXY << VXY << VPrevYaw << VYaw << FreeSlots;
	Ar << Lanes << LaneOrder << NodeCarry << NodePasses << Occupancy << CongestionClock;
	Ar << Homes << Jobs << Shops << HomeWeights << JobWeights << ShopWeights << TripWeightsClock << CommuteCarry << ShoppingCarry << Now;
	int32 Seed = Random.GetCurrentSeed();
	Ar << Seed;
	Ar << Stats.Vehicles << Stats.MeanSpeedKmh << Stats.Spawned << Stats.Arrived << Stats.Late << Stats.GaveUp << Stats.NoRoute << Stats.Removed << Stats.Rerouted;
	Ar << Stats.NodePasses << Stats.CacheHits << Stats.CacheMisses << Stats.CommuteEfficiency << Stats.ShoppingEfficiency;
	if (Ar.IsLoading())
	{
		Random.Initialize(Seed);
		PathCache.Reset();
	}
}

void FTrafficSystem::MarkSyncedWith(const FRoadGraph& Roads)
{
	// A ocupação lida do save continua valendo: o EnsureGraph a zeraria por ver uma versão nova.
	const TMap<uint64, double> Kept = Occupancy;
	CacheRoadVersion = -1;
	EnsureGraph(Roads);
	Occupancy = Kept;
	SeenRoadVersion = Roads.GetVersion();
}
