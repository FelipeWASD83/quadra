#pragma once

#include "CoreMinimal.h"
#include "CityCommands.h"
#include "CityData.h"

/** Muda o imposto de uma zona (painel de orçamento, quadra.Imposto). */
class QUADRASIM_API FCmdSetTax final : public FCityCommand
{
public:
	FCmdSetTax(int32 InZone, int32 InPercent) : Zone(InZone), Percent(InPercent) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Zone;
	int32 Percent;
};

/** Depuração (quadra.Cidadaos): põe até Count moradores nas casas com vaga, na hora. */
class QUADRASIM_API FCmdAddResidents final : public FCityCommand
{
public:
	explicit FCmdAddResidents(int32 InCount) : Count(InCount) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Count;
};

/** Verba de um serviço (ciclo 5), em por cento do normal, dentro da faixa do economia.json. */
class QUADRASIM_API FCmdSetFunding final : public FCityCommand
{
public:
	FCmdSetFunding(EServiceKind InKind, int32 InPercent) : Kind(InKind), Percent(InPercent) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	EServiceKind Kind;
	int32 Percent;
};

/** Depuração (quadra.AvancarDias): roda Days dias inteiros de simulação agora. */
class QUADRASIM_API FCmdAdvanceDays final : public FCityCommand
{
public:
	explicit FCmdAdvanceDays(int32 InDays) : Days(InDays) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Days;
};

/** Depuração (quadra.Populacao): conta como se a cidade já tivesse chegado a Population habitantes (libera os marcos até ali). */
class QUADRASIM_API FCmdReachPopulation final : public FCityCommand
{
public:
	explicit FCmdReachPopulation(int64 InPopulation) : Population(InPopulation) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;
	virtual bool AllowedWhenBankrupt() const override { return true; }

private:
	int64 Population;
};
