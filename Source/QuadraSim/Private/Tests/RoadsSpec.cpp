#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySimulation.h"
#include "RoadCommands.h"
#include "RoadGeometry.h"
#include "RoadGraph.h"
#include "RoadPlanner.h"

BEGIN_DEFINE_SPEC(FQuadraRoadsSpec, "Quadra.Sim.Roads", QUADRA_TEST_FLAGS)
	FCityData Data;
	FRoadGraph Graph;

	FRoadPlan Build(const FVector2D& From, const FVector2D& To, int32 Type = 0)
	{
		FRoadRequest Request;
		Request.From = From;
		Request.To = To;
		Request.Type = Type;
		const FRoadPlan Result = FRoadPlanner::Plan(Graph, Data, Request);
		if (Result.bOk)
		{
			FRoadPlanner::Apply(Graph, Data, Result);
		}
		return Result;
	}

	FRoadPlan Curve(const FVector2D& From, const FVector2D& Control, const FVector2D& To)
	{
		FRoadRequest Request;
		Request.From = From;
		Request.To = To;
		Request.bCurved = true;
		Request.Control = Control;
		const FRoadPlan Result = FRoadPlanner::Plan(Graph, Data, Request);
		if (Result.bOk)
		{
			FRoadPlanner::Apply(Graph, Data, Result);
		}
		return Result;
	}

	void ExpectOk(const FRoadPlan& Result, const TCHAR* What)
	{
		TestTrue(FString::Printf(TEXT("%s (motivo: %s)"), What, *Result.Reason.ToString()), Result.bOk);
	}

	void ExpectRefused(const FRoadPlan& Result, const FString& Fragment)
	{
		TestFalse(TEXT("estrada recusada"), Result.bOk);
		TestTrue(FString::Printf(TEXT("motivo fala de \"%s\" (veio: %s)"), *Fragment, *Result.Reason.ToString()), Result.Reason.ToString().Contains(Fragment));
	}

	void ExpectClean()
	{
		const TArray<FString> Problems = Graph.Validate(Data.Roads.Rules.MinLengthM);
		TestTrue(FString::Printf(TEXT("grafo são (%s)"), *FString::Join(Problems, TEXT(" | "))), Problems.Num() == 0);
	}

	void ExpectCounts(int32 Nodes, int32 Edges)
	{
		TestEqual(TEXT("nós"), Graph.NumNodes(), Nodes);
		TestEqual(TEXT("trechos"), Graph.NumEdges(), Edges);
	}

	int32 DegreeAt(const FVector2D& Point)
	{
		const FRoadNodeId Node = Graph.FindNearestNode(Point, 0.1);
		return Node.IsSet() ? Graph.GetNode(Node).Edges.Num() : -1;
	}

	FRoadEdgeId EdgeNear(const FVector2D& Point)
	{
		return Graph.FindNearestEdge(Point, 1.0);
	}
END_DEFINE_SPEC(FQuadraRoadsSpec)

void FQuadraRoadsSpec::Define()
{
	BeforeEach([this]()
	{
		Data = QuadraTest::LoadFixture(*this);
		Graph.Reset(Data.Roads.Rules.IndexCellM, Data.Roads.Rules.CurveSampleM);
	});

	Describe(TEXT("construir"), [this]()
	{
		It(TEXT("reta simples vira dois nós e um trecho com o custo do JSON"), [this]()
		{
			const FRoadPlan Result = Build(FVector2D(-80, 0), FVector2D(80, 0));
			ExpectOk(Result, TEXT("reta aceita"));
			ExpectCounts(2, 1);
			TestEqual(TEXT("comprimento"), Result.Length, 160.0, 0.001);
			TestEqual(TEXT("custo (160 m x 10)"), Result.Cost, int64(1600));
			ExpectClean();
		});

		It(TEXT("ponta solta encaixa na grade"), [this]()
		{
			ExpectOk(Build(FVector2D(-81.5, 2.9), FVector2D(80, 0)), TEXT("reta aceita"));
			TestEqual(TEXT("começo na esquina da grade"), DegreeAt(FVector2D(-80, 0)), 1);
		});

		It(TEXT("cruzamento em X cria um nó e quatro trechos"), [this]()
		{
			Build(FVector2D(-80, 0), FVector2D(80, 0));
			const FRoadPlan Second = Build(FVector2D(0, -80), FVector2D(0, 80));
			ExpectOk(Second, TEXT("cruzamento aceito"));
			ExpectCounts(5, 4);
			TestEqual(TEXT("grau do centro"), DegreeAt(FVector2D(0, 0)), 4);
			ExpectClean();
		});

		It(TEXT("T no meio de uma reta corta a reta"), [this]()
		{
			Build(FVector2D(-80, 0), FVector2D(80, 0));
			ExpectOk(Build(FVector2D(0, 2), FVector2D(0, 80)), TEXT("T aceito"));
			ExpectCounts(4, 3);
			TestEqual(TEXT("grau do T"), DegreeAt(FVector2D(0, 0)), 3);
			ExpectClean();
		});

		It(TEXT("ponta perto de um nó encaixa nele"), [this]()
		{
			Build(FVector2D(-80, 0), FVector2D(80, 0));
			ExpectOk(Build(FVector2D(83, 6), FVector2D(83, 90)), TEXT("encaixe aceito"));
			ExpectCounts(3, 2);
			TestEqual(TEXT("grau do nó encaixado"), DegreeAt(FVector2D(80, 0)), 2);
			ExpectClean();
		});

		It(TEXT("cruzamento de tipos diferentes mantém o tipo de cada trecho"), [this]()
		{
			Build(FVector2D(-80, 0), FVector2D(80, 0), 1);
			Build(FVector2D(0, -80), FVector2D(0, 80), 0);
			TestEqual(TEXT("horizontal continua avenida"), Graph.GetEdge(EdgeNear(FVector2D(-40, 0))).Type, 1);
			TestEqual(TEXT("vertical é rua"), Graph.GetEdge(EdgeNear(FVector2D(0, 40))).Type, 0);
			ExpectClean();
		});
	});

	Describe(TEXT("recusar"), [this]()
	{
		It(TEXT("ângulo de cruzamento fechado demais"), [this]()
		{
			Build(FVector2D(-80, 0), FVector2D(80, 0));
			ExpectRefused(Build(FVector2D(-80, -24), FVector2D(80, 24)), TEXT("ângulo"));
			ExpectCounts(2, 1);
		});

		It(TEXT("curta demais"), [this]()
		{
			ExpectRefused(Build(FVector2D(0, 0), FVector2D(8, 0)), TEXT("curta demais"));
			ExpectCounts(0, 0);
		});

		It(TEXT("estrada repetida ou sobreposta"), [this]()
		{
			Build(FVector2D(-80, 0), FVector2D(80, 0));
			ExpectRefused(Build(FVector2D(-80, 0), FVector2D(80, 0)), TEXT("por cima"));
			ExpectRefused(Build(FVector2D(-40, 0), FVector2D(40, 0)), TEXT("por cima"));
			ExpectCounts(2, 1);
		});

		It(TEXT("paralela colada"), [this]()
		{
			Build(FVector2D(-80, 0), FVector2D(80, 0));
			ExpectRefused(Build(FVector2D(-64, 8), FVector2D(64, 8), 1), TEXT("encosta"));
		});

		It(TEXT("cruzamento perto demais de outro"), [this]()
		{
			Build(FVector2D(-80, 0), FVector2D(80, 0));
			ExpectRefused(Build(FVector2D(-72, -80), FVector2D(-72, 80)), TEXT("perto demais"));
		});

		It(TEXT("fora do mapa"), [this]()
		{
			ExpectRefused(Build(FVector2D(300, 0), FVector2D(480, 0)), TEXT("sai do mapa"));
		});

		It(TEXT("Plan não mexe no grafo"), [this]()
		{
			Build(FVector2D(-80, 0), FVector2D(80, 0));
			const int64 Before = Graph.GetVersion();
			FRoadRequest Request;
			Request.From = FVector2D(0, -80);
			Request.To = FVector2D(0, 80);
			FRoadPlanner::Plan(Graph, Data, Request);
			TestEqual(TEXT("versão igual"), Graph.GetVersion(), Before);
			ExpectCounts(2, 1);
		});
	});

	Describe(TEXT("demolir"), [this]()
	{
		It(TEXT("tirar um braço do X deixa um T; tirar o outro funde a reta"), [this]()
		{
			Build(FVector2D(-80, 0), FVector2D(80, 0));
			Build(FVector2D(0, -80), FVector2D(0, 80));
			Graph.RemoveEdge(EdgeNear(FVector2D(0, -40)));
			ExpectCounts(4, 3);
			TestEqual(TEXT("grau do T"), DegreeAt(FVector2D(0, 0)), 3);
			ExpectClean();

			Graph.RemoveEdge(EdgeNear(FVector2D(0, 40)));
			ExpectCounts(2, 1);
			const FRoadEdgeId Merged = EdgeNear(FVector2D(0, 0));
			TestTrue(TEXT("sobrou uma reta"), Merged.IsSet());
			if (Merged.IsSet())
			{
				TestEqual(TEXT("reta inteira de novo"), Graph.GetEdge(Merged).Length, 160.0, 0.001);
			}
			ExpectClean();
		});

		It(TEXT("demolir o último trecho apaga os nós"), [this]()
		{
			Build(FVector2D(-80, 0), FVector2D(80, 0));
			Graph.RemoveEdge(EdgeNear(FVector2D(0, 0)));
			ExpectCounts(0, 0);
			ExpectClean();
		});

		It(TEXT("id velho não aponta para a estrada nova"), [this]()
		{
			Build(FVector2D(-80, 0), FVector2D(80, 0));
			const FRoadEdgeId Old = EdgeNear(FVector2D(0, 0));
			Graph.RemoveEdge(Old);
			Build(FVector2D(-80, 40), FVector2D(80, 40));
			TestFalse(TEXT("id velho morto"), Graph.IsAlive(Old));
			TestTrue(TEXT("estrada nova viva"), EdgeNear(FVector2D(0, 40)).IsSet());
		});
	});

	Describe(TEXT("simulação"), [this]()
	{
		It(TEXT("construir cobra, demolir devolve metade, sem dinheiro recusa"), [this]()
		{
			FCitySimulation Sim;
			Sim.StartNew(Data);
			FRoadRequest Request;
			Request.From = FVector2D(-40, 0);
			Request.To = FVector2D(40, 0);
			Sim.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
			Sim.ApplyPendingCommands();
			TestEqual(TEXT("caixa depois de 80 m de rua"), Sim.GetMoney(), int64(1000 - 800));
			TestEqual(TEXT("um trecho"), Sim.GetRoads().NumEdges(), 1);

			const FRoadEdgeId Edge = Sim.GetRoads().FindNearestEdge(FVector2D(0, 0), 1.0);
			Sim.Enqueue(MakeUnique<FCmdDemolishRoad>(Edge));
			Sim.ApplyPendingCommands();
			TestEqual(TEXT("reembolso de metade"), Sim.GetMoney(), int64(200 + 400));
			TestEqual(TEXT("nenhum trecho"), Sim.GetRoads().NumEdges(), 0);

			AddExpectedMessage(TEXT("recusado"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			Request.From = FVector2D(-200, 0);
			Request.To = FVector2D(200, 0);
			Sim.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
			Sim.ApplyPendingCommands();
			TestEqual(TEXT("recusada por falta de dinheiro"), Sim.GetRoads().NumEdges(), 0);
			TestEqual(TEXT("caixa intacto"), Sim.GetMoney(), int64(600));
		});

		It(TEXT("o registro de mudanças cobre a estrada nova"), [this]()
		{
			const int64 Before = Graph.GetVersion();
			Build(FVector2D(-80, 0), FVector2D(80, 0));
			TArray<FBox2D> Areas;
			TestTrue(TEXT("histórico alcança"), Graph.GetChangesSince(Before, Areas));
			FBox2D All(ForceInit);
			for (const FBox2D& Area : Areas)
			{
				All += Area;
			}
			TestTrue(TEXT("área cobre as duas pontas"), All.IsInsideOrOn(FVector2D(-80, 0)) && All.IsInsideOrOn(FVector2D(80, 0)));
		});
	});

	It(TEXT("o grafo continua são depois de 1000 operações aleatórias"), [this]()
	{
		FRandomStream Random(1234);
		int32 Built = 0;
		int32 Demolished = 0;
		auto RandomGridPoint = [&Random]()
		{
			return FVector2D(Random.RandRange(-25, 25) * 8.0, Random.RandRange(-25, 25) * 8.0);
		};
		for (int32 Op = 0; Op < 1000; ++Op)
		{
			if (Graph.NumEdges() == 0 || Random.FRand() < 0.75f)
			{
				const FVector2D From = RandomGridPoint();
				const FVector2D To = RandomGridPoint();
				FRoadPlan Result;
				if (Random.FRand() < 0.2f)
				{
					Result = Curve(From, RandomGridPoint(), To);
				}
				else
				{
					Result = Build(From, To, Random.RandRange(0, 1));
				}
				Built += Result.bOk ? 1 : 0;
			}
			else
			{
				TArray<FRoadEdgeId> Alive;
				Graph.ForEachEdge([&Alive](FRoadEdgeId Id, const FRoadEdge&) { Alive.Add(Id); });
				Graph.RemoveEdge(Alive[Random.RandRange(0, Alive.Num() - 1)]);
				++Demolished;
			}
			if (Op % 50 == 49)
			{
				const TArray<FString> Problems = Graph.Validate(Data.Roads.Rules.MinLengthM);
				if (Problems.Num() > 0)
				{
					AddError(FString::Printf(TEXT("operação %d: %s"), Op, *FString::Join(Problems, TEXT(" | "))));
					return;
				}
			}
		}
		TestTrue(FString::Printf(TEXT("construiu bastante (%d) e demoliu (%d)"), Built, Demolished), Built >= 50 && Demolished >= 50);
		ExpectClean();
	});

	Describe(TEXT("curvas"), [this]()
	{
		It(TEXT("curva simples"), [this]()
		{
			const FRoadPlan Result = Curve(FVector2D(-80, 0), FVector2D(0, 80), FVector2D(80, 0));
			ExpectOk(Result, TEXT("curva aceita"));
			ExpectCounts(2, 1);
			TestTrue(TEXT("mais longa que a reta"), Result.Length > 160.0);
			TestTrue(TEXT("trecho marcado como curva"), Graph.GetEdge(EdgeNear(FVector2D(0, 40))).bCurved);
			ExpectClean();
		});

		It(TEXT("curva que cruza uma reta duas vezes corta as duas e mantém a forma"), [this]()
		{
			Build(FVector2D(-120, 16), FVector2D(120, 16));
			TArray<FVector2D> Original;
			RoadGeometry::SampleQuadratic(FVector2D(-80, 0), FVector2D(0, 80), FVector2D(80, 0), 1.0, Original);
			ExpectOk(Curve(FVector2D(-80, 0), FVector2D(0, 80), FVector2D(80, 0)), TEXT("curva aceita"));
			ExpectCounts(6, 6);
			ExpectClean();

			double WorstOffset = 0.0;
			Graph.ForEachEdge([&](FRoadEdgeId, const FRoadEdge& Edge)
			{
				if (Edge.bCurved)
				{
					for (const FVector2D& P : Edge.Points)
					{
						WorstOffset = FMath::Max(WorstOffset, RoadGeometry::Closest(Original, P).Distance);
					}
				}
			});
			TestTrue(FString::Printf(TEXT("pedaços seguem a curva original (pior desvio %.3f m)"), WorstOffset), WorstOffset < 0.5);
		});

		It(TEXT("a rede do roteiro de fotos monta inteira"), [this]()
		{
			ExpectOk(Build(FVector2D(-240, 0), FVector2D(240, 0), 1), TEXT("avenida"));
			ExpectOk(Build(FVector2D(0, -240), FVector2D(0, 240)), TEXT("vertical do meio"));
			ExpectOk(Build(FVector2D(-240, -120), FVector2D(240, -120)), TEXT("horizontal de baixo"));
			ExpectOk(Build(FVector2D(120, -240), FVector2D(120, 240)), TEXT("vertical da direita"));
			ExpectOk(Build(FVector2D(-120, 0), FVector2D(-120, 160)), TEXT("T na avenida"));
			ExpectOk(Curve(FVector2D(-240, 160), FVector2D(0, 280), FVector2D(240, 160)), TEXT("curva por cima"));
			ExpectClean();
		});

		It(TEXT("curva cruzando curva"), [this]()
		{
			ExpectOk(Curve(FVector2D(-80, 0), FVector2D(0, 80), FVector2D(80, 0)), TEXT("primeira curva"));
			ExpectOk(Curve(FVector2D(-40, 96), FVector2D(0, -40), FVector2D(40, 96)), TEXT("segunda curva"));
			ExpectCounts(6, 6);
			ExpectClean();
		});

		It(TEXT("cortar uma curva ao meio mantém a forma"), [this]()
		{
			Curve(FVector2D(-80, 0), FVector2D(0, 80), FVector2D(80, 0));
			const FRoadEdgeId Edge = EdgeNear(FVector2D(0, 40));
			const TArray<FVector2D> Before = Graph.GetEdge(Edge).Points;
			const FRoadNodeId Middle = Graph.SplitEdge(Edge, Graph.GetEdge(Edge).Length * 0.3);
			TestTrue(TEXT("nó do corte em cima da curva"), RoadGeometry::Closest(Before, Graph.GetNode(Middle).Position).Distance < 0.2);
			ExpectCounts(3, 2);
			ExpectClean();
		});
	});
}

#endif
