#include "WardCommands.h"
#include "CitySimulation.h"

#define LOCTEXT_NAMESPACE "Quadra.Distritos"

FString FCmdDrawWard::Describe() const
{
	return FString::Printf(TEXT("distrito %d: área de (%.0f, %.0f) a (%.0f, %.0f)"), Ward, Area.Min.X, Area.Min.Y, Area.Max.X, Area.Max.Y);
}

FCommandResult FCmdDrawWard::Validate(const FCitySimulation& Sim) const
{
	if (!Area.bIsValid || Area.GetSize().X < MinSideM || Area.GetSize().Y < MinSideM)
	{
		return FCommandResult::Fail(FText::Format(LOCTEXT("AreaPequena", "a área precisa de pelo menos {0} m de cada lado"), FText::AsNumber(MinSideM)));
	}
	if (Ward != INDEX_NONE && !Sim.GetWards().IsAlive(Ward))
	{
		return FCommandResult::Fail(LOCTEXT("DistritoSumiu", "esse distrito não existe mais"));
	}
	if (Ward == INDEX_NONE && Sim.GetWards().Count() >= FCityWards::MaxWards)
	{
		return FCommandResult::Fail(FText::Format(LOCTEXT("DistritosDemais", "a cidade já tem {0} distritos; para mais área, comece o desenho dentro de um deles"), FCityWards::MaxWards));
	}
	return Sim.IsGameOver() ? FCommandResult::Fail(LOCTEXT("FimDeJogo", "o governo caiu")) : FCommandResult::Ok();
}

void FCmdDrawWard::Apply(FCitySimulation& Sim) const
{
	if (Ward == INDEX_NONE)
	{
		Sim.GetWardsMutable().Add(Area);
	}
	else
	{
		Sim.GetWardsMutable().AddArea(Ward, Area);
	}
}

FString FCmdRemoveWard::Describe() const
{
	return FString::Printf(TEXT("tirar o distrito %d"), Ward);
}

FCommandResult FCmdRemoveWard::Validate(const FCitySimulation& Sim) const
{
	return Sim.GetWards().IsAlive(Ward) ? FCommandResult::Ok() : FCommandResult::Fail(LOCTEXT("DistritoSumiu", "esse distrito não existe mais"));
}

void FCmdRemoveWard::Apply(FCitySimulation& Sim) const
{
	Sim.GetWardsMutable().Remove(Ward);
}

FString FCmdSetWardTax::Describe() const
{
	return FString::Printf(TEXT("imposto do distrito %d em %+d pontos"), Ward, Delta);
}

FCommandResult FCmdSetWardTax::Validate(const FCitySimulation& Sim) const
{
	if (!Sim.GetWards().IsAlive(Ward))
	{
		return FCommandResult::Fail(LOCTEXT("DistritoSumiu", "esse distrito não existe mais"));
	}
	if (FMath::Abs(Delta) > FCityWards::MaxTaxDelta)
	{
		return FCommandResult::Fail(FText::Format(LOCTEXT("AjusteForaDaFaixa", "o ajuste vai de -{0} a +{0} pontos"), FCityWards::MaxTaxDelta));
	}
	return FCommandResult::Ok();
}

void FCmdSetWardTax::Apply(FCitySimulation& Sim) const
{
	Sim.GetWardsMutable().SetTaxDelta(Ward, Delta);
}

FString FCmdSetWardPolicy::Describe() const
{
	return FString::Printf(TEXT("%s a política %d no distrito %d"), bOn ? TEXT("ligar") : TEXT("desligar"), Policy, Ward);
}

FCommandResult FCmdSetWardPolicy::Validate(const FCitySimulation& Sim) const
{
	const FPoliticsConfig& Config = Sim.GetData().Politics;
	if (!Sim.GetWards().IsAlive(Ward))
	{
		return FCommandResult::Fail(LOCTEXT("DistritoSumiu", "esse distrito não existe mais"));
	}
	if (!Config.Policies.IsValidIndex(Policy) || !Config.Policies[Policy].bWard)
	{
		return FCommandResult::Fail(LOCTEXT("PoliticaSoDaCidade", "essa política vale só para a cidade inteira"));
	}
	if (bOn && Sim.GetPolitics().IsPolicyActive(Policy))
	{
		return FCommandResult::Fail(LOCTEXT("JaNaCidade", "essa política já está ligada na cidade inteira"));
	}
	if (bOn && !Sim.IsUnlocked(EUnlockKind::Feature, static_cast<int32>(EUnlockFeature::Policies)))
	{
		return FCommandResult::Fail(Sim.UnlockReason(EUnlockKind::Feature, static_cast<int32>(EUnlockFeature::Policies)));
	}
	if (bOn && !Sim.IsUnlocked(EUnlockKind::Policy, Policy))
	{
		return FCommandResult::Fail(Sim.GetPolitics().IsPolicyAllowed(Policy, Sim.GetData())
			? Sim.UnlockReason(EUnlockKind::Policy, Policy) : LOCTEXT("GovernoNaoPermite", "o governo atual não permite essa política"));
	}
	return Sim.IsGameOver() ? FCommandResult::Fail(LOCTEXT("FimDeJogo", "o governo caiu")) : FCommandResult::Ok();
}

void FCmdSetWardPolicy::Apply(FCitySimulation& Sim) const
{
	Sim.GetWardsMutable().SetPolicy(Ward, Policy, bOn);
}

#undef LOCTEXT_NAMESPACE
