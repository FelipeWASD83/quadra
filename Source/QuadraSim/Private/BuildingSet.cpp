#include "BuildingSet.h"
#include "CityData.h"
#include "QuadraSimLog.h"
#include "Math/RandomStream.h"
#include "Serialization/Archive.h"

namespace
{
	template <typename T>
	void Shuffle(TArray<T>& Items, FRandomStream& Random)
	{
		for (int32 i = Items.Num() - 1; i > 0; --i)
		{
			Items.Swap(i, Random.RandRange(0, i));
		}
	}
}

void FBuildingSet::Reset()
{
	Buildings.Reset();
	FreeSlots.Reset();
	AliveCount = 0;
	ZoneCounts.Reset();
	Changes.Reset();
}

FBox2D FBuildingSet::BoundsOf(const FBuilding& Building) const
{
	const double Reach = FMath::Max(Building.WidthM, Building.DepthM);
	return FBox2D(Building.Center, Building.Center).ExpandBy(Reach);
}

int32 FBuildingSet::Grow(FZoneGrid& Zones, const FCityData& Data, FRandomStream& Random, int32 Zone, int32 Count)
{
	if (Count <= 0 || !Data.Zones.Types.IsValidIndex(Zone))
	{
		return 0;
	}
	// Candidatas: células da zona, livres e encostadas na estrada (a frente do prédio).
	TArray<int32> Fronts;
	Zones.ForEachCell([&Fronts, Zone](int32 Index, const FZoneCell& Cell)
	{
		if (Cell.Zone == Zone && Cell.Building == INDEX_NONE && Cell.Depth == 0)
		{
			Fronts.Add(Index);
		}
	});
	TArray<int32> Types;
	for (int32 i = 0; i < Data.Buildings.Types.Num(); ++i)
	{
		if (Data.Buildings.Types[i].Zone == Zone && Data.Buildings.Types[i].Level == 1)
		{
			Types.Add(i);
		}
	}
	if (Fronts.Num() == 0 || Types.Num() == 0)
	{
		return 0;
	}

	Shuffle(Fronts, Random);
	int32 Placed = 0;
	for (const int32 Front : Fronts)
	{
		if (Placed >= Count)
		{
			break;
		}
		if (Zones.GetCell(Front).Building != INDEX_NONE)
		{
			continue;
		}
		Shuffle(Types, Random);
		for (const int32 Type : Types)
		{
			if (TryPlace(Zones, Data, Front, Type))
			{
				++Placed;
				break;
			}
		}
	}
	return Placed;
}

bool FBuildingSet::TryPlace(FZoneGrid& Zones, const FCityData& Data, int32 FrontCell, int32 TypeIndex)
{
	const FBuildingType& Type = Data.Buildings.Types[TypeIndex];
	const FZoneCell& Front = Zones.GetCell(FrontCell);
	TArray<int32> Footprint;
	for (int32 Column = 0; Column < Type.WidthCells; ++Column)
	{
		for (int32 Depth = 0; Depth < Type.DepthCells; ++Depth)
		{
			const int32 Cell = Zones.FindCell(Front.Edge, Front.Side, Front.Column + Column, Depth);
			if (Cell == INDEX_NONE || Zones.GetCell(Cell).Zone != Front.Zone || Zones.GetCell(Cell).Building != INDEX_NONE)
			{
				return false;
			}
			Footprint.Add(Cell);
		}
	}

	FBuilding Building;
	Building.Type = TypeIndex;
	Building.Zone = Front.Zone;
	Building.Cells = Footprint;
	FVector2D Sum = FVector2D::ZeroVector;
	for (const int32 Cell : Footprint)
	{
		Building.CellCenters.Add(Zones.GetCell(Cell).Center);
		Sum += Zones.GetCell(Cell).Center;
	}
	Building.Center = Sum / Footprint.Num();
	Building.Forward = Front.Forward;
	Building.Right = Front.Right;
	Building.WidthM = Type.WidthCells * Zones.GetCellSize();
	Building.DepthM = Type.DepthCells * Zones.GetCellSize();
	Building.HeightM = Type.HeightM;
	Building.bAlive = true;

	const int32 Index = FreeSlots.Num() > 0 ? FreeSlots.Pop(EAllowShrinking::No) : Buildings.AddDefaulted();
	Buildings[Index] = MoveTemp(Building);
	++AliveCount;
	++ZoneCounts.FindOrAdd(Buildings[Index].Zone);
	for (const int32 Cell : Footprint)
	{
		Zones.SetBuilding(Cell, Index);
	}
	Changes.Mark(BoundsOf(Buildings[Index]));
	return true;
}

void FBuildingSet::Remove(int32 Index, FZoneGrid& Zones)
{
	if (!IsAlive(Index))
	{
		return;
	}
	FBuilding& Building = Buildings[Index];
	for (const int32 Cell : Building.Cells)
	{
		if (Zones.IsAlive(Cell) && Zones.GetCell(Cell).Building == Index)
		{
			Zones.SetBuilding(Cell, INDEX_NONE);
		}
	}
	Changes.Mark(BoundsOf(Building));
	--ZoneCounts.FindOrAdd(Building.Zone);
	Building.bAlive = false;
	Building.Cells.Reset();
	Building.CellCenters.Reset();
	FreeSlots.Add(Index);
	--AliveCount;
}

void FBuildingSet::Relink(FZoneGrid& Zones, const TArray<FRemovedZoneCell>& Removed)
{
	TSet<int32> Touched;
	for (const FRemovedZoneCell& Cell : Removed)
	{
		if (Cell.Building != INDEX_NONE)
		{
			Touched.Add(Cell.Building);
		}
	}
	TArray<int32> Ordered = Touched.Array();
	Ordered.Sort();
	const double Tolerance = Zones.GetCellSize() * 0.3;
	for (const int32 Index : Ordered)
	{
		if (!IsAlive(Index))
		{
			continue;
		}
		FBuilding& Building = Buildings[Index];
		TArray<int32> NewCells;
		bool bComplete = true;
		bool bHasFront = false;
		for (const FVector2D& Center : Building.CellCenters)
		{
			const int32 Cell = Zones.FindCellAt(Center, Tolerance);
			if (Cell == INDEX_NONE || Zones.GetCell(Cell).Zone != Building.Zone
				|| (Zones.GetCell(Cell).Building != INDEX_NONE && Zones.GetCell(Cell).Building != Index))
			{
				bComplete = false;
				break;
			}
			bHasFront |= Zones.GetCell(Cell).Depth == 0;
			NewCells.Add(Cell);
		}
		if (!bComplete || !bHasFront)
		{
			UE_LOG(LogZoning, Log, TEXT("Prédio %d em (%.0f, %.0f) perdeu o lugar ou o acesso e foi removido"), Index, Building.Center.X, Building.Center.Y);
			Building.Cells.Reset();
			Remove(Index, Zones);
			continue;
		}
		Building.Cells = NewCells;
		for (const int32 Cell : NewCells)
		{
			Zones.SetBuilding(Cell, Index);
		}
	}
}

TArray<FString> FBuildingSet::Validate(const FZoneGrid& Zones) const
{
	TArray<FString> Problems;
	ForEach([&](int32 Index, const FBuilding& Building)
	{
		bool bHasFront = false;
		for (const int32 Cell : Building.Cells)
		{
			if (!Zones.IsAlive(Cell))
			{
				Problems.Add(FString::Printf(TEXT("prédio %d em célula morta"), Index));
				return;
			}
			const FZoneCell& C = Zones.GetCell(Cell);
			if (C.Building != Index)
			{
				Problems.Add(FString::Printf(TEXT("prédio %d: a célula %d não aponta de volta"), Index, Cell));
			}
			if (C.Zone != Building.Zone)
			{
				Problems.Add(FString::Printf(TEXT("prédio %d em célula de outra zona"), Index));
			}
			bHasFront |= C.Depth == 0;
		}
		if (!bHasFront)
		{
			Problems.Add(FString::Printf(TEXT("prédio %d sem frente para a estrada"), Index));
		}
	});
	Zones.ForEachCell([&](int32 Index, const FZoneCell& Cell)
	{
		if (Cell.Building != INDEX_NONE && (!IsAlive(Cell.Building) || !Buildings[Cell.Building].Cells.Contains(Index)))
		{
			Problems.Add(FString::Printf(TEXT("célula %d aponta para o prédio %d, que não a usa"), Index, Cell.Building));
		}
	});
	return Problems;
}

void FBuildingSet::WriteState(FArchive& Ar) const
{
	int32 Count = AliveCount;
	Ar << Count;
	ForEach([&Ar](int32 Index, const FBuilding& Building)
	{
		int32 I = Index;
		int32 Type = Building.Type;
		int32 Occupants = Building.Occupants;
		TArray<int32> Cells = Building.Cells;
		Ar << I << Type << Occupants << Cells;
	});
}
