#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySimulation.h"
#include "EconomyCommands.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "ZoneCommands.h"

namespace
{
	/** Partida de teste com os atalhos de estrada, zona, serviço e dias. */
	struct FProgressCity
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

		bool Road(const FVector2D& From, const FVector2D& To, const TCHAR* Type = TEXT("rua"))
		{
			FRoadRequest Request;
			Request.From = From;
			Request.To = To;
			Request.Type = Data.Roads.FindType(Type);
			const int64 Applied = Sim->GetAppliedCount();
			Run(MakeUnique<FCmdBuildRoad>(Request));
			return Sim->GetAppliedCount() > Applied;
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

		/** Níveis dos prédios de zona, do menor ao maior. */
		TPair<int32, int32> LevelRange() const
		{
			int32 Min = 100;
			int32 Max = 0;
			Sim->GetBuildings().ForEach([&](int32, const FBuilding& B)
			{
				if (!B.IsPublic())
				{
					const int32 Level = Data.Buildings.Types[B.Type].Level;
					Min = FMath::Min(Min, Level);
					Max = FMath::Max(Max, Level);
				}
			});
			return { Min, Max };
		}
	};

	const TCHAR* TwoMilestones = TEXT(R"({
		"marcos": [
			{ "id": "vila", "nome": "Vila", "populacao": 0, "libera": ["rua", "rua_mao_unica", "expressa", "rampa", "calcadao", "usina", "estacao_agua", "bombeiros", "posto_saude", "coleta_lixo", "heliporto", "estacao_trem", "porto", "aeroporto"] },
			{ "id": "bairro", "nome": "Bairro", "populacao": 500, "libera": ["avenida", "delegacia"] }
		]
	})");
}

BEGIN_DEFINE_SPEC(FQuadraProgressionSpec, "Quadra.Sim.Progression", QUADRA_TEST_FLAGS)
	FProgressCity City;

	void UseMilestones(const TCHAR* Text)
	{
		TArray<FString> Errors;
		TestTrue(TEXT("marcos de teste lidos"), FCityData::ParseProgression(Text, City.Data.Roads, City.Data.Services, City.Data.Progression, Errors));
		// O desbloqueio (M14) é montado dos marcos na carga: com marcos novos, monta de novo.
		TestTrue(TEXT("desbloqueio remontado"), FUnlocksConfig::Build(FString(), City.Data, City.Data.Unlocks, Errors));
		for (const FString& Error : Errors)
		{
			AddError(Error);
		}
	}

	bool Refused(const TCHAR* Text)
	{
		FProgressionConfig Out;
		TArray<FString> Errors;
		const bool bOk = FCityData::ParseProgression(Text, City.Data.Roads, City.Data.Services, Out, Errors);
		return !bOk && Errors.Num() > 0;
	}
END_DEFINE_SPEC(FQuadraProgressionSpec)

void FQuadraProgressionSpec::Define()
{
	BeforeEach([this]() { City.Data = QuadraTest::LoadFixture(*this); });
	AfterEach([this]() { City.Sim.Reset(); });

	It(TEXT("o marco libera exatamente no limite"), [this]()
	{
		UseMilestones(TwoMilestones);
		City.Start();
		AddExpectedMessage(TEXT("recusado"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 2);
		TestFalse(TEXT("avenida bloqueada no começo"), City.Road(FVector2D(-160, 0), FVector2D(160, 0), TEXT("avenida")));
		TestTrue(TEXT("o motivo cita o marco"), City.Sim->GetRecentCommands().Last().Text.Contains(TEXT("Bairro (500 habitantes)")));
		City.Sim->ReachPopulation(499);
		TestEqual(TEXT("499 não basta"), City.Sim->GetProgression().GetReached(), 0);
		TestFalse(TEXT("ainda bloqueada"), City.Road(FVector2D(-160, 0), FVector2D(160, 0), TEXT("avenida")));
		City.Sim->ReachPopulation(500);
		TestEqual(TEXT("500 alcança"), City.Sim->GetProgression().GetReached(), 1);
		TestTrue(TEXT("avenida liberada"), City.Road(FVector2D(-160, 0), FVector2D(160, 0), TEXT("avenida")));
		TestEqual(TEXT("não há próximo marco"), City.Sim->GetProgression().GetNext(City.Data), int32(INDEX_NONE));
	});

	It(TEXT("a população de verdade alcança o marco, e ele não volta"), [this]()
	{
		// Um bairro de uma rua só chega a uns 300 moradores: marco em 200.
		UseMilestones(*FString(TwoMilestones).Replace(TEXT("\"populacao\": 500"), TEXT("\"populacao\": 200")));
		City.Data.Economy.BuildingsPerDayAtFullDemand = 0.0;
		City.Start();
		City.Road(FVector2D(-160, 0), FVector2D(160, 0));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(0, 6), FVector2D(0, -6));
		City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, -50), FVector2D(170, 50)), 0));
		City.Run(MakeUnique<FCmdGrowBuildings>(200, 0));
		City.Run(MakeUnique<FCmdAddResidents>(100000));
		const int64 Residents = City.Sim->GetPopulation();
		TestTrue(FString::Printf(TEXT("cidade com 200 ou mais (%lld)"), Residents), Residents >= 200);
		TestEqual(TEXT("alcançou o Bairro"), City.Sim->GetProgression().GetReached(), 1);
		// Todo mundo sai: a cidade encolhe, mas o que liberou fica.
		City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, -50), FVector2D(170, 50)), INDEX_NONE));
		TestEqual(TEXT("cidade vazia"), City.Sim->GetPopulation(), int64(0));
		TestTrue(TEXT("avenida continua liberada"), City.Sim->GetProgression().IsRoadUnlocked(City.Data, City.Data.Roads.FindType(TEXT("avenida"))));
	});

	It(TEXT("prédio público bloqueado é recusado"), [this]()
	{
		UseMilestones(TwoMilestones);
		City.Start();
		City.Road(FVector2D(-160, 0), FVector2D(160, 0));
		AddExpectedMessage(TEXT("recusado"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		TestFalse(TEXT("delegacia bloqueada"), City.Place(FVector2D(0, 6), TEXT("delegacia")));
		TestTrue(TEXT("bombeiros liberado"), City.Place(FVector2D(0, 6), TEXT("bombeiros")));
	});

	It(TEXT("os dados do progressao.json são conferidos"), [this]()
	{
		TestTrue(TEXT("tipo sem marco"), Refused(TEXT(R"({ "marcos": [ { "id": "v", "nome": "V", "populacao": 0, "libera": ["rua", "usina", "estacao_agua"] } ] })")));
		TestTrue(TEXT("id desconhecido"), Refused(TEXT(R"({ "marcos": [ { "id": "v", "nome": "V", "populacao": 0, "libera": ["rua", "avenida", "usina", "estacao_agua", "delegacia", "bombeiros", "posto_saude", "coleta_lixo", "teleferico"] } ] })")));
		TestTrue(TEXT("população fora de ordem"), Refused(TEXT(R"({ "marcos": [
			{ "id": "a", "nome": "A", "populacao": 0, "libera": ["rua", "usina", "estacao_agua"] },
			{ "id": "b", "nome": "B", "populacao": 900, "libera": ["avenida", "delegacia"] },
			{ "id": "c", "nome": "C", "populacao": 300, "libera": ["bombeiros", "posto_saude", "coleta_lixo"] } ] })")));
		TestTrue(TEXT("começo sem energia"), Refused(TEXT(R"({ "marcos": [
			{ "id": "a", "nome": "A", "populacao": 0, "libera": ["rua", "estacao_agua"] },
			{ "id": "b", "nome": "B", "populacao": 10, "libera": ["usina", "avenida", "delegacia", "bombeiros", "posto_saude", "coleta_lixo"] } ] })")));
		TestTrue(TEXT("liberado duas vezes"), Refused(TEXT(R"({ "marcos": [
			{ "id": "a", "nome": "A", "populacao": 0, "libera": ["rua", "usina", "estacao_agua", "avenida", "delegacia", "bombeiros", "posto_saude", "coleta_lixo"] },
			{ "id": "b", "nome": "B", "populacao": 10, "libera": ["avenida"] } ] })")));
	});
}

BEGIN_DEFINE_SPEC(FQuadraLandValueSpec, "Quadra.Sim.LandValue", QUADRA_TEST_FLAGS)
	FProgressCity City;

	void ExpectLevels(const FString& What, int32 Min, int32 Max)
	{
		const TPair<int32, int32> Range = City.LevelRange();
		TestTrue(FString::Printf(TEXT("%s (níveis de %d a %d)"), *What, Range.Key, Range.Value), Range.Key == Min && Range.Value == Max);
	}
END_DEFINE_SPEC(FQuadraLandValueSpec)

void FQuadraLandValueSpec::Define()
{
	BeforeEach([this]() { City.Data = QuadraTest::LoadFixture(*this); });
	AfterEach([this]() { City.Sim.Reset(); });

	It(TEXT("a poluição espalha e decai como a fórmula"), [this]()
	{
		FLandValueGrid Grid;
		Grid.Reset(City.Data);
		const int32 N = Grid.GetSize();
		TestTrue(TEXT("grade com pelo menos 5 x 5"), N >= 5);
		const int32 Center = Grid.CellIndex(N / 2, N / 2);
		Grid.AddPollution(Center, 100.0);
		Grid.DecayAndSpread(City.Data);
		const double D = City.Data.LandValue.DecayPerDay;
		const double S = City.Data.LandValue.SpreadPerDay;
		TestEqual(TEXT("o centro fica com o que sobra"), Grid.GetPollution(Center), 100.0 * (1.0 - D) * (1.0 - S), 1e-9);
		TestEqual(TEXT("cada vizinho recebe um quarto do que espalhou"), Grid.GetPollution(Grid.CellIndex(N / 2 + 1, N / 2)), 100.0 * (1.0 - D) * S * 0.25, 1e-9);
		TestEqual(TEXT("a diagonal ainda nada"), Grid.GetPollution(Grid.CellIndex(N / 2 + 1, N / 2 + 1)), 0.0, 1e-12);
		double Total = 0.0;
		for (int32 Cell = 0; Cell < N * N; ++Cell)
		{
			Total += Grid.GetPollution(Cell);
		}
		TestEqual(TEXT("espalhar não cria nem some poluição; só o decaimento tira"), Total, 100.0 * (1.0 - D), 1e-9);

		City.Data.LandValue.SpreadPerDay = 0.0;
		FLandValueGrid Still;
		Still.Reset(City.Data);
		Still.AddPollution(Center, 100.0);
		for (int32 Day = 0; Day < 5; ++Day)
		{
			Still.DecayAndSpread(City.Data);
		}
		TestEqual(TEXT("sem espalhar, cinco dias de decaimento"), Still.GetPollution(Center), 100.0 * FMath::Pow(1.0 - D, 5.0), 1e-9);
	});

	It(TEXT("o valor sobe com serviço e cai com poluição"), [this]()
	{
		FLandValueGrid Grid;
		Grid.Reset(City.Data);
		const FLandValueConfig& L = City.Data.LandValue;
		FBuilding Building;
		Building.Center = FVector2D(10, 10);
		TestEqual(TEXT("sem nada, o valor base"), Grid.BuildingValue(Building, City.Data), L.BaseValue, 1e-9);
		Building.Coverage = 1u << static_cast<int32>(EServiceKind::Police);
		TestEqual(TEXT("com polícia"), Grid.BuildingValue(Building, City.Data), L.BaseValue + L.ServiceValue[static_cast<int32>(EServiceKind::Police)], 1e-9);
		Grid.AddPollution(Grid.CellOf(Building.Center), 2.0);
		TestEqual(TEXT("com polícia e poluição"), Grid.BuildingValue(Building, City.Data),
			L.BaseValue + L.ServiceValue[static_cast<int32>(EServiceKind::Police)] - 2.0 * L.ValuePerPollution, 1e-9);
		Grid.AddPollution(Grid.CellOf(Building.Center), 1000.0);
		TestEqual(TEXT("nunca abaixo de zero"), Grid.BuildingValue(Building, City.Data), 0.0, 1e-9);
	});

	It(TEXT("a indústria polui e derruba o valor ao lado"), [this]()
	{
		City.Data.Economy.BuildingsPerDayAtFullDemand = 0.0;
		City.Start();
		City.Road(FVector2D(-160, 0), FVector2D(160, 0));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(-150, 6), FVector2D(-150, -6));
		City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(0, -50), FVector2D(170, 50)), 2));
		City.Run(MakeUnique<FCmdGrowBuildings>(200, 2));
		City.Days(5);
		const FLandValueGrid& Grid = City.Sim->GetLandValue();
		TestTrue(FString::Printf(TEXT("poluição perto da indústria (%.2f)"), Grid.PollutionAt(FVector2D(80, 20))), Grid.PollutionAt(FVector2D(80, 20)) > 0.0);
		TestTrue(TEXT("espalhou para o outro lado da rua (oeste)"), Grid.PollutionAt(FVector2D(-40, 20)) > 0.0);
		TestTrue(TEXT("valor ao lado abaixo da base"), Grid.ValueAt(FVector2D(80, 20)) < City.Data.LandValue.BaseValue);
	});

	It(TEXT("o prédio sobe e desce de nível nos prazos"), [this]()
	{
		City.Data.Economy.BuildingsPerDayAtFullDemand = 0.0;
		// Desde o M14 a casa só sobe com demanda da classe dela; aqui não há emprego nenhum, então o desemprego não pesa.
		City.Data.Economy.UnemploymentWeight = 0.0;
		City.Start();
		City.Road(FVector2D(-80, 0), FVector2D(80, 0));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(-70, 6), FVector2D(-70, -6));
		// Cada serviço vai no primeiro lugar livre da rua; as tentativas em cima de outro são recusadas.
		AddExpectedMessage(TEXT("recusado"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);
		for (const TCHAR* Id : { TEXT("delegacia"), TEXT("bombeiros"), TEXT("posto_saude"), TEXT("coleta_lixo") })
		{
			bool bPlaced = false;
			for (int32 Try = 0; Try < 16 && !bPlaced; ++Try)
			{
				bPlaced = City.Place(FVector2D(-40 + (Try % 8) * 16.0, Try < 8 ? -6.0 : 6.0), Id);
			}
			TestTrue(FString::Printf(TEXT("pôs %s"), Id), bPlaced);
		}
		City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-90, 0.1), FVector2D(90, 50)), 0));
		City.Run(MakeUnique<FCmdGrowBuildings>(100, 0));
		const FLandValueConfig& L = City.Data.LandValue;
		TestEqual(TEXT("começa tudo no nível 1"), City.LevelRange().Value, 1);
		City.Days(L.DaysToLevelUp - 1);
		TestEqual(FString::Printf(TEXT("nível 1 em %d dias"), L.DaysToLevelUp - 1), City.LevelRange().Value, 1);
		City.Days(1);
		ExpectLevels(FString::Printf(TEXT("tudo no nível 2 no dia %d"), L.DaysToLevelUp), 2, 2);

		// Tira os serviços: o valor cai abaixo do mínimo do nível 2.
		TArray<int32> Public;
		City.Sim->GetBuildings().ForEach([&](int32 Index, const FBuilding& B)
		{
			if (B.IsPublic() && !IsUtility(City.Data.Services.Types[B.PublicType].Service))
			{
				Public.Add(Index);
			}
		});
		for (const int32 Index : Public)
		{
			City.Run(MakeUnique<FCmdDemolishPublicBuilding>(Index));
		}
		City.Days(L.DaysToLevelDown - 1);
		ExpectLevels(FString::Printf(TEXT("ainda nível 2 em %d dias"), L.DaysToLevelDown - 1), 2, 2);
		City.Days(1);
		ExpectLevels(FString::Printf(TEXT("de volta ao nível 1 no dia %d"), L.DaysToLevelDown), 1, 1);
		TestTrue(TEXT("subidas e descidas contadas"), City.Sim->GetLandValue().GetLevelUps() > 0 && City.Sim->GetLandValue().GetLevelDowns() > 0);
	});
}

#endif
