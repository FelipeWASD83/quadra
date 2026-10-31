#pragma once

#include "CoreMinimal.h"
#include "CityCommands.h"
#include "RoadGraph.h"

/** Pedágio (M18): põe a cabine na estrada perto do ponto, ou tira a que já está nesse trecho. */
class QUADRASIM_API FCmdToggleToll final : public FCityCommand
{
public:
	explicit FCmdToggleToll(const FVector2D& InPoint) : Point(InPoint) {}

	/** O trecho e a posição da cabine; false com o motivo se não dá. */
	static bool Locate(const FCitySimulation& Sim, const FVector2D& At, FRoadEdgeId& OutEdge, double& OutAlongA, FText& OutReason);
	/** Já tem cabine nesse trecho (então o comando tira)? */
	static bool HasBooth(const FCitySimulation& Sim, FRoadEdgeId Edge);

	virtual FString Describe() const override { return FString::Printf(TEXT("pedágio em (%.0f, %.0f)"), Point.X, Point.Y); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	FVector2D Point;
};

/** Condomínio (M18): a área retangular com muro, com a mensalidade inicial dos dados. */
class QUADRASIM_API FCmdCreateCondo final : public FCityCommand
{
public:
	explicit FCmdCreateCondo(const FBox2D& InBox) : Box(InBox) {}

	/** Quanto custa o muro e a portaria dessa área. */
	static int64 CostOf(const FCitySimulation& Sim, const FBox2D& Box);
	/**
	 * A área que vale de verdade: cada lado com uma rua paralela a menos de um lote de distância encosta na
	 * calçada dela (do lado de dentro), para o muro não cortar os lotes ao meio nem passar dentro das casas.
	 */
	static FBox2D Snap(const FCitySimulation& Sim, const FBox2D& Box);

	virtual FString Describe() const override { return FString::Printf(TEXT("condomínio de (%.0f, %.0f) a (%.0f, %.0f)"), Box.Min.X, Box.Min.Y, Box.Max.X, Box.Max.Y); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	FBox2D Box;
};

class QUADRASIM_API FCmdRemoveCondo final : public FCityCommand
{
public:
	explicit FCmdRemoveCondo(int32 InCondo) : Condo(InCondo) {}

	virtual FString Describe() const override { return FString::Printf(TEXT("tirar o condomínio %d"), Condo); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Condo;
};

class QUADRASIM_API FCmdSetCondoFee final : public FCityCommand
{
public:
	FCmdSetCondoFee(int32 InCondo, double InFee) : Condo(InCondo), Fee(InFee) {}

	virtual FString Describe() const override { return FString::Printf(TEXT("mensalidade do condomínio %d em %.0f"), Condo, Fee); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	int32 Condo;
	double Fee;
};
