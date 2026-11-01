#include "ClassCommands.h"
#include "CitySimulation.h"
#include "QuadraSimLog.h"

#define LOCTEXT_NAMESPACE "Quadra.Classes"

namespace
{
	bool IsHousing(const FCityData& Data, int32 Zone)
	{
		return Data.Zones.Types.IsValidIndex(Zone) && Data.Zones.Types[Zone].Role == EZoneRole::Housing;
	}

	/** Troca o prédio pelo tipo novo: no lugar se o tamanho é o mesmo, reconstruindo se não; quem sai procura casa da classe. */
	bool ReplaceType(FCitySimulation& Sim, int32 Building, int32 NewType)
	{
		const FCityData& Data = Sim.GetData();
		const FBuilding& Old = Sim.GetBuildings().Get(Building);
		const FBuildingType& OldType = Data.Buildings.Types[Old.Type];
		const FBuildingType& Type = Data.Buildings.Types[NewType];
		const int32 OldClass = FMath::Clamp(Old.Class, 0, CitizenClassCount - 1);
		const bool bHousing = IsHousing(Data, Old.Zone);
		if (Type.WidthCells == OldType.WidthCells && Type.DepthCells == OldType.DepthCells && Type.Class == OldType.Class)
		{
			Sim.GetBuildingsMutable().ChangeType(Building, NewType, Data);
			return true;
		}
		int32 Displaced = 0;
		const int32 Rebuilt = Sim.GetBuildingsMutable().Rebuild(Building, NewType, Sim.GetZonesMutable(), Data, Displaced);
		if (Rebuilt == INDEX_NONE)
		{
			return false;
		}
		if (bHousing && Displaced > 0)
		{
			Sim.GetEconomyMutable().Rehouse(Sim.GetBuildingsMutable(), Data, OldClass, Displaced, TSet<int32>{ Rebuilt });
		}
		return true;
	}
}

int32 FindZoneBuildingAt(const FCitySimulation& Sim, const FVector2D& PointM)
{
	const FZoneGrid& Zones = Sim.GetZones();
	const int32 Cell = Zones.FindCellAt(PointM, Zones.GetCellSize() * 0.75);
	const int32 Building = Cell != INDEX_NONE ? Zones.GetCell(Cell).Building : INDEX_NONE;
	return Sim.GetBuildings().IsAlive(Building) && !Sim.GetBuildings().Get(Building).IsPublic() ? Building : INDEX_NONE;
}

int32 FCmdSetBuildingClass::TypeFor(const FCitySimulation& Sim) const
{
	const FCityData& Data = Sim.GetData();
	const FBuilding& B = Sim.GetBuildings().Get(Building);
	const FBuildingType& Current = Data.Buildings.Types[B.Type];
	// O mesmo nível na classe nova (ou o mais alto que ela tem abaixo dele); o mesmo tamanho primeiro.
	for (int32 Level = Current.Level; Level >= 1; --Level)
	{
		const TArray<int32> Types = Data.Buildings.TypesFor(B.Zone, Class, Level);
		if (Types.Num() == 0)
		{
			continue;
		}
		for (const int32 Type : Types)
		{
			if (Data.Buildings.Types[Type].WidthCells == Current.WidthCells && Data.Buildings.Types[Type].DepthCells == Current.DepthCells)
			{
				return Type;
			}
		}
		return Types[0];
	}
	return INDEX_NONE;
}

FCommandResult FCmdSetBuildingClass::Validate(const FCitySimulation& Sim) const
{
	if (!Sim.GetBuildings().IsAlive(Building) || Sim.GetBuildings().Get(Building).IsPublic())
	{
		return FCommandResult::Fail(LOCTEXT("SemPredio", "não há prédio de zona aqui"));
	}
	if (!IsHousing(Sim.GetData(), Sim.GetBuildings().Get(Building).Zone))
	{
		return FCommandResult::Fail(LOCTEXT("SoMoradia", "só prédio de moradia tem classe de morador"));
	}
	if (Class < 0 || Class >= CitizenClassCount)
	{
		return FCommandResult::Fail(LOCTEXT("ClasseErrada", "classe é baixa, media ou alta"));
	}
	if (Sim.GetBuildings().Get(Building).Class == Class)
	{
		return FCommandResult::Fail(LOCTEXT("JaDaClasse", "o prédio já é dessa classe"));
	}
	return TypeFor(Sim) == INDEX_NONE ? FCommandResult::Fail(LOCTEXT("SemTipo", "a classe não tem prédio nesse nível")) : FCommandResult::Ok();
}

void FCmdSetBuildingClass::Apply(FCitySimulation& Sim) const
{
	if (!ReplaceType(Sim, Building, TypeFor(Sim)))
	{
		UE_LOG(LogCity, Warning, TEXT("quadra.Classe: o prédio %d não coube no lote da classe nova"), Building);
	}
}

int32 FCmdLevelUpBuilding::NextType(const FCitySimulation& Sim, int32 Index)
{
	const FCityData& Data = Sim.GetData();
	if (!Sim.GetBuildings().IsAlive(Index) || Sim.GetBuildings().Get(Index).IsPublic())
	{
		return INDEX_NONE;
	}
	const FBuilding& B = Sim.GetBuildings().Get(Index);
	const FBuildingType& Current = Data.Buildings.Types[B.Type];
	const bool bHousing = IsHousing(Data, B.Zone);
	const double Value = Sim.GetLandValue().BuildingValue(B, Data);
	int32 Best = INDEX_NONE;
	double BestRank = -1.0;
	for (int32 i = 0; i < Data.Buildings.Types.Num(); ++i)
	{
		const FBuildingType& T = Data.Buildings.Types[i];
		if (T.Zone != Data.Buildings.TypesZone(B.Zone) || T.Level != Current.Level + 1 || T.Level > Data.Buildings.MaxLevelIn(B.Zone) || T.Resource != Current.Resource
			|| (bHousing && T.Class != Current.Class))
		{
			continue;
		}
		// Arranha-céu só onde o valor deixa; senão a mansão do mesmo nível.
		if (T.ValueMinimum > Value)
		{
			continue;
		}
		const bool bSameSize = T.WidthCells == Current.WidthCells && T.DepthCells == Current.DepthCells;
		const double Rank = (bSameSize ? 1000000.0 : 0.0) + T.ValueMinimum;
		if (Rank > BestRank)
		{
			BestRank = Rank;
			Best = i;
		}
	}
	return Best;
}

FCommandResult FCmdLevelUpBuilding::Validate(const FCitySimulation& Sim) const
{
	if (!Sim.GetBuildings().IsAlive(Building) || Sim.GetBuildings().Get(Building).IsPublic())
	{
		return FCommandResult::Fail(LOCTEXT("SemPredioNivel", "não há prédio de zona aqui"));
	}
	return NextType(Sim, Building) == INDEX_NONE ? FCommandResult::Fail(LOCTEXT("SemNivelAcima", "não há nível acima para esse prédio aqui")) : FCommandResult::Ok();
}

void FCmdLevelUpBuilding::Apply(FCitySimulation& Sim) const
{
	if (!ReplaceType(Sim, Building, NextType(Sim, Building)))
	{
		UE_LOG(LogCity, Warning, TEXT("quadra.SubirNivel: o prédio %d não coube no lote do nível de cima (faltam células livres da mesma zona ao lado)"), Building);
	}
}

int32 FCmdPlaceZoneBuilding::FrontCell(const FCitySimulation& Sim) const
{
	const FZoneGrid& Zones = Sim.GetZones();
	const int32 Cell = Zones.FindCellAt(Point, Zones.GetCellSize() * 0.75);
	if (Cell == INDEX_NONE)
	{
		return INDEX_NONE;
	}
	// A frente da coluna do ponto (a célula de profundidade 0).
	const FZoneCell& C = Zones.GetCell(Cell);
	return Zones.FindCell(C.Edge, C.Side, C.Column, 0);
}

FCommandResult FCmdPlaceZoneBuilding::Validate(const FCitySimulation& Sim) const
{
	const FCityData& Data = Sim.GetData();
	if (!Data.Buildings.Types.IsValidIndex(Type))
	{
		return FCommandResult::Fail(LOCTEXT("TipoPredio", "tipo de prédio desconhecido"));
	}
	const int32 Front = FrontCell(Sim);
	if (Front == INDEX_NONE || Data.Buildings.TypesZone(Sim.GetZones().GetCell(Front).Zone) != Data.Buildings.Types[Type].Zone)
	{
		return FCommandResult::Fail(LOCTEXT("ZonaDoTipo", "aponte para uma célula livre da zona do tipo"));
	}
	FText Reason;
	const TArray<int32> Footprint = FBuildingSet::FindFootprint(Sim.GetZones(), Front, Data.Buildings.Types[Type].WidthCells, Data.Buildings.Types[Type].DepthCells, Reason);
	return Footprint.Num() == 0 ? FCommandResult::Fail(Reason) : FCommandResult::Ok();
}

void FCmdPlaceZoneBuilding::Apply(FCitySimulation& Sim) const
{
	Sim.GetBuildingsMutable().PlaceType(Sim.GetZonesMutable(), Sim.GetData(), FrontCell(Sim), Type);
}

FCommandResult FCmdForceUnlock::Validate(const FCitySimulation& Sim) const
{
	return FUnlocks::IsValidKey(Key, Sim.GetData()) ? FCommandResult::Ok()
		: FCommandResult::Fail(LOCTEXT("ChaveErrada", "use tipo:id, como zona:escritorio, estrada:avenida, predio:aeroporto ou politica:propaganda"));
}

void FCmdForceUnlock::Apply(FCitySimulation& Sim) const
{
	Sim.GetUnlocksMutable().Force(Key, Sim.GetData());
}

#undef LOCTEXT_NAMESPACE
