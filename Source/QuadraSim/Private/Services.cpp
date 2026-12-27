#include "Services.h"
#include "BuildingSet.h"
#include "ZoneGrid.h"
#include "QuadraSimLog.h"
#include "RoadReach.h"
#include "Condo.h"
#include "Economy.h"
#include "Algo/Sort.h"
#include "Async/ParallelFor.h"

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

	/** Na primeira passada cada prédio só disputa as usinas mais perto dele. */
	constexpr int32 NearestProviders = 4;

	/**
	 * Do mais perto para o mais longe: cada um fica com o primeiro que ainda tem
	 * capacidade para ele. Consumer e Provider são posições nas listas do cálculo.
	 */
	void Allocate(TArray<FServiceOffer>& Offers, const TArray<double>& Need, TArray<double>& Remaining, TArray<bool>& Served)
	{
		auto Take = [&](const FServiceOffer& Offer)
		{
			if (!Served[Offer.Consumer] && Remaining[Offer.Provider] >= Need[Offer.Consumer])
			{
				Remaining[Offer.Provider] -= Need[Offer.Consumer];
				Served[Offer.Consumer] = true;
			}
		};
		// A big city has a hundred thousand offers: each piece is sorted on its own thread and the pieces are read together,
		// always the smallest first. No two offers are equal, so the order is the same as sorting everything at once.
		constexpr int32 PieceCount = 8;
		if (Offers.Num() < PieceCount * 1024)
		{
			Offers.Sort();
			for (const FServiceOffer& Offer : Offers)
			{
				Take(Offer);
			}
			return;
		}
		int32 Next[PieceCount];
		int32 End[PieceCount];
		for (int32 i = 0; i < PieceCount; ++i)
		{
			Next[i] = static_cast<int32>(static_cast<int64>(Offers.Num()) * i / PieceCount);
			End[i] = static_cast<int32>(static_cast<int64>(Offers.Num()) * (i + 1) / PieceCount);
		}
		ParallelFor(PieceCount, [&](int32 i) { Algo::Sort(MakeArrayView(Offers.GetData() + Next[i], End[i] - Next[i])); });
		while (true)
		{
			int32 Best = INDEX_NONE;
			for (int32 i = 0; i < PieceCount; ++i)
			{
				// Who is already served, or finds the provider without room (it never grows back), only leaves the line.
				while (Next[i] < End[i] && (Served[Offers[Next[i]].Consumer] || Remaining[Offers[Next[i]].Provider] < Need[Offers[Next[i]].Consumer]))
				{
					++Next[i];
				}
				if (Next[i] < End[i] && (Best == INDEX_NONE || Offers[Next[i]] < Offers[Next[Best]]))
				{
					Best = i;
				}
			}
			if (Best == INDEX_NONE)
			{
				return;
			}
			Take(Offers[Next[Best]++]);
		}
	}

	/**
	 * Grade de busca (ciclo 2): a distância pela rede nunca é menor que a reta (o caminho é uma sequência de
	 * trechos retos entre os dois centros), então quem está fora do círculo do alcance nem entra na conta. Mesma
	 * resposta de antes, sem medir a cidade inteira para cada prédio de serviço.
	 */
	struct FPointGrid
	{
		static constexpr double CellM = 128.0;
		FVector2D Min = FVector2D::ZeroVector;
		int32 Width = 0;
		int32 Height = 0;
		TArray<TArray<int32>> Bins;
		const TArray<FVector2D>* Points = nullptr;

		void Build(const TArray<FVector2D>& InPoints)
		{
			Points = &InPoints;
			if (InPoints.Num() == 0)
			{
				Width = Height = 0;
				Bins.Reset();
				return;
			}
			FVector2D Max = InPoints[0];
			Min = InPoints[0];
			for (const FVector2D& P : InPoints)
			{
				Min = FVector2D(FMath::Min(Min.X, P.X), FMath::Min(Min.Y, P.Y));
				Max = FVector2D(FMath::Max(Max.X, P.X), FMath::Max(Max.Y, P.Y));
			}
			Width = FMath::FloorToInt32((Max.X - Min.X) / CellM) + 1;
			Height = FMath::FloorToInt32((Max.Y - Min.Y) / CellM) + 1;
			Bins.SetNum(Width * Height);
			for (int32 i = 0; i < InPoints.Num(); ++i)
			{
				Bins[BinOf(InPoints[i])].Add(i);
			}
		}

		int32 BinOf(const FVector2D& P) const
		{
			const int32 X = FMath::Clamp(FMath::FloorToInt32((P.X - Min.X) / CellM), 0, Width - 1);
			const int32 Y = FMath::Clamp(FMath::FloorToInt32((P.Y - Min.Y) / CellM), 0, Height - 1);
			return Y * Width + X;
		}

		/** Visita, em ordem crescente de índice, os pontos a até Radius (mais 1 m de folga para arredondamento). */
		template <typename TFunc>
		void ForEachWithin(const FVector2D& Center, double Radius, TArray<int32>& Scratch, TFunc&& Visit) const
		{
			Scratch.Reset();
			if (Width == 0)
			{
				return;
			}
			const double R = Radius + 1.0;
			const int32 X0 = FMath::Clamp(FMath::FloorToInt32((Center.X - R - Min.X) / CellM), 0, Width - 1);
			const int32 X1 = FMath::Clamp(FMath::FloorToInt32((Center.X + R - Min.X) / CellM), 0, Width - 1);
			const int32 Y0 = FMath::Clamp(FMath::FloorToInt32((Center.Y - R - Min.Y) / CellM), 0, Height - 1);
			const int32 Y1 = FMath::Clamp(FMath::FloorToInt32((Center.Y + R - Min.Y) / CellM), 0, Height - 1);
			const double RSq = R * R;
			for (int32 Y = Y0; Y <= Y1; ++Y)
			{
				for (int32 X = X0; X <= X1; ++X)
				{
					for (const int32 i : Bins[Y * Width + X])
					{
						if (FVector2D::DistSquared((*Points)[i], Center) <= RSq)
						{
							Scratch.Add(i);
						}
					}
				}
			}
			Scratch.Sort();
			for (const int32 i : Scratch)
			{
				Visit(i);
			}
		}
	};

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

double FCityServices::ShareOf(EServiceKind Kind) const
{
	return FundingFrom ? FundingFrom->FundingShare(Kind) : 1.0;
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
	LotStrength.Reset();
	BaseLotCoverage.Reset();
	BaseLotStrength.Reset();
	bLotCacheValid = false;
	Reach.Reset();
	DistanceCache.Reset();
	DistanceNetwork = 0;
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

bool FCityServices::HasRoomAt(const FZoneCell& Front, double Amount) const
{
	const int32 Component = ComponentOf(Front.Edge);
	return Component != INDEX_NONE && SparePower[Component] >= Amount && SpareWater[Component] >= Amount;
}

void FCityServices::Consume(const FZoneCell& Front, double Amount)
{
	const int32 Component = ComponentOf(Front.Edge);
	if (Component != INDEX_NONE)
	{
		SparePower[Component] -= Amount;
		SpareWater[Component] -= Amount;
	}
}

void FCityServices::ConsumeComponent(int32 Component, double Amount)
{
	if (SparePower.IsValidIndex(Component))
	{
		SparePower[Component] -= Amount;
		SpareWater[Component] -= Amount;
	}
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
	double Mark = FPlatformTime::Seconds();
	auto Lap = [&Mark, this](int32 Part)
	{
		const double Now = FPlatformTime::Seconds();
		UpdateMs[Part] = (Now - Mark) * 1000.0;
		Mark = Now;
	};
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
			// Verba (ciclo 5): capacidade com ela, alcance de 75% a 125%.
			const double Share = ShareOf(Type.Service);
			Place.Capacity = Type.Capacity * Share;
			Place.RadiusM = Type.RadiusM * FEconomyExtras::ReachShare(Share);
			if (Type.BoostCapacity > 0.0)
			{
				Place.Capacity = Type.BoostCapacity * Share;
				Place.RadiusM = Type.BoostRadiusM * FEconomyExtras::ReachShare(Share);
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
			Totals[static_cast<int32>(Type.Service)].Capacity += Place.Capacity;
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
			RoadReach::NodeDistances(Roads, Booster.Edge, Booster.Center, NodeSlots, BoostDistance, Booster.RadiusM);
			for (FPlace& Provider : Providers[Kind])
			{
				if (Provider.Component == Booster.Component
					&& RoadReach::DistanceTo(Roads, BoostDistance, Booster.Edge, Booster.Center, Provider.Edge, Provider.Center) <= Booster.RadiusM)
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
	TArray<FVector2D> ConsumerCenter;
	ConsumerCenter.Reserve(Consumers.Num());
	for (const FPlace& Consumer : Consumers)
	{
		ConsumerCenter.Add(Consumer.Center);
	}
	FPointGrid ConsumerGrid;
	ConsumerGrid.Build(ConsumerCenter);
	// Assinatura do que decide a cobertura das células: a rede (versão do grafo), as células (índice, trecho e
	// centro), os prédios que atendem por alcance (onde, de que tipo, alcance) e a queda do valor.
	uint32 Signature = HashCombineFast(GetTypeHash(Roads.GetVersion()), GetTypeHash(Data.LandValue.FullReachShare));
	for (int32 L = 0; L < LotIndex.Num(); ++L)
	{
		Signature = HashCombineFast(Signature, HashCombineFast(GetTypeHash(LotIndex[L]), HashCombineFast(GetTypeHash(LotEdge[L]), GetTypeHash(LotCenter[L]))));
	}
	for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
	{
		if (!IsReachService(static_cast<EServiceKind>(Kind)))
		{
			continue;
		}
		for (const FPlace& Provider : Providers[Kind])
		{
			Signature = HashCombineFast(Signature, HashCombineFast(GetTypeHash(Provider.Building), HashCombineFast(GetTypeHash(Provider.Edge),
				HashCombineFast(GetTypeHash(Provider.Center), HashCombineFast(GetTypeHash(Provider.RadiusM), GetTypeHash(Kind))))));
		}
	}
	const bool bReuseLots = bLotCacheValid && Signature == LotSignature && BaseLotCoverage.Num() == LotSlots;
	FPointGrid LotGrid;
	if (!bReuseLots)
	{
		LotGrid.Build(LotCenter);
	}
	LotCoverage.Init(0, LotSlots);
	// Queda do valor com a distância (11.2): cheio até FullReach do alcance, depois uma curva suave até zero na borda.
	const double FullReach = Data.LandValue.FullReachShare;
	const bool bFalloff = FullReach < 1.0;
	if (bFalloff)
	{
		LotStrength.Init(0, LotSlots * ServiceKindCount);
	}
	else
	{
		LotStrength.Reset();
	}
	auto Strength = [FullReach](double Distance, double Radius) -> uint8
	{
		const double T = FMath::Clamp((Distance / FMath::Max(Radius, 1.0) - FullReach) / FMath::Max(1.0 - FullReach, 1e-6), 0.0, 1.0);
		return static_cast<uint8>(FMath::RoundToInt32(255.0 * (1.0 - T * T * (3.0 - 2.0 * T))));
	};
	Reach.Reset();

	// Access of each place, once, instead of reading the graph again for every provider.
	auto AccessesOf = [&Roads](int32 Count, auto&& EdgeOf, auto&& CenterOf, auto&& ComponentAt)
	{
		TArray<RoadReach::FAccess> Out;
		Out.SetNum(Count);
		for (int32 i = 0; i < Count; ++i)
		{
			if (ComponentAt(i) != INDEX_NONE)
			{
				Out[i] = RoadReach::AccessOf(Roads, EdgeOf(i), CenterOf(i));
			}
		}
		return Out;
	};
	const TArray<RoadReach::FAccess> ConsumerAccess = AccessesOf(ConsumerCount, [&](int32 i) { return Consumers[i].Edge; },
		[&](int32 i) { return Consumers[i].Center; }, [&](int32 i) { return Consumers[i].Component; });
	const TArray<RoadReach::FAccess> LotAccess = AccessesOf(bReuseLots ? 0 : LotIndex.Num(), [&](int32 i) { return LotEdge[i]; },
		[&](int32 i) { return LotCenter[i]; }, [&](int32 i) { return LotComponent[i]; });
	Lap(0);

	// Distances from each provider to the nodes: only the new ones, or all of them when the network changed.
	const uint64 Network = RoadReach::NetworkHash(Roads);
	if (Network != DistanceNetwork)
	{
		DistanceCache.Reset();
		DistanceNetwork = Network;
	}
	TArray<const FNodeDistances*> Distances[ServiceKindCount];
	{
		TMap<int32, TSharedPtr<const FNodeDistances>> Kept;
		TArray<TSharedPtr<FNodeDistances>> Missing;
		for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
		{
			const bool bUtility = IsUtility(static_cast<EServiceKind>(Kind));
			Distances[Kind].Init(nullptr, Providers[Kind].Num());
			if (!bUtility && !IsReachService(static_cast<EServiceKind>(Kind)))
			{
				continue;
			}
			for (int32 P = 0; P < Providers[Kind].Num(); ++P)
			{
				const FPlace& Provider = Providers[Kind][P];
				if (Provider.Component == INDEX_NONE)
				{
					continue;
				}
				const double MaxDistance = bUtility ? TNumericLimits<double>::Max() : Provider.RadiusM;
				const TSharedPtr<const FNodeDistances>* Old = DistanceCache.Find(Provider.Building);
				if (Old && (*Old)->Edge == Provider.Edge && (*Old)->Center == Provider.Center && (*Old)->MaxDistance == MaxDistance && (*Old)->Distance.Num() == NodeSlots)
				{
					Distances[Kind][P] = Old->Get();
					Kept.Add(Provider.Building, *Old);
					continue;
				}
				TSharedPtr<FNodeDistances> New = MakeShared<FNodeDistances>();
				New->Edge = Provider.Edge;
				New->Center = Provider.Center;
				New->MaxDistance = MaxDistance;
				Distances[Kind][P] = New.Get();
				Kept.Add(Provider.Building, New);
				Missing.Add(New);
			}
		}
		ParallelFor(Missing.Num(), [&](int32 i)
		{
			FNodeDistances& One = *Missing[i];
			RoadReach::NodeDistances(Roads, One.Edge, One.Center, NodeSlots, One.Distance, One.MaxDistance);
		});
		DistanceCache = MoveTemp(Kept);
	}
	Lap(1);

	// Each service only reads what is shared and writes to its own record, so they all run at once and the answer does
	// not depend on the order of the threads. What touches the city is applied afterwards, in the usual order.
	struct FKindResult
	{
		TArray<bool> Served;
		TArray<double> Remaining;
		TArray<int32> Reached;
		TArray<uint8> LotHit;
		TArray<uint8> LotStrong;
		double Demand = 0.0;
		double Ms = 0.0;
	};
	FKindResult Results[ServiceKindCount];
	ParallelFor(ServiceKindCount, [&](int32 Kind)
	{
		const double KindStart = FPlatformTime::Seconds();
		FKindResult& Out = Results[Kind];
		const TArray<FPlace>& Kinds = Providers[Kind];
		Out.Served.Init(false, ConsumerCount);
		for (const FPlace& Provider : Kinds)
		{
			Out.Remaining.Add(Provider.Capacity);
		}
		TArray<FServiceOffer> Offers;
		if (IsUtility(static_cast<EServiceKind>(Kind)))
		{
			// Distância pela estrada de cada usina a cada prédio da mesma rede; cada prédio
			// guarda as mais perto.
			TArray<FNearest> Nearest;
			Nearest.SetNum(ConsumerCount);
			constexpr int32 Batch = 512;
			ParallelFor(FMath::DivideAndRoundUp(ConsumerCount, Batch), [&](int32 Slice)
			{
				for (int32 P = 0; P < Kinds.Num(); ++P)
				{
					for (int32 C = Slice * Batch; C < FMath::Min(ConsumerCount, (Slice + 1) * Batch); ++C)
					{
						if (Kinds[P].Component != INDEX_NONE && Consumers[C].Component == Kinds[P].Component)
						{
							Nearest[C].Offer(RoadReach::DistanceTo(Distances[Kind][P]->Distance, Kinds[P].Edge, Kinds[P].Center, ConsumerAccess[C]), P);
						}
					}
				}
			});
			for (int32 C = 0; C < ConsumerCount; ++C)
			{
				for (int32 i = 0; i < Nearest[C].Count; ++i)
				{
					Offers.Add({ Nearest[C].Distance[i], C, Nearest[C].Provider[i] });
				}
				Out.Demand += Need[C];
			}
			Allocate(Offers, Need, Out.Remaining, Out.Served);

			// Segunda passada: quem ficou sem e ainda cabe em alguma usina mais longe da mesma rede, só para as usinas com
			// sobra e quem ficou sem.
			Offers.Reset();
			TArray<int32> Waiting;
			double SmallestNeed = TNumericLimits<double>::Max();
			for (int32 C = 0; C < ConsumerCount; ++C)
			{
				if (!Out.Served[C] && Consumers[C].Component != INDEX_NONE)
				{
					Waiting.Add(C);
					SmallestNeed = FMath::Min(SmallestNeed, Need[C]);
				}
			}
			for (int32 P = 0; P < Kinds.Num() && Waiting.Num() > 0; ++P)
			{
				if (Kinds[P].Component == INDEX_NONE || Out.Remaining[P] < SmallestNeed)
				{
					continue;
				}
				for (const int32 C : Waiting)
				{
					if (Consumers[C].Component == Kinds[P].Component && Out.Remaining[P] >= Need[C])
					{
						Offers.Add({ RoadReach::DistanceTo(Distances[Kind][P]->Distance, Kinds[P].Edge, Kinds[P].Center, ConsumerAccess[C]), C, P });
					}
				}
			}
			if (Offers.Num() > 0)
			{
				Allocate(Offers, Need, Out.Remaining, Out.Served);
			}
		}
		else if (IsReachService(static_cast<EServiceKind>(Kind)))
		{
			// Alcance andando pela rede (M15): rio sem ponte corta o atendimento.
			TArray<bool> InReach;
			InReach.Init(false, ConsumerCount);
			Out.Reached.Init(0, Kinds.Num());
			if (!bReuseLots)
			{
				Out.LotHit.Init(0, LotIndex.Num());
				Out.LotStrong.Init(0, bFalloff ? LotIndex.Num() : 0);
			}
			TArray<int32> Scratch;
			for (int32 P = 0; P < Kinds.Num(); ++P)
			{
				if (Kinds[P].Component == INDEX_NONE)
				{
					continue;
				}
				const TArray<double>& NodeDistance = Distances[Kind][P]->Distance;
				ConsumerGrid.ForEachWithin(Kinds[P].Center, Kinds[P].RadiusM, Scratch, [&](int32 C)
				{
					if (Consumers[C].Component != Kinds[P].Component)
					{
						return;
					}
					const double D = RoadReach::DistanceTo(NodeDistance, Kinds[P].Edge, Kinds[P].Center, ConsumerAccess[C]);
					if (D <= Kinds[P].RadiusM)
					{
						Offers.Add({ D, C, P });
						InReach[C] = true;
						++Out.Reached[P];
					}
				});
				// Rede, células e prédios públicos iguais aos do último cálculo: a cobertura das células é a mesma.
				if (bReuseLots)
				{
					continue;
				}
				LotGrid.ForEachWithin(Kinds[P].Center, Kinds[P].RadiusM, Scratch, [&](int32 L)
				{
					// Sem a queda, basta um serviço chegar; com ela, vale o mais perto, então só pula quem já está cheio.
					if (LotComponent[L] != Kinds[P].Component || (Out.LotHit[L] && (!bFalloff || Out.LotStrong[L] == 255)))
					{
						return;
					}
					const double D = RoadReach::DistanceTo(NodeDistance, Kinds[P].Edge, Kinds[P].Center, LotAccess[L]);
					if (D <= Kinds[P].RadiusM)
					{
						Out.LotHit[L] = 1;
						if (bFalloff)
						{
							Out.LotStrong[L] = FMath::Max(Out.LotStrong[L], Strength(D, Kinds[P].RadiusM));
						}
					}
				});
			}
			for (const bool bIn : InReach)
			{
				Out.Demand += bIn ? 1.0 : 0.0;
			}
			Allocate(Offers, One, Out.Remaining, Out.Served);
		}
		Out.Ms = (FPlatformTime::Seconds() - KindStart) * 1000.0;
	}, EParallelForFlags::Unbalanced);

	double UtilityMs = 0.0;
	double ReachMs = 0.0;
	for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
	{
		const TArray<FPlace>& Kinds = Providers[Kind];
		const FKindResult& Result = Results[Kind];
		double& SlowestMs = IsUtility(static_cast<EServiceKind>(Kind)) ? UtilityMs : ReachMs;
		SlowestMs = FMath::Max(SlowestMs, Result.Ms);
		Totals[Kind].Demand += Result.Demand;
		for (int32 P = 0; P < Result.Reached.Num(); ++P)
		{
			if (Kinds[P].Component != INDEX_NONE)
			{
				Reach.Add(Kinds[P].Building, TPair<int32, int32>(Result.Reached[P], 0));
			}
		}
		for (int32 L = 0; L < Result.LotHit.Num(); ++L)
		{
			if (Result.LotHit[L])
			{
				LotCoverage[LotIndex[L]] |= static_cast<uint16>(1u << Kind);
				if (bFalloff)
				{
					LotStrength[LotIndex[L] * ServiceKindCount + Kind] = Result.LotStrong[L];
				}
			}
		}
		for (int32 P = 0; P < Kinds.Num(); ++P)
		{
			const double Used = Kinds[P].Capacity - Result.Remaining[P];
			Totals[Kind].Used += Used;
			Buildings.SetServiceState(Kinds[P].Building, true, true, 0, Used);
			if (TPair<int32, int32>* Pair = Reach.Find(Kinds[P].Building))
			{
				Pair->Value = FMath::RoundToInt32(Used);
			}
			if (Kinds[P].Component != INDEX_NONE && (Kind == static_cast<int32>(EServiceKind::Power) || Kind == static_cast<int32>(EServiceKind::Water)))
			{
				TArray<double>& Spare = Kind == static_cast<int32>(EServiceKind::Power) ? SparePower : SpareWater;
				Spare[Kinds[P].Component] += Result.Remaining[P];
			}
		}
		int32 ServedCount = 0;
		for (const bool bServed : Result.Served)
		{
			ServedCount += bServed ? 1 : 0;
		}
		Totals[Kind].Served = ServedCount;
		Totals[Kind].Unserved = ConsumerCount - ServedCount;
	}

	if (bReuseLots)
	{
		LotCoverage = BaseLotCoverage;
		LotStrength = BaseLotStrength;
	}
	else
	{
		BaseLotCoverage = LotCoverage;
		BaseLotStrength = LotStrength;
		LotSignature = Signature;
		bLotCacheValid = true;
	}
	Lap(2);
	UpdateMs[4] = UtilityMs;
	UpdateMs[5] = ReachMs;
	// Lotes de condomínio pago contam como cobertos de polícia e lixo também no mapa e no valor (M18).
	if (Condos && Condos->Count() > 0)
	{
		for (int32 L = 0; L < LotIndex.Num(); ++L)
		{
			const int32 Condo = Condos->Find(LotCenter[L]);
			if (Condo != INDEX_NONE && Condos->IsFunded(Condo, Data))
			{
				LotCoverage[LotIndex[L]] |= static_cast<uint16>((1u << static_cast<int32>(EServiceKind::Police)) | (1u << static_cast<int32>(EServiceKind::Garbage)));
				if (bFalloff)
				{
					LotStrength[LotIndex[L] * ServiceKindCount + static_cast<int32>(EServiceKind::Police)] = 255;
					LotStrength[LotIndex[L] * ServiceKindCount + static_cast<int32>(EServiceKind::Garbage)] = 255;
				}
			}
		}
	}
	// Sem nenhuma estação de esgoto na cidade (save antigo, dados de teste), ninguém é cobrado por isso.
	const bool bAnySewage = Providers[static_cast<int32>(EServiceKind::Sewage)].Num() > 0 || Data.Services.SewagePollutionPerConsumption > 0.0;
	for (int32 C = 0; C < ConsumerCount; ++C)
	{
		uint16 Coverage = 0;
		for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
		{
			if (IsReachService(static_cast<EServiceKind>(Kind)) && Results[Kind].Served[C])
			{
				Coverage |= static_cast<uint16>(1u << Kind);
			}
		}
		// Condomínio pago (M18): a segurança e a coleta são dele, sem prédio público da cidade.
		const int32 Condo = Condos ? Condos->Find(Consumers[C].Center) : INDEX_NONE;
		if (Condo != INDEX_NONE && Condos->IsFunded(Condo, Data))
		{
			Coverage |= static_cast<uint16>((1u << static_cast<int32>(EServiceKind::Police)) | (1u << static_cast<int32>(EServiceKind::Garbage)));
		}
		Buildings.SetServiceState(Consumers[C].Building, Results[static_cast<int32>(EServiceKind::Power)].Served[C], Results[static_cast<int32>(EServiceKind::Water)].Served[C], Coverage, 0.0);
		Buildings.SetSewage(Consumers[C].Building, Results[static_cast<int32>(EServiceKind::Sewage)].Served[C] || !bAnySewage);
	}
	Lap(3);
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
			const double Taken = FMath::Min(Left, Type.RecyclePerDay * ShareOf(EServiceKind::Garbage));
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
