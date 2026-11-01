#pragma once

#include "CoreMinimal.h"
#include "CityCommands.h"

/** Ciclo 16: distrito novo com uma área (ou mais uma área num distrito que já existe, com Ward >= 0). */
class QUADRASIM_API FCmdDrawWard final : public FCityCommand
{
public:
	explicit FCmdDrawWard(const FBox2D& InArea, int32 InWard = INDEX_NONE) : Area(InArea), Ward(InWard) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

	/** Lado mínimo da área, em metros. */
	static constexpr double MinSideM = 32.0;

private:
	FBox2D Area;
	int32 Ward;
};

/** Tira o distrito: quem estava nele volta para as regras da cidade. */
class QUADRASIM_API FCmdRemoveWard final : public FCityCommand
{
public:
	explicit FCmdRemoveWard(int32 InWard) : Ward(InWard) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Ward;
};

/** Ajuste do imposto do distrito, em pontos sobre o da zona (de -5 a +5). */
class QUADRASIM_API FCmdSetWardTax final : public FCityCommand
{
public:
	FCmdSetWardTax(int32 InWard, int32 InDelta) : Ward(InWard), Delta(InDelta) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Ward;
	int32 Delta;
};

/** Liga ou desliga, só no distrito, uma política que permite isso ("distrito": true no politica.json). */
class QUADRASIM_API FCmdSetWardPolicy final : public FCityCommand
{
public:
	FCmdSetWardPolicy(int32 InWard, int32 InPolicy, bool bInOn) : Ward(InWard), Policy(InPolicy), bOn(bInOn) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Ward;
	int32 Policy;
	bool bOn;
};
