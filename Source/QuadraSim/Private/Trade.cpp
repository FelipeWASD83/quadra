#include "Trade.h"
#include "BuildingSet.h"
#include "CityData.h"
#include "DataReader.h"
#include "LandValue.h"
#include "QuadraSimLog.h"
#include "RoadGraph.h"
#include "ZoneGrid.h"

bool FTradeConfig::Parse(const FString& Text, FTradeConfig& Out, TArray<FString>& OutErrors)
{
	FDataReader R(TEXT("comercio.json"), OutErrors);
	const int32 Before = OutErrors.Num();
	const TSharedPtr<FJsonObject> Root = R.ParseText(Text);
	if (!Root.IsValid())
	{
		return false;
	}
	FTradeConfig C;
	R.OnlyFields(Root, TEXT(""), { TEXT("ativo"), TEXT("rodovia"), TEXT("recursos"), TEXT("industria"), TEXT("mercadorias") });
	R.Bool(Root, TEXT(""), TEXT("ativo"), C.bEnabled);
	TSharedPtr<FJsonObject> Road;
	if (R.Object(Root, TEXT(""), TEXT("rodovia"), Road))
	{
		const FString P = TEXT("rodovia");
		R.OnlyFields(Road, P, { TEXT("criar"), TEXT("tipo"), TEXT("fim_do_centro_m"), TEXT("capacidade_dia") });
		R.Bool(Road, P, TEXT("criar"), C.bCreateConnection);
		R.String(Road, P, TEXT("tipo"), C.ConnectionType);
		R.Number(Road, P, TEXT("fim_do_centro_m"), 0.0, 100000.0, C.ConnectionEndFromCenterM);
		R.Number(Road, P, TEXT("capacidade_dia"), 0.0, 10000000.0, C.CapacityPerDay);
	}
	TSharedPtr<FJsonObject> Resources;
	if (R.Object(Root, TEXT(""), TEXT("recursos"), Resources))
	{
		R.OnlyFields(Resources, TEXT("recursos"), { TEXT("fertilidade"), TEXT("madeira"), TEXT("minerio"), TEXT("petroleo"), TEXT("agua_subterranea") });
		double MixSum = 0.0;
		for (int32 k = 0; k < ResourceCount; ++k)
		{
			const FString P = FDataReader::Join(TEXT("recursos"), ResourceId(static_cast<EResource>(k)));
			TSharedPtr<FJsonObject> Item;
			if (!R.Object(Resources, TEXT("recursos"), ResourceId(static_cast<EResource>(k)), Item))
			{
				continue;
			}
			R.OnlyFields(Item, P, { TEXT("preco"), TEXT("insumo"), TEXT("estoque_por_celula"), TEXT("renova_por_dia") });
			R.Number(Item, P, TEXT("preco"), 0.0, 100000.0, C.Price[k]);
			R.Number(Item, P, TEXT("insumo"), 0.0, 1.0, C.InputMix[k]);
			R.Number(Item, P, TEXT("estoque_por_celula"), 0.0, 1e9, C.StockPerCell[k]);
			R.Number(Item, P, TEXT("renova_por_dia"), 0.0, 1.0, C.RegrowPerDay[k]);
			MixSum += C.InputMix[k];
		}
		if (FMath::Abs(MixSum - 1.0) > 0.001)
		{
			R.Error(TEXT("recursos"), FString::Printf(TEXT("os insumos precisam somar 1 (somam %.3f)"), MixSum));
		}
	}
	TSharedPtr<FJsonObject> Industry;
	if (R.Object(Root, TEXT(""), TEXT("industria"), Industry))
	{
		const FString P = TEXT("industria");
		R.OnlyFields(Industry, P, { TEXT("recurso_minimo"), TEXT("insumo_por_vaga_dia"), TEXT("parte_da_cidade_na_exportacao"), TEXT("perda_do_importado"),
			TEXT("rende_sem_insumo"), TEXT("poluicao_que_zera_fertilidade"), TEXT("dias_esgotada_ate_abandonar") });
		R.Number(Industry, P, TEXT("recurso_minimo"), 0.0, 1.0, C.MinResource);
		R.Number(Industry, P, TEXT("insumo_por_vaga_dia"), 0.0, 1000.0, C.InputPerJobDay);
		R.Number(Industry, P, TEXT("parte_da_cidade_na_exportacao"), 0.0, 1.0, C.ExportShare);
		R.Number(Industry, P, TEXT("perda_do_importado"), 0.0, 1.0, C.ImportPenalty);
		R.Number(Industry, P, TEXT("rende_sem_insumo"), 0.0, 1.0, C.NoInputYield);
		R.Number(Industry, P, TEXT("poluicao_que_zera_fertilidade"), 0.01, 100000.0, C.PollutionKillsFertility);
		R.Integer32(Industry, P, TEXT("dias_esgotada_ate_abandonar"), 1, 10000, C.DaysToAbandonDepleted);
	}
	// Mercadorias (ciclo 9): opcional; sem o objeto, o comércio não depende da indústria.
	TSharedPtr<FJsonObject> Goods;
	if (Root->HasField(TEXT("mercadorias")) && R.Object(Root, TEXT(""), TEXT("mercadorias"), Goods))
	{
		const FString P = TEXT("mercadorias");
		R.OnlyFields(Goods, P, { TEXT("produz_por_vaga_dia"), TEXT("consome_por_vaga_dia"), TEXT("preco"), TEXT("perda_do_importado"), TEXT("rende_sem_mercadoria") });
		R.Number(Goods, P, TEXT("produz_por_vaga_dia"), 0.0, 1000.0, C.GoodsPerIndustryJobDay);
		R.Number(Goods, P, TEXT("consome_por_vaga_dia"), 0.0, 1000.0, C.GoodsPerCommerceJobDay);
		R.Number(Goods, P, TEXT("preco"), 0.0, 100000.0, C.GoodsPrice);
		R.Number(Goods, P, TEXT("perda_do_importado"), 0.0, 1.0, C.GoodsImportPenalty);
		R.Number(Goods, P, TEXT("rende_sem_mercadoria"), 0.0, 1.0, C.NoGoodsYield);
	}
	if (OutErrors.Num() > Before)
	{
		return false;
	}
	Out = C;
	return true;
}

FArchive& operator<<(FArchive& Ar, FTradeFigures& F)
{
	for (int32 k = 0; k < ResourceCount; ++k)
	{
		Ar << F.Produced[k] << F.Demand[k] << F.Local[k] << F.Imported[k] << F.Exported[k] << F.Stuck[k];
	}
	Ar << F.Satisfaction << F.ImportShare << F.ExportIncomePerDay << F.bConnected << F.Extractors << F.Depleted;
	return Ar;
}

void FTrade::Reset(const FCityData& Data, const FTerrain& InTerrain)
{
	Terrain = &InTerrain;
	CellsPerSide = InTerrain.GetResourceCellsPerSide();
	GridM = InTerrain.GetResourceGridM();
	HalfSizeM = Data.General.MapSizeM() * 0.5;
	PollutionKillsFertility = Data.Trade.PollutionKillsFertility;
	for (int32 k = 0; k < ResourceCount; ++k)
	{
		Stock[k].Reset();
		StockMax[k].Reset();
		const double PerCell = Data.Trade.StockPerCell[k];
		if (PerCell <= 0.0)
		{
			continue;
		}
		const TArray<float>& Layer = InTerrain.GetResourceLayer(static_cast<EResource>(k));
		StockMax[k].SetNumUninitialized(Layer.Num());
		for (int32 i = 0; i < Layer.Num(); ++i)
		{
			StockMax[k][i] = static_cast<float>(Layer[i] * PerCell);
		}
		Stock[k] = StockMax[k];
	}
	Outer = Inner = FVector2D::ZeroVector;
	bHasConnection = false;
	Figures = FTradeFigures();
}

int32 FTrade::CellOf(const FVector2D& PointM) const
{
	if (CellsPerSide <= 0)
	{
		return INDEX_NONE;
	}
	const int32 X = FMath::Clamp(FMath::FloorToInt32((PointM.X + HalfSizeM) / GridM), 0, CellsPerSide - 1);
	const int32 Y = FMath::Clamp(FMath::FloorToInt32((PointM.Y + HalfSizeM) / GridM), 0, CellsPerSide - 1);
	return Y * CellsPerSide + X;
}

double FTrade::StockAt(EResource Resource, const FVector2D& PointM) const
{
	const TArray<float>& S = Stock[static_cast<int32>(Resource)];
	const int32 Cell = CellOf(PointM);
	return S.IsValidIndex(Cell) ? S[Cell] : -1.0;
}

double FTrade::Available(EResource Resource, const FVector2D& PointM) const
{
	if (!Terrain)
	{
		return 0.0;
	}
	const int32 k = static_cast<int32>(Resource);
	double Value = Terrain->ResourceAt(Resource, PointM);
	const int32 Cell = CellOf(PointM);
	if (Stock[k].IsValidIndex(Cell))
	{
		Value = StockMax[k][Cell] > 0.f ? Value * Stock[k][Cell] / StockMax[k][Cell] : 0.0;
	}
	if (Resource == EResource::Fertility && LandValue)
	{
		Value *= FMath::Clamp(1.0 - LandValue->PollutionAt(PointM) / PollutionKillsFertility, 0.0, 1.0);
	}
	return Value;
}

int32 FTrade::BestResourceAt(const FVector2D& PointM, const FCityData& Data) const
{
	if (!Data.Trade.bEnabled)
	{
		return INDEX_NONE;
	}
	int32 Best = INDEX_NONE;
	double BestValue = Data.Trade.MinResource;
	for (int32 k = 0; k < ResourceCount; ++k)
	{
		if (!Data.Buildings.HasExtractor(k))
		{
			continue;
		}
		const double Value = Available(static_cast<EResource>(k), PointM);
		if (Value >= BestValue)
		{
			Best = k;
			BestValue = Value;
		}
	}
	return Best;
}

bool FTrade::IsConnectedToRole(const FBuildingSet& Buildings, const FZoneGrid& Zones, const FRoadGraph& Roads, const FCityData& Data, int32 Role) const
{
	if (!bHasConnection)
	{
		return false;
	}
	const FRoadNodeId Start = Roads.FindNearestNode(Outer, 32.0);
	if (!Start.IsSet())
	{
		return false;
	}
	// Os nós que a rodovia alcança pela rede de estradas.
	TSet<int32> Reached;
	TArray<FRoadNodeId> Open = { Start };
	Reached.Add(Start.Index);
	while (Open.Num() > 0)
	{
		const FRoadNodeId Node = Open.Pop(EAllowShrinking::No);
		for (const FRoadEdgeId EdgeId : Roads.GetNode(Node).Edges)
		{
			const FRoadEdge& Edge = Roads.GetEdge(EdgeId);
			const FRoadNodeId Other = Edge.A == Node ? Edge.B : Edge.A;
			if (!Reached.Contains(Other.Index))
			{
				Reached.Add(Other.Index);
				Open.Add(Other);
			}
		}
	}
	bool bFound = false;
	Buildings.ForEach([&](int32, const FBuilding& Building)
	{
		if (bFound || Building.IsPublic() || Building.Cells.Num() == 0 || !Zones.IsAlive(Building.Cells[0]))
		{
			return;
		}
		if (!Data.Zones.Types.IsValidIndex(Building.Zone) || static_cast<int32>(Data.Zones.Types[Building.Zone].Role) != Role)
		{
			return;
		}
		const FRoadEdgeId EdgeId = Zones.GetCell(Building.Cells[0]).Edge;
		if (Roads.IsAlive(EdgeId) && Reached.Contains(Roads.GetEdge(EdgeId).A.Index))
		{
			bFound = true;
		}
	});
	return bFound;
}

void FTrade::DailyUpdate(FBuildingSet& Buildings, const FZoneGrid& Zones, const FRoadGraph& Roads, const FCityData& Data, double FilledShare, double ExtraCapacity)
{
	const FTradeConfig& C = Data.Trade;
	Figures = FTradeFigures();
	if (!C.bEnabled)
	{
		return;
	}
	// A madeira volta devagar até o estoque cheio.
	for (int32 k = 0; k < ResourceCount; ++k)
	{
		if (C.RegrowPerDay[k] <= 0.0)
		{
			continue;
		}
		for (int32 i = 0; i < Stock[k].Num(); ++i)
		{
			Stock[k][i] = FMath::Min(StockMax[k][i], Stock[k][i] + static_cast<float>(StockMax[k][i] * C.RegrowPerDay[k]));
		}
	}

	double Demand = 0.0;
	// Vagas trabalhando da indústria comum e do comércio, para as mercadorias.
	double IndustryJobs = 0.0;
	double CommerceJobs = 0.0;
	TArray<TPair<int32, bool>> DepletedDays;
	Buildings.ForEach([&](int32 Index, const FBuilding& Building)
	{
		if (Building.IsPublic() || Building.bAbandoned || !Data.Zones.Types.IsValidIndex(Building.Zone))
		{
			return;
		}
		const EZoneRole Role = Data.Zones.Types[Building.Zone].Role;
		if (Role != EZoneRole::Industry && Role != EZoneRole::Commerce)
		{
			return;
		}
		const FBuildingType& Type = Data.Buildings.Types[Building.Type];
		const double Working = (Building.bPower && Building.bWater ? 1.0 : 0.0) * FilledShare;
		if (Role == EZoneRole::Commerce)
		{
			CommerceJobs += Type.Jobs * Working;
			return;
		}
		if (Type.Resource == INDEX_NONE)
		{
			Demand += Type.Jobs * C.InputPerJobDay * Working;
			IndustryJobs += Type.Jobs * Working;
			return;
		}
		++Figures.Extractors;
		const EResource Resource = static_cast<EResource>(Type.Resource);
		const int32 k = Type.Resource;
		const int32 Cell = CellOf(Building.Center);
		double Made = 0.0;
		if (Stock[k].IsValidIndex(Cell))
		{
			// Estoque: produção cheia enquanto houver, e o estoque desce na mesma conta.
			Made = FMath::Min<double>(Type.ProductionPerDay * Working, Stock[k][Cell]);
			Stock[k][Cell] -= static_cast<float>(Made);
		}
		else
		{
			// Sem estoque (fertilidade): rende pela aptidão de hoje, que a poluição derruba.
			Made = Type.ProductionPerDay * Working * Available(Resource, Building.Center);
		}
		Figures.Produced[k] += Made;
		// Esgotada: o estoque da célula acabou (minério, petróleo, madeira cortada) ou a poluição matou a terra.
		const bool bDepleted = Stock[k].IsValidIndex(Cell) ? Stock[k][Cell] <= 0.f : Available(Resource, Building.Center) < C.MinResource * 0.5;
		Figures.Depleted += bDepleted ? 1 : 0;
		DepletedDays.Add({ Index, bDepleted });
	});
	for (const TPair<int32, bool>& Day : DepletedDays)
	{
		if (Buildings.CountDepletedDay(Day.Key, Day.Value, C.DaysToAbandonDepleted))
		{
			UE_LOG(LogEconomy, Log, TEXT("Extrativa %d abandonada: o recurso acabou"), Day.Key);
		}
	}

	// Ligada: a rodovia chega na indústria, ou há conexão externa funcionando (aeroporto, trem, porto).
	const bool bHighway = IsConnectedToRole(Buildings, Zones, Roads, Data, static_cast<int32>(EZoneRole::Industry));
	Figures.bConnected = bHighway || ExtraCapacity > 0.0;
	const double Capacity = (bHighway ? C.CapacityPerDay : 0.0) + ExtraCapacity;
	double Deficit = 0.0, Surplus = 0.0, LocalTotal = 0.0;
	for (int32 k = 0; k < ResourceCount; ++k)
	{
		Figures.Demand[k] = Demand * C.InputMix[k];
		Figures.Local[k] = FMath::Min(Figures.Produced[k], Figures.Demand[k]);
		LocalTotal += Figures.Local[k];
		Deficit += Figures.Demand[k] - Figures.Local[k];
		Surplus += Figures.Produced[k] - Figures.Local[k];
	}
	// A rodovia leva até a capacidade dela, somando o que entra e o que sai; o resto fica parado.
	const double Wanted = Deficit + Surplus;
	const double Share = !Figures.bConnected ? 0.0 : (Wanted > Capacity && Wanted > 0.0 ? Capacity / Wanted : 1.0);
	double ImportedTotal = 0.0;
	for (int32 k = 0; k < ResourceCount; ++k)
	{
		const double Missing = Figures.Demand[k] - Figures.Local[k];
		const double Extra = Figures.Produced[k] - Figures.Local[k];
		Figures.Imported[k] = Missing * Share;
		Figures.Exported[k] = Extra * Share;
		// Parado é carga que queria passar pela rodovia e não passou: sobra sem saída ou insumo sem entrada.
		Figures.Stuck[k] = (Missing + Extra) * (1.0 - Share);
		ImportedTotal += Figures.Imported[k];
		Figures.ExportIncomePerDay += Figures.Exported[k] * C.Price[k] * C.ExportShare;
	}
	Figures.Satisfaction = Demand > 0.0 ? FMath::Clamp((LocalTotal + ImportedTotal) / Demand, 0.0, 1.0) : 1.0;
	Figures.ImportShare = Demand > 0.0 ? FMath::Clamp(ImportedTotal / Demand, 0.0, 1.0) : 0.0;

	// Mercadorias (ciclo 9): a indústria faz o que o insumo dela deixa; o comércio vende o local, depois o de fora.
	if (C.HasGoods())
	{
		FGoodsFigures& G = Figures.Goods;
		const double IndustryYield = C.NoInputYield + (1.0 - C.NoInputYield) * FMath::Clamp(Figures.Satisfaction - Figures.ImportShare * C.ImportPenalty, 0.0, 1.0);
		G.Produced = IndustryJobs * C.GoodsPerIndustryJobDay * IndustryYield;
		G.Demand = CommerceJobs * C.GoodsPerCommerceJobDay;
		G.Local = FMath::Min(G.Produced, G.Demand);
		const double Missing = G.Demand - G.Local;
		const double Extra = G.Produced - G.Local;
		// A rodovia chega na indústria ou no comércio; a mercadoria passa no que os recursos deixaram livre.
		const bool bRoad = bHighway || (Missing + Extra > 0.0 && IsConnectedToRole(Buildings, Zones, Roads, Data, static_cast<int32>(EZoneRole::Commerce)));
		const double Used = Wanted * Share;
		const double Free = FMath::Max(0.0, (bRoad ? C.CapacityPerDay : 0.0) + ExtraCapacity - Used);
		const double GoodsWanted = Missing + Extra;
		const double GoodsShare = GoodsWanted > 0.0 ? FMath::Min(1.0, Free / GoodsWanted) : 1.0;
		G.Imported = Missing * GoodsShare;
		G.Exported = Extra * GoodsShare;
		G.Stuck = GoodsWanted * (1.0 - GoodsShare);
		Figures.ExportIncomePerDay += G.Exported * C.GoodsPrice * C.ExportShare;
		G.Satisfaction = G.Demand > 0.0 ? FMath::Clamp((G.Local + G.Imported) / G.Demand, 0.0, 1.0) : 1.0;
		G.ImportShare = G.Demand > 0.0 ? FMath::Clamp(G.Imported / G.Demand, 0.0, 1.0) : 0.0;
	}
}

uint32 FTrade::Hash() const
{
	uint32 H = 0;
	for (int32 k = 0; k < ResourceCount; ++k)
	{
		H = FCrc::MemCrc32(Stock[k].GetData(), Stock[k].Num() * sizeof(float), H);
	}
	return HashCombine(H, GetTypeHash(Outer));
}

void FTrade::SerializeSave(FArchive& Ar, int32 Version)
{
	Ar << CellsPerSide << GridM << HalfSizeM << PollutionKillsFertility << Outer << Inner << bHasConnection << Figures;
	for (int32 k = 0; k < ResourceCount; ++k)
	{
		Ar << Stock[k] << StockMax[k];
	}
	if (Version >= 2)
	{
		Ar << Figures.Goods;
	}
	else if (Ar.IsLoading())
	{
		Figures.Goods = FGoodsFigures();
	}
}
