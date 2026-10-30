#include "TrafficCommands.h"
#include "CitySimulation.h"
#include "QuadraSimLog.h"

#define LOCTEXT_NAMESPACE "Quadra.Transito"

FString FCmdSpawnVehicles::Describe() const
{
	return FString::Printf(TEXT("pôr %d veículo(s) de teste"), Count);
}

FCommandResult FCmdSpawnVehicles::Validate(const FCitySimulation& Sim) const
{
	if (Count <= 0)
	{
		return FCommandResult::Fail(LOCTEXT("QuantidadeZero", "quantidade precisa ser maior que zero"));
	}
	if (Sim.GetRoads().NumEdges() == 0)
	{
		return FCommandResult::Fail(LOCTEXT("SemEstrada", "não há estrada"));
	}
	return FCommandResult::Ok();
}

void FCmdSpawnVehicles::Apply(FCitySimulation& Sim) const
{
	const int32 Spawned = Sim.GetTrafficMutable().SpawnRandom(Count, Sim.GetRoads(), Sim.GetData());
	UE_LOG(LogTraffic, Log, TEXT("%d de %d veículo(s) de teste na rua (os outros não tinham caminho ou espaço)"), Spawned, Count);
}

FCommandResult FCmdSpawnPedestrians::Validate(const FCitySimulation& Sim) const
{
	if (Count <= 0)
	{
		return FCommandResult::Fail(LOCTEXT("QuantidadeZero", "quantidade precisa ser maior que zero"));
	}
	return Sim.GetRoads().NumEdges() == 0 ? FCommandResult::Fail(LOCTEXT("SemEstrada", "não há estrada")) : FCommandResult::Ok();
}

void FCmdSpawnPedestrians::Apply(FCitySimulation& Sim) const
{
	const int32 Spawned = Sim.GetPedestriansMutable().SpawnRandom(Count, Sim.GetRoads(), Sim.GetData(), &Sim.GetTraffic());
	UE_LOG(LogTraffic, Log, TEXT("%d de %d grupo(s) de pedestres de teste andando"), Spawned, Count);
}

#undef LOCTEXT_NAMESPACE
