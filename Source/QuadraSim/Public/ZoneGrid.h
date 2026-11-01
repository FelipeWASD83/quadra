#pragma once

#include "CoreMinimal.h"

class FTerrain;
class FLandPlots;
#include "AreaChangeLog.h"
#include "RoadGraph.h"

struct FCityData;

/**
 * Uma célula de zona: um quadrado do tamanho da célula da grade, de frente
 * para um trecho de estrada, numa coluna ao longo dele e numa profundidade
 * (0 = encostada na estrada). Não é a grade do mundo: segue a estrada,
 * inclusive em curva.
 */
struct FZoneCell
{
	FVector2D Center = FVector2D::ZeroVector;
	/** Ao longo da estrada. */
	FVector2D Forward = FVector2D(1.0, 0.0);
	/** Para longe da estrada. */
	FVector2D Right = FVector2D(0.0, 1.0);
	FRoadEdgeId Edge;
	int8 Side = 1;
	int32 Column = 0;
	int32 Depth = 0;
	/** Índice no zonas.json; INDEX_NONE = sem zona. */
	int32 Zone = INDEX_NONE;
	int32 Building = INDEX_NONE;
	bool bAlive = false;
};

/** Célula que sumiu numa refação: o que ela tinha, para passar para a célula nova no mesmo lugar. */
struct FRemovedZoneCell
{
	FVector2D Center = FVector2D::ZeroVector;
	int32 Zone = INDEX_NONE;
	int32 Building = INDEX_NONE;
};

/**
 * As células de zona dos dois lados de cada trecho, até a profundidade do
 * zonas.json. Ficam onde não encostam em estrada nem em outra célula (a mais
 * antiga fica). Seguem o grafo: onde ele muda, as faixas são refeitas e a zona
 * pintada passa para a célula nova que caiu no mesmo lugar.
 */
class QUADRASIM_API FZoneGrid
{
public:
	void Reset(double InCellSizeM);

	/**
	 * Refaz as faixas onde o grafo mudou desde a última chamada. Devolve as
	 * células que sumiram (os prédios usam para se religar ou sumir).
	 */
	void SyncWithRoads(const FRoadGraph& Roads, const FCityData& Data, TArray<FRemovedZoneCell>& OutRemoved);

	bool IsAlive(int32 Cell) const { return Cells.IsValidIndex(Cell) && Cells[Cell].bAlive; }
	const FZoneCell& GetCell(int32 Cell) const { return Cells[Cell]; }
	int32 NumCells() const { return AliveCells; }
	int32 CountZoned(int32 Zone) const { const int32* Count = ZoneCounts.Find(Zone); return Count ? *Count : 0; }
	double GetCellSize() const { return CellSizeM; }

	template <typename TFunc>
	void ForEachCell(TFunc&& Func) const
	{
		for (int32 i = 0; i < Cells.Num(); ++i)
		{
			if (Cells[i].bAlive)
			{
				Func(i, Cells[i]);
			}
		}
	}

	int32 FindCell(FRoadEdgeId Edge, int8 Side, int32 Column, int32 Depth) const;
	/** Células cujo centro está na área. */
	void QueryCells(const FBox2D& Area, TArray<int32>& Out) const;
	/** Célula viva com o centro a até Tolerance metros do ponto. */
	int32 FindCellAt(const FVector2D& Point, double Tolerance) const;
	/** Célula que contém o ponto (quadrado dela). */
	int32 FindCellContaining(const FVector2D& Point) const;

	void SetZone(int32 Cell, int32 Zone);
	void SetBuilding(int32 Cell, int32 Building);

	const FAreaChangeLog& GetChanges() const { return Changes; }

	/** Células vivas sem trecho vivo, encostando em estrada, sobrepostas ou com buraco na profundidade. */
	TArray<FString> Validate(const FRoadGraph& Roads, const FCityData& Data) const;
	void WriteState(FArchive& Ar) const;
	/** Save (M7): grava e lê o estado inteiro; o que é calculado a partir do resto é refeito na leitura. */
	void SerializeSave(FArchive& Ar);
	/** Depois de ler um save: as faixas já estão em dia com o grafo lido, não há o que refazer. */
	void MarkSyncedWith(const FRoadGraph& Roads) { RoadVersionSeen = Roads.GetVersion(); }
	/** A próxima sincronia refaz todas as faixas (a profundidade máxima mudou numa recarga). */
	void ForceFullSync() { RoadVersionSeen = -1; }
	/** O terreno da simulação: célula na água ou íngreme demais não nasce. */
	void SetTerrain(const FTerrain* InTerrain) { Terrain = InTerrain; }
	/** Os terrenos da simulação (M8): célula fora do que é do jogador não nasce. */
	void SetPlots(const FLandPlots* InPlots) { Plots = InPlots; }
	/** A célula cabe no relevo (seca e com inclinação até a máxima do zonas.json) e num terreno do jogador. */
	bool FitsTerrain(const FZoneCell& Cell, const FCityData& Data) const;

	/** Os quatro cantos da célula, para desenhar e para conferir sobreposição. */
	void GetCorners(int32 Cell, FVector2D OutCorners[4]) const;

private:
	struct FKey
	{
		FRoadEdgeId Edge;
		int8 Side = 1;
		int32 Column = 0;
		int32 Depth = 0;
		bool operator==(const FKey& Other) const { return Edge == Other.Edge && Side == Other.Side && Column == Other.Column && Depth == Other.Depth; }
		friend FArchive& operator<<(FArchive& Ar, FKey& Key) { Ar << Key.Edge; Ar << Key.Side; Ar << Key.Column; Ar << Key.Depth; return Ar; }
		friend uint32 GetTypeHash(const FKey& Key)
		{
			return HashCombine(HashCombine(GetTypeHash(Key.Edge), ::GetTypeHash(Key.Side)), HashCombine(::GetTypeHash(Key.Column), ::GetTypeHash(Key.Depth)));
		}
	};

	FIntPoint BucketOf(const FVector2D& Point) const;
	int32 AddCell(const FZoneCell& Cell);
	void RemoveCell(int32 Cell, TArray<FRemovedZoneCell>& OutRemoved);
	bool OverlapsRoad(const FZoneCell& Cell, const FRoadGraph& Roads, const FCityData& Data) const;
	bool OverlapsCell(const FZoneCell& Cell, int32 IgnoreCell = INDEX_NONE) const;
	/** As células que encostam nesta (o mesmo teste do OverlapsCell). */
	void OverlappingCells(const FZoneCell& Cell, TArray<int32>& Out) const;
	/**
	 * A célula mais rasa (mais perto da rua dela) ganha da mais funda e vazia de outra rua: tira a funda e as de
	 * trás dela na mesma coluna, e a zona passa para a nova. Cada pedaço do quarteirão fica com a rua mais perto.
	 * Sem isso, numa grade montada rua a rua, a rua feita depois das transversais ficava sem lote no meio do
	 * quarteirão. Não mexe em célula com prédio, nem em célula de fundo igual ou menor. bForBuilding: a célula
	 * nova está no lugar de uma que tinha prédio (refeita nesta sincronia), e ganha de qualquer fundo.
	 */
	bool TakeFromDeeper(FZoneCell& Cell, bool bForBuilding);
	void BuildStrip(FRoadEdgeId Edge, const FRoadGraph& Roads, const FCityData& Data, const TMap<FIntPoint, TArray<int32>>& RemovedIndex, const TArray<FRemovedZoneCell>& Removed);
	FBox2D CellBounds(const FZoneCell& Cell) const;

	double CellSizeM = 8.0;
	TArray<FZoneCell> Cells;
	TArray<int32> FreeCells;
	int32 AliveCells = 0;
	TMap<FIntPoint, TArray<int32>> Buckets;
	TMap<FKey, int32> ByKey;
	TMap<FRoadEdgeId, TArray<int32>> ByEdge;
	/** Trecho que mudou de largura (ciclo 12): as células dele saem deslocadas na profundidade, e a zona passa adiante. */
	TMap<FRoadEdgeId, double> PendingShift;
public:
	void ShiftOnNextSync(FRoadEdgeId Edge, double DeltaM) { PendingShift.Add(Edge, DeltaM); }
private:
	/** Células refeitas nesta sincronia no lugar de uma que tinha prédio: o prédio ainda vai voltar para elas, ninguém toma. */
	TSet<int32> KeepCells;
	int64 RoadVersionSeen = -1;
	const FTerrain* Terrain = nullptr;
	const FLandPlots* Plots = nullptr;
	/** Células por zona, mantidas a cada mudança (o painel do F3 lê todo quadro). */
	TMap<int32, int32> ZoneCounts;
	FAreaChangeLog Changes;
};
