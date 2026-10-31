#pragma once

#include "CoreMinimal.h"

struct FGeneralConfig;
class FDataReader;

/** Recursos do mapa (camadas de aptidão do M7; o M8 extrai). */
enum class EResource : uint8
{
	Fertility,
	Wood,
	Ore,
	Oil,
	Groundwater,
	Count
};
constexpr int32 ResourceCount = static_cast<int32>(EResource::Count);
QUADRASIM_API const TCHAR* ResourceId(EResource Resource);

enum class EWaterKind : uint8
{
	None,
	River,
	Lake
};

/** Data/terreno.json */
struct FTerrainConfig
{
	/** 0 = mapa plano e seco (os dados de teste usam). */
	double MaxHeightM = 320.0;
	double ScaleM = 2200.0;
	int32 Octaves = 5;
	double Persistence = 0.5;
	/** Quanto do relevo é crista (montanha) em vez de morro redondo, de 0 a 1. */
	double RidgeMix = 0.5;
	/** Queda do centro até a borda, em metros: o mapa escoa para fora em vez de virar bacias fechadas. */
	double EdgeDropM = 0.0;
	/** Planalto suave no meio do mapa, onde a cidade começa. */
	double PlateauRadiusM = 900.0;
	/** Nível do planalto: percentil das alturas no anel em volta dele (0,35 = mais alto que 35% do anel), para a água escorrer para fora. */
	double PlateauRingPercentile = 0.35;
	double PlateauRelief = 0.06;
	double PlateauDomeM = 6.0;

	int32 Droplets = 60000;
	int32 DropletSteps = 40;
	double ErosionRate = 0.3;
	double DepositRate = 0.3;
	double Evaporation = 0.02;
	int32 ThermalPasses = 4;
	double ReposeAngleDeg = 38.0;

	/** Pontos que escoam para cá (contando o próprio) para virar rio. */
	int32 RiverMinFlow = 2500;
	int32 RiverMaxWidthCells = 3;
	double RiverDepthM = 3.0;
	/** Rio e lago não nascem dentro deste raio (o planalto fica seco para começar). */
	double RiverMinDistanceM = 700.0;
	double LakeMinDepthM = 1.0;
	int32 LakeMinCells = 30;

	double MoistureReachM = 600.0;
	/** Grade das camadas de recurso (metros por célula). */
	double ResourceGridM = 64.0;

	/** Lê o terreno.json. bRequireAll falso só nos testes que mexem num campo. */
	static bool Parse(const FString& Text, FTerrainConfig& Out, TArray<FString>& OutErrors);
};

/**
 * O mapa dividido em terrenos (M8): cada um com um perfil que multiplica o
 * relevo e cada recurso, e um vilarejo plano no meio. Os valores mudam
 * suavemente de um terreno para o outro (interpolação entre os centros).
 */
struct QUADRASIM_API FTerrainRegions
{
	int32 Side = 0;
	double PlotSizeM = 0.0;
	double VillageRadiusM = 0.0;
	/** Quanto do relevo sobra no vilarejo (0 = plano). */
	double VillageRelief = 1.0;
	/** Por terreno, na ordem Y * Side + X. */
	TArray<float> Relief;
	/** Por terreno e recurso: [Plot * ResourceCount + Recurso]. */
	TArray<float> ResourceScale;
	/**
	 * O terreno inicial (12.0, escolhido na criação do mundo): o planalto e a área seca ficam em volta dele, e ele
	 * não tem vilarejo. INDEX_NONE = o do meio. Só vale para gerar: não vai no save (o relevo salvo já está pronto).
	 */
	int32 HomePlot = INDEX_NONE;
	FVector2D HomeCenter() const;

	bool IsSet() const { return Side > 0 && Relief.Num() == Side * Side; }
	FVector2D PlotCenter(int32 X, int32 Y) const;
	double ReliefAt(const FVector2D& PointM) const;
	double ResourceScaleAt(int32 Resource, const FVector2D& PointM) const;
	/** Dentro do vilarejo de algum terreno (o inicial não conta: lá é o planalto). */
	bool InVillage(const FVector2D& PointM, FVector2D* OutCenter = nullptr) const;
	friend FArchive& operator<<(FArchive& Ar, FTerrainRegions& R);

private:
	/** Valor interpolado entre os centros dos terrenos. */
	double Blend(const FVector2D& PointM, TFunctionRef<double(int32 Plot)> Value) const;
};

/**
 * Relevo, água e aptidão do mapa. Mora na simulação porque estrada, zona,
 * prédio, rio e recurso dependem dele e o teste roda sem mundo. Grade de
 * alturas nos cantos das células (passo da grade de zonas, 8 m), água e
 * umidade por célula, recursos numa grade grossa. Mesma semente e mesmos
 * dados dão o mesmo terreno; o save guarda a grade inteira (comprimida),
 * então mudar o terreno.json não estraga save velho.
 */
class QUADRASIM_API FTerrain
{
public:
	void Generate(const FTerrainConfig& Config, const FGeneralConfig& General, int32 Seed, const FTerrainRegions& Regions = FTerrainRegions());
	const FTerrainRegions& GetRegions() const { return Regions; }
	/** Testes: relevo e água a partir de funções (metros, coordenadas do mundo, centro em 0). */
	void BuildFromFunctions(const FGeneralConfig& General, TFunctionRef<double(const FVector2D&)> Height, TFunctionRef<double(const FVector2D&)> WaterLevel);

	bool IsReady() const { return PointsPerSide > 0; }
	bool IsFlat() const { return bFlat; }
	int32 GetPointsPerSide() const { return PointsPerSide; }
	int32 GetCellsPerSide() const { return PointsPerSide - 1; }
	double GetCellSizeM() const { return CellSizeM; }
	const TArray<float>& GetHeights() const { return Heights; }
	/** Nível da água da célula; abaixo de -1e8 = seca. */
	const TArray<float>& GetWaterLevels() const { return WaterLevels; }
	const TArray<uint8>& GetWaterKinds() const { return WaterKinds; }
	/** Umidade por célula, 0 a 255. */
	const TArray<uint8>& GetMoisture() const { return Moisture; }
	double GetMinHeight() const { return MinHeight; }
	double GetMaxHeight() const { return MaxHeight; }
	/** Sobe a cada mudança (geração, carga): o desenho refaz tudo. */
	int64 GetVersion() const { return Version; }

	/** Altura do chão em metros: dois triângulos por célula, como a malha desenhada. Fora do mapa vale a borda. */
	double HeightAt(const FVector2D& PointM) const;
	/** Superfície: o chão ou a água por cima dele. */
	double SurfaceAt(const FVector2D& PointM) const;
	bool IsWaterAt(const FVector2D& PointM) const;
	EWaterKind WaterKindAt(const FVector2D& PointM) const;
	double WaterLevelAt(const FVector2D& PointM) const;
	/** Inclinação da célula sob o ponto, em graus (a maior entre as duas diagonais e os lados). */
	double SlopeDegAt(const FVector2D& PointM) const;
	double CellSlopeDeg(int32 CellX, int32 CellY) const;
	bool IsCellWater(int32 CellX, int32 CellY) const;
	double CellMinHeight(int32 CellX, int32 CellY) const;
	double CellMaxHeight(int32 CellX, int32 CellY) const;
	/** Recurso de 0 a 1 no ponto. */
	double ResourceAt(EResource Resource, const FVector2D& PointM) const;
	const TArray<float>& GetResourceLayer(EResource Resource) const { return Resources[static_cast<int32>(Resource)]; }
	int32 GetResourceCellsPerSide() const { return ResourceCellsPerSide; }
	double GetResourceGridM() const { return ResourceGridM; }

	/**
	 * Primeiro ponto em que o raio (metros, direção qualquer) toca a superfície, até MaxDistM.
	 * Passo de meia célula e depois bissecção: o cursor e a régua usam.
	 */
	bool Raycast(const FVector& OriginM, const FVector& DirectionM, double MaxDistM, FVector& OutHitM) const;

	FIntPoint CellOf(const FVector2D& PointM) const;
	FVector2D CellCenter(int32 CellX, int32 CellY) const;

	uint32 Hash() const;
	int32 CountWaterCells(EWaterKind Kind) const;

	/** Grava ou lê a grade inteira (comprimida), a semente das camadas e, da versão 2 em diante, as regiões. */
	void SerializeSave(FArchive& Ar, int32 Version = 2);
	/** Depois de ler do save: recalcula umidade e recursos (dependem da semente e dos dados). */
	void RebuildDerived(const FTerrainConfig& Config);

private:
	void Allocate(const FGeneralConfig& General);
	void ShapeHeights(const FTerrainConfig& Config, int32 Seed);
	void ErodeThermal(const FTerrainConfig& Config);
	void ErodeHydraulic(const FTerrainConfig& Config, int32 Seed);
	void FloodAndRivers(const FTerrainConfig& Config);
	void ComputeMoisture(const FTerrainConfig& Config);
	void ComputeResources(const FTerrainConfig& Config);
	void Finish();

	int32 PointIndex(int32 X, int32 Y) const { return Y * PointsPerSide + X; }
	int32 CellIndex(int32 X, int32 Y) const { return Y * (PointsPerSide - 1) + X; }
	FVector2D PointPosition(int32 X, int32 Y) const { return FVector2D(X * CellSizeM - HalfSizeM, Y * CellSizeM - HalfSizeM); }

	int32 PointsPerSide = 0;
	double CellSizeM = 8.0;
	double HalfSizeM = 0.0;
	int32 Seed = 0;
	bool bFlat = true;
	TArray<float> Heights;
	TArray<float> WaterLevels;
	TArray<uint8> WaterKinds;
	TArray<uint8> Moisture;
	TArray<float> Resources[ResourceCount];
	int32 ResourceCellsPerSide = 0;
	double ResourceGridM = 64.0;
	double MinHeight = 0.0;
	double MaxHeight = 0.0;
	int64 Version = 0;
	FTerrainRegions Regions;
	/** Dentro do raio seco do centro ou de um vilarejo: sem rio nem lago. */
	bool InDryZone(const FVector2D& PointM, double CenterRadiusM) const;
};
