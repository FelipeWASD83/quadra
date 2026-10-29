#include "QuadraRoadMesh.h"
#include "CityData.h"
#include "QuadraConfig.h"
#include "RoadGeometry.h"

namespace
{
	/** A faixa central fica um pouco acima do asfalto para não brigar com ele no z-buffer. */
	constexpr double LineLiftM = 0.02;
	/** Degrau de dois trechos alinhados: sem polígono de cruzamento. */
	constexpr double StraightThroughDeg = 170.0;
	/** Na quina, a faixa engorda para manter a largura, até este limite. */
	constexpr double MaxMiter = 2.0;

	FVector ToUnreal(const FVector2D& PointM, double HeightM)
	{
		return FVector(PointM.X, PointM.Y, HeightM) * QuadraUnitsPerMeter;
	}

	void AddVertex(FQuadraMeshData& Out, const FVector2D& PointM, double HeightM, const FLinearColor& Color)
	{
		Out.Vertices.Add(ToUnreal(PointM, HeightM));
		Out.Normals.Add(FVector::UpVector);
		Out.Colors.Add(Color);
	}

	const FLinearColor& ColorOf(const FRoadsConfig& Roads, const FQuadraVisualConfig& Visual, int32 Type)
	{
		static const FLinearColor Fallback = FLinearColor(1.f, 0.f, 1.f);
		if (!Roads.Types.IsValidIndex(Type))
		{
			return Fallback;
		}
		const FLinearColor* Color = Visual.RoadColors.Find(Roads.Types[Type].Id);
		return Color ? *Color : Fallback;
	}

	double HalfWidthOf(const FRoadsConfig& Roads, int32 Type)
	{
		return Roads.Types.IsValidIndex(Type) ? Roads.Types[Type].WidthM * 0.5 : 4.0;
	}

	void AppendJunction(FQuadraMeshData& Out, const FRoadGraph& Graph, const FRoadsConfig& Roads, const FQuadraVisualConfig& Visual, FRoadNodeId NodeId)
	{
		const FRoadNode& Node = Graph.GetNode(NodeId);
		if (Node.Edges.Num() < 2)
		{
			return;
		}
		const double Trim = QuadraRoadMesh::TrimAt(Graph, Roads, NodeId);
		if (Trim <= 0.0)
		{
			return;
		}

		TArray<FVector2D> Corners;
		int32 WidestType = 0;
		double Widest = -1.0;
		for (const FRoadEdgeId EdgeId : Node.Edges)
		{
			const FRoadEdge& Edge = Graph.GetEdge(EdgeId);
			const bool bFromA = Edge.A == NodeId;
			const RoadGeometry::FPolylinePoint Cut = RoadGeometry::PointAt(Edge.Points, bFromA ? Trim : Edge.Length - Trim);
			const FVector2D Away = bFromA ? Cut.Tangent : -Cut.Tangent;
			const FVector2D Side(-Away.Y, Away.X);
			const double Half = HalfWidthOf(Roads, Edge.Type);
			Corners.Add(Cut.Point + Side * Half);
			Corners.Add(Cut.Point - Side * Half);
			if (Half > Widest)
			{
				Widest = Half;
				WidestType = Edge.Type;
			}
		}
		const FVector2D Center = Node.Position;
		Corners.Sort([&Center](const FVector2D& L, const FVector2D& R)
		{
			return FMath::Atan2(L.Y - Center.Y, L.X - Center.X) < FMath::Atan2(R.Y - Center.Y, R.X - Center.X);
		});

		const FLinearColor& Color = ColorOf(Roads, Visual, WidestType);
		const int32 First = Out.Vertices.Num();
		AddVertex(Out, Center, Visual.RoadHeightM, Color);
		for (const FVector2D& Corner : Corners)
		{
			AddVertex(Out, Corner, Visual.RoadHeightM, Color);
		}
		for (int32 i = 0; i < Corners.Num(); ++i)
		{
			Out.Triangles.Add(First);
			Out.Triangles.Add(First + 1 + (i + 1) % Corners.Num());
			Out.Triangles.Add(First + 1 + i);
		}
	}
}

namespace QuadraRoadMesh
{
	void AppendRibbon(FQuadraMeshData& Out, const TArray<FVector2D>& Points, double From, double To, double WidthM, double HeightM, const FLinearColor& Color)
	{
		if (Points.Num() < 2 || To - From <= KINDA_SMALL_NUMBER)
		{
			return;
		}
		// Onde cortar a faixa: as pontas pedidas e cada vértice da polilinha entre elas.
		struct FSample
		{
			FVector2D Point;
			FVector2D Side;
			double Miter;
		};
		TArray<FSample> Samples;
		auto AddSample = [&Samples](const FVector2D& Point, const FVector2D& Tangent, double Miter)
		{
			Samples.Add({ Point, FVector2D(-Tangent.Y, Tangent.X), Miter });
		};

		const RoadGeometry::FPolylinePoint Start = RoadGeometry::PointAt(Points, From);
		AddSample(Start.Point, Start.Tangent, 1.0);
		double Walked = 0.0;
		for (int32 i = 1; i < Points.Num() - 1; ++i)
		{
			Walked += FVector2D::Distance(Points[i - 1], Points[i]);
			if (Walked <= From || Walked >= To)
			{
				continue;
			}
			const FVector2D In = (Points[i] - Points[i - 1]).GetSafeNormal();
			const FVector2D OutDir = (Points[i + 1] - Points[i]).GetSafeNormal();
			const FVector2D Average = (In + OutDir).GetSafeNormal();
			const double Cos = FVector2D::DotProduct(Average, In);
			AddSample(Points[i], Average, FMath::Min(MaxMiter, Cos > KINDA_SMALL_NUMBER ? 1.0 / Cos : MaxMiter));
		}
		const RoadGeometry::FPolylinePoint End = RoadGeometry::PointAt(Points, To);
		AddSample(End.Point, End.Tangent, 1.0);

		const double Half = WidthM * 0.5;
		const int32 First = Out.Vertices.Num();
		for (const FSample& S : Samples)
		{
			AddVertex(Out, S.Point + S.Side * Half * S.Miter, HeightM, Color);
			AddVertex(Out, S.Point - S.Side * Half * S.Miter, HeightM, Color);
		}
		for (int32 i = 0; i + 1 < Samples.Num(); ++i)
		{
			const int32 L0 = First + i * 2;
			const int32 R0 = L0 + 1;
			const int32 L1 = L0 + 2;
			const int32 R1 = L0 + 3;
			// Ordem anti-horária vista de cima: a face fica de frente para a câmera e a normal para cima vale.
			Out.Triangles.Append({ L0, L1, R0, R0, L1, R1 });
		}
	}

	double TrimAt(const FRoadGraph& Graph, const FRoadsConfig& Roads, FRoadNodeId NodeId)
	{
		const FRoadNode& Node = Graph.GetNode(NodeId);
		if (Node.Edges.Num() < 2)
		{
			return 0.0;
		}
		double Half = 0.0;
		double ShortestEdge = TNumericLimits<double>::Max();
		TArray<double> Angles;
		for (const FRoadEdgeId EdgeId : Node.Edges)
		{
			const FRoadEdge& Edge = Graph.GetEdge(EdgeId);
			Half = FMath::Max(Half, HalfWidthOf(Roads, Edge.Type));
			ShortestEdge = FMath::Min(ShortestEdge, Edge.Length);
			const FVector2D Direction = Graph.DirectionFrom(EdgeId, NodeId);
			Angles.Add(FMath::Atan2(Direction.Y, Direction.X));
		}
		Angles.Sort();
		double SmallestGap = UE_DOUBLE_TWO_PI;
		for (int32 i = 0; i < Angles.Num(); ++i)
		{
			const double Next = i + 1 < Angles.Num() ? Angles[i + 1] : Angles[0] + UE_DOUBLE_TWO_PI;
			SmallestGap = FMath::Min(SmallestGap, Next - Angles[i]);
		}
		if (Node.Edges.Num() == 2 && FMath::RadiansToDegrees(SmallestGap) >= StraightThroughDeg)
		{
			return 0.0;
		}
		// Recuo para as bordas de dois trechos vizinhos não se cruzarem antes do polígono.
		const double Trim = Half / FMath::Tan(FMath::Max(SmallestGap, 0.1) * 0.5);
		return FMath::Min(FMath::Clamp(Trim, Half * 0.75, Half * 4.0), ShortestEdge * 0.45);
	}

	FIntPoint ChunkOf(const FVector2D& PointM, double ChunkM)
	{
		return FIntPoint(FMath::FloorToInt32(PointM.X / ChunkM), FMath::FloorToInt32(PointM.Y / ChunkM));
	}

	FBox2D ChunkBounds(const FIntPoint& Chunk, double ChunkM)
	{
		return FBox2D(FVector2D(Chunk.X * ChunkM, Chunk.Y * ChunkM), FVector2D((Chunk.X + 1) * ChunkM, (Chunk.Y + 1) * ChunkM));
	}

	void BuildChunk(const FRoadGraph& Graph, const FRoadsConfig& Roads, const FQuadraVisualConfig& Visual, const FIntPoint& Chunk, FQuadraMeshData& Out,
		const TFunction<bool(FRoadEdgeId, FLinearColor&)>* EdgeColor)
	{
		Out.Reset();
		const double ChunkM = Visual.RoadChunkM;
		const FBox2D Box = ChunkBounds(Chunk, ChunkM);

		TArray<FRoadEdgeId> Edges;
		Graph.QueryEdges(Box, Edges);
		for (const FRoadEdgeId EdgeId : Edges)
		{
			const FRoadEdge& Edge = Graph.GetEdge(EdgeId);
			if (ChunkOf(RoadGeometry::PointAt(Edge.Points, Edge.Length * 0.5).Point, ChunkM) != Chunk)
			{
				continue;
			}
			const double From = TrimAt(Graph, Roads, Edge.A);
			const double To = Edge.Length - TrimAt(Graph, Roads, Edge.B);
			if (To - From <= KINDA_SMALL_NUMBER)
			{
				continue;
			}
			FLinearColor Color = ColorOf(Roads, Visual, Edge.Type);
			if (EdgeColor && *EdgeColor)
			{
				(*EdgeColor)(EdgeId, Color);
			}
			AppendRibbon(Out, Edge.Points, From, To, HalfWidthOf(Roads, Edge.Type) * 2.0, Visual.RoadHeightM, Color);
			AppendRibbon(Out, Edge.Points, From, To, Visual.RoadLineWidthM, Visual.RoadHeightM + LineLiftM, Visual.RoadLine);
		}

		TArray<FRoadNodeId> Nodes;
		Graph.QueryNodes(Box, Nodes);
		for (const FRoadNodeId NodeId : Nodes)
		{
			if (ChunkOf(Graph.GetNode(NodeId).Position, ChunkM) == Chunk)
			{
				AppendJunction(Out, Graph, Roads, Visual, NodeId);
			}
		}
	}
}
