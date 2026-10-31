#pragma once

#include "CoreMinimal.h"
#include "CityCommands.h"

/** Troca o governo (aba Políticas): custa caro, derruba a aprovação e desliga o que o governo novo não permite. */
class QUADRASIM_API FCmdSetGovernment final : public FCityCommand
{
public:
	explicit FCmdSetGovernment(int32 InGovernment) : Government(InGovernment) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Government;
};

/** Liga ou desliga uma política; o custo dela vai para o orçamento do mês. */
class QUADRASIM_API FCmdSetPolicy final : public FCityCommand
{
public:
	FCmdSetPolicy(int32 InPolicy, bool bInOn) : Policy(InPolicy), bOn(bInOn) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Policy;
	bool bOn;
};

/** Nível de financiamento do exército (politica.json, custo por nível). */
class QUADRASIM_API FCmdSetArmy final : public FCityCommand
{
public:
	explicit FCmdSetArmy(int32 InLevel) : Level(InLevel) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Level;
};

/** Os impostos novos do M9. */
enum class EExtraTax : uint8
{
	LowIncome,
	MiddleIncome,
	HighIncome,
	Import,
	Export,
	/** M17: faixa por nível de educação (sem estudo, fundamental, médio, superior, pós), no lugar das três de renda. */
	EduNone,
	EduPrimary,
	EduSecondary,
	EduHigher,
	EduPost,
	/** M18: imposto sobre a mensalidade do condomínio. */
	Condo
};

/** Muda um imposto além do da zona (aba Impostos): faixa de renda, tarifa de importação, imposto de exportação. */
class QUADRASIM_API FCmdSetExtraTax final : public FCityCommand
{
public:
	FCmdSetExtraTax(EExtraTax InKind, int32 InPoints) : Kind(InKind), Points(InPoints) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

	static int32 Current(const FCitySimulation& Sim, EExtraTax Kind);

private:
	EExtraTax Kind;
	int32 Points;
};
