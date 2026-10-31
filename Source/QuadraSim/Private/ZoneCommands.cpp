#include "ZoneCommands.h"
#include "CitySimulation.h"
#include "QuadraSimLog.h"
#include "QuadraText.h"

#define LOCTEXT_NAMESPACE "Quadra.Zonas"

namespace
{
	/** Célula de prédio público não recebe zona: o pincel passa por cima sem mexer. */
	bool IsPublicCell(const FCitySimulation& Sim, int32 Cell)
	{
		const int32 Building = Sim.GetZones().GetCell(Cell).Building;
		return Building != INDEX_NONE && Sim.GetBuildings().IsAlive(Building) && Sim.GetBuildings().Get(Building).IsPublic();
	}
}

int32 FCmdPaintZone::CountChanges(const FCitySimulation& Sim, const FBox2D& InArea, int32 InZone)
{
	TArray<int32> Cells;
	Sim.GetZones().QueryCells(InArea, Cells);
	int32 Changes = 0;
	for (const int32 Cell : Cells)
	{
		Changes += Sim.GetZones().GetCell(Cell).Zone != InZone && !IsPublicCell(Sim, Cell) ? 1 : 0;
	}
	return Changes;
}

FString FCmdPaintZone::Describe() const
{
	return FString::Printf(TEXT("%s de (%.0f, %.0f) a (%.0f, %.0f)"), Zone == INDEX_NONE ? TEXT("apagar zona") : TEXT("zonear"),
		Area.Min.X, Area.Min.Y, Area.Max.X, Area.Max.Y);
}

FCommandResult FCmdPaintZone::Validate(const FCitySimulation& Sim) const
{
	if (Zone != INDEX_NONE && !Sim.GetData().Zones.Types.IsValidIndex(Zone))
	{
		return FCommandResult::Fail(LOCTEXT("ZonaDesconhecida", "zona desconhecida"));
	}
	if (Zone != INDEX_NONE && !Sim.IsUnlocked(EUnlockKind::Zone, Zone))
	{
		const FZoneType& Type = Sim.GetData().Zones.Types[Zone];
		return FCommandResult::Fail(FText::Format(LOCTEXT("ZonaBloqueada", "{0}: {1}"), QuadraText::Name(TEXT("zonas"), Type.Id, Type.Name),
			Sim.UnlockReason(EUnlockKind::Zone, Zone)));
	}
	if (CountChanges(Sim, Area, Zone) == 0)
	{
		return FCommandResult::Fail(Zone == INDEX_NONE ? LOCTEXT("NadaApagar", "nada para apagar aqui") : LOCTEXT("NadaZonear", "nenhuma célula para zonear aqui"));
	}
	return FCommandResult::Ok();
}

void FCmdPaintZone::Apply(FCitySimulation& Sim) const
{
	FZoneGrid& Zones = Sim.GetZonesMutable();
	FBuildingSet& Buildings = Sim.GetBuildingsMutable();
	TArray<int32> Cells;
	Zones.QueryCells(Area, Cells);
	int32 Changed = 0;
	for (const int32 Cell : Cells)
	{
		if (Zones.GetCell(Cell).Zone == Zone || IsPublicCell(Sim, Cell))
		{
			continue;
		}
		// Prédio não fica em zona que não é a dele.
		Buildings.Remove(Zones.GetCell(Cell).Building, Zones);
		Zones.SetZone(Cell, Zone);
		++Changed;
	}
	UE_LOG(LogZoning, Log, TEXT("%d célula(s) %s"), Changed, Zone == INDEX_NONE ? TEXT("sem zona") : *FString::Printf(TEXT("viraram %s"), *Sim.GetData().Zones.Types[Zone].Name));
}

FString FCmdGrowBuildings::Describe() const
{
	return FString::Printf(TEXT("crescer até %d prédio(s)"), Count);
}

FCommandResult FCmdGrowBuildings::Validate(const FCitySimulation& Sim) const
{
	if (Count <= 0)
	{
		return FCommandResult::Fail(LOCTEXT("QuantidadeZero", "quantidade precisa ser maior que zero"));
	}
	if (Zone != INDEX_NONE && !Sim.GetData().Zones.Types.IsValidIndex(Zone))
	{
		return FCommandResult::Fail(LOCTEXT("ZonaDesconhecida", "zona desconhecida"));
	}
	return FCommandResult::Ok();
}

void FCmdGrowBuildings::Apply(FCitySimulation& Sim) const
{
	int32 Placed = 0;
	// As mesmas regras do crescimento do dia (M14): classe pelo lugar, nível de nascer do marco. A rede fica de fora
	// de propósito, também a folga (11.2).
	FGrowRules Rules = Sim.MakeGrowRules();
	Rules.HasRoom = nullptr;
	Rules.OnPlaced = nullptr;
	for (int32 Z = 0; Z < Sim.GetData().Zones.Types.Num(); ++Z)
	{
		if (Zone == INDEX_NONE || Zone == Z)
		{
			Placed += Sim.GetBuildingsMutable().Grow(Sim.GetZonesMutable(), Sim.GetData(), Sim.GetRandom(), Z, Count, [](const FZoneCell&) { return true; }, &Rules);
		}
	}
	UE_LOG(LogZoning, Log, TEXT("Crescimento forçado: %d prédio(s)"), Placed);
}

#undef LOCTEXT_NAMESPACE
