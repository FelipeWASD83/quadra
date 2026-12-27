#include "EducationCommands.h"
#include "CitySimulation.h"

#define LOCTEXT_NAMESPACE "Quadra.Educacao"

namespace
{
	FCommandResult EducationDisabled()
	{
		return FCommandResult::Fail(LOCTEXT("SemEducacao", "esta partida não tem idade nem educação"));
	}

	bool IsPrivateSchool(const FCitySimulation& Sim, int32 Building)
	{
		if (!Sim.GetBuildings().IsAlive(Building) || !Sim.GetBuildings().Get(Building).IsPublic())
		{
			return false;
		}
		const FPublicBuildingType& T = Sim.GetData().Services.Types[Sim.GetBuildings().Get(Building).PublicType];
		return T.Service == EServiceKind::Education && T.bPrivateSchool;
	}
}

FCommandResult FCmdSetCohort::Validate(const FCitySimulation& Sim) const
{
	if (!FEducationSystem::IsEnabled(Sim.GetData()))
	{
		return EducationDisabled();
	}
	const FBuildingSet& Buildings = Sim.GetBuildings();
	if (!Buildings.IsAlive(Building) || Buildings.Get(Building).IsPublic() || Sim.GetData().Buildings.Types[Buildings.Get(Building).Type].Households <= 0)
	{
		return FCommandResult::Fail(LOCTEXT("SoMoradia", "só prédio de moradia tem idade e educação"));
	}
	if (Band < 0 || Band >= AgeBandCount || Level < 0 || Level >= EducationLevelCount || People < 0.0)
	{
		return FCommandResult::Fail(LOCTEXT("FaixaNivelFora", "faixa de 0 a 5, nível de 0 a 4, pessoas a partir de 0"));
	}
	return FCommandResult::Ok(0);
}

void FCmdSetCohort::Apply(FCitySimulation& Sim) const
{
	Sim.GetEducationMutable().SetCohort(Sim.GetBuildingsMutable(), Sim.GetData(), Building, Band, Level, People);
}

FCommandResult FCmdOpenPrivateSchool::Validate(const FCitySimulation& Sim) const
{
	if (!FEducationSystem::IsEnabled(Sim.GetData()))
	{
		return EducationDisabled();
	}
	if (Stage < 1 || Stage > SchoolStageCount)
	{
		return FCommandResult::Fail(LOCTEXT("EtapaFora", "a etapa vai de 1 (fundamental) a 4 (pós)"));
	}
	return FCommandResult::Ok(0);
}

void FCmdOpenPrivateSchool::Apply(FCitySimulation& Sim) const
{
	Sim.GetEducationMutable().OpenPrivateSchool(Sim.GetBuildingsMutable(), Sim.GetZonesMutable(), Sim.GetData(), Near, Stage);
	Sim.RefreshServices();
}

int64 FCmdExpropriateSchool::Indemnity(const FCitySimulation& Sim, int32 Building)
{
	if (!IsPrivateSchool(Sim, Building))
	{
		return 0;
	}
	const FCityData& Data = Sim.GetData();
	const FPublicBuildingType& T = Data.Services.Types[Sim.GetBuildings().Get(Building).PublicType];
	const FEducationStats& S = Sim.GetEducation().GetStats();
	const int32 Stage = FMath::Clamp(T.SchoolLevel, 1, SchoolStageCount) - 1;
	// Quanto das vagas privadas da etapa está ocupado, vezes a capacidade dela: o que ela fatura por mês.
	const double Occupied = S.PrivateSeats[Stage] > 0.0 ? FMath::Clamp(S.EnrolledPrivate[Stage] / S.PrivateSeats[Stage], 0.0, 1.0) : 0.0;
	const double Monthly = T.Capacity * Occupied * Data.Education.TuitionMoneyPerMonth[Stage];
	// Escola vazia ainda custa um mês de lotação mínima (prédio, terreno).
	return FMath::RoundToInt64(FMath::Max(Monthly, T.Capacity * 0.1 * Data.Education.TuitionMoneyPerMonth[Stage]) * Data.Education.ExpropriationMonths);
}

FCommandResult FCmdExpropriateSchool::Validate(const FCitySimulation& Sim) const
{
	if (!IsPrivateSchool(Sim, Building))
	{
		return FCommandResult::Fail(LOCTEXT("NaoPrivada", "só escola privada se desapropria"));
	}
	return FCommandResult::Ok(Indemnity(Sim, Building));
}

void FCmdExpropriateSchool::Apply(FCitySimulation& Sim) const
{
	Sim.GetBuildingsMutable().Remove(Building, Sim.GetZonesMutable());
	Sim.RefreshServices();
}

FCommandResult FCmdAdvanceSchoolYears::Validate(const FCitySimulation& Sim) const
{
	if (!FEducationSystem::IsEnabled(Sim.GetData()))
	{
		return EducationDisabled();
	}
	if (Years < 1 || Years > 100)
	{
		return FCommandResult::Fail(LOCTEXT("AnosFora", "de 1 a 100 anos"));
	}
	return FCommandResult::Ok(0);
}

void FCmdAdvanceSchoolYears::Apply(FCitySimulation& Sim) const
{
	Sim.AdvanceEducationDays(FMath::RoundToInt32(Years * Sim.GetData().Education.DaysPerYear));
}

#undef LOCTEXT_NAMESPACE
