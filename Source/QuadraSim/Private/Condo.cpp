#include "Condo.h"
#include "RoadGeometry.h"
#include "RoadGraph.h"

int32 FCondominiums::Add(const FBox2D& Box, double Fee)
{
	FCondo Condo;
	Condo.bAlive = true;
	Condo.Box = Box;
	Condo.Fee = FMath::Max(0.0, Fee);
	int32 Index = Condos.IndexOfByPredicate([](const FCondo& C) { return !C.bAlive; });
	if (Index == INDEX_NONE)
	{
		Index = Condos.Add(Condo);
	}
	else
	{
		Condos[Index] = Condo;
	}
	++Version;
	return Index;
}

int32 FCondominiums::Count() const
{
	int32 Count = 0;
	for (const FCondo& C : Condos)
	{
		Count += C.bAlive ? 1 : 0;
	}
	return Count;
}

int32 FCondominiums::Find(const FVector2D& Point) const
{
	for (int32 i = 0; i < Condos.Num(); ++i)
	{
		if (Condos[i].bAlive && Condos[i].Box.IsInside(Point))
		{
			return i;
		}
	}
	return INDEX_NONE;
}

int32 FCondominiums::FindEdge(const FRoadGraph& Roads, FRoadEdgeId Edge) const
{
	if (Condos.Num() == 0 || !Roads.IsAlive(Edge))
	{
		return INDEX_NONE;
	}
	const FRoadEdge& E = Roads.GetEdge(Edge);
	const FVector2D A = Roads.GetNode(E.A).Position;
	const FVector2D B = Roads.GetNode(E.B).Position;
	const FVector2D Mid = RoadGeometry::PointAt(E.Points, E.Length * 0.5).Point;
	const int32 Condo = Find(Mid);
	// O trecho que atravessa o muro (a portaria) é da cidade: só é do condomínio o que está todo dentro.
	return Condo != INDEX_NONE && Condos[Condo].Box.IsInside(A) && Condos[Condo].Box.IsInside(B) ? Condo : INDEX_NONE;
}
