#pragma once

#include "CoreMinimal.h"
#include "CityData.h"

class FBuildingSet;
class FZoneGrid;
struct FBuilding;

/** O que a cidade diz para a troca de nível do dia (M14); sem isso, vale o de antes do M14 (no mesmo lugar). */
struct FLevelRules
{
	/** Com a grade, o prédio que muda de tamanho reconstrói num lote novo; sem ela, só troca no mesmo tamanho. */
	FZoneGrid* Zones = nullptr;
	/** Nível mais alto que o marco da cidade deixa. */
	int32 MaxLevel = 5;
	/** Demanda de moradia de cada classe: moradia só sobe com a demanda da classe dela acima de zero. */
	double ClassDemand[CitizenClassCount] = { 1.0, 1.0, 1.0 };
	/** Fontes de ruído do trânsito no dia: ponto e quanto. */
	TArray<TPair<FVector2D, double>> NoiseSources;
	/**
	 * Com o atendimento do dia (11.2), o prédio só sobe se a rede dele tem energia e água sobrando para o que o
	 * prédio novo pede a mais; sem folga, espera pronto para subir (senão a cidade inteira subia e ficava sem luz).
	 */
	/** Ciclo 7: não é const porque a subida desconta da folga da rede (antes só olhava, e o crescimento do mesmo dia passava da capacidade). */
	class FCityServices* Services = nullptr;
	/** Ciclo 16: as políticas de distrito mudam a poluição emitida por quem está dentro. */
	const class FCityWards* Wards = nullptr;
	/** Saída: quantos moravam nos prédios reconstruídos, por classe (voltam para a fila de moradia). */
	int32 Displaced[CitizenClassCount] = { 0, 0, 0 };
};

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
	int32 DailyUpdate(FBuildingSet& Buildings, const FCityData& Data, double EmissionScale = 1.0, FLevelRules* Rules = nullptr);

	/**
	 * Nota de um lugar para uma classe morar (M14, DESIGN.md seção 24): soma dos pesos da classe vezes
	 * cada camada normalizada (valor, poluição, ruído, indústria, comércio e serviço perto).
	 */
	double ClassScore(int32 Class, const FVector2D& PointM, const FCityData& Data) const;
	/** A camada normalizada (0 a 1) no ponto, separada para os testes e o mapa. */
	double LayerAt(EClassLayer Layer, const FVector2D& PointM, const FCityData& Data) const;
	/** Quantos serviços de raio diferentes cobrem o prédio. */
	static int32 ServiceCount(const FBuilding& Building);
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
	/** Ruído (M14): trânsito, indústria e comércio, acumulando e espalhando como a poluição. */
	double GetNoise(int32 Cell) const { return Noise.IsValidIndex(Cell) ? Noise[Cell] : 0.0; }
	double NoiseAt(const FVector2D& PointM) const { return GetNoise(CellOf(PointM)); }
	void AddNoise(int32 Cell, double Amount) { if (Noise.IsValidIndex(Cell)) { Noise[Cell] += Amount; } }
	/** Crime (ciclo 6): sai de quem mora e trabalha na célula e da polícia que atende ali; refeito com a grade, não vai no save. */
	double GetCrime(int32 Cell) const { return Crime.IsValidIndex(Cell) ? Crime[Cell] : 0.0; }
	double CrimeAt(const FVector2D& PointM) const { return GetCrime(CellOf(PointM)); }
	/** Crime médio por pessoa onde mora gente (para o robô e o painel). */
	double MeanCrime() const;
	/** Doença (ciclo 8): fração dos moradores da célula doente; refeita com a grade, não vai no save. */
	double GetSick(int32 Cell) const { return Sick.IsValidIndex(Cell) ? Sick[Cell] : 0.0; }
	double SickAt(const FVector2D& PointM) const { return GetSick(CellOf(PointM)); }
	/** Fração doente da cidade, pesada pelos moradores. */
	double MeanSick() const;
	/** Ciclo 18: quanto o prédio está sujo de lixo, de 0 a 1, com a rampa da população (moradores da última grade). */
	double TrashDirt(const FBuilding& Building, const FCityData& Data) const;
	/** Vagas de indústria e de comércio e escritório na célula (do último cálculo). */
	int32 GetIndustryJobs(int32 Cell) const { return IndustryJobs.IsValidIndex(Cell) ? IndustryJobs[Cell] : 0; }
	int32 GetCommerceJobs(int32 Cell) const { return CommerceJobs.IsValidIndex(Cell) ? CommerceJobs[Cell] : 0; }
	/** Moradores de cada classe na célula (M15, para o comércio achar o cliente). */
	int32 GetResidents(int32 Cell, int32 Class) const { return Residents.IsValidIndex(Cell * CitizenClassCount + Class) ? Residents[Cell * CitizenClassCount + Class] : 0; }
	/** Moradores de cada classe num raio (soma das células da grade em volta). */
	void ResidentsNear(const FVector2D& PointM, double RadiusM, double OutByClass[CitizenClassCount]) const;
	double GetValue(int32 Cell) const { return Value.IsValidIndex(Cell) ? Value[Cell] : 0.0; }
	/** Um bit por serviço de raio cujo alcance chega ao centro da célula. */
	uint16 GetCoverage(int32 Cell) const { return Coverage.IsValidIndex(Cell) ? Coverage[Cell] : 0; }
	/**
	 * M15: a cobertura da grade sai do alcance pela rede de cada célula de zona (FCityServices), não mais do raio
	 * em linha reta. Sem isso (testes antigos que montam a grade sozinha), continua a linha reta.
	 */
	void SetLotCoverage(const FZoneGrid* InZones, const TArray<uint16>* InLots, const TArray<uint8>* InStrength = nullptr)
	{
		LotZones = InZones;
		Lots = InLots;
		LotStrength = InStrength;
	}
	/** Quanto (0 a 1) o serviço vale no prédio pela distância (11.2); 1 sem a queda ou sem o cálculo do dia. */
	double StrengthOf(const FBuilding& Building, int32 Kind) const;
	/** Quadrados do freio de subida de nível ainda esperando (para os testes). */
	int32 NumAreasWaiting() const { return AreaWait.Num(); }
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
	/** Save (M7): grava e lê o estado inteiro; o que é calculado a partir do resto é refeito na leitura. Versão 2 (M14) com o ruído, 3 (11.2) com o freio. */
	void SerializeSave(FArchive& Ar, int32 Version = 3);

private:
	void ComputeGrid(const FBuildingSet& Buildings, const FCityData& Data);

	int32 Size = 0;
	double CellM = 64.0;
	FVector2D Origin = FVector2D::ZeroVector;
	TArray<double> Pollution;
	TArray<double> Noise;
	TArray<double> Crime;
	TArray<double> Sick;
	/** Moradores na última grade (a rampa do lixo acumulado). */
	int64 GridResidents = 0;
	TArray<int32> IndustryJobs;
	TArray<int32> CommerceJobs;
	TArray<int32> Residents;
	TArray<double> Value;
	TArray<uint16> Coverage;
	const FZoneGrid* LotZones = nullptr;
	const TArray<uint16>* Lots = nullptr;
	const TArray<uint8>* LotStrength = nullptr;
	/** Freio (11.2): quadrado (pelo lado do valor_terreno.json) que teve subida e quantos dias ainda espera. */
	TMap<FIntPoint, int32> AreaWait;
	TArray<float> PowerShare;
	TArray<float> WaterShare;
	int64 LevelUps = 0;
	int64 LevelDowns = 0;
	int64 Version = 0;
};
