#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BankCommands.h"
#include "BuildingSet.h"
#include "CitySave.h"
#include "Economy.h"
#include "CitySimulation.h"
#include "CivicCommands.h"
#include "EconomyCommands.h"
#include "PoliticsCommands.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "Traffic.h"
#include "Unlocks.h"
#include "ZoneCommands.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
	/** Partida de teste do M18: dados de teste com prefeitura, banco, pedágio e condomínio ligados. */
	struct FCivicCity
	{
		FCityData Data;
		TUniquePtr<FCitySimulation> Sim;

		void Prepare(FAutomationTestBase& Test, bool bRealData = false)
		{
			if (bRealData)
			{
				TArray<FString> Errors;
				if (!FCityData::LoadFromDirectory(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")), Data, Errors))
				{
					Test.AddError(FString::Join(Errors, TEXT(" | ")));
				}
			}
			else
			{
				Data = QuadraTest::LoadFixture(Test);
				FPublicBuildingType& Hall = Data.Services.Types.AddDefaulted_GetRef();
				Hall.Id = TEXT("prefeitura");
				Hall.Name = TEXT("Prefeitura");
				Hall.Service = EServiceKind::Civic;
				Hall.WidthCells = 3;
				Hall.DepthCells = 3;
				Hall.Capacity = 1.0;
				Hall.RadiusM = 8.0;
				Data.Economy.LoanOptions = { { 100000, 12, 0.01 }, { 500000, 60, 0.02 } };
				Data.Economy.MaxLoans = 2;
				Data.Traffic.Toll.bEnabled = true;
			}
			Data.Economy.BuildingsPerDayAtFullDemand = 0.0;
		}

		void Start()
		{
			Sim = MakeUnique<FCitySimulation>();
			Sim->StartNew(Data);
			Sim->AddMoney(1000000000);
		}

		bool Run(TUniquePtr<FCityCommand> Command)
		{
			const int64 Applied = Sim->GetAppliedCount();
			Sim->Enqueue(MoveTemp(Command));
			Sim->ApplyPendingCommands();
			return Sim->GetAppliedCount() > Applied;
		}

		bool Road(const FVector2D& From, const FVector2D& To, const TCHAR* Type = TEXT("rua"))
		{
			FRoadRequest Request;
			Request.From = From;
			Request.To = To;
			Request.Type = Data.Roads.FindType(Type);
			return Run(MakeUnique<FCmdBuildRoad>(Request));
		}

		void Days(int32 Count)
		{
			for (int32 i = 0; i < Count * Data.General.StepsPerDay; ++i)
			{
				Sim->Step();
			}
		}
	};
}

BEGIN_DEFINE_SPEC(FQuadraCivicSpec, "Quadra.Sim.Civic", QUADRA_TEST_FLAGS)
	FCivicCity City;
END_DEFINE_SPEC(FQuadraCivicSpec)

void FQuadraCivicSpec::Define()
{
	AfterEach([this]() { City.Sim.Reset(); });

	It(TEXT("a prefeitura funcionando libera as políticas, e fica liberado; save antigo já tinha tudo"), [this]()
	{
		City.Prepare(*this);
		TArray<FString> Errors;
		const FString Text = TEXT("{ \"itens\": [ { \"tipo\": \"recurso\", \"id\": \"politicas\", \"requisitos\": [ { \"predio\": \"prefeitura\" } ] } ] }");
		TestTrue(FString::Printf(TEXT("desbloqueios montam (%s)"), *FString::Join(Errors, TEXT(" | "))), FUnlocksConfig::Build(Text, City.Data, City.Data.Unlocks, Errors));
		City.Start();
		const int32 Feature = static_cast<int32>(EUnlockFeature::Policies);
		TestFalse(TEXT("sem prefeitura, políticas travadas"), City.Sim->IsUnlocked(EUnlockKind::Feature, Feature));
		TestFalse(TEXT("e o comando de política é recusado"), City.Sim->Preview(FCmdSetPolicy(0, true)).bOk);
		City.Road(FVector2D(-200, 0), FVector2D(200, 0));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(-180, -6), FVector2D(-140, -6));
		const int32 HallType = City.Data.Services.FindType(TEXT("prefeitura"));
		TestTrue(TEXT("prefeitura posta"), City.Run(MakeUnique<FCmdPlacePublicBuilding>(FVector2D(0, -6), HallType)));
		City.Days(2);
		TestTrue(TEXT("com a prefeitura funcionando, liberou"), City.Sim->IsUnlocked(EUnlockKind::Feature, Feature));
		// Trava liberado: demolir a prefeitura não tranca de novo.
		int32 Hall = INDEX_NONE;
		City.Sim->GetBuildings().ForEach([&](int32 Index, const FBuilding& B) { Hall = B.PublicType == HallType ? Index : Hall; });
		City.Sim->GetBuildingsMutable().Remove(Hall, City.Sim->GetZonesMutable());
		City.Days(1);
		TestTrue(TEXT("demolida, continua liberado"), City.Sim->IsUnlocked(EUnlockKind::Feature, Feature));

		// Save de antes do M18 (desbloqueios v1): quem já tinha continua tendo.
		FUnlocks Old;
		TArray<uint8> Bytes;
		FMemoryWriter Writer(Bytes);
		Old.SerializeSave(Writer, 1);
		FUnlocks Read;
		FMemoryReader Reader(Bytes);
		Read.SerializeSave(Reader, 1);
		FCitySimulation Fresh;
		Fresh.StartNew(City.Data);
		TestFalse(TEXT("partida nova: travado"), Fresh.IsUnlocked(EUnlockKind::Feature, Feature));
		TestTrue(TEXT("save antigo: liberado"), Read.IsUnlocked(EUnlockKind::Feature, Feature, Fresh));
	});

	It(TEXT("empréstimo: o dinheiro entra, a parcela sai todo mês com os juros, e acaba no prazo"), [this]()
	{
		City.Prepare(*this);
		City.Start();
		const int64 Before = City.Sim->GetMoney();
		TestTrue(TEXT("pegou"), City.Run(MakeUnique<FCmdTakeLoan>(0)));
		TestEqual(TEXT("o dinheiro entrou"), City.Sim->GetMoney() - Before, int64(100000));
		const int64 Payment = FEconomy::LoanPaymentOf(100000, 0.01, 12);
		AddInfo(FString::Printf(TEXT("parcela de 100.000 a 1%% em 12 meses: %lld"), Payment));
		TestEqual(TEXT("parcela da tabela Price (8.885)"), Payment, int64(8885));
		TestEqual(TEXT("a parcela está no mês"), City.Sim->GetEconomy().GetProjection().LoanPayment, Payment);
		TestTrue(TEXT("pega o segundo"), City.Run(MakeUnique<FCmdTakeLoan>(1)));
		TestFalse(TEXT("o terceiro passa do máximo"), City.Sim->Preview(FCmdTakeLoan(0)).bOk);
		// Um mês: os juros saem do que falta, o resto amortiza.
		FEconomy Economy = City.Sim->GetEconomy();
		int64 Money = 0;
		Economy.CloseMonthForTests(Money, FDateTime(2031, 3, 1));
		TestEqual(TEXT("depois de um mês, falta 100.000 + 1% - parcela"), Economy.GetLoans()[0].Remaining, 100000.0 * 1.01 - Payment, 0.5);
		for (int32 m = 0; m < 11; ++m)
		{
			Economy.CloseMonthForTests(Money, FDateTime(2031, 4, 1));
		}
		TestEqual(TEXT("doze meses: o primeiro acabou, sobra o segundo"), Economy.GetLoans().Num(), 1);
		// Quitar custa o que falta.
		const int64 Left = FMath::CeilToInt64(City.Sim->GetEconomy().GetLoans()[1].Remaining);
		const int64 MoneyBefore = City.Sim->GetMoney();
		TestTrue(TEXT("quita o segundo"), City.Run(MakeUnique<FCmdRepayLoan>(1)));
		TestEqual(TEXT("quitar custou o que faltava"), MoneyBefore - City.Sim->GetMoney(), Left);
	});

	It(TEXT("abrir a economia de um save antigo por cima de uma partida não herda nada dela (empréstimo, pedágio, faixas, ônibus)"), [this]()
	{
		City.Prepare(*this);
		City.Start();
		// A partida de agora: empréstimo, imposto de condomínio e faixa por educação mexidos.
		City.Run(MakeUnique<FCmdTakeLoan>(0));
		FEconomy Playing = City.Sim->GetEconomy();
		Playing.SetCondoTax(37);
		Playing.SetEduBracketTax(2, 9);
		Playing.SetTolls(55.0);
		Playing.SetTransit(123.0, 4);
		TestEqual(TEXT("a partida tem empréstimo"), Playing.GetLoans().Num(), 1);
		// Uma economia limpa gravada no formato de cada versão antiga, lida por cima da partida.
		const FEconomy Clean = FEconomy();
		for (const int32 Version : { 5, 6, 7 })
		{
			FEconomy Source = Clean;
			Source.Reset(City.Data, FDateTime(2031, 1, 1));
			TArray<uint8> Bytes;
			FMemoryWriter Writer(Bytes);
			Source.SerializeSave(Writer, Version);
			FEconomy Read = Playing;
			FMemoryReader Reader(Bytes);
			Read.SerializeSave(Reader, Version);
			const FString V = FString::Printf(TEXT("formato %d: "), Version);
			TestEqual(V + TEXT("sem empréstimo"), Read.GetLoans().Num(), 0);
			TestEqual(V + TEXT("imposto do condomínio no padrão"), Read.GetExtras().CondoTax, FEconomyExtras().CondoTax);
			TestEqual(V + TEXT("pedágio zerado"), Read.GetTollPerDay(), 0.0);
			if (Version < 7)
			{
				TestEqual(V + TEXT("faixa por educação no padrão"), Read.GetExtras().EduBrackets[2], 0);
			}
			if (Version < 6)
			{
				TestEqual(V + TEXT("sem tarifa de ônibus herdada"), Read.GetTransitFarePerDay(), 0.0);
			}
		}
	});

	It(TEXT("pedágio: a rota paga só quando o tempo de quem dirige vale mais que a volta"), [this]()
	{
		City.Prepare(*this);
		City.Data.Traffic.Toll.Tariff[static_cast<int32>(EVehicleClass::Car)] = 1.0;
		City.Data.Traffic.ValueOfTimePerHour = 30.0;
		City.Start();
		// Reta com pedágio no trecho do meio (entre x = -200 e 200); a volta por baixo é bem mais longa e livre.
		City.Road(FVector2D(-296, 0), FVector2D(296, 0));
		City.Road(FVector2D(-200, 0), FVector2D(-200, 40));
		City.Road(FVector2D(200, 0), FVector2D(200, 40));
		City.Road(FVector2D(-296, 0), FVector2D(-296, -360));
		City.Road(FVector2D(-296, -360), FVector2D(296, -360));
		City.Road(FVector2D(296, -360), FVector2D(296, 0));
		TestTrue(TEXT("cabine posta"), City.Run(MakeUnique<FCmdToggleToll>(FVector2D(0, 2))));
		TestEqual(TEXT("uma cabine"), City.Sim->GetTraffic().GetBooths().Num(), 1);
		const FRoadGraph& Roads = City.Sim->GetRoads();
		double FromAlong = 0.0, ToAlong = 0.0;
		const FRoadEdgeId From = Roads.FindNearestEdge(FVector2D(-250, 1), 6.0, &FromAlong);
		const FRoadEdgeId To = Roads.FindNearestEdge(FVector2D(250, 1), 6.0, &ToAlong);
		auto PaysToll = [&](int32 TimeClass)
		{
			const FTrafficRoute Route = City.Sim->GetTrafficMutable().FindRoute(Roads, City.Data, From, FromAlong, To, ToAlong, INDEX_NONE, EVehicleClass::Car, TimeClass);
			bool bToll = false;
			for (const FDirectedEdge& Step : Route.Steps)
			{
				bToll |= City.Sim->GetTraffic().GetBooths().Contains(Step.Edge.Index);
			}
			return bToll;
		};
		TestFalse(TEXT("a baixa dá a volta"), PaysToll(0));
		TestFalse(TEXT("a média também (o pedágio vale 2 minutos dela, a volta custa um e meio)"), PaysToll(1));
		TestTrue(TEXT("a alta paga para ganhar um minuto"), PaysToll(2));
		TestTrue(TEXT("clicar de novo tira"), City.Run(MakeUnique<FCmdToggleToll>(FVector2D(0, 2))));
		TestEqual(TEXT("sem cabine"), City.Sim->GetTraffic().GetBooths().Num(), 0);
	});

	It(TEXT("a cabine atende um tanto por segundo: o resto faz fila, e a tarifa entra no mês"), [this]()
	{
		City.Prepare(*this);
		City.Data.Traffic.Toll.ThroughputPerS = 0.5;
		City.Data.Traffic.MaxWaitS = 600.0;
		City.Start();
		City.Road(FVector2D(-296, 0), FVector2D(296, 0));
		City.Run(MakeUnique<FCmdToggleToll>(FVector2D(0, 2)));
		const FRoadGraph& Roads = City.Sim->GetRoads();
		double FromAlong = 0.0, ToAlong = 0.0;
		const FRoadEdgeId From = Roads.FindNearestEdge(FVector2D(-280, 1), 6.0, &FromAlong);
		const FRoadEdgeId To = Roads.FindNearestEdge(FVector2D(280, 1), 6.0, &ToAlong);
		int32 Spawned = 0;
		double MaxHold = 0.0;
		int32 MaxQueue = 0;
		for (int32 Step = 0; Step < 1200; ++Step)
		{
			if (Step % 10 == 0 && Spawned < 30)
			{
				Spawned += City.Sim->GetTrafficMutable().Spawn(Roads, City.Data, From, FromAlong, To, ToAlong, ETripKind::Test) != INDEX_NONE ? 1 : 0;
			}
			City.Sim->Step();
			// A fila: parados atrás de quem paga (na cabine, quem paga é o único com espera marcada).
			int32 Queue = 0;
			for (int32 Slot = 0; Slot < City.Sim->GetTraffic().GetSlotCount(); ++Slot)
			{
				if (City.Sim->GetTraffic().IsAlive(Slot))
				{
					MaxHold = FMath::Max(MaxHold, City.Sim->GetTraffic().GetHoldLeft(Slot));
					Queue += City.Sim->GetTraffic().GetView(Slot).SpeedMs < 0.5 && City.Sim->GetTraffic().GetHoldLeft(Slot) <= 0.0 ? 1 : 0;
				}
			}
			MaxQueue = FMath::Max(MaxQueue, Queue);
		}
		const FTrafficSystem::FTollBooth& Booth = City.Sim->GetTraffic().GetBooths().CreateConstIterator().Value();
		const double Seconds = 1200 * City.Data.General.StepSeconds;
		AddInfo(FString::Printf(TEXT("%d saíram, %lld passaram na cabine em %.0f s; espera na cabine %.1f s; fila maior %d; recebido %.0f"), Spawned, Booth.Passages, Seconds, MaxHold, MaxQueue,
			City.Sim->GetTraffic().GetTollTotal()));
		TestTrue(TEXT("a cabine não passa do que atende"), Booth.Passages <= FMath::FloorToInt64(Seconds * 0.5) + 1);
		TestTrue(TEXT("a cabine segura cada um o tempo dela (2 s)"), MaxHold >= 1.9);
		TestTrue(TEXT("e forma fila atrás"), MaxQueue >= 3);
		TestEqual(TEXT("recebido = passagens x tarifa"), City.Sim->GetTraffic().GetTollTotal(), Booth.Passages * City.Data.Traffic.Toll.Tariff[0], 0.01);
		City.Sim->GetTrafficMutable().OnNewDay();
		City.Sim->GetEconomyMutable().SetTolls(City.Sim->GetTraffic().GetTollPerDay());
		City.Sim->RefreshEconomy();
		TestTrue(TEXT("a tarifa entra no mês"), City.Sim->GetEconomy().GetProjection().TollIncome > 0);
	});

	It(TEXT("condomínio: só média e alta nascem dentro, coberto sem delegacia, imposto da mensalidade no mês, rua de dentro sem passagem"), [this]()
	{
		City.Prepare(*this, true);
		City.Start();
		City.Sim->ReachPopulation(TNumericLimits<int32>::Max());
		City.Road(FVector2D(-296, 0), FVector2D(296, 0));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(-280, -6), FVector2D(-240, -6));
		const FBox2D Box(FVector2D(-100, 0.5), FVector2D(100, 60));
		TestTrue(TEXT("condomínio criado"), City.Run(MakeUnique<FCmdCreateCondo>(Box)));
		City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-300, 0.1), FVector2D(300, 50)), City.Data.Zones.FindType(TEXT("residencial"))));
		City.Run(MakeUnique<FCmdGrowBuildings>(200, City.Data.Zones.FindType(TEXT("residencial"))));
		City.Run(MakeUnique<FCmdAddResidents>(100000));
		City.Days(1);
		int32 Inside = 0, LowInside = 0, CoveredInside = 0;
		City.Sim->GetBuildings().ForEach([&](int32, const FBuilding& B)
		{
			if (!B.IsPublic() && Box.IsInside(B.Center))
			{
				++Inside;
				LowInside += B.Class == 0 ? 1 : 0;
				CoveredInside += B.HasCoverage(static_cast<int32>(EServiceKind::Police)) && B.HasCoverage(static_cast<int32>(EServiceKind::Garbage)) ? 1 : 0;
			}
		});
		AddInfo(FString::Printf(TEXT("dentro: %d casas, %d da baixa, %d cobertas; imposto do condomínio no mês %lld"), Inside, LowInside, CoveredInside,
			City.Sim->GetEconomy().GetProjection().CondoTaxIncome));
		TestTrue(TEXT("nasceram casas dentro"), Inside > 2);
		TestEqual(TEXT("nenhuma da baixa"), LowInside, 0);
		TestEqual(TEXT("todas cobertas de polícia e lixo sem prédio público"), CoveredInside, Inside);
		TestTrue(TEXT("o imposto da mensalidade entra no mês"), City.Sim->GetEconomy().GetProjection().CondoTaxIncome > 0);
		// Mensalidade abaixo do custo: perde a cobertura.
		City.Run(MakeUnique<FCmdSetCondoFee>(0, 1.0));
		int32 StillCovered = 0;
		City.Sim->GetBuildings().ForEach([&](int32, const FBuilding& B)
		{
			StillCovered += !B.IsPublic() && Box.IsInside(B.Center) && B.HasCoverage(static_cast<int32>(EServiceKind::Police)) ? 1 : 0;
		});
		TestEqual(TEXT("mensalidade que não paga a segurança, sem cobertura"), StillCovered, 0);

		// Rua de dentro: quem passa não corta caminho por ela.
		City.Road(FVector2D(-40, 0), FVector2D(-40, 48));
		City.Road(FVector2D(-40, 48), FVector2D(40, 48));
		City.Road(FVector2D(40, 48), FVector2D(40, 0));
		const FRoadGraph& Roads = City.Sim->GetRoads();
		int32 Private = 0;
		Roads.ForEachEdge([&](FRoadEdgeId Id, const FRoadEdge&) { Private += City.Sim->GetCondos().FindEdge(Roads, Id) != INDEX_NONE ? 1 : 0; });
		TestTrue(TEXT("há rua de dentro"), Private > 0);
		double FromAlong = 0.0, ToAlong = 0.0;
		const FRoadEdgeId From = Roads.FindNearestEdge(FVector2D(-280, 1), 6.0, &FromAlong);
		const FRoadEdgeId To = Roads.FindNearestEdge(FVector2D(280, 1), 6.0, &ToAlong);
		const FTrafficRoute Route = City.Sim->GetTrafficMutable().FindRoute(Roads, City.Data, From, FromAlong, To, ToAlong);
		bool bThrough = false;
		for (const FDirectedEdge& Step : Route.Steps)
		{
			bThrough |= City.Sim->GetCondos().FindEdge(Roads, Step.Edge) != INDEX_NONE;
		}
		TestTrue(TEXT("a rota de passagem existe"), Route.bOk);
		TestFalse(TEXT("e não entra no condomínio"), bThrough);

		// Save com o condomínio volta igual.
		TArray<uint8> Bytes;
		QuadraSave::Write(*City.Sim, TEXT("teste"), Bytes);
		FCitySimulation Fresh;
		Fresh.StartNew(City.Data);
		FText Error;
		TestTrue(TEXT("leu"), QuadraSave::Read(Fresh, Bytes, Error));
		TestEqual(TEXT("mesmo estado"), QuadraSave::HashState(Fresh), QuadraSave::HashState(*City.Sim));
		TestEqual(TEXT("o condomínio voltou"), Fresh.GetCondos().Count(), 1);
	});

	It(TEXT("condomínio desenhado por cima dos lotes encosta na calçada das ruas que correm junto; a rua que atravessa não puxa"), [this]()
	{
		City.Prepare(*this, true);
		City.Start();
		City.Sim->ReachPopulation(TNumericLimits<int32>::Max());
		// Quarteirão de 160 x 160 com uma rua cortando no meio, de cima a baixo.
		City.Road(FVector2D(-80, 0), FVector2D(80, 0));
		City.Road(FVector2D(80, 0), FVector2D(80, 160));
		City.Road(FVector2D(80, 160), FVector2D(-80, 160));
		City.Road(FVector2D(-80, 160), FVector2D(-80, 0));
		City.Road(FVector2D(0, 0), FVector2D(0, 160));
		const double Half = City.Data.Roads.Types[City.Data.Roads.FindType(TEXT("rua"))].WidthM * 0.5;
		// Bordas a 10 m das ruas, dentro dos lotes; uma borda longe de tudo fica onde foi desenhada.
		const FBox2D Drawn(FVector2D(-70, 12), FVector2D(70, 150));
		const FBox2D Area = FCmdCreateCondo::Snap(*City.Sim, Drawn);
		AddInfo(FString::Printf(TEXT("desenhado (%.1f, %.1f)-(%.1f, %.1f), encaixado (%.1f, %.1f)-(%.1f, %.1f)"),
			Drawn.Min.X, Drawn.Min.Y, Drawn.Max.X, Drawn.Max.Y, Area.Min.X, Area.Min.Y, Area.Max.X, Area.Max.Y));
		TestEqual(TEXT("lado esquerdo na calçada da rua x = -80"), Area.Min.X, -80.0 + Half + 0.3, 0.01);
		TestEqual(TEXT("lado direito na calçada da rua x = 80"), Area.Max.X, 80.0 - Half - 0.3, 0.01);
		TestEqual(TEXT("lado de baixo na calçada da rua y = 0"), Area.Min.Y, Half + 0.3, 0.01);
		TestEqual(TEXT("lado de cima na calçada da rua y = 160"), Area.Max.Y, 160.0 - Half - 0.3, 0.01);
		const FBox2D Far(FVector2D(-70, 12), FVector2D(70, 400));
		TestEqual(TEXT("borda sem rua perto fica"), FCmdCreateCondo::Snap(*City.Sim, Far).Max.Y, 400.0, 0.01);
		TestTrue(TEXT("condomínio criado"), City.Run(MakeUnique<FCmdCreateCondo>(Drawn)));
		TestTrue(TEXT("guardado com a área encaixada"), City.Sim->GetCondos().Get(0).Box.Equals(Area, 0.01));
		TestEqual(TEXT("o custo é o do muro encaixado"), City.Sim->Preview(FCmdCreateCondo(FBox2D(FVector2D(-70, 200), FVector2D(70, 300)))).Cost,
			FCmdCreateCondo::CostOf(*City.Sim, FCmdCreateCondo::Snap(*City.Sim, FBox2D(FVector2D(-70, 200), FVector2D(70, 300)))));
	});
}

#endif
