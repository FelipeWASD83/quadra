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

	/** Distância pela estrada de um ponto (com frente para Start) até cada nó do componente. */
	void RoadDistances(const FRoadGraph& Roads, FRoadEdgeId Start, const FVector2D& From, int32 NodeSlots, TArray<double>& OutDistance)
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
			if (Top.Key > OutDistance[Top.Value])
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

	/** Do mais perto para o mais longe: cada um fica com o primeiro que ainda tem capacidade para ele. */
	void Allocate(TArray<FServiceOffer>& Offers, const TFunctionRef<double(int32 Consumer)> NeedOf, TMap<int32, double>& InOutRemaining, TSet<int32>& OutServed)
	{
		Offers.Sort();
		for (const FServiceOffer& Offer : Offers)
		{
			if (OutServed.Contains(Offer.Consumer))
			{
				continue;
			}
			double& Remaining = InOutRemaining.FindChecked(Offer.Provider);
			const double Need = NeedOf(Offer.Consumer);
			if (Remaining >= Need)
			{
				Remaining -= Need;
				OutServed.Add(Offer.Consumer);
			}
		}
	}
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
	};
	TArray<FPlace> Consumers;
	TArray<FPlace> Providers[ServiceKindCount];
	TMap<int32, double> Need;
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
			Need.Add(Index, ConsumptionOf(Data.Buildings.Types[Building.Type], Data.Services));
		}
	});

	TSet<int32> Served[ServiceKindCount];
	TMap<int32, double> Used;
	TArray<double> NodeDistance;
	for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
	{
		TMap<int32, double> Remaining;
		for (const FPlace& Provider : Providers[Kind])
		{
			Remaining.Add(Provider.Building, Data.Services.Types[Buildings.Get(Provider.Building).PublicType].Capacity);
		}
		TArray<FServiceOffer> Offers;
		if (IsUtility(static_cast<EServiceKind>(Kind)))
		{
			for (const FPlace& Provider : Providers[Kind])
			{
				if (Provider.Component == INDEX_NONE)
				{
					continue;
				}
				RoadDistances(Roads, Provider.Edge, Provider.Center, NodeSlots, NodeDistance);
				for (const FPlace& Consumer : Consumers)
				{
					if (Consumer.Component == Provider.Component)
					{
						Offers.Add({ DistanceTo(Roads, NodeDistance, Provider.Edge, Provider.Center, Consumer.Edge, Consumer.Center), Consumer.Building, Provider.Building });
					}
				}
			}
			Allocate(Offers, [&Need](int32 Consumer) { return Need.FindChecked(Consumer); }, Remaining, Served[Kind]);
			for (const FPlace& Consumer : Consumers)
			{
				Totals[Kind].Demand += Need.FindChecked(Consumer.Building);
			}
		}
		else
		{
			for (const FPlace& Provider : Providers[Kind])
			{
				const double Radius = Data.Services.Types[Buildings.Get(Provider.Building).PublicType].RadiusM;
				for (const FPlace& Consumer : Consumers)
				{
					const double Distance = FVector2D::Distance(Provider.Center, Consumer.Center);
					if (Distance <= Radius)
					{
						Offers.Add({ Distance, Consumer.Building, Provider.Building });
					}
				}
			}
			TSet<int32> InReach;
			for (const FServiceOffer& Offer : Offers)
			{
				InReach.Add(Offer.Consumer);
			}
			Totals[Kind].Demand = InReach.Num();
			Allocate(Offers, [](int32) { return 1.0; }, Remaining, Served[Kind]);
		}
		for (const FPlace& Provider : Providers[Kind])
		{
			const FPublicBuildingType& Type = Data.Services.Types[Buildings.Get(Provider.Building).PublicType];
			const double Left = Remaining.FindChecked(Provider.Building);
			Used.Add(Provider.Building, Type.Capacity - Left);
			Totals[Kind].Used += Type.Capacity - Left;
			if (Provider.Component != INDEX_NONE && IsUtility(static_cast<EServiceKind>(Kind)))
			{
				TArray<double>& Spare = Kind == static_cast<int32>(EServiceKind::Power) ? SparePower : SpareWater;
				Spare[Provider.Component] += Left;
			}
		}
		Totals[Kind].Served = Served[Kind].Num();
		Totals[Kind].Unserved = Consumers.Num() - Served[Kind].Num();
	}

	for (const FPlace& Consumer : Consumers)
	{
		uint8 Coverage = 0;
		for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
		{
			if (!IsUtility(static_cast<EServiceKind>(Kind)) && Served[Kind].Contains(Consumer.Building))
			{
				Coverage |= 1u << Kind;
			}
		}
		Buildings.SetServiceState(Consumer.Building,
			Served[static_cast<int32>(EServiceKind::Power)].Contains(Consumer.Building),
			Served[static_cast<int32>(EServiceKind::Water)].Contains(Consumer.Building),
			Coverage, 0.0);
	}
	for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
	{
		for (const FPlace& Provider : Providers[Kind])
		{
			Buildings.SetServiceState(Provider.Building, true, true, 0, Used.FindChecked(Provider.Building));
		}
	}
}

int32 FCityServices::DailyUpdate(FBuildingSet& Buildings, FZoneGrid& Zones, const FCityData& Data)
{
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
