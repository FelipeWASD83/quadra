#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CityData.h"
#include "QuadraConfig.h"
#include "QuadraRoadMesh.h"
#include "RoadGraph.h"

BEGIN_DEFINE_SPEC(FQuadraRoadMeshSpec, "Quadra.Jogo.RoadMesh",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
	FRoadGraph Graph;
	FRoadsConfig Roads;
	FQuadraVisualConfig Visual;

	FRoadNodeId Node(double X, double Y)
	{
		return Graph.AddNode(FVector2D(X, Y));
	}

	FQuadraMeshData BuildAround(const FVector2D& PointM)
	{
		// Junta os quatro pedaços em volta do ponto: o dono de cada parte depende de onde cai o meio.
		FQuadraMeshData All;
		for (int32 X = -1; X <= 0; ++X)
		{
			for (int32 Y = -1; Y <= 0; ++Y)
			{
				FQuadraMeshData Part;
				QuadraRoadMesh::BuildChunk(Graph, Roads, Visual, QuadraRoadMesh::ChunkOf(PointM, Visual.RoadChunkM) + FIntPoint(X, Y), Part);
				const int32 Offset = All.Vertices.Num();
				All.Vertices.Append(Part.Vertices);
				All.Normals.Append(Part.Normals);
				All.Colors.Append(Part.Colors);
				for (const int32 Index : Part.Triangles)
				{
					All.Triangles.Add(Index + Offset);
				}
			}
		}
		return All;
	}
END_DEFINE_SPEC(FQuadraRoadMeshSpec)

void FQuadraRoadMeshSpec::Define()
{
	BeforeEach([this]()
	{
		Graph.Reset(64.0, 4.0);
		Roads = FRoadsConfig();
		FRoadType Street;
		Street.Id = TEXT("rua");
		Street.WidthM = 8.0;
		Roads.Types.Add(Street);
		Visual = FQuadraVisualConfig();
		Visual.RoadColors.Add(TEXT("rua"), FLinearColor::Gray);
		Visual.RoadLine = FLinearColor::White;
		Visual.RoadChunkM = 256.0;
	});

	It(TEXT("cruzamento em X vira faixas e um polígono, sem índice ou número quebrado"), [this]()
	{
		const FRoadNodeId Center = Node(0, 0);
		for (const FVector2D& End : { FVector2D(80, 0), FVector2D(-80, 0), FVector2D(0, 80), FVector2D(0, -80) })
		{
			Graph.AddEdge(Center, Node(End.X, End.Y), 0);
		}
		const FQuadraMeshData Mesh = BuildAround(FVector2D(0, 0));
		TestTrue(TEXT("tem triângulos"), Mesh.Triangles.Num() > 0);
		TestEqual(TEXT("triângulos completos"), Mesh.Triangles.Num() % 3, 0);
		TestEqual(TEXT("uma normal por vértice"), Mesh.Normals.Num(), Mesh.Vertices.Num());
		TestEqual(TEXT("uma cor por vértice"), Mesh.Colors.Num(), Mesh.Vertices.Num());
		bool bIndicesOk = true;
		for (const int32 Index : Mesh.Triangles)
		{
			bIndicesOk &= Index >= 0 && Index < Mesh.Vertices.Num();
		}
		TestTrue(TEXT("índices dentro da malha"), bIndicesOk);
		bool bFinite = true;
		for (const FVector& V : Mesh.Vertices)
		{
			bFinite &= !V.ContainsNaN() && FMath::Abs(V.X) < 1e7 && FMath::Abs(V.Y) < 1e7;
		}
		TestTrue(TEXT("vértices finitos"), bFinite);
	});

	It(TEXT("recuo no nó: X e T recuam meia largura, reta e ponta não recuam"), [this]()
	{
		const FRoadNodeId Center = Node(0, 0);
		Graph.AddEdge(Center, Node(80, 0), 0);
		Graph.AddEdge(Center, Node(-80, 0), 0);
		TestEqual(TEXT("reta passando pelo nó"), QuadraRoadMesh::TrimAt(Graph, Roads, Center), 0.0, 0.001);
		Graph.AddEdge(Center, Node(0, 80), 0);
		TestEqual(TEXT("T"), QuadraRoadMesh::TrimAt(Graph, Roads, Center), 4.0, 0.001);
		Graph.AddEdge(Center, Node(0, -80), 0);
		TestEqual(TEXT("X"), QuadraRoadMesh::TrimAt(Graph, Roads, Center), 4.0, 0.001);
		TestEqual(TEXT("ponta solta"), QuadraRoadMesh::TrimAt(Graph, Roads, Graph.FindNearestNode(FVector2D(80, 0), 0.1)), 0.0, 0.001);
	});

	It(TEXT("cada parte é desenhada por um pedaço só"), [this]()
	{
		// Estrada longa atravessando vários pedaços: a soma dos pedaços dá uma faixa só, não várias repetidas.
		Graph.AddEdge(Node(-600, 10), Node(600, 10), 0);
		int32 ChunksWithMesh = 0;
		for (int32 X = -4; X <= 4; ++X)
		{
			FQuadraMeshData Part;
			QuadraRoadMesh::BuildChunk(Graph, Roads, Visual, FIntPoint(X, 0), Part);
			ChunksWithMesh += Part.IsEmpty() ? 0 : 1;
		}
		TestEqual(TEXT("só o pedaço do meio da estrada desenha"), ChunksWithMesh, 1);
	});

	It(TEXT("pedaço sem estrada fica vazio"), [this]()
	{
		Graph.AddEdge(Node(0, 0), Node(80, 0), 0);
		FQuadraMeshData Part;
		QuadraRoadMesh::BuildChunk(Graph, Roads, Visual, FIntPoint(10, 10), Part);
		TestTrue(TEXT("vazio"), Part.IsEmpty());
	});
}

#endif
