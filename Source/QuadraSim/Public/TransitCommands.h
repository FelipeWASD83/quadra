#pragma once

#include "CoreMinimal.h"
#include "CityCommands.h"
#include "RoadGraph.h"

/** Ponto de ônibus (M16) na calçada da rua mais perto do ponto, do lado do ponto. */
class QUADRASIM_API FCmdPlaceBusStop final : public FCityCommand
{
public:
	explicit FCmdPlaceBusStop(const FVector2D& InPoint) : Point(InPoint) {}

	/** Trecho, posição e lado onde o ponto ficaria; false com o motivo se não dá. */
	static bool Locate(const FCitySimulation& Sim, const FVector2D& At, FRoadEdgeId& OutEdge, double& OutAlongA, int8& OutSide, FText& OutReason);
	/** Distância mínima entre dois pontos. */
	static constexpr double MinSpacingM = 24.0;

	virtual FString Describe() const override { return FString::Printf(TEXT("ponto de ônibus em (%.0f, %.0f)"), Point.X, Point.Y); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	FVector2D Point;
};

class QUADRASIM_API FCmdRemoveBusStop final : public FCityCommand
{
public:
	explicit FCmdRemoveBusStop(int32 InStop) : Stop(InStop) {}

	virtual FString Describe() const override { return FString::Printf(TEXT("tirar o ponto de ônibus %d"), Stop); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Stop;
};

/** Linha nova pelos pontos na ordem dada, com os ônibus saindo da garagem mais perto do primeiro ponto. */
class QUADRASIM_API FCmdCreateBusLine final : public FCityCommand
{
public:
	FCmdCreateBusLine(const TArray<int32>& InStops, int32 InBuses) : Stops(InStops), Buses(InBuses) {}

	/** A garagem mais perto do ponto (prédio público de garagem); INDEX_NONE se a cidade não tem. */
	static int32 FindDepot(const FCitySimulation& Sim, const FVector2D& Near);

	virtual FString Describe() const override { return FString::Printf(TEXT("linha de ônibus com %d ponto(s) e %d ônibus"), Stops.Num(), Buses); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	TArray<int32> Stops;
	int32 Buses;
};

class QUADRASIM_API FCmdSetLineBuses final : public FCityCommand
{
public:
	FCmdSetLineBuses(int32 InLine, int32 InBuses) : Line(InLine), Buses(InBuses) {}

	virtual FString Describe() const override { return FString::Printf(TEXT("linha %d com %d ônibus"), Line, Buses); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Line;
	int32 Buses;
};

class QUADRASIM_API FCmdRemoveBusLine final : public FCityCommand
{
public:
	explicit FCmdRemoveBusLine(int32 InLine) : Line(InLine) {}

	virtual FString Describe() const override { return FString::Printf(TEXT("apagar a linha de ônibus %d"), Line); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Line;
};
