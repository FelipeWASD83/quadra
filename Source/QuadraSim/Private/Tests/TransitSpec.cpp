#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BuildingSet.h"
#include "CitySave.h"
#include "CitySimulation.h"
#include "EconomyCommands.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "Traffic.h"
#include "TransitCommands.h"
#include "ZoneCommands.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
	/** Partida de teste do M16: dados de teste com o ônibus ligado, uma garagem nos prédios públicos e ninguém de carro. */
	struct FBusCity
	{
		FCityData Data;
		TUniquePtr<FCitySimulation> Sim;

		void Prepare(FAutomationTestBase& Test)
		{
			Data = QuadraTest::LoadFixture(Test);
			Data.Traffic.Bus.bEnabled = true;
			Data.Traffic.Bus.ReachWithoutMode = 0.0;
			Data.Traffic.Bus.MaxWaitS = 600.0;
			// Viagens bem mais frequentes, para um teste curto ver muita gente.
			Data.Traffic.SecondsBetweenTrips = 20.0;
			// O mapa de teste tem 800 m: a pé só até 200 m, para o ônibus ter o que fazer.
			Data.Traffic.MaxWalkM = 200.0;
			Data.Traffic.EffectWindowTrips = 20;
			for (FEconomyConfig::FClass& Class : Data.Economy.Classes)
			{
				Class.CarShare = 0.0;
			}
			FPublicBuildingType& Depot = Data.Services.Types.AddDefaulted_GetRef();
			Depot.Id = TEXT("garagem_onibus");
			Depot.Name = TEXT("Garagem");
			Depot.Service = EServiceKind::Transport;
			Depot.WidthCells = 3;
			Depot.DepthCells = 3;
			Depot.Capacity = 20.0;
			Depot.RadiusM = 8.0;
			Depot.bBusDepot = true;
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

		void Steps(int32 Count)
		{
			for (int32 i = 0; i < Count; ++i)
			{
				Sim->Step();
			}
		}

		int32 Stop(const FVector2D& At)
		{
			return Run(MakeUnique<FCmdPlaceBusStop>(At)) ? Sim->GetTransit().FindStopNear(At, 30.0) : INDEX_NONE;
		}

		/** Casas no oeste e emprego no leste de uma rua comprida, longe demais para ir a pé. */
		void Town()
		{
			Road(FVector2D(-392, 0), FVector2D(392, 0));
			QuadraTest::PlaceUtilities(*Sim, FVector2D(-376, -6), FVector2D(-336, -6));
			Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-400, 0.1), FVector2D(-240, 50)), Data.Zones.FindType(TEXT("residencial"))));
			Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(240, -50), FVector2D(400, -0.1)), Data.Zones.FindType(TEXT("industrial"))));
			Run(MakeUnique<FCmdGrowBuildings>(200, INDEX_NONE));
			Run(MakeUnique<FCmdPlacePublicBuilding>(FVector2D(0, -6), Data.Services.FindType(TEXT("garagem_onibus"))));
			Run(MakeUnique<FCmdAddResidents>(100000));
		}

		int32 Line(const TArray<FVector2D>& Points, int32 Buses)
		{
			TArray<int32> Ids;
			for (const FVector2D& P : Points)
			{
				Ids.Add(Stop(P));
			}
			const int32 Before = Sim->GetTransit().CountLines();
			Run(MakeUnique<FCmdCreateBusLine>(Ids, Buses));
			return Sim->GetTransit().CountLines() > Before ? Sim->GetTransit().NumLineSlots() - 1 : INDEX_NONE;
		}
	};
}

BEGIN_DEFINE_SPEC(FQuadraTransitSpec, "Quadra.Sim.Transit", QUADRA_TEST_FLAGS)
	FBusCity City;
END_DEFINE_SPEC(FQuadraTransitSpec)

void FQuadraTransitSpec::Define()
{
	BeforeEach([this]() { City.Prepare(*this); });
	AfterEach([this]() { City.Sim.Reset(); });

	It(TEXT("sem carro e sem ônibus a viagem longa se perde; com a linha, a pessoa vai de ônibus e chega"), [this]()
	{
		City.Start();
		City.Town();
		City.Steps(3000);
		const FTransitStats& Without = City.Sim->GetTransit().GetStats();
		AddInfo(FString::Printf(TEXT("sem linha: a pé %lld, perdidas %lld, eficiência %.2f"), Without.Walked, Without.NoModeLost, City.Sim->GetTraffic().GetStats().CommuteEfficiency));
		TestTrue(TEXT("sem linha, viagens perdidas"), Without.NoModeLost > 10);
		TestEqual(TEXT("ninguém de ônibus"), Without.ByBus, int64(0));
		TestTrue(TEXT("a chegada ao trabalho despenca"), City.Sim->GetTraffic().GetStats().CommuteEfficiency < 0.5);

		const int32 Line = City.Line({ FVector2D(-320, 6), FVector2D(320, -6) }, 3);
		if (!TestTrue(TEXT("linha criada"), Line != INDEX_NONE))
		{
			return;
		}
		const int64 LostBefore = Without.NoModeLost;
		City.Steps(6000);
		const FTransitStats& With = City.Sim->GetTransit().GetStats();
		AddInfo(FString::Printf(TEXT("com linha: de ônibus %lld, embarcaram %lld, chegaram %lld, desistiram %lld, perdidas sem modo %lld; eficiência %.2f; ônibus %d"),
			With.ByBus, With.Boarded, With.Arrived, With.GaveUp, With.NoModeLost - LostBefore, City.Sim->GetTraffic().GetStats().CommuteEfficiency, City.Sim->GetTransit().CountBuses(Line)));
		TestEqual(TEXT("três ônibus na linha"), City.Sim->GetTransit().CountBuses(Line), 3);
		TestTrue(TEXT("gente escolheu o ônibus"), With.ByBus > 10);
		TestTrue(TEXT("e embarcou"), With.Boarded > 5);
		TestTrue(TEXT("e chegou"), With.Arrived > 5);
		TestEqual(TEXT("ninguém mais sem modo (os dois pontos cobrem tudo)"), With.NoModeLost, LostBefore);
		TestTrue(TEXT("a chegada ao trabalho voltou a subir"), City.Sim->GetTraffic().GetStats().CommuteEfficiency > 0.5);
		TestTrue(TEXT("o estado do transporte é são"), City.Sim->GetTransit().Validate(City.Sim->GetRoads()).Num() == 0);

		// A tarifa e o custo dos ônibus entram no mês.
		const FMonthReport& P = City.Sim->GetEconomy().GetProjection();
		const FTransitSystem& Transit = City.Sim->GetTransit();
		AddInfo(FString::Printf(TEXT("mês projetado: tarifas %lld (média de %.1f por dia; %.0f recebidos na partida), ônibus %lld"), P.FareIncome, Transit.GetFarePerDay(), Transit.GetStats().FareTotal, P.BusCost));
		TestEqual(TEXT("a tarifa cobrada é a de quem embarcou"), Transit.GetStats().FareTotal, City.Data.Traffic.Bus.Fare * City.Data.Traffic.PeoplePerVehicle * With.Boarded, 1.0);
		TestEqual(TEXT("o mês projeta a média diária da tarifa"), P.FareIncome, FMath::RoundToInt64(Transit.GetFarePerDay() * 30.0));
		TestEqual(TEXT("o custo é o dos três ônibus"), P.BusCost, FMath::RoundToInt64(3 * City.Data.Traffic.Bus.BusCostPerMonth));
	});

	It(TEXT("ônibus cheio deixa gente no ponto, e quem espera demais desiste"), [this]()
	{
		City.Data.Traffic.Bus.Capacity = City.Data.Traffic.PeoplePerVehicle;
		City.Data.Traffic.Bus.MaxWaitS = 40.0;
		City.Data.Traffic.SecondsBetweenTrips = 4.0;
		City.Start();
		City.Town();
		const int32 Line = City.Line({ FVector2D(-320, 6), FVector2D(320, -6) }, 1);
		if (!TestTrue(TEXT("linha criada"), Line != INDEX_NONE))
		{
			return;
		}
		City.Steps(4000);
		const FTransitStats& S = City.Sim->GetTransit().GetStats();
		AddInfo(FString::Printf(TEXT("de ônibus %lld, embarcaram %lld, desistiram %lld, esperando agora %.0f"), S.ByBus, S.Boarded, S.GaveUp, City.Sim->GetTransit().WaitingAt(Line)));
		TestTrue(TEXT("alguém embarcou"), S.Boarded > 0);
		TestTrue(TEXT("muita gente desistiu (um ônibus só, de um grupo)"), S.GaveUp > S.Boarded);
	});

	It(TEXT("a rota do ônibus respeita a mão única e não entra no calçadão"), [this]()
	{
		City.Start();
		// Ida pela mão única de baixo (oeste para leste), volta pela de cima; um calçadão corta caminho pelo meio.
		City.Road(FVector2D(-360, 0), FVector2D(360, 0), TEXT("rua_mao_unica"));
		City.Road(FVector2D(360, 160), FVector2D(-360, 160), TEXT("rua_mao_unica"));
		City.Road(FVector2D(-360, 0), FVector2D(-360, 160));
		City.Road(FVector2D(360, 0), FVector2D(360, 160));
		City.Road(FVector2D(0, 0), FVector2D(0, 160), TEXT("calcadao"));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(-344, -6), FVector2D(-312, -6));
		City.Run(MakeUnique<FCmdPlacePublicBuilding>(FVector2D(-264, -6), City.Data.Services.FindType(TEXT("garagem_onibus"))));
		const int32 Line = City.Line({ FVector2D(-160, -6), FVector2D(200, -6) }, 2);
		if (!TestTrue(TEXT("linha criada"), Line != INDEX_NONE))
		{
			return;
		}
		int32 WrongWay = 0, OnMall = 0, OnReturn = 0, Seen = 0;
		const int32 Mall = City.Data.Roads.FindType(TEXT("calcadao"));
		for (int32 i = 0; i < 400; ++i)
		{
			City.Steps(25);
			const FTrafficSystem& Traffic = City.Sim->GetTraffic();
			for (int32 Slot = 0; Slot < Traffic.GetSlotCount(); ++Slot)
			{
				if (!Traffic.IsAlive(Slot) || Traffic.GetTagOf(Slot) == INDEX_NONE)
				{
					continue;
				}
				++Seen;
				const FDirectedEdge Step = Traffic.GetEdgeOf(Slot);
				const FRoadEdge& E = City.Sim->GetRoads().GetEdge(Step.Edge);
				WrongWay += E.CanTravel(Step.Dir) ? 0 : 1;
				OnMall += E.Type == Mall ? 1 : 0;
				OnReturn += Traffic.GetView(Slot).XY.Y > 120.0 ? 1 : 0;
			}
		}
		AddInfo(FString::Printf(TEXT("%d vistas de ônibus; contramão %d, no calçadão %d, na volta de cima %d"), Seen, WrongWay, OnMall, OnReturn));
		TestTrue(TEXT("os ônibus andaram"), Seen > 50);
		TestEqual(TEXT("nunca na contramão"), WrongWay, 0);
		TestEqual(TEXT("nunca no calçadão"), OnMall, 0);
		TestTrue(TEXT("a volta é pela mão única de cima"), OnReturn > 0);
	});

	It(TEXT("save com pontos, linhas, ônibus andando e gente esperando volta igual e segue igual"), [this]()
	{
		City.Start();
		City.Town();
		City.Line({ FVector2D(-320, 6), FVector2D(320, -6) }, 3);
		City.Steps(2500);
		TArray<uint8> Bytes;
		QuadraSave::Write(*City.Sim, TEXT("teste"), Bytes);
		FCitySimulation Fresh;
		Fresh.StartNew(City.Data);
		FText Error;
		if (!TestTrue(FString::Printf(TEXT("leu o save (%s)"), *Error.ToString()), QuadraSave::Read(Fresh, Bytes, Error)))
		{
			return;
		}
		TestEqual(TEXT("mesmo estado"), QuadraSave::HashState(Fresh), QuadraSave::HashState(*City.Sim));
		TestEqual(TEXT("mesmas linhas"), Fresh.GetTransit().CountLines(), 1);
		TestEqual(TEXT("mesmos ônibus"), Fresh.GetTransit().TotalBuses(), 3);
		for (int32 i = 0; i < 600; ++i)
		{
			City.Sim->Step();
			Fresh.Step();
		}
		TestEqual(TEXT("e segue igual depois de 600 passos"), QuadraSave::HashState(Fresh), QuadraSave::HashState(*City.Sim));
	});

	It(TEXT("apagar ponto da linha encurta a linha; com um ponto só ela some, e o trânsito de antes (v2) abre"), [this]()
	{
		City.Start();
		City.Town();
		const int32 Line = City.Line({ FVector2D(-320, 6), FVector2D(0, 6), FVector2D(320, -6) }, 2);
		if (!TestTrue(TEXT("linha criada"), Line != INDEX_NONE))
		{
			return;
		}
		City.Steps(800);
		const int32 Middle = City.Sim->GetTransit().GetLine(Line).Stops[1];
		TestTrue(TEXT("tira o ponto do meio"), City.Run(MakeUnique<FCmdRemoveBusStop>(Middle)));
		TestEqual(TEXT("a linha ficou com dois pontos"), City.Sim->GetTransit().GetLine(Line).Stops.Num(), 2);
		City.Steps(400);
		TestTrue(TEXT("são depois de tirar"), City.Sim->GetTransit().Validate(City.Sim->GetRoads()).Num() == 0);
		TestTrue(TEXT("tira outro"), City.Run(MakeUnique<FCmdRemoveBusStop>(City.Sim->GetTransit().GetLine(Line).Stops[0])));
		TestEqual(TEXT("a linha sumiu"), City.Sim->GetTransit().CountLines(), 0);
		TestEqual(TEXT("os ônibus também"), City.Sim->GetTransit().TotalBuses(), 0);
		City.Steps(100);
		int32 Buses = 0;
		for (int32 Slot = 0; Slot < City.Sim->GetTraffic().GetSlotCount(); ++Slot)
		{
			Buses += City.Sim->GetTraffic().IsAlive(Slot) && City.Sim->GetTraffic().GetTagOf(Slot) != INDEX_NONE ? 1 : 0;
		}
		TestEqual(TEXT("nenhum ônibus na rua"), Buses, 0);

		FTrafficSystem Old = City.Sim->GetTraffic();
		TArray<uint8> Bytes;
		FMemoryWriter Writer(Bytes);
		Old.SerializeSave(Writer, 2);
		FTrafficSystem Read;
		FMemoryReader Reader(Bytes);
		Read.SerializeSave(Reader, 2);
		TestFalse(TEXT("trânsito v2 leu sem erro"), Reader.IsError());
		TestEqual(TEXT("mesmos veículos"), Read.Num(), Old.Num());
	});

	It(TEXT("linha sem garagem, com ponto repetido ou com ônibus demais é recusada"), [this]()
	{
		City.Start();
		City.Road(FVector2D(-392, 0), FVector2D(392, 0));
		const int32 A = City.Stop(FVector2D(-200, 6));
		const int32 B = City.Stop(FVector2D(200, 6));
		TestTrue(TEXT("dois pontos"), A != INDEX_NONE && B != INDEX_NONE);
		TestFalse(TEXT("ponto colado em outro é recusado"), City.Sim->Preview(FCmdPlaceBusStop(FVector2D(-190, 6))).bOk);
		TestFalse(TEXT("sem garagem, não"), City.Sim->Preview(FCmdCreateBusLine({ A, B }, 1)).bOk);
		City.Run(MakeUnique<FCmdPlacePublicBuilding>(FVector2D(0, -6), City.Data.Services.FindType(TEXT("garagem_onibus"))));
		TestFalse(TEXT("ponto repetido, não"), City.Sim->Preview(FCmdCreateBusLine({ A, B, A }, 1)).bOk);
		TestFalse(TEXT("ônibus demais, não"), City.Sim->Preview(FCmdCreateBusLine({ A, B }, City.Data.Traffic.Bus.MaxBusesPerLine + 1)).bOk);
		TestTrue(TEXT("a linha certa passa"), City.Sim->Preview(FCmdCreateBusLine({ A, B }, 2)).bOk);
	});
}

#endif
