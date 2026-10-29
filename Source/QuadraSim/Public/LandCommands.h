#pragma once

#include "CoreMinimal.h"
#include "CityCommands.h"

/** Compra um terreno vizinho (ferramenta Terrenos): preço da vez, marco de população e vizinhança conferidos. */
class QUADRASIM_API FCmdBuyPlot final : public FCityCommand
{
public:
	explicit FCmdBuyPlot(int32 InPlot) : Plot(InPlot) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Plot;
};

/** Depuração (quadra.Terreno): dá um terreno, ou todos com INDEX_NONE, de graça e sem conferir marco nem vizinhança. */
class QUADRASIM_API FCmdGrantPlots final : public FCityCommand
{
public:
	explicit FCmdGrantPlots(int32 InPlot) : Plot(InPlot) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;
	virtual bool AllowedWhenBankrupt() const override { return true; }

private:
	int32 Plot;
};
