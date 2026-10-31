#include "BankCommands.h"
#include "CitySimulation.h"
#include "Unlocks.h"

#define LOCTEXT_NAMESPACE "Quadra.Banco"

FCommandResult FCmdTakeLoan::Validate(const FCitySimulation& Sim) const
{
	if (!Sim.IsUnlocked(EUnlockKind::Feature, static_cast<int32>(EUnlockFeature::Loans)))
	{
		return FCommandResult::Fail(Sim.UnlockReason(EUnlockKind::Feature, static_cast<int32>(EUnlockFeature::Loans)));
	}
	const FEconomyConfig& E = Sim.GetData().Economy;
	if (!E.LoanOptions.IsValidIndex(Option))
	{
		return FCommandResult::Fail(LOCTEXT("SemOferta", "essa oferta de empréstimo não existe"));
	}
	if (Sim.GetEconomy().GetLoans().Num() >= E.MaxLoans)
	{
		return FCommandResult::Fail(FText::Format(LOCTEXT("EmprestimosDemais", "o banco empresta no máximo {0} de cada vez"), E.MaxLoans));
	}
	return FCommandResult::Ok(0);
}

void FCmdTakeLoan::Apply(FCitySimulation& Sim) const
{
	const FEconomyConfig::FLoanOption& Offer = Sim.GetData().Economy.LoanOptions[Option];
	Sim.GetEconomyMutable().TakeLoan(Offer);
	Sim.AddMoney(Offer.Amount);
	Sim.RefreshEconomy();
}

FCommandResult FCmdRepayLoan::Validate(const FCitySimulation& Sim) const
{
	if (!Sim.GetEconomy().GetLoans().IsValidIndex(Loan))
	{
		return FCommandResult::Fail(LOCTEXT("SemEmprestimo", "esse empréstimo não existe"));
	}
	// Quitar custa o que falta, arredondado para cima.
	return FCommandResult::Ok(FMath::CeilToInt64(Sim.GetEconomy().GetLoans()[Loan].Remaining));
}

void FCmdRepayLoan::Apply(FCitySimulation& Sim) const
{
	Sim.GetEconomyMutable().RepayLoan(Loan);
	Sim.RefreshEconomy();
}

#undef LOCTEXT_NAMESPACE
