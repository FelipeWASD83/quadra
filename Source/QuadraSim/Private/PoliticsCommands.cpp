#include "PoliticsCommands.h"
#include "CitySimulation.h"

#define LOCTEXT_NAMESPACE "Quadra.Politica"

namespace
{
	FCommandResult GameOverResult(const FCitySimulation& Sim)
	{
		return Sim.IsGameOver() ? FCommandResult::Fail(LOCTEXT("FimDeJogo", "o governo caiu")) : FCommandResult::Ok();
	}
}

FString FCmdSetGovernment::Describe() const
{
	return FString::Printf(TEXT("trocar o governo para %d"), Government);
}

namespace
{
	/** M18: o recurso precisa estar liberado (a prefeitura, o quartel...). */
	bool FeatureLocked(const FCitySimulation& Sim, EUnlockFeature Feature, FCommandResult& Out)
	{
		if (Sim.IsUnlocked(EUnlockKind::Feature, static_cast<int32>(Feature)))
		{
			return false;
		}
		Out = FCommandResult::Fail(Sim.UnlockReason(EUnlockKind::Feature, static_cast<int32>(Feature)));
		return true;
	}
}

FCommandResult FCmdSetGovernment::Validate(const FCitySimulation& Sim) const
{
	FCommandResult Locked;
	if (FeatureLocked(Sim, EUnlockFeature::Government, Locked))
	{
		return Locked;
	}
	const FPoliticsConfig& C = Sim.GetData().Politics;
	if (!C.Governments.IsValidIndex(Government))
	{
		return FCommandResult::Fail(LOCTEXT("GovernoNaoExiste", "esse governo não existe"));
	}
	if (Government == Sim.GetPolitics().GetGovernment())
	{
		return FCommandResult::Fail(LOCTEXT("JaEsseGoverno", "a cidade já tem esse governo"));
	}
	const FCommandResult Over = GameOverResult(Sim);
	return Over.bOk ? FCommandResult::Ok(C.GovernmentChangeCost) : Over;
}

void FCmdSetGovernment::Apply(FCitySimulation& Sim) const
{
	Sim.GetPoliticsMutable().SetGovernment(Government, Sim.GetData());
	// P4: o que o governo novo não permite cai também nos distritos.
	Sim.GetWardsMutable().DropDisallowed(Sim.GetPolitics(), Sim.GetData());
	Sim.RefreshPolitics();
}

FString FCmdSetPolicy::Describe() const
{
	return FString::Printf(TEXT("%s a política %d"), bOn ? TEXT("ligar") : TEXT("desligar"), Policy);
}

FCommandResult FCmdSetPolicy::Validate(const FCitySimulation& Sim) const
{
	if (!Sim.GetData().Politics.Policies.IsValidIndex(Policy))
	{
		return FCommandResult::Fail(LOCTEXT("PoliticaNaoExiste", "essa política não existe"));
	}
	FCommandResult Locked;
	if (bOn && FeatureLocked(Sim, EUnlockFeature::Policies, Locked))
	{
		return Locked;
	}
	if (bOn && !Sim.IsUnlocked(EUnlockKind::Policy, Policy))
	{
		// Desde o M14 a política pode pedir mais que o governo (prédio, marco): o motivo vem do desbloqueio.
		return FCommandResult::Fail(Sim.GetPolitics().IsPolicyAllowed(Policy, Sim.GetData())
			? Sim.UnlockReason(EUnlockKind::Policy, Policy) : LOCTEXT("GovernoNaoPermite", "o governo atual não permite essa política"));
	}
	return GameOverResult(Sim);
}

void FCmdSetPolicy::Apply(FCitySimulation& Sim) const
{
	Sim.GetPoliticsMutable().SetPolicy(Policy, bOn);
	Sim.RefreshPolitics();
}

FString FCmdSetArmy::Describe() const
{
	return FString::Printf(TEXT("exército no nível %d"), Level);
}

FCommandResult FCmdSetArmy::Validate(const FCitySimulation& Sim) const
{
	FCommandResult Locked;
	if (Level > 0 && FeatureLocked(Sim, EUnlockFeature::Army, Locked))
	{
		return Locked;
	}
	if (!Sim.GetData().Politics.ArmyLevelCost.IsValidIndex(Level))
	{
		return FCommandResult::Fail(FText::Format(LOCTEXT("NivelExercito", "o exército vai do nível 0 ao {0}"), Sim.GetData().Politics.ArmyLevelCost.Num() - 1));
	}
	return GameOverResult(Sim);
}

void FCmdSetArmy::Apply(FCitySimulation& Sim) const
{
	Sim.GetPoliticsMutable().SetArmyLevel(Level);
	Sim.RefreshPolitics();
}

FString FCmdSetExtraTax::Describe() const
{
	return FString::Printf(TEXT("imposto extra %d em %d"), static_cast<int32>(Kind), Points);
}

int32 FCmdSetExtraTax::Current(const FCitySimulation& Sim, EExtraTax Kind)
{
	const FEconomyExtras& X = Sim.GetEconomy().GetExtras();
	switch (Kind)
	{
	case EExtraTax::Import: return X.ImportTariff;
	case EExtraTax::Export: return X.ExportTax;
	case EExtraTax::EduNone:
	case EExtraTax::EduPrimary:
	case EExtraTax::EduSecondary:
	case EExtraTax::EduHigher:
	case EExtraTax::EduPost: return X.EduBrackets[static_cast<int32>(Kind) - static_cast<int32>(EExtraTax::EduNone)];
	case EExtraTax::Condo: return X.CondoTax;
	default: return X.Brackets[static_cast<int32>(Kind)];
	}
}

FCommandResult FCmdSetExtraTax::Validate(const FCitySimulation& Sim) const
{
	FCommandResult Locked;
	if (FeatureLocked(Sim, EUnlockFeature::AdvancedTaxes, Locked))
	{
		return Locked;
	}
	const FPoliticsConfig& C = Sim.GetData().Politics;
	const bool bTrade = Kind == EExtraTax::Import || Kind == EExtraTax::Export || Kind == EExtraTax::Condo;
	const int32 Min = bTrade ? 0 : C.BracketMin;
	const int32 Max = bTrade ? C.TradeTaxMax : C.BracketMax;
	if (Points < Min || Points > Max)
	{
		return FCommandResult::Fail(FText::Format(LOCTEXT("FaixaExtra", "vai de {0} a {1} pontos"), Min, Max));
	}
	return FCommandResult::Ok();
}

void FCmdSetExtraTax::Apply(FCitySimulation& Sim) const
{
	FEconomy& Economy = Sim.GetEconomyMutable();
	switch (Kind)
	{
	case EExtraTax::Import: Economy.SetImportTariff(Points); break;
	case EExtraTax::Export: Economy.SetExportTax(Points); break;
	case EExtraTax::EduNone:
	case EExtraTax::EduPrimary:
	case EExtraTax::EduSecondary:
	case EExtraTax::EduHigher:
	case EExtraTax::EduPost: Economy.SetEduBracketTax(static_cast<int32>(Kind) - static_cast<int32>(EExtraTax::EduNone), Points); break;
	case EExtraTax::Condo: Economy.SetCondoTax(Points); break;
	default: Economy.SetBracketTax(static_cast<int32>(Kind), Points); break;
	}
	Sim.RefreshPolitics();
}

#undef LOCTEXT_NAMESPACE
