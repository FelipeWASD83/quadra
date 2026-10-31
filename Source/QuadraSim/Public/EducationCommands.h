#pragma once

#include "CoreMinimal.h"
#include "CityCommands.h"

/** Console (quadra.Educacao): põe N pessoas de uma faixa de idade e um nível no prédio de moradia. */
class QUADRASIM_API FCmdSetCohort final : public FCityCommand
{
public:
	FCmdSetCohort(int32 InBuilding, int32 InBand, int32 InLevel, double InPeople) : Building(InBuilding), Band(InBand), Level(InLevel), People(InPeople) {}

	virtual FString Describe() const override { return FString::Printf(TEXT("prédio %d: %.0f pessoas na faixa %d, nível %d"), Building, People, Band, Level); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Building;
	int32 Band;
	int32 Level;
	double People;
};

/** Console (quadra.EscolaPrivada): abre uma escola privada da etapa perto do ponto, sem esperar a demanda. */
class QUADRASIM_API FCmdOpenPrivateSchool final : public FCityCommand
{
public:
	FCmdOpenPrivateSchool(const FVector2D& InNear, int32 InStage) : Near(InNear), Stage(InStage) {}

	virtual FString Describe() const override { return FString::Printf(TEXT("escola privada da etapa %d perto de (%.0f, %.0f)"), Stage, Near.X, Near.Y); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	FVector2D Near;
	int32 Stage;
};

/** Desapropriar uma escola privada (M17): a cidade paga a indenização e o lugar fica livre. */
class QUADRASIM_API FCmdExpropriateSchool final : public FCityCommand
{
public:
	explicit FCmdExpropriateSchool(int32 InBuilding) : Building(InBuilding) {}

	/** Meses de mensalidade das vagas ocupadas dela (a parte dela na etapa), em dinheiro. */
	static int64 Indemnity(const FCitySimulation& Sim, int32 Building);

	virtual FString Describe() const override { return FString::Printf(TEXT("desapropriar a escola privada %d"), Building); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Building;
};

/** Console (quadra.AnosDeMatricula): passa N anos de vida só na educação (nascer, envelhecer, estudar), sem economia nem trânsito. */
class QUADRASIM_API FCmdAdvanceSchoolYears final : public FCityCommand
{
public:
	explicit FCmdAdvanceSchoolYears(int32 InYears) : Years(InYears) {}

	virtual FString Describe() const override { return FString::Printf(TEXT("passar %d ano(s) de educação"), Years); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Years;
};
