#pragma once

#include "CoreMinimal.h"
#include "RoadGraph.h"

struct FRoadsConfig;
struct FQuadraVisualConfig;

/** Malha pronta para o ProceduralMeshComponent, já em unidades da Unreal. */
struct FQuadraMeshData
{
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FLinearColor> Colors;

	void Reset()
	{
		Vertices.Reset();
		Triangles.Reset();
		Normals.Reset();
		Colors.Reset();
	}
	bool IsEmpty() const { return Triangles.Num() == 0; }
};

/**
 * Gera a malha das estradas a partir do grafo. Cada trecho é uma faixa ao
 * longo da polilinha dele, recuada nas pontas onde há cruzamento; cada
 * cruzamento é um polígono que fecha o buraco do recuo. O mapa é dividido em
 * pedaços: o trecho pertence ao pedaço do ponto do meio, o cruzamento ao
 * pedaço do nó.
 */
namespace QuadraRoadMesh
{
	/** Faixa de largura total WidthM entre From e To metros ao longo da polilinha. */
	void AppendRibbon(FQuadraMeshData& Out, const TArray<FVector2D>& Points, double From, double To, double WidthM, double HeightM, const FLinearColor& Color);
	/** Quanto os trechos recuam no nó para o cruzamento caber. */
	double TrimAt(const FRoadGraph& Graph, const FRoadsConfig& Roads, FRoadNodeId Node);
	FIntPoint ChunkOf(const FVector2D& PointM, double ChunkM);
	FBox2D ChunkBounds(const FIntPoint& Chunk, double ChunkM);
	/** EdgeColor, quando passado, pinta o trecho com outra cor (mapa de trânsito); devolve false para usar a do tipo. */
	void BuildChunk(const FRoadGraph& Graph, const FRoadsConfig& Roads, const FQuadraVisualConfig& Visual, const FIntPoint& Chunk, FQuadraMeshData& Out,
		const TFunction<bool(FRoadEdgeId, FLinearColor&)>* EdgeColor = nullptr);
}
