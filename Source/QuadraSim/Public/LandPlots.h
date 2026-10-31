#pragma once

#include "CoreMinimal.h"
#include "Terrain.h"

struct FGeneralConfig;

/** Um perfil de terreno: multiplica o relevo e cada recurso daquele pedaço do mapa. */
struct FPlotProfile
{
	FString Id;
	FString Name;
	double Relief = 1.0;
	double ResourceScale[ResourceCount] = { 1.0, 1.0, 1.0, 1.0, 1.0 };
};

/** Data/terrenos.json */
struct FPlotsConfig
{
	/** Terrenos por lado; 1 = o mapa inteiro é um terreno só, já seu (os dados de teste usam). */
	int32 Side = 1;
	int64 BasePrice = 0;
	/** Cada compra multiplica o preço da próxima por isto. */
	double PriceGrowth = 1.5;
	double VillageRadiusM = 180.0;
	double VillageRelief = 0.1;
	TArray<FPlotProfile> Profiles;
	/** Perfil do terreno do meio, onde a partida começa. */
	int32 CenterProfile = 0;

	static bool Parse(const FString& Text, FPlotsConfig& Out, TArray<FString>& OutErrors);
	int32 FindProfile(const FString& Id) const { return Profiles.IndexOfByPredicate([&Id](const FPlotProfile& P) { return P.Id == Id; }); }
};

/**
 * O mapa em terrenos (M8). O jogador começa com o do meio e compra os
 * vizinhos: preço que cresce a cada compra, e o marco de população diz quantos
 * ele pode ter. Estrada, zona e prédio só nascem dentro do que é dele. O
 * perfil de cada terreno sai da semente e entra na geração do relevo.
 */
class QUADRASIM_API FLandPlots
{
public:
	/** HomePlot (12.0): o terreno inicial, escolhido na criação do mundo; INDEX_NONE ou fora da grade = o do meio. */
	void Reset(const FPlotsConfig& Config, const FGeneralConfig& General, int32 Seed, int32 HomePlot = INDEX_NONE);
	int32 GetHomePlot() const { return HomePlot >= 0 && HomePlot < Num() ? HomePlot : CenterPlot(); }
	void SetHomePlot(int32 Plot) { HomePlot = Plot; }

	int32 GetSide() const { return Side; }
	double GetPlotSizeM() const { return PlotSizeM; }
	int32 Num() const { return Side * Side; }
	int32 IndexOf(int32 X, int32 Y) const { return Y * Side + X; }
	FIntPoint CoordOf(int32 Plot) const { return FIntPoint(Plot % FMath::Max(Side, 1), Plot / FMath::Max(Side, 1)); }
	int32 CenterPlot() const { return IndexOf(Side / 2, Side / 2); }
	/** Terreno do ponto; INDEX_NONE fora do mapa. */
	int32 PlotAt(const FVector2D& PointM) const;
	FBox2D Bounds(int32 Plot) const;
	FVector2D Center(int32 Plot) const;
	bool IsOwned(int32 Plot) const { return Owned.IsValidIndex(Plot) && Owned[Plot] != 0; }
	bool IsOwnedAt(const FVector2D& PointM) const { return IsOwned(PlotAt(PointM)); }
	bool AllOwned() const { return OwnedCount == Num(); }
	int32 NumOwned() const { return OwnedCount; }
	int32 GetProfile(int32 Plot) const { return Profiles.IsValidIndex(Plot) ? Profiles[Plot] : 0; }
	/** Encosta num terreno seu (lado com lado). */
	bool IsNeighborOfOwned(int32 Plot) const;
	/** Preço do próximo terreno: cresce a cada compra. */
	int64 NextPrice(const FPlotsConfig& Config) const;
	/** Dá para comprar? Allowed é quantos terrenos o marco atual deixa ter. Falso com o motivo. */
	bool CanBuy(int32 Plot, int32 Allowed, FText& OutReason) const;
	void SetOwned(int32 Plot, bool bOwned);
	/** Sobe a cada compra: as zonas refazem as faixas, o desenho repinta o mapa. */
	int64 GetVersion() const { return Version; }

	FTerrainRegions MakeRegions(const FPlotsConfig& Config) const;
	uint32 Hash() const;
	void SerializeSave(FArchive& Ar);

private:
	int32 Side = 1;
	double PlotSizeM = 0.0;
	double HalfSizeM = 0.0;
	/** O terreno inicial (12.0); fora do save: quem carrega um save chama Reset com o das opções do mundo antes. */
	int32 HomePlot = INDEX_NONE;
	TArray<uint8> Owned;
	TArray<int32> Profiles;
	int32 OwnedCount = 0;
	int64 Version = 0;
};
