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
