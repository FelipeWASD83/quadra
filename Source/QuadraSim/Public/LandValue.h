#pragma once

#include "CoreMinimal.h"
#include "CityData.h"

class FBuildingSet;
struct FBuilding;

/**
 * Grade grossa (valor_terreno.json, 64 m) com a poluição e o valor do
 * terreno, e a troca de nível dos prédios. A poluição acumula: a indústria
 * emite por dia, decai e espalha para os quatro vizinhos. O valor é recalculado:
 * base, mais cada serviço que cobre o lugar, menos a poluição.
 */
class QUADRASIM_API FLandValueGrid
{
public:
	void Reset(const FCityData& Data);
	/** Recarga de dados: a grade só recomeça se o tamanho mudou. */
	void OnDataChanged(const FCityData& Data);

	/**
	 * O dia: emissão, decaimento e espalhamento da poluição, valor de cada
	 * célula e de cada prédio, e os prazos de subir e descer de nível.
	 * Devolve quantos prédios mudaram de nível.
	 */
	int32 DailyUpdate(FBuildingSet& Buildings, const FCityData& Data, double EmissionScale = 1.0);
	/** Só o valor (depois de construir ou demolir um serviço), sem passar o dia. */
	void RefreshValues(FBuildingSet& Buildings, const FCityData& Data);
	/** Só a grade do mapa (valor, cobertura, energia por célula); o valor de cada prédio fica como está. */
	void RefreshGrid(const FBuildingSet& Buildings, const FCityData& Data) { ComputeGrid(Buildings, Data); }

	/** As duas partes da poluição do dia, separadas para os testes. */
	void AddPollution(int32 Cell, double Amount);
	void DecayAndSpread(const FCityData& Data);

	/** Valor do terreno de um prédio: base, serviços que o cobrem de verdade, poluição do lugar. */
	double BuildingValue(const FBuilding& Building, const FCityData& Data) const;

	int32 GetSize() const { return Size; }
	double GetCellM() const { return CellM; }
	FVector2D GetOrigin() const { return Origin; }
	int32 CellOf(const FVector2D& PointM) const;
	FVector2D CellCenter(int32 Cell) const;
	int32 CellIndex(int32 X, int32 Y) const { return Y * Size + X; }

	double GetPollution(int32 Cell) const { return Pollution.IsValidIndex(Cell) ? Pollution[Cell] : 0.0; }
	double GetValue(int32 Cell) const { return Value.IsValidIndex(Cell) ? Value[Cell] : 0.0; }
	/** Um bit por serviço de raio cujo alcance chega ao centro da célula. */
	uint8 GetCoverage(int32 Cell) const { return Coverage.IsValidIndex(Cell) ? Coverage[Cell] : 0; }
	/** Fração dos prédios da célula com energia (ou água); negativo = célula sem prédio. */
	float GetPowerShare(int32 Cell) const { return PowerShare.IsValidIndex(Cell) ? PowerShare[Cell] : -1.f; }
	float GetWaterShare(int32 Cell) const { return WaterShare.IsValidIndex(Cell) ? WaterShare[Cell] : -1.f; }
	double PollutionAt(const FVector2D& PointM) const { return GetPollution(CellOf(PointM)); }
	double ValueAt(const FVector2D& PointM) const { return GetValue(CellOf(PointM)); }
	double GetMaxPollution() const;

	int64 GetLevelUps() const { return LevelUps; }
	int64 GetLevelDowns() const { return LevelDowns; }
	/** Sobe a cada recálculo; quem desenha os mapas refaz a textura quando muda. */
	int64 GetVersion() const { return Version; }

	void WriteState(FArchive& Ar) const;
	/** Save (M7): grava e lê o estado inteiro; o que é calculado a partir do resto é refeito na leitura. */
	void SerializeSave(FArchive& Ar);

private:
	void ComputeGrid(const FBuildingSet& Buildings, const FCityData& Data);

	int32 Size = 0;
	double CellM = 64.0;
	FVector2D Origin = FVector2D::ZeroVector;
	TArray<double> Pollution;
	TArray<double> Value;
	TArray<uint8> Coverage;
	TArray<float> PowerShare;
	TArray<float> WaterShare;
	int64 LevelUps = 0;
	int64 LevelDowns = 0;
	int64 Version = 0;
};
