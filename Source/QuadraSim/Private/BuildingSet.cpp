#include "BuildingSet.h"
#include "Trade.h"
#include "CityData.h"
#include "QuadraSimLog.h"
#include "Math/RandomStream.h"
#include "Serialization/Archive.h"

#define LOCTEXT_NAMESPACE "Quadra.Servicos"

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

int32 FBuildingSet::Grow(FZoneGrid& Zones, const FCityData& Data, FRandomStream& Random, int32 Zone, int32 Count,
	TFunctionRef<bool(const FZoneCell& Front)> CanGrowAt)
{
	if (Count <= 0 || !Data.Zones.Types.IsValidIndex(Zone))
	{
		return 0;
	}
	// Candidatas: células da zona, livres e encostadas na estrada (a frente do prédio).
	TArray<int32> Fronts;
	Zones.ForEachCell([&Fronts, Zone, &CanGrowAt](int32 Index, const FZoneCell& Cell)
	{
		if (Cell.Zone == Zone && Cell.Building == INDEX_NONE && Cell.Depth == 0 && CanGrowAt(Cell))
		{
			Fronts.Add(Index);
		}
	});
	// Tipos de nível 1 por recurso: [0] a indústria comum (e as outras zonas), [1 + k] a extrativa do recurso k.
	TArray<int32> Types[ResourceCount + 1];
	int32 TypeCount = 0;
	for (int32 i = 0; i < Data.Buildings.Types.Num(); ++i)
	{
		const FBuildingType& Type = Data.Buildings.Types[i];
		if (Type.Zone == Zone && Type.Level == 1)
		{
			Types[Type.Resource + 1].Add(i);
			++TypeCount;
		}
	}
	if (Fronts.Num() == 0 || TypeCount == 0)
	{
		return 0;
	}
	const bool bIndustry = Data.Zones.Types[Zone].Role == EZoneRole::Industry;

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
		// Indústria onde o chão tem recurso vira a extrativa dele; sem recurso, a comum.
		const int32 Resource = bIndustry && Trade ? Trade->BestResourceAt(Zones.GetCell(Front).Center, Data) : INDEX_NONE;
		TArray<int32>& Candidates = Types[Resource + 1].Num() > 0 ? Types[Resource + 1] : Types[0];
		Shuffle(Candidates, Random);
		for (const int32 Type : Candidates)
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

TArray<int32> FBuildingSet::FindFootprint(const FZoneGrid& Zones, int32 Cell, int32 Width, int32 Depth, FText& OutReason)
{
	TArray<int32> Footprint;
	if (!Zones.IsAlive(Cell))
	{
		OutReason = LOCTEXT("AponteCelulas", "aponte para as células ao lado de uma estrada");
		return Footprint;
	}
	const FZoneCell& Pointed = Zones.GetCell(Cell);
	for (int32 Column = 0; Column < Width; ++Column)
	{
		for (int32 Row = 0; Row < Depth; ++Row)
		{
			const int32 Found = Zones.FindCell(Pointed.Edge, Pointed.Side, Pointed.Column + Column, Row);
			if (Found == INDEX_NONE)
			{
				OutReason = LOCTEXT("NaoCabe", "não cabe aqui");
				return TArray<int32>();
			}
			if (Zones.GetCell(Found).Building != INDEX_NONE)
			{
				OutReason = LOCTEXT("JaTemPredio", "já tem prédio aqui");
				return TArray<int32>();
			}
			Footprint.Add(Found);
		}
	}
	return Footprint;
}

int32 FBuildingSet::Insert(FBuilding&& Building, FZoneGrid& Zones)
{
	const int32 Index = FreeSlots.Num() > 0 ? FreeSlots.Pop(EAllowShrinking::No) : Buildings.AddDefaulted();
	Buildings[Index] = MoveTemp(Building);
	Buildings[Index].bAlive = true;
	++AliveCount;
	++ZoneCounts.FindOrAdd(Buildings[Index].Zone);
	for (const int32 Cell : Buildings[Index].Cells)
	{
		Zones.SetBuilding(Cell, Index);
	}
	Changes.Mark(BoundsOf(Buildings[Index]));
	return Index;
}

namespace
{
	/** Geometria comum de prédio de zona e prédio público: centro, frente e tamanho a partir das células. */
	FBuilding Shape(const FZoneGrid& Zones, const TArray<int32>& Footprint, int32 Width, int32 Depth, double HeightM)
	{
		const FZoneCell& Front = Zones.GetCell(Footprint[0]);
		FBuilding Building;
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
		Building.WidthM = Width * Zones.GetCellSize();
		Building.DepthM = Depth * Zones.GetCellSize();
		Building.HeightM = HeightM;
		return Building;
	}
}

bool FBuildingSet::TryPlace(FZoneGrid& Zones, const FCityData& Data, int32 FrontCell, int32 TypeIndex)
{
	const FBuildingType& Type = Data.Buildings.Types[TypeIndex];
	const int32 Zone = Zones.GetCell(FrontCell).Zone;
	FText Reason;
	const TArray<int32> Footprint = FindFootprint(Zones, FrontCell, Type.WidthCells, Type.DepthCells, Reason);
	if (Footprint.Num() == 0 || Footprint.ContainsByPredicate([&Zones, Zone](int32 Cell) { return Zones.GetCell(Cell).Zone != Zone; }))
	{
		return false;
	}
	FBuilding Building = Shape(Zones, Footprint, Type.WidthCells, Type.DepthCells, Type.HeightM);
	Building.Type = TypeIndex;
	Building.Zone = Zone;
	Insert(MoveTemp(Building), Zones);
	return true;
}

int32 FBuildingSet::AddPublic(FZoneGrid& Zones, const FCityData& Data, int32 PublicType, const TArray<int32>& Footprint)
{
	const FPublicBuildingType& Type = Data.Services.Types[PublicType];
	for (const int32 Cell : Footprint)
	{
		Zones.SetZone(Cell, INDEX_NONE);
	}
	FBuilding Building = Shape(Zones, Footprint, Type.WidthCells, Type.DepthCells, Type.HeightM);
	Building.PublicType = PublicType;
	Building.Zone = INDEX_NONE;
	// Prédio público não depende de energia nem água para funcionar.
	Building.bPower = true;
	Building.bWater = true;
	return Insert(MoveTemp(Building), Zones);
}

void FBuildingSet::SetServiceState(int32 Index, bool bPower, bool bWater, uint8 Coverage, double UsedCapacity)
{
	if (!IsAlive(Index))
	{
		return;
	}
	FBuilding& Building = Buildings[Index];
	const bool bVisible = Building.bPower != bPower || Building.bWater != bWater;
	Building.bPower = bPower;
	Building.bWater = bWater;
	Building.Coverage = Coverage;
	Building.UsedCapacity = UsedCapacity;
	if (bVisible)
	{
		Changes.Mark(BoundsOf(Building));
	}
}

bool FBuildingSet::CountUnservedDay(int32 Index, bool bUnserved, int32 DaysToAbandon)
{
	if (!IsAlive(Index) || Buildings[Index].bAbandoned || Buildings[Index].IsPublic())
	{
		return false;
	}
	FBuilding& Building = Buildings[Index];
	Building.DaysUnserved = bUnserved ? Building.DaysUnserved + 1 : 0;
	if (Building.DaysUnserved < DaysToAbandon)
	{
		return false;
	}
	Building.bAbandoned = true;
	Building.Occupants = 0;
	Changes.Mark(BoundsOf(Building));
	return true;
}

bool FBuildingSet::CountDepletedDay(int32 Index, bool bDepleted, int32 DaysToAbandon)
{
	if (!IsAlive(Index) || Buildings[Index].bAbandoned || Buildings[Index].IsPublic())
	{
		return false;
	}
	FBuilding& Building = Buildings[Index];
	Building.DaysDepleted = bDepleted ? Building.DaysDepleted + 1 : 0;
	if (Building.DaysDepleted < DaysToAbandon)
	{
		return false;
	}
	Building.bAbandoned = true;
	Building.Occupants = 0;
	Changes.Mark(BoundsOf(Building));
	return true;
}

bool FBuildingSet::CountAbandonedDay(int32 Index, int32 DaysToVanish)
{
	if (!IsAlive(Index) || !Buildings[Index].bAbandoned)
	{
		return false;
	}
	return ++Buildings[Index].DaysAbandoned >= DaysToVanish;
}

void FBuildingSet::SetLandState(int32 Index, double Value, int32 DaysUp, int32 DaysDown)
{
	if (IsAlive(Index))
	{
		Buildings[Index].LandValue = Value;
		Buildings[Index].DaysToLevelUp = DaysUp;
		Buildings[Index].DaysToLevelDown = DaysDown;
	}
}

void FBuildingSet::ChangeType(int32 Index, int32 NewType, const FCityData& Data)
{
	if (!IsAlive(Index) || !Data.Buildings.Types.IsValidIndex(NewType))
	{
		return;
	}
	FBuilding& Building = Buildings[Index];
	const FBuildingType& Type = Data.Buildings.Types[NewType];
	Building.Type = NewType;
	Building.HeightM = Type.HeightM;
	// Quem não cabe mais no prédio menor se muda; a cidade não ganha morador do nada.
	Building.Occupants = FMath::Min(Building.Occupants, FMath::FloorToInt32(Type.Households * Data.Economy.PeoplePerHousehold));
	Changes.Mark(BoundsOf(Building));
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
		int32 PublicType = Building.PublicType;
		bool bPower = Building.bPower;
		bool bWater = Building.bWater;
		uint8 Coverage = Building.Coverage;
		int32 DaysUnserved = Building.DaysUnserved;
		bool bAbandoned = Building.bAbandoned;
		int32 DaysAbandoned = Building.DaysAbandoned;
		int32 DaysUp = Building.DaysToLevelUp;
		int32 DaysDown = Building.DaysToLevelDown;
		Ar << I << Type << Occupants << Cells << PublicType << bPower << bWater << Coverage << DaysUnserved << bAbandoned << DaysAbandoned << DaysUp << DaysDown;
	});
}

namespace
{
	/** Versão da seção que está sendo lida ou gravada (o FBuilding não sabe dela sozinho). */
	int32 GBuildingVersion = 2;
}

static FArchive& operator<<(FArchive& Ar, FBuilding& B)
{
	Ar << B.Type << B.Zone << B.Cells << B.CellCenters << B.Center << B.Forward << B.Right << B.WidthM << B.DepthM << B.HeightM << B.Occupants << B.bAlive;
	Ar << B.PublicType << B.bPower << B.bWater << B.Coverage << B.UsedCapacity << B.DaysUnserved << B.bAbandoned << B.DaysAbandoned;
	Ar << B.LandValue << B.DaysToLevelUp << B.DaysToLevelDown;
	if (GBuildingVersion >= 2)
	{
		Ar << B.DaysDepleted;
	}
	return Ar;
}

void FBuildingSet::SerializeSave(FArchive& Ar, int32 Version)
{
	GBuildingVersion = Version;
	Ar << Buildings << FreeSlots << AliveCount << ZoneCounts;
	GBuildingVersion = 2;
	if (Ar.IsLoading())
	{
		Changes.Reset();
	}
}

#undef LOCTEXT_NAMESPACE
