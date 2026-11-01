#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySave.h"
#include "CitySimulation.h"
#include "EconomyCommands.h"
#include "PoliticsCommands.h"
#include "RoadCommands.h"
#include "ZoneCommands.h"

/**
 * Política (M9). Nos dados de teste a agitação e o golpe não andam (taxa 0),
 * para os testes antigos não mudarem; cada teste aqui liga o que precisa.
 */
BEGIN_DEFINE_SPEC(FQuadraPoliticsSpec, "Quadra.Sim.Politics", QUADRA_TEST_FLAGS)
	FCityData Data;

	/** Bairro pequeno com casas cheias, comércio e indústria, energia e água. */
	void BuildTown(FCitySimulation& City)
	{
		City.Enqueue(MakeUnique<FCmdAdjustMoney>(1000000));
		FRoadRequest Request;
		Request.From = FVector2D(-96, 0);
		Request.To = FVector2D(96, 0);
		City.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		City.ApplyPendingCommands();
		QuadraTest::PlaceUtilities(City, FVector2D(-80, -6), FVector2D(-40, -6));
		const FZonesConfig& Z = City.GetData().Zones;
		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-100, 1), FVector2D(0, 40)), Z.FindType(TEXT("residencial"))));
		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(0, 1), FVector2D(100, 40)), Z.FindType(TEXT("comercial"))));
		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(0, -40), FVector2D(100, -1)), Z.FindType(TEXT("industrial"))));
		City.Enqueue(MakeUnique<FCmdGrowBuildings>(30, Z.FindType(TEXT("residencial"))));
		City.Enqueue(MakeUnique<FCmdGrowBuildings>(30, Z.FindType(TEXT("comercial"))));
		City.Enqueue(MakeUnique<FCmdGrowBuildings>(30, Z.FindType(TEXT("industrial"))));
		City.ApplyPendingCommands();
		City.Enqueue(MakeUnique<FCmdAddResidents>(100000));
		City.ApplyPendingCommands();
		City.RefreshServices();
		City.RefreshPolitics();
	}

	void Days(FCitySimulation& City, int32 Count)
	{
		for (int32 i = 0; i < Count * City.GetData().General.StepsPerDay; ++i)
		{
			City.Step();
		}
	}
END_DEFINE_SPEC(FQuadraPoliticsSpec)

void FQuadraPoliticsSpec::Define()
{
	BeforeEach([this]()
	{
		Data = QuadraTest::LoadFixture(*this);
	});

	It(TEXT("a felicidade da casa segue a fórmula"), [this]()
	{
		const FPoliticsConfig& C = Data.Politics;
		const double Good = FPolitics::HouseHappiness(true, true, 2, 0.0, 0.0, 0, 0.0, Data);
		TestEqual(TEXT("base mais dois serviços"), Good, C.HappinessBase + 2 * C.HappinessPerService, 1e-9);
		TestEqual(TEXT("sem energia perde"), FPolitics::HouseHappiness(false, true, 2, 0.0, 0.0, 0, 0.0, Data), Good - C.HappinessNoUtility, 1e-9);
		TestEqual(TEXT("desemprego pesa"), FPolitics::HouseHappiness(true, true, 2, 0.0, 0.1, 0, 0.0, Data), Good - 0.1 * C.HappinessUnemployment, 1e-9);
		TestEqual(TEXT("desemprego acima do teto não pesa mais"), FPolitics::HouseHappiness(true, true, 2, 0.0, 1.0, 0, 0.0, Data),
			Good - C.HappinessUnemploymentCap * C.HappinessUnemployment, 1e-9);
		TestEqual(TEXT("imposto acima do padrão pesa"), FPolitics::HouseHappiness(true, true, 2, 0.0, 0.0, 10, 0.0, Data), Good - 10 * C.HappinessPerTaxPoint, 1e-9);
		TestEqual(TEXT("imposto abaixo não dá bônus"), FPolitics::HouseHappiness(true, true, 2, 0.0, 0.0, -10, 0.0, Data), Good, 1e-9);
		TestEqual(TEXT("poluição pesa"), FPolitics::HouseHappiness(true, true, 2, 2.0, 0.0, 0, 0.0, Data), Good - 2.0 * C.HappinessPerPollution, 1e-9);
		TestEqual(TEXT("nunca abaixo de zero"), FPolitics::HouseHappiness(false, false, 0, 100.0, 1.0, 90, -1.0, Data), 0.0);
	});

	It(TEXT("política faz o que promete e custa no mês"), [this]()
	{
		FCitySimulation City;
		City.StartNew(Data);
		BuildTown(City);
		const FPoliticsConfig& C = City.GetData().Politics;
		const int32 Green = C.FindPolicy(TEXT("incentivo_verde"));
		const int32 Shops = C.FindPolicy(TEXT("apoio_ao_comercio"));
		const int32 Curfew = C.FindPolicy(TEXT("toque_de_recolher"));
		const int32 Commerce = City.GetData().Zones.FindType(TEXT("comercial"));
		const double DemandBefore = City.GetEconomy().GetDemand(Commerce);
		TestFalse(TEXT("a república não tem toque de recolher"), FCmdSetPolicy(Curfew, true).Validate(City).bOk);
		City.Enqueue(MakeUnique<FCmdSetPolicy>(Green, true));
		City.Enqueue(MakeUnique<FCmdSetPolicy>(Shops, true));
		City.ApplyPendingCommands();
		const FPolicyEffects& E = City.GetPolitics().GetEffects();
		TestEqual(TEXT("poluição vezes 0,75"), E.PollutionScale, 0.75, 1e-9);
		TestEqual(TEXT("custo das duas no mês"), City.GetEconomy().GetProjection().PolicyCost, C.Policies[Green].CostPerMonth + C.Policies[Shops].CostPerMonth);
		// A conta da demanda com e sem a política, numa cidade em que ela não bate no limite.
		FCityStats S;
		S.Residents = 1000;
		S.Workforce = 550;
		S.Employed = 500;
		S.Unemployed = 50;
		S.Jobs = 500;
		S.JobsByRole[1] = 100;
		S.JobsByRole[2] = 400;
		TArray<double> Without, With;
		FEconomy::ComputeDemand(S, City.GetData(), City.GetEconomy().GetTaxes(), Without);
		FEconomy::ComputeDemand(S, City.GetData(), City.GetEconomy().GetTaxes(), With, &City.GetEconomy().GetExtras());
		TestEqual(TEXT("o comércio quer 0,1 a mais"), With[Commerce] - Without[Commerce], 0.1, 1e-6);
		TestTrue(TEXT("e a cidade de verdade não quer menos"), City.GetEconomy().GetDemand(Commerce) >= DemandBefore);
		TestEqual(TEXT("e a felicidade da casa sobe"), E.Happiness, C.Policies[Green].Happiness, 1e-9);

		// A política verde emite menos: duas cidades iguais, uma com ela.
		FCitySimulation Plain;
		Plain.StartNew(Data);
		BuildTown(Plain);
		Days(City, 10);
		Days(Plain, 10);
		TestTrue(FString::Printf(TEXT("menos poluição com incentivo verde (%.3f contra %.3f)"), City.GetLandValue().GetMaxPollution(), Plain.GetLandValue().GetMaxPollution()),
			City.GetLandValue().GetMaxPollution() < Plain.GetLandValue().GetMaxPollution());

		// Trocar para ditadura desliga o que ela não permite e derruba a aprovação.
		const double ApprovalBefore = City.GetPolitics().GetApproval();
		City.Enqueue(MakeUnique<FCmdSetGovernment>(C.FindGovernment(TEXT("ditadura"))));
		City.ApplyPendingCommands();
		TestFalse(TEXT("apoio ao comércio caiu com a ditadura"), City.GetPolitics().IsPolicyActive(Shops));
		TestTrue(TEXT("incentivo verde continua"), City.GetPolitics().IsPolicyActive(Green));
		TestEqual(TEXT("a troca derruba a aprovação"), City.GetPolitics().GetApproval(), FMath::Max(0.0, ApprovalBefore - C.GovernmentChangeShock), 1e-9);
	});

	It(TEXT("a aprovação anda para o equilíbrio: imposto alto derruba"), [this]()
	{
		FCitySimulation City;
		City.StartNew(Data);
		BuildTown(City);
		Days(City, 2);
		const double Calm = City.GetPolitics().GetApprovalTarget();
		for (int32 Zone = 0; Zone < City.GetData().Zones.Types.Num(); ++Zone)
		{
			City.Enqueue(MakeUnique<FCmdSetTax>(Zone, 60));
		}
		City.ApplyPendingCommands();
		Days(City, 1);
		const double Taxed = City.GetPolitics().GetApprovalTarget();
		TestTrue(FString::Printf(TEXT("o equilíbrio cai com imposto alto (%.3f para %.3f)"), Calm, Taxed), Taxed < Calm - 0.1);
		double Last = City.GetPolitics().GetApproval();
		bool bFalling = true;
		for (int32 Day = 0; Day < 20; ++Day)
		{
			Days(City, 1);
			bFalling &= City.GetPolitics().GetApproval() <= Last + 1e-9;
			Last = City.GetPolitics().GetApproval();
		}
		TestTrue(TEXT("a aprovação desce aos poucos"), bFalling);
		TestTrue(TEXT("e ainda não chegou (inércia)"), Last > City.GetPolitics().GetApprovalTarget());
	});

	It(TEXT("a revolta passa pelo protesto e pela greve, com aviso, antes de acabar o jogo"), [this]()
	{
		FGovernmentType& Republic = Data.Politics.Governments[Data.Politics.FindGovernment(TEXT("republica"))];
		Republic.UnrestPerDay = 0.03;
		Republic.ApprovalBase = 0.0;
		Republic.HappinessWeight = 0.0;
		FCitySimulation City;
		City.StartNew(Data);
		BuildTown(City);
		City.GetPoliticsMutable().SetStateForTests(0.05, 0.0);
		// Os avisos saem no log como alerta: esperados aqui.
		AddExpectedMessage(TEXT("Agitação"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 2);
		AddExpectedMessage(TEXT("Revolta"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		TArray<int32> Seen;
		int32 Warnings = City.GetPolitics().GetWarningCount();
		int32 Day = 0;
		int32 ProtestDay = -1, StrikeDay = -1, EndDay = -1;
		const double Commerce = City.GetEconomy().GetProjection().TaxIncome[City.GetData().Zones.FindType(TEXT("comercial"))];
		double CommerceInStrike = -1.0;
		while (!City.IsGameOver() && Day < 1000)
		{
			Days(City, 1);
			++Day;
			const int32 Stage = City.GetPolitics().GetStage();
			if (Stage >= 1 && ProtestDay < 0)
			{
				ProtestDay = Day;
			}
			if (Stage >= 2 && StrikeDay < 0)
			{
				StrikeDay = Day;
				CommerceInStrike = City.GetEconomy().GetProjection().TaxIncome[City.GetData().Zones.FindType(TEXT("comercial"))];
			}
		}
		EndDay = Day;
		TestTrue(TEXT("acabou em revolta"), City.GetPolitics().GetGameOver() == EGameOver::Revolt);
		TestTrue(FString::Printf(TEXT("protesto antes da greve antes da revolta (dias %d, %d, %d)"), ProtestDay, StrikeDay, EndDay), ProtestDay > 0 && StrikeDay > ProtestDay && EndDay > StrikeDay);
		TestTrue(FString::Printf(TEXT("dias de aviso entre a greve e o fim (%d)"), EndDay - StrikeDay), EndDay - StrikeDay >= 5);
		TestTrue(TEXT("três avisos: protesto, greve, revolta"), City.GetPolitics().GetWarningCount() - Warnings >= 3);
		TestTrue(FString::Printf(TEXT("a greve derruba a receita do comércio (%.0f para %.0f)"), Commerce, CommerceInStrike), CommerceInStrike >= 0.0 && CommerceInStrike < Commerce);
		TestFalse(TEXT("com o governo caído, nada de política nova"), FCmdSetArmy(1).Validate(City).bOk);
	});

	It(TEXT("vila pequena não entra em agitação"), [this]()
	{
		FGovernmentType& Republic = Data.Politics.Governments[Data.Politics.FindGovernment(TEXT("republica"))];
		Republic.UnrestPerDay = 0.05;
		Data.Politics.UnrestMinPopulation = 1000000;
		FCitySimulation City;
		City.StartNew(Data);
		BuildTown(City);
		City.GetPoliticsMutable().SetStateForTests(0.0, 0.0);
		Days(City, 30);
		TestEqual(TEXT("sem agitação abaixo da população mínima"), City.GetPolitics().GetUnrest(), 0.0);
		TestFalse(TEXT("nada de fim de jogo"), City.IsGameOver());
	});

	It(TEXT("golpe só com exército mal financiado, e com aviso"), [this]()
	{
		FGovernmentType& Dictatorship = Data.Politics.Governments[Data.Politics.FindGovernment(TEXT("ditadura"))];
		Dictatorship.CoupPerDay = 0.02;
		const int32 Gov = Data.Politics.FindGovernment(TEXT("ditadura"));
		Data.Politics.StartGovernment = Gov;

		AddExpectedMessage(TEXT("insatisfeito"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		AddExpectedMessage(TEXT("Golpe militar"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		FCitySimulation Broke;
		Broke.StartNew(Data);
		BuildTown(Broke);
		Broke.Enqueue(MakeUnique<FCmdSetArmy>(0));
		Broke.ApplyPendingCommands();
		int32 WarnDay = -1, Day = 0;
		while (!Broke.IsGameOver() && Day < 1000)
		{
			Days(Broke, 1);
			++Day;
			if (WarnDay < 0 && Broke.GetPolitics().GetCoupRisk() >= Data.Politics.CoupWarnAt)
			{
				WarnDay = Day;
			}
		}
		TestTrue(TEXT("sem dinheiro para o exército, golpe"), Broke.GetPolitics().GetGameOver() == EGameOver::Coup);
		TestTrue(FString::Printf(TEXT("o aviso veio antes (dia %d, golpe no %d)"), WarnDay, Day), WarnDay > 0 && WarnDay < Day);

		FCitySimulation Paid;
		Paid.StartNew(Data);
		BuildTown(Paid);
		Paid.Enqueue(MakeUnique<FCmdSetArmy>(Data.Politics.ArmyLevelCost.Num() - 1));
		Paid.ApplyPendingCommands();
		Days(Paid, Day + 50);
		TestFalse(TEXT("bem pago, sem golpe"), Paid.IsGameOver());
		TestEqual(TEXT("sem risco"), Paid.GetPolitics().GetCoupRisk(), 0.0);
		TestTrue(TEXT("o exército custa no mês"), Paid.GetEconomy().GetProjection().ArmyCost == Data.Politics.ArmyLevelCost.Last());
	});

	It(TEXT("impostos novos: faixa de renda, tarifa e exportação"), [this]()
	{
		FCitySimulation City;
		City.StartNew(Data);
		BuildTown(City);
		const int32 Housing = City.GetData().Zones.FindType(TEXT("residencial"));
		const int64 Before = City.GetEconomy().GetProjection().TaxIncome[Housing];
		TestTrue(TEXT("as casas pagam imposto"), Before > 0);
		// Desde o M14 a faixa é a classe de quem mora; as casas dos dados de teste são todas da classe média.
		City.Enqueue(MakeUnique<FCmdSetExtraTax>(EExtraTax::MiddleIncome, 10));
		City.ApplyPendingCommands();
		const int64 After = City.GetEconomy().GetProjection().TaxIncome[Housing];
		TestTrue(FString::Printf(TEXT("10 pontos na faixa média rendem mais (%lld para %lld)"), Before, After), After > Before);
		TestFalse(TEXT("faixa fora do limite é recusada"), FCmdSetExtraTax(EExtraTax::HighIncome, 500).Validate(City).bOk);
		TestFalse(TEXT("tarifa negativa é recusada"), FCmdSetExtraTax(EExtraTax::Import, -1).Validate(City).bOk);

		// Exportação e tarifa sobre o comércio do dia (fórmula do mês).
		FCityData Trade = City.GetData();
		Trade.Trade.bEnabled = true;
		FTradeFigures F;
		F.Exported[2] = 100.0;
		F.Imported[3] = 50.0;
		F.ExportIncomePerDay = 100.0 * Trade.Trade.Price[2] * Trade.Trade.ExportShare;
		FEconomyExtras X;
		X.ExportTax = 10;
		X.ImportTariff = 20;
		const FMonthReport Month = FEconomy::ComputeMonth(City.GetEconomy().GetStats(), City.GetRoads(), City.GetBuildings(), Trade, City.GetEconomy().GetTaxes(), 1.0, 1.0, &F, &X);
		TestEqual(TEXT("exportação com o imposto"), Month.ExportIncome, FMath::RoundToInt64((F.ExportIncomePerDay + 100.0 * Trade.Trade.Price[2] * 0.10) * 30.0));
		TestEqual(TEXT("tarifa sobre o importado"), Month.TariffIncome, FMath::RoundToInt64(50.0 * Trade.Trade.Price[3] * 0.20 * 30.0));
	});

	It(TEXT("o save guarda governo, políticas, exército, aprovação e impostos novos"), [this]()
	{
		FCitySimulation Played;
		Played.StartNew(Data);
		BuildTown(Played);
		const FPoliticsConfig& C = Played.GetData().Politics;
		Played.Enqueue(MakeUnique<FCmdSetPolicy>(C.FindPolicy(TEXT("saude_gratuita")), true));
		Played.Enqueue(MakeUnique<FCmdSetArmy>(2));
		Played.Enqueue(MakeUnique<FCmdSetExtraTax>(EExtraTax::Export, 15));
		Played.ApplyPendingCommands();
		Days(Played, 4);
		TArray<uint8> Bytes;
		QuadraSave::Write(Played, TEXT("4.0.0"), Bytes);
		FCitySimulation Fresh;
		Fresh.StartNew(Data);
		FText Error;
		TestTrue(FString::Printf(TEXT("leu (%s)"), *Error.ToString()), QuadraSave::Read(Fresh, Bytes, Error));
		TestEqual(TEXT("mesma política"), Fresh.GetPolitics().Hash(), Played.GetPolitics().Hash());
		TestEqual(TEXT("exército"), Fresh.GetPolitics().GetArmyLevel(), 2);
		TestEqual(TEXT("imposto de exportação"), Fresh.GetEconomy().GetExtras().ExportTax, 15);
		TestEqual(TEXT("mesmo estado"), QuadraSave::HashState(Fresh), QuadraSave::HashState(Played));
		Days(Played, 3);
		Days(Fresh, 3);
		TestEqual(TEXT("e segue igual"), Fresh.ComputeStateHash(), Played.ComputeStateHash());
	});

	It(TEXT("aviso do exército: antes da população do golpe, com o que fazer, e nada com exército pago"), [this]()
	{
		FPoliticsConfig Config;
		Config.CoupWarnAt = 0.5;
		FGovernmentType G;
		G.CoupPerDay = 0.005;
		G.CoupMinPopulation = 8000;
		G.CoupBelow = 0.15;
		TestEqual(TEXT("vila pequena: nada"), FPolitics::ArmyAlert(3000, 0.0, 0.0, false, G, Config), EArmyAlert::None);
		TestEqual(TEXT("perto da população, sem quartel"), FPolitics::ArmyAlert(6000, 0.0, 0.0, false, G, Config), EArmyAlert::SoonBarracks);
		TestEqual(TEXT("perto da população, com quartel e sem soldo"), FPolitics::ArmyAlert(6000, 0.0, 0.0, true, G, Config), EArmyAlert::SoonPay);
		TestEqual(TEXT("exército pago: nada"), FPolitics::ArmyAlert(20000, 0.3, 0.0, true, G, Config), EArmyAlert::None);
		TestEqual(TEXT("golpe a caminho sem quartel"), FPolitics::ArmyAlert(9000, 0.0, 0.6, false, G, Config), EArmyAlert::CoupBarracks);
		TestEqual(TEXT("golpe a caminho com quartel"), FPolitics::ArmyAlert(9000, 0.05, 0.6, true, G, Config), EArmyAlert::CoupPay);
		G.CoupPerDay = 0.0;
		TestEqual(TEXT("governo sem golpe: nada"), FPolitics::ArmyAlert(9000, 0.0, 0.0, false, G, Config), EArmyAlert::None);
	});
}

#endif
