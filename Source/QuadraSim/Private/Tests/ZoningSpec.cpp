#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySimulation.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "ZoneCommands.h"

BEGIN_DEFINE_SPEC(FQuadraZoningSpec, "Quadra.Sim.Zoning", QUADRA_TEST_FLAGS)
	FCityData Data;
	TUniquePtr<FCitySimulation> Sim;

	void Road(const FVector2D& From, const FVector2D& To)
	{
		FRoadRequest Request;
		Request.From = From;
		Request.To = To;
		Sim->Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		Sim->ApplyPendingCommands();
	}

	void Paint(const FVector2D& Min, const FVector2D& Max, int32 Zone)
	{
		Sim->Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(Min, Max), Zone));
		Sim->ApplyPendingCommands();
	}

	void Grow(int32 Count, int32 Zone = INDEX_NONE)
	{
		Sim->Enqueue(MakeUnique<FCmdGrowBuildings>(Count, Zone));
		Sim->ApplyPendingCommands();
	}

	void Demolish(const FVector2D& Near)
	{
		Sim->Enqueue(MakeUnique<FCmdDemolishRoad>(Sim->GetRoads().FindNearestEdge(Near, 2.0)));
		Sim->ApplyPendingCommands();
	}

	void ExpectClean()
	{
		TArray<FString> Problems = Sim->GetRoads().Validate(Data.Roads.Rules.MinLengthM);
		Problems.Append(Sim->GetZones().Validate(Sim->GetRoads(), Data));
		Problems.Append(Sim->GetBuildings().Validate(Sim->GetZones()));
		TestTrue(FString::Printf(TEXT("tudo são (%s)"), *FString::Join(Problems, TEXT(" | "))), Problems.Num() == 0);
	}

	int32 ZoneAt(const FVector2D& Point)
	{
		const int32 Cell = Sim->GetZones().FindCellContaining(Point);
		return Cell == INDEX_NONE ? -2 : Sim->GetZones().GetCell(Cell).Zone;
	}
END_DEFINE_SPEC(FQuadraZoningSpec)

void FQuadraZoningSpec::Define()
{
	BeforeEach([this]()
	{
		Data = QuadraTest::LoadFixture(*this);
		Sim = MakeUnique<FCitySimulation>();
		Sim->StartNew(Data);
		Sim->AddMoney(1000000000);
	});

	AfterEach([this]() { Sim.Reset(); });

	Describe(TEXT("faixas"), [this]()
	{
		It(TEXT("reta solta: dez colunas, quatro de fundo, dos dois lados"), [this]()
		{
			Road(FVector2D(-40, 0), FVector2D(40, 0));
			TestEqual(TEXT("células"), Sim->GetZones().NumCells(), 10 * 4 * 2);
			int32 Deepest = 0;
			Sim->GetZones().ForEachCell([&Deepest](int32, const FZoneCell& Cell) { Deepest = FMath::Max(Deepest, Cell.Depth); });
			TestEqual(TEXT("profundidade máxima"), Deepest, 3);
			ExpectClean();
		});

		It(TEXT("recarregar com outra profundidade refaz as faixas e mantém zona e prédios"), [this]()
		{
			Road(FVector2D(-40, 0), FVector2D(40, 0));
			Paint(FVector2D(-50, 0.1), FVector2D(50, 50), 0);
			Grow(100);
			const int32 BuildingsBefore = Sim->GetBuildings().Num();
			TestTrue(FString::Printf(TEXT("cresceu (%d)"), BuildingsBefore), BuildingsBefore > 0);
			FCityData Deeper = Data;
			Deeper.Zones.MaxDepthCells = Data.Zones.MaxDepthCells + 1;
			Sim->ReplaceData(Deeper);
			TestEqual(TEXT("células com o fundo novo"), Sim->GetZones().NumCells(), 10 * Deeper.Zones.MaxDepthCells * 2);
			TestEqual(TEXT("prédios mantidos"), Sim->GetBuildings().Num(), BuildingsBefore);
			TestEqual(TEXT("zona mantida"), ZoneAt(FVector2D(0, 8)), 0);
			Data = Deeper;
			ExpectClean();
		});

		It(TEXT("cruzamento não gera célula dupla nem em cima da estrada"), [this]()
		{
			Road(FVector2D(-160, 0), FVector2D(160, 0));
			Road(FVector2D(0, -160), FVector2D(0, 160));
			TestTrue(TEXT("tem células"), Sim->GetZones().NumCells() > 200);
			ExpectClean();
		});

		It(TEXT("curva também ganha faixa"), [this]()
		{
			FRoadRequest Request;
			Request.From = FVector2D(-120, 0);
			Request.To = FVector2D(120, 0);
			Request.bCurved = true;
			Request.Control = FVector2D(0, 120);
			Sim->Enqueue(MakeUnique<FCmdBuildRoad>(Request));
			Sim->ApplyPendingCommands();
			TestTrue(TEXT("tem células"), Sim->GetZones().NumCells() > 50);
			ExpectClean();
		});
	});

	Describe(TEXT("pintar"), [this]()
	{
		It(TEXT("pinta um lado e apaga"), [this]()
		{
			Road(FVector2D(-40, 0), FVector2D(40, 0));
			Paint(FVector2D(-50, 0.1), FVector2D(50, 50), 0);
			TestEqual(TEXT("um lado residencial"), Sim->GetZones().CountZoned(0), 40);
			TestEqual(TEXT("o outro lado sem zona"), ZoneAt(FVector2D(0, -8)), int32(INDEX_NONE));
			Paint(FVector2D(-50, -50), FVector2D(50, 50), INDEX_NONE);
			TestEqual(TEXT("apagado"), Sim->GetZones().CountZoned(0), 0);
			ExpectClean();
		});

		It(TEXT("pintar onde não há célula é recusado"), [this]()
		{
			AddExpectedMessage(TEXT("recusado"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			Road(FVector2D(-40, 0), FVector2D(40, 0));
			Paint(FVector2D(200, 200), FVector2D(260, 260), 0);
			TestEqual(TEXT("recusados"), Sim->GetRejectedCount(), int64(1));
		});
	});

	Describe(TEXT("prédios"), [this]()
	{
		It(TEXT("nascem só na zona pintada, com frente para a estrada"), [this]()
		{
			Road(FVector2D(-80, 0), FVector2D(80, 0));
			Paint(FVector2D(-90, 0.1), FVector2D(90, 50), 0);
			Grow(100);
			TestTrue(FString::Printf(TEXT("cresceu (%d)"), Sim->GetBuildings().Num()), Sim->GetBuildings().Num() > 0);
			bool bAllRight = true;
			Sim->GetBuildings().ForEach([&](int32, const FBuilding& Building)
			{
				bAllRight &= Building.Zone == 0 && Building.Center.Y > 0.0;
			});
			TestTrue(TEXT("todos residenciais e do lado pintado"), bAllRight);
			ExpectClean();
		});

		It(TEXT("demolir a estrada some com células e prédios"), [this]()
		{
			Road(FVector2D(-80, 0), FVector2D(80, 0));
			Paint(FVector2D(-90, -50), FVector2D(90, 50), 0);
			Grow(100);
			Demolish(FVector2D(0, 0));
			TestEqual(TEXT("sem células"), Sim->GetZones().NumCells(), 0);
			TestEqual(TEXT("sem prédios"), Sim->GetBuildings().Num(), 0);
			ExpectClean();
		});

		It(TEXT("estrada nova cruzando preserva a zona e os prédios longe do cruzamento"), [this]()
		{
			Road(FVector2D(-160, 0), FVector2D(160, 0));
			Paint(FVector2D(-170, -50), FVector2D(170, 50), 0);
			Grow(200);
			const int32 Before = Sim->GetBuildings().Num();
			Road(FVector2D(0, -160), FVector2D(0, 160));
			const int32 After = Sim->GetBuildings().Num();
			TestTrue(FString::Printf(TEXT("a maioria dos prédios ficou (%d -> %d)"), Before, After), After < Before && After >= Before * 6 / 10);
			TestEqual(TEXT("zona longe do cruzamento continua"), ZoneAt(FVector2D(-120, 8)), 0);
			ExpectClean();
		});

		It(TEXT("rua feita depois das transversais ganha frente no quarteirão inteiro, e a frente não derruba prédio"), [this]()
		{
			// As transversais primeiro, com zona pintada até o fundo; a rua do meio por último.
			Road(FVector2D(-80, -160), FVector2D(-80, 160));
			Road(FVector2D(80, -160), FVector2D(80, 160));
			Paint(FVector2D(-90, -170), FVector2D(90, 170), 0);
			Road(FVector2D(-80, 0), FVector2D(80, 0));
			const FRoadEdgeId Middle = Sim->GetRoads().FindNearestEdge(FVector2D(0, 0), 2.0);
			TestTrue(TEXT("a rua do meio existe"), Middle.IsSet());
			int32 Fronts[2] = { 0, 0 };
			Sim->GetZones().ForEachCell([&](int32, const FZoneCell& Cell)
			{
				if (Cell.Edge == Middle && Cell.Depth == 0)
				{
					++Fronts[Cell.Side > 0 ? 0 : 1];
				}
			});
			const FRoadEdge& E = Sim->GetRoads().GetEdge(Middle);
			const int32 Expected = FMath::FloorToInt32((E.Length - Data.Roads.Types[E.Type].WidthM) / Data.General.CellSizeM);
			AddInfo(FString::Printf(TEXT("frente da rua do meio: %d e %d células (cabem %d)"), Fronts[0], Fronts[1], Expected));
			// As duas esquinas continuam da transversal (frente contra frente, fica a mais antiga).
			TestTrue(TEXT("frente no quarteirão inteiro dos dois lados, menos as esquinas"), Fronts[0] >= Expected - 2 && Fronts[1] >= Expected - 2);
			TestEqual(TEXT("a frente nova herdou a zona pintada"), ZoneAt(FVector2D(-60, 8)), 0);
			ExpectClean();

			// Com prédio no lote fundo da transversal, a frente nova não avança nele.
			Road(FVector2D(160, -160), FVector2D(160, 160));
			Road(FVector2D(320, -160), FVector2D(320, 160));
			Paint(FVector2D(150, -170), FVector2D(330, 170), 0);
			Grow(400);
			const int32 Before = Sim->GetBuildings().Num();
			int32 DeepBuilt = 0;
			Sim->GetZones().ForEachCell([&](int32, const FZoneCell& Cell) { DeepBuilt += Cell.Depth > 0 && Cell.Building != INDEX_NONE ? 1 : 0; });
			Road(FVector2D(160, 80), FVector2D(320, 80));
			TestTrue(TEXT("havia prédio em célula funda"), DeepBuilt > 0);
			TestTrue(FString::Printf(TEXT("prédios longe da rua nova ficaram (%d -> %d)"), Before, Sim->GetBuildings().Num()), Sim->GetBuildings().Num() >= Before * 8 / 10);
			ExpectClean();
		});

		It(TEXT("mudar a zona derruba o prédio"), [this]()
		{
			Road(FVector2D(-80, 0), FVector2D(80, 0));
			Paint(FVector2D(-90, 0.1), FVector2D(90, 50), 0);
			Grow(100);
			Paint(FVector2D(-90, 0.1), FVector2D(90, 50), 1);
			TestEqual(TEXT("residenciais foram embora"), Sim->GetBuildings().CountInZone(0), 0);
			TestEqual(TEXT("tudo comercial"), Sim->GetZones().CountZoned(1), 80);
			ExpectClean();
		});

		It(TEXT("a virada do dia faz crescer pela demanda"), [this]()
		{
			Road(FVector2D(-80, 0), FVector2D(80, 0));
			QuadraTest::PlaceUtilities(*Sim, FVector2D(0, 6), FVector2D(0, -6));
			Paint(FVector2D(-90, -50), FVector2D(90, 50), 0);
			for (int32 i = 0; i < Data.General.StepsPerDay; ++i)
			{
				Sim->Step();
			}
			// Cidade vazia: só a demanda base de moradia, vezes o ritmo de demanda cheia.
			const int32 Grown = Sim->GetBuildings().CountInZone(0);
			const int32 Limit = FMath::CeilToInt32(Data.Economy.DemandBase[0] * Data.Economy.BuildingsPerDayAtFullDemand);
			TestTrue(FString::Printf(TEXT("cresceu até o limite do dia (%d de %d)"), Grown, Limit), Grown > 0 && Grown <= Limit);
		});

		It(TEXT("o crescimento é determinístico"), [this]()
		{
			auto Run = [this]()
			{
				FCitySimulation Other;
				Other.StartNew(Data);
				Other.AddMoney(1000000000);
				FRoadRequest Request;
				Request.From = FVector2D(-160, 0);
				Request.To = FVector2D(160, 0);
				Other.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
				Other.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, -50), FVector2D(170, 50)), 0));
				Other.Enqueue(MakeUnique<FCmdGrowBuildings>(50, INDEX_NONE));
				Other.ApplyPendingCommands();
				return Other.ComputeStateHash();
			};
			TestEqual(TEXT("duas rodadas"), Run(), Run());
		});
	});

	It(TEXT("tudo continua são depois de 300 operações aleatórias"), [this]()
	{
		FRandomStream Random(77);
		int32 PublicPlaced = 0;
		auto Point = [&Random]() { return FVector2D(Random.RandRange(-20, 20) * 8.0, Random.RandRange(-20, 20) * 8.0); };
		AddExpectedMessage(TEXT("recusado"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);
		for (int32 Op = 0; Op < 300; ++Op)
		{
			const float Roll = Random.FRand();
			if (Roll < 0.45f)
			{
				Road(Point(), Point());
			}
			else if (Roll < 0.7f)
			{
				const FVector2D A = Point();
				const FVector2D B = Point();
				Paint(FVector2D(FMath::Min(A.X, B.X), FMath::Min(A.Y, B.Y)), FVector2D(FMath::Max(A.X, B.X), FMath::Max(A.Y, B.Y)), Random.RandRange(-1, 2));
			}
			else if (Roll < 0.8f)
			{
				Grow(Random.RandRange(1, 10));
			}
			else if (Roll < 0.88f)
			{
				// Prédio público no meio de tudo: as faixas refeitas e o pincel não podem estragar nada.
				const int64 Applied = Sim->GetAppliedCount();
				Sim->Enqueue(MakeUnique<FCmdPlacePublicBuilding>(Point(), Random.RandRange(0, Data.Services.Types.Num() - 1)));
				Sim->ApplyPendingCommands();
				PublicPlaced += Sim->GetAppliedCount() > Applied ? 1 : 0;
			}
			else if (Sim->GetRoads().NumEdges() > 0)
			{
				TArray<FRoadEdgeId> Alive;
				Sim->GetRoads().ForEachEdge([&Alive](FRoadEdgeId Id, const FRoadEdge&) { Alive.Add(Id); });
				Sim->Enqueue(MakeUnique<FCmdDemolishRoad>(Alive[Random.RandRange(0, Alive.Num() - 1)]));
				Sim->ApplyPendingCommands();
			}
			if (Op % 50 == 49)
			{
				TArray<FString> Problems = Sim->GetZones().Validate(Sim->GetRoads(), Data);
				Problems.Append(Sim->GetBuildings().Validate(Sim->GetZones()));
				if (Problems.Num() > 0)
				{
					AddError(FString::Printf(TEXT("operação %d: %s"), Op, *FString::Join(Problems, TEXT(" | "))));
					return;
				}
			}
		}
		TestTrue(FString::Printf(TEXT("houve prédios (%d) e células (%d)"), Sim->GetBuildings().Num(), Sim->GetZones().NumCells()), Sim->GetZones().NumCells() > 0);
		TestTrue(FString::Printf(TEXT("algum prédio público foi construído (%d)"), PublicPlaced), PublicPlaced > 0);
		ExpectClean();
	});
}

#endif
