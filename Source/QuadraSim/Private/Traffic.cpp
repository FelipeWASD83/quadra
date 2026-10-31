#include "Traffic.h"
#include "Transit.h"
#include "Condo.h"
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

	bool Allows(const FCityData& Data, int32 Type, EVehicleClass Class)
	{
		return !Data.Roads.Types.IsValidIndex(Type) || Data.Roads.Types[Type].Allows(Class);
	}

	int32 StateOf(int32 EdgeIndex, uint8 Dir)
	{
		return EdgeIndex * 2 + Dir;
	}

	/** Chave do fluxo de um braço num nó (sinal automático). */
	uint64 FlowKey(int32 Node, int32 Edge)
	{
		return (static_cast<uint64>(Node) << 32) | static_cast<uint32>(Edge);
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
	VClass.Reset();
	VTag.Reset();
	VHoldUntil.Reset();
	VBoothDone.Reset();
	Booths.Reset();
	TollToday = TollAvgDay = TollTotal = 0.0;
	HomeCarShare.Reset();
	HomeClass.Reset();
	BusEvents.Reset();
	bBusArrived = false;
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
	BlockedArms.Reset();
	BlockedMid.Reset();
	EdgeToll.Reset();
	ArmCount.Reset();
	ArmFlow.Reset();
	ServiceCarry.Reset();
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
	int32 EdgeSlots = 0;
	Roads.ForEachNode([this](FRoadNodeId Id, const FRoadNode&) { NodeSlots = FMath::Max(NodeSlots, Id.Index + 1); });
	Roads.ForEachEdge([&EdgeSlots](FRoadEdgeId Id, const FRoadEdge&) { EdgeSlots = FMath::Max(EdgeSlots, Id.Index + 1); });
	StateSlots = EdgeSlots * 2;
	// O que cada nó vale para a rota é refeito com o grafo (o controle muda a versão dele).
	NodeControlCache.Init(static_cast<uint8>(ENodeControl::None), NodeSlots);
	NodeMaxSpeed.Init(0.0, NodeSlots);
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

ENodeControl FTrafficSystem::EffectiveControl(const FRoadGraph& Roads, const FCityData& Data, FRoadNodeId Node)
{
	const FRoadNode& N = Roads.GetNode(Node);
	if (N.Control != ENodeControl::Auto)
	{
		return N.Control;
	}
	if (N.Edges.Num() < 3)
	{
		return ENodeControl::None;
	}
	int32 Major = 0;
	bool bRamp = false;
	double Max = 0.0;
	double Min = TNumericLimits<double>::Max();
	for (const FRoadEdgeId EdgeId : N.Edges)
	{
		const int32 Type = Roads.GetEdge(EdgeId).Type;
		const double Speed = SpeedMs(Data, Type);
		Major += Speed >= 60.0 / 3.6 - 0.01 ? 1 : 0;
		bRamp |= Data.Roads.Types.IsValidIndex(Type) && Data.Roads.Types[Type].Access == ERoadAccess::Ramp;
		Max = FMath::Max(Max, Speed);
		Min = FMath::Min(Min, Speed);
	}
	// Rua com rua, nada; rua chegando em avenida, pare na rua; avenidas se cruzando, sinal; rampa, dê a preferência.
	if (bRamp)
	{
		return ENodeControl::Yield;
	}
	if (Major >= 3)
	{
		return ENodeControl::Signal;
	}
	return Max > Min + 0.1 ? ENodeControl::Stop : ENodeControl::None;
}

int32 FTrafficSystem::SignalPhaseOf(const FRoadGraph& Roads, FRoadNodeId Node, FRoadEdgeId Arm)
{
	const FRoadNode& N = Roads.GetNode(Node);
	if (N.Edges.Num() == 0)
	{
		return 0;
	}
	FRoadEdgeId Ref = N.Edges[0];
	for (const FRoadEdgeId EdgeId : N.Edges)
	{
		Ref = EdgeId.Index < Ref.Index ? EdgeId : Ref;
	}
	const FVector2D R = Roads.DirectionFrom(Ref, Node);
	const FVector2D A = Roads.DirectionFrom(Arm, Node);
	return FMath::Abs(FVector2D::DotProduct(R, A)) >= 0.7071 ? 0 : 1;
}

void FTrafficSystem::GetSignalTiming(const FRoadGraph& Roads, const FCityData& Data, FRoadNodeId Node, double& OutCycle, double& OutGreen0) const
{
	const FTrafficConfig& T = Data.Traffic;
	const FRoadNode& N = Roads.GetNode(Node);
	// Webster: cada fase pesa pelo braço mais carregado dela (fluxo / saturação); ciclo = (1,5 L + 5) / (1 - Y).
	double Y[2] = { 0.0, 0.0 };
	for (const FRoadEdgeId EdgeId : N.Edges)
	{
		const double* Flow = ArmFlow.Find(FlowKey(Node.Index, EdgeId.Index));
		const double Saturation = FMath::Max(0.1, T.NodeThroughputPerS * T.SignalThroughput * 0.5 * LanesOf(Data, Roads.GetEdge(EdgeId).Type));
		const int32 Phase = SignalPhaseOf(Roads, Node, EdgeId);
		Y[Phase] = FMath::Max(Y[Phase], (Flow ? *Flow : 0.0) / Saturation);
	}
	const double Sum = FMath::Min(0.85, Y[0] + Y[1]);
	const double Lost = 2.0 * T.SignalLostPerPhaseS;
	OutCycle = N.SignalCycleS > 0.f ? N.SignalCycleS : FMath::Clamp((1.5 * Lost + 5.0) / (1.0 - Sum), T.SignalCycleMinS, T.SignalCycleMaxS);
	const double Split = N.SignalSplit > 0.f ? N.SignalSplit : (Y[0] + Y[1] > 0.01 ? FMath::Clamp(Y[0] / (Y[0] + Y[1]), 0.25, 0.75) : 0.5);
	OutGreen0 = OutCycle * Split;
}

bool FTrafficSystem::IsArmGreen(const FRoadGraph& Roads, const FCityData& Data, FRoadNodeId Node, FRoadEdgeId Arm) const
{
	if (!Roads.IsAlive(Node) || EffectiveControl(Roads, Data, Node) != ENodeControl::Signal)
	{
		return true;
	}
	double Cycle = 60.0, Green0 = 30.0;
	GetSignalTiming(Roads, Data, Node, Cycle, Green0);
	// Cada sinal começa num ponto do ciclo, para os da mesma avenida não abrirem todos juntos.
	const double Offset = FMath::Fmod(Node.Index * 7.31, Cycle);
	const double Time = FMath::Fmod(Now + Offset, Cycle);
	const double Yellow = Data.Traffic.YellowS;
	return SignalPhaseOf(Roads, Node, Arm) == 0 ? Time < Green0 - Yellow : Time >= Green0 && Time < Cycle - Yellow;
}

int32 FTrafficSystem::GetArmLight(const FRoadGraph& Roads, const FCityData& Data, FRoadNodeId Node, FRoadEdgeId Arm) const
{
	if (!Roads.IsAlive(Node) || EffectiveControl(Roads, Data, Node) != ENodeControl::Signal)
	{
		return 2;
	}
	double Cycle = 60.0, Green0 = 30.0;
	GetSignalTiming(Roads, Data, Node, Cycle, Green0);
	const double Offset = FMath::Fmod(Node.Index * 7.31, Cycle);
	const double Time = FMath::Fmod(Now + Offset, Cycle);
	const double Yellow = Data.Traffic.YellowS;
	const bool bFirst = SignalPhaseOf(Roads, Node, Arm) == 0;
	const double Start = bFirst ? 0.0 : Green0;
	const double End = bFirst ? Green0 : Cycle;
	if (Time >= Start && Time < End - Yellow)
	{
		return 2;
	}
	return Time >= End - Yellow && Time < End ? 1 : 0;
}

double FTrafficSystem::BoothSeconds(const FCityData& Data, FRoadEdgeId Edge, uint8 Dir, double Length, double FromInDir, double ToInDir, EVehicleClass Class, int32 TimeClass) const
{
	const FTollBooth* Booth = Booths.Find(Edge.Index);
	if (!Booth || Booth->Generation != Edge.Generation || Class == EVehicleClass::Service)
	{
		return 0.0;
	}
	const double At = AlongInDir(Booth->AlongA, Dir, Length);
	if (At < FromInDir || At > ToInDir)
	{
		return 0.0;
	}
	const double TimeValue = Data.Traffic.Toll.bEnabled ? Data.Traffic.Toll.TimeValueByClass[FMath::Clamp(TimeClass, 0, CitizenClassCount - 1)] : 1.0;
	const double SecondsPerMoney = 3600.0 / FMath::Max(0.01, Data.Traffic.ValueOfTimePerHour * TimeValue);
	return Data.Traffic.Toll.Tariff[FMath::Clamp(static_cast<int32>(Class), 0, VehicleClassCount - 1)] * SecondsPerMoney;
}

bool FTrafficSystem::ToggleToll(const FRoadGraph& Roads, FRoadEdgeId Edge, double AlongA)
{
	if (!Roads.IsAlive(Edge))
	{
		return false;
	}
	if (const FTollBooth* Existing = Booths.Find(Edge.Index))
	{
		if (Existing->Generation == Edge.Generation)
		{
			Booths.Remove(Edge.Index);
			PathCache.Reset();
			return true;
		}
	}
	FTollBooth Booth;
	Booth.Generation = Edge.Generation;
	Booth.AlongA = AlongA;
	Booth.Point = RoadGeometry::PointAt(Roads.GetEdge(Edge).Points, AlongA).Point;
	Booths.Add(Edge.Index, Booth);
	PathCache.Reset();
	return true;
}

void FTrafficSystem::RefreshEdgeCondos(const FRoadGraph& Roads)
{
	const int32 Version = Condos ? Condos->GetVersion() : -1;
	if (EdgeCondoRoads == Roads.GetVersion() && EdgeCondoVersion == Version)
	{
		return;
	}
	EdgeCondoRoads = Roads.GetVersion();
	EdgeCondoVersion = Version;
	EdgeCondo.Reset();
	if (!Condos || Condos->Count() == 0)
	{
		return;
	}
	int32 Slots = 0;
	Roads.ForEachEdge([&Slots](FRoadEdgeId Id, const FRoadEdge&) { Slots = FMath::Max(Slots, Id.Index + 1); });
	EdgeCondo.Init(INDEX_NONE, Slots);
	Roads.ForEachEdge([this, &Roads](FRoadEdgeId Id, const FRoadEdge&) { EdgeCondo[Id.Index] = Condos->FindEdge(Roads, Id); });
	// A rota guardada pode ter passado por dentro de um condomínio novo.
	PathCache.Reset();
}

void FTrafficSystem::OnNewDay()
{
	constexpr double AverageDays = 30.0;
	TollAvgDay += (TollToday - TollAvgDay) / AverageDays;
	TollToday = 0.0;
}

void FTrafficSystem::SetEdgeToll(int32 EdgeIndex, double Money)
{
	if (Money > 0.0)
	{
		EdgeToll.Add(EdgeIndex, Money);
	}
	else
	{
		EdgeToll.Remove(EdgeIndex);
	}
	PathCache.Reset();
}

double FTrafficSystem::TurnSeconds(const FRoadGraph& Roads, const FCityData& Data, int32 NodeIndex, FRoadEdgeId In) const
{
	const FTrafficConfig& T = Data.Traffic;
	const FRoadNode& N = Roads.GetNode(FRoadNodeId{ NodeIndex, 0 });
	if (N.Edges.Num() < 3)
	{
		return 0.0;
	}
	if (!NodeMaxSpeed.IsValidIndex(NodeIndex))
	{
		return 0.8;
	}
	if (NodeMaxSpeed[NodeIndex] <= 0.0)
	{
		// Nó que a busca ainda não tocou: o cache é derivado do grafo, preencher aqui não muda resultado.
		double Max = 0.01;
		for (const FRoadEdgeId EdgeId : N.Edges)
		{
			Max = FMath::Max(Max, SpeedMs(Data, Roads.GetEdge(EdgeId).Type));
		}
		const_cast<FTrafficSystem*>(this)->NodeMaxSpeed[NodeIndex] = Max;
		const_cast<FTrafficSystem*>(this)->NodeControlCache[NodeIndex] = static_cast<uint8>(EffectiveControl(Roads, Data, FRoadNodeId{ NodeIndex, N.Generation }));
	}
	const ENodeControl Control = static_cast<ENodeControl>(NodeControlCache[NodeIndex]);
	const bool bMinor = SpeedMs(Data, Roads.GetEdge(In).Type) < NodeMaxSpeed[NodeIndex] - 0.1;
	switch (Control)
	{
	case ENodeControl::Signal:
	{
		// Espera média de um quarto do ciclo; o ciclo sai do fluxo gravado, então é o mesmo depois de carregar.
		double Cycle = T.SignalCycleMinS, Green0 = 0.0;
		GetSignalTiming(Roads, Data, FRoadNodeId{ NodeIndex, N.Generation }, Cycle, Green0);
		return Cycle * 0.25;
	}
	case ENodeControl::Stop: return bMinor ? T.StopWaitS + 2.0 : 0.5;
	case ENodeControl::Yield: return bMinor ? 1.5 : 0.3;
	case ENodeControl::RoundaboutS:
	case ENodeControl::RoundaboutM:
	case ENodeControl::RoundaboutL: return 3.0;
	default: return 0.8;
	}
}

FTrafficSystem::FPathResult FTrafficSystem::FindPath(const FRoadGraph& Roads, const FCityData& Data, int32 StartState, int32 TargetState, EVehicleClass Class, int32 TimeClass)
{
	FPathResult Result;
	TimeClass = FMath::Clamp(TimeClass, 0, CitizenClassCount - 1);
	const uint64 Key = (static_cast<uint64>(StartState) << 34) | (static_cast<uint64>(TargetState) << 6) | (static_cast<uint64>(TimeClass) << 4) | static_cast<uint64>(Class);
	if (const FPathResult* Cached = PathCache.Find(Key))
	{
		++Stats.CacheHits;
		return *Cached;
	}
	++Stats.CacheMisses;

	if (SearchCost.Num() < StateSlots)
	{
		SearchCost.SetNumZeroed(StateSlots);
		SearchStamp.SetNumZeroed(StateSlots);
		SearchPrev.SetNumZeroed(StateSlots);
	}
	++SearchCounter;
	const double InvMaxSpeed = 1.0 / MaxSpeedMs(Data);
	// Valor do tempo de quem dirige (M18): a alta paga o pedágio para ganhar pouco; a baixa dá a volta.
	const double TimeValue = Data.Traffic.Toll.bEnabled ? Data.Traffic.Toll.TimeValueByClass[TimeClass] : 1.0;
	const double SecondsPerMoney = 3600.0 / FMath::Max(0.01, Data.Traffic.ValueOfTimePerHour * TimeValue);
	const double BoothTariff = Data.Traffic.Toll.Tariff[FMath::Clamp(static_cast<int32>(Class), 0, VehicleClassCount - 1)];
	// Condomínio (M18): rua de dentro só entra na rota de quem sai ou chega nele.
	RefreshEdgeCondos(Roads);
	const int32 StartCondo = EdgeCondo.IsValidIndex(StartState >> 1) ? EdgeCondo[StartState >> 1] : INDEX_NONE;
	const int32 TargetCondo = EdgeCondo.IsValidIndex(TargetState >> 1) ? EdgeCondo[TargetState >> 1] : INDEX_NONE;
	auto EndNodeOf = [&Roads](int32 State)
	{
		const FRoadEdge& E = Roads.GetEdge(FRoadEdgeId{ State >> 1, 0 });
		return (State & 1) == 0 ? E.B : E.A;
	};
	const FRoadEdge& TargetEdge = Roads.GetEdge(FRoadEdgeId{ TargetState >> 1, 0 });
	const FVector2D Goal = Roads.GetNode((TargetState & 1) == 0 ? TargetEdge.A : TargetEdge.B).Position;
	auto Heuristic = [&](int32 State) { return FVector2D::Distance(Roads.GetNode(EndNodeOf(State)).Position, Goal) * InvMaxSpeed; };

	// Os nós que a busca toca têm o controle e a velocidade máxima guardados (custo da conversão).
	auto PrepareNode = [&](int32 NodeIndex, FRoadNodeId NodeId)
	{
		if (NodeMaxSpeed[NodeIndex] > 0.0)
		{
			return;
		}
		const FRoadNode& N = Roads.GetNode(NodeId);
		double Max = 0.01;
		for (const FRoadEdgeId EdgeId : N.Edges)
		{
			Max = FMath::Max(Max, SpeedMs(Data, Roads.GetEdge(EdgeId).Type));
		}
		NodeMaxSpeed[NodeIndex] = Max;
		NodeControlCache[NodeIndex] = static_cast<uint8>(EffectiveControl(Roads, Data, NodeId));
	};

	struct FOpen
	{
		double F;
		int32 State;
	};
	// Empate desfeito pelo estado: a mesma pergunta sempre devolve a mesma rota.
	const auto Less = [](const FOpen& A, const FOpen& B) { return A.F < B.F || (A.F == B.F && A.State < B.State); };
	TArray<FOpen> Open;
	SearchStamp[StartState] = SearchCounter;
	SearchCost[StartState] = 0.0;
	SearchPrev[StartState] = INDEX_NONE;
	Open.HeapPush({ Heuristic(StartState), StartState }, Less);
	double BestTarget = TNumericLimits<double>::Max();
	int32 BestPrev = INDEX_NONE;
	while (Open.Num() > 0)
	{
		FOpen Top;
		Open.HeapPop(Top, Less, EAllowShrinking::No);
		const double G = SearchCost[Top.State];
		if (Top.F > G + Heuristic(Top.State) + 1e-9)
		{
			continue;
		}
		if (Top.F >= BestTarget)
		{
			break;
		}
		const FRoadNodeId NodeAtEnd = EndNodeOf(Top.State);
		const FRoadNode& Node = Roads.GetNode(NodeAtEnd);
		const FRoadNodeId NodeId{ NodeAtEnd.Index, Node.Generation };
		PrepareNode(NodeId.Index, NodeId);
		const FRoadEdgeId InEdge{ Top.State >> 1, Roads.GetEdge(FRoadEdgeId{ Top.State >> 1, 0 }).Generation };
		const double Turn = TurnSeconds(Roads, Data, NodeId.Index, InEdge);
		const bool bCanTurnBack = Node.Edges.Num() == 1 || IsRoundabout(static_cast<ENodeControl>(NodeControlCache[NodeId.Index]));
		for (const FRoadEdgeId EdgeId : Node.Edges)
		{
			const FRoadEdge& Edge = Roads.GetEdge(EdgeId);
			const uint8 Dir = Edge.A == NodeId ? 0 : 1;
			if (!Edge.CanTravel(Dir) || !Allows(Data, Edge.Type, Class) || (EdgeId.Index == InEdge.Index && !bCanTurnBack))
			{
				continue;
			}
			const int32 Private = EdgeCondo.IsValidIndex(EdgeId.Index) ? EdgeCondo[EdgeId.Index] : INDEX_NONE;
			if (Private != INDEX_NONE && Private != StartCondo && Private != TargetCondo)
			{
				continue;
			}
			const int32 Next = StateOf(EdgeId.Index, Dir);
			const double* Toll = EdgeToll.Find(EdgeId.Index);
			const FTollBooth* Booth = Booths.Find(EdgeId.Index);
			const double Money = (Toll ? *Toll : 0.0) + (Booth && Booth->Generation == EdgeId.Generation && Next != TargetState ? BoothTariff : 0.0);
			const double Enter = G + Turn + Money * SecondsPerMoney;
			if (Next == TargetState)
			{
				if (Enter < BestTarget)
				{
					BestTarget = Enter;
					BestPrev = Top.State;
				}
				continue;
			}
			const double Cost = Enter + EdgeSeconds(Roads, Data, EdgeId, Dir, Edge.Length, true);
			if (SearchStamp[Next] != SearchCounter || Cost < SearchCost[Next])
			{
				SearchStamp[Next] = SearchCounter;
				SearchCost[Next] = Cost;
				SearchPrev[Next] = Top.State;
				Open.HeapPush({ Cost + Heuristic(Next), Next }, Less);
			}
		}
	}
	if (BestPrev != INDEX_NONE)
	{
		Result.bOk = true;
		Result.Seconds = BestTarget;
		auto StepOf = [&Roads](int32 State)
		{
			const FRoadEdgeId Edge{ State >> 1, Roads.GetEdge(FRoadEdgeId{ State >> 1, 0 }).Generation };
			return FDirectedEdge{ Edge, static_cast<uint8>(State & 1) };
		};
		Result.Steps.Add(StepOf(TargetState));
		for (int32 State = BestPrev; State != INDEX_NONE; State = SearchPrev[State])
		{
			Result.Steps.Add(StepOf(State));
		}
		Algo::Reverse(Result.Steps);
	}
	PathCache.Add(Key, Result);
	return Result;
}

FTrafficRoute FTrafficSystem::FindRoute(const FRoadGraph& Roads, const FCityData& Data, FRoadEdgeId From, double FromAlongA, FRoadEdgeId To, double ToAlongA, int32 ForcedDir,
	EVehicleClass Class, int32 TimeClass)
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

	// Mão única e veículo proibido (M13): só os sentidos e trechos em que dá para andar.
	if (!Allows(Data, FromEdge.Type, Class) || !Allows(Data, ToEdge.Type, Class))
	{
		return Best;
	}
	for (uint8 StartDir = 0; StartDir < 2; ++StartDir)
	{
		if ((ForcedDir != INDEX_NONE && ForcedDir != StartDir) || !FromEdge.CanTravel(StartDir))
		{
			continue;
		}
		const double StartAlong = AlongInDir(FromAlongA, StartDir, FromEdge.Length);
		const double StartSeconds = EdgeSeconds(Roads, Data, From, StartDir, FromEdge.Length - StartAlong, true)
			+ BoothSeconds(Data, From, StartDir, FromEdge.Length, StartAlong, FromEdge.Length, Class, TimeClass);
		if (From == To)
		{
			const double DestAlong = AlongInDir(ToAlongA, StartDir, ToEdge.Length);
			if (DestAlong >= StartAlong)
			{
				Consider(EdgeSeconds(Roads, Data, From, StartDir, DestAlong - StartAlong, true) + BoothSeconds(Data, From, StartDir, FromEdge.Length, StartAlong, DestAlong, Class, TimeClass),
					{ FDirectedEdge{ From, StartDir } }, StartAlong, DestAlong);
			}
		}
		for (uint8 DestDir = 0; DestDir < 2; ++DestDir)
		{
			if (!ToEdge.CanTravel(DestDir))
			{
				continue;
			}
			const double DestAlong = AlongInDir(ToAlongA, DestDir, ToEdge.Length);
			const FPathResult Path = FindPath(Roads, Data, StateOf(From.Index, StartDir), StateOf(To.Index, DestDir), Class, TimeClass);
			if (!Path.bOk)
			{
				continue;
			}
			const double Seconds = StartSeconds + Path.Seconds + EdgeSeconds(Roads, Data, To, DestDir, DestAlong, true)
				+ BoothSeconds(Data, To, DestDir, ToEdge.Length, 0.0, DestAlong, Class, TimeClass);
			if (Seconds >= BestSeconds)
			{
				continue;
			}
			TArray<FDirectedEdge> Steps = Path.Steps;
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
		// A espera típica de cada cruzamento também é da viagem com a rua vazia (sinal, pare).
		if (i > 0)
		{
			const FDirectedEdge& Prev = Best.Steps[i - 1];
			Best.FreeSeconds += TurnSeconds(Roads, Data, EndNode(Roads, Prev).Index, Prev.Edge);
		}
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
	// Fluxo de cada braço de cruzamento (média que anda), para o tempo automático do sinal.
	const double Interval = FMath::Max(0.05, Data.Traffic.CongestionRefreshS);
	for (TPair<uint64, double>& Flow : ArmFlow)
	{
		const int32* Count = ArmCount.Find(Flow.Key);
		Flow.Value = FMath::Lerp(Flow.Value, (Count ? *Count : 0) / Interval, 0.3);
	}
	for (const TPair<uint64, int32>& Count : ArmCount)
	{
		if (!ArmFlow.Contains(Count.Key))
		{
			ArmFlow.Add(Count.Key, Count.Value / Interval * 0.3);
		}
	}
	ArmCount.Reset();
	// O ciclo do sinal muda com o fluxo: as rotas guardadas usavam o de antes.
	PathCache.Reset();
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
		VClass.Add(EVehicleClass::Car);
		VTag.Add(INDEX_NONE);
		VHoldUntil.AddZeroed();
		VBoothDone.AddZeroed();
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

void FTrafficSystem::Despawn(int32 Slot, bool bQuiet)
{
	if (!IsAlive(Slot))
	{
		return;
	}
	if (VKind[Slot] == ETripKind::Bus && !bQuiet)
	{
		// Chegou quem parou no destino (FinishTrip marca); o resto (impasse, estrada sumiu) segue do ponto.
		BusEvents.Add({ VTag[Slot], bBusArrived });
	}
	bBusArrived = false;
	VTag[Slot] = INDEX_NONE;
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
		if (VKind[Slot] != ETripKind::Test && VKind[Slot] != ETripKind::Bus)
		{
			++Stats.TimedTrips;
			Stats.TripSeconds += VAge[Slot];
			Stats.TripFreeSeconds += VFree[Slot];
		}
		const bool bLate = VAge[Slot] > VFree[Slot] * Data.Traffic.LateFactor + Data.Traffic.LateAllowanceS;
		Stats.Late += bLate ? 1 : 0;
		bSuccess = !bLate;
	}
	else
	{
		++Stats.GaveUp;
	}
	RecordTrip(VKind[Slot], bSuccess, Data);
	bBusArrived = bArrived;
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
	View.Class = VClass[Slot];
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

int32 FTrafficSystem::Spawn(const FRoadGraph& Roads, const FCityData& Data, FRoadEdgeId From, double FromAlongA, FRoadEdgeId To, double ToAlongA, ETripKind Kind,
	EVehicleClass Class, int32 Tag, int32 TimeClass)
{
	if (Stats.Vehicles >= Data.Traffic.MaxVehicles)
	{
		return INDEX_NONE;
	}
	FTrafficRoute Route = FindRoute(Roads, Data, From, FromAlongA, To, ToAlongA, INDEX_NONE, Class, TimeClass);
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
	VClass[Slot] = Class;
	VTag[Slot] = Tag;
	VHoldUntil[Slot] = 0.0;
	// Saiu depois da cabine do primeiro trecho: não passa por ela.
	{
		const FTollBooth* Booth = Booths.Find(First.Edge.Index);
		VBoothDone[Slot] = Booth && Booth->Generation == First.Edge.Generation
			&& Route.StartAlong > AlongInDir(Booth->AlongA, First.Dir, Roads.GetEdge(First.Edge).Length) ? 1 : 0;
	}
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
		Despawn(Slot, true);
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
	RefreshEdgeCondos(Roads);
	CongestionClock += Dt;
	if (CongestionClock >= Data.Traffic.CongestionRefreshS)
	{
		RefreshCongestion(Roads, Data);
	}
	SpawnTrips(Dt, Roads, Buildings, Zones, Data, Employed, Residents);
	SpawnServiceTrips(Dt, Roads, Buildings, Zones, Data);
	ProcessIntersections(Dt, Roads, Data);
	Move(Dt, Roads, Data);
	UpdateWorld(Roads, Data, true);
	Stats.LastStepMs = (FPlatformTime::Seconds() - StartTime) * 1000.0;
}

void FTrafficSystem::Revalidate(const FRoadGraph& Roads, const FCityData& Data)
{
	// Cabine num trecho refeito (partido, demolido): procura o trecho novo no mesmo lugar; sem trecho perto, sai.
	TArray<int32> Moved;
	for (const TPair<int32, FTollBooth>& Pair : Booths)
	{
		if (!Roads.IsAlive(FRoadEdgeId{ Pair.Key, Pair.Value.Generation }))
		{
			Moved.Add(Pair.Key);
		}
	}
	for (const int32 Old : Moved)
	{
		FTollBooth Booth = Booths.FindAndRemoveChecked(Old);
		double Along = 0.0;
		const FRoadEdgeId Edge = Roads.FindNearestEdge(Booth.Point, 6.0, &Along);
		if (Edge.IsSet() && !Booths.Contains(Edge.Index))
		{
			Booth.Generation = Edge.Generation;
			Booth.AlongA = Along;
			Booths.Add(Edge.Index, Booth);
		}
	}
	if (Moved.Num() > 0)
	{
		PathCache.Reset();
	}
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
			Route = FindRoute(Roads, Data, Current, AlongA, Dest, DestAlongA, Dir, VClass[Slot]);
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
	HomeCarShare.Reset();
	HomeClass.Reset();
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
			HomeCarShare.Add(Data.Economy.Classes[FMath::Clamp(Building.Class >= 0 ? Building.Class : Type.Class, 0, CitizenClassCount - 1)].CarShare);
			HomeClass.Add(static_cast<uint8>(FMath::Clamp(Building.Class >= 0 ? Building.Class : Type.Class, 0, CitizenClassCount - 1)));
		}
		if (Type.Jobs > 0)
		{
			Point.Weight = Type.Jobs;
			Jobs.Add(Point);
			if (Data.Zones.Types.IsValidIndex(Building.Zone) && Data.Zones.Types[Building.Zone].Role == EZoneRole::Commerce)
			{
				// O shopping atrai mais compras que a farmácia (M15).
				Point.Weight = Type.Jobs * Type.TrafficFactor;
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
			if (ChooseMode(Roads, Data, Home, Destinations[Dest], Kind))
			{
				continue;
			}
			Spawn(Roads, Data, Homes[Home].Edge, Homes[Home].AlongA, Destinations[Dest].Edge, Destinations[Dest].AlongA, Kind, EVehicleClass::Car, INDEX_NONE,
				HomeClass.IsValidIndex(Home) ? HomeClass[Home] : 1);
		}
	};
	Run(CommuteCarry, Jobs, JobWeights, ETripKind::Commute);
	Run(ShoppingCarry, Shops, ShopWeights, ETripKind::Shopping);
}

bool FTrafficSystem::ChooseMode(const FRoadGraph& Roads, const FCityData& Data, int32 Home, const FTripPoint& Dest, ETripKind Kind)
{
	if (!Transit || !FTransitSystem::IsEnabled(Data) || !Roads.IsAlive(Homes[Home].Edge) || !Roads.IsAlive(Dest.Edge))
	{
		return false;
	}
	const FBusConfig& B = Data.Traffic.Bus;
	FTransitStats& S = Transit->GetStatsMutable();
	const FVector2D From = RoadGeometry::PointAt(Roads.GetEdge(Homes[Home].Edge).Points, Homes[Home].AlongA).Point;
	const FVector2D To = RoadGeometry::PointAt(Roads.GetEdge(Dest.Edge).Points, Dest.AlongA).Point;
	// Perto: vai a pé, chega sempre.
	if (FVector2D::Distance(From, To) <= Data.Traffic.MaxWalkM)
	{
		RecordTrip(Kind, true, Data);
		++S.Walked;
		return true;
	}
	const bool bCar = Random.FRand() < (HomeCarShare.IsValidIndex(Home) ? HomeCarShare[Home] : 1.0);
	FTransitChoice Bus;
	bool bBus = Transit->ChooseBus(From, To, Data, Bus);
	if (bCar && bBus)
	{
		// Custo generalizado por pessoa: tempo vezes o valor do tempo, mais o combustível do carro ou a tarifa.
		const double PerSecond = Data.Traffic.ValueOfTimePerHour / 3600.0;
		const FTrafficRoute Car = FindRoute(Roads, Data, Homes[Home].Edge, Homes[Home].AlongA, Dest.Edge, Dest.AlongA, INDEX_NONE, EVehicleClass::Car,
			HomeClass.IsValidIndex(Home) ? HomeClass[Home] : 1);
		bBus = !Car.bOk || Bus.Seconds * PerSecond + B.Fare < Car.Seconds * PerSecond + B.CarTripCost;
	}
	if (bBus)
	{
		Transit->AddWaiting(Bus, static_cast<uint8>(Kind), Data.Traffic.PeoplePerVehicle);
		++S.ByBus;
		return true;
	}
	if (!bCar)
	{
		// Sem carro e sem ônibus: uma parte chega de carona ou de bicicleta, o resto perde a viagem.
		const bool bReached = Random.FRand() < B.ReachWithoutMode;
		RecordTrip(Kind, bReached, Data);
		++(bReached ? S.NoModeReached : S.NoModeLost);
		return true;
	}
	++S.ByCar;
	return false;
}

void FTrafficSystem::SpawnServiceTrips(double Dt, const FRoadGraph& Roads, const FBuildingSet& Buildings, const FZoneGrid& Zones, const FCityData& Data)
{
	const FTrafficConfig& T = Data.Traffic;
	if (T.ServiceTripsPerS <= 0.0 || Homes.Num() == 0)
	{
		return;
	}
	// Do prédio público para uma casa que ele atende, mais vezes quanto mais da capacidade ele usa.
	Buildings.ForEach([&](int32 Index, const FBuilding& Building)
	{
		if (!Building.IsPublic() || Building.bAbandoned || !Data.Services.Types.IsValidIndex(Building.PublicType))
		{
			return;
		}
		const FPublicBuildingType& Type = Data.Services.Types[Building.PublicType];
		if (Type.RadiusM <= 0.0 || !IsReachService(Type.Service) || Type.Service == EServiceKind::Leisure || Type.Service == EServiceKind::Library
			|| Type.GarbageRole != EGarbageRole::None || Type.BoostCapacity > 0.0)
		{
			return;
		}
		double& Carry = ServiceCarry.FindOrAdd(Index);
		const double Use = Type.Capacity > 0.0 ? FMath::Clamp(Building.UsedCapacity / Type.Capacity, 0.2, 1.0) : 0.5;
		Carry += T.ServiceTripsPerS * Use * Dt;
		if (Carry < 1.0 || Stats.Vehicles >= T.MaxVehicles)
		{
			return;
		}
		Carry -= 1.0;
		const FRoadEdgeId From = FCityServices::AccessEdgeOf(Building, Zones);
		if (!From.IsSet() || !Roads.IsAlive(From))
		{
			return;
		}
		// Algumas casas sorteadas; vai para a primeira dentro do alcance.
		for (int32 Try = 0; Try < 6; ++Try)
		{
			const FTripPoint& Home = Homes[Random.RandRange(0, Homes.Num() - 1)];
			if (!Roads.IsAlive(Home.Edge))
			{
				continue;
			}
			const FVector2D HomePoint = RoadGeometry::PointAt(Roads.GetEdge(Home.Edge).Points, Home.AlongA).Point;
			if (FVector2D::Distance(HomePoint, Building.Center) <= Type.RadiusM)
			{
				const double FromAlong = RoadGeometry::Closest(Roads.GetEdge(From).Points, Building.Center).Along;
				Spawn(Roads, Data, From, FromAlong, Home.Edge, Home.AlongA, ETripKind::Service, EVehicleClass::Service);
				break;
			}
		}
	});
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
	// Quem espera há muito passa na frente de tudo (senão a rua pequena nunca entra na avenida).
	const double Promote = T.MaxWaitS * 0.5;
	for (const int32 NodeIndex : Nodes)
	{
		TArray<int32>& Waiting = Requests[NodeIndex];
		const FRoadNodeId NodeId{ NodeIndex, Roads.GetNode(FRoadNodeId{ NodeIndex, 0 }).Generation };
		const FRoadNode& Node = Roads.GetNode(NodeId);
		const ENodeControl Control = EffectiveControl(Roads, Data, NodeId);
		double MaxSpeed = 0.0;
		for (const FRoadEdgeId EdgeId : Node.Edges)
		{
			MaxSpeed = FMath::Max(MaxSpeed, SpeedMs(Data, Roads.GetEdge(EdgeId).Type));
		}
		auto InEdgeOf = [&](int32 Slot) { return FRoadEdgeId{ VEdge[Slot], VGen[Slot] }; };
		auto Priority = [&](int32 Slot) { return SpeedMs(Data, Roads.GetEdge(InEdgeOf(Slot)).Type); };
		auto IsMinor = [&](int32 Slot) { return Node.Edges.Num() >= 3 && Priority(Slot) < MaxSpeed - 0.1; };

		// Quem pode tentar agora, pelo controle do nó.
		bool bMajorWaiting = false;
		for (const int32 Slot : Waiting)
		{
			bMajorWaiting |= !IsMinor(Slot);
		}
		TArray<int32> Eligible;
		for (const int32 Slot : Waiting)
		{
			const bool bPromoted = VWait[Slot] >= Promote;
			bool bOk = true;
			switch (Control)
			{
			case ENodeControl::Signal:
				bOk = IsArmGreen(Roads, Data, NodeId, InEdgeOf(Slot));
				break;
			case ENodeControl::Stop:
				// Na via menor para na faixa e só entra sem ninguém da via maior esperando.
				bOk = !IsMinor(Slot) || (Now - VArrive[Slot] >= T.StopWaitS && (!bMajorWaiting || bPromoted));
				break;
			case ENodeControl::Yield:
				bOk = !IsMinor(Slot) || !bMajorWaiting || bPromoted;
				break;
			default:
				break;
			}
			if (bOk)
			{
				Eligible.Add(Slot);
			}
		}
		// Sem controle, entre vias iguais: cede a quem vem pela direita (regra do CTB, art. 29).
		TMap<int32, bool> YieldsRight;
		if (Control == ENodeControl::None || Control == ENodeControl::Auto)
		{
			for (const int32 A : Eligible)
			{
				const FVector2D HeadingA = -Roads.DirectionFrom(InEdgeOf(A), NodeId);
				const FVector2D RightA(-HeadingA.Y, HeadingA.X);
				bool bYields = false;
				for (const int32 B : Eligible)
				{
					if (B != A && FMath::IsNearlyEqual(Priority(A), Priority(B), 0.1))
					{
						bYields |= FVector2D::DotProduct(Roads.DirectionFrom(InEdgeOf(B), NodeId), RightA) > 0.3;
					}
				}
				YieldsRight.Add(A, bYields);
			}
		}
		const bool bFifo = IsRoundabout(Control);
		Eligible.Sort([&](int32 A, int32 B)
		{
			const bool PromotedA = VWait[A] >= Promote;
			const bool PromotedB = VWait[B] >= Promote;
			if (PromotedA != PromotedB)
			{
				return PromotedA;
			}
			if (!bFifo)
			{
				const double PriorityA = Priority(A);
				const double PriorityB = Priority(B);
				if (PriorityA != PriorityB)
				{
					return PriorityA > PriorityB;
				}
				const bool* YA = YieldsRight.Find(A);
				const bool* YB = YieldsRight.Find(B);
				const bool bYA = YA && *YA;
				const bool bYB = YB && *YB;
				if (bYA != bYB)
				{
					return !bYA;
				}
			}
			if (VArrive[A] != VArrive[B])
			{
				return VArrive[A] < VArrive[B];
			}
			return A < B;
		});

		double Factor = 1.0;
		switch (Control)
		{
		case ENodeControl::Signal: Factor = T.SignalThroughput; break;
		case ENodeControl::Stop: Factor = T.StopThroughput; break;
		case ENodeControl::RoundaboutS: Factor = T.RoundaboutThroughput[0]; break;
		case ENodeControl::RoundaboutM: Factor = T.RoundaboutThroughput[1]; break;
		case ENodeControl::RoundaboutL: Factor = T.RoundaboutThroughput[2]; break;
		default: break;
		}
		double& Carry = NodeCarry.FindOrAdd(NodeIndex);
		Carry += T.NodeThroughputPerS * Factor * Dt;
		int32 Granted = 0;
		for (const int32 Slot : Eligible)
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
			// Pedestre atravessando o braço de onde ele sai ou para onde vai: espera.
			const FRoadEdge& In = Roads.GetEdge(InEdgeOf(Slot));
			const FRoadEdge& Out = Roads.GetEdge(Next.Edge);
			if (BlockedArms.Contains(ArmKey(VEdge[Slot], In.A == NodeId)) || BlockedArms.Contains(ArmKey(Next.Edge.Index, Out.A == NodeId)))
			{
				continue;
			}
			const int32 Lane = PickEntryLane(Roads, Data, Next);
			if (Lane == INDEX_NONE)
			{
				continue;
			}
			++ArmCount.FindOrAdd(FlowKey(NodeIndex, VEdge[Slot]));
			Lanes[LaneKey(VEdge[Slot], VDir[Slot], VLane[Slot])].RemoveAt(0);
			++VStep[Slot];
			VEdge[Slot] = Next.Edge.Index;
			VGen[Slot] = Next.Edge.Generation;
			VDir[Slot] = Next.Dir;
			VLane[Slot] = static_cast<uint8>(Lane);
			VPos[Slot] = 0.0;
			VArrive[Slot] = -1.0;
			VWait[Slot] = 0.0;
			VBoothDone[Slot] = 0;
			GetLane(LaneKey(Next.Edge.Index, Next.Dir, Lane)).Add(Slot);
			++Granted;
			++NodePasses.FindOrAdd(NodeIndex);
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
			// Faixa de pedestres no meio do trecho com gente atravessando: para antes dela.
			if (const TArray<double>* Mids = BlockedMid.Find(VEdge[Slot]))
			{
				for (const double AlongA : *Mids)
				{
					const double Stop = AlongInDir(AlongA, VDir[Slot], Edge.Length) - 3.0;
					if (Stop >= VPos[Slot] - 0.5)
					{
						Limit = FMath::Min(Limit, FMath::Max(VPos[Slot], Stop));
					}
				}
			}
			// Pedágio (M18): chega à cabine, paga e espera a vez dela (a espera da cabine não conta como impasse).
			if (!VBoothDone[Slot])
			{
				FTollBooth* Booth = Booths.Find(VEdge[Slot]);
				if (Booth && Booth->Generation == VGen[Slot] && VClass[Slot] != EVehicleClass::Service)
				{
					const double At = AlongInDir(Booth->AlongA, VDir[Slot], Edge.Length);
					if (VPos[Slot] >= At - 0.05)
					{
						const double Start = FMath::Max(Now, Booth->NextFree);
						Booth->NextFree = Start + 1.0 / FMath::Max(0.05, T.Toll.ThroughputPerS);
						VHoldUntil[Slot] = Booth->NextFree;
						VBoothDone[Slot] = 1;
						++Booth->Passages;
						const double Paid = T.Toll.Tariff[FMath::Clamp(static_cast<int32>(VClass[Slot]), 0, VehicleClassCount - 1)];
						TollToday += Paid;
						TollTotal += Paid;
					}
					else
					{
						Limit = FMath::Min(Limit, At);
					}
				}
			}
			if (VHoldUntil[Slot] > Now)
			{
				Limit = FMath::Min(Limit, VPos[Slot]);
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
			VWait[Slot] = Speed < StoppedMs && VHoldUntil[Slot] <= Now ? VWait[Slot] + Dt : 0.0;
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

void FTrafficSystem::SerializeSave(FArchive& Ar, int32 Version)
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
			VKind.Add(static_cast<ETripKind>(FMath::Min<uint8>(Kind, static_cast<uint8>(ETripKind::Count) - 1)));
		}
	}
	// Versão 2 (M13): a classe do veículo; antes, todo mundo era carro.
	TArray<uint8> Classes;
	if (Ar.IsSaving())
	{
		for (const EVehicleClass Class : VClass)
		{
			Classes.Add(static_cast<uint8>(Class));
		}
	}
	if (Version >= 2)
	{
		Ar << Classes;
	}
	// Versão 3 (M16): a marca do ônibus e quem tem carro em cada casa.
	if (Version >= 3)
	{
		Ar << VTag << HomeCarShare;
	}
	else if (Ar.IsLoading())
	{
		VTag.Init(INDEX_NONE, Alive.Num());
		HomeCarShare.Reset();
	}
	// Versão 4 (M18): o pedágio (cabines, quem espera nelas, o que entrou) e a classe de cada casa.
	if (Version >= 4)
	{
		Ar << VHoldUntil << VBoothDone << Booths << TollToday << TollAvgDay << TollTotal << HomeClass;
	}
	else if (Ar.IsLoading())
	{
		VHoldUntil.Init(0.0, Alive.Num());
		VBoothDone.Init(0, Alive.Num());
		Booths.Reset();
		TollToday = TollAvgDay = TollTotal = 0.0;
		HomeClass.Reset();
	}
	if (Ar.IsLoading())
	{
		VClass.Init(EVehicleClass::Car, Alive.Num());
		for (int32 i = 0; i < Classes.Num() && i < VClass.Num(); ++i)
		{
			VClass[i] = static_cast<EVehicleClass>(FMath::Min<uint8>(Classes[i], VehicleClassCount - 1));
		}
	}
	Ar << VPos << VSpeed << VWait << VAge << VFree << VArrive << VStep << VRoute << VDestAlong << VDestPoint << VPrevXY << VXY << VPrevYaw << VYaw << FreeSlots;
	Ar << Lanes << LaneOrder << NodeCarry << NodePasses << Occupancy << CongestionClock;
	if (Version >= 2)
	{
		// O sinal automático e o serviço público dependem disto: sem gravar, a cidade carregada andaria diferente.
		Ar << ArmCount << ArmFlow << ServiceCarry;
	}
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
