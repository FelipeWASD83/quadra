#include "ZoneGrid.h"
#include "Terrain.h"
#include "LandPlots.h"
#include "CityData.h"
#include "RoadGeometry.h"
#include "RoadJunction.h"
#include "QuadraSimLog.h"
#include "Serialization/Archive.h"

namespace
{
	/** A célula é conferida um pouquinho menor, para vizinhas encostadas não contarem como sobrepostas. */
	constexpr double CheckShrink = 0.49;
	/** A zona passa para a célula nova cujo centro cai a menos disso (em células) do centro da velha. */
	constexpr double TransferTolerance = 0.3;

	struct FSquare
	{
		FVector2D Center;
		FVector2D AxisA;
		FVector2D AxisB;
		double Half;
	};

	void Corners(const FSquare& S, FVector2D Out[4])
	{
		Out[0] = S.Center + S.AxisA * S.Half + S.AxisB * S.Half;
		Out[1] = S.Center - S.AxisA * S.Half + S.AxisB * S.Half;
		Out[2] = S.Center - S.AxisA * S.Half - S.AxisB * S.Half;
		Out[3] = S.Center + S.AxisA * S.Half - S.AxisB * S.Half;
	}

	bool SquaresOverlap(const FSquare& L, const FSquare& R)
	{
		// Separação por eixos: se em algum eixo das duas as projeções não se tocam, não há sobreposição.
		FVector2D CL[4], CR[4];
		Corners(L, CL);
		Corners(R, CR);
		for (const FVector2D& Axis : { L.AxisA, L.AxisB, R.AxisA, R.AxisB })
		{
			double MinL = TNumericLimits<double>::Max(), MaxL = -MinL, MinR = MinL, MaxR = -MinL;
			for (int32 i = 0; i < 4; ++i)
			{
				const double PL = FVector2D::DotProduct(CL[i], Axis);
				const double PR = FVector2D::DotProduct(CR[i], Axis);
				MinL = FMath::Min(MinL, PL);
				MaxL = FMath::Max(MaxL, PL);
				MinR = FMath::Min(MinR, PR);
				MaxR = FMath::Max(MaxR, PR);
			}
			if (MaxL <= MinR || MaxR <= MinL)
			{
				return false;
			}
		}
		return true;
	}

	bool InsideSquare(const FSquare& S, const FVector2D& P)
	{
		const FVector2D D = P - S.Center;
		return FMath::Abs(FVector2D::DotProduct(D, S.AxisA)) <= S.Half && FMath::Abs(FVector2D::DotProduct(D, S.AxisB)) <= S.Half;
	}

	/** Menor distância entre uma polilinha e o quadrado (0 se encostam ou se cruzam). */
	double PolylineSquareDistance(const TArray<FVector2D>& Points, const FSquare& S)
	{
		FVector2D C[4];
		Corners(S, C);
		double Best = TNumericLimits<double>::Max();
		for (int32 i = 1; i < Points.Num(); ++i)
		{
			if (InsideSquare(S, Points[i - 1]) || InsideSquare(S, Points[i]))
			{
				return 0.0;
			}
			for (int32 k = 0; k < 4; ++k)
			{
				Best = FMath::Min(Best, RoadGeometry::SegmentDistance(Points[i - 1], Points[i], C[k], C[(k + 1) % 4]));
			}
		}
		return Best;
	}

	double PointSquareDistance(const FVector2D& P, const FSquare& S)
	{
		const FVector2D D = P - S.Center;
		const double A = FMath::Max(0.0, FMath::Abs(FVector2D::DotProduct(D, S.AxisA)) - S.Half);
		const double B = FMath::Max(0.0, FMath::Abs(FVector2D::DotProduct(D, S.AxisB)) - S.Half);
		return FMath::Sqrt(A * A + B * B);
	}

	FSquare SquareOf(const FZoneCell& Cell, double CellSizeM)
	{
		return { Cell.Center, Cell.Forward, Cell.Right, CellSizeM * CheckShrink };
	}

	double HalfWidthOf(const FCityData& Data, int32 Type)
	{
		return Data.Roads.Types.IsValidIndex(Type) ? Data.Roads.Types[Type].WidthM * 0.5 : 4.0;
	}
}

void FZoneGrid::Reset(double InCellSizeM)
{
	CellSizeM = InCellSizeM;
	Cells.Reset();
	FreeCells.Reset();
	AliveCells = 0;
	Buckets.Reset();
	ByKey.Reset();
	ByEdge.Reset();
	ZoneCounts.Reset();
	RoadVersionSeen = -1;
	Changes.Reset();
}

FIntPoint FZoneGrid::BucketOf(const FVector2D& Point) const
{
	const double Size = CellSizeM * 2.0;
	return FIntPoint(FMath::FloorToInt32(Point.X / Size), FMath::FloorToInt32(Point.Y / Size));
}

FBox2D FZoneGrid::CellBounds(const FZoneCell& Cell) const
{
	return FBox2D(Cell.Center, Cell.Center).ExpandBy(CellSizeM * 0.75);
}

int32 FZoneGrid::AddCell(const FZoneCell& Cell)
{
	const int32 Index = FreeCells.Num() > 0 ? FreeCells.Pop(EAllowShrinking::No) : Cells.AddDefaulted();
	Cells[Index] = Cell;
	Cells[Index].bAlive = true;
	++AliveCells;
	Buckets.FindOrAdd(BucketOf(Cell.Center)).Add(Index);
	ByKey.Add({ Cell.Edge, Cell.Side, Cell.Column, Cell.Depth }, Index);
	ByEdge.FindOrAdd(Cell.Edge).Add(Index);
	++ZoneCounts.FindOrAdd(Cell.Zone);
	Changes.Mark(CellBounds(Cell));
	return Index;
}

void FZoneGrid::RemoveCell(int32 Index, TArray<FRemovedZoneCell>& OutRemoved)
{
	FZoneCell& Cell = Cells[Index];
	if (!Cell.bAlive)
	{
		return;
	}
	OutRemoved.Add({ Cell.Center, Cell.Zone, Cell.Building });
	if (TArray<int32>* Bucket = Buckets.Find(BucketOf(Cell.Center)))
	{
		Bucket->RemoveSingleSwap(Index, EAllowShrinking::No);
		if (Bucket->Num() == 0)
		{
			Buckets.Remove(BucketOf(Cell.Center));
		}
	}
	ByKey.Remove({ Cell.Edge, Cell.Side, Cell.Column, Cell.Depth });
	Changes.Mark(CellBounds(Cell));
	--ZoneCounts.FindOrAdd(Cell.Zone);
	Cell.bAlive = false;
	Cell.Zone = INDEX_NONE;
	Cell.Building = INDEX_NONE;
	FreeCells.Add(Index);
	--AliveCells;
}

void FZoneGrid::SyncWithRoads(const FRoadGraph& Roads, const FCityData& Data, TArray<FRemovedZoneCell>& OutRemoved)
{
	OutRemoved.Reset();
	KeepCells.Reset();
	if (Roads.GetVersion() == RoadVersionSeen)
	{
		return;
	}

	// Até onde uma faixa alcança a partir do eixo da estrada.
	const double Reach = Data.Roads.MaxWidthM() * 0.5 + Data.Zones.MaxDepthCells * CellSizeM + CellSizeM;
	TSet<FRoadEdgeId> Rebuild;
	TArray<FBox2D> Areas;
	const bool bIncremental = RoadVersionSeen >= 0 && Roads.GetChangesSince(RoadVersionSeen, Areas);
	if (bIncremental)
	{
		TArray<FRoadEdgeId> Found;
		for (const FBox2D& Area : Areas)
		{
			Roads.QueryEdges(Area.ExpandBy(Reach), Found);
			for (const FRoadEdgeId Edge : Found)
			{
				Rebuild.Add(Edge);
			}
		}
	}
	else
	{
		Roads.ForEachEdge([&Rebuild](FRoadEdgeId Edge, const FRoadEdge&) { Rebuild.Add(Edge); });
	}

	// Tira as células de trecho morto e de trecho que vai ser refeito.
	TArray<FRoadEdgeId> Owners;
	ByEdge.GetKeys(Owners);
	for (const FRoadEdgeId Owner : Owners)
	{
		if (!bIncremental || !Roads.IsAlive(Owner) || Rebuild.Contains(Owner))
		{
			const double* Shift = PendingShift.Find(Owner);
			for (const int32 Index : ByEdge[Owner])
			{
				const FVector2D Away = Cells[Index].Right;
				const bool bWasAlive = Cells[Index].bAlive;
				RemoveCell(Index, OutRemoved);
				if (Shift && bWasAlive && OutRemoved.Num() > 0)
				{
					OutRemoved.Last().Center += Away * *Shift;
				}
			}
			ByEdge.Remove(Owner);
		}
	}

	// Índice das células que saíram, para a zona passar para a nova no mesmo lugar.
	TMap<FIntPoint, TArray<int32>> RemovedIndex;
	for (int32 i = 0; i < OutRemoved.Num(); ++i)
	{
		RemovedIndex.FindOrAdd(BucketOf(OutRemoved[i].Center)).Add(i);
	}

	// Ordem fixa (índice do trecho) para o resultado não depender da ordem do conjunto.
	TArray<FRoadEdgeId> Ordered = Rebuild.Array();
	Ordered.Sort([](const FRoadEdgeId& L, const FRoadEdgeId& R) { return L.Index < R.Index; });
	for (const FRoadEdgeId Edge : Ordered)
	{
		if (Roads.IsAlive(Edge))
		{
			BuildStrip(Edge, Roads, Data, RemovedIndex, OutRemoved);
		}
	}
	RoadVersionSeen = Roads.GetVersion();
	PendingShift.Reset();
}

void FZoneGrid::BuildStrip(FRoadEdgeId EdgeId, const FRoadGraph& Roads, const FCityData& Data, const TMap<FIntPoint, TArray<int32>>& RemovedIndex, const TArray<FRemovedZoneCell>& Removed)
{
	const FRoadEdge& Edge = Roads.GetEdge(EdgeId);
	const double Half = HalfWidthOf(Data, Edge.Type);

	// Recuo nas pontas: a largura das outras estradas que chegam no nó.
	auto Offset = [&](FRoadNodeId Node)
	{
		double Max = 0.0;
		for (const FRoadEdgeId Other : Roads.GetNode(Node).Edges)
		{
			if (Other != EdgeId)
			{
				Max = FMath::Max(Max, HalfWidthOf(Data, Roads.GetEdge(Other).Type));
			}
		}
		return Max;
	};
	const double OffsetA = Offset(Edge.A);
	const double OffsetB = Offset(Edge.B);
	const double Available = Edge.Length - OffsetA - OffsetB;
	// Rodovia não tem lote dos lados.
	const bool bZoneable = !Data.Roads.Types.IsValidIndex(Edge.Type) || Data.Roads.Types[Edge.Type].bZoneable;
	const int32 Columns = bZoneable ? FMath::FloorToInt32(Available / CellSizeM) : 0;
	if (Columns <= 0)
	{
		return;
	}
	const double Start = OffsetA + (Available - Columns * CellSizeM) * 0.5;
	const double MapHalf = Data.General.MapSizeM() * 0.5;

	for (const int8 Side : { int8(1), int8(-1) })
	{
		for (int32 Column = 0; Column < Columns; ++Column)
		{
			const RoadGeometry::FPolylinePoint At = RoadGeometry::PointAt(Edge.Points, Start + (Column + 0.5) * CellSizeM);
			const FVector2D Away = FVector2D(-At.Tangent.Y, At.Tangent.X) * Side;
			for (int32 Depth = 0; Depth < Data.Zones.MaxDepthCells; ++Depth)
			{
				FZoneCell Cell;
				Cell.Center = At.Point + Away * (Half + (Depth + 0.5) * CellSizeM);
				Cell.Forward = At.Tangent;
				Cell.Right = Away;
				Cell.Edge = EdgeId;
				Cell.Side = Side;
				Cell.Column = Column;
				Cell.Depth = Depth;

				const double Reach = CellSizeM * 0.71;
				const bool bInsideMap = FMath::Abs(Cell.Center.X) + Reach <= MapHalf && FMath::Abs(Cell.Center.Y) + Reach <= MapHalf;
				// A profundidade é contínua: se esta não cabe, as de trás também não.
				if (!bInsideMap || !FitsTerrain(Cell, Data) || OverlapsRoad(Cell, Roads, Data))
				{
					break;
				}

				// Herda a zona da célula velha que estava neste mesmo lugar (e, se ali tinha prédio, fica guardada para ele).
				bool bKeep = false;
				const FIntPoint Bucket = BucketOf(Cell.Center);
				for (int32 BX = Bucket.X - 1; BX <= Bucket.X + 1 && Cell.Zone == INDEX_NONE; ++BX)
				{
					for (int32 BY = Bucket.Y - 1; BY <= Bucket.Y + 1 && Cell.Zone == INDEX_NONE; ++BY)
					{
						if (const TArray<int32>* List = RemovedIndex.Find(FIntPoint(BX, BY)))
						{
							for (const int32 R : *List)
							{
								if (FVector2D::Distance(Removed[R].Center, Cell.Center) < CellSizeM * TransferTolerance)
								{
									Cell.Zone = Removed[R].Zone;
									bKeep |= Removed[R].Building != INDEX_NONE;
									break;
								}
							}
						}
					}
				}
				// Encostou em outra célula: a mais rasa ganha da mais funda, e a do lugar de um prédio ganha de todas sem prédio.
				if (OverlapsCell(Cell) && !TakeFromDeeper(Cell, bKeep))
				{
					break;
				}
				const int32 Added = AddCell(Cell);
				if (bKeep)
				{
					KeepCells.Add(Added);
				}
			}
		}
	}
}

bool FZoneGrid::FitsTerrain(const FZoneCell& Cell, const FCityData& Data) const
{
	if (Plots && !Plots->AllOwned() && !Plots->IsOwnedAt(Cell.Center))
	{
		return false;
	}
	if (!Terrain || !Terrain->IsReady() || Terrain->IsFlat())
	{
		return true;
	}
	// Quatro cantos da célula girada: nenhum na água, e a maior diferença de altura dentro da inclinação.
	const double Half = CellSizeM * 0.5;
	const FVector2D Corners[4] = {
		Cell.Center + Cell.Forward * Half + Cell.Right * Half, Cell.Center + Cell.Forward * Half - Cell.Right * Half,
		Cell.Center - Cell.Forward * Half + Cell.Right * Half, Cell.Center - Cell.Forward * Half - Cell.Right * Half };
	double Low = TNumericLimits<double>::Max(), High = TNumericLimits<double>::Lowest();
	for (const FVector2D& C : Corners)
	{
		if (Terrain->IsWaterAt(C))
		{
			return false;
		}
		const double H = Terrain->HeightAt(C);
		Low = FMath::Min(Low, H);
		High = FMath::Max(High, H);
	}
	if (Terrain->IsWaterAt(Cell.Center))
	{
		return false;
	}
	const double SlopeDeg = FMath::RadiansToDegrees(FMath::Atan((High - Low) / CellSizeM));
	return SlopeDeg <= Data.Zones.MaxSlopeDeg;
}

bool FZoneGrid::OverlapsRoad(const FZoneCell& Cell, const FRoadGraph& Roads, const FCityData& Data) const
{
	const FSquare Square = SquareOf(Cell, CellSizeM);
	TArray<FRoadEdgeId> Nearby;
	Roads.QueryEdges(FBox2D(Cell.Center, Cell.Center).ExpandBy(CellSizeM + Data.Roads.MaxWidthM()), Nearby);
	for (const FRoadEdgeId EdgeId : Nearby)
	{
		const FRoadEdge& Edge = Roads.GetEdge(EdgeId);
		if (PolylineSquareDistance(Edge.Points, Square) < HalfWidthOf(Data, Edge.Type) - 0.01)
		{
			return true;
		}
		// O anel da rotatória (M13) é mais largo que os trechos que chegam nela.
		for (const FRoadNodeId Node : { Edge.A, Edge.B })
		{
			const double Outer = RoadJunction::RoundaboutOuterM(Roads, Data.Roads, Node);
			if (Outer > 0.0 && PointSquareDistance(Roads.GetNode(Node).Position, Square) < Outer - 0.01)
			{
				return true;
			}
		}
	}
	return false;
}

bool FZoneGrid::OverlapsCell(const FZoneCell& Cell, int32 IgnoreCell) const
{
	const FSquare Square = SquareOf(Cell, CellSizeM);
	const FIntPoint Bucket = BucketOf(Cell.Center);
	for (int32 BX = Bucket.X - 1; BX <= Bucket.X + 1; ++BX)
	{
		for (int32 BY = Bucket.Y - 1; BY <= Bucket.Y + 1; ++BY)
		{
			if (const TArray<int32>* List = Buckets.Find(FIntPoint(BX, BY)))
			{
				for (const int32 Other : *List)
				{
					if (Other != IgnoreCell && FVector2D::Distance(Cells[Other].Center, Cell.Center) < CellSizeM * 1.5
						&& SquaresOverlap(Square, SquareOf(Cells[Other], CellSizeM)))
					{
						return true;
					}
				}
			}
		}
	}
	return false;
}

void FZoneGrid::OverlappingCells(const FZoneCell& Cell, TArray<int32>& Out) const
{
	Out.Reset();
	const FSquare Square = SquareOf(Cell, CellSizeM);
	const FIntPoint Bucket = BucketOf(Cell.Center);
	for (int32 BX = Bucket.X - 1; BX <= Bucket.X + 1; ++BX)
	{
		for (int32 BY = Bucket.Y - 1; BY <= Bucket.Y + 1; ++BY)
		{
			if (const TArray<int32>* List = Buckets.Find(FIntPoint(BX, BY)))
			{
				for (const int32 Other : *List)
				{
					if (FVector2D::Distance(Cells[Other].Center, Cell.Center) < CellSizeM * 1.5 && SquaresOverlap(Square, SquareOf(Cells[Other], CellSizeM)))
					{
						Out.Add(Other);
					}
				}
			}
		}
	}
}

bool FZoneGrid::TakeFromDeeper(FZoneCell& Front, bool bForBuilding)
{
	TArray<int32> Blocking;
	OverlappingCells(Front, Blocking);
	// Tudo ou nada: a célula tomada sai com as de trás dela na coluna, então nenhuma delas pode ter prédio nem estar guardada
	// (tirar só a da frente deixava a de trás solta, um buraco na profundidade).
	for (const int32 Other : Blocking)
	{
		const FZoneCell& O = Cells[Other];
		if ((!bForBuilding && O.Depth <= Front.Depth) || O.Edge == Front.Edge)
		{
			return false;
		}
		for (int32 Depth = O.Depth; ; ++Depth)
		{
			const int32* Found = ByKey.Find({ O.Edge, O.Side, O.Column, Depth });
			if (!Found)
			{
				break;
			}
			if (Cells[*Found].Building != INDEX_NONE || KeepCells.Contains(*Found))
			{
				return false;
			}
		}
	}
	TArray<FRemovedZoneCell> Gone;
	for (const int32 Other : Blocking)
	{
		if (!Cells[Other].bAlive)
		{
			continue;
		}
		const FZoneCell O = Cells[Other];
		if (Front.Zone == INDEX_NONE)
		{
			Front.Zone = O.Zone;
		}
		// A célula funda e as de trás dela: lote é contínuo da frente para o fundo.
		for (int32 Depth = O.Depth; ; ++Depth)
		{
			const int32* Found = ByKey.Find({ O.Edge, O.Side, O.Column, Depth });
			if (!Found)
			{
				break;
			}
			const int32 Index = *Found;
			if (TArray<int32>* List = ByEdge.Find(O.Edge))
			{
				List->RemoveSingleSwap(Index, EAllowShrinking::No);
			}
			RemoveCell(Index, Gone);
		}
	}
	return !OverlapsCell(Front);
}

int32 FZoneGrid::FindCell(FRoadEdgeId Edge, int8 Side, int32 Column, int32 Depth) const
{
	const int32* Found = ByKey.Find({ Edge, Side, Column, Depth });
	return Found ? *Found : INDEX_NONE;
}

void FZoneGrid::QueryCells(const FBox2D& Area, TArray<int32>& Out) const
{
	Out.Reset();
	const FIntPoint Min = BucketOf(Area.Min);
	const FIntPoint Max = BucketOf(Area.Max);
	for (int32 X = Min.X; X <= Max.X; ++X)
	{
		for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
		{
			if (const TArray<int32>* List = Buckets.Find(FIntPoint(X, Y)))
			{
				for (const int32 Index : *List)
				{
					if (Area.IsInsideOrOn(Cells[Index].Center))
					{
						Out.Add(Index);
					}
				}
			}
		}
	}
	Out.Sort();
}

int32 FZoneGrid::FindCellAt(const FVector2D& Point, double Tolerance) const
{
	TArray<int32> Found;
	QueryCells(FBox2D(Point, Point).ExpandBy(Tolerance), Found);
	int32 Best = INDEX_NONE;
	double BestDistance = Tolerance;
	for (const int32 Index : Found)
	{
		const double Distance = FVector2D::Distance(Cells[Index].Center, Point);
		if (Distance <= BestDistance)
		{
			BestDistance = Distance;
			Best = Index;
		}
	}
	return Best;
}

int32 FZoneGrid::FindCellContaining(const FVector2D& Point) const
{
	TArray<int32> Found;
	QueryCells(FBox2D(Point, Point).ExpandBy(CellSizeM), Found);
	for (const int32 Index : Found)
	{
		const FSquare Square{ Cells[Index].Center, Cells[Index].Forward, Cells[Index].Right, CellSizeM * 0.5 };
		if (InsideSquare(Square, Point))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

void FZoneGrid::SetZone(int32 Index, int32 Zone)
{
	if (IsAlive(Index) && Cells[Index].Zone != Zone)
	{
		--ZoneCounts.FindOrAdd(Cells[Index].Zone);
		++ZoneCounts.FindOrAdd(Zone);
		Cells[Index].Zone = Zone;
		Changes.Mark(CellBounds(Cells[Index]));
	}
}

void FZoneGrid::SetBuilding(int32 Index, int32 Building)
{
	if (IsAlive(Index))
	{
		Cells[Index].Building = Building;
	}
}

void FZoneGrid::GetCorners(int32 Index, FVector2D OutCorners[4]) const
{
	const FZoneCell& Cell = Cells[Index];
	Corners({ Cell.Center, Cell.Forward, Cell.Right, CellSizeM * 0.5 }, OutCorners);
}

TArray<FString> FZoneGrid::Validate(const FRoadGraph& Roads, const FCityData& Data) const
{
	TArray<FString> Problems;
	int32 Counted = 0;
	ForEachCell([&](int32 Index, const FZoneCell& Cell)
	{
		++Counted;
		if (!Roads.IsAlive(Cell.Edge))
		{
			Problems.Add(FString::Printf(TEXT("célula %d de trecho morto"), Index));
			return;
		}
		if (OverlapsRoad(Cell, Roads, Data))
		{
			Problems.Add(FString::Printf(TEXT("célula %d em cima de estrada (%.1f, %.1f)"), Index, Cell.Center.X, Cell.Center.Y));
		}
		if (!FitsTerrain(Cell, Data))
		{
			Problems.Add(FString::Printf(TEXT("célula %d na água ou íngreme demais (%.1f, %.1f)"), Index, Cell.Center.X, Cell.Center.Y));
		}
		if (OverlapsCell(Cell, Index))
		{
			Problems.Add(FString::Printf(TEXT("célula %d sobreposta a outra (%.1f, %.1f)"), Index, Cell.Center.X, Cell.Center.Y));
		}
		if (Cell.Depth > 0 && FindCell(Cell.Edge, Cell.Side, Cell.Column, Cell.Depth - 1) == INDEX_NONE)
		{
			Problems.Add(FString::Printf(TEXT("célula %d sem a da frente (buraco na profundidade)"), Index));
		}
		if (FindCell(Cell.Edge, Cell.Side, Cell.Column, Cell.Depth) != Index)
		{
			Problems.Add(FString::Printf(TEXT("célula %d fora do índice"), Index));
		}
		if (Cell.Zone != INDEX_NONE && !Data.Zones.Types.IsValidIndex(Cell.Zone))
		{
			Problems.Add(FString::Printf(TEXT("célula %d com zona %d inexistente"), Index, Cell.Zone));
		}
	});
	if (Counted != AliveCells)
	{
		Problems.Add(FString::Printf(TEXT("contagem de células errada (%d vivas, contador %d)"), Counted, AliveCells));
	}
	return Problems;
}

void FZoneGrid::WriteState(FArchive& Ar) const
{
	int32 Count = AliveCells;
	Ar << Count;
	ForEachCell([&Ar](int32 Index, const FZoneCell& Cell)
	{
		int32 I = Index;
		int32 Edge = Cell.Edge.Index;
		int8 Side = Cell.Side;
		int32 Column = Cell.Column;
		int32 Depth = Cell.Depth;
		int32 Zone = Cell.Zone;
		int32 Building = Cell.Building;
		Ar << I << Edge << Side << Column << Depth << Zone << Building;
	});
}

static FArchive& operator<<(FArchive& Ar, FZoneCell& Cell)
{
	Ar << Cell.Center << Cell.Forward << Cell.Right << Cell.Edge << Cell.Side << Cell.Column << Cell.Depth << Cell.Zone << Cell.Building << Cell.bAlive;
	return Ar;
}

void FZoneGrid::SerializeSave(FArchive& Ar)
{
	Ar << CellSizeM << Cells << FreeCells << AliveCells << Buckets << ByKey << ByEdge << ZoneCounts;
	if (Ar.IsLoading())
	{
		Changes.Reset();
	}
}
