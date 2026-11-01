#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySave.h"
#include "CitySimulation.h"
#include "EconomyCommands.h"
#include "RoadCommands.h"

/** Verba por serviço (ciclo 5): capacidade, manutenção, faixa do comando e save. */
BEGIN_DEFINE_SPEC(FQuadraFundingSpec, "Quadra.Sim.Funding", QUADRA_TEST_FLAGS)
END_DEFINE_SPEC(FQuadraFundingSpec)

void FQuadraFundingSpec::Define()
{
	It(TEXT("a verba muda a capacidade e a manutenção, fica na faixa e vai no save"), [this]()
	{
		const FCityData Data = QuadraTest::LoadFixture(*this);
		FCitySimulation Sim;
		Sim.StartNew(Data);
		Sim.AddMoney(1000000000);
		FRoadRequest Request;
		Request.From = FVector2D(-200, 0);
		Request.To = FVector2D(200, 0);
		Sim.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		Sim.ApplyPendingCommands();
		QuadraTest::PlaceUtilities(Sim, FVector2D(-180, -6), FVector2D(-140, -6));
		const double Full = Sim.GetServices().GetTotals(EServiceKind::Power).Capacity;
		const int64 UpkeepFull = Sim.GetEconomy().GetProjection().ServiceUpkeep;
		if (!TestTrue(FString::Printf(TEXT("usina funcionando (%.0f de capacidade)"), Full), Full > 0.0))
		{
			return;
		}
		TestEqual(TEXT("verba normal: 100%"), Sim.GetEconomy().GetExtras().Funding[static_cast<int32>(EServiceKind::Power)], 100);

		Sim.Enqueue(MakeUnique<FCmdSetFunding>(EServiceKind::Power, 50));
		Sim.ApplyPendingCommands();
		TestEqual(TEXT("com 50%, metade da capacidade"), Sim.GetServices().GetTotals(EServiceKind::Power).Capacity, Full * 0.5);
		const double PowerUpkeep = Data.Services.Types[Data.Services.FindType(TEXT("usina"))].UpkeepPerMonth;
		TestEqual(TEXT("e metade da manutenção da usina"), static_cast<double>(Sim.GetEconomy().GetProjection().ServiceUpkeep),
			static_cast<double>(UpkeepFull) - FMath::RoundToDouble(PowerUpkeep * 0.5), 1.0);
		TestEqual(TEXT("a água não mudou"), Sim.GetEconomy().GetExtras().Funding[static_cast<int32>(EServiceKind::Water)], 100);

		TestFalse(TEXT("acima do máximo é recusado"), Sim.Preview(FCmdSetFunding(EServiceKind::Power, Data.Economy.FundingMax + 10)).bOk);
		TestFalse(TEXT("abaixo do mínimo é recusado"), Sim.Preview(FCmdSetFunding(EServiceKind::Power, Data.Economy.FundingMin - 10)).bOk);

		// Save de ida e volta: a verba volta igual, e o estado inteiro também.
		TArray<uint8> Bytes;
		QuadraSave::Write(Sim, TEXT("teste"), Bytes);
		FCitySimulation Loaded;
		Loaded.StartNew(Data);
		FText Error;
		if (!TestTrue(FString::Printf(TEXT("carrega (%s)"), *Error.ToString()), QuadraSave::Read(Loaded, Bytes, Error)))
		{
			return;
		}
		TestEqual(TEXT("a verba voltou do save"), Loaded.GetEconomy().GetExtras().Funding[static_cast<int32>(EServiceKind::Power)], 50);
		TestEqual(TEXT("o estado voltou igual"), QuadraSave::HashState(Loaded), QuadraSave::HashState(Sim));
		// O total dos serviços não vai no save: sai do próximo cálculo.
		Loaded.RefreshServices();
		TestEqual(TEXT("e a capacidade também"), Loaded.GetServices().GetTotals(EServiceKind::Power).Capacity, Full * 0.5);
	});
}

#endif
