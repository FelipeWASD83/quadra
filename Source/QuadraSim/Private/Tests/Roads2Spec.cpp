#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySave.h"
#include "CitySimulation.h"
#include "District.h"
#include "RoadCommands.h"
#include "RoadJunction.h"
#include "ZoneCommands.h"
#include "ServiceCommands.h"
#include "EconomyCommands.h"
#include "BuildingSet.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
	/** Partida de teste do M13: estradas por comando, trânsito e pedestres na mão. */
	struct FRoads2City
	{
		FCityData Data;
		TUniquePtr<FCitySimulation> Sim;

		void Start()
		{
			Sim = MakeUnique<FCitySimulation>();
			Sim->StartNew(Data);
			Sim->AddMoney(1000000000);
		}

		int32 Type(const TCHAR* Id) const { return Data.Roads.FindType(Id); }

		void Run(TUniquePtr<FCityCommand> Command)
		{
			Sim->Enqueue(MoveTemp(Command));
			Sim->ApplyPendingCommands();
		}

		void Road(const FVector2D& From, const FVector2D& To, const TCHAR* TypeId = TEXT("rua"))
		{
			FRoadRequest Request;
			Request.From = From;
			Request.To = To;
			Request.Type = Type(TypeId);
			Run(MakeUnique<FCmdBuildRoad>(Request));
		}

		FRoadPlan Plan(const FVector2D& From, const FVector2D& To, const TCHAR* TypeId)
		{
			FRoadRequest Request;
			Request.From = From;
			Request.To = To;
			Request.Type = Type(TypeId);
			return FRoadPlanner::Plan(Sim->GetRoads(), Data, Request, &Sim->GetTerrain(), &Sim->GetPlots());
		}

		FRoadEdgeId EdgeAt(const FVector2D& Point) const { return Sim->GetRoads().FindNearestEdge(Point, 2.0); }
		FRoadNodeId NodeAt(const FVector2D& Point) const { return Sim->GetRoads().FindNearestNode(Point, 8.0); }

		double AlongAt(const FVector2D& Point) const
		{
			double Along = 0.0;
			Sim->GetRoads().FindNearestEdge(Point, 2.0, &Along);
			return Along;
		}

		FTrafficSystem& Traffic() { return Sim->GetTrafficMutable(); }

		FTrafficRoute Route(const FVector2D& From, const FVector2D& To, EVehicleClass Class = EVehicleClass::Car)
		{
			return Traffic().FindRoute(Sim->GetRoads(), Data, EdgeAt(From), AlongAt(From), EdgeAt(To), AlongAt(To), INDEX_NONE, Class);
		}

		int32 Spawn(const FVector2D& From, const FVector2D& To)
		{
			return Traffic().Spawn(Sim->GetRoads(), Data, EdgeAt(From), AlongAt(From), EdgeAt(To), AlongAt(To), ETripKind::Test);
		}

		/** Só o trânsito anda (os bloqueios de pedestre ficam como o teste pôs). */
		void TrafficSteps(int32 Count)
		{
			for (int32 i = 0; i < Count; ++i)
			{
				Traffic().Step(Data.General.StepSeconds, Sim->GetRoads(), Sim->GetBuildings(), Sim->GetZones(), Data, 0, 0);
			}
		}

		void Steps(int32 Count)
		{
			for (int32 i = 0; i < Count; ++i)
			{
				Sim->Step();
			}
		}

		int32 ZonedCells() const
		{
			int32 Count = 0;
			Sim->GetZones().ForEachCell([&Count](int32, const FZoneCell& Cell) { Count += Cell.Zone != INDEX_NONE ? 1 : 0; });
			return Count;
		}
	};
}

BEGIN_DEFINE_SPEC(FQuadraRoads2Spec, "Quadra.Sim.Estradas2", QUADRA_TEST_FLAGS)
	FRoads2City City;
END_DEFINE_SPEC(FQuadraRoads2Spec)

void FQuadraRoads2Spec::Define()
{
	BeforeEach([this]()
	{
		City.Data = QuadraTest::LoadFixture(*this);
		City.Start();
	});
	AfterEach([this]() { City.Sim.Reset(); });

	It(TEXT("mão única: a rota não anda contra, e inverter o sentido inverte a rota"), [this]()
	{
		City.Road(FVector2D(-100, 0), FVector2D(100, 0), TEXT("rua_mao_unica"));
		TestTrue(TEXT("a favor"), City.Route(FVector2D(-50, 0), FVector2D(50, 0)).bOk);
		TestFalse(TEXT("contra"), City.Route(FVector2D(50, 0), FVector2D(-50, 0)).bOk);
		City.Run(MakeUnique<FCmdFlipOneway>(City.EdgeAt(FVector2D(0, 0))));
		TestTrue(TEXT("depois de inverter, o outro lado vai"), City.Route(FVector2D(50, 0), FVector2D(-50, 0)).bOk);
		TestFalse(TEXT("e o de antes não"), City.Route(FVector2D(-50, 0), FVector2D(50, 0)).bOk);
	});

	It(TEXT("conversão proibida: sem retorno no cruzamento, só na ponta sem saída"), [this]()
	{
		City.Road(FVector2D(-200, 0), FVector2D(200, 0));
		City.Road(FVector2D(0, 0), FVector2D(0, 120));
		// Indo para leste na metade oeste, com o destino atrás: não pode dar meia-volta no nó do meio.
		const FTrafficRoute Route = City.Traffic().FindRoute(City.Sim->GetRoads(), City.Data, City.EdgeAt(FVector2D(-50, 0)), City.AlongAt(FVector2D(-50, 0)),
			City.EdgeAt(FVector2D(-150, 0)), City.AlongAt(FVector2D(-150, 0)), 0);
		const FRoadEdgeId Branch = City.EdgeAt(FVector2D(0, 60));
		TestTrue(TEXT("achou rota"), Route.bOk);
		TestTrue(TEXT("volta pela ponta sem saída do ramo norte"), Route.Steps.ContainsByPredicate([Branch](const FDirectedEdge& S) { return S.Edge == Branch; }));
		for (int32 i = 1; i < Route.Steps.Num(); ++i)
		{
			const bool bTurnBack = Route.Steps[i].Edge == Route.Steps[i - 1].Edge && Route.Steps[i].Dir != Route.Steps[i - 1].Dir;
			if (bTurnBack)
			{
				const FRoadEdge& E = City.Sim->GetRoads().GetEdge(Route.Steps[i].Edge);
				const FRoadNodeId At = Route.Steps[i - 1].Dir == 0 ? E.B : E.A;
				TestEqual(TEXT("meia-volta só em ponta sem saída"), City.Sim->GetRoads().GetNode(At).Edges.Num(), 1);
			}
		}
	});

	It(TEXT("inverter não vale em via de mão dupla"), [this]()
	{
		City.Road(FVector2D(-100, 0), FVector2D(100, 0));
		TestFalse(TEXT("recusado"), City.Sim->Preview(FCmdFlipOneway(City.EdgeAt(FVector2D(0, 0)))).bOk);
	});

	It(TEXT("rodovia só se liga por rampa no meio, e a ponta dela vira rua"), [this]()
	{
		City.Road(FVector2D(-200, 0), FVector2D(200, 0), TEXT("expressa"));
		const FRoadPlan Street = City.Plan(FVector2D(0, -120), FVector2D(0, 0), TEXT("rua"));
		TestFalse(TEXT("rua no meio da rodovia é recusada"), Street.bOk);
		TestTrue(FString::Printf(TEXT("o motivo fala da rampa (%s)"), *Street.Reason.ToString()), Street.Reason.ToString().Contains(TEXT("rampa")));
		TestTrue(TEXT("rampa no meio passa"), City.Plan(FVector2D(0, -120), FVector2D(0, 0), TEXT("rampa")).bOk);
		TestTrue(TEXT("rua na ponta da rodovia passa"), City.Plan(FVector2D(200, -120), FVector2D(200, 0), TEXT("rua")).bOk);
		TestFalse(TEXT("rodovia cruzando rua no mesmo nível é recusada"), City.Plan(FVector2D(-100, -200), FVector2D(-100, 200), TEXT("rua")).bOk);
	});

	It(TEXT("calçadão: carro não entra, veículo de serviço entra"), [this]()
	{
		City.Road(FVector2D(0, 0), FVector2D(200, 0), TEXT("calcadao"));
		TestFalse(TEXT("carro"), City.Route(FVector2D(40, 0), FVector2D(160, 0)).bOk);
		TestTrue(TEXT("ambulância"), City.Route(FVector2D(40, 0), FVector2D(160, 0), EVehicleClass::Service).bOk);
	});

	It(TEXT("controle automático pelo tipo das vias"), [this]()
	{
		City.Road(FVector2D(-200, 0), FVector2D(200, 0));
		City.Road(FVector2D(0, -200), FVector2D(0, 200));
		TestEqual(TEXT("rua com rua: sem controle"), static_cast<int32>(FTrafficSystem::EffectiveControl(City.Sim->GetRoads(), City.Data, City.NodeAt(FVector2D(0, 0)))), static_cast<int32>(ENodeControl::None));
		City.Road(FVector2D(-200, 300), FVector2D(200, 300), TEXT("avenida"));
		City.Road(FVector2D(100, 200), FVector2D(100, 400));
		FString Nodes;
		City.Sim->GetRoads().ForEachNode([&Nodes](FRoadNodeId, const FRoadNode& N) { Nodes += FString::Printf(TEXT("(%.1f,%.1f;%d) "), N.Position.X, N.Position.Y, N.Edges.Num()); });
		if (!City.NodeAt(FVector2D(100, 300)).IsSet())
		{
			AddError(FString::Printf(TEXT("sem nó em (100,300): %s"), *Nodes));
			return;
		}
		TestEqual(TEXT("rua chegando na avenida: pare"), static_cast<int32>(FTrafficSystem::EffectiveControl(City.Sim->GetRoads(), City.Data, City.NodeAt(FVector2D(100, 300)))), static_cast<int32>(ENodeControl::Stop));
		City.Road(FVector2D(-100, 200), FVector2D(-100, 400), TEXT("avenida"));
		TestEqual(TEXT("avenida com avenida: sinal"), static_cast<int32>(FTrafficSystem::EffectiveControl(City.Sim->GetRoads(), City.Data, City.NodeAt(FVector2D(-100, 300)))), static_cast<int32>(ENodeControl::Signal));
	});

	It(TEXT("rotatória posta depois de zonear tira as células de cima do anel, e tirar devolve"), [this]()
	{
		City.Road(FVector2D(-200, 0), FVector2D(200, 0), TEXT("avenida"));
		City.Road(FVector2D(0, -200), FVector2D(0, 200), TEXT("avenida"));
		City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-200, -200), FVector2D(200, 200)), 0));
		City.Steps(1);
		const FRoadNodeId Center = City.NodeAt(FVector2D(0, 0));
		auto Near = [this](double Radius)
		{
			int32 Count = 0;
			City.Sim->GetZones().ForEachCell([&Count, Radius](int32, const FZoneCell& Cell) { Count += Cell.Center.Size() < Radius ? 1 : 0; });
			return Count;
		};
		const int32 Before = City.Sim->GetZones().NumCells();
		TestTrue(TEXT("tem célula perto do cruzamento antes"), Near(30.0) > 0);
		City.Run(MakeUnique<FCmdSetNodeControl>(Center, ENodeControl::RoundaboutL));
		City.Steps(1);
		const double Outer = RoadJunction::RoundaboutOuterM(City.Sim->GetRoads(), City.Data.Roads, Center);
		TestTrue(FString::Printf(TEXT("anel maior que a ilha (%.1f m)"), Outer), Outer > City.Data.Roads.Rules.RoundaboutIslandM[2]);
		int32 Inside = 0;
		City.Sim->GetZones().ForEachCell([&Inside, Outer](int32, const FZoneCell& Cell) { Inside += Cell.Center.Size() < Outer - 1.0 ? 1 : 0; });
		TestEqual(TEXT("nenhuma célula dentro do anel"), Inside, 0);
		TestTrue(TEXT("perdeu células"), City.Sim->GetZones().NumCells() < Before);
		TestEqual(TEXT("grade sã"), City.Sim->GetZones().Validate(City.Sim->GetRoads(), City.Data).Num(), 0);
		City.Run(MakeUnique<FCmdSetNodeControl>(Center, ENodeControl::Auto));
		City.Steps(1);
		TestEqual(TEXT("tirar a rotatória devolve as células"), City.Sim->GetZones().NumCells(), Before);
	});

	It(TEXT("com os dados de verdade, todo braço da rotatória começa dentro do anel"), [this]()
	{
		TArray<FString> Errors;
		FCityData Real;
		if (!FCityData::LoadFromDirectory(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")), Real, Errors))
		{
			AddError(FString::Join(Errors, TEXT(" | ")));
			return;
		}
		for (const TCHAR* Type : { TEXT("rua"), TEXT("avenida"), TEXT("avenida_larga") })
		{
			FRoadGraph Graph;
			const FRoadNodeId C = Graph.AddNode(FVector2D(0, 0));
			const int32 Wide = Real.Roads.FindType(TEXT("avenida_larga"));
			const int32 Cross = Real.Roads.FindType(Type);
			for (const FVector2D Dir : { FVector2D(1, 0), FVector2D(-1, 0) })
			{
				Graph.AddEdge(C, Graph.AddNode(Dir * 160.0), Wide);
			}
			for (const FVector2D Dir : { FVector2D(0, 1), FVector2D(0, -1) })
			{
				Graph.AddEdge(C, Graph.AddNode(Dir * 140.0), Cross);
			}
			for (const ENodeControl Control : { ENodeControl::RoundaboutS, ENodeControl::RoundaboutM, ENodeControl::RoundaboutL })
			{
				Graph.SetControl(C, Control);
				const double Trim = RoadJunction::TrimAt(Graph, Real.Roads, C);
				const double Disc = RoadJunction::RoundaboutOuterM(Graph, Real.Roads, C);
				for (const FRoadEdgeId Edge : Graph.GetNode(C).Edges)
				{
					const double Half = Real.Roads.Types[Graph.GetEdge(Edge).Type].WidthM * 0.5;
					const double Corner = FMath::Sqrt(Trim * Trim + Half * Half);
					TestTrue(FString::Printf(TEXT("%s, %s: canto do braço a %.1f m, anel de %.1f m"), Type, NodeControlId(Control), Corner, Disc), Corner <= Disc + 0.01);
				}
			}
		}
	});

	It(TEXT("prédio de serviço manda viatura para as casas que atende"), [this]()
	{
		City.Data.Economy.BuildingsPerDayAtFullDemand = 0.0;
		City.Data.Traffic.ServiceTripsPerS = 0.5;
		City.Start();
		City.Road(FVector2D(-160, 0), FVector2D(160, 0));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(0, 6), FVector2D(0, -6));
		City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, 0.1), FVector2D(170, 50)), 0));
		City.Run(MakeUnique<FCmdGrowBuildings>(100, INDEX_NONE));
		City.Run(MakeUnique<FCmdAddResidents>(100000));
		City.Run(MakeUnique<FCmdPlacePublicBuilding>(FVector2D(80, -6), City.Data.Services.FindType(TEXT("delegacia"))));
		int32 Public = 0;
		City.Sim->GetBuildings().ForEach([&Public](int32, const FBuilding& B) { Public += B.IsPublic() ? 1 : 0; });
		TestEqual(TEXT("delegacia e as duas utilidades"), Public, 3);
		int32 MostService = 0;
		for (int32 i = 0; i < 400; ++i)
		{
			City.Steps(1);
			int32 Service = 0;
			for (int32 Slot = 0; Slot < City.Traffic().GetSlotCount(); ++Slot)
			{
				Service += City.Traffic().IsAlive(Slot) && City.Traffic().GetView(Slot).Class == EVehicleClass::Service ? 1 : 0;
			}
			MostService = FMath::Max(MostService, Service);
		}
		const FTrafficStats& Stats = City.Traffic().GetStats();
		TestTrue(FString::Printf(TEXT("viatura na rua (no máximo %d; saíram %lld, sem rota %lld)"), MostService, Stats.Spawned, Stats.NoRoute), MostService > 0);
	});

	It(TEXT("sinal: os dois sentidos abrem alternados e nunca juntos"), [this]()
	{
		City.Road(FVector2D(-200, 0), FVector2D(200, 0), TEXT("avenida"));
		City.Road(FVector2D(0, -200), FVector2D(0, 200), TEXT("avenida"));
		const FRoadNodeId Node = City.NodeAt(FVector2D(0, 0));
		const FRoadEdgeId East = City.EdgeAt(FVector2D(100, 0));
		const FRoadEdgeId North = City.EdgeAt(FVector2D(0, 100));
		int32 EastGreen = 0, NorthGreen = 0, Both = 0;
		for (int32 i = 0; i < 2400; ++i)
		{
			City.TrafficSteps(1);
			const bool bE = City.Traffic().IsArmGreen(City.Sim->GetRoads(), City.Data, Node, East);
			const bool bN = City.Traffic().IsArmGreen(City.Sim->GetRoads(), City.Data, Node, North);
			EastGreen += bE ? 1 : 0;
			NorthGreen += bN ? 1 : 0;
			Both += bE && bN ? 1 : 0;
		}
		TestTrue(FString::Printf(TEXT("cada um abre (%d, %d)"), EastGreen, NorthGreen), EastGreen > 200 && NorthGreen > 200);
		TestEqual(TEXT("nunca os dois"), Both, 0);
	});

	It(TEXT("tempo do sinal: fixar ciclo e divisão vale, fora da faixa é recusado, zero volta ao automático"), [this]()
	{
		City.Road(FVector2D(-200, 0), FVector2D(200, 0), TEXT("avenida"));
		City.Road(FVector2D(0, -200), FVector2D(0, 200), TEXT("avenida"));
		const FRoadNodeId Node = City.NodeAt(FVector2D(0, 0));
		double AutoCycle = 0.0, AutoGreen = 0.0;
		City.Traffic().GetSignalTiming(City.Sim->GetRoads(), City.Data, Node, AutoCycle, AutoGreen);
		TestFalse(TEXT("ciclo curto demais"), City.Sim->Preview(FCmdSetSignalTiming(Node, 5.f, 0.5f)).bOk);
		TestFalse(TEXT("divisão fora"), City.Sim->Preview(FCmdSetSignalTiming(Node, 60.f, 0.9f)).bOk);
		City.Run(MakeUnique<FCmdSetSignalTiming>(Node, 90.f, 0.7f));
		double Cycle = 0.0, Green = 0.0;
		City.Traffic().GetSignalTiming(City.Sim->GetRoads(), City.Data, Node, Cycle, Green);
		TestEqual(TEXT("ciclo fixo"), Cycle, 90.0, 0.01);
		TestTrue(FString::Printf(TEXT("primeira fase com mais verde (%.1f s)"), Green), Green > Cycle * 0.5);
		City.Run(MakeUnique<FCmdSetSignalTiming>(Node, 0.f, 0.f));
		City.Traffic().GetSignalTiming(City.Sim->GetRoads(), City.Data, Node, Cycle, Green);
		TestEqual(TEXT("voltou ao automático"), Cycle, AutoCycle, 0.01);
		City.Road(FVector2D(-200, 300), FVector2D(200, 300));
		City.Road(FVector2D(0, 200), FVector2D(0, 400));
		TestFalse(TEXT("cruzamento sem sinal recusa"), City.Sim->Preview(FCmdSetSignalTiming(City.NodeAt(FVector2D(0, 300)), 60.f, 0.5f)).bOk);
	});

	It(TEXT("regra da direita: entre ruas iguais, quem tem o outro à direita espera"), [this]()
	{
		City.Road(FVector2D(-200, 0), FVector2D(200, 0));
		City.Road(FVector2D(0, -200), FVector2D(0, 200));
		// A vem do oeste para o leste; B vem do sul (Y negativo) para o norte. Pela direita de B (a direita de +Y é -X) vem A: B espera.
		const int32 A = City.Spawn(FVector2D(-40, 0), FVector2D(150, 0));
		const int32 B = City.Spawn(FVector2D(0, -40), FVector2D(0, 150));
		TestTrue(TEXT("os dois saíram"), A != INDEX_NONE && B != INDEX_NONE);
		const FRoadEdgeId StartA = City.Traffic().GetEdgeOf(A).Edge;
		const FRoadEdgeId StartB = City.Traffic().GetEdgeOf(B).Edge;
		int32 First = INDEX_NONE;
		for (int32 i = 0; i < 1000 && First == INDEX_NONE; ++i)
		{
			City.TrafficSteps(1);
			const bool bAPassed = !(City.Traffic().GetEdgeOf(A).Edge == StartA);
			const bool bBPassed = !(City.Traffic().GetEdgeOf(B).Edge == StartB);
			First = bAPassed && !bBPassed ? A : (bBPassed && !bAPassed ? B : (bAPassed ? -2 : INDEX_NONE));
		}
		TestEqual(TEXT("A passa primeiro"), First, A);
	});

	It(TEXT("ninguém fica preso numa grade com sinais, pare e rotatória"), [this]()
	{
		for (double V = -240; V <= 240.1; V += 120)
		{
			City.Road(FVector2D(-240, V), FVector2D(240, V), FMath::IsNearlyZero(V) ? TEXT("avenida") : TEXT("rua"));
			City.Road(FVector2D(V, -240), FVector2D(V, 240), FMath::IsNearlyZero(V) ? TEXT("avenida") : TEXT("rua"));
		}
		City.Run(MakeUnique<FCmdSetNodeControl>(City.NodeAt(FVector2D(120, 120)), ENodeControl::RoundaboutM));
		City.Run(MakeUnique<FCmdSetNodeControl>(City.NodeAt(FVector2D(-120, -120)), ENodeControl::Yield));
		City.Traffic().SpawnRandom(300, City.Sim->GetRoads(), City.Data);
		City.TrafficSteps(4000);
		const TArray<FString> Problems = City.Traffic().Validate(City.Sim->GetRoads(), City.Data);
		TestEqual(FString::Printf(TEXT("faixas sãs (%s)"), *FString::Join(Problems, TEXT(" | "))), Problems.Num(), 0);
		const FTrafficStats& S = City.Traffic().GetStats();
		TestTrue(FString::Printf(TEXT("chegaram %lld, desistiram %lld de %lld"), S.Arrived, S.GaveUp, S.Spawned), S.Arrived > S.Spawned / 2 && S.GaveUp < S.Spawned / 10);
	});

	It(TEXT("o carro espera o pedestre no braço do cruzamento"), [this]()
	{
		City.Road(FVector2D(-200, 0), FVector2D(200, 0));
		City.Road(FVector2D(0, -200), FVector2D(0, 200));
		const FRoadEdgeId East = City.EdgeAt(FVector2D(100, 0));
		const FRoadNodeId Node = City.NodeAt(FVector2D(0, 0));
		const bool bEastAtA = City.Sim->GetRoads().GetEdge(East).A == Node;
		const int32 Car = City.Spawn(FVector2D(-30, 0), FVector2D(150, 0));
		const FRoadEdgeId Start = City.Traffic().GetEdgeOf(Car).Edge;
		for (int32 i = 0; i < 400; ++i)
		{
			City.Traffic().SetCrossingBlocks({ FTrafficSystem::ArmKey(East.Index, bEastAtA) }, {});
			City.TrafficSteps(1);
		}
		TestTrue(TEXT("com gente atravessando, não passa"), City.Traffic().GetEdgeOf(Car).Edge == Start);
		City.Traffic().SetCrossingBlocks({}, {});
		City.TrafficSteps(200);
		TestFalse(TEXT("sem ninguém, passa"), City.Traffic().GetEdgeOf(Car).Edge == Start);
	});

	It(TEXT("pedestre: avenida sem faixa não se atravessa; com faixa, sim"), [this]()
	{
		City.Road(FVector2D(-200, 0), FVector2D(200, 0), TEXT("avenida"));
		City.Road(FVector2D(0, -200), FVector2D(0, 200));
		const FRoadEdgeId South = City.EdgeAt(FVector2D(0, -100));
		const FRoadEdgeId North = City.EdgeAt(FVector2D(0, 100));
		const FRoadGraph& Roads = City.Sim->GetRoads();
		const TArray<FWalkLeg> Before = City.Sim->GetPedestrians().FindWalk(Roads, City.Data, &City.Traffic(), South, City.AlongAt(FVector2D(0, -100)), North, City.AlongAt(FVector2D(0, 100)));
		TestEqual(TEXT("sem faixa, não tem caminho"), Before.Num(), 0);
		for (const double X : { -100.0, 100.0 })
		{
			const FRoadEdgeId Arm = City.EdgeAt(FVector2D(X, 0));
			const double End = City.Sim->GetRoads().GetEdge(Arm).A == City.NodeAt(FVector2D(0, 0)) ? 1.0 : City.Sim->GetRoads().GetEdge(Arm).Length - 1.0;
			City.Run(MakeUnique<FCmdToggleCrossing>(Arm, End));
		}
		const TArray<FWalkLeg> After = City.Sim->GetPedestrians().FindWalk(City.Sim->GetRoads(), City.Data, &City.Traffic(), City.EdgeAt(FVector2D(0, -100)), City.AlongAt(FVector2D(0, -100)),
			City.EdgeAt(FVector2D(0, 100)), City.AlongAt(FVector2D(0, 100)));
		TestTrue(TEXT("com faixa, atravessa"), After.ContainsByPredicate([](const FWalkLeg& Leg) { return Leg.Cross == FWalkLeg::ECross::Arm; }));
	});

	It(TEXT("pedestre anda, atravessa e chega; enquanto atravessa, bloqueia o braço"), [this]()
	{
		City.Road(FVector2D(-200, 0), FVector2D(200, 0));
		City.Road(FVector2D(0, -200), FVector2D(0, 200));
		FPedestrianSystem& Walkers = City.Sim->GetPedestriansMutable();
		const int32 Agent = Walkers.Spawn(City.Sim->GetRoads(), City.Data, &City.Traffic(), City.EdgeAt(FVector2D(-60, 0)), City.AlongAt(FVector2D(-60, 0)),
			City.EdgeAt(FVector2D(60, 0)), City.AlongAt(FVector2D(60, 0)));
		TestTrue(TEXT("saiu"), Agent != INDEX_NONE);
		bool bBlocked = false;
		for (int32 i = 0; i < 4000 && Walkers.GetStats().Arrived == 0; ++i)
		{
			City.Steps(1);
			bBlocked |= Walkers.GetBlockedArms().Num() > 0;
		}
		TestTrue(TEXT("atravessou bloqueando"), bBlocked);
		TestEqual(TEXT("chegou"), Walkers.GetStats().Arrived, int64(1));
	});

	It(TEXT("custo generalizado: pedágio caro desvia, barato não"), [this]()
	{
		City.Road(FVector2D(-60, 0), FVector2D(0, 0));
		City.Road(FVector2D(0, 0), FVector2D(200, 0));
		City.Road(FVector2D(200, 0), FVector2D(260, 0));
		City.Road(FVector2D(0, 0), FVector2D(0, 120));
		City.Road(FVector2D(0, 120), FVector2D(200, 120));
		City.Road(FVector2D(200, 120), FVector2D(200, 0));
		const FRoadEdgeId Direct = City.EdgeAt(FVector2D(100, 0));
		auto UsesDirect = [&]() { return City.Route(FVector2D(-30, 0), FVector2D(230, 0)).Steps.ContainsByPredicate([&](const FDirectedEdge& S) { return S.Edge == Direct; }); };
		TestTrue(TEXT("sem pedágio, vai reto"), UsesDirect());
		City.Traffic().SetEdgeToll(Direct.Index, 0.01);
		TestTrue(TEXT("pedágio barato: vai reto"), UsesDirect());
		City.Traffic().SetEdgeToll(Direct.Index, 1000.0);
		TestFalse(TEXT("pedágio caro: dá a volta"), UsesDirect());
	});

	It(TEXT("bairro em grade: constrói, cobra, zoneia e o desfazer devolve tudo"), [this]()
	{
		const int64 Before = City.Sim->GetMoney();
		FDistrictRequest Request;
		Request.HalfSize = FVector2D(120, 120);
		Request.BlockM = 80;
		Request.MainType = City.Type(TEXT("avenida"));
		Request.LocalType = City.Type(TEXT("rua"));
		Request.bZone = true;
		const FDistrictPlan Preview = FDistrictGenerator::Plan(*City.Sim, Request);
		TestTrue(FString::Printf(TEXT("prévia com pedaços e custo (%d, %lld)"), Preview.Accepted, Preview.Cost), Preview.Accepted > 8 && Preview.Cost > 0);
		City.Run(MakeUnique<FCmdBuildDistrict>(Request));
		City.Sim->ApplyPendingCommands();
		TestTrue(TEXT("tem ruas"), City.Sim->GetRoads().NumEdges() > 8);
		TestTrue(TEXT("pagou"), City.Sim->GetMoney() < Before);
		TestTrue(TEXT("zoneou"), City.ZonedCells() > 0);
		TestTrue(TEXT("grafo são"), City.Sim->GetRoads().Validate(City.Data.Roads.Rules.MinLengthM).Num() == 0);
		City.Run(MakeUnique<FCmdUndoDistrict>());
		TestEqual(TEXT("sem ruas"), City.Sim->GetRoads().NumEdges(), 0);
		TestEqual(TEXT("dinheiro de volta"), City.Sim->GetMoney(), Before);
	});

	It(TEXT("os moldes radial, orgânico, quarteirões longos e sem saída também constroem"), [this]()
	{
		for (int32 Layout = 1; Layout < DistrictLayoutCount; ++Layout)
		{
			City.Start();
			FDistrictRequest Request;
			Request.Layout = static_cast<EDistrictLayout>(Layout);
			Request.HalfSize = FVector2D(160, 120);
			Request.BlockM = 80;
			Request.MainType = City.Type(TEXT("rua"));
			Request.LocalType = City.Type(TEXT("rua"));
			City.Run(MakeUnique<FCmdBuildDistrict>(Request));
			const TArray<FString> Problems = City.Sim->GetRoads().Validate(City.Data.Roads.Rules.MinLengthM);
			TestTrue(FString::Printf(TEXT("%s: %d trechos, grafo são (%s)"), DistrictLayoutId(Request.Layout), City.Sim->GetRoads().NumEdges(), *FString::Join(Problems, TEXT(" | "))),
				City.Sim->GetRoads().NumEdges() >= 4 && Problems.Num() == 0);
		}
	});

	It(TEXT("save guarda sentido, controle, faixas e pedestres, e segue igual"), [this]()
	{
		City.Road(FVector2D(-200, 0), FVector2D(200, 0), TEXT("avenida"));
		City.Road(FVector2D(0, -200), FVector2D(0, 200), TEXT("rua_mao_unica"));
		City.Run(MakeUnique<FCmdSetNodeControl>(City.NodeAt(FVector2D(0, 0)), ENodeControl::Signal));
		City.Run(MakeUnique<FCmdToggleCrossing>(City.EdgeAt(FVector2D(100, 0)), 80.0));
		City.Traffic().SpawnRandom(40, City.Sim->GetRoads(), City.Data);
		City.Sim->GetPedestriansMutable().SpawnRandom(20, City.Sim->GetRoads(), City.Data, &City.Traffic());
		City.Steps(200);
		TArray<uint8> Bytes;
		QuadraSave::Write(*City.Sim, TEXT("6.0.0"), Bytes);
		FCitySimulation Fresh;
		Fresh.StartNew(City.Data);
		FText Error;
		TestTrue(FString::Printf(TEXT("leu (%s)"), *Error.ToString()), QuadraSave::Read(Fresh, Bytes, Error));
		TestEqual(TEXT("mesmo estado"), QuadraSave::HashState(Fresh), QuadraSave::HashState(*City.Sim));
		TestEqual(TEXT("controle voltou"), static_cast<int32>(Fresh.GetRoads().GetNode(Fresh.GetRoads().FindNearestNode(FVector2D(0, 0), 2.0)).Control), static_cast<int32>(ENodeControl::Signal));
		for (int32 i = 0; i < 300; ++i)
		{
			City.Sim->Step();
			Fresh.Step();
		}
		TestEqual(TEXT("300 passos depois, o mesmo estado"), Fresh.ComputeStateHash(), City.Sim->ComputeStateHash());
	});

	It(TEXT("save de antes do M13 (sem as seções de estrada e pedestres) abre com sentido duplo e controle automático"), [this]()
	{
		City.Road(FVector2D(-200, 0), FVector2D(200, 0), TEXT("avenida"));
		City.Road(FVector2D(0, -200), FVector2D(0, 200), TEXT("rua_mao_unica"));
		City.Run(MakeUnique<FCmdSetNodeControl>(City.NodeAt(FVector2D(0, 0)), ENodeControl::RoundaboutS));
		City.Run(MakeUnique<FCmdToggleCrossing>(City.EdgeAt(FVector2D(100, 0)), 80.0));
		City.Sim->GetPedestriansMutable().SpawnRandom(20, City.Sim->GetRoads(), City.Data, &City.Traffic());
		City.Steps(50);
		TArray<uint8> Bytes;
		QuadraSave::Write(*City.Sim, TEXT("6.0.0"), Bytes);

		// Regrava sem as seções que o M13 criou, como um save da 5.2.0 seria.
		TArray<uint8> Old;
		{
			FMemoryReader In(Bytes);
			FMemoryWriter Out(Old);
			uint32 Magic = 0;
			int32 Format = 0;
			int32 Length = 0;
			In << Magic << Format << Length;
			TArray<uint8> Header;
			Header.SetNumUninitialized(Length);
			In.Serialize(Header.GetData(), Length);
			Out << Magic << Format << Length;
			Out.Serialize(Header.GetData(), Length);
			int32 Dropped = 0;
			while (In.Tell() < In.TotalSize())
			{
				uint32 Tag = 0;
				int32 Version = 0;
				int64 Size = 0;
				In << Tag << Version << Size;
				TArray<uint8> Payload;
				Payload.SetNumUninitialized(Size);
				In.Serialize(Payload.GetData(), Size);
				const ANSICHAR Name[5] = { static_cast<ANSICHAR>(Tag & 0xFF), static_cast<ANSICHAR>((Tag >> 8) & 0xFF), static_cast<ANSICHAR>((Tag >> 16) & 0xFF), static_cast<ANSICHAR>(Tag >> 24), 0 };
				const FString Id(Name);
				if (Id == TEXT("RDX1") || Id == TEXT("PEDS"))
				{
					++Dropped;
					continue;
				}
				Out << Tag << Version << Size;
				Out.Serialize(Payload.GetData(), Size);
			}
			TestEqual(TEXT("tirou as duas seções novas"), Dropped, 2);
		}

		FCitySimulation Fresh;
		Fresh.StartNew(City.Data);
		FText Error;
		TestTrue(FString::Printf(TEXT("leu (%s)"), *Error.ToString()), QuadraSave::Read(Fresh, Old, Error));
		const FRoadGraph& Roads = Fresh.GetRoads();
		TestEqual(TEXT("mesmos trechos"), Roads.NumEdges(), City.Sim->GetRoads().NumEdges());
		int32 Oneway = 0, Crossings = 0, Controlled = 0;
		Roads.ForEachEdge([&](FRoadEdgeId, const FRoadEdge& E)
		{
			Oneway += E.Oneway != ERoadOneway::Both ? 1 : 0;
			Crossings += (E.bCrossA ? 1 : 0) + (E.bCrossB ? 1 : 0) + E.MidCrossings.Num();
		});
		Roads.ForEachNode([&](FRoadNodeId, const FRoadNode& N) { Controlled += N.Control != ENodeControl::Auto ? 1 : 0; });
		TestEqual(TEXT("tudo de mão dupla"), Oneway, 0);
		TestEqual(TEXT("sem faixa de pedestres"), Crossings, 0);
		TestEqual(TEXT("controle automático em todo nó"), Controlled, 0);
		TestEqual(TEXT("ninguém andando a pé"), Fresh.GetPedestrians().GetStats().Agents, 0);
		TArray<FString> Problems = Roads.Validate(City.Data.Roads.Rules.MinLengthM);
		Problems.Append(Fresh.GetTraffic().Validate(Roads, City.Data));
		TestTrue(FString::Printf(TEXT("tudo são (%s)"), *FString::Join(Problems, TEXT(" | "))), Problems.Num() == 0);
		Fresh.Step();
	});
}

#endif
