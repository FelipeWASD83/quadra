#include "EconomyCommands.h"
#include "CitySimulation.h"
#include "QuadraSimLog.h"
#include "QuadraText.h"

#define LOCTEXT_NAMESPACE "Quadra.Economia"

namespace
{
	/** Dez anos: mais que isso num comando só trava o jogo sem motivo. */
	constexpr int32 MaxDaysAtOnce = 3650;
}

FString FCmdSetTax::Describe() const
{
	return FString::Printf(TEXT("imposto da zona %d em %d%%"), Zone, Percent);
}

FCommandResult FCmdSetTax::Validate(const FCitySimulation& Sim) const
{
	const FCityData& Data = Sim.GetData();
	if (!Data.Zones.Types.IsValidIndex(Zone))
	{
		return FCommandResult::Fail(LOCTEXT("ZonaDesconhecida", "zona desconhecida"));
	}
	if (Percent < Data.Economy.MinTax || Percent > Data.Economy.MaxTax)
	{
		return FCommandResult::Fail(FText::Format(LOCTEXT("FaixaImposto", "o imposto vai de {0}% a {1}%"), Data.Economy.MinTax, Data.Economy.MaxTax));
	}
	return FCommandResult::Ok();
}

void FCmdSetTax::Apply(FCitySimulation& Sim) const
{
	// P5 (01/11/2026): a zona de densidade usa o imposto da origem; mudar uma muda todas as do mesmo grupo.
	const FCityData& Data = Sim.GetData();
	const int32 Origin = Data.Buildings.TypesZone(Zone);
	for (int32 Z = 0; Z < Data.Zones.Types.Num(); ++Z)
	{
		if (Data.Buildings.TypesZone(Z) == Origin)
		{
			Sim.GetEconomyMutable().SetTax(Z, Percent);
		}
	}
	UE_LOG(LogEconomy, Log, TEXT("Imposto %s: %d%%"), *Data.Zones.Types[Origin].Name, Percent);
}

FString FCmdSetFunding::Describe() const
{
	return FString::Printf(TEXT("verba de %s em %d%%"), ServiceKindId(Kind), Percent);
}

FCommandResult FCmdSetFunding::Validate(const FCitySimulation& Sim) const
{
	const FEconomyConfig& E = Sim.GetData().Economy;
	if (static_cast<int32>(Kind) < 0 || Kind >= EServiceKind::Count)
	{
		return FCommandResult::Fail(LOCTEXT("ServicoDesconhecido", "serviço desconhecido"));
	}
	if (Percent < E.FundingMin || Percent > E.FundingMax)
	{
		return FCommandResult::Fail(FText::Format(LOCTEXT("FaixaVerba", "a verba vai de {0}% a {1}%"), E.FundingMin, E.FundingMax));
	}
	return FCommandResult::Ok();
}

void FCmdSetFunding::Apply(FCitySimulation& Sim) const
{
	Sim.GetEconomyMutable().SetFunding(Kind, Percent);
	UE_LOG(LogEconomy, Log, TEXT("Verba de %s: %d%%"), ServiceKindId(Kind), Percent);
}

FString FCmdAddResidents::Describe() const
{
	return FString::Printf(TEXT("pôr %d morador(es)"), Count);
}

FCommandResult FCmdAddResidents::Validate(const FCitySimulation& Sim) const
{
	if (Count <= 0)
	{
		return FCommandResult::Fail(LOCTEXT("QuantidadeZero", "quantidade precisa ser maior que zero"));
	}
	const FCityStats& Stats = Sim.GetEconomy().GetStats();
	if (Stats.Residents >= Stats.HousingCapacity)
	{
		return FCommandResult::Fail(LOCTEXT("SemCasa", "não há casa com vaga (zoneie residencial e espere crescer)"));
	}
	return FCommandResult::Ok();
}

void FCmdAddResidents::Apply(FCitySimulation& Sim) const
{
	const int32 Placed = Sim.GetEconomyMutable().AddResidents(Sim.GetBuildingsMutable(), Sim.GetData(), Count);
	UE_LOG(LogEconomy, Log, TEXT("%d morador(es) chegaram de uma vez"), Placed);
}

FString FCmdAdvanceDays::Describe() const
{
	return FString::Printf(TEXT("avançar %d dia(s)"), Days);
}

FCommandResult FCmdAdvanceDays::Validate(const FCitySimulation& Sim) const
{
	if (Days <= 0 || Days > MaxDaysAtOnce)
	{
		return FCommandResult::Fail(FText::Format(LOCTEXT("Dias", "de 1 a {0} dias"), MaxDaysAtOnce));
	}
	return FCommandResult::Ok();
}

void FCmdAdvanceDays::Apply(FCitySimulation& Sim) const
{
	const int64 Steps = static_cast<int64>(Days) * Sim.GetClock().GetStepsPerDay();
	for (int64 i = 0; i < Steps && !Sim.GetEconomy().IsBankrupt(); ++i)
	{
		Sim.Step();
	}
	UE_LOG(LogEconomy, Log, TEXT("Avançou até %s"), *Sim.GetClock().GetDate().ToString(TEXT("%d/%m/%Y")));
}

FString FCmdReachPopulation::Describe() const
{
	return FString::Printf(TEXT("contar %lld habitante(s) para os marcos"), Population);
}

FCommandResult FCmdReachPopulation::Validate(const FCitySimulation& Sim) const
{
	if (Population <= Sim.GetProgression().GetBestPopulation())
	{
		return FCommandResult::Fail(FText::Format(LOCTEXT("JaChegou", "a cidade já chegou a {0} habitantes"), QuadraText::Number(Sim.GetProgression().GetBestPopulation())));
	}
	return FCommandResult::Ok();
}

void FCmdReachPopulation::Apply(FCitySimulation& Sim) const
{
	const TArray<int32> Reached = Sim.ReachPopulation(Population);
	UE_LOG(LogCity, Log, TEXT("quadra.Populacao: %d marco(s) novo(s)"), Reached.Num());
}

#undef LOCTEXT_NAMESPACE
