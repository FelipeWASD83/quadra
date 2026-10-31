#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BuildingSet.h"
#include "CitySave.h"
#include "CitySimulation.h"
#include "EconomyCommands.h"
#include "EducationCommands.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "ZoneCommands.h"

namespace
{
	/** Partida de teste do M17: dados de teste com a educação ligada, escolas e cemitério nos prédios públicos. */
	struct FSchoolCity
	{
		FCityData Data;
		TUniquePtr<FCitySimulation> Sim;

		int32 AddPublic(const TCHAR* Id, EServiceKind Kind, int32 Level, bool bPrivate, double Capacity, double Radius, int32 Width = 3, int32 Depth = 3)
		{
			FPublicBuildingType& T = Data.Services.Types.AddDefaulted_GetRef();
			T.Id = Id;
			T.Name = Id;
			T.Service = Kind;
			T.WidthCells = Width;
			T.DepthCells = Depth;
			T.Capacity = Capacity;
			T.RadiusM = Radius;
			T.SchoolLevel = Level;
			T.bPrivateSchool = bPrivate;
			return Data.Services.Types.Num() - 1;
		}

		void Prepare(FAutomationTestBase& Test)
		{
			Data = QuadraTest::LoadFixture(Test);
			Data.Economy.BuildingsPerDayAtFullDemand = 0.0;
			Data.Education.bEnabled = true;
			AddPublic(TEXT("escola_fundamental"), EServiceKind::Education, 1, false, 300.0, 400.0);
			AddPublic(TEXT("escola_media"), EServiceKind::Education, 2, false, 300.0, 400.0);
			AddPublic(TEXT("faculdade"), EServiceKind::Education, 3, false, 300.0, 600.0);
			AddPublic(TEXT("universidade"), EServiceKind::Education, 4, false, 500.0, 800.0);
			AddPublic(TEXT("escola_privada_fundamental"), EServiceKind::Education, 1, true, 200.0, 400.0, 2, 2);
			AddPublic(TEXT("cemiterio"), EServiceKind::Cemetery, 0, false, 50.0, 8.0);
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

		bool Road(const FVector2D& From, const FVector2D& To)
		{
			FRoadRequest Request;
			Request.From = From;
			Request.To = To;
			Request.Type = Data.Roads.FindType(TEXT("rua"));
			return Run(MakeUnique<FCmdBuildRoad>(Request));
		}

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

		/** Uma rua com casas ao norte; devolve a primeira casa. */
		int32 Houses(double Y, int32 Count = 20)
		{
			Road(FVector2D(-296, Y), FVector2D(296, Y));
			QuadraTest::PlaceUtilities(*Sim, FVector2D(-280, Y - 6), FVector2D(-240, Y - 6));
			Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-300, Y + 0.1), FVector2D(300, Y + 50)), Data.Zones.FindType(TEXT("residencial"))));
			Run(MakeUnique<FCmdGrowBuildings>(Count, Data.Zones.FindType(TEXT("residencial"))));
			int32 First = INDEX_NONE;
			Sim->GetBuildings().ForEach([&](int32 Index, const FBuilding& B)
			{
				if (First == INDEX_NONE && !B.IsPublic() && B.Center.Y > Y && B.Center.Y < Y + 60)
				{
					First = Index;
				}
			});
			return First;
		}

		/** Só a casa dada tem gente: as outras ficam vazias, e na dada fica o que o teste puser. */
		void EmptyAllBut(int32 Keep)
		{
			TArray<int32> Others;
			Sim->GetBuildings().ForEach([&](int32 Index, const FBuilding& B) { if (!B.IsPublic() && Index != Keep) { Others.Add(Index); } });
			for (const int32 Index : Others)
			{
				Sim->GetBuildingsMutable().SetOccupants(Index, 0);
			}
		}

		/** Zera a coorte da casa e põe People na faixa e nível dados. */
		void Fill(int32 House, int32 Band, int32 Level, double People)
		{
			for (int32 b = 0; b < AgeBandCount; ++b)
			{
				for (int32 l = 0; l < EducationLevelCount; ++l)
				{
					Run(MakeUnique<FCmdSetCohort>(House, b, l, b == Band && l == Level ? People : 0.0));
				}
			}
		}

		void Days(int32 Count) { Sim->AdvanceEducationDays(Count); }

		const FCohort& Cohort(int32 House) const { return *Sim->GetEducation().Find(House); }
	};
}

BEGIN_DEFINE_SPEC(FQuadraEducationSpec, "Quadra.Sim.Education", QUADRA_TEST_FLAGS)
	FSchoolCity City;
END_DEFINE_SPEC(FQuadraEducationSpec)

void FQuadraEducationSpec::Define()
{
	BeforeEach([this]() { City.Prepare(*this); });
	AfterEach([this]() { City.Sim.Reset(); });

	It(TEXT("o alcance da escola anda pela rede: sem ligação ninguém se matricula; ligada, sim"), [this]()
	{
		City.Start();
		City.Road(FVector2D(-296, -120), FVector2D(296, -120));
		const int32 School = City.Place(FVector2D(-232, -126), TEXT("escola_fundamental"));
		const int32 House = City.Houses(0.0, 4);
		if (!TestTrue(TEXT("escola e casa"), School != INDEX_NONE && House != INDEX_NONE))
		{
			return;
		}
		City.EmptyAllBut(House);
		City.Fill(House, 1, 0, 40.0);
		City.Days(1);
		TestEqual(TEXT("sem ligação, ninguém estuda (a 120 m em linha reta)"), City.Sim->GetEducation().GetStats().Enrolled[0], 0.0, 0.01);
		City.Road(FVector2D(-296, -120), FVector2D(-296, 0));
		City.Days(1);
		AddInfo(FString::Printf(TEXT("depois de ligar: %.1f de %.1f estudando"), City.Sim->GetEducation().GetStats().Enrolled[0], City.Sim->GetEducation().GetStats().Wanting[0]));
		TestTrue(TEXT("com a ligação (uns 400 m pela rede), estudam"), City.Sim->GetEducation().GetStats().Enrolled[0] > 30.0);
	});

	It(TEXT("a matrícula para na capacidade da escola"), [this]()
	{
		City.Data.Services.Types[City.Data.Services.FindType(TEXT("escola_fundamental"))].Capacity = 25.0;
		City.Start();
		const int32 House = City.Houses(0.0, 4);
		City.Place(FVector2D(0, -6), TEXT("escola_fundamental"));
		City.EmptyAllBut(House);
		City.Fill(House, 1, 0, 60.0);
		City.Days(1);
		const FEducationStats& S = City.Sim->GetEducation().GetStats();
		TestEqual(TEXT("25 estudam"), S.Enrolled[0], 25.0, 0.01);
		TestTrue(TEXT("e os outros querem"), S.Wanting[0] > 55.0);
	});

	It(TEXT("envelhecer e formar nos números certos"), [this]()
	{
		City.Data.Education.DaysPerYear = 30.0;
		City.Data.Education.BirthsPerAdultYear = 0.0;
		for (double& D : City.Data.Education.DeathsPerYear)
		{
			D = 0.0;
		}
		City.Start();
		const int32 House = City.Houses(0.0, 4);
		City.Place(FVector2D(0, -6), TEXT("escola_fundamental"));
		City.EmptyAllBut(House);
		City.Fill(House, 1, 0, 100.0);
		City.Days(1);
		const FCohort& C = City.Cohort(House);
		// Envelhece primeiro: 1/(9 anos x 30 dias) da faixa sobe; depois quem ficou e estuda forma na mesma fração.
		const double Aged = 100.0 / 270.0;
		const double Left = 100.0 - Aged;
		TestEqual(TEXT("subiram para a faixa de 15 a 17"), C.N[2][0], Aged, 1e-6);
		TestEqual(TEXT("formaram no fundamental"), C.N[1][1], Left / 270.0, 1e-6);
		TestEqual(TEXT("ficaram sem formar"), C.N[1][0], Left - Left / 270.0, 1e-6);
		TestEqual(TEXT("ninguém some (sem morte nem nascimento)"), C.Total(), 100.0, 1e-6);

		// Um ano inteiro de adulto: 1/40 por ano de 25 a 64 vira 65+.
		City.Fill(House, 4, 2, 120.0);
		City.Days(30);
		TestEqual(TEXT("um ano: 3% dos de 25 a 64 viram 65+"), City.Cohort(House).N[5][2], 120.0 * (1.0 - FMath::Pow(1.0 - 1.0 / 1200.0, 30.0)), 1e-6);
	});

	It(TEXT("decisão de estudar: imposto baixo no superior faz mais gente estudar, alto ou sem vaga derruba"), [this]()
	{
		City.Start();
		FCityStats Stats;
		for (int32 l = 0; l < EducationLevelCount; ++l)
		{
			Stats.WorkforceByLevel[l] = 100;
			Stats.EmployedByLevel[l] = 90;
		}
		const int32 Neutral[EducationLevelCount] = { 0, 0, 0, 0, 0 };
		const int32 Cheap[EducationLevelCount] = { 0, 0, 0, -10, 0 };
		const int32 Dear[EducationLevelCount] = { 0, 0, 0, 20, 0 };
		const double Base = FEducationSystem::StudyChance(3, City.Data, Stats, Neutral, 10, 0.0);
		const double Low = FEducationSystem::StudyChance(3, City.Data, Stats, Cheap, 10, 0.0);
		const double High = FEducationSystem::StudyChance(3, City.Data, Stats, Dear, 10, 0.0);
		AddInfo(FString::Printf(TEXT("chance de fazer superior: neutra %.3f, imposto -10 %.3f, imposto +20 %.3f"), Base, Low, High));
		TestTrue(TEXT("imposto menor no superior aumenta a procura"), Low > Base);
		TestTrue(TEXT("imposto alto demais derruba"), High < Base);
		TestTrue(TEXT("mensalidade também derruba"), FEducationSystem::StudyChance(3, City.Data, Stats, Neutral, 10, 1.0) < Base);
		Stats.EmployedByLevel[3] = 10;
		TestTrue(TEXT("sem vaga para quem se forma, menos gente estuda"), FEducationSystem::StudyChance(3, City.Data, Stats, Neutral, 10, 0.0) < Base);

		// Com o tempo: dois bairros iguais, um com imposto baixo no superior e outro alto. Mais gente forma no barato.
		auto Graduates = [this](int32 Bracket)
		{
			City.Sim.Reset();
			City.Start();
			const int32 House = City.Houses(0.0, 4);
			City.Place(FVector2D(0, -6), TEXT("faculdade"));
			// Emprego para quem tem médio: sem ele, estudar sempre vale a pena e o imposto não mudaria nada.
			City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-300, -50), FVector2D(300, -0.1)), City.Data.Zones.FindType(TEXT("industrial"))));
			City.Run(MakeUnique<FCmdGrowBuildings>(10, City.Data.Zones.FindType(TEXT("industrial"))));
			City.EmptyAllBut(House);
			City.Fill(House, 3, 2, 200.0);
			City.Sim->GetEconomyMutable().SetEduBracketTax(3, Bracket);
			City.Sim->GetEconomyMutable().Refresh(City.Sim->GetBuildings(), City.Sim->GetRoads(), City.Sim->GetData());
			City.Days(120);
			return City.Sim->GetEducation().GetStats().Graduated[2];
		};
		const double CheapGraduates = Graduates(-10);
		const double DearGraduates = Graduates(20);
		AddInfo(FString::Printf(TEXT("formados no superior em 4 anos: %.1f com imposto -10, %.1f com +20"), CheapGraduates, DearGraduates));
		TestTrue(TEXT("com o tempo, mais formados no superior barato"), CheapGraduates > DearGraduates);
	});

	It(TEXT("sem escola não forma ninguém; escola privada nasce só com demanda e quem pague"), [this]()
	{
		City.Data.Education.PrivateEveryDays = 1;
		City.Data.Education.PrivateMinUnserved = 20.0;
		City.Start();
		const int32 House = City.Houses(0.0, 6);
		City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-300, -50), FVector2D(300, -0.1)), City.Data.Zones.FindType(TEXT("comercial"))));
		City.EmptyAllBut(House);
		auto PrivateCount = [this]()
		{
			int32 Count = 0;
			City.Sim->GetBuildings().ForEach([&](int32, const FBuilding& B)
			{
				Count += B.IsPublic() && City.Data.Services.Types[B.PublicType].bPrivateSchool ? 1 : 0;
			});
			return Count;
		};
		// Classe baixa: ninguém para pagar, nada nasce.
		City.Sim->GetBuildingsMutable().SetClassForTests(House, 0);
		City.Fill(House, 1, 0, 60.0);
		City.Days(3);
		TestEqual(TEXT("sem renda, nenhuma privada"), PrivateCount(), 0);
		TestEqual(TEXT("sem escola, ninguém forma"), City.Sim->GetEducation().GetStats().Graduated[0], 0.0, 1e-9);
		// Classe média com 60 crianças sem vaga: nasce uma.
		City.Sim->GetBuildingsMutable().SetClassForTests(House, 1);
		City.Days(3);
		AddInfo(FString::Printf(TEXT("privadas: %d; estudando nelas: %.1f"), PrivateCount(), City.Sim->GetEducation().GetStats().EnrolledPrivate[0]));
		TestEqual(TEXT("com demanda e renda, uma privada"), PrivateCount(), 1);
		TestTrue(TEXT("e as crianças estudam nela"), City.Sim->GetEducation().GetStats().EnrolledPrivate[0] > 30.0);
		// Desapropriar: a cidade paga e o lugar fica livre.
		int32 School = INDEX_NONE;
		City.Sim->GetBuildings().ForEach([&](int32 Index, const FBuilding& B) { School = B.IsPublic() && City.Data.Services.Types[B.PublicType].bPrivateSchool ? Index : School; });
		const int64 Before = City.Sim->GetMoney();
		const int64 Price = FCmdExpropriateSchool::Indemnity(*City.Sim, School);
		TestTrue(TEXT("desapropriou"), City.Run(MakeUnique<FCmdExpropriateSchool>(School)));
		TestEqual(TEXT("pagou a indenização"), Before - City.Sim->GetMoney(), Price);
		TestTrue(TEXT("a indenização é de verdade"), Price > 0);
		TestEqual(TEXT("e a privada saiu"), PrivateCount(), 0);
	});

	It(TEXT("fuga de cérebros: superior sem vaga do nível vai embora; com vaga, fica"), [this]()
	{
		City.Start();
		const int32 House = City.Houses(0.0, 4);
		City.EmptyAllBut(House);
		City.Fill(House, 4, 3, 80.0);
		City.Sim->GetEconomyMutable().Refresh(City.Sim->GetBuildings(), City.Sim->GetRoads(), City.Sim->GetData());
		City.Days(30);
		const double Left = City.Sim->GetEducation().GetStats().Emigrated;
		AddInfo(FString::Printf(TEXT("em 30 dias sem vaga nenhuma: %.1f foram embora; moram %d"), Left, City.Sim->GetBuildings().Get(House).Occupants));
		TestTrue(TEXT("gente do superior foi embora"), Left > 5.0);
		TestTrue(TEXT("e a casa esvaziou junto"), City.Sim->GetBuildings().Get(House).Occupants < 75);
	});

	It(TEXT("a vaga pede educação: sem gente com o mínimo, fica aberta"), [this]()
	{
		City.Data.Education.MinEducation[2][0] = 3;
		City.Data.Education.MinEducation[2][1] = 3;
		City.Start();
		const int32 House = City.Houses(0.0, 4);
		City.Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-300, -50), FVector2D(300, -0.1)), City.Data.Zones.FindType(TEXT("industrial"))));
		City.Run(MakeUnique<FCmdGrowBuildings>(4, City.Data.Zones.FindType(TEXT("industrial"))));
		City.EmptyAllBut(House);
		City.Fill(House, 4, 1, 60.0);
		City.Sim->GetEconomyMutable().Refresh(City.Sim->GetBuildings(), City.Sim->GetRoads(), City.Sim->GetData());
		const FCityStats& S = City.Sim->GetEconomy().GetStats();
		AddInfo(FString::Printf(TEXT("vagas de superior %lld, livres %lld; trabalhadores de fundamental %lld, empregados %lld"), S.JobsByLevel[3], S.FreeJobsByLevel[3], S.WorkforceByLevel[1], S.EmployedByLevel[1]));
		TestTrue(TEXT("há vaga de superior"), S.JobsByLevel[3] > 0);
		TestEqual(TEXT("e ela fica toda aberta"), S.FreeJobsByLevel[3], S.JobsByLevel[3]);
		TestEqual(TEXT("ninguém de fundamental pega vaga de superior"), S.EmployedByLevel[1], int64(0));
		// Com gente de superior, a vaga enche.
		City.Fill(House, 4, 3, 60.0);
		City.Sim->GetEconomyMutable().Refresh(City.Sim->GetBuildings(), City.Sim->GetRoads(), City.Sim->GetData());
		TestTrue(TEXT("com superior, a vaga enche"), City.Sim->GetEconomy().GetStats().FreeJobsByLevel[3] < City.Sim->GetEconomy().GetStats().JobsByLevel[3]);
	});

	It(TEXT("quem morre vai para o cemitério; sem lugar, a cidade fica triste"), [this]()
	{
		City.Data.Education.DeathsPerYear[5] = 0.6;
		City.Start();
		const int32 House = City.Houses(0.0, 4);
		City.EmptyAllBut(House);
		City.Fill(House, 5, 1, 100.0);
		City.Days(5);
		TestTrue(TEXT("sem cemitério, falta lugar"), City.Sim->GetEducation().GetStats().bCemeteryFull);
		const int32 Cemetery = City.Place(FVector2D(0, -6), TEXT("cemiterio"));
		City.Days(1);
		TestFalse(TEXT("com cemitério, tem lugar"), City.Sim->GetEducation().GetStats().bCemeteryFull);
		TestTrue(TEXT("e ele guarda quem morreu"), City.Sim->GetBuildings().Get(Cemetery).Stored > 0.0);
		City.Days(40);
		TestTrue(TEXT("cemitério cheio (50 lugares) volta a faltar"), City.Sim->GetEducation().GetStats().bCemeteryFull);
	});

	It(TEXT("save com coortes, matrículas e escola privada volta igual e segue igual"), [this]()
	{
		City.Start();
		City.Houses(0.0, 8);
		City.Place(FVector2D(0, -6), TEXT("escola_fundamental"));
		City.Run(MakeUnique<FCmdAddResidents>(100000));
		for (int32 i = 0; i < 40 * City.Data.General.StepsPerDay; ++i)
		{
			City.Sim->Step();
		}
		TestTrue(TEXT("tem coorte"), City.Sim->GetEducation().GetStats().People[0] + City.Sim->GetEducation().GetStats().People[1] > 0.0);
		TArray<uint8> Bytes;
		QuadraSave::Write(*City.Sim, TEXT("teste"), Bytes);
		FCitySimulation Fresh;
		Fresh.StartNew(City.Data);
		FText Error;
		if (!TestTrue(FString::Printf(TEXT("leu (%s)"), *Error.ToString()), QuadraSave::Read(Fresh, Bytes, Error)))
		{
			return;
		}
		TestEqual(TEXT("mesmo estado"), QuadraSave::HashState(Fresh), QuadraSave::HashState(*City.Sim));
		for (int32 i = 0; i < 20 * City.Data.General.StepsPerDay; ++i)
		{
			City.Sim->Step();
			Fresh.Step();
		}
		TestEqual(TEXT("segue igual por 20 dias"), QuadraSave::HashState(Fresh), QuadraSave::HashState(*City.Sim));
		TestTrue(TEXT("coortes sãs"), City.Sim->GetEducation().Validate(City.Sim->GetBuildings()).Num() == 0);
	});
}

#endif
