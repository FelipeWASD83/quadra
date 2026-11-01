#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BuildingSet.h"
#include "CitySave.h"
#include "CitySimulation.h"
#include "Services.h"
#include "Trade.h"
#include "ZoneGrid.h"
#include "Misc/Paths.h"

/**
 * Sonda de crescimento (fora da suíte normal: filtro QuadraDiag). Carrega uma cidade do jogador-robô
 * (Saved/QuadraRobo/atual/media-normal.quadra, ou o -QuadraSaveCrescimento=) e diz, para cada zona, quantos lotes livres
 * existem e o que barra cada um: rede sem folga, recurso no chão sem extrativa, ou nenhum tipo cabendo no lote.
 */
BEGIN_DEFINE_SPEC(FQuadraGrowthProbeSpec, "QuadraDiag.Crescimento", QUADRA_TEST_FLAGS)
END_DEFINE_SPEC(FQuadraGrowthProbeSpec)

void FQuadraGrowthProbeSpec::Define()
{
	It(TEXT("o que barra os lotes livres de cada zona"), [this]()
	{
		FString Path = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("QuadraRobo"), TEXT("atual"), TEXT("media-normal.quadra"));
		FParse::Value(FCommandLine::Get(), TEXT("QuadraSaveCrescimento="), Path);
		FCityData Data;
		TArray<FString> Errors;
		if (!FCityData::LoadFromDirectory(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")), Data, Errors))
		{
			AddError(FString::Join(Errors, TEXT(" | ")));
			return;
		}
		FCitySimulation Sim;
		Sim.StartNew(Data);
		FText Error;
		if (!QuadraSave::LoadFromFile(Sim, Path, Error))
		{
			AddError(FString::Printf(TEXT("%s: %s"), *Path, *Error.ToString()));
			return;
		}
		Sim.RefreshServices();
		const FCityData& D = Sim.GetData();
		const FZoneGrid& Zones = Sim.GetZones();
		for (int32 Zone = 0; Zone < D.Zones.Types.Num(); ++Zone)
		{
			int32 Free = 0, NoNetwork = 0, NoRoom = 0, NoFit = 0, Resource = 0, Ok = 0;
			TMap<int32, int32> ByRun;
			Zones.ForEachCell([&](int32 Index, const FZoneCell& Cell)
			{
				if (Cell.Zone != Zone || Cell.Building != INDEX_NONE || Cell.Depth != 0)
				{
					return;
				}
				++Free;
				if (!Sim.GetServices().CanGrowAt(Cell))
				{
					++NoNetwork;
					return;
				}
				const int32 Res = Sim.GetTrade().BestResourceAt(Cell.Center, D);
				Resource += Res != INDEX_NONE ? 1 : 0;
				bool bFits = false, bRoom = false;
				for (int32 i = 0; i < D.Buildings.Types.Num(); ++i)
				{
					const FBuildingType& T = D.Buildings.Types[i];
					if (T.Zone != Zone || T.Level != 1 || (D.Zones.Types[Zone].Role == EZoneRole::Industry && T.Resource != Res))
					{
						continue;
					}
					FText Reason;
					if (FBuildingSet::FindFootprint(Zones, Index, T.WidthCells, T.DepthCells, Reason).Num() > 0)
					{
						bFits = true;
						bRoom |= Sim.GetServices().HasRoomAt(Cell, FCityServices::ConsumptionOf(T, D.Services));
					}
				}
				NoFit += bFits ? 0 : 1;
				NoRoom += bFits && !bRoom ? 1 : 0;
				Ok += bFits && bRoom ? 1 : 0;
			});
			AddInfo(FString::Printf(TEXT("zona %s: %d lotes livres; sem rede %d; nenhum tipo cabe %d; cabe sem folga %d; prontos %d; com recurso no chão %d; demanda %.2f"),
				*D.Zones.Types[Zone].Id, Free, NoNetwork, NoFit, NoRoom, Ok, Resource, Sim.GetEconomy().GetDemand(Zone)));
		}
	});
}

#endif
