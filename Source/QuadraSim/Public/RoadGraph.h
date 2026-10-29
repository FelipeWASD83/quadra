#pragma once

#include "CoreMinimal.h"

/** Id com geração: depois de demolido, um id velho nunca aponta para outra estrada. */
struct FRoadNodeId
{
	int32 Index = INDEX_NONE;
	uint32 Generation = 0;

	bool IsSet() const { return Index != INDEX_NONE; }
	bool operator==(const FRoadNodeId& Other) const { return Index == Other.Index && Generation == Other.Generation; }
	friend FArchive& operator<<(FArchive& Ar, FRoadNodeId& Id) { Ar << Id.Index; Ar << Id.Generation; return Ar; }
	bool operator!=(const FRoadNodeId& Other) const { return !(*this == Other); }
	friend uint32 GetTypeHash(const FRoadNodeId& Id) { return HashCombine(::GetTypeHash(Id.Index), ::GetTypeHash(Id.Generation)); }
};

struct FRoadEdgeId
{
	int32 Index = INDEX_NONE;
	uint32 Generation = 0;

	bool IsSet() const { return Index != INDEX_NONE; }
	bool operator==(const FRoadEdgeId& Other) const { return Index == Other.Index && Generation == Other.Generation; }
	friend FArchive& operator<<(FArchive& Ar, FRoadEdgeId& Id) { Ar << Id.Index; Ar << Id.Generation; return Ar; }
	bool operator!=(const FRoadEdgeId& Other) const { return !(*this == Other); }
	friend uint32 GetTypeHash(const FRoadEdgeId& Id) { return HashCombine(::GetTypeHash(Id.Index), ::GetTypeHash(Id.Generation)); }
};

struct FRoadNode
{
	FVector2D Position = FVector2D::ZeroVector;
	TArray<FRoadEdgeId> Edges;
	uint32 Generation = 0;
	bool bAlive = false;
};

struct FRoadEdge
{
	FRoadNodeId A;
	FRoadNodeId B;
	int32 Type = 0;
	bool bCurved = false;
	FVector2D Control = FVector2D::ZeroVector;
	/** De A para B. Reta = dois pontos; curva = amostras da Bézier uniformes em T. */
	TArray<FVector2D> Points;
	double Length = 0.0;
	FBox2D Bounds = FBox2D(ForceInit);
	uint32 Generation = 0;
	bool bAlive = false;
};

/** Área que mudou numa versão do grafo; a apresentação refaz o que estiver nela. */
struct FRoadChange
{
	int64 Version = 0;
	FBox2D Area = FBox2D(ForceInit);
};

/**
 * Grafo de estradas, a fonte da verdade: nós (cruzamentos e pontas) e
 * arestas (trechos). Não valida regra de colocação (isso é do FRoadPlanner);
 * só mantém o grafo coerente, o índice espacial e o registro de mudanças.
 */
class QUADRASIM_API FRoadGraph
{
public:
	void Reset(double InIndexCellM, double InCurveSampleM);
	void SetCurveSample(double InCurveSampleM) { CurveSampleM = InCurveSampleM; }

	FRoadNodeId AddNode(const FVector2D& Position);
	/** Control != nullptr faz a aresta ser uma Bézier quadrática. */
	FRoadEdgeId AddEdge(FRoadNodeId A, FRoadNodeId B, int32 Type, const FVector2D* Control = nullptr);
	/** Corta a aresta a Along metros de A e devolve o nó novo no meio (curva vira duas curvas). */
	FRoadNodeId SplitEdge(FRoadEdgeId Edge, double Along);
	/**
	 * Remove a aresta. Nó que fica sem aresta some; nó que fica entre duas retas
	 * do mesmo tipo e alinhadas vira uma reta só.
	 */
	void RemoveEdge(FRoadEdgeId Edge);

	bool IsAlive(FRoadNodeId Id) const { return Nodes.IsValidIndex(Id.Index) && Nodes[Id.Index].bAlive && Nodes[Id.Index].Generation == Id.Generation; }
	bool IsAlive(FRoadEdgeId Id) const { return Edges.IsValidIndex(Id.Index) && Edges[Id.Index].bAlive && Edges[Id.Index].Generation == Id.Generation; }
	const FRoadNode& GetNode(FRoadNodeId Id) const { return Nodes[Id.Index]; }
	const FRoadEdge& GetEdge(FRoadEdgeId Id) const { return Edges[Id.Index]; }
	FRoadNodeId OtherEnd(FRoadEdgeId Edge, FRoadNodeId From) const;
	/** Direção saindo do nó para dentro da aresta. */
	FVector2D DirectionFrom(FRoadEdgeId Edge, FRoadNodeId From) const;
	/** Reta entre os dois nós (curva não conta: reta e curva podem ligar o mesmo par). */
	FRoadEdgeId FindStraightBetween(FRoadNodeId A, FRoadNodeId B) const;

	void QueryEdges(const FBox2D& Area, TArray<FRoadEdgeId>& Out) const;
	void QueryNodes(const FBox2D& Area, TArray<FRoadNodeId>& Out) const;
	FRoadNodeId FindNearestNode(const FVector2D& Point, double MaxDistance) const;
	/** Aresta mais perto do ponto, até MaxDistance; diz onde no comprimento dela e a que distância. */
	FRoadEdgeId FindNearestEdge(const FVector2D& Point, double MaxDistance, double* OutAlong = nullptr, double* OutDistance = nullptr) const;

	int32 NumNodes() const { return AliveNodes; }
	int32 NumEdges() const { return AliveEdges; }
	double TotalLength() const;

	template <typename TFunc>
	void ForEachNode(TFunc&& Func) const
	{
		for (int32 i = 0; i < Nodes.Num(); ++i)
		{
			if (Nodes[i].bAlive)
			{
				Func(FRoadNodeId{ i, Nodes[i].Generation }, Nodes[i]);
			}
		}
	}

	template <typename TFunc>
	void ForEachEdge(TFunc&& Func) const
	{
		for (int32 i = 0; i < Edges.Num(); ++i)
		{
			if (Edges[i].bAlive)
			{
				Func(FRoadEdgeId{ i, Edges[i].Generation }, Edges[i]);
			}
		}
	}

	/** Sobe a cada mudança. Quem desenha guarda a última versão que viu. */
	int64 GetVersion() const { return Version; }
	/** Mudanças mais novas que SinceVersion; false se o registro já não alcança (aí refaz tudo). */
	bool GetChangesSince(int64 SinceVersion, TArray<FBox2D>& OutAreas) const;

	/**
	 * Confere as invariantes: aresta aponta para nó vivo e o nó aponta de volta,
	 * nada solto, nada duplicado, nenhum cruzamento sem nó, comprimentos e
	 * índice espacial certos. Lista vazia = grafo são.
	 */
	TArray<FString> Validate(double MinEdgeLength) const;

	/** Usado pelo hash de estado (determinismo); o save completo é do M7. */
	void WriteState(FArchive& Ar) const;
	/** Save (M7): grava e lê o estado inteiro; o que é calculado a partir do resto é refeito na leitura. */
	void SerializeSave(FArchive& Ar);

private:
	FIntPoint CellOf(const FVector2D& Point) const;
	void IndexEdge(FRoadEdgeId Id, bool bAdd);
	void IndexNode(FRoadNodeId Id, bool bAdd);
	void RemoveNodeIfEmpty(FRoadNodeId Id);
	void TryMergeAt(FRoadNodeId Id);
	void MarkChanged(const FBox2D& Area);
	void MarkNodeChanged(FRoadNodeId Id);
	void BuildGeometry(FRoadEdge& Edge) const;

	TArray<FRoadNode> Nodes;
	TArray<FRoadEdge> Edges;
	TArray<int32> FreeNodes;
	TArray<int32> FreeEdges;
	int32 AliveNodes = 0;
	int32 AliveEdges = 0;

	double IndexCellM = 64.0;
	double CurveSampleM = 4.0;
	TMap<FIntPoint, TArray<FRoadEdgeId>> EdgeCells;
	TMap<FIntPoint, TArray<FRoadNodeId>> NodeCells;

	int64 Version = 0;
	TArray<FRoadChange> Changes;
};
