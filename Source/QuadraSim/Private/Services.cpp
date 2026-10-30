#include "Services.h"
#include "BuildingSet.h"
#include "ZoneGrid.h"
#include "QuadraSimLog.h"

namespace
{
	/** Um candidato a atendimento: quem atende, quem é atendido e a distância entre eles. */
	struct FServiceOffer
	{
		double Distance = 0.0;
		int32 Consumer = INDEX_NONE;
		int32 Provider = INDEX_NONE;

		bool operator<(const FServiceOffer& Other) const
		{
			// Empate desfeito pelos índices: o resultado não depende da ordem da memória.
			if (Distance != Other.Distance)
			{
				return Distance < Other.Distance;
			}
			if (Consumer != Other.Consumer)
			{
				return Consumer < Other.Consumer;
			}
			return Provider < Other.Provider;
		}
	};

	/** Distância pela estrada de um ponto (com frente para Start) até cada nó do componente; para além de MaxDistance. */
	void RoadDistances(const FRoadGraph& Roads, FRoadEdgeId Start, const FVector2D& From, int32 NodeSlots, TArray<double>& OutDistance,
		double MaxDistance = TNumericLimits<double>::Max())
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

	double DistanceTo(const FRoadGraph& Roads, const TArray<double>& NodeDistance, FRoadEdgeId ProviderEdge, const FVector2D& ProviderCenter,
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

	/** Na primeira passada cada prédio só disputa as usinas mais perto dele. */
	constexpr int32 NearestProviders = 4;

	/**
	 * Do mais perto para o mais longe: cada um fica com o primeiro que ainda tem
	 * capacidade para ele. Consumer e Provider são posições nas listas do cálculo.
	 */
	void Allocate(TArray<FServiceOffer>& Offers, const TArray<double>& Need, TArray<double>& Remaining, TArray<bool>& Served)
	{
		Offers.Sort();
		for (const FServiceOffer& Offer : Offers)
		{
			if (!Served[Offer.Consumer] && Remaining[Offer.Provider] >= Need[Offer.Consumer])
			{
				Remaining[Offer.Provider] -= Need[Offer.Consumer];
				Served[Offer.Consumer] = true;
			}
		}
	}

	/** As tantas usinas mais perto de um prédio, em ordem. */
	struct FNearest
	{
		double Distance[NearestProviders];
		int32 Provider[NearestProviders];
		int32 Count = 0;

		void Offer(double D, int32 P)
		{
			int32 At = Count < NearestProviders ? Count : NearestProviders - 1;
			if (Count == NearestProviders && D >= Distance[At])
			{
				return;
			}
			while (At > 0 && Distance[At - 1] > D)
			{
				Distance[At] = Distance[At - 1];
				Provider[At] = Provider[At - 1];
				--At;
			}
			Distance[At] = D;
			Provider[At] = P;
			Count = FMath::Min(Count + 1, NearestProviders);
		}
	};
}

void FCityServices::Reset()
{
	EdgeComponent.Reset();
	SparePower.Reset();
	SpareWater.Reset();
	for (FServiceTotals& One : Totals)
	{
		One = FServiceTotals();
	}
	Abandoned = 0;
	LotCoverage.Reset();
	Reach.Reset();
	Garbage = FGarbageDay();
}

double FCityServices::ConsumptionOf(const FBuildingType& Type, const FServicesConfig& Config)
{
	return Type.Households * Config.ConsumptionPerHousehold + Type.Jobs * Config.ConsumptionPerJob;
}

FRoadEdgeId FCityServices::AccessEdgeOf(const FBuilding& Building, const FZoneGrid& Zones)
{
	for (const int32 Cell : Building.Cells)
	{
		if (Zones.IsAlive(Cell) && Zones.GetCell(Cell).Depth == 0)
		{
			return Zones.GetCell(Cell).Edge;
		}
	}
	return FRoadEdgeId();
}

double FCityServices::GetSpare(int32 Component, EServiceKind Kind) const
{
	const TArray<double>& Spare = Kind == EServiceKind::Power ? SparePower : SpareWater;
	return Spare.IsValidIndex(Component) ? Spare[Component] : 0.0;
}

bool FCityServices::CanGrowAt(const FZoneCell& Front) const
{
	const int32 Component = ComponentOf(Front.Edge);
	return Component != INDEX_NONE && SparePower[Component] > 0.0 && SpareWater[Component] > 0.0;
}

void FCityServices::BuildComponents(const FRoadGraph& Roads)
{
	EdgeComponent.Reset();
	TMap<int32, int32> NodeComponent;
	int32 Count = 0;
	Roads.ForEachNode([&](FRoadNodeId Seed, const FRoadNode&)
	{
		if (NodeComponent.Contains(Seed.Index))
		{
			return;
		}
		TArray<FRoadNodeId> Stack = { Seed };
		NodeComponent.Add(Seed.Index, Count);
		while (Stack.Num() > 0)
		{
			const FRoadNodeId Node = Stack.Pop(EAllowShrinking::No);
			for (const FRoadEdgeId Edge : Roads.GetNode(Node).Edges)
			{
				EdgeComponent.Add(Edge, Count);
				const FRoadNodeId Next = Roads.OtherEnd(Edge, Node);
				if (Next.IsSet() && !NodeComponent.Contains(Next.Index))
				{
					NodeComponent.Add(Next.Index, Count);
					Stack.Add(Next);
				}
			}
		}
		++Count;
	});
	SparePower.Init(0.0, Count);
	SpareWater.Init(0.0, Count);
}

void FCityServices::Update(FBuildingSet& Buildings, const FZoneGrid& Zones, const FRoadGraph& Roads, const FCityData& Data)
{
	BuildComponents(Roads);
	for (FServiceTotals& One : Totals)
	{
		One = FServiceTotals();
	}
	Abandoned = 0;

	int32 NodeSlots = 0;
	Roads.ForEachNode([&NodeSlots](FRoadNodeId Id, const FRoadNode&) { NodeSlots = FMath::Max(NodeSlots, Id.Index + 1); });

	// Quem pede (prédio de zona em uso) e quem atende (prédio público), por serviço.
	struct FPlace
	{
		int32 Building = INDEX_NONE;
		FRoadEdgeId Edge;
		FVector2D Center;
		int32 Component = INDEX_NONE;
		double Capacity = 0.0;
		double RadiusM = 0.0;
	};
	TArray<FPlace> Consumers;
	TArray<double> Need;
	TArray<FPlace> Providers[ServiceKindCount];
	// M15: quem reforça os do mesmo serviço em volta (cadeia) não atende ninguém; aterro e reciclagem também não.
	TArray<FPlace> Boosters[ServiceKindCount];
	Buildings.ForEach([&](int32 Index, const FBuilding& Building)
	{
		FPlace Place;
		Place.Building = Index;
		Place.Edge = AccessEdgeOf(Building, Zones);
		Place.Center = Building.Center;
		Place.Component = Place.Edge.IsSet() ? ComponentOf(Place.Edge) : INDEX_NONE;
		if (Building.IsPublic())
		{
			const FPublicBuildingType& Type = Data.Services.Types[Building.PublicType];
			Place.Capacity = Type.Capacity;
			Place.RadiusM = Type.RadiusM;
			if (Type.BoostCapacity > 0.0)
			{
				Place.Capacity = Type.BoostCapacity;
				Place.RadiusM = Type.BoostRadiusM;
				Boosters[static_cast<int32>(Type.Service)].Add(Place);
				Buildings.SetServiceState(Index, true, true, 0, 0.0);
				return;
			}
			if (Type.GarbageRole != EGarbageRole::None)
			{
				Buildings.SetServiceState(Index, true, true, 0, 0.0);
				return;
			}
			Providers[static_cast<int32>(Type.Service)].Add(Place);
			Totals[static_cast<int32>(Type.Service)].Providers += 1;
			Totals[static_cast<int32>(Type.Service)].Capacity += Type.Capacity;
		}
		else if (Building.bAbandoned)
		{
			++Abandoned;
		}
		else
		{
			Consumers.Add(Place);
			Need.Add(ConsumptionOf(Data.Buildings.Types[Building.Type], Data.Services));
		}
	});
	const int32 ConsumerCount = Consumers.Num();
	TArray<double> One;
	One.Init(1.0, ConsumerCount);
	// Reforço (cadeia, M15): soma capacidade aos prédios do mesmo serviço até o alcance dela pela rede.
	TArray<double> BoostDistance;
	for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
	{
		for (const FPlace& Booster : Boosters[Kind])
		{
			if (Booster.Component == INDEX_NONE)
			{
				continue;
			}
			RoadDistances(Roads, Booster.Edge, Booster.Center, NodeSlots, BoostDistance, Booster.RadiusM);
			for (FPlace& Provider : Providers[Kind])
			{
				if (Provider.Component == Booster.Component
					&& DistanceTo(Roads, BoostDistance, Booster.Edge, Booster.Center, Provider.Edge, Provider.Center) <= Booster.RadiusM)
				{
					Provider.Capacity += Booster.Capacity;
					Totals[Kind].Capacity += Booster.Capacity;
				}
			}
		}
	}
	// Células de zona (para o valor do terreno e o mapa): a cobertura pelo alcance de cada serviço.
	TArray<int32> LotIndex;
	TArray<FRoadEdgeId> LotEdge;
	TArray<FVector2D> LotCenter;
	TArray<int32> LotComponent;
	int32 LotSlots = 0;
	Zones.ForEachCell([&](int32 Index, const FZoneCell& Cell)
	{
		LotIndex.Add(Index);
		LotEdge.Add(Cell.Edge);
		LotCenter.Add(Cell.Center);
		LotComponent.Add(ComponentOf(Cell.Edge));
		LotSlots = FMath::Max(LotSlots, Index + 1);
	});
	LotCoverage.Init(0, LotSlots);
	Reach.Reset();

	TArray<bool> Served[ServiceKindCount];
	TArray<double> NodeDistance;
	TArray<double> Distance;
	TArray<FNearest> Nearest;
	for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
	{
		const TArray<FPlace>& Kinds = Providers[Kind];
		Served[Kind].Init(false, ConsumerCount);
		TArray<double> Remaining;
		for (const FPlace& Provider : Kinds)
		{
			Remaining.Add(Provider.Capacity);
		}
		TArray<FServiceOffer> Offers;
		if (IsUtility(static_cast<EServiceKind>(Kind)))
		{
			// Distância pela estrada de cada usina a cada prédio da mesma rede; cada prédio
			// guarda as mais perto. A matriz fica para a segunda passada.
			Distance.Init(TNumericLimits<double>::Max(), Kinds.Num() * ConsumerCount);
			Nearest.SetNum(ConsumerCount);
			for (FNearest& Near : Nearest)
			{
				Near.Count = 0;
			}
			for (int32 P = 0; P < Kinds.Num(); ++P)
			{
				if (Kinds[P].Component == INDEX_NONE)
				{
					continue;
				}
				RoadDistances(Roads, Kinds[P].Edge, Kinds[P].Center, NodeSlots, NodeDistance);
				for (int32 C = 0; C < ConsumerCount; ++C)
				{
					if (Consumers[C].Component == Kinds[P].Component)
					{
						const double D = DistanceTo(Roads, NodeDistance, Kinds[P].Edge, Kinds[P].Center, Consumers[C].Edge, Consumers[C].Center);
						Distance[P * ConsumerCount + C] = D;
						Nearest[C].Offer(D, P);
					}
				}
			}
			for (int32 C = 0; C < ConsumerCount; ++C)
			{
				for (int32 i = 0; i < Nearest[C].Count; ++i)
				{
					Offers.Add({ Nearest[C].Distance[i], C, Nearest[C].Provider[i] });
				}
				Totals[Kind].Demand += Need[C];
			}
			Allocate(Offers, Need, Remaining, Served[Kind]);

			// Segunda passada: quem ficou sem e ainda cabe em alguma usina mais longe da mesma rede.
			Offers.Reset();
			for (int32 C = 0; C < ConsumerCount; ++C)
			{
				if (Served[Kind][C])
				{
					continue;
				}
				for (int32 P = 0; P < Kinds.Num(); ++P)
				{
					const double D = Distance[P * ConsumerCount + C];
					if (D < TNumericLimits<double>::Max() && Remaining[P] >= Need[C])
					{
						Offers.Add({ D, C, P });
					}
				}
			}
			if (Offers.Num() > 0)
			{
				Allocate(Offers, Need, Remaining, Served[Kind]);
			}
		}
		else if (Kind != static_cast<int32>(EServiceKind::Transport))
		{
			// Alcance andando pela rede (M15): rio sem ponte corta o atendimento.
			TArray<bool> InReach;
			InReach.Init(false, ConsumerCount);
			for (int32 P = 0; P < Kinds.Num(); ++P)
			{
				if (Kinds[P].Component == INDEX_NONE)
				{
					continue;
				}
				RoadDistances(Roads, Kinds[P].Edge, Kinds[P].Center, NodeSlots, NodeDistance, Kinds[P].RadiusM);
				int32 Reached = 0;
				for (int32 C = 0; C < ConsumerCount; ++C)
				{
					if (Consumers[C].Component != Kinds[P].Component)
					{
						continue;
					}
					const double D = DistanceTo(Roads, NodeDistance, Kinds[P].Edge, Kinds[P].Center, Consumers[C].Edge, Consumers[C].Center);
					if (D <= Kinds[P].RadiusM)
					{
						Offers.Add({ D, C, P });
						InReach[C] = true;
						++Reached;
					}
				}
				Reach.Add(Kinds[P].Building, TPair<int32, int32>(Reached, 0));
				for (int32 L = 0; L < LotIndex.Num(); ++L)
				{
					if (LotComponent[L] == Kinds[P].Component && !(LotCoverage[LotIndex[L]] & (1u << Kind))
						&& DistanceTo(Roads, NodeDistance, Kinds[P].Edge, Kinds[P].Center, LotEdge[L], LotCenter[L]) <= Kinds[P].RadiusM)
					{
						LotCoverage[LotIndex[L]] |= static_cast<uint16>(1u << Kind);
					}
				}
			}
			for (const bool bIn : InReach)
			{
				Totals[Kind].Demand += bIn ? 1.0 : 0.0;
			}
			Allocate(Offers, One, Remaining, Served[Kind]);
		}
		for (int32 P = 0; P < Kinds.Num(); ++P)
		{
			const double Used = Kinds[P].Capacity - Remaining[P];
			Totals[Kind].Used += Used;
			Buildings.SetServiceState(Kinds[P].Building, true, true, 0, Used);
			if (TPair<int32, int32>* Pair = Reach.Find(Kinds[P].Building))
			{
				Pair->Value = FMath::RoundToInt32(Used);
			}
			if (Kinds[P].Component != INDEX_NONE && (Kind == static_cast<int32>(EServiceKind::Power) || Kind == static_cast<int32>(EServiceKind::Water)))
			{
				TArray<double>& Spare = Kind == static_cast<int32>(EServiceKind::Power) ? SparePower : SpareWater;
				Spare[Kinds[P].Component] += Remaining[P];
			}
		}
		int32 ServedCount = 0;
		for (const bool bServed : Served[Kind])
		{
			ServedCount += bServed ? 1 : 0;
		}
		Totals[Kind].Served = ServedCount;
		Totals[Kind].Unserved = ConsumerCount - ServedCount;
	}

	// Sem nenhuma estação de esgoto na cidade (save antigo, dados de teste), ninguém é cobrado por isso.
	const bool bAnySewage = Providers[static_cast<int32>(EServiceKind::Sewage)].Num() > 0 || Data.Services.SewagePollutionPerConsumption > 0.0;
	for (int32 C = 0; C < ConsumerCount; ++C)
	{
		uint16 Coverage = 0;
		for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
		{
			if (IsReachService(static_cast<EServiceKind>(Kind)) && Served[Kind][C])
			{
				Coverage |= static_cast<uint16>(1u << Kind);
			}
		}
		Buildings.SetServiceState(Consumers[C].Building, Served[static_cast<int32>(EServiceKind::Power)][C], Served[static_cast<int32>(EServiceKind::Water)][C], Coverage, 0.0);
		Buildings.SetSewage(Consumers[C].Building, Served[static_cast<int32>(EServiceKind::Sewage)][C] || !bAnySewage);
	}
}

int32 FCityServices::DailyUpdate(FBuildingSet& Buildings, FZoneGrid& Zones, const FCityData& Data)
{
	// O lixo do dia (M15): a coleta junta dos prédios que cobre; a reciclagem tira uma parte; o resto enche os
	// aterros, do mais vazio para o mais cheio; o que não cabe vai para fora (custo no mês).
	Garbage = FGarbageDay();
	Garbage.Collected = Totals[static_cast<int32>(EServiceKind::Garbage)].Served * Data.Services.GarbagePerBuildingDay;
	double Left = Garbage.Collected;
	TArray<TPair<double, int32>> Landfills;
	Buildings.ForEach([&](int32 Index, const FBuilding& B)
	{
		if (!B.IsPublic() || B.bAbandoned)
		{
			return;
		}
		const FPublicBuildingType& Type = Data.Services.Types[B.PublicType];
		if (Type.GarbageRole == EGarbageRole::Recycling)
		{
			const double Taken = FMath::Min(Left, Type.RecyclePerDay);
			Garbage.Recycled += Taken;
			Left -= Taken;
		}
		else if (Type.GarbageRole == EGarbageRole::Landfill)
		{
			Landfills.Add({ B.Stored / FMath::Max(1.0, Type.Storage), Index });
			Garbage.LandfillCapacity += Type.Storage;
		}
	});
	Landfills.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value; });
	for (const TPair<double, int32>& Site : Landfills)
	{
		const FBuilding& B = Buildings.Get(Site.Value);
		const double Room = FMath::Max(0.0, Data.Services.Types[B.PublicType].Storage - B.Stored);
		const double Put = FMath::Min(Room, Left);
		Buildings.SetStored(Site.Value, B.Stored + Put);
		Garbage.Landfilled += Put;
		Left -= Put;
	}
	Garbage.Exported = Left;
	for (const TPair<double, int32>& Site : Landfills)
	{
		Garbage.LandfillStored += Buildings.Get(Site.Value).Stored;
	}

	TArray<int32> Unserved;
	TArray<int32> Vanishing;
	Buildings.ForEach([&](int32 Index, const FBuilding& Building)
	{
		if (Building.IsPublic())
		{
			return;
		}
		if (Building.bAbandoned)
		{
			Vanishing.Add(Index);
		}
		else
		{
			Unserved.Add(Index);
		}
	});
	int32 NewlyAbandoned = 0;
	for (const int32 Index : Unserved)
	{
		const FBuilding& Building = Buildings.Get(Index);
		if (Buildings.CountUnservedDay(Index, !Building.bPower || !Building.bWater, Data.Services.DaysToAbandon))
		{
			++NewlyAbandoned;
			UE_LOG(LogServices, Verbose, TEXT("Prédio %d em (%.0f, %.0f) abandonado (%s)"), Index, Building.Center.X, Building.Center.Y,
				!Building.bPower && !Building.bWater ? TEXT("sem energia e sem água") : !Building.bPower ? TEXT("sem energia") : TEXT("sem água"));
		}
	}
	int32 Removed = 0;
	for (const int32 Index : Vanishing)
	{
		if (Buildings.CountAbandonedDay(Index, Data.Services.DaysToVanish))
		{
			Buildings.Remove(Index, Zones);
			++Removed;
		}
	}
	// A contagem acompanha o dia sem esperar o próximo cálculo de atendimento.
	Abandoned += NewlyAbandoned - Removed;
	if (NewlyAbandoned > 0)
	{
		UE_LOG(LogServices, Log, TEXT("%d prédio(s) abandonado(s) depois de %d dias sem energia ou água"), NewlyAbandoned, Data.Services.DaysToAbandon);
	}
	if (Removed > 0)
	{
		UE_LOG(LogServices, Log, TEXT("%d prédio(s) abandonado(s) sumiram"), Removed);
	}
	return Removed;
}
