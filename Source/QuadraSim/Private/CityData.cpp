#include "CityData.h"
#include "DataReader.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	const TCHAR* GeneralFile = TEXT("geral.json");
	const TCHAR* RoadsFile = TEXT("estradas.json");
	const TCHAR* ZonesFile = TEXT("zonas.json");
	const TCHAR* BuildingsFile = TEXT("predios.json");

	void ReadSpeeds(FDataReader& R, const TSharedPtr<FJsonObject>& Time, FGeneralConfig& Out)
	{
		TArray<TSharedPtr<FJsonValue>> Items;
		if (!R.Array(Time, TEXT("tempo"), TEXT("velocidades"), 2, 8, Items))
		{
			return;
		}
		const FString ListPath = TEXT("tempo.velocidades");
		bool bHasPause = false;
		bool bHasRunning = false;
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			const FString ItemPath = FDataReader::Index(ListPath, i);
			const TSharedPtr<FJsonObject> Item = Items[i].IsValid() ? Items[i]->AsObject() : nullptr;
			if (!Item.IsValid())
			{
				R.Error(ItemPath, TEXT("esperado objeto"));
				continue;
			}
			R.OnlyFields(Item, ItemPath, { TEXT("id"), TEXT("multiplicador") });
			FSpeedDef Speed;
			if (!R.String(Item, ItemPath, TEXT("id"), Speed.Id) || !R.Number(Item, ItemPath, TEXT("multiplicador"), 0.0, 64.0, Speed.Multiplier))
			{
				continue;
			}
			if (Out.Speeds.ContainsByPredicate([&Speed](const FSpeedDef& Other) { return Other.Id == Speed.Id; }))
			{
				R.Error(FDataReader::Join(ItemPath, TEXT("id")), FString::Printf(TEXT("id repetido \"%s\""), *Speed.Id));
				continue;
			}
			bHasPause |= Speed.Multiplier == 0.0;
			bHasRunning |= Speed.Multiplier > 0.0;
			Out.Speeds.Add(Speed);
		}
		if (!bHasPause || !bHasRunning)
		{
			R.Error(ListPath, TEXT("precisa de uma velocidade com multiplicador 0 (pausa) e de pelo menos uma acima de 0"));
		}
	}
}

bool FCityData::ParseGeneral(const FString& Text, FGeneralConfig& Out, TArray<FString>& OutErrors)
{
	FDataReader R(GeneralFile, OutErrors);
	const TSharedPtr<FJsonObject> Root = R.ParseText(Text);
	if (!Root.IsValid())
	{
		return false;
	}
	R.OnlyFields(Root, TEXT(""), { TEXT("mapa"), TEXT("tempo"), TEXT("partida") });

	FGeneralConfig Config;

	TSharedPtr<FJsonObject> Map;
	if (R.Object(Root, TEXT(""), TEXT("mapa"), Map))
	{
		R.OnlyFields(Map, TEXT("mapa"), { TEXT("tamanho_celula_m"), TEXT("celulas_por_lado") });
		R.Number(Map, TEXT("mapa"), TEXT("tamanho_celula_m"), 1.0, 64.0, Config.CellSizeM);
		R.Integer32(Map, TEXT("mapa"), TEXT("celulas_por_lado"), 10, 4000, Config.CellsPerSide);
	}

	TSharedPtr<FJsonObject> Time;
	if (R.Object(Root, TEXT(""), TEXT("tempo"), Time))
	{
		R.OnlyFields(Time, TEXT("tempo"), { TEXT("passo_s"), TEXT("passos_por_dia"), TEXT("max_passos_por_quadro"),
			TEXT("data_inicial"), TEXT("velocidades"), TEXT("velocidade_inicial") });
		R.Number(Time, TEXT("tempo"), TEXT("passo_s"), 0.005, 1.0, Config.StepSeconds);
		R.Integer32(Time, TEXT("tempo"), TEXT("passos_por_dia"), 1, 100000, Config.StepsPerDay);
		R.Integer32(Time, TEXT("tempo"), TEXT("max_passos_por_quadro"), 1, 1000, Config.MaxStepsPerFrame);

		TSharedPtr<FJsonObject> Date;
		if (R.Object(Time, TEXT("tempo"), TEXT("data_inicial"), Date))
		{
			const FString DatePath = TEXT("tempo.data_inicial");
			R.OnlyFields(Date, DatePath, { TEXT("ano"), TEXT("mes"), TEXT("dia") });
			int32 Year = 0, Month = 0, Day = 0;
			if (R.Integer32(Date, DatePath, TEXT("ano"), 1, 9000, Year)
				&& R.Integer32(Date, DatePath, TEXT("mes"), 1, 12, Month)
				&& R.Integer32(Date, DatePath, TEXT("dia"), 1, 31, Day))
			{
				if (Day > FDateTime::DaysInMonth(Year, Month))
				{
					R.Error(FDataReader::Join(DatePath, TEXT("dia")), FString::Printf(TEXT("o mês %d de %d não tem dia %d"), Month, Year, Day));
				}
				else
				{
					Config.StartDate = FDateTime(Year, Month, Day);
				}
			}
		}

		ReadSpeeds(R, Time, Config);

		FString InitialSpeed;
		if (R.String(Time, TEXT("tempo"), TEXT("velocidade_inicial"), InitialSpeed) && Config.Speeds.Num() > 0)
		{
			Config.InitialSpeedIndex = Config.Speeds.IndexOfByPredicate([&InitialSpeed](const FSpeedDef& Speed) { return Speed.Id == InitialSpeed; });
			if (Config.InitialSpeedIndex == INDEX_NONE)
			{
				R.Error(TEXT("tempo.velocidade_inicial"), FString::Printf(TEXT("\"%s\" não está em tempo.velocidades"), *InitialSpeed));
			}
		}
	}

	TSharedPtr<FJsonObject> Game;
	if (R.Object(Root, TEXT(""), TEXT("partida"), Game))
	{
		R.OnlyFields(Game, TEXT("partida"), { TEXT("dinheiro_inicial"), TEXT("moeda"), TEXT("semente") });
		R.Integer(Game, TEXT("partida"), TEXT("dinheiro_inicial"), -1000000000000LL, 1000000000000LL, Config.StartMoney);
		R.String(Game, TEXT("partida"), TEXT("moeda"), Config.Currency);
		R.Integer32(Game, TEXT("partida"), TEXT("semente"), 0, MAX_int32, Config.Seed);
	}

	if (R.ErrorCount() > 0)
	{
		return false;
	}
	Out = MoveTemp(Config);
	return true;
}

bool FCityData::ParseRoads(const FString& Text, const FGeneralConfig& General, FRoadsConfig& Out, TArray<FString>& OutErrors)
{
	FDataReader R(RoadsFile, OutErrors);
	const TSharedPtr<FJsonObject> Root = R.ParseText(Text);
	if (!Root.IsValid())
	{
		return false;
	}
	R.OnlyFields(Root, TEXT(""), { TEXT("regras"), TEXT("tipos"), TEXT("tipo_inicial") });

	FRoadsConfig Config;
	TSharedPtr<FJsonObject> Rules;
	if (R.Object(Root, TEXT(""), TEXT("regras"), Rules))
	{
		const FString P = TEXT("regras");
		R.OnlyFields(Rules, P, { TEXT("raio_encaixe_no_m"), TEXT("raio_encaixe_estrada_m"), TEXT("angulo_minimo_graus"),
			TEXT("angulo_encaixe_graus"), TEXT("comprimento_minimo_m"), TEXT("comprimento_maximo_m"), TEXT("arredondar_comprimento"),
			TEXT("reembolso_demolicao"), TEXT("amostra_curva_m"), TEXT("celula_de_busca_m") });
		FRoadRules& Rr = Config.Rules;
		R.Number(Rules, P, TEXT("raio_encaixe_no_m"), 0.5, 100.0, Rr.NodeSnapM);
		R.Number(Rules, P, TEXT("raio_encaixe_estrada_m"), 0.5, 100.0, Rr.EdgeSnapM);
		R.Number(Rules, P, TEXT("angulo_minimo_graus"), 5.0, 89.0, Rr.MinAngleDeg);
		R.Number(Rules, P, TEXT("angulo_encaixe_graus"), 0.0, 90.0, Rr.AngleSnapDeg);
		R.Number(Rules, P, TEXT("comprimento_minimo_m"), 1.0, 500.0, Rr.MinLengthM);
		R.Number(Rules, P, TEXT("comprimento_maximo_m"), 10.0, 20000.0, Rr.MaxLengthM);
		R.Bool(Rules, P, TEXT("arredondar_comprimento"), Rr.bRoundLength);
		R.Number(Rules, P, TEXT("reembolso_demolicao"), 0.0, 1.0, Rr.DemolishRefund);
		R.Number(Rules, P, TEXT("amostra_curva_m"), 0.5, 50.0, Rr.CurveSampleM);
		R.Number(Rules, P, TEXT("celula_de_busca_m"), 8.0, 1024.0, Rr.IndexCellM);
		if (Rr.MinLengthM <= Rr.NodeSnapM)
		{
			R.Error(TEXT("regras.comprimento_minimo_m"), TEXT("precisa ser maior que raio_encaixe_no_m (senão um trecho curto some no encaixe)"));
		}
		if (Rr.MaxLengthM <= Rr.MinLengthM)
		{
			R.Error(TEXT("regras.comprimento_maximo_m"), TEXT("precisa ser maior que comprimento_minimo_m"));
		}
	}

	TArray<TSharedPtr<FJsonValue>> Items;
	if (R.Array(Root, TEXT(""), TEXT("tipos"), 1, 16, Items))
	{
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			const FString ItemPath = FDataReader::Index(TEXT("tipos"), i);
			const TSharedPtr<FJsonObject> Item = Items[i].IsValid() ? Items[i]->AsObject() : nullptr;
			if (!Item.IsValid())
			{
				R.Error(ItemPath, TEXT("esperado objeto"));
				continue;
			}
			R.OnlyFields(Item, ItemPath, { TEXT("id"), TEXT("nome"), TEXT("largura_m"), TEXT("faixas_por_sentido"),
				TEXT("velocidade_kmh"), TEXT("custo_por_m"), TEXT("manutencao_por_m_mes") });
			FRoadType Type;
			R.String(Item, ItemPath, TEXT("id"), Type.Id);
			R.String(Item, ItemPath, TEXT("nome"), Type.Name);
			R.Number(Item, ItemPath, TEXT("largura_m"), 2.0, 60.0, Type.WidthM);
			R.Integer32(Item, ItemPath, TEXT("faixas_por_sentido"), 1, 6, Type.LanesPerDirection);
			R.Number(Item, ItemPath, TEXT("velocidade_kmh"), 5.0, 200.0, Type.SpeedKmh);
			R.Number(Item, ItemPath, TEXT("custo_por_m"), 0.0, 100000.0, Type.CostPerM);
			R.Number(Item, ItemPath, TEXT("manutencao_por_m_mes"), 0.0, 10000.0, Type.UpkeepPerMMonth);
			if (!Type.Id.IsEmpty() && Config.FindType(Type.Id) != INDEX_NONE)
			{
				R.Error(FDataReader::Join(ItemPath, TEXT("id")), FString::Printf(TEXT("id repetido \"%s\""), *Type.Id));
				continue;
			}
			if (Type.WidthM > General.CellSizeM * 4.0)
			{
				R.Error(FDataReader::Join(ItemPath, TEXT("largura_m")), TEXT("mais larga que quatro células"));
			}
			Config.Types.Add(Type);
		}
	}

	FString Initial;
	if (R.String(Root, TEXT(""), TEXT("tipo_inicial"), Initial) && Config.Types.Num() > 0)
	{
		Config.InitialTypeIndex = Config.FindType(Initial);
		if (Config.InitialTypeIndex == INDEX_NONE)
		{
			R.Error(TEXT("tipo_inicial"), FString::Printf(TEXT("\"%s\" não está em tipos"), *Initial));
		}
	}

	if (R.ErrorCount() > 0)
	{
		return false;
	}
	Out = MoveTemp(Config);
	return true;
}

bool FCityData::ParseZones(const FString& Text, FZonesConfig& Out, TArray<FString>& OutErrors)
{
	FDataReader R(ZonesFile, OutErrors);
	const TSharedPtr<FJsonObject> Root = R.ParseText(Text);
	if (!Root.IsValid())
	{
		return false;
	}
	R.OnlyFields(Root, TEXT(""), { TEXT("profundidade_max_celulas"), TEXT("zonas") });
	FZonesConfig Config;
	R.Integer32(Root, TEXT(""), TEXT("profundidade_max_celulas"), 1, 8, Config.MaxDepthCells);

	TArray<TSharedPtr<FJsonValue>> Items;
	if (R.Array(Root, TEXT(""), TEXT("zonas"), 1, 16, Items))
	{
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			const FString ItemPath = FDataReader::Index(TEXT("zonas"), i);
			const TSharedPtr<FJsonObject> Item = Items[i].IsValid() ? Items[i]->AsObject() : nullptr;
			if (!Item.IsValid())
			{
				R.Error(ItemPath, TEXT("esperado objeto"));
				continue;
			}
			R.OnlyFields(Item, ItemPath, { TEXT("id"), TEXT("nome"), TEXT("predios_por_dia") });
			FZoneType Type;
			R.String(Item, ItemPath, TEXT("id"), Type.Id);
			R.String(Item, ItemPath, TEXT("nome"), Type.Name);
			R.Integer32(Item, ItemPath, TEXT("predios_por_dia"), 0, 1000, Type.BuildingsPerDay);
			if (!Type.Id.IsEmpty() && Config.FindType(Type.Id) != INDEX_NONE)
			{
				R.Error(FDataReader::Join(ItemPath, TEXT("id")), FString::Printf(TEXT("id repetido \"%s\""), *Type.Id));
				continue;
			}
			Config.Types.Add(Type);
		}
	}

	if (R.ErrorCount() > 0)
	{
		return false;
	}
	Out = MoveTemp(Config);
	return true;
}

bool FCityData::ParseBuildings(const FString& Text, const FZonesConfig& Zones, FBuildingsConfig& Out, TArray<FString>& OutErrors)
{
	FDataReader R(BuildingsFile, OutErrors);
	const TSharedPtr<FJsonObject> Root = R.ParseText(Text);
	if (!Root.IsValid())
	{
		return false;
	}
	R.OnlyFields(Root, TEXT(""), { TEXT("tipos") });
	FBuildingsConfig Config;

	TArray<TSharedPtr<FJsonValue>> Items;
	if (R.Array(Root, TEXT(""), TEXT("tipos"), 1, 256, Items))
	{
		TSet<FString> Ids;
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			const FString ItemPath = FDataReader::Index(TEXT("tipos"), i);
			const TSharedPtr<FJsonObject> Item = Items[i].IsValid() ? Items[i]->AsObject() : nullptr;
			if (!Item.IsValid())
			{
				R.Error(ItemPath, TEXT("esperado objeto"));
				continue;
			}
			R.OnlyFields(Item, ItemPath, { TEXT("id"), TEXT("nome"), TEXT("zona"), TEXT("nivel"), TEXT("largura_celulas"),
				TEXT("profundidade_celulas"), TEXT("altura_m"), TEXT("domicilios"), TEXT("vagas") });
			FBuildingType Type;
			FString ZoneId;
			R.String(Item, ItemPath, TEXT("id"), Type.Id);
			R.String(Item, ItemPath, TEXT("nome"), Type.Name);
			R.Integer32(Item, ItemPath, TEXT("nivel"), 1, 5, Type.Level);
			R.Integer32(Item, ItemPath, TEXT("largura_celulas"), 1, 8, Type.WidthCells);
			R.Integer32(Item, ItemPath, TEXT("profundidade_celulas"), 1, 8, Type.DepthCells);
			R.Number(Item, ItemPath, TEXT("altura_m"), 1.0, 500.0, Type.HeightM);
			R.Integer32(Item, ItemPath, TEXT("domicilios"), 0, 100000, Type.Households);
			R.Integer32(Item, ItemPath, TEXT("vagas"), 0, 100000, Type.Jobs);
			if (R.String(Item, ItemPath, TEXT("zona"), ZoneId))
			{
				Type.Zone = Zones.FindType(ZoneId);
				if (Type.Zone == INDEX_NONE)
				{
					R.Error(FDataReader::Join(ItemPath, TEXT("zona")), FString::Printf(TEXT("\"%s\" não está no zonas.json"), *ZoneId));
				}
			}
			if (Type.DepthCells > Zones.MaxDepthCells)
			{
				R.Error(FDataReader::Join(ItemPath, TEXT("profundidade_celulas")), TEXT("mais fundo que profundidade_max_celulas do zonas.json"));
			}
			bool bRepeated = false;
			Ids.Add(Type.Id, &bRepeated);
			if (bRepeated)
			{
				R.Error(FDataReader::Join(ItemPath, TEXT("id")), FString::Printf(TEXT("id repetido \"%s\""), *Type.Id));
				continue;
			}
			Config.Types.Add(Type);
		}
		// Toda zona precisa de pelo menos um prédio de nível 1 para crescer.
		for (int32 Zone = 0; Zone < Zones.Types.Num(); ++Zone)
		{
			if (!Config.Types.ContainsByPredicate([Zone](const FBuildingType& Type) { return Type.Zone == Zone && Type.Level == 1; }))
			{
				R.Error(TEXT("tipos"), FString::Printf(TEXT("a zona \"%s\" não tem prédio de nível 1"), *Zones.Types[Zone].Id));
			}
		}
	}

	if (R.ErrorCount() > 0)
	{
		return false;
	}
	Out = MoveTemp(Config);
	return true;
}

bool FCityData::LoadFromDirectory(const FString& Directory, FCityData& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	FCityData Loaded;

	auto ReadFile = [&Directory, &OutErrors](const TCHAR* Name, FString& Text)
	{
		if (!FFileHelper::LoadFileToString(Text, *FPaths::Combine(Directory, Name)))
		{
			OutErrors.Add(FString::Printf(TEXT("%s: arquivo não encontrado em %s"), Name, *Directory));
			return false;
		}
		return true;
	};

	FString GeneralText;
	if (ReadFile(GeneralFile, GeneralText) && ParseGeneral(GeneralText, Loaded.General, OutErrors))
	{
		// estradas.json confere larguras contra a célula do geral.json, então só lê com ele válido.
		FString RoadsText;
		if (ReadFile(RoadsFile, RoadsText))
		{
			ParseRoads(RoadsText, Loaded.General, Loaded.Roads, OutErrors);
		}
	}

	FString ZonesText;
	if (ReadFile(ZonesFile, ZonesText) && ParseZones(ZonesText, Loaded.Zones, OutErrors))
	{
		FString BuildingsText;
		if (ReadFile(BuildingsFile, BuildingsText))
		{
			ParseBuildings(BuildingsText, Loaded.Zones, Loaded.Buildings, OutErrors);
		}
	}

	if (OutErrors.Num() > ErrorsBefore)
	{
		return false;
	}
	Out = MoveTemp(Loaded);
	return true;
}
