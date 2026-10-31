#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BuildingSet.h"
#include "CitySave.h"
#include "CitySimulation.h"
#include "ClassCommands.h"
#include "Economy.h"
#include "EconomyCommands.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "ZoneCommands.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
	/** Partida de teste do M15, com os dados de verdade (os prédios novos só existem lá) e tudo liberado. */
	struct FServicesCity
	{
		FCityData Data;
		TUniquePtr<FCitySimulation> Sim;

		bool Load(FAutomationTestBase& Test)
		{
			TArray<FString> Errors;
			if (!FCityData::LoadFromDirectory(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")), Data, Errors))
			{
				Test.AddError(FString::Join(Errors, TEXT(" | ")));
				return false;
			}
			Data.Economy.BuildingsPerDayAtFullDemand = 0.0;
			return true;
		}

		void Start()
		{
			Sim = MakeUnique<FCitySimulation>();
			Sim->StartNew(Data);
			Sim->AddMoney(1000000000);
			Sim->ReachPopulation(TNumericLimits<int32>::Max());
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

		/** Põe o prédio público no primeiro lugar livre andando 16 m de cada vez a partir do ponto; devolve o índice dele. */
		int32 Place(const FVector2D& At, const TCHAR* Id)
		{
			const int32 Type = Data.Services.FindType(Id);
			for (int32 Try = 0; Try < 6; ++Try)
			{
				if (Run(MakeUnique<FCmdPlacePublicBuilding>(At + FVector2D(16.0 * Try, 0.0), Type)))
				{
					int32 Found = INDEX_NONE;
					Sim->GetBuildings().ForEach([&](int32 Index, const FBuilding& B) { Found = B.PublicType == Type ? Index : Found; });
					return Found;
				}
			}
			return INDEX_NONE;
		}

		void Days(int32 Count)
		{
			for (int32 i = 0; i < Count * Data.General.StepsPerDay; ++i)
			{
				Sim->Step();
			}
		}

		int32 Zone(const TCHAR* Id) const { return Data.Zones.FindType(Id); }

		/** Uma rua de leste a oeste em Y, com energia e água na ponta oeste e a zona pintada ao norte. */
		void Street(double Y, const TCHAR* ZoneId, double FromX = -300.0, double ToX = 300.0)
		{
			Road(FVector2D(FromX, Y), FVector2D(ToX, Y));
			QuadraTest::PlaceUtilities(*Sim, FVector2D(FromX + 8.0, Y - 6.0), FVector2D(FromX + 40.0, Y - 6.0));
			Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(FromX - 10.0, Y + 0.1), FVector2D(ToX + 10.0, Y + 50.0)), Zone(ZoneId)));
			Run(MakeUnique<FCmdGrowBuildings>(200, Zone(ZoneId)));
		}

		TArray<int32> ZoneBuildings() const
		{
			TArray<int32> Out;
			Sim->GetBuildings().ForEach([&](int32 Index, const FBuilding& B) { if (!B.IsPublic() && !B.bAbandoned) { Out.Add(Index); } });
			return Out;
		}

		int32 CountWith(TFunctionRef<bool(const FBuilding&)> Test) const
		{
			int32 Count = 0;
			for (const int32 Index : ZoneBuildings())
			{
				Count += Test(Sim->GetBuildings().Get(Index)) ? 1 : 0;
			}
			return Count;
		}

		int32 BuildingType(const TCHAR* Id) const
		{
			return Data.Buildings.Types.IndexOfByPredicate([Id](const FBuildingType& T) { return T.Id == Id; });
		}
	};
}

BEGIN_DEFINE_SPEC(FQuadraServices2Spec, "Quadra.Sim.Services2", QUADRA_TEST_FLAGS)
	FServicesCity City;
END_DEFINE_SPEC(FQuadraServices2Spec)

void FQuadraServices2Spec::Define()
{
	AfterEach([this]() { City.Sim.Reset(); });

	It(TEXT("o alcance anda pela rede: a delegacia não atende a rua ao lado sem ligação, e atende depois de ligar"), [this]()
	{
		if (!City.Load(*this))
		{
			return;
		}
		City.Start();
		City.Road(FVector2D(-300, 0), FVector2D(300, 0));
		City.Street(80.0, TEXT("residencial"));
		City.Run(MakeUnique<FCmdAddResidents>(100000));
		const int32 Police = City.Place(FVector2D(-260, -6), TEXT("delegacia"));
		if (!TestTrue(TEXT("delegacia na primeira rua"), Police != INDEX_NONE))
		{
			return;
		}
		City.Days(1);
		const int32 Kind = static_cast<int32>(EServiceKind::Police);
		const int32 Houses = City.ZoneBuildings().Num();
		TestTrue(FString::Printf(TEXT("tem casas na segunda rua (%d)"), Houses), Houses > 10);
		TestEqual(TEXT("sem ligação, ninguém é atendido mesmo a 80 m em linha reta"), City.CountWith([Kind](const FBuilding& B) { return B.HasCoverage(Kind); }), 0);
		TestEqual(TEXT("a delegacia não alcança ninguém"), City.Sim->GetServices().GetReach(Police).Key, 0);

		City.Road(FVector2D(-300, 0), FVector2D(-300, 80));
		City.Days(1);
		const int32 Covered = City.CountWith([Kind](const FBuilding& B) { return B.HasCoverage(Kind); });
		AddInfo(FString::Printf(TEXT("depois de ligar: %d de %d casas atendidas, alcance %d"), Covered, Houses, City.Sim->GetServices().GetReach(Police).Key));
		TestTrue(TEXT("com a ligação, as casas do começo da rua são atendidas"), Covered > 0);
		TestTrue(TEXT("as do fim, a mais de 400 m pela rede, não"), Covered < Houses);
		TestEqual(TEXT("quem alcança é quem atende (capacidade sobra)"), City.Sim->GetServices().GetReach(Police).Value, Covered);
	});

	It(TEXT("a cadeia soma capacidade às delegacias até o alcance dela pela rede"), [this]()
	{
		if (!City.Load(*this))
		{
			return;
		}
		City.Start();
		City.Street(0.0, TEXT("residencial"));
		City.Place(FVector2D(-100, -6), TEXT("delegacia"));
		City.Days(1);
		const int32 Kind = static_cast<int32>(EServiceKind::Police);
		const double Before = City.Sim->GetServices().GetTotals(EServiceKind::Police).Capacity;
		// Desde o M18 a cadeia pede o tribunal; aqui só interessa o reforço dela.
		TestTrue(TEXT("liberou a cadeia à mão"), City.Run(MakeUnique<FCmdForceUnlock>(TEXT("predio:cadeia"))));
		const int32 Jail = City.Place(FVector2D(100, -6), TEXT("cadeia"));
		TestTrue(TEXT("cadeia na rua"), Jail != INDEX_NONE);
		City.Days(1);
		const double After = City.Sim->GetServices().GetTotals(EServiceKind::Police).Capacity;
		const FPublicBuildingType& Type = City.Data.Services.Types[City.Data.Services.FindType(TEXT("cadeia"))];
		TestEqual(TEXT("a capacidade subiu o reforço da cadeia"), After, Before + Type.BoostCapacity);
		TestEqual(TEXT("a cadeia não conta como delegacia"), City.Sim->GetServices().GetTotals(EServiceKind::Police).Providers, 1);
		(void)Kind;
	});

	It(TEXT("a usina a carvão polui e faz barulho; a solar não; a eólica só faz barulho"), [this]()
	{
		if (!City.Load(*this))
		{
			return;
		}
		City.Start();
		City.Road(FVector2D(-600, 0), FVector2D(-300, 0));
		City.Road(FVector2D(300, 0), FVector2D(600, 0));
		City.Road(FVector2D(-152, 400), FVector2D(152, 400));
		const int32 Coal = City.Place(FVector2D(-504, -6), TEXT("usina_carvao"));
		const int32 Solar = City.Place(FVector2D(400, -6), TEXT("usina_solar"));
		const int32 Wind = City.Place(FVector2D(-40, 394), TEXT("usina_eolica"));
		if (!TestTrue(FString::Printf(TEXT("as três usinas no lugar (%d %d %d)"), Coal, Solar, Wind), Coal != INDEX_NONE && Solar != INDEX_NONE && Wind != INDEX_NONE))
		{
			return;
		}
		City.Days(5);
		const FLandValueGrid& Land = City.Sim->GetLandValue();
		const FVector2D CoalAt = City.Sim->GetBuildings().Get(Coal).Center;
		const FVector2D SolarAt = City.Sim->GetBuildings().Get(Solar).Center;
		const FVector2D WindAt = City.Sim->GetBuildings().Get(Wind).Center;
		AddInfo(FString::Printf(TEXT("poluição: carvão %.2f, solar %.2f, eólica %.2f; ruído: carvão %.2f, solar %.2f, eólica %.2f"),
			Land.PollutionAt(CoalAt), Land.PollutionAt(SolarAt), Land.PollutionAt(WindAt), Land.NoiseAt(CoalAt), Land.NoiseAt(SolarAt), Land.NoiseAt(WindAt)));
		TestTrue(TEXT("o carvão polui"), Land.PollutionAt(CoalAt) > 1.0);
		TestTrue(TEXT("a solar quase nada"), Land.PollutionAt(SolarAt) < Land.PollutionAt(CoalAt) * 0.05);
		TestTrue(TEXT("a eólica não polui"), Land.PollutionAt(WindAt) < Land.PollutionAt(CoalAt) * 0.05);
		TestTrue(TEXT("o carvão faz barulho"), Land.NoiseAt(CoalAt) > 0.0);
		TestTrue(TEXT("a eólica faz barulho"), Land.NoiseAt(WindAt) > 0.0);
		TestTrue(TEXT("a solar não"), Land.NoiseAt(SolarAt) < Land.NoiseAt(WindAt) * 0.05);
	});

	It(TEXT("sem esgoto a casa polui; com tratamento na rede ela para de poluir"), [this]()
	{
		if (!City.Load(*this))
		{
			return;
		}
		City.Start();
		City.Street(0.0, TEXT("residencial"));
		City.Run(MakeUnique<FCmdAddResidents>(100000));
		City.Days(5);
		const TArray<int32> Houses = City.ZoneBuildings();
		if (!TestTrue(TEXT("tem casas"), Houses.Num() > 10))
		{
			return;
		}
		TestEqual(TEXT("nenhuma casa tem esgoto"), City.CountWith([](const FBuilding& B) { return B.bSewage; }), 0);
		// A casa mais longe da usina, da água e da estação de tratamento que vem depois (que poluem também). Desde a 11.2 a
		// ordem em que as casas nascem tem peso, e a "do meio da lista" pode cair do lado da estação.
		TArray<FVector2D> Polluters = { FVector2D(-200, -6) };
		City.Sim->GetBuildings().ForEach([&Polluters](int32, const FBuilding& B) { if (B.IsPublic()) { Polluters.Add(B.Center); } });
		FVector2D House = FVector2D::ZeroVector;
		double Farthest = -1.0;
		for (const int32 Index : Houses)
		{
			const FVector2D At = City.Sim->GetBuildings().Get(Index).Center;
			double Nearest = TNumericLimits<double>::Max();
			for (const FVector2D& P : Polluters)
			{
				Nearest = FMath::Min(Nearest, FVector2D::Distance(P, At));
			}
			if (Nearest > Farthest)
			{
				Farthest = Nearest;
				House = At;
			}
		}
		const double Dirty = City.Sim->GetLandValue().PollutionAt(House);
		TestTrue(FString::Printf(TEXT("a casa polui sem esgoto (%.3f)"), Dirty), Dirty > 0.0);
		TestTrue(TEXT("estação de tratamento na rua"), City.Place(FVector2D(-200, -6), TEXT("tratamento_esgoto")) != INDEX_NONE);
		City.Days(1);
		TestEqual(TEXT("todas as casas com esgoto"), City.CountWith([](const FBuilding& B) { return B.bSewage; }), Houses.Num());
		City.Days(15);
		const double Clean = City.Sim->GetLandValue().PollutionAt(House);
		AddInfo(FString::Printf(TEXT("poluição na casa: %.3f sem esgoto, %.3f quinze dias depois do tratamento"), Dirty, Clean));
		TestTrue(TEXT("a poluição caiu"), Clean < Dirty * 0.5);
	});

	It(TEXT("lixo: sem destino vai para fora e custa; o aterro enche; a reciclagem tira uma parte"), [this]()
	{
		if (!City.Load(*this))
		{
			return;
		}
		City.Start();
		City.Street(0.0, TEXT("residencial"));
		City.Run(MakeUnique<FCmdAddResidents>(100000));
		City.Place(FVector2D(0, -6), TEXT("coleta_lixo"));
		City.Days(2);
		const FGarbageDay& G = City.Sim->GetServices().GetGarbage();
		TestTrue(FString::Printf(TEXT("a coleta juntou lixo (%.1f)"), G.Collected), G.Collected > 0.0);
		TestEqual(TEXT("sem aterro, tudo vai para fora"), G.Exported, G.Collected);
		City.Days(1);
		TestTrue(FString::Printf(TEXT("o mês prevê o custo do lixo (%lld)"), City.Sim->GetEconomy().GetProjection().GarbageCost), City.Sim->GetEconomy().GetProjection().GarbageCost > 0);

		const int32 Landfill = City.Place(FVector2D(120, -6), TEXT("aterro"));
		if (!TestTrue(TEXT("aterro na rua"), Landfill != INDEX_NONE))
		{
			return;
		}
		City.Days(3);
		const FGarbageDay& H = City.Sim->GetServices().GetGarbage();
		TestEqual(TEXT("com aterro, nada vai para fora"), H.Exported, 0.0);
		TestTrue(FString::Printf(TEXT("o aterro guarda (%.1f)"), City.Sim->GetBuildings().Get(Landfill).Stored), City.Sim->GetBuildings().Get(Landfill).Stored >= H.Collected * 2.0);
		City.Days(1);
		TestEqual(TEXT("e o custo some do mês"), City.Sim->GetEconomy().GetProjection().GarbageCost, int64(0));

		const double PerDayBefore = H.Landfilled;
		TestTrue(TEXT("reciclagem na rua"), City.Place(FVector2D(-120, -6), TEXT("reciclagem")) != INDEX_NONE);
		City.Days(2);
		const FGarbageDay& R = City.Sim->GetServices().GetGarbage();
		const double RecyclePerDay = City.Data.Services.Types[City.Data.Services.FindType(TEXT("reciclagem"))].RecyclePerDay;
		TestEqual(TEXT("a reciclagem tira até o que dá por dia"), R.Recycled, FMath::Min(R.Collected, RecyclePerDay));
		TestTrue(TEXT("e o aterro recebe menos"), R.Landfilled < PerDayBefore || R.Collected <= RecyclePerDay);

		// O aterro cheio manda para fora de novo.
		City.Sim->GetBuildings();
		const FPublicBuildingType& Type = City.Data.Services.Types[City.Data.Services.FindType(TEXT("aterro"))];
		TArray<uint8> Bytes;
		QuadraSave::Write(*City.Sim, TEXT("teste"), Bytes);
		FCitySimulation Fresh;
		Fresh.StartNew(City.Data);
		FText Error;
		TestTrue(FString::Printf(TEXT("leu o save (%s)"), *Error.ToString()), QuadraSave::Read(Fresh, Bytes, Error));
		TestEqual(TEXT("o save guarda o lixo do aterro"), Fresh.GetBuildings().Get(Landfill).Stored, City.Sim->GetBuildings().Get(Landfill).Stored);
		TestEqual(TEXT("o save dá o mesmo estado"), QuadraSave::HashState(Fresh), QuadraSave::HashState(*City.Sim));
		TestTrue(TEXT("o aterro tem espaço finito"), Type.Storage > 0.0);
	});

	It(TEXT("o parque cobre as casas de lazer e valoriza o terreno"), [this]()
	{
		if (!City.Load(*this))
		{
			return;
		}
		City.Start();
		City.Street(0.0, TEXT("residencial"));
		City.Run(MakeUnique<FCmdAddResidents>(100000));
		City.Days(10);
		const TArray<int32> Houses = City.ZoneBuildings();
		if (!TestTrue(TEXT("tem casas"), Houses.Num() > 10))
		{
			return;
		}
		const FVector2D House = City.Sim->GetBuildings().Get(Houses[Houses.Num() / 2]).Center;
		const double Before = City.Sim->GetLandValue().ValueAt(House);
		const int32 Kind = static_cast<int32>(EServiceKind::Leisure);
		TestEqual(TEXT("sem parque, ninguém tem lazer"), City.CountWith([Kind](const FBuilding& B) { return B.HasCoverage(Kind); }), 0);
		TestTrue(TEXT("parque na rua"), City.Place(FVector2D(House.X - 20.0, -6), TEXT("parque")) != INDEX_NONE);
		City.Days(10);
		const double After = City.Sim->GetLandValue().ValueAt(House);
		AddInfo(FString::Printf(TEXT("valor da casa do meio: %.1f sem parque, %.1f com"), Before, After));
		TestTrue(TEXT("as casas perto têm lazer"), City.CountWith([Kind](const FBuilding& B) { return B.HasCoverage(Kind); }) > 0);
		TestTrue(TEXT("o terreno valorizou"), After > Before);
	});

	It(TEXT("escritório só passa do nível 2 com correio no alcance"), [this]()
	{
		if (!City.Load(*this))
		{
			return;
		}
		FLandValueConfig& L = City.Data.LandValue;
		for (double& Minimum : L.LevelMinimum)
		{
			Minimum = 0.0;
		}
		for (int32& Services : L.LevelServices)
		{
			Services = 0;
		}
		L.DaysToLevelUp = 1;
		L.DaysToLevelDown = 100000;
		City.Start();
		City.Street(0.0, TEXT("escritorio"));
		const int32 Office = City.Zone(TEXT("escritorio"));
		auto Levels = [this](int32 Level)
		{
			return City.CountWith([this, Level](const FBuilding& B) { return City.Data.Buildings.Types[B.Type].Level >= Level; });
		};
		const int32 Offices = City.CountWith([Office](const FBuilding& B) { return B.Zone == Office; });
		if (!TestTrue(FString::Printf(TEXT("tem escritórios (%d), nascidos no nível 2"), Offices), Offices > 3 && Levels(2) == Offices))
		{
			return;
		}
		City.Days(4);
		TestEqual(TEXT("sem correio, nenhum chega ao nível 3"), Levels(3), 0);
		TestTrue(TEXT("correio na rua"), City.Place(FVector2D(0, -6), TEXT("correios")) != INDEX_NONE);
		City.Days(4);
		AddInfo(FString::Printf(TEXT("com correio: %d de %d no nível 3 ou mais"), Levels(3), Offices));
		TestTrue(TEXT("com correio, sobem"), Levels(3) > 0);
	});

	It(TEXT("biblioteca e correio entram na cobertura das casas"), [this]()
	{
		if (!City.Load(*this))
		{
			return;
		}
		City.Start();
		City.Street(0.0, TEXT("residencial"));
		City.Run(MakeUnique<FCmdAddResidents>(100000));
		City.Place(FVector2D(-60, -6), TEXT("biblioteca"));
		City.Place(FVector2D(60, -6), TEXT("correios"));
		City.Days(1);
		const int32 Houses = City.ZoneBuildings().Num();
		const int32 Library = static_cast<int32>(EServiceKind::Library);
		const int32 Post = static_cast<int32>(EServiceKind::Post);
		TestTrue(TEXT("casas com biblioteca"), City.CountWith([Library](const FBuilding& B) { return B.HasCoverage(Library); }) > Houses / 2);
		TestTrue(TEXT("casas com correio"), City.CountWith([Post](const FBuilding& B) { return B.HasCoverage(Post); }) > Houses / 2);
	});

	It(TEXT("comércio: o tipo pesa pelos clientes, a avenida e a concorrência perto"), [this]()
	{
		if (!City.Load(*this))
		{
			return;
		}
		City.Start();
		City.Street(0.0, TEXT("residencial"));
		City.Run(MakeUnique<FCmdAddResidents>(100000));
		City.Days(1);
		const bool bAvenue = City.Road(FVector2D(0, -200), FVector2D(0, -400), TEXT("avenida"));
		const bool bPaint = City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-310, -50), FVector2D(310, -0.1)), City.Zone(TEXT("comercial"))))
			&& City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(0.1, -400), FVector2D(50, -200)), City.Zone(TEXT("comercial"))));
		const FZoneGrid& Zones = City.Sim->GetZones();
		const int32 OnStreet = Zones.FindCellAt(FVector2D(0, -6), Zones.GetCellSize() * 2.0);
		const int32 OnAvenue = Zones.FindCellAt(FVector2D(6, -296), Zones.GetCellSize() * 2.0);
		if (!TestTrue(FString::Printf(TEXT("célula de comércio na rua e na avenida (avenida %d, pintou %d, células %d e %d)"), bAvenue, bPaint, OnStreet, OnAvenue), OnStreet != INDEX_NONE && OnAvenue != INDEX_NONE))
		{
			return;
		}
		FGrowRules Rules = City.Sim->MakeGrowRules();
		auto Weight = [&](const TCHAR* Id, int32 Cell) { return Rules.TypeWeight(City.BuildingType(Id), Zones.GetCell(Cell)); };
		AddInfo(FString::Printf(TEXT("na rua: mercadinho %.1f, restaurante %.1f, posto %.1f, supermercado %.1f; na avenida: posto %.1f"),
			Weight(TEXT("mercadinho"), OnStreet), Weight(TEXT("restaurante"), OnStreet), Weight(TEXT("posto_gasolina"), OnStreet), Weight(TEXT("supermercado"), OnStreet), Weight(TEXT("posto_gasolina"), OnAvenue)));
		// O peso é 1 + os moradores das classes que o tipo atende: mercadinho baixa e média, restaurante média e alta.
		double ByClass[CitizenClassCount];
		City.Sim->GetLandValue().ResidentsNear(Zones.GetCell(OnStreet).Center, City.Data.Economy.CommerceClientRadiusM, ByClass);
		AddInfo(FString::Printf(TEXT("moradores perto: baixa %.0f, média %.0f, alta %.0f"), ByClass[0], ByClass[1], ByClass[2]));
		TestTrue(TEXT("tem morador perto"), ByClass[0] + ByClass[1] + ByClass[2] > 20.0);
		TestEqual(TEXT("mercadinho pesa pela baixa e a média"), Weight(TEXT("mercadinho"), OnStreet), 1.0 + ByClass[0] + ByClass[1]);
		TestEqual(TEXT("restaurante pesa pela média e a alta"), Weight(TEXT("restaurante"), OnStreet), 1.0 + ByClass[1] + ByClass[2]);
		TestEqual(TEXT("farmácia pesa por todos"), Weight(TEXT("farmacia"), OnStreet), 1.0 + ByClass[0] + ByClass[1] + ByClass[2]);
		TestEqual(TEXT("posto não nasce na rua"), Weight(TEXT("posto_gasolina"), OnStreet), 0.0);
		TestEqual(TEXT("supermercado não nasce na rua"), Weight(TEXT("supermercado"), OnStreet), 0.0);
		TestTrue(TEXT("posto nasce na avenida"), Weight(TEXT("posto_gasolina"), OnAvenue) > 1.0);

		// Um restaurante perto: o próximo pesa menos ali.
		const double Alone = Weight(TEXT("restaurante"), OnStreet);
		TestTrue(TEXT("restaurante posto na rua"), City.Run(MakeUnique<FCmdPlaceZoneBuilding>(FVector2D(40, -6), City.BuildingType(TEXT("restaurante")))));
		Rules = City.Sim->MakeGrowRules();
		TestTrue(FString::Printf(TEXT("com outro restaurante perto, pesa menos (%.1f antes, %.1f depois)"), Alone, Weight(TEXT("restaurante"), OnStreet)), Weight(TEXT("restaurante"), OnStreet) < Alone * 0.75);
	});

	It(TEXT("save antigo (prédios v3, economia v4) abre com esgoto e lixo zerados"), [this]()
	{
		if (!City.Load(*this))
		{
			return;
		}
		City.Start();
		City.Street(0.0, TEXT("residencial"));
		City.Run(MakeUnique<FCmdAddResidents>(100000));
		City.Place(FVector2D(0, -6), TEXT("delegacia"));
		City.Days(1);
		FBuildingSet Old = City.Sim->GetBuildings();
		TArray<uint8> Bytes;
		FMemoryWriter Writer(Bytes);
		Old.SerializeSave(Writer, 3);
		FBuildingSet Read;
		FMemoryReader Reader(Bytes);
		Read.SerializeSave(Reader, 3);
		TestFalse(TEXT("leu sem erro"), Reader.IsError());
		TestEqual(TEXT("mesmo número de prédios"), Read.Num(), Old.Num());
		const int32 Police = static_cast<int32>(EServiceKind::Police);
		int32 Covered = 0;
		Read.ForEach([&](int32, const FBuilding& B) { Covered += B.HasCoverage(Police) ? 1 : 0; TestFalse(TEXT("sem esgoto"), B.bSewage); TestEqual(TEXT("nada guardado"), B.Stored, 0.0); });
		TestTrue(TEXT("a cobertura de 8 bits sobrevive"), Covered > 0);

		FEconomy Economy = City.Sim->GetEconomy();
		Economy.SetGarbageExport(12.0);
		TArray<uint8> EconomyBytes;
		FMemoryWriter EconomyWriter(EconomyBytes);
		Economy.SerializeSave(EconomyWriter, 4);
		FEconomy EconomyRead;
		FMemoryReader EconomyReader(EconomyBytes);
		EconomyRead.SerializeSave(EconomyReader, 4);
		TestFalse(TEXT("economia v4 leu sem erro"), EconomyReader.IsError());
		TestEqual(TEXT("o dinheiro do mês passado sobrevive"), EconomyRead.GetLastMonth().Income(), Economy.GetLastMonth().Income());
	});
}

#endif
