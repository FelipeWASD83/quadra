#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySimulation.h"
#include "EconomyCommands.h"
#include "RoadCommands.h"
#include "TrafficCommands.h"
#include "ZoneCommands.h"

namespace
{
	/** Partida de teste com estradas por comando e acesso direto ao tráfego. */
	struct FTrafficCity
	{
		FCityData Data;
		TUniquePtr<FCitySimulation> Sim;

		void Start()
		{
			Sim = MakeUnique<FCitySimulation>();
			Sim->StartNew(Data);
			Sim->AddMoney(1000000000);
		}

		void Run(TUniquePtr<FCityCommand> Command)
		{
			Sim->Enqueue(MoveTemp(Command));
			Sim->ApplyPendingCommands();
		}

		void Road(const FVector2D& From, const FVector2D& To)
		{
			FRoadRequest Request;
			Request.From = From;
			Request.To = To;
			Run(MakeUnique<FCmdBuildRoad>(Request));
		}

		/** Grade de ruas a cada Spacing metros, de -Half a Half nos dois eixos. */
		void Grid(double Half, double Spacing)
		{
			for (double V = -Half; V <= Half + 0.1; V += Spacing)
			{
				Road(FVector2D(-Half, V), FVector2D(Half, V));
				Road(FVector2D(V, -Half), FVector2D(V, Half));
			}
		}

		FRoadEdgeId EdgeAt(const FVector2D& Point) const
		{
			return Sim->GetRoads().FindNearestEdge(Point, 2.0);
		}

		/** Posição (de A para B) do ponto mais perto no trecho. */
		double AlongAt(FRoadEdgeId Edge, const FVector2D& Point) const
		{
			double Along = 0.0;
			Sim->GetRoads().FindNearestEdge(Point, 2.0, &Along);
			return Along;
		}

		FTrafficSystem& Traffic() { return Sim->GetTrafficMutable(); }

		FTrafficRoute Route(const FVector2D& From, const FVector2D& To)
		{
			const FRoadEdgeId A = EdgeAt(From);
			const FRoadEdgeId B = EdgeAt(To);
			return Traffic().FindRoute(Sim->GetRoads(), Data, A, AlongAt(A, From), B, AlongAt(B, To));
		}

		int32 SpawnAt(const FVector2D& From, const FVector2D& To, ETripKind Kind = ETripKind::Test)
		{
			const FRoadEdgeId A = EdgeAt(From);
			const FRoadEdgeId B = EdgeAt(To);
			return Traffic().Spawn(Sim->GetRoads(), Data, A, AlongAt(A, From), B, AlongAt(B, To), Kind);
		}

		void Steps(int32 Count)
		{
			for (int32 i = 0; i < Count; ++i)
			{
				Sim->Step();
			}
		}

		bool RouteUses(const FTrafficRoute& Route, FRoadEdgeId Edge) const
		{
			return Route.Steps.ContainsByPredicate([Edge](const FDirectedEdge& Step) { return Step.Edge == Edge; });
		}
	};
}

BEGIN_DEFINE_SPEC(FQuadraPathfindingSpec, "Quadra.Sim.Pathfinding", QUADRA_TEST_FLAGS)
	FTrafficCity City;
END_DEFINE_SPEC(FQuadraPathfindingSpec)

void FQuadraPathfindingSpec::Define()
{
	BeforeEach([this]()
	{
		City.Data = QuadraTest::LoadFixture(*this);
		City.Start();
	});
	AfterEach([this]() { City.Sim.Reset(); });

	It(TEXT("o A* acha o caminho mais curto na grade"), [this]()
	{
		City.Grid(160, 160);
		const FTrafficRoute Route = City.Route(FVector2D(-80, -160), FVector2D(80, 160));
		TestTrue(TEXT("achou"), Route.bOk);
		// Numa grade só de ruas o menor tempo é o menor caminho: 160 m de lado e 320 m de subida.
		TestEqual(TEXT("comprimento de Manhattan"), Route.LengthM, 480.0, 0.5);
		const double Speed = City.Data.Roads.Types[0].SpeedKmh / 3.6;
		// M13: o tempo livre soma a espera típica de cada cruzamento de rua sem controle (0,8 s) no caminho.
		TestTrue(FString::Printf(TEXT("tempo de estrada livre (%.2f s) entre o de andar e o de andar mais as esperas"), Route.FreeSeconds),
			Route.FreeSeconds >= 480.0 / Speed - 0.05 && Route.FreeSeconds <= 480.0 / Speed + 6 * 0.8 + 0.05);
		TestEqual(TEXT("sem congestionamento, os dois tempos batem"), Route.Seconds, Route.FreeSeconds, 0.05);
	});

	It(TEXT("o mesmo trecho, para a frente, é rota de um passo só"), [this]()
	{
		City.Road(FVector2D(-160, 0), FVector2D(160, 0));
		const FTrafficRoute Route = City.Route(FVector2D(-100, 0), FVector2D(100, 0));
		TestTrue(TEXT("achou"), Route.bOk);
		TestEqual(TEXT("um trecho"), Route.Steps.Num(), 1);
		TestEqual(TEXT("200 m"), Route.LengthM, 200.0, 0.5);
	});

	It(TEXT("sem caminho, a rota falha e o veículo não sai"), [this]()
	{
		City.Road(FVector2D(-160, 0), FVector2D(-40, 0));
		City.Road(FVector2D(40, 0), FVector2D(160, 0));
		TestFalse(TEXT("rota entre ilhas"), City.Route(FVector2D(-100, 0), FVector2D(100, 0)).bOk);
		TestEqual(TEXT("veículo não sai"), City.SpawnAt(FVector2D(-100, 0), FVector2D(100, 0)), int32(INDEX_NONE));
		TestEqual(TEXT("conta como sem caminho"), City.Traffic().GetStats().NoRoute, int64(1));
	});

	It(TEXT("desvia da estrada congestionada"), [this]()
	{
		// Dois caminhos iguais entre as pontas: por cima (y = 80) e por baixo (y = -80).
		City.Road(FVector2D(-240, 0), FVector2D(-160, 0));
		City.Road(FVector2D(160, 0), FVector2D(240, 0));
		City.Road(FVector2D(-160, 0), FVector2D(-160, 80));
		City.Road(FVector2D(-160, 80), FVector2D(160, 80));
		City.Road(FVector2D(160, 80), FVector2D(160, 0));
		City.Road(FVector2D(-160, 0), FVector2D(-160, -80));
		City.Road(FVector2D(-160, -80), FVector2D(160, -80));
		City.Road(FVector2D(160, -80), FVector2D(160, 0));
		const FRoadEdgeId Top = City.EdgeAt(FVector2D(0, 80));
		const FRoadEdgeId Bottom = City.EdgeAt(FVector2D(0, -80));
		const FTrafficRoute Before = City.Route(FVector2D(-200, 0), FVector2D(200, 0));
		TestTrue(TEXT("achou"), Before.bOk);
		const bool bUsedTop = City.RouteUses(Before, Top);
		TestTrue(TEXT("usa um dos dois"), bUsedTop != City.RouteUses(Before, Bottom));

		// Enche o trecho escolhido, todos andando para leste.
		const double Y = bUsedTop ? 80.0 : -80.0;
		int32 Placed = 0;
		for (double X = -155.0; X < 150.0; X += 7.5)
		{
			Placed += City.SpawnAt(FVector2D(X, Y), FVector2D(158, Y)) != INDEX_NONE ? 1 : 0;
		}
		TestTrue(FString::Printf(TEXT("encheu o trecho (%d carros)"), Placed), Placed >= 35);
		City.Traffic().RefreshCongestion(City.Sim->GetRoads(), City.Data);
		const FTrafficRoute After = City.Route(FVector2D(-200, 0), FVector2D(200, 0));
		TestTrue(TEXT("achou de novo"), After.bOk);
		TestTrue(TEXT("trocou de caminho"), City.RouteUses(After, bUsedTop ? Bottom : Top) && !City.RouteUses(After, bUsedTop ? Top : Bottom));
		TestTrue(TEXT("o tempo com trânsito leva o congestionamento em conta"), Before.Seconds <= After.Seconds + 0.01);
	});

	It(TEXT("o cache zera quando a estrada muda"), [this]()
	{
		City.Grid(160, 160);
		const FTrafficRoute First = City.Route(FVector2D(-80, -160), FVector2D(80, 160));
		const int64 Misses = City.Traffic().GetStats().CacheMisses;
		const int64 Hits = City.Traffic().GetStats().CacheHits;
		City.Route(FVector2D(-80, -160), FVector2D(80, 160));
		TestTrue(TEXT("a segunda pergunta sai do cache"), City.Traffic().GetStats().CacheHits > Hits && City.Traffic().GetStats().CacheMisses == Misses);

		// Demole um trecho do meio da rota.
		const FDirectedEdge Middle = First.Steps[First.Steps.Num() / 2];
		City.Run(MakeUnique<FCmdDemolishRoad>(Middle.Edge));
		const FTrafficRoute After = City.Route(FVector2D(-80, -160), FVector2D(80, 160));
		TestTrue(TEXT("achou outra"), After.bOk);
		TestTrue(TEXT("buscou de novo"), City.Traffic().GetStats().CacheMisses > Misses);
		bool bAllAlive = true;
		for (const FDirectedEdge& Step : After.Steps)
		{
			bAllAlive &= City.Sim->GetRoads().IsAlive(Step.Edge);
		}
		TestTrue(TEXT("só trechos vivos"), bAllAlive);
	});
}

BEGIN_DEFINE_SPEC(FQuadraTrafficSpec, "Quadra.Sim.Traffic", QUADRA_TEST_FLAGS)
	FTrafficCity City;

	void ExpectClean(const TCHAR* When)
	{
		const TArray<FString> Problems = City.Traffic().Validate(City.Sim->GetRoads(), City.Data);
		TestTrue(FString::Printf(TEXT("tráfego são %s (%s)"), When, *FString::Join(Problems, TEXT(" | "))), Problems.Num() == 0);
	}
END_DEFINE_SPEC(FQuadraTrafficSpec)

void FQuadraTrafficSpec::Define()
{
	BeforeEach([this]()
	{
		City.Data = QuadraTest::LoadFixture(*this);
	});
	AfterEach([this]() { City.Sim.Reset(); });

	It(TEXT("dois veículos não se atravessam na mesma faixa"), [this]()
	{
		City.Start();
		City.Road(FVector2D(-320, 0), FVector2D(320, 0));
		int32 Placed = 0;
		for (double X = -310.0; X < 0.0; X += 9.0)
		{
			Placed += City.SpawnAt(FVector2D(X, 0), FVector2D(300, 0)) != INDEX_NONE ? 1 : 0;
		}
		TestTrue(FString::Printf(TEXT("fila montada (%d)"), Placed), Placed > 25);
		for (int32 Round = 0; Round < 40; ++Round)
		{
			City.Steps(50);
			const TArray<FString> Problems = City.Traffic().Validate(City.Sim->GetRoads(), City.Data);
			if (Problems.Num() > 0)
			{
				AddError(FString::Printf(TEXT("passo %d: %s"), Round * 50, *FString::Join(Problems, TEXT(" | "))));
				return;
			}
		}
		TestEqual(TEXT("todos chegaram"), City.Traffic().GetStats().Arrived, int64(Placed));
	});

	It(TEXT("o cruzamento não deixa passar mais que a vazão"), [this]()
	{
		City.Start();
		City.Road(FVector2D(-160, 0), FVector2D(160, 0));
		City.Road(FVector2D(0, -160), FVector2D(0, 160));
		for (double D = 8.0; D < 150.0; D += 8.0)
		{
			City.SpawnAt(FVector2D(-D, 0), FVector2D(150, 0));
			City.SpawnAt(FVector2D(D, 0), FVector2D(-150, 0));
			City.SpawnAt(FVector2D(0, -D), FVector2D(0, 150));
			City.SpawnAt(FVector2D(0, D), FVector2D(0, -150));
		}
		const FRoadNodeId Center = City.Sim->GetRoads().FindNearestNode(FVector2D::ZeroVector, 1.0);
		TestTrue(TEXT("tem cruzamento"), Center.IsSet());
		const int32 StepsRun = 400;
		City.Steps(StepsRun);
		const double Seconds = StepsRun * City.Data.General.StepSeconds;
		const int64 Passes = City.Traffic().GetPassesAt(Center.Index);
		const double Limit = City.Data.Traffic.NodeThroughputPerS * Seconds + 1.0;
		TestTrue(FString::Printf(TEXT("passaram %lld em %.1f s, limite %.1f"), Passes, Seconds, Limit), Passes > 0 && Passes <= Limit);
		ExpectClean(TEXT("com o cruzamento cheio"));
	});

	It(TEXT("nada trava para sempre numa quadra cheia"), [this]()
	{
		City.Start();
		// Quarteirão de 48 m: cada carro quer dar meia volta nele; cheio, vira impasse.
		City.Road(FVector2D(0, 0), FVector2D(48, 0));
		City.Road(FVector2D(48, 0), FVector2D(48, 48));
		City.Road(FVector2D(48, 48), FVector2D(0, 48));
		City.Road(FVector2D(0, 48), FVector2D(0, 0));
		const FVector2D Sides[4][2] = { { FVector2D(0, 0), FVector2D(1, 0) }, { FVector2D(48, 0), FVector2D(0, 1) }, { FVector2D(48, 48), FVector2D(-1, 0) }, { FVector2D(0, 48), FVector2D(0, -1) } };
		int32 Placed = 0;
		for (int32 Side = 0; Side < 4; ++Side)
		{
			const FVector2D Across = Sides[(Side + 2) % 4][0] + Sides[(Side + 2) % 4][1] * 24.0;
			for (double D = 1.0; D < 47.0; D += 7.0)
			{
				Placed += City.SpawnAt(Sides[Side][0] + Sides[Side][1] * D, Across) != INDEX_NONE ? 1 : 0;
			}
		}
		TestTrue(FString::Printf(TEXT("quadra cheia (%d carros)"), Placed), Placed >= 20);
		const double Limit = City.Data.Traffic.MaxWaitS * 8.0;
		const int32 MaxSteps = FMath::CeilToInt32(Limit / City.Data.General.StepSeconds);
		int32 Ran = 0;
		while (City.Traffic().Num() > 0 && Ran < MaxSteps)
		{
			City.Steps(20);
			Ran += 20;
		}
		const FTrafficStats& Stats = City.Traffic().GetStats();
		TestEqual(FString::Printf(TEXT("esvaziou em %.0f s (chegaram %lld, desistiram %lld)"), Ran * City.Data.General.StepSeconds, Stats.Arrived, Stats.GaveUp),
			City.Traffic().Num(), 0);
		ExpectClean(TEXT("depois do impasse"));
	});

	It(TEXT("a rota se refaz quando a estrada some"), [this]()
	{
		City.Start();
		City.Grid(160, 160);
		const int32 Slot = City.SpawnAt(FVector2D(-150, -160), FVector2D(150, 160));
		TestTrue(TEXT("saiu"), Slot != INDEX_NONE);
		const FTrafficRoute Planned = City.Route(FVector2D(-150, -160), FVector2D(150, 160));
		// Corta um trecho da rota que não é o do carro.
		const FDirectedEdge Cut = Planned.Steps[Planned.Steps.Num() - 2];
		City.Run(MakeUnique<FCmdDemolishRoad>(Cut.Edge));
		City.Steps(1);
		TestTrue(TEXT("continua na rua"), City.Traffic().IsAlive(Slot));
		TestTrue(TEXT("refez a rota"), City.Traffic().GetStats().Rerouted > 0);
		ExpectClean(TEXT("depois da obra"));
		City.Steps(4000);
		TestEqual(TEXT("chegou pelo outro caminho"), City.Traffic().GetStats().Arrived, int64(1));
	});

	It(TEXT("carro em trecho demolido sai da rua"), [this]()
	{
		City.Start();
		City.Road(FVector2D(-160, 0), FVector2D(160, 0));
		TestTrue(TEXT("saiu"), City.SpawnAt(FVector2D(-100, 0), FVector2D(100, 0)) != INDEX_NONE);
		City.Run(MakeUnique<FCmdDemolishRoad>(City.EdgeAt(FVector2D(0, 0))));
		City.Steps(1);
		TestEqual(TEXT("ninguém na rua"), City.Traffic().Num(), 0);
		TestEqual(TEXT("contado como tirado pela obra"), City.Traffic().GetStats().Removed, int64(1));
	});

	It(TEXT("é determinístico com 1.000 veículos"), [this]()
	{
		auto Play = [this]()
		{
			City.Start();
			City.Grid(320, 80);
			City.Run(MakeUnique<FCmdSpawnVehicles>(1000));
			// Ponto sorteado em cima de outro carro não sai; completa os mil em rodadas.
			for (int32 Round = 0; Round < 200 && City.Traffic().Num() < 1000; ++Round)
			{
				City.Traffic().SpawnRandom(1000 - City.Traffic().Num(), City.Sim->GetRoads(), City.Data);
			}
			const int32 Spawned = City.Traffic().Num();
			City.Steps(1200);
			return TTuple<uint32, int32, int64>(City.Sim->ComputeStateHash(), Spawned, City.Traffic().GetStats().Arrived);
		};
		const TTuple<uint32, int32, int64> A = Play();
		ExpectClean(TEXT("depois de 1.200 passos"));
		const TTuple<uint32, int32, int64> B = Play();
		TestEqual(TEXT("mil na rua"), A.Get<1>(), 1000);
		TestTrue(FString::Printf(TEXT("houve chegadas (%lld)"), A.Get<2>()), A.Get<2>() > 0);
		TestEqual(TEXT("mesmo estado"), A.Get<0>(), B.Get<0>());
	});

	It(TEXT("o passo com 2.000 veículos cabe na meta de 2 ms"), [this]()
	{
		City.Start();
		City.Grid(400, 80);
		for (int32 Round = 0; Round < 200 && City.Traffic().Num() < 2000; ++Round)
		{
			City.Traffic().SpawnRandom(2000 - City.Traffic().Num(), City.Sim->GetRoads(), City.Data);
		}
		TestEqual(TEXT("dois mil na rua"), City.Traffic().Num(), 2000);
		TArray<double> Times;
		for (int32 i = 0; i < 400; ++i)
		{
			City.Sim->Step();
			Times.Add(City.Traffic().GetStats().LastStepMs);
		}
		Times.Sort();
		const double Median = Times[Times.Num() / 2];
		const double Worst = Times[FMath::Min(Times.Num() - 1, Times.Num() * 99 / 100)];
		AddInfo(FString::Printf(TEXT("passo do tráfego com %d veículos: mediana %.3f ms, pior 1%% %.3f ms"), City.Traffic().Num(), Median, Worst));
		// Folga de duas vezes: o teste roda com outros programas abertos; a meta de verdade (2 ms) vai no relatório.
		TestTrue(FString::Printf(TEXT("mediana %.3f ms"), Median), Median < 4.0);
		ExpectClean(TEXT("com dois mil"));
	});

	It(TEXT("a população gera viagens de trabalho"), [this]()
	{
		City.Data.Economy.BuildingsPerDayAtFullDemand = 0.0;
		City.Start();
		City.Road(FVector2D(-160, 0), FVector2D(160, 0));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(0, 6), FVector2D(0, -6));
		City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, 0.1), FVector2D(170, 50)), 0));
		City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, -50), FVector2D(170, -0.1)), 1));
		City.Run(MakeUnique<FCmdGrowBuildings>(100, INDEX_NONE));
		City.Run(MakeUnique<FCmdAddResidents>(100000));
		City.Steps(2000);
		const FTrafficStats& Stats = City.Traffic().GetStats();
		TestTrue(FString::Printf(TEXT("saíram viagens (%lld) e chegaram (%lld)"), Stats.Spawned, Stats.Arrived), Stats.Spawned > 0 && Stats.Arrived > 0);
		TestTrue(TEXT("rua livre, quase todos a tempo"), Stats.CommuteEfficiency > 0.9);
		ExpectClean(TEXT("com a população andando"));
	});

	It(TEXT("de madrugada saem menos viagens que no rush"), [this]()
	{
		auto Trips = [this](double PerHour)
		{
			City.Sim.Reset();
			City.Data = QuadraTest::LoadFixture(*this);
			City.Data.Economy.BuildingsPerDayAtFullDemand = 0.0;
			for (double& Hour : City.Data.Traffic.HourlyTrips)
			{
				Hour = PerHour;
			}
			City.Start();
			City.Road(FVector2D(-160, 0), FVector2D(160, 0));
			QuadraTest::PlaceUtilities(*City.Sim, FVector2D(0, 6), FVector2D(0, -6));
			City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, 0.1), FVector2D(170, 50)), 0));
			City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, -50), FVector2D(170, -0.1)), 1));
			City.Run(MakeUnique<FCmdGrowBuildings>(100, INDEX_NONE));
			City.Run(MakeUnique<FCmdAddResidents>(100000));
			City.Steps(4000);
			return City.Traffic().GetStats().Spawned;
		};
		const int64 Night = Trips(0.1);
		const int64 Rush = Trips(2.0);
		TestTrue(FString::Printf(TEXT("madrugada %lld viagens, rush %lld"), Night, Rush), Rush >= 10 && Night * 4 < Rush);
	});

	It(TEXT("trânsito ruim tira receita dos empregos e do comércio"), [this]()
	{
		City.Data.Economy.BuildingsPerDayAtFullDemand = 0.0;
		City.Start();
		City.Road(FVector2D(-160, 0), FVector2D(160, 0));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(0, 6), FVector2D(0, -6));
		City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, 0.1), FVector2D(170, 50)), 0));
		City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, -50), FVector2D(170, -0.1)), 1));
		City.Run(MakeUnique<FCmdGrowBuildings>(100, INDEX_NONE));
		City.Run(MakeUnique<FCmdAddResidents>(100000));
		const FCitySimulation& Sim = *City.Sim;
		const TArray<int32>& Taxes = Sim.GetEconomy().GetTaxes();
		const FCityStats& Stats = Sim.GetEconomy().GetStats();
		const FMonthReport Free = FEconomy::ComputeMonth(Stats, Sim.GetRoads(), Sim.GetBuildings(), City.Data, Taxes, 1.0, 1.0);
		const FMonthReport Jammed = FEconomy::ComputeMonth(Stats, Sim.GetRoads(), Sim.GetBuildings(), City.Data, Taxes, 0.5, 0.5);
		TestEqual(TEXT("sem trânsito, nada perdido"), Free.TrafficLoss, int64(0));
		// Comércio perde pelos trabalhadores e pelos clientes: 1 - 0,5 x 0,5.
		TestEqual(TEXT("receita do comércio a um quarto"), static_cast<double>(Jammed.TaxIncome[1]), Free.TaxIncome[1] * 0.25, 1.0);
		TestEqual(TEXT("moradia não depende do trânsito"), Jammed.TaxIncome[0], Free.TaxIncome[0]);
		TestEqual(TEXT("o perdido é a diferença"), static_cast<double>(Jammed.TrafficLoss), static_cast<double>(Free.Income() - Jammed.Income()), 2.0);
	});

	It(TEXT("os dados do trafego.json são conferidos"), [this]()
	{
		FTrafficConfig Out;
		TArray<FString> Errors;
		TestFalse(TEXT("comprimento negativo recusa"), FCityData::ParseTraffic(TEXT("{\"veiculo\":{\"comprimento_m\":-1,\"distancia_minima_m\":2,\"aceleracao_ms2\":2}}"), Out, Errors));
		TestTrue(TEXT("aponta o campo"), QuadraTest::AnyErrorContains(Errors, TEXT("comprimento_m")));
		Errors.Reset();
		TestFalse(TEXT("por_hora com 23 horas recusa"), FCityData::ParseTraffic(TEXT("{\"por_hora\":[1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1]}"), Out, Errors));
		TestTrue(TEXT("aponta o por_hora"), QuadraTest::AnyErrorContains(Errors, TEXT("por_hora")));
	});
}

#endif
