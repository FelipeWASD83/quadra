#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySimulation.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "ZoneCommands.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

/**
 * Sonda da trava de crescimento (fora da suíte normal: filtro QuadraDiag). Uma cidade de 6 x 6 quarteirões
 * com os dados de verdade, montada como um jogador atento faria (energia e água acompanhando o consumo, os
 * serviços do bairro quando ele chega), rodando quatro anos. Cada dia vai para
 * Saved/QuadraDebug/diagnostico-trava.csv.
 */
BEGIN_DEFINE_SPEC(FQuadraDiagnosticSpec, "QuadraDiag.Trava", QUADRA_TEST_FLAGS)
END_DEFINE_SPEC(FQuadraDiagnosticSpec)

void FQuadraDiagnosticSpec::Define()
{
	for (const bool bAttentive : { false, true })
	{
	It(bAttentive ? TEXT("jogador atento: energia e água acompanham o consumo") : TEXT("como na partida dele: uma usina e uma estação de água"), [this, bAttentive]()
	{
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
		// Os lugares de prédio público: do lado de fora do anel, a 6 m da rua.
		TArray<FVector2D> Ring;
		for (double X = -224.0; X <= 224.0; X += 16.0)
		{
			Ring.Add(FVector2D(X, Half + 6.0));
			Ring.Add(FVector2D(X, -Half - 6.0));
			Ring.Add(FVector2D(-Half - 6.0, X));
			Ring.Add(FVector2D(Half + 6.0, X));
		}
		TSet<int32> Used;
		auto Place = [&](const TCHAR* Id) -> bool
		{
			const int32 Type = Data.Services.FindType(Id);
			if (Type == INDEX_NONE)
			{
				AddInfo(FString::Printf(TEXT("sem o tipo %s"), Id));
				return false;
			}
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
			AddInfo(FString::Printf(TEXT("não coube: %s"), Id));
			return false;
		};
		Place(TEXT("usina"));
		Place(TEXT("estacao_agua"));
		if (bAttentive)
		{
			Place(TEXT("tratamento_esgoto"));
		}
		Place(TEXT("escola_fundamental"));
		Place(TEXT("cemiterio"));
		Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-Half, -Half), FVector2D(Half, 80.0)), 0));
		Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-Half, 80.0), FVector2D(0.0, Half)), 1));
		Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(0.0, 80.0), FVector2D(Half, Half)), 2));

		const FString Path = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("QuadraDebug"), bAttentive ? TEXT("diagnostico-atento.csv") : TEXT("diagnostico-trava.csv"));
		TArray<FString> Lines;
		Lines.Add(TEXT("dia;moradores;capacidade;forca;vagas;vagas_res;vagas_com;vagas_ind;vagas_esc;empregados;desempregados;vagas_livres;")
			TEXT("livre_b;livre_m;livre_a;desemp_b;desemp_m;desemp_a;mor_b;mor_m;mor_a;cap_b;cap_m;cap_a;")
			TEXT("dem_res;dem_com;dem_ind;dem_esc;dem_cb;dem_cm;dem_ca;chegaram;sairam;desalojados_sairam;querem_sair;atracao;atr_b;atr_m;atr_a;")
			TEXT("felicidade;subiram;abandonados;energia_uso;energia_cap;agua_uso;agua_cap;marco;n1;n2;n3;n4;n5;caixa;")
			TEXT("forca_e0;forca_e1;forca_e2;forca_e3;forca_e4;livre_e0;livre_e1;livre_e2;livre_e3;livre_e4;predios;")
			TEXT("lotes_res;lotes_com;lotes_ind;lotes_esc;valor_medio;valor_50;valor_66"));
		bool bServices = false;
		int32 Peak = 0;
		for (int32 Day = 1; Day <= 1460; ++Day)
		{
			for (int32 s = 0; s < Data.General.StepsPerDay; ++s)
			{
				City.Step();
			}
			City.ApplyPendingCommands();
			const FCityStats& S = City.GetEconomy().GetStats();
			// O jogador atento: energia e água sempre com folga.
			const FServiceTotals& Power = City.GetServices().GetTotals(EServiceKind::Power);
			const FServiceTotals& Water = City.GetServices().GetTotals(EServiceKind::Water);
			const FServiceTotals& Sewage = City.GetServices().GetTotals(EServiceKind::Sewage);
			if (bAttentive && Power.Demand > Power.Capacity * 0.8) { Place(TEXT("usina")); }
			if (bAttentive && Water.Demand > Water.Capacity * 0.8) { Place(TEXT("estacao_agua")); }
			if (bAttentive && Sewage.Demand > Sewage.Capacity * 0.8) { Place(TEXT("tratamento_esgoto")); }
			// Os serviços do bairro quando ele chega (como na partida dele de 31/10/2026).
			if (!bServices && City.GetProgression().GetReached() >= 2)
			{
				bServices = true;
				for (const TCHAR* Id : { TEXT("delegacia"), TEXT("bombeiros"), TEXT("posto_saude"), TEXT("coleta_lixo"), TEXT("aterro"), TEXT("parque"),
					TEXT("biblioteca"), TEXT("escola_media"), TEXT("praca"), TEXT("delegacia"), TEXT("bombeiros"), TEXT("posto_saude") })
				{
					Place(Id);
				}
				AddInfo(FString::Printf(TEXT("dia %d: serviços do bairro postos"), Day));
			}
			if (City.GetMoney() < 200000)
			{
				City.AddMoney(500000);
			}
			int32 PerLevel[6] = {};
			double ValueSum = 0.0;
			int32 Valued = 0, Above50 = 0, Above66 = 0;
			City.GetBuildings().ForEach([&](int32, const FBuilding& B)
			{
				if (!B.IsPublic() && !B.bAbandoned)
				{
					++PerLevel[FMath::Clamp(Data.Buildings.Types[B.Type].Level, 0, 5)];
					ValueSum += B.LandValue;
					++Valued;
					Above50 += B.LandValue >= 50.0 ? 1 : 0;
					Above66 += B.LandValue >= 66.0 ? 1 : 0;
				}
			});
			const FMigrationDay& M = City.GetEconomy().GetMigration();
			const FEconomy& E = City.GetEconomy();
			Peak = FMath::Max(Peak, static_cast<int32>(S.Residents));
			Lines.Add(FString::Printf(TEXT("%d;%lld;%lld;%lld;%lld;%lld;%lld;%lld;%lld;%lld;%lld;%lld;%lld;%lld;%lld;%.3f;%.3f;%.3f;%lld;%lld;%lld;%lld;%lld;%lld;")
				TEXT("%.3f;%.3f;%.3f;%.3f;%.3f;%.3f;%.3f;%d;%d;%d;%.1f;%.3f;%.3f;%.3f;%.3f;%.3f;%lld;%d;%.0f;%.0f;%.0f;%.0f;%d;%d;%d;%d;%d;%d;%lld;")
				TEXT("%lld;%lld;%lld;%lld;%lld;%lld;%lld;%lld;%lld;%lld;%d;%d;%d;%d;%d;%.1f;%d;%d"),
				Day, S.Residents, S.HousingCapacity, S.Workforce, S.Jobs, S.JobsByRole[0], S.JobsByRole[1], S.JobsByRole[2], S.JobsByRole[3], S.Employed, S.Unemployed, S.FreeJobs,
				S.FreeJobsByClass[0], S.FreeJobsByClass[1], S.FreeJobsByClass[2], S.UnemploymentRateOf(0), S.UnemploymentRateOf(1), S.UnemploymentRateOf(2),
				S.ResidentsByClass[0], S.ResidentsByClass[1], S.ResidentsByClass[2], S.CapacityByClass[0], S.CapacityByClass[1], S.CapacityByClass[2],
				E.GetDemand(0), E.GetDemand(1), E.GetDemand(2), E.GetDemand(3), E.GetClassDemand(0), E.GetClassDemand(1), E.GetClassDemand(2),
				M.Arrived, M.Left, M.Displaced, M.Leaving, M.Attraction, M.ClassAttraction[0], M.ClassAttraction[1], M.ClassAttraction[2],
				City.GetPolitics().GetHappiness(), City.GetLandValue().GetLevelUps(), City.GetServices().GetAbandoned(), Power.Demand, Power.Capacity, Water.Demand, Water.Capacity,
				City.GetProgression().GetReached(), PerLevel[1], PerLevel[2], PerLevel[3], PerLevel[4], PerLevel[5], City.GetMoney(),
				S.WorkforceByLevel[0], S.WorkforceByLevel[1], S.WorkforceByLevel[2], S.WorkforceByLevel[3], S.WorkforceByLevel[4],
				S.FreeJobsByLevel[0], S.FreeJobsByLevel[1], S.FreeJobsByLevel[2], S.FreeJobsByLevel[3], S.FreeJobsByLevel[4], City.GetBuildings().Num(),
				City.GetFreeLots(0), City.GetFreeLots(1), City.GetFreeLots(2), City.GetFreeLots(3), Valued > 0 ? ValueSum / Valued : 0.0, Above50, Above66));
			if (Day % 90 == 0)
			{
				AddInfo(FString::Printf(TEXT("dia %4d: moradores %5lld/%5lld, vagas %5lld (livres %lld), desemprego %3.0f%%, demanda r/c/i/e %.2f/%.2f/%.2f/%.2f, marco %d"),
					Day, S.Residents, S.HousingCapacity, S.Jobs, S.FreeJobs, S.UnemploymentRate() * 100.0, E.GetDemand(0), E.GetDemand(1), E.GetDemand(2), E.GetDemand(3),
					City.GetProgression().GetReached()));
			}
		}
		FFileHelper::SaveStringArrayToFile(Lines, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		AddInfo(FString::Printf(TEXT("pico %d moradores; CSV em %s"), Peak, *Path));
	});
	}
}

#endif
