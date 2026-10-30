#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySimulation.h"

namespace
{
	/** Comando de teste com custo fixo; conta quantas vezes foi aplicado. */
	class FTestCostCommand final : public FCityCommand
	{
	public:
		FTestCostCommand(int64 InCost, int32& InApplied) : Cost(InCost), Applied(InApplied) {}
		virtual FString Describe() const override { return FString::Printf(TEXT("teste de custo %lld"), Cost); }
		virtual FCommandResult Validate(const FCitySimulation&) const override { return FCommandResult::Ok(Cost); }
		virtual void Apply(FCitySimulation&) const override { ++Applied; }

	private:
		int64 Cost;
		int32& Applied;
	};
}

BEGIN_DEFINE_SPEC(FQuadraCommandsSpec, "Quadra.Sim.Commands", QUADRA_TEST_FLAGS)
	TUniquePtr<FCitySimulation> Sim;
	int32 Applied = 0;
END_DEFINE_SPEC(FQuadraCommandsSpec)

void FQuadraCommandsSpec::Define()
{
	BeforeEach([this]()
	{
		Sim = MakeUnique<FCitySimulation>();
		Sim->StartNew(QuadraTest::LoadFixture(*this));
		Applied = 0;
	});

	AfterEach([this]() { Sim.Reset(); });

	It(TEXT("comando fica na fila até a fronteira de passo"), [this]()
	{
		Sim->Enqueue(MakeUnique<FCmdAdjustMoney>(500));
		TestEqual(TEXT("dinheiro antes da fronteira"), Sim->GetMoney(), int64(1000));
		TestEqual(TEXT("pendentes"), Sim->GetPendingCount(), 1);
		Sim->ApplyPendingCommands();
		TestEqual(TEXT("dinheiro depois"), Sim->GetMoney(), int64(1500));
		TestEqual(TEXT("pendentes depois"), Sim->GetPendingCount(), 0);
		TestEqual(TEXT("aplicados"), Sim->GetAppliedCount(), int64(1));
	});

	It(TEXT("orçamento de tempo por quadro descarta os passos que não cabem, mas sempre anda um"), [this]()
	{
		FCityData Data = QuadraTest::LoadFixture(*this);
		Data.General.StepBudgetMs = 2.5;
		Sim->StartNew(Data);
		// Relógio de mentira: cada leitura anda 1 ms, como se cada passo custasse isso.
		double Now = 0.0;
		auto Timer = [&Now]() { Now += 0.001; return Now; };
		// 0,4 s em 1x são 8 passos; com 2,5 ms de orçamento cabem 3.
		const int32 Steps = Sim->AdvanceWithTimer(0.4, Timer);
		TestEqual(TEXT("passos feitos"), Steps, 3);
		TestEqual(TEXT("passos descartados"), Sim->GetClock().GetDroppedStepsTotal(), int64(5));
		TestTrue(TEXT("marca atraso"), Sim->GetClock().IsLagging());
		Data.General.StepBudgetMs = 0.0;
		Sim->StartNew(Data);
		TestEqual(TEXT("sem orçamento faz todos"), Sim->AdvanceWithTimer(0.4, Timer), 8);
		// Orçamento minúsculo: um passo por quadro, o tempo não para.
		Data.General.StepBudgetMs = 0.0001;
		Sim->StartNew(Data);
		TestEqual(TEXT("orçamento minúsculo ainda faz um passo"), Sim->AdvanceWithTimer(0.4, Timer), 1);
	});

	It(TEXT("Preview não altera nada"), [this]()
	{
		const uint32 Before = Sim->ComputeStateHash();
		const FCommandResult Result = Sim->Preview(FTestCostCommand(400, Applied));
		TestTrue(TEXT("preview aprova"), Result.bOk);
		TestEqual(TEXT("preview diz o custo"), Result.Cost, int64(400));
		TestEqual(TEXT("estado igual"), Sim->ComputeStateHash(), Before);
		TestEqual(TEXT("não aplicou"), Applied, 0);
	});

	It(TEXT("o custo sai do caixa"), [this]()
	{
		Sim->Enqueue(MakeUnique<FTestCostCommand>(400, Applied));
		Sim->ApplyPendingCommands();
		TestEqual(TEXT("aplicado uma vez"), Applied, 1);
		TestEqual(TEXT("caixa"), Sim->GetMoney(), int64(600));
	});

	It(TEXT("custo maior que o caixa é recusado sem mexer em nada"), [this]()
	{
		// O comando recusado vai para o log como aviso; aqui ele é o esperado.
		AddExpectedMessage(TEXT("recusado"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		Sim->Enqueue(MakeUnique<FTestCostCommand>(1500, Applied));
		Sim->ApplyPendingCommands();
		TestEqual(TEXT("não aplicou"), Applied, 0);
		TestEqual(TEXT("caixa intacto"), Sim->GetMoney(), int64(1000));
		TestEqual(TEXT("recusados"), Sim->GetRejectedCount(), int64(1));
		TestTrue(TEXT("registro diz dinheiro insuficiente"),
			Sim->GetRecentCommands().Num() == 1 && !Sim->GetRecentCommands()[0].bOk && Sim->GetRecentCommands()[0].Text.Contains(TEXT("dinheiro insuficiente")));
	});

	It(TEXT("comando inválido é recusado"), [this]()
	{
		// O comando recusado vai para o log como aviso; aqui ele é o esperado.
		AddExpectedMessage(TEXT("recusado"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		Sim->Enqueue(MakeUnique<FCmdAdjustMoney>(0));
		Sim->ApplyPendingCommands();
		TestEqual(TEXT("recusados"), Sim->GetRejectedCount(), int64(1));
		TestEqual(TEXT("caixa intacto"), Sim->GetMoney(), int64(1000));
	});

	It(TEXT("pausado, o comando entra mesmo sem passo"), [this]()
	{
		Sim->GetClock().SetSpeedIndex(Sim->GetClock().FindPauseSpeed());
		Sim->Enqueue(MakeUnique<FCmdAdjustMoney>(-200));
		const int32 Steps = Sim->Advance(0.5);
		TestEqual(TEXT("nenhum passo pausado"), Steps, 0);
		TestEqual(TEXT("caixa"), Sim->GetMoney(), int64(800));
	});

	It(TEXT("Advance roda os passos do tempo real"), [this]()
	{
		const int32 Steps = Sim->Advance(0.25);
		TestEqual(TEXT("0,25 s em 1x"), Steps, 5);
		TestEqual(TEXT("passo atual"), Sim->GetClock().GetStepIndex(), int64(5));
	});
}

#endif
