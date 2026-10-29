#include "ServiceCommands.h"
#include "CitySimulation.h"
#include "QuadraSimLog.h"
#include "QuadraText.h"

#define LOCTEXT_NAMESPACE "Quadra.Servicos"

TArray<int32> FCmdPlacePublicBuilding::FootprintAt(const FCitySimulation& Sim, const FVector2D& InPoint, int32 InType, FText& OutReason)
{
	if (!Sim.GetData().Services.Types.IsValidIndex(InType))
	{
		OutReason = LOCTEXT("PredioDesconhecido", "prédio desconhecido");
		return TArray<int32>();
	}
	const FPublicBuildingType& T = Sim.GetData().Services.Types[InType];
	const int32 Cell = Sim.GetZones().FindCellContaining(InPoint);
	if (Cell == INDEX_NONE)
	{
		OutReason = LOCTEXT("AponteCelulas", "aponte para as células ao lado de uma estrada");
		return TArray<int32>();
	}
	return FBuildingSet::FindFootprint(Sim.GetZones(), Cell, T.WidthCells, T.DepthCells, OutReason);
}

FString FCmdPlacePublicBuilding::Describe() const
{
	return FString::Printf(TEXT("prédio público %d em (%.0f, %.0f)"), Type, Point.X, Point.Y);
}

FCommandResult FCmdPlacePublicBuilding::Validate(const FCitySimulation& Sim) const
{
	if (Sim.GetData().Services.Types.IsValidIndex(Type) && !Sim.GetProgression().IsPublicUnlocked(Sim.GetData(), Type))
	{
		const FPublicBuildingType& T = Sim.GetData().Services.Types[Type];
		return FCommandResult::Fail(FText::Format(LOCTEXT("PredioBloqueado", "{0}: {1}"), QuadraText::Name(TEXT("servicos"), T.Id, T.Name),
			FProgression::LockedReason(Sim.GetData(), Sim.GetData().Progression.PublicMilestone[Type])));
	}
	FText Reason;
	const TArray<int32> Footprint = FootprintAt(Sim, Point, Type, Reason);
	if (Footprint.Num() == 0)
	{
		return FCommandResult::Fail(Reason);
	}
	if (Sim.GetData().Services.Types[Type].bNeedsWater)
	{
		// Porto: alguma célula do lote a até três células da água (em qualquer direção).
		const FTerrain& Terrain = Sim.GetTerrain();
		const double Reach = Sim.GetData().General.CellSizeM * 3.0;
		bool bShore = false;
		for (const int32 Cell : Footprint)
		{
			const FVector2D Center = Sim.GetZones().GetCell(Cell).Center;
			for (int32 i = 0; i < 16 && !bShore; ++i)
			{
				const double Angle = UE_DOUBLE_TWO_PI * i / 16.0;
				bShore = Terrain.IsWaterAt(Center + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Reach);
			}
		}
		if (!bShore)
		{
			return FCommandResult::Fail(LOCTEXT("PrecisaAgua", "precisa ficar na beira de um rio ou lago"));
		}
	}
	return FCommandResult::Ok(Sim.GetData().Services.Types[Type].Cost);
}

void FCmdPlacePublicBuilding::Apply(FCitySimulation& Sim) const
{
	FText Reason;
	const TArray<int32> Footprint = FootprintAt(Sim, Point, Type, Reason);
	const int32 Index = Sim.GetBuildingsMutable().AddPublic(Sim.GetZonesMutable(), Sim.GetData(), Type, Footprint);
	const FBuilding& Building = Sim.GetBuildings().Get(Index);
	UE_LOG(LogServices, Log, TEXT("%s construído em (%.0f, %.0f), prédio %d"), *Sim.GetData().Services.Types[Type].Name, Building.Center.X, Building.Center.Y, Index);
}

int64 FCmdDemolishPublicBuilding::RefundOf(const FCitySimulation& Sim, int32 InBuilding)
{
	if (!Sim.GetBuildings().IsAlive(InBuilding) || !Sim.GetBuildings().Get(InBuilding).IsPublic())
	{
		return 0;
	}
	const FPublicBuildingType& T = Sim.GetData().Services.Types[Sim.GetBuildings().Get(InBuilding).PublicType];
	return FMath::RoundToInt64(T.Cost * Sim.GetData().Roads.Rules.DemolishRefund);
}

FString FCmdDemolishPublicBuilding::Describe() const
{
	return FString::Printf(TEXT("demolir prédio público %d"), Building);
}

FCommandResult FCmdDemolishPublicBuilding::Validate(const FCitySimulation& Sim) const
{
	if (!Sim.GetBuildings().IsAlive(Building) || !Sim.GetBuildings().Get(Building).IsPublic())
	{
		return FCommandResult::Fail(LOCTEXT("PublicoSumiu", "o prédio público não existe mais"));
	}
	return FCommandResult::Ok(-RefundOf(Sim, Building));
}

void FCmdDemolishPublicBuilding::Apply(FCitySimulation& Sim) const
{
	const FString Name = Sim.GetData().Services.Types[Sim.GetBuildings().Get(Building).PublicType].Name;
	Sim.GetBuildingsMutable().Remove(Building, Sim.GetZonesMutable());
	UE_LOG(LogServices, Log, TEXT("%s demolido"), *Name);
}

#undef LOCTEXT_NAMESPACE
