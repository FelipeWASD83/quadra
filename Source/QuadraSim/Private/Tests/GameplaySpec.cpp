#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySimulation.h"
#include "EconomyCommands.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "ZoneCommands.h"
#include "Misc/Paths.h"

/**
 * Ajustes de jogabilidade da 11.2: a trava de crescimento que ele achou jogando (a cidade parava perto de 1000 e
 * desabava depois dos serviços), a subida de nível com freio e a demanda de zona travada.
 */
BEGIN_DEFINE_SPEC(FQuadraGameplaySpec, "Quadra.Sim.Jogabilidade", QUADRA_TEST_FLAGS)
END_DEFINE_SPEC(FQuadraGameplaySpec)

void FQuadraGameplaySpec::Define()
{
	It(TEXT("cidade de 1000 com uma usina e o escritório travado não desaba depois dos serviços"), [this]()
	{
		// A partida dele de 31/10/2026: uma usina, uma estação de água, sem esgoto, os serviços do bairro de uma vez.
		// Até a 11.1 uns 150 prédios subiam no mesmo dia, a energia estourava e uns 180 eram abandonados.
		FCityData Data;
		TArray<FString> Errors;
		if (!FCityData::LoadFromDirectory(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")), Data, Errors))
		{
			AddError(FString::Join(Errors, TEXT(" | ")));
			return;
		}
		FCitySimulation City;
		City.StartNew(Data);
		City.AddMoney(1000000);
		auto Run = [&City](TUniquePtr<FCityCommand> Command)
		{
			City.Enqueue(MoveTemp(Command));
			City.ApplyPendingCommands();
		};
		constexpr double Half = 240.0;
		for (int32 Axis = 0; Axis < 2; ++Axis)
		{
			for (int32 i = 0; i <= 6; ++i)
			{
				FRoadRequest Request;
				const double Line = -Half + i * 80.0;
				Request.From = Axis == 0 ? FVector2D(-Half, Line) : FVector2D(Line, -Half);
				Request.To = Axis == 0 ? FVector2D(Half, Line) : FVector2D(Line, Half);
				Run(MakeUnique<FCmdBuildRoad>(Request));
			}
		}
		{
			const FVector2D Inner = City.GetTrade().GetConnectionInner();
			FRoadRequest Request;
			Request.From = FVector2D(FMath::Clamp(Inner.X, -Half, Half), FMath::Clamp(Inner.Y, -Half, Half));
			Request.To = Inner;
			Run(MakeUnique<FCmdBuildRoad>(Request));
		}
		TArray<FVector2D> Ring;
		for (double X = -224.0; X <= 224.0; X += 16.0)
		{
			Ring.Add(FVector2D(X, Half + 6.0));
			Ring.Add(FVector2D(X, -Half - 6.0));
			Ring.Add(FVector2D(-Half - 6.0, X));
			Ring.Add(FVector2D(Half + 6.0, X));
		}
		TSet<int32> Used;
		auto Place = [&](const TCHAR* Id)
		{
			const int32 Type = Data.Services.FindType(Id);
			for (const FVector2D& At : Ring)
			{
				FText Reason;
				const TArray<int32> Cells = FCmdPlacePublicBuilding::FootprintAt(City, At, Type, Reason);
				if (Cells.Num() > 0 && !Cells.ContainsByPredicate([&Used](int32 Cell) { return Used.Contains(Cell); }))
				{
					const int64 Before = City.GetAppliedCount();
					Run(MakeUnique<FCmdPlacePublicBuilding>(At, Type));
					if (City.GetAppliedCount() > Before)
					{
						Used.Append(Cells);
						return true;
					}
				}
			}
			return false;
		};
		TestTrue(TEXT("pôs a usina"), Place(TEXT("usina")));
		TestTrue(TEXT("pôs a estação de água"), Place(TEXT("estacao_agua")));
		Place(TEXT("escola_fundamental"));
		Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-Half, -Half), FVector2D(Half, 80.0)), 0));
		Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-Half, 80.0), FVector2D(0.0, Half)), 1));
		Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(0.0, 80.0), FVector2D(Half, Half)), 2));
		const int32 Office = Data.Zones.FindType(TEXT("escritorio"));

		bool bServices = false;
		bool bOfficeLockedNear1000 = false;
		int64 BeforeServices = 0;
		int32 MostAbandoned = 0;
		int32 LeftDisplaced = 0;
		for (int32 Day = 1; Day <= 200; ++Day)
		{
			for (int32 s = 0; s < Data.General.StepsPerDay; ++s)
			{
				City.Step();
			}
			City.ApplyPendingCommands();
			const int64 Residents = City.GetEconomy().GetStats().Residents;
			if (Office != INDEX_NONE && Residents >= 700 && Residents <= 1300 && !City.IsUnlocked(EUnlockKind::Zone, Office))
			{
				bOfficeLockedNear1000 = true;
				TestEqual(TEXT("zona travada não tem demanda"), City.GetEconomy().GetDemand(Office), 0.0);
			}
			if (!bServices && City.GetProgression().GetReached() >= 2)
			{
				bServices = true;
				BeforeServices = Residents;
				for (const TCHAR* Id : { TEXT("delegacia"), TEXT("bombeiros"), TEXT("posto_saude"), TEXT("coleta_lixo"), TEXT("aterro"), TEXT("parque"),
					TEXT("biblioteca"), TEXT("praca"), TEXT("delegacia"), TEXT("bombeiros"), TEXT("posto_saude") })
				{
					Place(Id);
				}
			}
			MostAbandoned = FMath::Max(MostAbandoned, City.GetServices().GetAbandoned());
			LeftDisplaced += City.GetEconomy().GetMigration().Displaced;
		}
		const int64 Residents = City.GetEconomy().GetStats().Residents;
		const FServiceTotals& Power = City.GetServices().GetTotals(EServiceKind::Power);
		AddInfo(FString::Printf(TEXT("antes dos serviços %lld moradores, no dia 200 %lld; abandonados no máximo %d; energia %.0f de %.0f"),
			BeforeServices, Residents, MostAbandoned, Power.Demand, Power.Capacity));
		TestTrue(TEXT("chegou no bairro e pôs os serviços"), bServices);
		TestTrue(TEXT("o escritório estava travado perto de 1000 moradores"), bOfficeLockedNear1000 || Office == INDEX_NONE);
		TestTrue(FString::Printf(TEXT("a população não caiu depois dos serviços (%lld, antes %lld)"), Residents, BeforeServices), Residents >= BeforeServices);
		TestTrue(FString::Printf(TEXT("ninguém foi abandonado por falta de energia (%d)"), MostAbandoned), MostAbandoned <= 2);
		TestTrue(FString::Printf(TEXT("a energia não passou da capacidade (%.0f de %.0f)"), Power.Demand, Power.Capacity), Power.Demand <= Power.Capacity + 0.5);
		TestEqual(TEXT("nenhum desalojado foi embora"), LeftDisplaced, 0);
	});

	It(TEXT("escritório travado passa as vagas dele ao comércio e à indústria"), [this]()
	{
		// Os dados de teste não têm escritório: aqui valem os de verdade.
		FCityData Data;
		TArray<FString> Errors;
		if (!FCityData::LoadFromDirectory(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")), Data, Errors))
		{
			AddError(FString::Join(Errors, TEXT(" | ")));
			return;
		}
		const int32 Office = Data.Zones.FindType(TEXT("escritorio"));
		const int32 Industry = Data.Zones.Types.IndexOfByPredicate([](const FZoneType& Z) { return Z.Role == EZoneRole::Industry; });
		const int32 Commerce = Data.Zones.Types.IndexOfByPredicate([](const FZoneType& Z) { return Z.Role == EZoneRole::Commerce; });
		if (Office == INDEX_NONE || Industry == INDEX_NONE || Commerce == INDEX_NONE)
		{
			AddError(TEXT("os dados de teste precisam de escritório, indústria e comércio"));
			return;
		}
		// Mil moradores, quase tudo da média, todo mundo empregado: a parte do escritório não tem vaga nenhuma.
		FCityStats S;
		S.Residents = 1000;
		S.Workforce = 550;
		S.WorkforceByClass[1] = 550;
		S.ResidentsByClass[1] = 1000;
		S.Jobs = S.Employed = S.EmployedByClass[1] = 550;
		S.JobsByRole[1] = 200;
		S.JobsByRole[2] = 350;
		TArray<int32> Taxes;
		Taxes.Init(Data.Economy.DefaultTax, Data.Zones.Types.Num());
		FEconomyExtras Open, Locked;
		Locked.LockedZones.Init(false, Data.Zones.Types.Num());
		Locked.LockedZones[Office] = true;
		TArray<double> WithOffice, WithoutOffice;
		FEconomy::ComputeDemand(S, Data, Taxes, WithOffice, &Open);
		FEconomy::ComputeDemand(S, Data, Taxes, WithoutOffice, &Locked);
		TestTrue(TEXT("aberto, o escritório tem demanda"), WithOffice[Office] > 0.0);
		TestEqual(TEXT("travado, o escritório fica sem demanda"), WithoutOffice[Office], 0.0);
		TestTrue(FString::Printf(TEXT("a indústria ganha (%.3f > %.3f)"), WithoutOffice[Industry], WithOffice[Industry]), WithoutOffice[Industry] > WithOffice[Industry]);
		TestTrue(FString::Printf(TEXT("o comércio ganha (%.3f > %.3f)"), WithoutOffice[Commerce], WithOffice[Commerce]), WithoutOffice[Commerce] > WithOffice[Commerce]);
	});

	It(TEXT("subida de nível: um nível por vez, prazo em cada nível e uma por quadrado no freio"), [this]()
	{
		FCityData Data = QuadraTest::LoadFixture(*this);
		Data.Economy.BuildingsPerDayAtFullDemand = 0.0;
		Data.Economy.UnemploymentWeight = 0.0;
		FLandValueConfig& L = Data.LandValue;
		L.DaysToLevelUp = 10;
		L.AreaLimitM = 128.0;
		L.AreaLimitDays = 15;
		L.DailyLimitShare = 0.0;
		FCitySimulation City;
		City.StartNew(Data);
		City.AddMoney(1000000000);
		auto Run = [&City](TUniquePtr<FCityCommand> Command)
		{
			City.Enqueue(MoveTemp(Command));
			City.ApplyPendingCommands();
		};
		{
			FRoadRequest Request;
			Request.From = FVector2D(-80, 0);
			Request.To = FVector2D(80, 0);
			Run(MakeUnique<FCmdBuildRoad>(Request));
		}
		QuadraTest::PlaceUtilities(City, FVector2D(-70, 6), FVector2D(-70, -6));
		AddExpectedMessage(TEXT("recusado"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);
		for (const TCHAR* Id : { TEXT("delegacia"), TEXT("bombeiros"), TEXT("posto_saude"), TEXT("coleta_lixo") })
		{
			bool bPlaced = false;
			for (int32 Try = 0; Try < 16 && !bPlaced; ++Try)
			{
				const int64 Applied = City.GetAppliedCount();
				Run(MakeUnique<FCmdPlacePublicBuilding>(FVector2D(-40 + (Try % 8) * 16.0, Try < 8 ? -6.0 : 6.0), Data.Services.FindType(Id)));
				bPlaced = City.GetAppliedCount() > Applied;
			}
		}
		Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-90, 0.1), FVector2D(90, 50)), 0));
		Run(MakeUnique<FCmdGrowBuildings>(100, 0));

		// Os quadrados de 128 m que a rua atravessa: de x -80 a 80 são dois (o corte é no zero).
		TSet<FIntPoint> Squares;
		TMap<int32, TPair<int32, int32>> Seen;
		City.GetBuildings().ForEach([&](int32 Index, const FBuilding& B)
		{
			if (!B.IsPublic())
			{
				Squares.Add(FIntPoint(FMath::FloorToInt32(B.Center.X / L.AreaLimitM), FMath::FloorToInt32(B.Center.Y / L.AreaLimitM)));
				Seen.Add(Index, { Data.Buildings.Types[B.Type].Level, 0 });
			}
		});
		const int32 Houses = Seen.Num();
		TestTrue(FString::Printf(TEXT("cresceram casas para subir (%d)"), Houses), Houses >= 6);
		int64 UpsBefore = City.GetLandValue().GetLevelUps();
		int32 Jumps = 0, Early = 0, Crowded = 0;
		for (int32 Day = 1; Day <= 60; ++Day)
		{
			for (int32 s = 0; s < Data.General.StepsPerDay; ++s)
			{
				City.Step();
			}
			const int64 Ups = City.GetLandValue().GetLevelUps();
			Crowded += Ups - UpsBefore > Squares.Num() ? 1 : 0;
			UpsBefore = Ups;
			TMap<int32, TPair<int32, int32>> Now;
			City.GetBuildings().ForEach([&](int32 Index, const FBuilding& B)
			{
				if (B.IsPublic())
				{
					return;
				}
				const int32 Level = Data.Buildings.Types[B.Type].Level;
				const TPair<int32, int32>* Before = Seen.Find(Index);
				const int32 DaysAtLevel = Before && Before->Key == Level ? Before->Value + 1 : 0;
				if (Before && Level > Before->Key)
				{
					Jumps += Level - Before->Key > 1 ? 1 : 0;
					// Subiu de novo antes do prazo do nível em que estava.
					Early += Before->Key > 1 && Before->Value + 1 < L.DaysToLevelUp ? 1 : 0;
				}
				Now.Add(Index, { Level, DaysAtLevel });
			});
			Seen = MoveTemp(Now);
		}
		const int64 TotalUps = City.GetLandValue().GetLevelUps();
		AddInfo(FString::Printf(TEXT("%d casas em %d quadrados; %lld subidas em 60 dias"), Houses, Squares.Num(), TotalUps));
		TestEqual(TEXT("nenhum prédio pulou nível"), Jumps, 0);
		TestEqual(TEXT("nenhum subiu antes do prazo do nível"), Early, 0);
		TestEqual(TEXT("nenhum dia teve mais subidas que quadrados"), Crowded, 0);
		// Primeira leva no dia 10, depois uma por quadrado a cada 15 dias: dias 10, 25, 40 e 55.
		TestTrue(FString::Printf(TEXT("o freio segura: no máximo 4 por quadrado em 60 dias (%lld)"), TotalUps), TotalUps <= Squares.Num() * 4);
		TestTrue(TEXT("mas sobe"), TotalUps > 0);
	});

	It(TEXT("desalojado sem casa da classe acha casa de outra classe antes de ir embora"), [this]()
	{
		FCityData Data = QuadraTest::LoadFixture(*this);
		FCitySimulation City;
		City.StartNew(Data);
		City.AddMoney(1000000000);
		{
			FRoadRequest Request;
			Request.From = FVector2D(-80, 0);
			Request.To = FVector2D(80, 0);
			City.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
			City.ApplyPendingCommands();
		}
		QuadraTest::PlaceUtilities(City, FVector2D(-70, 6), FVector2D(-70, -6));
		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-90, 0.1), FVector2D(90, 50)), 0));
		City.Enqueue(MakeUnique<FCmdGrowBuildings>(4, 0));
		City.ApplyPendingCommands();
		// Todas as casas vazias, de qualquer classe; os desalojados dizem que são de uma classe sem casa nenhuma.
		TSet<int32> Classes;
		int32 Capacity = 0;
		City.GetBuildings().ForEach([&](int32, const FBuilding& B)
		{
			if (!B.IsPublic())
			{
				Classes.Add(B.Class);
				Capacity += FMath::FloorToInt32(Data.Buildings.Types[B.Type].Households * Data.Economy.PeoplePerHousehold);
			}
		});
		int32 Homeless = INDEX_NONE;
		for (int32 Class = 0; Class < CitizenClassCount && Homeless == INDEX_NONE; ++Class)
		{
			Homeless = Classes.Contains(Class) ? INDEX_NONE : Class;
		}
		if (Homeless == INDEX_NONE || Capacity < 4)
		{
			AddWarning(TEXT("as casas de teste cobriram todas as classes; nada a conferir"));
			return;
		}
		const int32 Placed = City.GetEconomyMutable().Rehouse(City.GetBuildingsMutable(), Data, Homeless, 4, TSet<int32>());
		TestEqual(TEXT("os quatro acharam casa"), Placed, 4);
		TestEqual(TEXT("ninguém saiu como desalojado"), City.GetEconomy().GetMigration().Displaced, 0);
	});
}

#endif
