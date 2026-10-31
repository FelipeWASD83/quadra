#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySimulation.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "ZoneCommands.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	/** Partida de teste com os atalhos que os dois specs usam. */
	struct FServiceCity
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

		void Paint(const FVector2D& Min, const FVector2D& Max, int32 Zone = 0)
		{
			Run(MakeUnique<FCmdPaintZone>(FBox2D(Min, Max), Zone));
		}

		/** Crescimento forçado: ignora a rede, de propósito. */
		void Grow(int32 Count = 1000, int32 Zone = 0)
		{
			Run(MakeUnique<FCmdGrowBuildings>(Count, Zone));
		}

		bool Place(const FVector2D& At, const TCHAR* Id)
		{
			const int64 Applied = Sim->GetAppliedCount();
			Run(MakeUnique<FCmdPlacePublicBuilding>(At, Data.Services.FindType(Id)));
			return Sim->GetAppliedCount() > Applied;
		}

		void Days(int32 Count)
		{
			for (int32 i = 0; i < Count * Data.General.StepsPerDay; ++i)
			{
				Sim->Step();
			}
		}

		const FBuilding* FindPublic(const TCHAR* Id) const
		{
			const FBuilding* Found = nullptr;
			const int32 Type = Data.Services.FindType(Id);
			Sim->GetBuildings().ForEach([&](int32, const FBuilding& Building)
			{
				Found = Building.PublicType == Type && Type != INDEX_NONE ? &Building : Found;
			});
			return Found;
		}

		/** Prédios de zona (os públicos ficam de fora). */
		template <typename TFunc>
		void ForEachZoned(TFunc&& Func) const
		{
			Sim->GetBuildings().ForEach([&](int32 Index, const FBuilding& Building)
			{
				if (!Building.IsPublic())
				{
					Func(Index, Building);
				}
			});
		}

		int32 CountZoned(TFunctionRef<bool(const FBuilding&)> Pred) const
		{
			int32 Count = 0;
			ForEachZoned([&](int32, const FBuilding& Building) { Count += Pred(Building) ? 1 : 0; });
			return Count;
		}

		/** Célula de frente (encostada na estrada) perto do ponto. */
		const FZoneCell* FrontNear(const FVector2D& Point) const
		{
			const int32 Cell = Sim->GetZones().FindCellAt(Point, 8.0);
			return Cell != INDEX_NONE ? &Sim->GetZones().GetCell(Cell) : nullptr;
		}
	};

	FString ReadFixture(const TCHAR* File)
	{
		FString Text;
		FFileHelper::LoadFileToString(Text, *FPaths::Combine(QuadraTest::FixtureDirectory(), File));
		return Text;
	}

	/** Lê um JSON de teste, deixa mudar e devolve o texto. */
	FString MutateFixture(const TCHAR* File, TFunctionRef<void(const TSharedPtr<FJsonObject>& Root)> Change)
	{
		TSharedPtr<FJsonObject> Root;
		FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(ReadFixture(File)), Root);
		Change(Root);
		FString Out;
		FJsonSerializer::Serialize(Root.ToSharedRef(), TJsonWriterFactory<>::Create(&Out));
		return Out;
	}
}

BEGIN_DEFINE_SPEC(FQuadraUtilitiesSpec, "Quadra.Sim.Utilities", QUADRA_TEST_FLAGS)
	FServiceCity City;
END_DEFINE_SPEC(FQuadraUtilitiesSpec)

void FQuadraUtilitiesSpec::Define()
{
	BeforeEach([this]() { City.Data = QuadraTest::LoadFixture(*this); });
	AfterEach([this]() { City.Sim.Reset(); });

	It(TEXT("ilha de estrada sem usina fica sem energia e sem água"), [this]()
	{
		City.Start();
		City.Road(FVector2D(-300, 0), FVector2D(-60, 0));
		City.Road(FVector2D(60, 0), FVector2D(300, 0));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(-180, 6), FVector2D(-180, -6));
		City.Paint(FVector2D(-310, -50), FVector2D(310, 50));
		City.Grow();
		const int32 West = City.CountZoned([](const FBuilding& B) { return B.Center.X < 0.0; });
		const int32 East = City.CountZoned([](const FBuilding& B) { return B.Center.X > 0.0; });
		TestTrue(FString::Printf(TEXT("cresceu dos dois lados (%d e %d)"), West, East), West > 0 && East > 0);
		TestEqual(TEXT("lado da usina com energia e água"), City.CountZoned([](const FBuilding& B) { return B.Center.X < 0.0 && B.bPower && B.bWater; }), West);
		TestEqual(TEXT("ilha sem nada"), City.CountZoned([](const FBuilding& B) { return B.Center.X > 0.0 && !B.bPower && !B.bWater; }), East);
		TestEqual(TEXT("duas redes"), City.Sim->GetServices().NumComponents(), 2);
		const FServiceTotals& Power = City.Sim->GetServices().GetTotals(EServiceKind::Power);
		TestEqual(TEXT("atendidos + sem atendimento = prédios"), Power.Served + Power.Unserved, West + East);
		TestTrue(TEXT("usado dentro da capacidade"), Power.Used <= Power.Capacity);
	});

	It(TEXT("prédio novo só cresce onde a rede tem energia e água"), [this]()
	{
		City.Start();
		City.Road(FVector2D(-300, 0), FVector2D(-60, 0));
		City.Road(FVector2D(60, 0), FVector2D(300, 0));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(-180, 6), FVector2D(-180, -6));
		City.Paint(FVector2D(-310, -50), FVector2D(310, 50));
		const FZoneCell* WestFront = City.FrontNear(FVector2D(-100, 4));
		const FZoneCell* EastFront = City.FrontNear(FVector2D(100, 4));
		if (!TestTrue(TEXT("achou células de frente"), WestFront && EastFront))
		{
			return;
		}
		TestTrue(TEXT("a oeste pode"), City.Sim->GetServices().CanGrowAt(*WestFront));
		TestFalse(TEXT("a leste não"), City.Sim->GetServices().CanGrowAt(*EastFront));
		City.Days(5);
		TestTrue(TEXT("cresceu a oeste"), City.CountZoned([](const FBuilding& B) { return B.Center.X < 0.0; }) > 0);
		TestEqual(TEXT("nada a leste"), City.CountZoned([](const FBuilding& B) { return B.Center.X > 0.0; }), 0);
	});

	It(TEXT("a capacidade acaba do mais longe para o mais perto"), [this]()
	{
		// Só casa (1 domicílio = 1 ponto) para a ordem ser exata.
		City.Data.Buildings.Types.RemoveAll([](const FBuildingType& Type) { return Type.Zone == 0 && Type.Id != TEXT("casa"); });
		City.Data.Services.Types[City.Data.Services.FindType(TEXT("usina"))].Capacity = 10.0;
		City.Start();
		City.Road(FVector2D(-300, 0), FVector2D(300, 0));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(-100, 6), FVector2D(-100, -6));
		City.Paint(FVector2D(-310, 0.1), FVector2D(310, 50));
		City.Grow();
		const FBuilding* Plant = City.FindPublic(TEXT("usina"));
		if (!TestNotNull(TEXT("usina"), Plant))
		{
			return;
		}
		double FarthestServed = 0.0;
		double NearestUnserved = TNumericLimits<double>::Max();
		int32 Served = 0;
		City.ForEachZoned([&](int32, const FBuilding& B)
		{
			const double Distance = FVector2D::Distance(B.Center, Plant->Center);
			if (B.bPower)
			{
				++Served;
				FarthestServed = FMath::Max(FarthestServed, Distance);
			}
			else
			{
				NearestUnserved = FMath::Min(NearestUnserved, Distance);
			}
		});
		TestEqual(TEXT("dez casas com energia"), Served, 10);
		TestTrue(TEXT("sobrou casa sem energia"), NearestUnserved < TNumericLimits<double>::Max());
		TestTrue(FString::Printf(TEXT("as atendidas são as mais perto (%.1f <= %.1f)"), FarthestServed, NearestUnserved), FarthestServed <= NearestUnserved);
		TestEqual(TEXT("usina cheia"), City.Sim->GetServices().GetTotals(EServiceKind::Power).Used, 10.0);
	});

	It(TEXT("a distância conta pela estrada, não em linha reta"), [this]()
	{
		City.Data.Buildings.Types.RemoveAll([](const FBuildingType& Type) { return Type.Zone == 0 && Type.Id != TEXT("casa"); });
		City.Data.Services.Types[City.Data.Services.FindType(TEXT("usina"))].Capacity = 1.0;
		City.Start();
		// Um U: a usina na ponta de cima à esquerda. As casas de baixo ficam mais perto dela em
		// linha reta (uns 200 m), mas pela estrada dão a volta inteira; as de cima, na mesma rua,
		// ficam a uns 240 m em linha reta e pela estrada.
		// Pontas em múltiplos da célula (8 m), senão o encaixe na grade muda a rua de lugar.
		City.Road(FVector2D(-200, 96), FVector2D(200, 96));
		City.Road(FVector2D(200, 96), FVector2D(200, -96));
		City.Road(FVector2D(200, -96), FVector2D(-200, -96));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(-150, 102), FVector2D(-150, 90));
		City.Paint(FVector2D(-160, -95), FVector2D(-140, -60));
		City.Paint(FVector2D(80, 97), FVector2D(100, 140));
		City.Grow();
		const FBuilding* Plant = City.FindPublic(TEXT("usina"));
		const int32 Near = City.CountZoned([](const FBuilding& B) { return B.Center.Y > 0.0 && B.bPower; });
		const int32 Far = City.CountZoned([](const FBuilding& B) { return B.Center.Y < 0.0 && B.bPower; });
		TestNotNull(TEXT("usina"), Plant);
		TestEqual(TEXT("a casa da mesma rua ganhou a energia"), Near, 1);
		TestEqual(TEXT("a do outro braço, mais perto em linha reta, não"), Far, 0);
	});

	It(TEXT("religar a estrada devolve o serviço, cortar tira"), [this]()
	{
		City.Start();
		City.Road(FVector2D(-300, 0), FVector2D(-60, 0));
		City.Road(FVector2D(60, 100), FVector2D(300, 100));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(-180, 6), FVector2D(-180, -6));
		City.Paint(FVector2D(50, 101), FVector2D(310, 150));
		City.Grow();
		const int32 Island = City.CountZoned([](const FBuilding&) { return true; });
		TestTrue(TEXT("cresceu na ilha"), Island > 0);
		TestEqual(TEXT("sem energia antes"), City.CountZoned([](const FBuilding& B) { return B.bPower; }), 0);

		City.Road(FVector2D(-60, 0), FVector2D(60, 100));
		const int32 Linked = City.CountZoned([](const FBuilding&) { return true; });
		TestEqual(TEXT("ligada, todos com energia e água"), City.CountZoned([](const FBuilding& B) { return B.bPower && B.bWater; }), Linked);
		TestEqual(TEXT("uma rede só"), City.Sim->GetServices().NumComponents(), 1);

		City.Run(MakeUnique<FCmdDemolishRoad>(City.Sim->GetRoads().FindNearestEdge(FVector2D(0, 50), 5.0)));
		TestEqual(TEXT("cortada, sem energia de novo"), City.CountZoned([](const FBuilding& B) { return B.bPower || B.bWater; }), 0);
	});

	It(TEXT("abandono e sumiço no prazo"), [this]()
	{
		City.Start();
		City.Road(FVector2D(-160, 0), FVector2D(160, 0));
		// Energia sem água: o prédio vai embora do mesmo jeito.
		TestTrue(TEXT("pôs a usina"), City.Place(FVector2D(0, 6), TEXT("usina")));
		City.Paint(FVector2D(-170, 0.1), FVector2D(170, 50));
		City.Grow();
		const int32 Built = City.CountZoned([](const FBuilding&) { return true; });
		TestTrue(TEXT("cresceu"), Built > 0);
		TestEqual(TEXT("com energia, sem água"), City.CountZoned([](const FBuilding& B) { return B.bPower && !B.bWater; }), Built);

		const int32 ToAbandon = City.Data.Services.DaysToAbandon;
		const int32 ToVanish = City.Data.Services.DaysToVanish;
		City.Days(ToAbandon - 1);
		TestEqual(FString::Printf(TEXT("ninguém abandonou em %d dias"), ToAbandon - 1), City.CountZoned([](const FBuilding& B) { return B.bAbandoned; }), 0);
		TestTrue(TEXT("tem morador"), City.Sim->GetPopulation() > 0);
		City.Days(1);
		TestEqual(FString::Printf(TEXT("todos abandonados no dia %d"), ToAbandon), City.CountZoned([](const FBuilding& B) { return B.bAbandoned; }), Built);
		TestEqual(TEXT("abandonado não tem morador"), City.Sim->GetPopulation(), int64(0));
		TestEqual(TEXT("contados no serviço"), City.Sim->GetServices().GetAbandoned(), Built);

		City.Days(ToVanish - 1);
		TestEqual(TEXT("ainda de pé um dia antes"), City.CountZoned([](const FBuilding&) { return true; }), Built);
		City.Days(1);
		TestEqual(TEXT("sumiram no prazo"), City.CountZoned([](const FBuilding&) { return true; }), 0);
		TestNotNull(TEXT("a usina ficou"), City.FindPublic(TEXT("usina")));
	});

	It(TEXT("os dados de utilidade são conferidos"), [this]()
	{
		const FString Services = ReadFixture(TEXT("servicos.json"));
		FServicesConfig Out;
		TArray<FString> Errors;
		const FString NoWater = MutateFixture(TEXT("utilidades.json"), [](const TSharedPtr<FJsonObject>& Root)
		{
			TArray<TSharedPtr<FJsonValue>> Items = Root->GetArrayField(TEXT("predios"));
			Items.RemoveAll([](const TSharedPtr<FJsonValue>& Item) { return Item->AsObject()->GetStringField(TEXT("servico")) == TEXT("agua"); });
			Root->SetArrayField(TEXT("predios"), Items);
		});
		TestFalse(TEXT("sem estação de água recusa"), FCityData::ParseServices(NoWater, Services, Out, Errors));
		TestTrue(TEXT("diz o que falta"), QuadraTest::AnyErrorContains(Errors, TEXT("falta um prédio de agua")));

		Errors.Reset();
		const FString WrongKind = MutateFixture(TEXT("utilidades.json"), [](const TSharedPtr<FJsonObject>& Root)
		{
			Root->GetArrayField(TEXT("predios"))[0]->AsObject()->SetStringField(TEXT("servico"), TEXT("policia"));
		});
		TestFalse(TEXT("polícia no arquivo de utilidade recusa"), FCityData::ParseServices(WrongKind, Services, Out, Errors));
		TestTrue(TEXT("aponta o campo"), QuadraTest::AnyErrorContains(Errors, TEXT("servico")));

		Errors.Reset();
		const FString Repeated = MutateFixture(TEXT("servicos.json"), [](const TSharedPtr<FJsonObject>& Root)
		{
			Root->GetArrayField(TEXT("predios"))[0]->AsObject()->SetStringField(TEXT("id"), TEXT("usina"));
		});
		TestFalse(TEXT("id repetido entre os arquivos recusa"), FCityData::ParseServices(ReadFixture(TEXT("utilidades.json")), Repeated, Out, Errors));
		TestTrue(TEXT("diz que repetiu"), QuadraTest::AnyErrorContains(Errors, TEXT("repetido")));
	});
}

BEGIN_DEFINE_SPEC(FQuadraServicesSpec, "Quadra.Sim.Services", QUADRA_TEST_FLAGS)
	FServiceCity City;

	/** Rua comprida, energia e água numa ponta, casas dos dois lados. */
	void Street()
	{
		City.Start();
		City.Road(FVector2D(-380, 0), FVector2D(380, 0));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(-360, 6), FVector2D(-360, -6));
	}
END_DEFINE_SPEC(FQuadraServicesSpec)

void FQuadraServicesSpec::Define()
{
	BeforeEach([this]()
	{
		City.Data = QuadraTest::LoadFixture(*this);
		// Usina folgada: estes testes são da cobertura por raio.
		City.Data.Services.Types[City.Data.Services.FindType(TEXT("usina"))].Capacity = 100000.0;
		City.Data.Services.Types[City.Data.Services.FindType(TEXT("estacao_agua"))].Capacity = 100000.0;
	});
	AfterEach([this]() { City.Sim.Reset(); });

	It(TEXT("o raio cobre e não cobre na borda certa"), [this]()
	{
		FPublicBuildingType& Police = City.Data.Services.Types[City.Data.Services.FindType(TEXT("delegacia"))];
		Police.RadiusM = 150.0;
		Police.Capacity = 100000.0;
		Street();
		TestTrue(TEXT("pôs a delegacia"), City.Place(FVector2D(100, 6), TEXT("delegacia")));
		City.Paint(FVector2D(-390, -50), FVector2D(390, 50));
		City.Grow();
		const FBuilding* Station = City.FindPublic(TEXT("delegacia"));
		if (!TestNotNull(TEXT("delegacia"), Station))
		{
			return;
		}
		const int32 Police_ = static_cast<int32>(EServiceKind::Police);
		int32 Inside = 0, Outside = 0, Wrong = 0;
		City.ForEachZoned([&](int32, const FBuilding& B)
		{
			const bool bInside = FVector2D::Distance(B.Center, Station->Center) <= 150.0;
			Inside += bInside ? 1 : 0;
			Outside += bInside ? 0 : 1;
			Wrong += bInside != B.HasCoverage(Police_) ? 1 : 0;
		});
		TestTrue(FString::Printf(TEXT("tem prédio dentro (%d) e fora (%d)"), Inside, Outside), Inside > 0 && Outside > 0);
		TestEqual(TEXT("coberto exatamente quem está no raio"), Wrong, 0);
		TestEqual(TEXT("nenhum bombeiro sem quartel"), City.CountZoned([](const FBuilding& B) { return B.HasCoverage(static_cast<int32>(EServiceKind::Fire)); }), 0);
	});

	It(TEXT("a capacidade do serviço é respeitada, do mais perto para o mais longe"), [this]()
	{
		FPublicBuildingType& Health = City.Data.Services.Types[City.Data.Services.FindType(TEXT("posto_saude"))];
		Health.RadiusM = 300.0;
		Health.Capacity = 5.0;
		Street();
		TestTrue(TEXT("pôs o posto"), City.Place(FVector2D(100, 6), TEXT("posto_saude")));
		City.Paint(FVector2D(-390, -50), FVector2D(390, 50));
		City.Grow();
		const FBuilding* Post = City.FindPublic(TEXT("posto_saude"));
		if (!TestNotNull(TEXT("posto"), Post))
		{
			return;
		}
		const int32 Kind = static_cast<int32>(EServiceKind::Health);
		double FarthestCovered = 0.0;
		double NearestLeft = TNumericLimits<double>::Max();
		City.ForEachZoned([&](int32, const FBuilding& B)
		{
			const double Distance = FVector2D::Distance(B.Center, Post->Center);
			if (B.HasCoverage(Kind))
			{
				FarthestCovered = FMath::Max(FarthestCovered, Distance);
			}
			else if (Distance <= 300.0)
			{
				NearestLeft = FMath::Min(NearestLeft, Distance);
			}
		});
		TestEqual(TEXT("cinco cobertos"), City.CountZoned([Kind](const FBuilding& B) { return B.HasCoverage(Kind); }), 5);
		TestTrue(TEXT("ficou gente no raio sem atendimento"), NearestLeft < TNumericLimits<double>::Max());
		TestTrue(FString::Printf(TEXT("os cobertos são os mais perto (%.1f <= %.1f)"), FarthestCovered, NearestLeft), FarthestCovered <= NearestLeft);
		const FServiceTotals& Totals = City.Sim->GetServices().GetTotals(EServiceKind::Health);
		TestEqual(TEXT("total usado"), Totals.Used, 5.0);
		TestTrue(TEXT("pedido maior que a capacidade"), Totals.Demand > Totals.Capacity);
	});

	It(TEXT("prédio público precisa de estrada e de lugar livre"), [this]()
	{
		Street();
		AddExpectedMessage(TEXT("recusado"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 2);
		TestFalse(TEXT("no meio do nada não"), City.Place(FVector2D(0, 300), TEXT("delegacia")));
		TestFalse(TEXT("em cima da usina não"), City.Place(FVector2D(-360, 6), TEXT("delegacia")));
		const int64 Money = City.Sim->GetMoney();
		TestTrue(TEXT("na beira da rua sim"), City.Place(FVector2D(0, 6), TEXT("delegacia")));
		const FPublicBuildingType& Type = City.Data.Services.Types[City.Data.Services.FindType(TEXT("delegacia"))];
		TestEqual(TEXT("cobrou o custo"), City.Sim->GetMoney(), Money - Type.Cost);
	});

	It(TEXT("o atendimento de uma cidade grande cabe num quadro"), [this]()
	{
		City.Data.Services = QuadraTest::LoadFixture(*this).Services;
		City.Data.Economy.BuildingsPerDayAtFullDemand = 0.0;
		City.Start();
		for (int32 Axis = 0; Axis < 2; ++Axis)
		{
			for (int32 i = -5; i <= 5; ++i)
			{
				City.Road(Axis == 0 ? FVector2D(-400, i * 80) : FVector2D(i * 80, -400), Axis == 0 ? FVector2D(400, i * 80) : FVector2D(i * 80, 400));
			}
		}
		int32 Plants = 0;
		for (int32 Row = -4; Row <= 4; Row += 2)
		{
			for (int32 Column = -5; Column <= 4; Column += 2)
			{
				Plants += City.Place(FVector2D(Column * 80 + 40, Row * 80 + 6), TEXT("usina")) ? 1 : 0;
				Plants += City.Place(FVector2D(Column * 80 + 40, Row * 80 - 6), TEXT("estacao_agua")) ? 1 : 0;
			}
		}
		City.Paint(FVector2D(-410, -410), FVector2D(410, 410));
		City.Grow(20000);
		const int32 Buildings = City.Sim->GetBuildings().Num();
		TArray<double> Times;
		for (int32 i = 0; i < 10; ++i)
		{
			const double Start = FPlatformTime::Seconds();
			City.Sim->RefreshServices();
			Times.Add((FPlatformTime::Seconds() - Start) * 1000.0);
		}
		Times.Sort();
		AddInfo(FString::Printf(TEXT("atendimento com %d prédios e %d usinas/estações: mediana %.2f ms, pior %.2f ms"), Buildings, Plants, Times[5], Times.Last()));
		TestTrue(FString::Printf(TEXT("mediana %.2f ms"), Times[5]), Times[5] < 8.0);
	});

	It(TEXT("cabe na beira da avenida também"), [this]()
	{
		City.Start();
		FRoadRequest Request;
		Request.From = FVector2D(-160, 0);
		Request.To = FVector2D(160, 0);
		Request.Type = City.Data.Roads.FindType(TEXT("avenida"));
		City.Run(MakeUnique<FCmdBuildRoad>(Request));
		City.Road(FVector2D(-80, -160), FVector2D(-80, 160));
		// Longe da esquina: perto dela o fundo do quarteirão é da transversal, que fica mais perto.
		TestTrue(TEXT("usina na avenida"), City.Place(FVector2D(-140, 12), TEXT("usina")));
	});

	It(TEXT("o pincel de zona passa por cima do prédio público"), [this]()
	{
		Street();
		City.Paint(FVector2D(-390, 0.1), FVector2D(390, 50));
		TestTrue(TEXT("pôs a delegacia em zona pintada"), City.Place(FVector2D(0, 6), TEXT("delegacia")));
		const FBuilding* Station = City.FindPublic(TEXT("delegacia"));
		if (!TestNotNull(TEXT("delegacia"), Station))
		{
			return;
		}
		bool bCellsClear = true;
		for (const int32 Cell : Station->Cells)
		{
			bCellsClear &= City.Sim->GetZones().GetCell(Cell).Zone == INDEX_NONE;
		}
		TestTrue(TEXT("as células perderam a zona"), bCellsClear);
		City.Paint(FVector2D(-390, 0.1), FVector2D(390, 50), 1);
		City.Paint(FVector2D(-390, 0.1), FVector2D(390, 50), INDEX_NONE);
		TestNotNull(TEXT("continua de pé"), City.FindPublic(TEXT("delegacia")));
		TArray<FString> Problems = City.Sim->GetBuildings().Validate(City.Sim->GetZones());
		Problems.Append(City.Sim->GetZones().Validate(City.Sim->GetRoads(), City.Data));
		TestTrue(FString::Printf(TEXT("tudo são (%s)"), *FString::Join(Problems, TEXT(" | "))), Problems.Num() == 0);
	});

	It(TEXT("manutenção entra no orçamento e demolir devolve parte"), [this]()
	{
		Street();
		TestTrue(TEXT("pôs o quartel"), City.Place(FVector2D(0, 6), TEXT("bombeiros")));
		double Expected = 0.0;
		for (const TCHAR* Id : { TEXT("usina"), TEXT("estacao_agua"), TEXT("bombeiros") })
		{
			Expected += City.Data.Services.Types[City.Data.Services.FindType(Id)].UpkeepPerMonth;
		}
		TestEqual(TEXT("manutenção dos serviços projetada"), City.Sim->GetEconomy().GetProjection().ServiceUpkeep, FMath::RoundToInt64(Expected));
		TestEqual(TEXT("prédio público não é moradia"), City.Sim->GetEconomy().GetStats().Households, int64(0));

		int32 Index = INDEX_NONE;
		const int32 Type = City.Data.Services.FindType(TEXT("bombeiros"));
		City.Sim->GetBuildings().ForEach([&](int32 I, const FBuilding& B) { Index = B.PublicType == Type ? I : Index; });
		const int64 Money = City.Sim->GetMoney();
		City.Run(MakeUnique<FCmdDemolishPublicBuilding>(Index));
		TestNull(TEXT("sumiu"), City.FindPublic(TEXT("bombeiros")));
		TestEqual(TEXT("reembolso"), City.Sim->GetMoney() - Money,
			FMath::RoundToInt64(City.Data.Services.Types[Type].Cost * City.Data.Roads.Rules.DemolishRefund));
	});

	It(TEXT("o atendimento é determinístico"), [this]()
	{
		auto Play = [this]()
		{
			Street();
			City.Place(FVector2D(0, 6), TEXT("delegacia"));
			City.Place(FVector2D(200, -6), TEXT("coleta_lixo"));
			City.Paint(FVector2D(-390, -50), FVector2D(390, 50));
			City.Grow();
			City.Days(15);
			return City.Sim->ComputeStateHash();
		};
		const uint32 First = Play();
		TestEqual(TEXT("duas rodadas"), Play(), First);
	});
}

#endif
