#pragma once

#include "CoreMinimal.h"
#include "CityCommands.h"

/** Banco (M18): pega o empréstimo da oferta de índice dado (o dinheiro entra na hora; a parcela vai para o mês). */
class QUADRASIM_API FCmdTakeLoan final : public FCityCommand
{
public:
	explicit FCmdTakeLoan(int32 InOption) : Option(InOption) {}

	virtual FString Describe() const override { return FString::Printf(TEXT("pegar o empréstimo %d"), Option); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Option;
};

/** Quita um empréstimo: paga o que falta de uma vez. */
class QUADRASIM_API FCmdRepayLoan final : public FCityCommand
{
public:
	explicit FCmdRepayLoan(int32 InLoan) : Loan(InLoan) {}

	virtual FString Describe() const override { return FString::Printf(TEXT("quitar o empréstimo %d"), Loan); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Loan;
};
