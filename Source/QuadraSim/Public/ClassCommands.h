#pragma once

#include "CoreMinimal.h"
#include "CityCommands.h"
#include "Unlocks.h"
#include "CityData.h"

/** O prédio de zona embaixo do ponto (pela célula); INDEX_NONE se não há. */
QUADRASIM_API int32 FindZoneBuildingAt(const FCitySimulation& Sim, const FVector2D& PointM);

/**
 * Depuração (quadra.Classe, M14): troca a classe de um prédio de moradia por um tipo da classe nova no mesmo
 * nível; se o tamanho muda, reconstrói (quem morava procura casa da classe antiga ou vai embora).
 */
class QUADRASIM_API FCmdSetBuildingClass final : public FCityCommand
{
public:
	FCmdSetBuildingClass(int32 InBuilding, int32 InClass) : Building(InBuilding), Class(InClass) {}

	virtual FString Describe() const override { return FString::Printf(TEXT("classe %s no prédio %d"), CitizenClassId(Class), Building); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 TypeFor(const FCitySimulation& Sim) const;

	int32 Building;
	int32 Class;
};

/** Depuração (quadra.SubirNivel, M14): sobe o prédio um nível agora, sem esperar o valor e os dias (respeita o lote). */
class QUADRASIM_API FCmdLevelUpBuilding final : public FCityCommand
{
public:
	explicit FCmdLevelUpBuilding(int32 InBuilding) : Building(InBuilding) {}

	virtual FString Describe() const override { return FString::Printf(TEXT("subir de nível o prédio %d"), Building); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

	static int32 NextType(const FCitySimulation& Sim, int32 Building);

private:
	int32 Building;
};

/** Depuração (quadra.Predio, M14): põe um tipo de prédio de zona escolhido na célula de frente perto do ponto. */
class QUADRASIM_API FCmdPlaceZoneBuilding final : public FCityCommand
{
public:
	FCmdPlaceZoneBuilding(const FVector2D& InPoint, int32 InType) : Point(InPoint), Type(InType) {}

	virtual FString Describe() const override { return FString::Printf(TEXT("prédio de zona tipo %d em (%.0f, %.0f)"), Type, Point.X, Point.Y); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 FrontCell(const FCitySimulation& Sim) const;

	FVector2D Point;
	int32 Type;
};

/** Depuração (quadra.Liberar, M14): libera um item à mão ("zona:escritorio", "estrada:avenida", "predio:aeroporto", "politica:propaganda"). */
class QUADRASIM_API FCmdForceUnlock final : public FCityCommand
{
public:
	explicit FCmdForceUnlock(const FString& InKey) : Key(InKey) {}

	virtual FString Describe() const override { return FString::Printf(TEXT("liberar %s"), *Key); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	FString Key;
};
