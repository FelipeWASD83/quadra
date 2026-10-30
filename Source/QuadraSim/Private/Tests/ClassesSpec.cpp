#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BuildingSet.h"
#include "CitySave.h"
#include "CitySimulation.h"
#include "ClassCommands.h"
#include "EconomyCommands.h"
#include "PoliticsCommands.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "ZoneCommands.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
	/** Partida de teste do M14: classes, níveis, lotes e desbloqueio. */
	struct FClassCity
	{
		FCityData Data;
		TUniquePtr<FCitySimulation> Sim;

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

		bool Place(const FVector2D& At, const TCHAR* Id) { return Run(MakeUnique<FCmdPlacePublicBuilding>(At, Data.Services.FindType(Id))); }

		void Days(int32 Count)
		{
			for (int32 i = 0; i < Count * Data.General.StepsPerDay; ++i)
			{
				Sim->Step();
			}
		}

		int32 Zone(const TCHAR* Id) const { return Data.Zones.FindType(Id); }

		/** Acrescenta um tipo de prédio aos dados (antes do Start). */
		int32 AddType(const TCHAR* Id, const TCHAR* ZoneId, int32 Level, int32 Width, int32 Depth, int32 Households, int32 Jobs, ECitizenClass Class)
		{
			FBuildingType& T = Data.Buildings.Types.AddDefaulted_GetRef();
			T.Id = Id;
			T.Name = Id;
			T.Zone = Data.Zones.FindType(ZoneId);
			T.Level = Level;
			T.WidthCells = Width;
			T.DepthCells = Depth;
			T.HeightM = 6.0 * Level;
			T.Households = Households;
			T.Jobs = Jobs;
			T.Class = static_cast<int32>(Class);
			return Data.Buildings.Types.Num() - 1;
		}

		/** Bairro de uma rua: casas ao norte, comércio ao sul, energia e água. */
		void Town()
		{
			Road(FVector2D(-160, 0), FVector2D(160, 0));
			QuadraTest::PlaceUtilities(*Sim, FVector2D(-150, 6), FVector2D(-150, -6));
			Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, 0.1), FVector2D(170, 50)), Zone(TEXT("residencial"))));
			Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, -50), FVector2D(170, -0.1)), Zone(TEXT("comercial"))));
			Run(MakeUnique<FCmdGrowBuildings>(200, INDEX_NONE));
			Run(MakeUnique<FCmdAddResidents>(100000));
		}

		int32 FindType(int32 Type) const
		{
			int32 Found = INDEX_NONE;
			Sim->GetBuildings().ForEach([&](int32 Index, const FBuilding& B) { Found = Found == INDEX_NONE && B.Type == Type ? Index : Found; });
			return Found;
		}
	};
}

BEGIN_DEFINE_SPEC(FQuadraClassesSpec, "Quadra.Sim.Classes", QUADRA_TEST_FLAGS)
	FClassCity City;
END_DEFINE_SPEC(FQuadraClassesSpec)

void FQuadraClassesSpec::Define()
{
	BeforeEach([this]()
	{
		City.Data = QuadraTest::LoadFixture(*this);
		City.Data.Economy.BuildingsPerDayAtFullDemand = 0.0;
	});
	AfterEach([this]() { City.Sim.Reset(); });

	It(TEXT("vaga só para a classe igual ou acima: comércio de alta não emprega a média"), [this]()
	{
		for (FBuildingType& Type : City.Data.Buildings.Types)
		{
			Type.Class = City.Data.Zones.Types[Type.Zone].Role == EZoneRole::Commerce ? static_cast<int32>(ECitizenClass::High) : Type.Class;
		}
		City.Start();
		City.Town();
		const FCityStats& S = City.Sim->GetEconomy().GetStats();
		TestTrue(FString::Printf(TEXT("tem moradores da média (%lld) e vagas de alta (%lld)"), S.ResidentsByClass[1], S.JobsByClass[2]), S.ResidentsByClass[1] > 0 && S.JobsByClass[2] > 0);
		TestEqual(TEXT("ninguém da média pegou vaga de alta"), S.EmployedByClass[1], int64(0));
		TestEqual(TEXT("todas as vagas sobraram"), S.FreeJobsByClass[2], S.JobsByClass[2]);
		TestTrue(TEXT("a alta quer vir mais que a média (a vaga é dela)"), City.Sim->GetEconomy().GetClassDemand(2) > City.Sim->GetEconomy().GetClassDemand(1));

		// O mesmo bairro com o comércio aceitando a baixa: a média pega a vaga de baixo.
		City.Sim.Reset();
		City.Data = QuadraTest::LoadFixture(*this);
		City.Data.Economy.BuildingsPerDayAtFullDemand = 0.0;
		City.Start();
		City.Town();
		const FCityStats& T = City.Sim->GetEconomy().GetStats();
		TestTrue(FString::Printf(TEXT("a média trabalha na vaga de baixa (%lld)"), T.EmployedByClass[1]), T.EmployedByClass[1] > 0);
		TestEqual(TEXT("o total de empregados é o das classes"), T.Employed, T.EmployedByClass[0] + T.EmployedByClass[1] + T.EmployedByClass[2]);
	});

	It(TEXT("com os dados de verdade, a baixa fica perto da indústria e a alta perto dos serviços"), [this]()
	{
		TArray<FString> Errors;
		if (!FCityData::LoadFromDirectory(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")), City.Data, Errors))
		{
			AddError(FString::Join(Errors, TEXT(" | ")));
			return;
		}
		City.Data.Economy.BuildingsPerDayAtFullDemand = 0.0;
		City.Start();
		City.Sim->ReachPopulation(TNumericLimits<int32>::Max());
		City.Road(FVector2D(-240, 0), FVector2D(240, 0));
		City.Road(FVector2D(-240, 320), FVector2D(240, 320));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(-232, 6), FVector2D(-232, -6));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(-232, 326), FVector2D(-232, 314));
		// Indústria ao sul da primeira rua; serviços na segunda.
		City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-250, -50), FVector2D(250, -0.1)), City.Zone(TEXT("industrial"))));
		City.Run(MakeUnique<FCmdGrowBuildings>(200, City.Zone(TEXT("industrial"))));
		int32 Placed = 0;
		int32 Slot = 0;
		for (const TCHAR* Id : { TEXT("delegacia"), TEXT("bombeiros"), TEXT("posto_saude"), TEXT("coleta_lixo") })
		{
			// Cada serviço começa 64 m depois do anterior, para nenhum tentar o lugar de outro.
			const double Start = -120.0 + 64.0 * Slot++;
			for (int32 Try = 0; Try < 4; ++Try)
			{
				if (City.Place(FVector2D(Start + Try * 16.0, 314), Id))
				{
					++Placed;
					break;
				}
			}
		}
		TestEqual(TEXT("os quatro serviços na segunda rua"), Placed, 4);
		City.Days(20);
		const int32 Housing = City.Zone(TEXT("residencial"));
		auto Shares = [this, Housing](const FVector2D& Point)
		{
			TArray<int32> Count;
			Count.Init(0, CitizenClassCount);
			for (int32 i = 0; i < 600; ++i)
			{
				const int32 Class = City.Sim->PickClassAt(Housing, Point);
				Count[FMath::Max(0, Class)]++;
			}
			return Count;
		};
		const TArray<int32> NearIndustry = Shares(FVector2D(0, 20));
		const TArray<int32> NearServices = Shares(FVector2D(0, 340));
		AddInfo(FString::Printf(TEXT("perto da indústria: baixa %d, média %d, alta %d; perto dos serviços: baixa %d, média %d, alta %d"),
			NearIndustry[0], NearIndustry[1], NearIndustry[2], NearServices[0], NearServices[1], NearServices[2]));
		TestTrue(TEXT("a alta foge da indústria"), NearServices[2] > NearIndustry[2]);
		TestTrue(TEXT("a baixa fica perto da indústria (terreno barato, emprego)"), NearIndustry[0] > NearServices[0]);
		TestTrue(TEXT("a camada de ruído existe perto da indústria"), City.Sim->GetLandValue().NoiseAt(FVector2D(0, -20)) > 0.0);
	});

	It(TEXT("subir de nível junta células vizinhas num lote maior e desaloja; quem sai acha casa da classe"), [this]()
	{
		// Só casas de uma célula de frente no nível 1, e o nível 2 da baixa num lote de 2 x 2.
		for (FBuildingType& Type : City.Data.Buildings.Types)
		{
			if (City.Data.Zones.Types[Type.Zone].Role == EZoneRole::Housing && Type.Level == 1)
			{
				Type.WidthCells = 1;
				Type.DepthCells = 2;
			}
		}
		const int32 Cabin = City.AddType(TEXT("cabana_teste"), TEXT("residencial"), 1, 1, 2, 2, 0, ECitizenClass::Low);
		const int32 Popular = City.AddType(TEXT("popular_teste"), TEXT("residencial"), 2, 2, 2, 6, 0, ECitizenClass::Low);
		City.Start();
		City.Road(FVector2D(-160, 0), FVector2D(160, 0));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(-150, 6), FVector2D(-150, -6));
		City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, 0.1), FVector2D(170, 50)), City.Zone(TEXT("residencial"))));
		City.Run(MakeUnique<FCmdGrowBuildings>(2, City.Zone(TEXT("residencial"))));
		TArray<int32> Houses;
		City.Sim->GetBuildings().ForEach([&](int32 Index, const FBuilding& B) { if (!B.IsPublic()) { Houses.Add(Index); } });
		if (!TestEqual(TEXT("duas casas"), Houses.Num(), 2))
		{
			return;
		}
		// As duas viram da baixa (a cabana), e só a primeira enche.
		for (const int32 House : Houses)
		{
			TestTrue(TEXT("virou baixa"), City.Run(MakeUnique<FCmdSetBuildingClass>(House, 0)));
		}
		const int32 First = City.FindType(Cabin);
		int32 Second = INDEX_NONE;
		City.Sim->GetBuildings().ForEach([&](int32 Index, const FBuilding& B) { Second = Index != First && B.Type == Cabin ? Index : Second; });
		City.Sim->GetBuildingsMutable().SetOccupants(First, 5);
		City.Sim->GetBuildingsMutable().SetOccupants(Second, 0);
		const FBuilding Before = City.Sim->GetBuildings().Get(First);
		TestTrue(TEXT("sobe para o lote maior"), City.Run(MakeUnique<FCmdLevelUpBuilding>(First)));
		const int32 Upgraded = City.FindType(Popular);
		if (!TestTrue(TEXT("tem a casa popular"), Upgraded != INDEX_NONE))
		{
			return;
		}
		const FBuilding& After = City.Sim->GetBuildings().Get(Upgraded);
		TestEqual(TEXT("ocupa quatro células"), After.Cells.Num(), 4);
		bool bCovers = true;
		for (const FVector2D& Old : Before.CellCenters)
		{
			bCovers &= After.CellCenters.ContainsByPredicate([&Old](const FVector2D& New) { return FVector2D::Distance(Old, New) < 0.5; });
		}
		TestTrue(TEXT("o lote novo contém o velho"), bCovers);
		TestEqual(TEXT("nasce vazio"), After.Occupants, 0);
		TestEqual(TEXT("quem morava foi para a outra casa da baixa"), City.Sim->GetBuildings().Get(Second).Occupants, 5);
		TestEqual(TEXT("ninguém foi embora"), City.Sim->GetEconomy().GetMigration().Displaced, 0);
		TestEqual(TEXT("grade sã"), City.Sim->GetZones().Validate(City.Sim->GetRoads(), City.Data).Num(), 0);
		TestEqual(TEXT("prédios sãos"), City.Sim->GetBuildings().Validate(City.Sim->GetZones()).Num(), 0);
	});

	It(TEXT("lote ocupado ou que acaba na faixa: o prédio não sobe e fica como estava"), [this]()
	{
		for (FBuildingType& Type : City.Data.Buildings.Types)
		{
			if (City.Data.Zones.Types[Type.Zone].Role == EZoneRole::Housing && Type.Level == 1)
			{
				Type.WidthCells = 1;
				Type.DepthCells = 2;
			}
		}
		const int32 Cabin = City.AddType(TEXT("cabana_teste"), TEXT("residencial"), 1, 1, 2, 2, 0, ECitizenClass::Low);
		City.AddType(TEXT("popular_teste"), TEXT("residencial"), 2, 2, 2, 6, 0, ECitizenClass::Low);
		City.Start();
		City.Road(FVector2D(-160, 0), FVector2D(160, 0));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(-150, 6), FVector2D(-150, -6));
		City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, 0.1), FVector2D(170, 50)), City.Zone(TEXT("residencial"))));
		// A faixa inteira cheia de casas: ninguém tem vizinho livre.
		City.Run(MakeUnique<FCmdGrowBuildings>(500, City.Zone(TEXT("residencial"))));
		int32 House = INDEX_NONE;
		City.Sim->GetBuildings().ForEach([&](int32 Index, const FBuilding& B) { House = House == INDEX_NONE && !B.IsPublic() ? Index : House; });
		TestTrue(TEXT("virou baixa"), City.Run(MakeUnique<FCmdSetBuildingClass>(House, 0)));
		const int32 Low = City.FindType(Cabin);
		const int32 CountBefore = City.Sim->GetBuildings().Num();
		AddExpectedMessage(TEXT("não coube no lote"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		City.Run(MakeUnique<FCmdLevelUpBuilding>(Low));
		TestTrue(TEXT("continua a cabana"), City.Sim->GetBuildings().IsAlive(Low) && City.Sim->GetBuildings().Get(Low).Type == Cabin);
		TestEqual(TEXT("nada demolido"), City.Sim->GetBuildings().Num(), CountBefore);
	});

	It(TEXT("o nível de nascer segue o marco, e o nível máximo do marco segura a subida"), [this]()
	{
		const int32 Housing = City.Zone(TEXT("residencial"));
		FBirthLevel Rule;
		Rule.Milestone = 0;
		Rule.Zone = Housing;
		Rule.Class = static_cast<int32>(ECitizenClass::Middle);
		Rule.Level = 2;
		City.Data.Buildings.BirthLevels.Add(Rule);
		City.Start();
		City.Road(FVector2D(-160, 0), FVector2D(160, 0));
		QuadraTest::PlaceUtilities(*City.Sim, FVector2D(-150, 6), FVector2D(-150, -6));
		City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, 0.1), FVector2D(170, 50)), Housing));
		City.Run(MakeUnique<FCmdGrowBuildings>(20, Housing));
		int32 MinLevel = 9;
		City.Sim->GetBuildings().ForEach([&](int32, const FBuilding& B)
		{
			MinLevel = B.IsPublic() ? MinLevel : FMath::Min(MinLevel, City.Data.Buildings.Types[B.Type].Level);
		});
		TestEqual(TEXT("a média nasce no nível 2"), MinLevel, 2);
		TestEqual(TEXT("o máximo do marco, sem o campo, é o 5"), City.Data.Progression.MaxLevelAt(0), 5);
	});

	It(TEXT("desbloqueio por prédio (trava), por população e por governo (ao vivo)"), [this]()
	{
		const TCHAR* Text = TEXT(R"({ "itens": [
			{ "tipo": "zona", "id": "comercial", "requisitos": [{ "predio": "delegacia" }] },
			{ "tipo": "estrada", "id": "avenida", "requisitos": [{ "populacao": 1000 }] }
		] })");
		TArray<FString> Errors;
		TestTrue(TEXT("desbloqueios lidos"), FUnlocksConfig::Build(Text, City.Data, City.Data.Unlocks, Errors));
		City.Start();
		City.Road(FVector2D(-160, 0), FVector2D(160, 0));
		const int32 Commerce = City.Zone(TEXT("comercial"));
		AddExpectedMessage(TEXT("recusado"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);
		TestFalse(TEXT("comércio bloqueado sem delegacia"), City.Sim->IsUnlocked(EUnlockKind::Zone, Commerce));
		TestFalse(TEXT("pintar comércio é recusado"), City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-170, -50), FVector2D(170, -0.1)), Commerce)));
		TestTrue(TEXT("o motivo cita o prédio"), City.Sim->UnlockReason(EUnlockKind::Zone, Commerce).ToString().Contains(TEXT("funcionando")));
		bool bPlaced = false;
		for (int32 Try = 0; Try < 8 && !bPlaced; ++Try)
		{
			bPlaced = City.Place(FVector2D(-40 + Try * 16.0, 6), TEXT("delegacia"));
		}
		TestTrue(TEXT("pôs a delegacia"), bPlaced);
		City.Days(1);
		TestTrue(TEXT("com a delegacia, liberado"), City.Sim->IsUnlocked(EUnlockKind::Zone, Commerce));
		int32 Police = INDEX_NONE;
		City.Sim->GetBuildings().ForEach([&](int32 Index, const FBuilding& B) { Police = B.IsPublic() && City.Data.Services.Types[B.PublicType].Id == TEXT("delegacia") ? Index : Police; });
		City.Run(MakeUnique<FCmdDemolishPublicBuilding>(Police));
		City.Days(1);
		TestTrue(TEXT("demolir a delegacia não trava de novo"), City.Sim->IsUnlocked(EUnlockKind::Zone, Commerce));

		const int32 Avenue = City.Data.Roads.FindType(TEXT("avenida"));
		City.Sim->ReachPopulation(999);
		TestFalse(TEXT("999 habitantes não liberam a avenida"), City.Sim->IsUnlocked(EUnlockKind::Road, Avenue));
		City.Sim->ReachPopulation(1000);
		TestTrue(TEXT("1000 liberam"), City.Sim->IsUnlocked(EUnlockKind::Road, Avenue));

		const int32 Curfew = City.Data.Politics.FindPolicy(TEXT("toque_de_recolher"));
		TestFalse(TEXT("toque de recolher bloqueado na república"), City.Sim->IsUnlocked(EUnlockKind::Policy, Curfew));
		TestTrue(TEXT("virou ditadura"), City.Run(MakeUnique<FCmdSetGovernment>(City.Data.Politics.FindGovernment(TEXT("ditadura")))));
		TestTrue(TEXT("liberado na ditadura"), City.Sim->IsUnlocked(EUnlockKind::Policy, Curfew));
		TestTrue(TEXT("voltou à república"), City.Run(MakeUnique<FCmdSetGovernment>(City.Data.Politics.FindGovernment(TEXT("republica")))));
		TestFalse(TEXT("governo vale ao vivo: travou de novo"), City.Sim->IsUnlocked(EUnlockKind::Policy, Curfew));
	});

	It(TEXT("save guarda o liberado por prédio e à mão; save de antes do M14 mantém o que o marco liberou"), [this]()
	{
		const TCHAR* Text = TEXT(R"({ "itens": [
			{ "tipo": "zona", "id": "industrial", "requisitos": [{ "predio": "delegacia" }] },
			{ "tipo": "estrada", "id": "avenida", "requisitos": [{ "populacao": 1000 }] }
		] })");
		TArray<FString> Errors;
		TestTrue(TEXT("desbloqueios lidos"), FUnlocksConfig::Build(Text, City.Data, City.Data.Unlocks, Errors));
		City.Start();
		const int32 Industry = City.Zone(TEXT("industrial"));
		const int32 Avenue = City.Data.Roads.FindType(TEXT("avenida"));
		City.Sim->ReachPopulation(1200);
		TestTrue(TEXT("liberou a indústria à mão"), City.Run(MakeUnique<FCmdForceUnlock>(TEXT("zona:industrial"))));
		TestTrue(TEXT("indústria liberada"), City.Sim->IsUnlocked(EUnlockKind::Zone, Industry));
		TArray<uint8> Bytes;
		QuadraSave::Write(*City.Sim, TEXT("7.0.0"), Bytes);
		FCitySimulation Fresh;
		Fresh.StartNew(City.Data);
		FText Error;
		TestTrue(FString::Printf(TEXT("leu (%s)"), *Error.ToString()), QuadraSave::Read(Fresh, Bytes, Error));
		TestTrue(TEXT("o liberado à mão voltou"), Fresh.IsUnlocked(EUnlockKind::Zone, Industry));
		TestTrue(TEXT("a avenida pela população voltou"), Fresh.IsUnlocked(EUnlockKind::Road, Avenue));
		TestEqual(TEXT("mesmo estado"), QuadraSave::HashState(Fresh), QuadraSave::HashState(*City.Sim));

		// Sem a seção de desbloqueio (como um save da 6.0.0): o marco e a população continuam valendo.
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
				if (FString(Name) == TEXT("UNLK"))
				{
					continue;
				}
				Out << Tag << Version << Size;
				Out.Serialize(Payload.GetData(), Size);
			}
		}
		FCitySimulation Older;
		Older.StartNew(City.Data);
		TestTrue(FString::Printf(TEXT("leu o save sem desbloqueio (%s)"), *Error.ToString()), QuadraSave::Read(Older, Old, Error));
		TestTrue(TEXT("a avenida continua liberada"), Older.IsUnlocked(EUnlockKind::Road, Avenue));
		TestFalse(TEXT("o liberado à mão não existia antes"), Older.IsUnlocked(EUnlockKind::Zone, Industry));
	});

	It(TEXT("save guarda a classe dos prédios e o ruído; save de antes do M14 pega a classe do tipo"), [this]()
	{
		City.Start();
		City.Town();
		City.Days(3);
		int32 House = INDEX_NONE;
		City.Sim->GetBuildings().ForEach([&](int32 Index, const FBuilding& B)
		{
			House = House == INDEX_NONE && !B.IsPublic() && City.Data.Zones.Types[B.Zone].Role == EZoneRole::Housing ? Index : House;
		});
		City.Sim->GetBuildingsMutable().SetClassForTests(House, 2);
		TArray<uint8> Bytes;
		QuadraSave::Write(*City.Sim, TEXT("7.0.0"), Bytes);
		FCitySimulation Fresh;
		Fresh.StartNew(City.Data);
		FText Error;
		TestTrue(TEXT("leu"), QuadraSave::Read(Fresh, Bytes, Error));
		TestEqual(TEXT("a classe voltou"), Fresh.GetBuildings().Get(House).Class, 2);
		TestEqual(TEXT("o ruído voltou"), Fresh.GetLandValue().NoiseAt(FVector2D(0, -20)), City.Sim->GetLandValue().NoiseAt(FVector2D(0, -20)));
		TestEqual(TEXT("mesmo estado"), QuadraSave::HashState(Fresh), QuadraSave::HashState(*City.Sim));
		for (int32 i = 0; i < 2 * City.Data.General.StepsPerDay; ++i)
		{
			City.Sim->Step();
			Fresh.Step();
		}
		TestEqual(TEXT("dois dias depois, o mesmo estado"), Fresh.ComputeStateHash(), City.Sim->ComputeStateHash());
	});
}

#endif
