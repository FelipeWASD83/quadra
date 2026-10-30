#pragma once

#include "CoreMinimal.h"
#include "CityCommands.h"

/** Depuração (quadra.Veiculos): põe Count viagens de teste entre pontos sorteados da malha. */
class QUADRASIM_API FCmdSpawnVehicles final : public FCityCommand
{
public:
	explicit FCmdSpawnVehicles(int32 InCount) : Count(InCount) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Count;
};

/** Depuração (quadra.Pedestres, M13): põe Count caminhadas de teste entre pontos perto uns dos outros. */
class QUADRASIM_API FCmdSpawnPedestrians final : public FCityCommand
{
public:
	explicit FCmdSpawnPedestrians(int32 InCount) : Count(InCount) {}

	virtual FString Describe() const override { return FString::Printf(TEXT("pôr %d grupo(s) de pedestres de teste"), Count); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Count;
};
