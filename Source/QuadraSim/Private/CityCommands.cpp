#include "CityCommands.h"
#include "CitySimulation.h"

#define LOCTEXT_NAMESPACE "Quadra.Comandos"

FCommandResult FCommandResult::Ok(int64 InCost)
{
	FCommandResult Result;
	Result.Cost = InCost;
	return Result;
}

FCommandResult FCommandResult::Fail(const FText& InReason)
{
	FCommandResult Result;
	Result.bOk = false;
	Result.Reason = InReason;
	return Result;
}

FString FCmdAdjustMoney::Describe() const
{
	return FString::Printf(TEXT("ajustar dinheiro em %lld"), Amount);
}

FCommandResult FCmdAdjustMoney::Validate(const FCitySimulation& Sim) const
{
	if (Amount == 0)
	{
		return FCommandResult::Fail(LOCTEXT("ValorZero", "valor zero"));
	}
	return FCommandResult::Ok();
}

void FCmdAdjustMoney::Apply(FCitySimulation& Sim) const
{
	Sim.AddMoney(Amount);
}

#undef LOCTEXT_NAMESPACE
