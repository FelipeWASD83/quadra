#include "Pedestrians.h"
#include "BuildingSet.h"
#include "RoadGeometry.h"
#include "Services.h"
#include "Traffic.h"
#include "ZoneGrid.h"
#include "Algo/BinarySearch.h"
#include "Algo/Reverse.h"
#include "Serialization/Archive.h"

namespace
{
	/** Distância da calçada até a borda da via (metros). */
	constexpr double SidewalkM = 1.2;
	/** Caminhada que leva mais que isto sem chegar desiste (impasse, trecho demolido no meio). */
	constexpr double MaxAgeS = 900.0;

	double HalfWidth(const FCityData& Data, int32 Type)
	{
		return Data.Roads.Types.IsValidIndex(Type) ? Data.Roads.Types[Type].WidthM * 0.5 : 4.0;
	}

	bool Walkable(const FCityData& Data, int32 Type)
	{
		return !Data.Roads.Types.IsValidIndex(Type) || Data.Roads.Types[Type].bSidewalk;
	}

	double WalkAlongInDir(double Along, uint8 Dir, double Length)
	{
		return Dir == 0 ? Along : Length - Along;
	}

	/** Os braços do nó em volta, em ângulo. */
	TArray<FRoadEdgeId> ArmsAround(const FRoadGraph& Roads, FRoadNodeId Node)
	{
		TArray<FRoadEdgeId> Arms = Roads.GetNode(Node).Edges;
		Arms.Sort([&Roads, Node](const FRoadEdgeId& A, const FRoadEdgeId& B)
		{
			const FVector2D DA = Roads.DirectionFrom(A, Node);
			const FVector2D DB = Roads.DirectionFrom(B, Node);
			const double AngleA = FMath::Atan2(DA.Y, DA.X);
			const double AngleB = FMath::Atan2(DB.Y, DB.X);
			return AngleA < AngleB || (AngleA == AngleB && A.Index < B.Index);
		});
		return Arms;
	}

	/**
	 * Os braços que quem vai de In para Out atravessa no nó: os que ficam entre os dois pelo lado com menos
	 * braços (dobrar a esquina não atravessa nada; seguir reto atravessa a rua que cruza). Voltar pelo mesmo
	 * trecho atravessa ele.
	 */
	TArray<FRoadEdgeId> CrossedArms(const FRoadGraph& Roads, FRoadNodeId Node, FRoadEdgeId In, FRoadEdgeId Out)
	{
		if (In == Out)
		{
			return { In };
		}
		const TArray<FRoadEdgeId> Arms = ArmsAround(Roads, Node);
		const int32 K = Arms.Num();
		const int32 I = Arms.IndexOfByKey(In);
		const int32 O = Arms.IndexOfByKey(Out);
		if (I == INDEX_NONE || O == INDEX_NONE)
		{
			return {};
		}
		const int32 Forward = (O - I + K) % K - 1;
		const int32 Backward = (I - O + K) % K - 1;
		TArray<FRoadEdgeId> Crossed;
		if (Forward <= Backward)
		{
			for (int32 s = 1; s <= Forward; ++s)
			{
				Crossed.Add(Arms[(I + s) % K]);
			}
		}
		else
		{
			for (int32 s = 1; s <= Backward; ++s)
			{
				Crossed.Add(Arms[(I - s + K) % K]);
			}
		}
		return Crossed;
	}

	int32 PickWalkWeighted(const TArray<double>& Cumulative, FRandomStream& Random)
	{
		if (Cumulative.Num() == 0 || Cumulative.Last() <= 0.0)
		{
			return INDEX_NONE;
		}
		const double Target = Random.FRand() * Cumulative.Last();
		return FMath::Min(Algo::UpperBound(Cumulative, Target), Cumulative.Num() - 1);
	}
}

void FPedestrianSystem::Reset(int32 Seed)
{
	Alive.Reset();
	Legs.Reset();
	LegIndex.Reset();
	Pos.Reset();
	State.Reset();
	Timer.Reset();
	Walked.Reset();
	Age.Reset();
	PrevXY.Reset();
	XY.Reset();
	Yaw.Reset();
	FreeSlots.Reset();
	Homes.Reset();
	Shops.Reset();
	HomeWeights.Reset();
	ShopCells.Reset();
	PointsClock = TNumericLimits<double>::Max();
	TripCarry = 0.0;
	BlockedArms.Reset();
	BlockedMid.Reset();
	// Sorte própria: pôr pedestres não muda a sorte do trânsito nem do crescimento.
	Random.Initialize(Seed ^ 0x7ED3A11);
	Stats = FPedestrianStats();
}

bool FPedestrianSystem::CanCross(const FRoadGraph& Roads, const FCityData& Data, FRoadNodeId Node, FRoadEdgeId Arm)
{
	const FRoadEdge& Edge = Roads.GetEdge(Arm);
	const bool bLocal = Data.Roads.Types.IsValidIndex(Edge.Type) && Data.Roads.Types[Edge.Type].SpeedKmh <= 40.0 + 0.01;
	if (bLocal)
	{
		return true;
	}
	return Edge.HasCrossingAt(Edge.A == Node) || FTrafficSystem::EffectiveControl(Roads, Data, Node) == ENodeControl::Signal;
}

double FPedestrianSystem::CrossSeconds(const FRoadGraph& Roads, const FCityData& Data, FRoadNodeId Node, FRoadEdgeId Arm)
{
	const double Walk = (HalfWidth(Data, Roads.GetEdge(Arm).Type) * 2.0 + SidewalkM) / FMath::Max(0.3, Data.Traffic.WalkSpeedMs);
	const bool bSignal = FTrafficSystem::EffectiveControl(Roads, Data, Node) == ENodeControl::Signal;
	return Walk + (bSignal ? Data.Traffic.SignalCycleMinS * 0.25 : 1.0);
}

TArray<FWalkLeg> FPedestrianSystem::FindWalk(const FRoadGraph& Roads, const FCityData& Data, const FTrafficSystem* Traffic, FRoadEdgeId From, double FromAlongA,
	FRoadEdgeId To, double ToAlongA, bool bToOtherSide) const
{
	TArray<FWalkLeg> Out;
	if (!Roads.IsAlive(From) || !Roads.IsAlive(To) || !Walkable(Data, Roads.GetEdge(From).Type) || !Walkable(Data, Roads.GetEdge(To).Type))
	{
		return Out;
	}
	const FRoadEdge& FromEdge = Roads.GetEdge(From);
	FromAlongA = FMath::Clamp(FromAlongA, 0.0, FromEdge.Length);
	ToAlongA = FMath::Clamp(ToAlongA, 0.0, Roads.GetEdge(To).Length);
	const double Speed = FMath::Max(0.3, Data.Traffic.WalkSpeedMs);

	if (From == To)
	{
		// Mesmo trecho: anda reto; do outro lado da rua, atravessa na faixa do meio mais perto, se houver.
		const uint8 Dir = ToAlongA >= FromAlongA ? 0 : 1;
		const double Start = WalkAlongInDir(FromAlongA, Dir, FromEdge.Length);
		const double End = WalkAlongInDir(ToAlongA, Dir, FromEdge.Length);
		const double* Mid = nullptr;
		double BestGap = TNumericLimits<double>::Max();
		for (const double& Along : FromEdge.MidCrossings)
		{
			const double Gap = FMath::Abs(Along - FromAlongA) + FMath::Abs(Along - ToAlongA);
			if (bToOtherSide && Gap < BestGap)
			{
				BestGap = Gap;
				Mid = &Along;
			}
		}
		if (Mid)
		{
			FWalkLeg First;
			First.Edge = From;
			First.Dir = *Mid >= FromAlongA ? 0 : 1;
			First.From = WalkAlongInDir(FromAlongA, First.Dir, FromEdge.Length);
			First.To = WalkAlongInDir(*Mid, First.Dir, FromEdge.Length);
			First.Cross = FWalkLeg::ECross::Mid;
			First.CrossEdge = From;
			First.CrossAlongA = *Mid;
			FWalkLeg Second;
			Second.Edge = From;
			Second.Dir = ToAlongA >= *Mid ? 0 : 1;
			Second.From = WalkAlongInDir(*Mid, Second.Dir, FromEdge.Length);
			Second.To = WalkAlongInDir(ToAlongA, Second.Dir, FromEdge.Length);
			Out = { First, Second };
			return Out;
		}
		FWalkLeg Leg;
		Leg.Edge = From;
		Leg.Dir = Dir;
		Leg.From = Start;
		Leg.To = End;
		Out.Add(Leg);
		return Out;
	}

	// A* em trecho com sentido (quem anda pode ir para os dois lados); a troca de trecho atravessa o que precisar.
	int32 EdgeSlots = 0;
	Roads.ForEachEdge([&EdgeSlots](FRoadEdgeId Id, const FRoadEdge&) { EdgeSlots = FMath::Max(EdgeSlots, Id.Index + 1); });
	TArray<double> Cost;
	TArray<int32> Prev;
	TArray<bool> Seen;
	Cost.Init(TNumericLimits<double>::Max(), EdgeSlots * 2);
	Prev.Init(INDEX_NONE, EdgeSlots * 2);
	Seen.Init(false, EdgeSlots * 2);
	const FRoadEdge& ToEdge = Roads.GetEdge(To);
	const FVector2D Goal = RoadGeometry::PointAt(ToEdge.Points, ToAlongA).Point;
	auto EndNode = [&Roads](int32 State) { const FRoadEdge& E = Roads.GetEdge(FRoadEdgeId{ State >> 1, 0 }); return (State & 1) == 0 ? E.B : E.A; };
	auto Heuristic = [&](int32 State) { return FVector2D::Distance(Roads.GetNode(EndNode(State)).Position, Goal) / Speed; };
	struct FOpen
	{
		double F;
		int32 State;
	};
	const auto Less = [](const FOpen& A, const FOpen& B) { return A.F < B.F || (A.F == B.F && A.State < B.State); };
	TArray<FOpen> Open;
	for (uint8 Dir = 0; Dir < 2; ++Dir)
	{
		const int32 S = From.Index * 2 + Dir;
		Cost[S] = (FromEdge.Length - WalkAlongInDir(FromAlongA, Dir, FromEdge.Length)) / Speed;
		Open.HeapPush({ Cost[S] + Heuristic(S), S }, Less);
	}
	// Teto: o dobro da distância máxima a pé, e um limite de passos para a busca nunca pesar.
	const double MaxCost = Data.Traffic.MaxWalkM * 2.0 / Speed + 120.0;
	double Best = TNumericLimits<double>::Max();
	int32 BestPrev = INDEX_NONE;
	int32 BestTarget = INDEX_NONE;
	TArray<FRoadEdgeId> BestCrossed;
	int32 Expanded = 0;
	while (Open.Num() > 0 && Expanded < 6000)
	{
		FOpen Top;
		Open.HeapPop(Top, Less, EAllowShrinking::No);
		if (Seen[Top.State] || Top.F >= Best || Top.F > MaxCost)
		{
			continue;
		}
		Seen[Top.State] = true;
		++Expanded;
		const FRoadNodeId NodeRaw = EndNode(Top.State);
		const FRoadNodeId Node{ NodeRaw.Index, Roads.GetNode(NodeRaw).Generation };
		const FRoadEdgeId In{ Top.State >> 1, Roads.GetEdge(FRoadEdgeId{ Top.State >> 1, 0 }).Generation };
		for (const FRoadEdgeId OutId : Roads.GetNode(Node).Edges)
		{
			const FRoadEdge& OutEdge = Roads.GetEdge(OutId);
			if (!Walkable(Data, OutEdge.Type) || (OutId == In && Roads.GetNode(Node).Edges.Num() > 1))
			{
				continue;
			}
			const TArray<FRoadEdgeId> Crossed = CrossedArms(Roads, Node, In, OutId);
			double CrossCost = 0.0;
			bool bOk = true;
			for (const FRoadEdgeId Arm : Crossed)
			{
				bOk &= CanCross(Roads, Data, Node, Arm);
				CrossCost += CrossSeconds(Roads, Data, Node, Arm);
			}
			if (!bOk)
			{
				continue;
			}
			const uint8 OutDir = OutEdge.A == Node ? 0 : 1;
			const int32 Next = OutId.Index * 2 + OutDir;
			const double Enter = Cost[Top.State] + CrossCost;
			if (OutId == To)
			{
				const double Total = Enter + WalkAlongInDir(ToAlongA, OutDir, OutEdge.Length) / Speed;
				if (Total < Best)
				{
					Best = Total;
					BestPrev = Top.State;
					BestTarget = Next;
					BestCrossed = Crossed;
				}
				continue;
			}
			const double C = Enter + OutEdge.Length / Speed;
			if (C < Cost[Next])
			{
				Cost[Next] = C;
				Prev[Next] = Top.State;
				Open.HeapPush({ C + Heuristic(Next), Next }, Less);
			}
		}
	}
	if (BestPrev == INDEX_NONE)
	{
		return Out;
	}
	// Monta de trás para frente: cada estado é um pedaço inteiro do trecho, o primeiro e o último em parte.
	TArray<int32> States;
	for (int32 S = BestPrev; S != INDEX_NONE; S = Prev[S])
	{
		States.Add(S);
	}
	Algo::Reverse(States);
	States.Add(BestTarget);
	for (int32 i = 0; i < States.Num(); ++i)
	{
		const int32 S = States[i];
		FWalkLeg Leg;
		Leg.Edge = FRoadEdgeId{ S >> 1, Roads.GetEdge(FRoadEdgeId{ S >> 1, 0 }).Generation };
		Leg.Dir = static_cast<uint8>(S & 1);
		const double Length = Roads.GetEdge(Leg.Edge).Length;
		Leg.From = i == 0 ? WalkAlongInDir(FromAlongA, Leg.Dir, Length) : 0.0;
		Leg.To = i == States.Num() - 1 ? WalkAlongInDir(ToAlongA, Leg.Dir, Length) : Length;
		Out.Add(Leg);
		if (i == States.Num() - 1)
		{
			break;
		}
		// O que atravessa ao trocar deste trecho para o próximo: uma perna parada por travessia.
		const FRoadNodeId NodeRaw = Leg.Dir == 0 ? Roads.GetEdge(Leg.Edge).B : Roads.GetEdge(Leg.Edge).A;
		const FRoadNodeId Node{ NodeRaw.Index, Roads.GetNode(NodeRaw).Generation };
		const int32 NextState = States[i + 1];
		const FRoadEdgeId NextEdge{ NextState >> 1, Roads.GetEdge(FRoadEdgeId{ NextState >> 1, 0 }).Generation };
		const TArray<FRoadEdgeId> Crossed = i + 1 == States.Num() - 1 ? BestCrossed : CrossedArms(Roads, Node, Leg.Edge, NextEdge);
		for (int32 c = 0; c < Crossed.Num(); ++c)
		{
			if (c > 0)
			{
				const FWalkLeg Copy = Out.Last();
				Out.Add(Copy);
			}
			FWalkLeg& Target = Out.Last();
			if (c > 0)
			{
				Target.From = Target.To;
			}
			Target.Cross = FWalkLeg::ECross::Arm;
			Target.CrossEdge = Crossed[c];
			Target.CrossNode = Node;
			Target.bCrossAtA = Roads.GetEdge(Crossed[c]).A == Node;
		}
	}
	return Out;
}

int32 FPedestrianSystem::AllocateSlot()
{
	int32 Slot;
	if (FreeSlots.Num() > 0)
	{
		Slot = FreeSlots.Pop(EAllowShrinking::No);
	}
	else
	{
		Slot = Alive.Add(false);
		Legs.AddDefaulted();
		LegIndex.AddZeroed();
		Pos.AddZeroed();
		State.AddZeroed();
		Timer.AddZeroed();
		Walked.AddZeroed();
		Age.AddZeroed();
		PrevXY.AddZeroed();
		XY.AddZeroed();
		Yaw.AddZeroed();
	}
	Alive[Slot] = true;
	++Stats.Agents;
	return Slot;
}

void FPedestrianSystem::Despawn(int32 Slot)
{
	if (!IsAlive(Slot))
	{
		return;
	}
	Alive[Slot] = false;
	Legs[Slot].Reset();
	FreeSlots.Add(Slot);
	--Stats.Agents;
}

int32 FPedestrianSystem::Spawn(const FRoadGraph& Roads, const FCityData& Data, const FTrafficSystem* Traffic, FRoadEdgeId From, double FromAlongA, FRoadEdgeId To, double ToAlongA,
	bool bToOtherSide)
{
	if (Stats.Agents >= Data.Traffic.MaxPedestrians)
	{
		return INDEX_NONE;
	}
	TArray<FWalkLeg> Walk = FindWalk(Roads, Data, Traffic, From, FromAlongA, To, ToAlongA, bToOtherSide);
	if (Walk.Num() == 0)
	{
		++Stats.NoWalk;
		return INDEX_NONE;
	}
	const int32 Slot = AllocateSlot();
	Legs[Slot] = MoveTemp(Walk);
	LegIndex[Slot] = 0;
	Pos[Slot] = Legs[Slot][0].From;
	State[Slot] = 0;
	Timer[Slot] = 0.0;
	Walked[Slot] = Random.FRand() * 2.0;
	Age[Slot] = 0.0;
	XY[Slot] = PositionOf(Roads, Data, Slot, Yaw[Slot]);
	PrevXY[Slot] = XY[Slot];
	++Stats.Spawned;
	return Slot;
}

int32 FPedestrianSystem::SpawnRandom(int32 Count, const FRoadGraph& Roads, const FCityData& Data, const FTrafficSystem* Traffic)
{
	TArray<FRoadEdgeId> Edges;
	Roads.ForEachEdge([&](FRoadEdgeId Id, const FRoadEdge& E)
	{
		if (Walkable(Data, E.Type))
		{
			Edges.Add(Id);
		}
	});
	if (Edges.Num() == 0)
	{
		return 0;
	}
	int32 Spawned = 0;
	for (int32 i = 0; i < Count; ++i)
	{
		const FRoadEdgeId From = Edges[Random.RandRange(0, Edges.Num() - 1)];
		// Destino perto: um trecho vizinho da ponta do de saída, ou o próprio.
		const FRoadEdge& E = Roads.GetEdge(From);
		const FRoadNode& End = Roads.GetNode(Random.FRand() < 0.5f ? E.A : E.B);
		const FRoadEdgeId To = End.Edges[Random.RandRange(0, End.Edges.Num() - 1)];
		Spawned += Spawn(Roads, Data, Traffic, From, Random.FRand() * E.Length, To, Random.FRand() * Roads.GetEdge(To).Length) != INDEX_NONE ? 1 : 0;
	}
	return Spawned;
}

void FPedestrianSystem::RebuildPoints(const FRoadGraph& Roads, const FBuildingSet& Buildings, const FZoneGrid& Zones, const FCityData& Data)
{
	Homes.Reset();
	Shops.Reset();
	ShopCells.Reset();
	const double Cell = FMath::Max(50.0, Data.Traffic.MaxWalkM);
	Buildings.ForEach([&](int32, const FBuilding& Building)
	{
		if (Building.IsPublic() || Building.bAbandoned)
		{
			return;
		}
		const FRoadEdgeId Edge = FCityServices::AccessEdgeOf(Building, Zones);
		if (!Edge.IsSet() || !Roads.IsAlive(Edge) || !Walkable(Data, Roads.GetEdge(Edge).Type))
		{
			return;
		}
		FPoint Point;
		Point.Edge = Edge;
		const RoadGeometry::FPolylinePoint Closest = RoadGeometry::PointAt(Roads.GetEdge(Edge).Points, RoadGeometry::Closest(Roads.GetEdge(Edge).Points, Building.Center).Along);
		Point.AlongA = RoadGeometry::Closest(Roads.GetEdge(Edge).Points, Building.Center).Along;
		const FVector2D Offset = Building.Center - Closest.Point;
		// Lado da rua: à direita de quem vai de A para B (a direita de X é +Y, como no trânsito).
		Point.Side = FVector2D::DotProduct(Offset, FVector2D(-Closest.Tangent.Y, Closest.Tangent.X)) >= 0.0 ? 1 : -1;
		Point.Where = Building.Center;
		if (Building.Occupants > 0)
		{
			Point.Weight = Building.Occupants;
			Homes.Add(Point);
		}
		const bool bShop = Data.Zones.Types.IsValidIndex(Building.Zone) && Data.Zones.Types[Building.Zone].Role == EZoneRole::Commerce;
		if (bShop)
		{
			Point.Weight = 1.0;
			const int32 Index = Shops.Add(Point);
			ShopCells.FindOrAdd(FIntPoint(FMath::FloorToInt32(Point.Where.X / Cell), FMath::FloorToInt32(Point.Where.Y / Cell))).Add(Index);
		}
	});
	HomeWeights.Reset(Homes.Num());
	double Sum = 0.0;
	for (const FPoint& Home : Homes)
	{
		Sum += Home.Weight;
		HomeWeights.Add(Sum);
	}
}

void FPedestrianSystem::Step(double Dt, const FRoadGraph& Roads, const FBuildingSet& Buildings, const FZoneGrid& Zones, const FCityData& Data,
	const FTrafficSystem& Traffic, int64 Residents, double HourOfDay)
{
	const double StartTime = FPlatformTime::Seconds();
	const FTrafficConfig& T = Data.Traffic;
	PointsClock += Dt;
	if (PointsClock >= T.CongestionRefreshS)
	{
		RebuildPoints(Roads, Buildings, Zones, Data);
		PointsClock = 0.0;
	}

	// Viagens a pé: uma fração das saídas da população, pela mesma curva por hora do trânsito.
	const int32 H0 = FMath::Clamp(FMath::FloorToInt32(HourOfDay), 0, 23);
	const double Hourly = FMath::Lerp(T.HourlyTrips[H0], T.HourlyTrips[(H0 + 1) % 24], HourOfDay - FMath::FloorToDouble(HourOfDay));
	TripCarry += Residents * T.WalkShare * Hourly / (T.SecondsBetweenTrips * FMath::Max(1.0, T.PedestrianGroup)) * Dt;
	const double Cell = FMath::Max(50.0, T.MaxWalkM);
	while (TripCarry >= 1.0)
	{
		TripCarry -= 1.0;
		const int32 HomeIndex = PickWalkWeighted(HomeWeights, Random);
		if (HomeIndex == INDEX_NONE || Stats.Agents >= T.MaxPedestrians || Shops.Num() == 0)
		{
			continue;
		}
		const FPoint& Home = Homes[HomeIndex];
		if (!Roads.IsAlive(Home.Edge))
		{
			continue;
		}
		// O comércio de um dos nove quadrados em volta, se der a pé.
		const FIntPoint C(FMath::FloorToInt32(Home.Where.X / Cell) + Random.RandRange(-1, 1), FMath::FloorToInt32(Home.Where.Y / Cell) + Random.RandRange(-1, 1));
		const TArray<int32>* Candidates = ShopCells.Find(C);
		if (!Candidates || Candidates->Num() == 0)
		{
			continue;
		}
		const FPoint& Shop = Shops[(*Candidates)[Random.RandRange(0, Candidates->Num() - 1)]];
		if (!Roads.IsAlive(Shop.Edge) || FVector2D::Distance(Home.Where, Shop.Where) > T.MaxWalkM)
		{
			continue;
		}
		Spawn(Roads, Data, &Traffic, Home.Edge, Home.AlongA, Shop.Edge, Shop.AlongA, Home.Edge == Shop.Edge && Home.Side != Shop.Side);
	}

	BlockedArms.Reset();
	BlockedMid.Reset();
	const double Speed = FMath::Max(0.3, T.WalkSpeedMs);
	for (int32 Slot = 0; Slot < Alive.Num(); ++Slot)
	{
		if (!Alive[Slot])
		{
			continue;
		}
		Age[Slot] += Dt;
		FWalkLeg* Leg = Legs[Slot].IsValidIndex(LegIndex[Slot]) ? &Legs[Slot][LegIndex[Slot]] : nullptr;
		if (!Leg || !Roads.IsAlive(Leg->Edge) || Age[Slot] > MaxAgeS)
		{
			Despawn(Slot);
			continue;
		}
		if (State[Slot] == 0)
		{
			const double Step = Speed * Dt;
			const double Before = Pos[Slot];
			Pos[Slot] = Leg->To >= Leg->From ? FMath::Min(Leg->To, Pos[Slot] + Step) : FMath::Max(Leg->To, Pos[Slot] - Step);
			Walked[Slot] += FMath::Abs(Pos[Slot] - Before);
			if (FMath::IsNearlyEqual(Pos[Slot], Leg->To, 0.01))
			{
				State[Slot] = Leg->Cross == FWalkLeg::ECross::None ? 3 : 1;
			}
		}
		if (State[Slot] == 1)
		{
			// Esperando na guia: no sinal, só atravessa com o braço fechado para os carros.
			bool bGo = true;
			if (Leg->Cross == FWalkLeg::ECross::Arm && Roads.IsAlive(Leg->CrossEdge) && Roads.IsAlive(Leg->CrossNode))
			{
				bGo = FTrafficSystem::EffectiveControl(Roads, Data, Leg->CrossNode) != ENodeControl::Signal || !Traffic.IsArmGreen(Roads, Data, Leg->CrossNode, Leg->CrossEdge);
			}
			if (bGo)
			{
				const FRoadEdgeId Crossed = Leg->Cross == FWalkLeg::ECross::Arm ? Leg->CrossEdge : Leg->Edge;
				const int32 Type = Roads.IsAlive(Crossed) ? Roads.GetEdge(Crossed).Type : 0;
				State[Slot] = 2;
				Timer[Slot] = (HalfWidth(Data, Type) * 2.0 + SidewalkM) / Speed;
			}
		}
		if (State[Slot] == 2)
		{
			Timer[Slot] -= Dt;
			Walked[Slot] += Speed * Dt;
			if (Leg->Cross == FWalkLeg::ECross::Arm)
			{
				BlockedArms.Add(FTrafficSystem::ArmKey(Leg->CrossEdge.Index, Leg->bCrossAtA));
			}
			else
			{
				BlockedMid.FindOrAdd(Leg->CrossEdge.Index).Add(Leg->CrossAlongA);
			}
			if (Timer[Slot] <= 0.0)
			{
				++Stats.Crossings;
				State[Slot] = 3;
			}
		}
		if (State[Slot] == 3)
		{
			// Fim da perna: a próxima, ou chegou.
			++LegIndex[Slot];
			if (!Legs[Slot].IsValidIndex(LegIndex[Slot]))
			{
				++Stats.Arrived;
				Despawn(Slot);
				continue;
			}
			Pos[Slot] = Legs[Slot][LegIndex[Slot]].From;
			State[Slot] = 0;
		}
		PrevXY[Slot] = XY[Slot];
		XY[Slot] = PositionOf(Roads, Data, Slot, Yaw[Slot]);
	}
	Stats.LastStepMs = (FPlatformTime::Seconds() - StartTime) * 1000.0;
}

FVector2D FPedestrianSystem::PositionOf(const FRoadGraph& Roads, const FCityData& Data, int32 Slot, float& OutYaw) const
{
	const FWalkLeg& Leg = Legs[Slot][FMath::Clamp(LegIndex[Slot], 0, Legs[Slot].Num() - 1)];
	if (!Roads.IsAlive(Leg.Edge))
	{
		return XY[Slot];
	}
	const FRoadEdge& Edge = Roads.GetEdge(Leg.Edge);
	if (State[Slot] == 2)
	{
		const double Speed = FMath::Max(0.3, Data.Traffic.WalkSpeedMs);
		if (Leg.Cross == FWalkLeg::ECross::Arm && Roads.IsAlive(Leg.CrossEdge) && Roads.IsAlive(Leg.CrossNode))
		{
			// Atravessando um braço: a linha da faixa, um pouco para dentro do braço, de uma calçada à outra.
			const FRoadEdge& Arm = Roads.GetEdge(Leg.CrossEdge);
			const double Half = HalfWidth(Data, Arm.Type) + SidewalkM * 0.5;
			double Setback = 0.0;
			for (const FRoadEdgeId Other : Roads.GetNode(Leg.CrossNode).Edges)
			{
				Setback = FMath::Max(Setback, HalfWidth(Data, Roads.GetEdge(Other).Type));
			}
			const FVector2D Out = Roads.DirectionFrom(Leg.CrossEdge, Leg.CrossNode);
			const FVector2D Across(-Out.Y, Out.X);
			const double Total = (Half * 2.0 + SidewalkM * 0.5) / Speed;
			const double T = FMath::Clamp(1.0 - Timer[Slot] / FMath::Max(0.01, Total), 0.0, 1.0);
			const FVector2D Base = Roads.GetNode(Leg.CrossNode).Position + Out * (Setback + 2.0);
			OutYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(-Across.Y, -Across.X)));
			return Base + Across * FMath::Lerp(Half, -Half, T);
		}
		// Faixa do meio: atravessa o próprio trecho.
		const RoadGeometry::FPolylinePoint P = RoadGeometry::PointAt(Edge.Points, Leg.CrossAlongA);
		const FVector2D Across(-P.Tangent.Y, P.Tangent.X);
		const double Half = HalfWidth(Data, Edge.Type) + SidewalkM * 0.5;
		const double Total = (Half * 2.0 + SidewalkM * 0.5) / Speed;
		const double T = FMath::Clamp(1.0 - Timer[Slot] / FMath::Max(0.01, Total), 0.0, 1.0);
		OutYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(-Across.Y, -Across.X)));
		return P.Point + Across * FMath::Lerp(Half, -Half, T);
	}
	// Andando ou esperando: na calçada do lado direito de quem anda.
	const double AlongA = WalkAlongInDir(Pos[Slot], Leg.Dir, Edge.Length);
	const RoadGeometry::FPolylinePoint P = RoadGeometry::PointAt(Edge.Points, AlongA);
	const FVector2D Facing = Leg.Dir == 0 ? P.Tangent : -P.Tangent;
	const FVector2D Right(-Facing.Y, Facing.X);
	OutYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Facing.Y, Facing.X)));
	return P.Point + Right * (HalfWidth(Data, Edge.Type) + SidewalkM);
}

FPedestrianSystem::FView FPedestrianSystem::GetView(int32 Slot) const
{
	FView View;
	View.PrevXY = PrevXY[Slot];
	View.XY = XY[Slot];
	View.YawDeg = Yaw[Slot];
	View.Walked = Walked[Slot];
	View.Group = 4;
	View.bCrossing = State[Slot] == 2;
	const FWalkLeg& Leg = Legs[Slot][FMath::Clamp(LegIndex[Slot], 0, Legs[Slot].Num() - 1)];
	View.Edge = Leg.Edge;
	return View;
}

void FPedestrianSystem::WriteState(FArchive& Ar) const
{
	int32 Count = Stats.Agents;
	Ar << Count;
	for (int32 Slot = 0; Slot < Alive.Num(); ++Slot)
	{
		if (Alive[Slot])
		{
			int32 S = Slot;
			int32 L = LegIndex[Slot];
			double P = Pos[Slot];
			uint8 St = State[Slot];
			Ar << S << L << P << St;
		}
	}
	int64 Spawned = Stats.Spawned;
	int64 Arrived = Stats.Arrived;
	int32 Seed = Random.GetCurrentSeed();
	Ar << Spawned << Arrived << Seed;
}

void FPedestrianSystem::SerializeSave(FArchive& Ar)
{
	Ar << Alive << Legs << LegIndex << Pos << State << Timer << Walked << Age << PrevXY << XY << Yaw << FreeSlots;
	Ar << Homes << Shops << HomeWeights << ShopCells << PointsClock << TripCarry;
	int32 Seed = Random.GetCurrentSeed();
	Ar << Seed;
	Ar << Stats.Agents << Stats.Spawned << Stats.Arrived << Stats.NoWalk << Stats.Crossings;
	if (Ar.IsLoading())
	{
		Random.Initialize(Seed);
		BlockedArms.Reset();
		BlockedMid.Reset();
	}
}
