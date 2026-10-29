#include "LandCommands.h"
#include "CitySimulation.h"

#define LOCTEXT_NAMESPACE "Quadra.Terrenos"

FString FCmdBuyPlot::Describe() const
{
	return FString::Printf(TEXT("comprar o terreno %d"), Plot);
}

FCommandResult FCmdBuyPlot::Validate(const FCitySimulation& Sim) const
{
	FText Reason;
	if (!Sim.GetPlots().CanBuy(Plot, Sim.GetPlotsAllowed(), Reason))
	{
		return FCommandResult::Fail(Reason);
	}
	return FCommandResult::Ok(Sim.GetPlots().NextPrice(Sim.GetData().Plots));
}

void FCmdBuyPlot::Apply(FCitySimulation& Sim) const
{
	Sim.GrantPlot(Plot);
}

FString FCmdGrantPlots::Describe() const
{
	return Plot == INDEX_NONE ? FString(TEXT("dar todos os terrenos")) : FString::Printf(TEXT("dar o terreno %d"), Plot);
}

FCommandResult FCmdGrantPlots::Validate(const FCitySimulation& Sim) const
{
	if (Plot != INDEX_NONE && (Plot < 0 || Plot >= Sim.GetPlots().Num()))
	{
		return FCommandResult::Fail(LOCTEXT("TerrenoNaoExiste", "esse terreno não existe"));
	}
	return FCommandResult::Ok(0);
}

void FCmdGrantPlots::Apply(FCitySimulation& Sim) const
{
	if (Plot != INDEX_NONE)
	{
		Sim.GrantPlot(Plot);
		return;
	}
	for (int32 Index = 0; Index < Sim.GetPlots().Num(); ++Index)
	{
		Sim.GrantPlot(Index);
	}
}

#undef LOCTEXT_NAMESPACE
