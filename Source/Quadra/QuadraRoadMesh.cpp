#include "QuadraRoadMesh.h"
#include "CityData.h"
#include "QuadraConfig.h"
#include "RoadGeometry.h"
#include "RoadJunction.h"
#include "RoadProfile.h"
#include "Terrain.h"

namespace
{
	/** A faixa central fica um pouco acima do asfalto para não brigar com ele no z-buffer. */
	constexpr double LineLiftM = 0.02;
	/** Na quina, a faixa engorda para manter a largura, até este limite. */
	constexpr double MaxMiter = 2.0;

	FVector ToUnreal(const FVector2D& PointM, double HeightM)
	{
		return FVector(PointM.X, PointM.Y, HeightM) * QuadraUnitsPerMeter;
	}

	void AddVertex(FQuadraMeshData& Out, const FVector2D& PointM, double HeightM, const FLinearColor& Color, const FVector& Normal = FVector::UpVector)
	{
		Out.Vertices.Add(ToUnreal(PointM, HeightM));
		Out.Normals.Add(Normal);
		Out.Colors.Add(Color);
	}

	/** Parede vertical de A a B (no plano), de Bottom a Top em cada ponta. O material é dos dois lados. */
	void AddWall(FQuadraMeshData& Out, const FVector2D& A, const FVector2D& B, double TopA, double BottomA, double TopB, double BottomB, const FLinearColor& Color)
	{
		const FVector2D Along = (B - A).GetSafeNormal();
		const FVector Normal(Along.Y, -Along.X, 0.0);
		const int32 First = Out.Vertices.Num();
		AddVertex(Out, A, TopA, Color, Normal);
		AddVertex(Out, A, BottomA, Color, Normal);
		AddVertex(Out, B, TopB, Color, Normal);
		AddVertex(Out, B, BottomB, Color, Normal);
		Out.Triangles.Append({ First, First + 2, First + 1, First + 1, First + 2, First + 3 });
	}

	/** Pilar de seção quadrada, só as quatro paredes. */
	void AddPillar(FQuadraMeshData& Out, const FVector2D& Center, const FVector2D& Forward, double HalfM, double Bottom, double Top, const FLinearColor& Color)
	{
		const FVector2D Side(-Forward.Y, Forward.X);
		const FVector2D Corners[4] = { Center + (Forward + Side) * HalfM, Center + (Forward - Side) * HalfM, Center + (-Forward - Side) * HalfM, Center + (-Forward + Side) * HalfM };
		for (int32 i = 0; i < 4; ++i)
		{
			AddWall(Out, Corners[i], Corners[(i + 1) % 4], Top, Bottom, Top, Bottom, Color);
		}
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

	bool HasSidewalk(const FRoadsConfig& Roads, int32 Type)
	{
		return Roads.Types.IsValidIndex(Type) && Roads.Types[Type].bSidewalk && Roads.Types[Type].Allows(EVehicleClass::Car);
	}

	/** Polilinha deslocada para o lado (positivo = à direita de quem vai de A para B, como no trânsito). */
	TArray<FVector2D> OffsetLine(const TArray<FVector2D>& Points, double Offset)
	{
		TArray<FVector2D> Out;
		Out.Reserve(Points.Num());
		for (int32 i = 0; i < Points.Num(); ++i)
		{
			const FVector2D In = i > 0 ? (Points[i] - Points[i - 1]).GetSafeNormal() : (Points[1] - Points[0]).GetSafeNormal();
			const FVector2D OutDir = i + 1 < Points.Num() ? (Points[i + 1] - Points[i]).GetSafeNormal() : In;
			const FVector2D Average = (In + OutDir).GetSafeNormal();
			const double Cos = FMath::Max(0.5, FVector2D::DotProduct(Average, In));
			Out.Add(Points[i] + FVector2D(-Average.Y, Average.X) * Offset / Cos);
		}
		return Out;
	}

	/** Triângulo no chão, na ordem dos da malha (anti-horária vista de cima). */
	void AddFlatTriangle(FQuadraMeshData& Out, FVector2D A, FVector2D B, FVector2D C, double Z, const FLinearColor& Color)
	{
		if (FVector2D::CrossProduct(B - A, C - A) > 0.0)
		{
			Swap(B, C);
		}
		const int32 First = Out.Vertices.Num();
		AddVertex(Out, A, Z, Color);
		AddVertex(Out, B, Z, Color);
		AddVertex(Out, C, Z, Color);
		Out.Triangles.Append({ First, First + 1, First + 2 });
	}

	/**
	 * Disco em anéis que acompanha o chão (rotatória no relevo): cada vértice fica na altura que Height dá
	 * para aquele ponto. Plano na altura do centro, o chão que sobe uns centímetros cobria o anel.
	 */
	void AddDiscOn(FQuadraMeshData& Out, const FVector2D& Center, double Radius, TFunctionRef<double(const FVector2D&)> Height, const FLinearColor& Color,
		int32 Segments, int32 Rings)
	{
		const int32 First = Out.Vertices.Num();
		AddVertex(Out, Center, Height(Center), Color);
		for (int32 Ring = 1; Ring <= Rings; ++Ring)
		{
			const double R = Radius * Ring / Rings;
			for (int32 i = 0; i < Segments; ++i)
			{
				const double A = 2.0 * PI * i / Segments;
				const FVector2D P = Center + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R;
				AddVertex(Out, P, Height(P), Color);
			}
		}
		// Mesma ordem de cantos de AddFlatTriangle (produto vetorial negativo no plano): centro, seguinte, atual.
		auto Vertex = [First, Segments](int32 Ring, int32 i) { return First + 1 + (Ring - 1) * Segments + (i % Segments); };
		for (int32 i = 0; i < Segments; ++i)
		{
			Out.Triangles.Append({ First, Vertex(1, i + 1), Vertex(1, i) });
		}
		for (int32 Ring = 2; Ring <= Rings; ++Ring)
		{
			for (int32 i = 0; i < Segments; ++i)
			{
				Out.Triangles.Append({ Vertex(Ring - 1, i), Vertex(Ring - 1, i + 1), Vertex(Ring, i + 1) });
				Out.Triangles.Append({ Vertex(Ring - 1, i), Vertex(Ring, i + 1), Vertex(Ring, i) });
			}
		}
	}

	/** Sidewalk and curb on both sides of a stretch, half over the road and half over the edge of the lots. */
	void AppendSidewalks(FQuadraMeshData& Out, const FRoadEdge& Edge, const FRoadsConfig& Roads, const FQuadraVisualConfig& Visual, double From, double To,
		QuadraRoadMesh::FHeightAlong Height, double StepM)
	{
		if (!HasSidewalk(Roads, Edge.Type))
		{
			return;
		}
		constexpr double CurbWidthM = 0.22;
		const double Half = HalfWidthOf(Roads, Edge.Type);
		const double Width = Visual.SidewalkInnerM + Visual.SidewalkOuterM;
		const double Lift = Visual.RoadHeightM + Visual.SidewalkLiftM;
		for (const double Side : { 1.0, -1.0 })
		{
			const double Inner = Half - Visual.SidewalkInnerM;
			QuadraRoadMesh::AppendRibbonOn(Out, Edge.Points, From, To, Width, Lift, Visual.SidewalkColor, Height, StepM, Side * (Inner + Width * 0.5));
			QuadraRoadMesh::AppendRibbonOn(Out, Edge.Points, From, To, CurbWidthM, Lift + 0.01, Visual.CurbColor, Height, StepM, Side * (Inner + CurbWidthM * 0.5));
		}
	}

	void AppendJunction(FQuadraMeshData& Out, const FRoadGraph& Graph, const FRoadsConfig& Roads, const FQuadraVisualConfig& Visual, FRoadNodeId NodeId,
		const FQuadraRoadRelief* Relief)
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

		// Z de cada canto: o tabuleiro do trecho no ponto do recuo (no plano, tudo zero).
		const bool bRelief = Relief && Relief->IsActive();
		TArray<FVector> Corners;
		// The same corners pushed out by the sidewalk: the ring that shows around the asphalt closes the corner.
		TArray<FVector> Outer;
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
			const FRoadProfile* Profile = bRelief ? Relief->Profile(EdgeId) : nullptr;
			const double Z = Profile ? Profile->DeckAt(bFromA ? Trim : Edge.Length - Trim) : 0.0;
			const double Paved = Half - (HasSidewalk(Roads, Edge.Type) ? Visual.SidewalkInnerM : 0.0);
			Corners.Add(FVector(Cut.Point + Side * Paved, Z));
			Corners.Add(FVector(Cut.Point - Side * Paved, Z));
			const double Walk = Half + (HasSidewalk(Roads, Edge.Type) ? Visual.SidewalkOuterM : 0.0);
			Outer.Add(FVector(Cut.Point + Side * Walk, Z));
			Outer.Add(FVector(Cut.Point - Side * Walk, Z));
			if (Half > Widest)
			{
				Widest = Half;
				WidestType = Edge.Type;
			}
		}
		const FVector2D Center = Node.Position;
		auto Around = [&Center](const FVector& L, const FVector& R)
		{
			return FMath::Atan2(L.Y - Center.Y, L.X - Center.X) < FMath::Atan2(R.Y - Center.Y, R.X - Center.X);
		};
		Corners.Sort(Around);
		Outer.Sort(Around);

		const FLinearColor& Color = ColorOf(Roads, Visual, WidestType);
		// Rotatória (M13): o asfalto é um disco (o anel) e a ilha de grama com meio-fio fica no meio.
		const double Island = RoadJunction::IslandRadiusM(Roads.Rules, Node.Control);
		if (Island > 0.0)
		{
			const double CenterZ = bRelief ? Relief->Terrain->SurfaceAt(Center) : 0.0;
			auto Ground = [bRelief, Relief, CenterZ](const FVector2D& P) { return bRelief ? FMath::Max(CenterZ, Relief->Terrain->SurfaceAt(P)) : 0.0; };
			const double Lift = Visual.RoadHeightM;
			AddDiscOn(Out, Center, RoadJunction::RoundaboutOuterM(Graph, Roads, NodeId), [&](const FVector2D& P) { return Ground(P) + Lift; }, Color, 40, 6);
			AddDiscOn(Out, Center, Island + 0.4, [&](const FVector2D& P) { return Ground(P) + Lift + 0.03; }, Visual.CurbColor, 28, 2);
			AddDiscOn(Out, Center, Island, [&](const FVector2D& P) { return Ground(P) + Lift + 0.06; }, Visual.MedianColor, 28, 2);
			return;
		}
		auto Fan = [&](const TArray<FVector>& Ring, double Lift, const FLinearColor& FanColor)
		{
			const int32 First = Out.Vertices.Num();
			AddVertex(Out, Center, (bRelief ? Relief->Terrain->SurfaceAt(Center) : 0.0) + Lift, FanColor);
			for (const FVector& Corner : Ring)
			{
				AddVertex(Out, FVector2D(Corner.X, Corner.Y), Corner.Z + Lift, FanColor);
			}
			for (int32 i = 0; i < Ring.Num(); ++i)
			{
				Out.Triangles.Add(First);
				Out.Triangles.Add(First + 1 + (i + 1) % Ring.Num());
				Out.Triangles.Add(First + 1 + i);
			}
		};
		Fan(Outer, Visual.RoadHeightM - 0.02, Visual.SidewalkColor);
		Fan(Corners, Visual.RoadHeightM, Color);
	}

	/**
	 * Marcações do trecho (M13): linha do meio (ou canteiro), divisão de faixas tracejada, setas na mão
	 * única e faixas de pedestres nas pontas e no meio. Height dá a altura do asfalto pela distância S.
	 */
	void AppendMarkings(FQuadraMeshData& Out, const FRoadEdge& Edge, const FRoadsConfig& Roads, const FQuadraVisualConfig& Visual, double From, double To,
		QuadraRoadMesh::FHeightAlong Height, double StepM)
	{
		if (!Roads.Types.IsValidIndex(Edge.Type))
		{
			return;
		}
		const FRoadType& Type = Roads.Types[Edge.Type];
		const double Width = Type.WidthM;
		const double Lift = Visual.RoadHeightM + LineLiftM;
		const double Line = Visual.RoadLineWidthM;
		const int32 Lanes = FMath::Max(1, Type.LanesPerDirection);
		const bool bOneway = Edge.Oneway != ERoadOneway::Both;
		// Calçadão (só veículo de serviço): sem faixa de rolamento pintada, só as faixas de pedestre.
		const bool bLanes = Type.Allows(EVehicleClass::Car);
		auto Ribbon = [&](const TArray<FVector2D>& Points, double A, double B, double W, double ExtraLift, const FLinearColor& Color)
		{
			QuadraRoadMesh::AppendRibbonOn(Out, Points, A, B, W, Lift + ExtraLift, Color, Height, StepM);
		};
		auto Dashed = [&](const TArray<FVector2D>& Points)
		{
			for (double S = From + 2.0; S < To - 2.0; S += 9.0)
			{
				Ribbon(Points, S, FMath::Min(S + 3.0, To - 2.0), Line * 0.8, 0.0, Visual.RoadLine);
			}
		};
		if (bLanes && !bOneway)
		{
			if (Type.MedianM > 0.0)
			{
				Ribbon(Edge.Points, From, To, Type.MedianM + 0.3, 0.0, Visual.CurbColor);
				Ribbon(Edge.Points, From, To, Type.MedianM, 0.03, Visual.MedianColor);
			}
			else
			{
				Ribbon(Edge.Points, From, To, Line, 0.0, Visual.RoadLine);
			}
			// Entre as faixas de cada sentido: tracejado.
			const double LaneW = (Width - Type.MedianM) / (2.0 * Lanes);
			for (int32 k = 1; k < Lanes; ++k)
			{
				for (const double Side : { 1.0, -1.0 })
				{
					Dashed(OffsetLine(Edge.Points, Side * (Type.MedianM * 0.5 + k * LaneW)));
				}
			}
		}
		else if (bLanes)
		{
			const double LaneW = Width / Lanes;
			for (int32 k = 1; k < Lanes; ++k)
			{
				Dashed(OffsetLine(Edge.Points, -Width * 0.5 + k * LaneW));
			}
			// Setas no sentido da mão, a cada 40 m, no meio de cada faixa.
			const bool bForward = Edge.Oneway == ERoadOneway::AtoB;
			for (double S = From + 12.0; S < To - 8.0; S += 40.0)
			{
				const RoadGeometry::FPolylinePoint P = RoadGeometry::PointAt(Edge.Points, S);
				const FVector2D Dir = bForward ? P.Tangent : -P.Tangent;
				const FVector2D Side(-P.Tangent.Y, P.Tangent.X);
				const double Z = Height(P.Point, S) + Lift + 0.005;
				for (int32 k = 0; k < Lanes; ++k)
				{
					const FVector2D Mid = P.Point + Side * (-Width * 0.5 + (k + 0.5) * LaneW);
					const FVector2D Across(-Dir.Y, Dir.X);
					// Haste e ponta.
					AddFlatTriangle(Out, Mid - Dir * 2.0 + Across * 0.15, Mid + Dir * 0.6 + Across * 0.15, Mid - Dir * 2.0 - Across * 0.15, Z, Visual.RoadLine);
					AddFlatTriangle(Out, Mid + Dir * 0.6 + Across * 0.15, Mid + Dir * 0.6 - Across * 0.15, Mid - Dir * 2.0 - Across * 0.15, Z, Visual.RoadLine);
					AddFlatTriangle(Out, Mid + Dir * 2.0, Mid + Dir * 0.6 + Across * 0.6, Mid + Dir * 0.6 - Across * 0.6, Z, Visual.RoadLine);
				}
			}
		}
		// Faixa de pedestres: listras ao longo da via, atravessando a largura toda.
		auto Zebra = [&](double At)
		{
			const double Start = FMath::Clamp(At - 1.5, From, To);
			const double End = FMath::Clamp(At + 1.5, From, To);
			if (End - Start < 0.5)
			{
				return;
			}
			for (double Off = -Width * 0.5 + 0.6; Off < Width * 0.5 - 0.3; Off += 1.1)
			{
				Ribbon(OffsetLine(Edge.Points, Off), Start, End, 0.55, 0.01, Visual.CrossingColor);
			}
		};
		if (Edge.bCrossA)
		{
			Zebra(From + 2.0);
		}
		if (Edge.bCrossB)
		{
			Zebra(To - 2.0);
		}
		for (const double Along : Edge.MidCrossings)
		{
			Zebra(Along);
		}
	}
}

namespace QuadraRoadMesh
{
	void AppendRibbon(FQuadraMeshData& Out, const TArray<FVector2D>& Points, double From, double To, double WidthM, double HeightM, const FLinearColor& Color)
	{
		AppendRibbonOn(Out, Points, From, To, WidthM, HeightM, Color, [](const FVector2D&, double) { return 0.0; }, 0.0);
	}

	void AppendRibbonOn(FQuadraMeshData& Out, const TArray<FVector2D>& Points, double From, double To, double WidthM, double LiftM, const FLinearColor& Color,
		FHeightAlong Height, double StepM, double ShiftM)
	{
		if (Points.Num() < 2 || To - From <= KINDA_SMALL_NUMBER)
		{
			return;
		}
		// Onde cortar a faixa: as pontas pedidas, cada vértice da polilinha entre elas e, no relevo, a cada passo.
		struct FSample
		{
			double S;
			FVector2D Point;
			FVector2D Side;
			double Miter;
		};
		TArray<FSample> Samples;
		auto AddAt = [&Samples, &Points](double S)
		{
			const RoadGeometry::FPolylinePoint P = RoadGeometry::PointAt(Points, S);
			Samples.Add({ S, P.Point, FVector2D(-P.Tangent.Y, P.Tangent.X), 1.0 });
		};

		AddAt(From);
		double Walked = 0.0;
		for (int32 i = 1; i < Points.Num(); ++i)
		{
			const double SegmentStart = Walked;
			Walked += FVector2D::Distance(Points[i - 1], Points[i]);
			if (StepM > 0.0)
			{
				const double FirstStep = FMath::Max(From, SegmentStart);
				for (double S = (FMath::FloorToDouble(FirstStep / StepM) + 1.0) * StepM; S < FMath::Min(Walked, To) - 0.05; S += StepM)
				{
					AddAt(S);
				}
			}
			if (i == Points.Num() - 1 || Walked <= From || Walked >= To)
			{
				continue;
			}
			const FVector2D In = (Points[i] - Points[i - 1]).GetSafeNormal();
			const FVector2D OutDir = (Points[i + 1] - Points[i]).GetSafeNormal();
			const FVector2D Average = (In + OutDir).GetSafeNormal();
			const double Cos = FVector2D::DotProduct(Average, In);
			Samples.Add({ Walked, Points[i], FVector2D(-Average.Y, Average.X), FMath::Min(MaxMiter, Cos > KINDA_SMALL_NUMBER ? 1.0 / Cos : MaxMiter) });
		}
		AddAt(To);
		Samples.StableSort([](const FSample& L, const FSample& R) { return L.S < R.S; });

		const double Half = WidthM * 0.5;
		const int32 First = Out.Vertices.Num();
		int32 Kept = 0;
		double LastS = -1.0;
		for (const FSample& S : Samples)
		{
			if (Kept > 0 && S.S - LastS < 0.05)
			{
				continue;
			}
			const double Z = Height(S.Point, S.S) + LiftM;
			AddVertex(Out, S.Point + S.Side * (ShiftM + Half) * S.Miter, Z, Color);
			AddVertex(Out, S.Point + S.Side * (ShiftM - Half) * S.Miter, Z, Color);
			LastS = S.S;
			++Kept;
		}
		for (int32 i = 0; i + 1 < Kept; ++i)
		{
			const int32 L0 = First + i * 2;
			const int32 R0 = L0 + 1;
			const int32 L1 = L0 + 2;
			const int32 R1 = L0 + 3;
			// Ordem anti-horária vista de cima: a face fica de frente para a câmera e a normal para cima vale.
			Out.Triangles.Append({ L0, L1, R0, R0, L1, R1 });
		}
	}

	/** Aterro e ponte de um trecho: paredes nas bordas onde o tabuleiro fica acima do chão, fundo e pilares na ponte. */
	void AppendRelief(FQuadraMeshData& Out, const FRoadEdge& Edge, double From, double To, double HalfM, const FRoadProfile& Profile, const FTerrain& Terrain,
		const FQuadraVisualConfig& Visual)
	{
		// Parede só onde o chão fica mais baixo que isto embaixo da borda: o resto o terreno rebaixado cobre.
		constexpr double MinVisibleFillM = 0.25;
		const double Step = Profile.Samples.Num() > 1 ? FMath::Max(1.0, Profile.Samples[1].S - Profile.Samples[0].S) : 4.0;
		const double Top = Visual.RoadHeightM;
		struct FEdgeSample
		{
			FVector2D Left, Right;
			double Deck, LeftGround, RightGround;
			bool bBridge;
		};
		TArray<FEdgeSample> Row;
		for (double S = From; ; S += Step)
		{
			const double At = FMath::Min(S, To);
			const RoadGeometry::FPolylinePoint P = RoadGeometry::PointAt(Edge.Points, At);
			const FVector2D Side(-P.Tangent.Y, P.Tangent.X);
			FEdgeSample E;
			E.Left = P.Point + Side * HalfM;
			E.Right = P.Point - Side * HalfM;
			E.Deck = Profile.DeckAt(At);
			E.LeftGround = Terrain.HeightAt(E.Left);
			E.RightGround = Terrain.HeightAt(E.Right);
			E.bBridge = Profile.IsBridgeAt(At);
			Row.Add(E);
			if (At >= To)
			{
				break;
			}
		}
		for (int32 i = 0; i + 1 < Row.Num(); ++i)
		{
			const FEdgeSample& A = Row[i];
			const FEdgeSample& B = Row[i + 1];
			const bool bBridge = A.bBridge && B.bBridge;
			const FLinearColor& Color = bBridge ? Visual.BridgeColor : Visual.EmbankmentColor;
			auto Bottom = [&](double Deck, double Ground)
			{
				return bBridge ? Deck - Visual.BridgeThicknessM : FMath::Min(Deck - MinVisibleFillM, Ground - MinVisibleFillM);
			};
			if (bBridge || A.Deck - A.LeftGround > MinVisibleFillM || B.Deck - B.LeftGround > MinVisibleFillM)
			{
				AddWall(Out, A.Left, B.Left, A.Deck + Top, Bottom(A.Deck, A.LeftGround), B.Deck + Top, Bottom(B.Deck, B.LeftGround), Color);
			}
			if (bBridge || A.Deck - A.RightGround > MinVisibleFillM || B.Deck - B.RightGround > MinVisibleFillM)
			{
				AddWall(Out, A.Right, B.Right, A.Deck + Top, Bottom(A.Deck, A.RightGround), B.Deck + Top, Bottom(B.Deck, B.RightGround), Color);
			}
			if (bBridge)
			{
				// Fundo do tabuleiro, virado para baixo.
				const int32 First = Out.Vertices.Num();
				AddVertex(Out, A.Left, A.Deck - Visual.BridgeThicknessM, Color, FVector::DownVector);
				AddVertex(Out, A.Right, A.Deck - Visual.BridgeThicknessM, Color, FVector::DownVector);
				AddVertex(Out, B.Left, B.Deck - Visual.BridgeThicknessM, Color, FVector::DownVector);
				AddVertex(Out, B.Right, B.Deck - Visual.BridgeThicknessM, Color, FVector::DownVector);
				Out.Triangles.Append({ First, First + 1, First + 2, First + 1, First + 3, First + 2 });
			}
		}
		// Pilares a cada tanto, longe das cabeceiras, do fundo do rio ou do vale até o tabuleiro.
		const double Every = Visual.PillarEveryM;
		const double Clear = Visual.PillarWidthM * 2.0;
		for (double S = FMath::CeilToDouble(From / Every) * Every; S <= To; S += Every)
		{
			if (!Profile.IsBridgeAt(S) || !Profile.IsBridgeAt(S - Clear) || !Profile.IsBridgeAt(S + Clear))
			{
				continue;
			}
			const RoadGeometry::FPolylinePoint P = RoadGeometry::PointAt(Edge.Points, S);
			const double Deck = Profile.DeckAt(S) - Visual.BridgeThicknessM;
			const double Ground = Terrain.HeightAt(P.Point) - 1.0;
			if (Deck - Ground > 0.5)
			{
				AddPillar(Out, P.Point, P.Tangent, Visual.PillarWidthM * 0.5, Ground, Deck, Visual.BridgeColor);
			}
		}
	}

	double TrimAt(const FRoadGraph& Graph, const FRoadsConfig& Roads, FRoadNodeId NodeId)
	{
		return RoadJunction::TrimAt(Graph, Roads, NodeId);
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
		const TFunction<bool(FRoadEdgeId, FLinearColor&)>* EdgeColor, const FQuadraRoadRelief* Relief)
	{
		const bool bRelief = Relief && Relief->IsActive();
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
			const FRoadProfile* Profile = bRelief ? Relief->Profile(EdgeId) : nullptr;
			if (!Profile)
			{
				AppendRibbon(Out, Edge.Points, From, To, HalfWidthOf(Roads, Edge.Type) * 2.0, Visual.RoadHeightM, Color);
				AppendMarkings(Out, Edge, Roads, Visual, From, To, [](const FVector2D&, double) { return 0.0; }, 0.0);
				AppendSidewalks(Out, Edge, Roads, Visual, From, To, [](const FVector2D&, double) { return 0.0; }, 0.0);
				continue;
			}
			const double Step = Roads.Rules.ProfileSampleM;
			auto Deck = [Profile](const FVector2D&, double S) { return Profile->DeckAt(S); };
			AppendRibbonOn(Out, Edge.Points, From, To, HalfWidthOf(Roads, Edge.Type) * 2.0, Visual.RoadHeightM, Color, Deck, Step);
			AppendMarkings(Out, Edge, Roads, Visual, From, To, Deck, Step);
			AppendSidewalks(Out, Edge, Roads, Visual, From, To, Deck, Step);
			AppendRelief(Out, Edge, From, To, HalfWidthOf(Roads, Edge.Type), *Profile, *Relief->Terrain, Visual);
		}

		TArray<FRoadNodeId> Nodes;
		Graph.QueryNodes(Box, Nodes);
		for (const FRoadNodeId NodeId : Nodes)
		{
			if (ChunkOf(Graph.GetNode(NodeId).Position, ChunkM) == Chunk)
			{
				AppendJunction(Out, Graph, Roads, Visual, NodeId, Relief);
			}
		}
	}
}

bool FQuadraRoadRelief::IsActive() const
{
	return Terrain && Terrain->IsReady() && !Terrain->IsFlat() && Profile;
}
