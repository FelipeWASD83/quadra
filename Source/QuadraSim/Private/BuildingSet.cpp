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
	TFunctionRef<bool(const FZoneCell& Front)> CanGrowAt, const FGrowRules* Rules)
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
	// A zona de densidade (ciclo 11) usa os prédios da origem, dentro da faixa de nível dela.
	const int32 TypesZone = Data.Buildings.TypesZone(Zone);
	const int32 MinLevel = Data.Buildings.MinLevelOf(Zone);
	if (Fronts.Num() == 0 || !Data.Buildings.Types.ContainsByPredicate([TypesZone](const FBuildingType& T) { return T.Zone == TypesZone; }))
	{
		return 0;
	}
	const EZoneRole Role = Data.Zones.Types[Zone].Role;
	const bool bIndustry = Role == EZoneRole::Industry;
	const bool bHousing = Role == EZoneRole::Housing;

	// Os tipos que podem nascer: zona, nível, classe (INDEX_NONE = qualquer), recurso e valor do lugar.
	auto Candidates = [&](int32 Level, int32 Class, int32 Resource, double Value)
	{
		TArray<int32> Out;
		for (int32 i = 0; i < Data.Buildings.Types.Num(); ++i)
		{
			const FBuildingType& T = Data.Buildings.Types[i];
			if (T.Zone == TypesZone && T.Level == Level && T.Resource == Resource && (Class == INDEX_NONE || T.Class == Class) && T.ValueMinimum <= Value)
			{
				Out.Add(i);
			}
		}
		return Out;
	};

	if (Rules && Rules->FrontWeight)
	{
		// Sorteio com peso (chave U^(1/peso), maior primeiro): o lote atraente sai antes, mas qualquer um pode sair.
		TArray<TPair<double, int32>> Keyed;
		Keyed.Reserve(Fronts.Num());
		for (const int32 Front : Fronts)
		{
			const double Weight = FMath::Max(1e-6, Rules->FrontWeight(Zones.GetCell(Front)));
			Keyed.Add({ FMath::Pow(FMath::Max(Random.GetFraction(), 1e-12), 1.0 / Weight), Front });
		}
		Keyed.StableSort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key > B.Key; });
		for (int32 i = 0; i < Keyed.Num(); ++i)
		{
			Fronts[i] = Keyed[i].Value;
		}
	}
	else
	{
		Shuffle(Fronts, Random);
	}
	int32 Placed = 0;
	for (const int32 Front : Fronts)
	{
		if (Placed >= Count)
		{
			break;
		}
		const FZoneCell& Cell = Zones.GetCell(Front);
		if (Cell.Building != INDEX_NONE)
		{
			continue;
		}
		// Indústria onde o chão tem recurso vira a extrativa dele; sem recurso, a comum.
		int32 Resource = bIndustry && Trade ? Trade->BestResourceAt(Cell.Center, Data) : INDEX_NONE;
		if (Resource != INDEX_NONE && !Data.Buildings.HasExtractor(Resource))
		{
			Resource = INDEX_NONE;
		}
		const int32 Class = bHousing && Rules && Rules->PickClass ? Rules->PickClass(Zone, Cell) : INDEX_NONE;
		const int32 Level = FMath::Max(MinLevel, Rules && Rules->BirthLevel ? Rules->BirthLevel(Zone, Class) : 1);
		const double Value = Rules && Rules->ValueAt ? Rules->ValueAt(Cell.Center) : 0.0;
		TArray<int32> Types = Candidates(Level, Class, Resource, Value);
		if (Types.Num() == 0)
		{
			Types = Candidates(MinLevel, Class, Resource, Value);
		}
		// Lugar sem valor para nenhum tipo da classe: a classe sorteada fica (o condomínio veta a baixa), só o valor mínimo cai.
		if (Types.Num() == 0 && Class != INDEX_NONE)
		{
			Types = Candidates(MinLevel, Class, Resource, TNumericLimits<double>::Max());
		}
		if (Types.Num() == 0)
		{
			Types = Candidates(MinLevel, INDEX_NONE, Resource, TNumericLimits<double>::Max());
		}
		Shuffle(Types, Random);
		auto Fits = [&](int32 Type) { return !Rules || !Rules->HasRoom || Rules->HasRoom(Cell, Type); };
		auto Commit = [&](int32 Type)
		{
			if (Rules && Rules->OnPlaced)
			{
				Rules->OnPlaced(Cell, Type);
			}
			return 1;
		};
		if (Rules && Rules->TypeWeight)
		{
			// Sorteio pelo peso de cada tipo no lugar; o que não cabe sai do sorteio e a vez passa ao próximo.
			TArray<double> Weights;
			for (const int32 Type : Types)
			{
				Weights.Add(FMath::Max(0.0, Rules->TypeWeight(Type, Cell)));
			}
			while (Types.Num() > 0)
			{
				double Total = 0.0;
				for (const double W : Weights)
				{
					Total += W;
				}
				if (Total <= 0.0)
				{
					break;
				}
				double Roll = Random.GetFraction() * Total;
				int32 Pick = 0;
				while (Pick < Types.Num() - 1 && Roll >= Weights[Pick])
				{
					Roll -= Weights[Pick];
					++Pick;
				}
				if (Fits(Types[Pick]) && TryPlace(Zones, Data, Front, Types[Pick]))
				{
					Placed += Commit(Types[Pick]);
					break;
				}
				Types.RemoveAt(Pick);
				Weights.RemoveAt(Pick);
			}
			continue;
		}
		for (const int32 Type : Types)
		{
			if (Fits(Type) && TryPlace(Zones, Data, Front, Type))
			{
				Placed += Commit(Type);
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
	Building.Class = Type.Class;
	Insert(MoveTemp(Building), Zones);
	return true;
}

int32 FBuildingSet::Rebuild(int32 Index, int32 NewType, FZoneGrid& Zones, const FCityData& Data, int32& OutDisplaced)
{
	OutDisplaced = 0;
	if (!IsAlive(Index) || !Data.Buildings.Types.IsValidIndex(NewType) || Buildings[Index].IsPublic())
	{
		return INDEX_NONE;
	}
	const FBuilding& Old = Buildings[Index];
	const FBuildingType& Type = Data.Buildings.Types[NewType];
	// A frente do prédio atual: coluna mais à esquerda e largura em células, na faixa dele.
	int32 FirstColumn = TNumericLimits<int32>::Max(), LastColumn = TNumericLimits<int32>::Lowest();
	FRoadEdgeId Edge;
	int8 Side = 0;
	for (const int32 Cell : Old.Cells)
	{
		if (!Zones.IsAlive(Cell))
		{
			return INDEX_NONE;
		}
		const FZoneCell& C = Zones.GetCell(Cell);
		FirstColumn = FMath::Min(FirstColumn, C.Column);
		LastColumn = FMath::Max(LastColumn, C.Column);
		Edge = C.Edge;
		Side = C.Side;
	}
	const int32 OldWidth = LastColumn - FirstColumn + 1;
	// Lote novo que contém o velho (maior) ou cabe dentro dele (menor); tenta primeiro o mais centrado.
	const int32 Lo = FMath::Min(FirstColumn, FirstColumn + OldWidth - Type.WidthCells);
	const int32 Hi = FMath::Max(FirstColumn, FirstColumn + OldWidth - Type.WidthCells);
	TArray<int32> Starts;
	for (int32 Start = Lo; Start <= Hi; ++Start)
	{
		Starts.Add(Start);
	}
	const double Middle = FirstColumn + (OldWidth - Type.WidthCells) * 0.5;
	Starts.Sort([Middle](int32 A, int32 B) { return FMath::Abs(A - Middle) < FMath::Abs(B - Middle); });
	for (const int32 Start : Starts)
	{
		TArray<int32> Footprint;
		bool bFits = true;
		for (int32 Column = 0; Column < Type.WidthCells && bFits; ++Column)
		{
			for (int32 Row = 0; Row < Type.DepthCells && bFits; ++Row)
			{
				const int32 Found = Zones.FindCell(Edge, Side, Start + Column, Row);
				const bool bFree = Found != INDEX_NONE && Zones.GetCell(Found).Zone == Old.Zone
					&& (Zones.GetCell(Found).Building == INDEX_NONE || Zones.GetCell(Found).Building == Index);
				bFits = bFree;
				Footprint.Add(Found);
			}
		}
		if (!bFits)
		{
			continue;
		}
		const int32 Zone = Old.Zone;
		OutDisplaced = Old.Occupants;
		Remove(Index, Zones);
		FBuilding Building = Shape(Zones, Footprint, Type.WidthCells, Type.DepthCells, Type.HeightM);
		Building.Type = NewType;
		Building.Zone = Zone;
		Building.Class = Type.Class;
		Building.bPower = true;
		Building.bWater = true;
		return Insert(MoveTemp(Building), Zones);
	}
	return INDEX_NONE;
}

void FBuildingSet::FillMissingClasses(const FCityData& Data)
{
	for (FBuilding& Building : Buildings)
	{
		if (Building.bAlive && Building.Class < 0)
		{
			Building.Class = !Building.IsPublic() && Data.Buildings.Types.IsValidIndex(Building.Type) ? Data.Buildings.Types[Building.Type].Class : 1;
		}
	}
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

void FBuildingSet::RemapPublicTypes(const TArray<int32>& Map)
{
	for (FBuilding& Building : Buildings)
	{
		if (Building.PublicType != INDEX_NONE)
		{
			Building.PublicType = Map.IsValidIndex(Building.PublicType) ? Map[Building.PublicType] : INDEX_NONE - 1;
		}
	}
}

void FBuildingSet::SetFireDays(int32 Index, int32 Days)
{
	if (!IsAlive(Index) || Buildings[Index].FireDays == Days)
	{
		return;
	}
	const bool bVisible = (Buildings[Index].FireDays > 0) != (Days > 0);
	Buildings[Index].FireDays = Days;
	if (bVisible)
	{
		Changes.Mark(BoundsOf(Buildings[Index]));
	}
}

void FBuildingSet::SetServiceState(int32 Index, bool bPower, bool bWater, uint16 Coverage, double UsedCapacity)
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
	Building.Class = Type.Class;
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

void FBuildingSet::ShiftFrontedBy(const FZoneGrid& Zones, FRoadEdgeId Edge, double DeltaM)
{
	for (int32 Index = 0; Index < Buildings.Num(); ++Index)
	{
		FBuilding& Building = Buildings[Index];
		if (!Building.bAlive)
		{
			continue;
		}
		const int32* Front = Building.Cells.FindByPredicate([&Zones, Edge](int32 Cell)
		{
			return Zones.IsAlive(Cell) && Zones.GetCell(Cell).Edge == Edge && Zones.GetCell(Cell).Depth == 0;
		});
		if (!Front)
		{
			continue;
		}
		const FVector2D Step = Zones.GetCell(*Front).Right * DeltaM;
		Changes.Mark(BoundsOf(Building));
		Building.Center += Step;
		for (FVector2D& Center : Building.CellCenters)
		{
			Center += Step;
		}
		Changes.Mark(BoundsOf(Building));
	}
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
		uint16 Coverage = Building.Coverage;
		bool bSewage = Building.bSewage;
		double Stored = Building.Stored;
		int32 DaysUnserved = Building.DaysUnserved;
		bool bAbandoned = Building.bAbandoned;
		int32 DaysAbandoned = Building.DaysAbandoned;
		int32 DaysUp = Building.DaysToLevelUp;
		int32 DaysDown = Building.DaysToLevelDown;
		Ar << I << Type << Occupants << Cells << PublicType << bPower << bWater << Coverage << bSewage << Stored << DaysUnserved << bAbandoned << DaysAbandoned << DaysUp << DaysDown;
	});
}

namespace
{
	/** Versão da seção que está sendo lida ou gravada (o FBuilding não sabe dela sozinho). */
	int32 GBuildingVersion = 6;
}

static FArchive& operator<<(FArchive& Ar, FBuilding& B)
{
	Ar << B.Type << B.Zone << B.Cells << B.CellCenters << B.Center << B.Forward << B.Right << B.WidthM << B.DepthM << B.HeightM << B.Occupants << B.bAlive;
	Ar << B.PublicType << B.bPower << B.bWater;
	if (GBuildingVersion >= 4)
	{
		Ar << B.Coverage << B.bSewage << B.Stored;
	}
	else
	{
		// Até o M14 a cobertura tinha 8 bits; esgoto e lixo guardado começam zerados.
		uint8 Narrow = static_cast<uint8>(B.Coverage);
		Ar << Narrow;
		B.Coverage = Narrow;
		B.bSewage = false;
		B.Stored = 0.0;
	}
	Ar << B.UsedCapacity << B.DaysUnserved << B.bAbandoned << B.DaysAbandoned;
	Ar << B.LandValue << B.DaysToLevelUp << B.DaysToLevelDown;
	if (GBuildingVersion >= 2)
	{
		Ar << B.DaysDepleted;
	}
	if (GBuildingVersion >= 3)
	{
		Ar << B.Class;
	}
	else if (Ar.IsLoading())
	{
		B.Class = -1;
	}
	if (GBuildingVersion >= 5)
	{
		Ar << B.FireDays;
	}
	else if (Ar.IsLoading())
	{
		B.FireDays = 0;
	}
	if (GBuildingVersion >= 6)
	{
		Ar << B.TrashDays;
	}
	else if (Ar.IsLoading())
	{
		B.TrashDays = 0;
	}
	return Ar;
}

void FBuildingSet::SerializeSave(FArchive& Ar, int32 Version)
{
	GBuildingVersion = Version;
	Ar << Buildings << FreeSlots << AliveCount << ZoneCounts;
	GBuildingVersion = 6;
	if (Ar.IsLoading())
	{
		Changes.Reset();
	}
}

#undef LOCTEXT_NAMESPACE
