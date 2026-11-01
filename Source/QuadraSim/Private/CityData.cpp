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
	const TCHAR* EconomyFile = TEXT("economia.json");
	const TCHAR* UtilitiesFile = TEXT("utilidades.json");
	const TCHAR* ServicesFile = TEXT("servicos.json");
	const TCHAR* TrafficFile = TEXT("trafego.json");
	const TCHAR* ProgressionFile = TEXT("progressao.json");
	const TCHAR* LandValueFile = TEXT("valor_terreno.json");
	const TCHAR* TerrainFile = TEXT("terreno.json");
	const TCHAR* PlotsFile = TEXT("terrenos.json");
	const TCHAR* TradeFile = TEXT("comercio.json");
	const TCHAR* PoliticsFile = TEXT("politica.json");
	const TCHAR* WeatherFile = TEXT("clima.json");
	const TCHAR* ServiceIds[ServiceKindCount] = { TEXT("energia"), TEXT("agua"), TEXT("policia"), TEXT("bombeiro"), TEXT("saude"), TEXT("lixo"), TEXT("transporte"),
		TEXT("esgoto"), TEXT("lazer"), TEXT("correio"), TEXT("biblioteca"), TEXT("educacao"), TEXT("cemiterio"), TEXT("civico") };

	/** Lê a lista "predios" de um dos dois arquivos de prédio público. */
	void ReadPublicBuildings(FDataReader& R, const TSharedPtr<FJsonObject>& Root, bool bUtilities, FServicesConfig& Out)
	{
		TArray<TSharedPtr<FJsonValue>> Items;
		if (!R.Array(Root, TEXT(""), TEXT("predios"), 1, 64, Items))
		{
			return;
		}
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			const FString ItemPath = FDataReader::Index(TEXT("predios"), i);
			const TSharedPtr<FJsonObject> Item = Items[i].IsValid() ? Items[i]->AsObject() : nullptr;
			if (!Item.IsValid())
			{
				R.Error(ItemPath, TEXT("esperado objeto"));
				continue;
			}
			if (bUtilities)
			{
				R.OnlyFields(Item, ItemPath, { TEXT("id"), TEXT("nome"), TEXT("servico"), TEXT("largura_celulas"), TEXT("profundidade_celulas"),
					TEXT("altura_m"), TEXT("custo"), TEXT("manutencao_mes"), TEXT("capacidade"), TEXT("poluicao_dia"), TEXT("ruido_dia") });
			}
			else
			{
				R.OnlyFields(Item, ItemPath, { TEXT("id"), TEXT("nome"), TEXT("servico"), TEXT("largura_celulas"), TEXT("profundidade_celulas"),
					TEXT("altura_m"), TEXT("custo"), TEXT("manutencao_mes"), TEXT("capacidade"), TEXT("raio_m"), TEXT("comercio_dia"), TEXT("migracao_dia"), TEXT("na_margem"),
					TEXT("poluicao_dia"), TEXT("ruido_dia"), TEXT("reforco_raio_m"), TEXT("reforco_capacidade"), TEXT("lixo"), TEXT("armazena"), TEXT("recicla_dia"),
					TEXT("garagem"), TEXT("escola"), TEXT("privada") });
			}
			FPublicBuildingType Type;
			R.String(Item, ItemPath, TEXT("id"), Type.Id);
			R.String(Item, ItemPath, TEXT("nome"), Type.Name);
			R.Integer32(Item, ItemPath, TEXT("largura_celulas"), 1, 8, Type.WidthCells);
			R.Integer32(Item, ItemPath, TEXT("profundidade_celulas"), 1, 8, Type.DepthCells);
			R.Number(Item, ItemPath, TEXT("altura_m"), 1.0, 500.0, Type.HeightM);
			R.Integer(Item, ItemPath, TEXT("custo"), 0, 1000000000, Type.Cost);
			R.Number(Item, ItemPath, TEXT("manutencao_mes"), 0.0, 10000000.0, Type.UpkeepPerMonth);
			R.Number(Item, ItemPath, TEXT("capacidade"), 1.0, 10000000.0, Type.Capacity);
			if (!bUtilities)
			{
				R.Number(Item, ItemPath, TEXT("raio_m"), 8.0, 10000.0, Type.RadiusM);
			}
			if (Item->HasField(TEXT("comercio_dia")))
			{
				R.Number(Item, ItemPath, TEXT("comercio_dia"), 0.0, 1e9, Type.TradePerDay);
			}
			if (Item->HasField(TEXT("migracao_dia")))
			{
				R.Number(Item, ItemPath, TEXT("migracao_dia"), 0.0, 1e9, Type.MigrationPerDay);
			}
			if (Item->HasField(TEXT("na_margem")))
			{
				R.Bool(Item, ItemPath, TEXT("na_margem"), Type.bNeedsWater);
			}
			// M15: todos opcionais.
			const TPair<const TCHAR*, double*> Optional[] = { { TEXT("poluicao_dia"), &Type.PollutionPerDay }, { TEXT("ruido_dia"), &Type.NoisePerDay },
				{ TEXT("reforco_raio_m"), &Type.BoostRadiusM }, { TEXT("reforco_capacidade"), &Type.BoostCapacity }, { TEXT("armazena"), &Type.Storage },
				{ TEXT("recicla_dia"), &Type.RecyclePerDay } };
			for (const TPair<const TCHAR*, double*>& Field : Optional)
			{
				if (Item->HasField(Field.Key))
				{
					R.Number(Item, ItemPath, Field.Key, 0.0, 1e9, *Field.Value);
				}
			}
			if (Item->HasField(TEXT("garagem")))
			{
				R.Bool(Item, ItemPath, TEXT("garagem"), Type.bBusDepot);
			}
			if (Item->HasField(TEXT("escola")))
			{
				FString School;
				R.String(Item, ItemPath, TEXT("escola"), School);
				const TCHAR* Schools[] = { TEXT("fundamental"), TEXT("medio"), TEXT("faculdade"), TEXT("universidade") };
				for (int32 s = 0; s < UE_ARRAY_COUNT(Schools); ++s)
				{
					Type.SchoolLevel = School == Schools[s] ? s + 1 : Type.SchoolLevel;
				}
				if (Type.SchoolLevel == 0)
				{
					R.Error(FDataReader::Join(ItemPath, TEXT("escola")), FString::Printf(TEXT("\"%s\" não é fundamental, medio, faculdade nem universidade"), *School));
				}
			}
			if (Item->HasField(TEXT("privada")))
			{
				R.Bool(Item, ItemPath, TEXT("privada"), Type.bPrivateSchool);
			}
			if (Item->HasField(TEXT("lixo")))
			{
				FString Role;
				R.String(Item, ItemPath, TEXT("lixo"), Role);
				Type.GarbageRole = Role == TEXT("aterro") ? EGarbageRole::Landfill : (Role == TEXT("reciclagem") ? EGarbageRole::Recycling : EGarbageRole::None);
				if (Type.GarbageRole == EGarbageRole::None)
				{
					R.Error(FDataReader::Join(ItemPath, TEXT("lixo")), FString::Printf(TEXT("\"%s\" não é aterro nem reciclagem"), *Role));
				}
			}
			FString Kind;
			if (R.String(Item, ItemPath, TEXT("servico"), Kind))
			{
				const int32 Found = FindServiceKind(Kind);
				if (Found == INDEX_NONE || IsUtility(static_cast<EServiceKind>(Found)) != bUtilities)
				{
					R.Error(FDataReader::Join(ItemPath, TEXT("servico")), bUtilities
						? FString::Printf(TEXT("\"%s\" não é energia, agua nem esgoto"), *Kind)
						: FString::Printf(TEXT("\"%s\" não é policia, bombeiro, saude, lixo, transporte, lazer, correio, biblioteca, educacao, cemiterio nem civico"), *Kind));
				}
				else
				{
					Type.Service = static_cast<EServiceKind>(Found);
				}
			}
			if (!Type.Id.IsEmpty() && Out.FindType(Type.Id) != INDEX_NONE)
			{
				R.Error(FDataReader::Join(ItemPath, TEXT("id")), FString::Printf(TEXT("id repetido \"%s\" (os ids valem para os dois arquivos)"), *Type.Id));
				continue;
			}
			Out.Types.Add(Type);
		}
	}
	const TCHAR* RoleIds[ZoneRoleCount] = { TEXT("moradia"), TEXT("comercio"), TEXT("industria"), TEXT("escritorio") };
	const TCHAR* ClassIds[CitizenClassCount] = { TEXT("baixa"), TEXT("media"), TEXT("alta") };
	const TCHAR* LayerIds[ClassLayerCount] = { TEXT("valor"), TEXT("poluicao"), TEXT("ruido"), TEXT("industria"), TEXT("comercio"), TEXT("servico") };
	/** Os três papéis que toda cidade precisa; o escritório (M14) é opcional nos dados de teste. */
	constexpr int32 RequiredRoles = 3;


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

const TCHAR* VehicleClassId(EVehicleClass Class)
{
	switch (Class)
	{
	case EVehicleClass::Car: return TEXT("carro");
	case EVehicleClass::Truck: return TEXT("caminhao");
	case EVehicleClass::Bus: return TEXT("onibus");
	case EVehicleClass::Service: return TEXT("servico");
	default: return TEXT("");
	}
}

const TCHAR* CitizenClassId(int32 Class)
{
	return ClassIds[FMath::Clamp(Class, 0, CitizenClassCount - 1)];
}

FText CitizenClassName(int32 Class)
{
	switch (Class)
	{
	case 0: return NSLOCTEXT("Quadra.Classes", "Baixa", "baixa");
	case 2: return NSLOCTEXT("Quadra.Classes", "Alta", "alta");
	default: return NSLOCTEXT("Quadra.Classes", "Media", "média");
	}
}

int32 FindCitizenClass(const FString& Id)
{
	for (int32 Class = 0; Class < CitizenClassCount; ++Class)
	{
		if (Id == ClassIds[Class])
		{
			return Class;
		}
	}
	return INDEX_NONE;
}

const TCHAR* ServiceKindId(EServiceKind Kind)
{
	return ServiceIds[FMath::Clamp(static_cast<int32>(Kind), 0, ServiceKindCount - 1)];
}

FText ServiceKindName(EServiceKind Kind)
{
	switch (Kind)
	{
	case EServiceKind::Power: return NSLOCTEXT("Quadra.Servicos", "TipoEnergia", "energia");
	case EServiceKind::Water: return NSLOCTEXT("Quadra.Servicos", "TipoAgua", "água");
	case EServiceKind::Police: return NSLOCTEXT("Quadra.Servicos", "TipoPolicia", "polícia");
	case EServiceKind::Fire: return NSLOCTEXT("Quadra.Servicos", "TipoBombeiros", "bombeiros");
	case EServiceKind::Health: return NSLOCTEXT("Quadra.Servicos", "TipoSaude", "saúde");
	case EServiceKind::Transport: return NSLOCTEXT("Quadra.Servicos", "TipoTransporte", "transporte");
	case EServiceKind::Sewage: return NSLOCTEXT("Quadra.Servicos", "TipoEsgoto", "esgoto");
	case EServiceKind::Leisure: return NSLOCTEXT("Quadra.Servicos", "TipoLazer", "lazer");
	case EServiceKind::Post: return NSLOCTEXT("Quadra.Servicos", "TipoCorreio", "correio");
	case EServiceKind::Library: return NSLOCTEXT("Quadra.Servicos", "TipoBiblioteca", "biblioteca");
	case EServiceKind::Education: return NSLOCTEXT("Quadra.Servicos", "TipoEducacao", "educação");
	case EServiceKind::Cemetery: return NSLOCTEXT("Quadra.Servicos", "TipoCemiterio", "cemitério");
	case EServiceKind::Civic: return NSLOCTEXT("Quadra.Servicos", "TipoCivico", "administração");
	default: return NSLOCTEXT("Quadra.Servicos", "TipoLixo", "lixo");
	}
}

int32 FindServiceKind(const FString& Id)
{
	for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
	{
		if (Id == ServiceIds[Kind])
		{
			return Kind;
		}
	}
	return INDEX_NONE;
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
			TEXT("data_inicial"), TEXT("velocidades"), TEXT("velocidade_inicial"), TEXT("passos_por_ciclo_de_luz"), TEXT("hora_inicial"),
			TEXT("orcamento_ms_por_quadro"), TEXT("dia_em_fases") });
		if (Time->HasField(TEXT("dia_em_fases")))
		{
			R.Bool(Time, TEXT("tempo"), TEXT("dia_em_fases"), Config.bDayPhases);
		}
		if (Time->HasField(TEXT("orcamento_ms_por_quadro")))
		{
			R.Number(Time, TEXT("tempo"), TEXT("orcamento_ms_por_quadro"), 0.0, 1000.0, Config.StepBudgetMs);
		}
		if (Time->HasField(TEXT("passos_por_ciclo_de_luz")))
		{
			R.Integer32(Time, TEXT("tempo"), TEXT("passos_por_ciclo_de_luz"), 10, 100000000, Config.LightCycleSteps);
		}
		if (Time->HasField(TEXT("hora_inicial")))
		{
			R.Number(Time, TEXT("tempo"), TEXT("hora_inicial"), 0.0, 23.999, Config.StartHour);
		}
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
	R.OnlyFields(Root, TEXT(""), { TEXT("regras"), TEXT("relevo"), TEXT("tipos"), TEXT("tipo_inicial") });

	FRoadsConfig Config;
	TSharedPtr<FJsonObject> Rules;
	if (R.Object(Root, TEXT(""), TEXT("regras"), Rules))
	{
		const FString P = TEXT("regras");
		R.OnlyFields(Rules, P, { TEXT("raio_encaixe_no_m"), TEXT("raio_encaixe_estrada_m"), TEXT("angulo_minimo_graus"),
			TEXT("angulo_encaixe_graus"), TEXT("comprimento_minimo_m"), TEXT("comprimento_maximo_m"), TEXT("arredondar_comprimento"),
			TEXT("reembolso_demolicao"), TEXT("amostra_curva_m"), TEXT("celula_de_busca_m"), TEXT("raio_rotatoria_m") });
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
		if (Rules->HasField(TEXT("raio_rotatoria_m")))
		{
			TArray<TSharedPtr<FJsonValue>> Sizes;
			if (R.Array(Rules, P, TEXT("raio_rotatoria_m"), 3, 3, Sizes))
			{
				for (int32 i = 0; i < 3; ++i)
				{
					double V = 0.0;
					if (!Sizes[i].IsValid() || !Sizes[i]->TryGetNumber(V) || V < 2.0 || V > 40.0 || (i > 0 && V < Rr.RoundaboutIslandM[i - 1]))
					{
						R.Error(FString::Printf(TEXT("regras.raio_rotatoria_m[%d]"), i), TEXT("esperado número de 2 a 40, crescendo da pequena para a grande"));
						continue;
					}
					Rr.RoundaboutIslandM[i] = V;
				}
			}
		}
	}
	TSharedPtr<FJsonObject> Relief;
	if (R.Object(Root, TEXT(""), TEXT("relevo"), Relief))
	{
		const FString P = TEXT("relevo");
		FRoadRules& Rr = Config.Rules;
		R.OnlyFields(Relief, P, { TEXT("amostra_perfil_m"), TEXT("suavizacao_m"), TEXT("aterro_max_m"), TEXT("corte_max_m"), TEXT("ponte_folga_agua_m"),
			TEXT("ponte_fator_custo"), TEXT("ponte_comprimento_max_m"), TEXT("ponte_altura_max_m"), TEXT("plato_no_m") });
		R.Number(Relief, P, TEXT("amostra_perfil_m"), 1.0, 32.0, Rr.ProfileSampleM);
		R.Number(Relief, P, TEXT("suavizacao_m"), 0.0, 400.0, Rr.ProfileSmoothM);
		R.Number(Relief, P, TEXT("aterro_max_m"), 0.1, 50.0, Rr.MaxFillM);
		R.Number(Relief, P, TEXT("corte_max_m"), 0.1, 50.0, Rr.MaxCutM);
		R.Number(Relief, P, TEXT("ponte_folga_agua_m"), 0.5, 100.0, Rr.BridgeWaterClearanceM);
		R.Number(Relief, P, TEXT("ponte_fator_custo"), 1.0, 100.0, Rr.BridgeCostFactor);
		R.Number(Relief, P, TEXT("ponte_comprimento_max_m"), 8.0, 10000.0, Rr.BridgeMaxLengthM);
		R.Number(Relief, P, TEXT("ponte_altura_max_m"), 1.0, 500.0, Rr.BridgeMaxHeightM);
		R.Number(Relief, P, TEXT("plato_no_m"), 0.0, 50.0, Rr.NodePadM);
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
			R.OnlyFields(Item, ItemPath, { TEXT("id"), TEXT("nome"), TEXT("largura_m"), TEXT("faixas_por_sentido"), TEXT("rampa_max"),
				TEXT("velocidade_kmh"), TEXT("custo_por_m"), TEXT("manutencao_por_m_mes"), TEXT("do_jogador"), TEXT("zoneavel"),
				TEXT("sentido"), TEXT("canteiro_m"), TEXT("acesso"), TEXT("veiculos"), TEXT("calcada") });
			FRoadType Type;
			R.String(Item, ItemPath, TEXT("id"), Type.Id);
			R.String(Item, ItemPath, TEXT("nome"), Type.Name);
			R.Number(Item, ItemPath, TEXT("largura_m"), 2.0, 60.0, Type.WidthM);
			R.Integer32(Item, ItemPath, TEXT("faixas_por_sentido"), 1, 6, Type.LanesPerDirection);
			R.Number(Item, ItemPath, TEXT("velocidade_kmh"), 5.0, 200.0, Type.SpeedKmh);
			R.Number(Item, ItemPath, TEXT("custo_por_m"), 0.0, 100000.0, Type.CostPerM);
			R.Number(Item, ItemPath, TEXT("manutencao_por_m_mes"), 0.0, 10000.0, Type.UpkeepPerMMonth);
			R.Number(Item, ItemPath, TEXT("rampa_max"), 0.01, 1.0, Type.MaxGrade);
			if (Item->HasField(TEXT("do_jogador")))
			{
				R.Bool(Item, ItemPath, TEXT("do_jogador"), Type.bPlayerBuildable);
			}
			if (Item->HasField(TEXT("zoneavel")))
			{
				R.Bool(Item, ItemPath, TEXT("zoneavel"), Type.bZoneable);
			}
			// M13: sentido, canteiro, acesso, quem entra e calçada; sem o campo, o de antes.
			if (Item->HasField(TEXT("sentido")))
			{
				FString Way;
				R.String(Item, ItemPath, TEXT("sentido"), Way);
				if (Way != TEXT("duplo") && Way != TEXT("unico"))
				{
					R.Error(FDataReader::Join(ItemPath, TEXT("sentido")), TEXT("esperado \"duplo\" ou \"unico\""));
				}
				Type.bOneway = Way == TEXT("unico");
			}
			if (Item->HasField(TEXT("canteiro_m")))
			{
				R.Number(Item, ItemPath, TEXT("canteiro_m"), 0.0, 20.0, Type.MedianM);
			}
			if (Item->HasField(TEXT("acesso")))
			{
				FString Access;
				R.String(Item, ItemPath, TEXT("acesso"), Access);
				if (Access == TEXT("livre")) { Type.Access = ERoadAccess::Free; }
				else if (Access == TEXT("so_rampa")) { Type.Access = ERoadAccess::RampOnly; }
				else if (Access == TEXT("rampa")) { Type.Access = ERoadAccess::Ramp; }
				else { R.Error(FDataReader::Join(ItemPath, TEXT("acesso")), TEXT("esperado \"livre\", \"so_rampa\" ou \"rampa\"")); }
			}
			if (Item->HasField(TEXT("veiculos")))
			{
				TArray<FString> Classes;
				R.StringList(Item, ItemPath, TEXT("veiculos"), 1, Classes);
				Type.VehicleMask = 0;
				for (const FString& Class : Classes)
				{
					int32 Found = INDEX_NONE;
					for (int32 c = 0; c < VehicleClassCount; ++c)
					{
						Found = Class == VehicleClassId(static_cast<EVehicleClass>(c)) ? c : Found;
					}
					if (Found == INDEX_NONE)
					{
						R.Error(FDataReader::Join(ItemPath, TEXT("veiculos")), FString::Printf(TEXT("classe \"%s\" não existe (carro, caminhao, onibus, servico)"), *Class));
						continue;
					}
					Type.VehicleMask |= static_cast<uint8>(1u << Found);
				}
			}
			if (Item->HasField(TEXT("calcada")))
			{
				R.Bool(Item, ItemPath, TEXT("calcada"), Type.bSidewalk);
			}
			if (Type.MedianM >= Type.WidthM * 0.5)
			{
				R.Error(FDataReader::Join(ItemPath, TEXT("canteiro_m")), TEXT("canteiro maior que metade da largura"));
			}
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
	R.OnlyFields(Root, TEXT(""), { TEXT("profundidade_max_celulas"), TEXT("inclinacao_max_graus"), TEXT("zonas") });
	FZonesConfig Config;
	R.Integer32(Root, TEXT(""), TEXT("profundidade_max_celulas"), 1, 8, Config.MaxDepthCells);
	R.Number(Root, TEXT(""), TEXT("inclinacao_max_graus"), 0.0, 89.0, Config.MaxSlopeDeg);

	TArray<TSharedPtr<FJsonValue>> Items;
	TMap<int32, FString> BuildingZoneIds;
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
			R.OnlyFields(Item, ItemPath, { TEXT("id"), TEXT("nome"), TEXT("papel"), TEXT("predios_de"), TEXT("nivel_minimo"), TEXT("nivel_maximo") });
			FZoneType Type;
			R.String(Item, ItemPath, TEXT("id"), Type.Id);
			R.String(Item, ItemPath, TEXT("nome"), Type.Name);
			// Densidade (ciclo 11): a zona de origem é resolvida depois, quando todas estão lidas.
			FString From;
			if (Item->HasField(TEXT("predios_de")) && R.String(Item, ItemPath, TEXT("predios_de"), From))
			{
				BuildingZoneIds.Add(Config.Types.Num(), From);
			}
			if (Item->HasField(TEXT("nivel_minimo")))
			{
				R.Integer32(Item, ItemPath, TEXT("nivel_minimo"), 1, 9, Type.MinLevel);
			}
			if (Item->HasField(TEXT("nivel_maximo")))
			{
				R.Integer32(Item, ItemPath, TEXT("nivel_maximo"), 1, 9, Type.MaxLevel);
			}
			if (Type.MinLevel > Type.MaxLevel)
			{
				R.Error(ItemPath, FString::Printf(TEXT("nivel_minimo %d acima do nivel_maximo %d"), Type.MinLevel, Type.MaxLevel));
			}
			FString Role;
			if (R.String(Item, ItemPath, TEXT("papel"), Role))
			{
				int32 Found = INDEX_NONE;
				for (int32 k = 0; k < ZoneRoleCount; ++k)
				{
					Found = Role == RoleIds[k] ? k : Found;
				}
				if (Found == INDEX_NONE)
				{
					R.Error(FDataReader::Join(ItemPath, TEXT("papel")), FString::Printf(TEXT("\"%s\" não é moradia, comercio, industria nem escritorio"), *Role));
				}
				else
				{
					Type.Role = static_cast<EZoneRole>(Found);
				}
			}
			if (!Type.Id.IsEmpty() && Config.FindType(Type.Id) != INDEX_NONE)
			{
				R.Error(FDataReader::Join(ItemPath, TEXT("id")), FString::Printf(TEXT("id repetido \"%s\""), *Type.Id));
				continue;
			}
			Config.Types.Add(Type);
		}
	}
	// Densidade (ciclo 11): a origem existe, tem o mesmo papel e usa os próprios prédios.
	for (const TPair<int32, FString>& Pair : BuildingZoneIds)
	{
		if (!Config.Types.IsValidIndex(Pair.Key))
		{
			continue;
		}
		FZoneType& Type = Config.Types[Pair.Key];
		const FString P = FDataReader::Join(FDataReader::Index(TEXT("zonas"), Pair.Key), TEXT("predios_de"));
		const int32 Source = Config.FindType(Pair.Value);
		if (Source == INDEX_NONE || Source == Pair.Key)
		{
			R.Error(P, FString::Printf(TEXT("\"%s\" não é outra zona"), *Pair.Value));
		}
		else if (Config.Types[Source].Role != Type.Role)
		{
			R.Error(P, FString::Printf(TEXT("\"%s\" tem outro papel"), *Pair.Value));
		}
		else if (BuildingZoneIds.Contains(Source))
		{
			R.Error(P, FString::Printf(TEXT("\"%s\" também usa prédios de outra zona"), *Pair.Value));
		}
		else
		{
			Type.BuildingZone = Source;
		}
	}
	for (int32 k = 0; k < RequiredRoles && Config.Types.Num() > 0; ++k)
	{
		if (!Config.Types.ContainsByPredicate([k](const FZoneType& Type) { return static_cast<int32>(Type.Role) == k; }))
		{
			R.Error(TEXT("zonas"), FString::Printf(TEXT("nenhuma zona com papel \"%s\" (a demanda precisa dos três)"), RoleIds[k]));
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
	R.OnlyFields(Root, TEXT(""), { TEXT("tipos"), TEXT("nivel_de_nascer") });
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
				TEXT("profundidade_celulas"), TEXT("altura_m"), TEXT("domicilios"), TEXT("vagas"), TEXT("manutencao_mes"), TEXT("recurso"), TEXT("producao_dia"),
				TEXT("classe"), TEXT("valor_minimo"), TEXT("clientes"), TEXT("precisa_avenida"), TEXT("de_carro"), TEXT("trafego") });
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
			R.Number(Item, ItemPath, TEXT("manutencao_mes"), 0.0, 1000000.0, Type.UpkeepPerMonth);
			if (Item->HasField(TEXT("recurso")))
			{
				FString ResourceName;
				R.String(Item, ItemPath, TEXT("recurso"), ResourceName);
				for (int32 k = 0; k < ResourceCount; ++k)
				{
					if (ResourceName == ResourceId(static_cast<EResource>(k)))
					{
						Type.Resource = k;
					}
				}
				if (Type.Resource == INDEX_NONE)
				{
					R.Error(FDataReader::Join(ItemPath, TEXT("recurso")), FString::Printf(TEXT("\"%s\" não é recurso"), *ResourceName));
				}
				R.Number(Item, ItemPath, TEXT("producao_dia"), 0.0, 1000000.0, Type.ProductionPerDay);
			}
			if (R.String(Item, ItemPath, TEXT("zona"), ZoneId))
			{
				Type.Zone = Zones.FindType(ZoneId);
				if (Type.Zone == INDEX_NONE)
				{
					R.Error(FDataReader::Join(ItemPath, TEXT("zona")), FString::Printf(TEXT("\"%s\" não está no zonas.json"), *ZoneId));
				}
			}
			// Classe (M14): sem o campo, moradia e escritório são da média; comércio e indústria aceitam a baixa.
			const EZoneRole Role = Zones.Types.IsValidIndex(Type.Zone) ? Zones.Types[Type.Zone].Role : EZoneRole::Housing;
			Type.Class = (Role == EZoneRole::Housing || Role == EZoneRole::Office) ? static_cast<int32>(ECitizenClass::Middle) : static_cast<int32>(ECitizenClass::Low);
			if (Item->HasField(TEXT("classe")))
			{
				FString ClassId;
				R.String(Item, ItemPath, TEXT("classe"), ClassId);
				Type.Class = FindCitizenClass(ClassId);
				if (Type.Class == INDEX_NONE)
				{
					R.Error(FDataReader::Join(ItemPath, TEXT("classe")), FString::Printf(TEXT("\"%s\" não é baixa, media nem alta"), *ClassId));
					Type.Class = static_cast<int32>(ECitizenClass::Middle);
				}
			}
			if (Item->HasField(TEXT("valor_minimo")))
			{
				R.Number(Item, ItemPath, TEXT("valor_minimo"), 0.0, 10000.0, Type.ValueMinimum);
			}
			// Comércio por tipo (M15).
			if (Item->HasField(TEXT("clientes")))
			{
				TArray<FString> Clients;
				R.StringList(Item, ItemPath, TEXT("clientes"), 1, Clients);
				Type.ClientMask = 0;
				for (const FString& Client : Clients)
				{
					const int32 Class = FindCitizenClass(Client);
					if (Class == INDEX_NONE)
					{
						R.Error(FDataReader::Join(ItemPath, TEXT("clientes")), FString::Printf(TEXT("\"%s\" não é baixa, media nem alta"), *Client));
						continue;
					}
					Type.ClientMask |= static_cast<uint8>(1u << Class);
				}
			}
			if (Item->HasField(TEXT("precisa_avenida")))
			{
				R.Bool(Item, ItemPath, TEXT("precisa_avenida"), Type.bNeedsAvenue);
			}
			if (Item->HasField(TEXT("de_carro")))
			{
				R.Bool(Item, ItemPath, TEXT("de_carro"), Type.bNeedsCar);
			}
			if (Item->HasField(TEXT("trafego")))
			{
				R.Number(Item, ItemPath, TEXT("trafego"), 0.0, 100.0, Type.TrafficFactor);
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
		// Prédio sobe e desce de nível dentro da zona (M14: pode mudar de tamanho, reconstruindo): todo nível acima
		// do 1 precisa do nível de baixo da mesma zona e recurso; na moradia, também da mesma classe (quem mora
		// fica na classe; o emprego pode subir de classe, como o escritório que vira torre corporativa).
		auto IsHousing = [&Zones](int32 Zone) { return Zones.Types.IsValidIndex(Zone) && Zones.Types[Zone].Role == EZoneRole::Housing; };
		for (const FBuildingType& Type : Config.Types)
		{
			bool bBelow = false;
			for (int32 Class = 0; Class < CitizenClassCount; ++Class)
			{
				bBelow |= (!IsHousing(Type.Zone) || Class == Type.Class) && Config.TypesFor(Type.Zone, Class, Type.Level - 1, Type.Resource).Num() > 0;
			}
			if (Type.Level > 1 && !bBelow)
			{
				R.Error(TEXT("tipos"), FString::Printf(TEXT("\"%s\" é nível %d, mas não há nível %d da mesma zona%s"),
					*Type.Id, Type.Level, Type.Level - 1, IsHousing(Type.Zone) ? TEXT(" e classe") : TEXT("")));
			}
		}
		// Toda zona precisa de pelo menos um prédio de nível 1 para crescer; na moradia, cada classe que existe nela também.
		// A zona de densidade (ciclo 11) usa os da origem, conferida no zonas.json.
		for (int32 Zone = 0; Zone < Zones.Types.Num(); ++Zone)
		{
			if (Zones.Types[Zone].BuildingZone != INDEX_NONE)
			{
				continue;
			}
			if (!Config.Types.ContainsByPredicate([Zone](const FBuildingType& Type) { return Type.Zone == Zone && Type.Level == 1; }))
			{
				R.Error(TEXT("tipos"), FString::Printf(TEXT("a zona \"%s\" não tem prédio de nível 1"), *Zones.Types[Zone].Id));
			}
			for (int32 Class = 0; Class < CitizenClassCount && Zones.Types[Zone].Role == EZoneRole::Housing; ++Class)
			{
				if (Config.MaxLevelOf(Zone, Class) > 0 && Config.TypesFor(Zone, Class, 1).Num() == 0)
				{
					R.Error(TEXT("tipos"), FString::Printf(TEXT("a zona \"%s\" tem prédio da classe %s mas nenhum de nível 1"), *Zones.Types[Zone].Id, ClassIds[Class]));
				}
			}
		}
	}
	// Nível de nascer por marco (M14): o marco é conferido depois, com o progressao.json lido.
	TArray<TSharedPtr<FJsonValue>> Births;
	if (Root->HasField(TEXT("nivel_de_nascer")) && R.Array(Root, TEXT(""), TEXT("nivel_de_nascer"), 0, 64, Births))
	{
		for (int32 i = 0; i < Births.Num(); ++i)
		{
			const FString ItemPath = FDataReader::Index(TEXT("nivel_de_nascer"), i);
			const TSharedPtr<FJsonObject> Item = Births[i].IsValid() ? Births[i]->AsObject() : nullptr;
			if (!Item.IsValid())
			{
				R.Error(ItemPath, TEXT("esperado objeto"));
				continue;
			}
			R.OnlyFields(Item, ItemPath, { TEXT("marco"), TEXT("zona"), TEXT("classe"), TEXT("nivel") });
			FBirthLevel Rule;
			FString ZoneId;
			R.String(Item, ItemPath, TEXT("marco"), Rule.MilestoneId);
			R.Integer32(Item, ItemPath, TEXT("nivel"), 1, 5, Rule.Level);
			if (R.String(Item, ItemPath, TEXT("zona"), ZoneId))
			{
				Rule.Zone = Zones.FindType(ZoneId);
				if (Rule.Zone == INDEX_NONE)
				{
					R.Error(FDataReader::Join(ItemPath, TEXT("zona")), FString::Printf(TEXT("\"%s\" não está no zonas.json"), *ZoneId));
					continue;
				}
			}
			if (Item->HasField(TEXT("classe")))
			{
				FString ClassId;
				R.String(Item, ItemPath, TEXT("classe"), ClassId);
				Rule.Class = FindCitizenClass(ClassId);
				if (Rule.Class == INDEX_NONE)
				{
					R.Error(FDataReader::Join(ItemPath, TEXT("classe")), FString::Printf(TEXT("\"%s\" não é baixa, media nem alta"), *ClassId));
					continue;
				}
			}
			bool bHasType = false;
			for (int32 Class = 0; Class < CitizenClassCount; ++Class)
			{
				bHasType |= (Rule.Class == INDEX_NONE || Rule.Class == Class) && Config.TypesFor(Rule.Zone, Class, Rule.Level).Num() > 0;
			}
			if (!bHasType)
			{
				R.Error(ItemPath, FString::Printf(TEXT("não há prédio de nível %d para nascer"), Rule.Level));
			}
			Config.BirthLevels.Add(Rule);
		}
	}

	if (R.ErrorCount() > 0)
	{
		return false;
	}
	Config.LinkZones(Zones);
	Out = MoveTemp(Config);
	return true;
}

void FBuildingsConfig::LinkZones(const FZonesConfig& Zones)
{
	const int32 Count = Zones.Types.Num();
	ZoneTypes.SetNum(Count);
	ZoneMinLevel.SetNum(Count);
	ZoneMaxLevel.SetNum(Count);
	for (int32 Zone = 0; Zone < Count; ++Zone)
	{
		const FZoneType& Type = Zones.Types[Zone];
		ZoneTypes[Zone] = Type.BuildingZone != INDEX_NONE ? Type.BuildingZone : Zone;
		ZoneMinLevel[Zone] = Type.MinLevel;
		ZoneMaxLevel[Zone] = Type.MaxLevel;
	}
}

bool FCityData::ParseEconomy(const FString& Text, FEconomyConfig& Out, TArray<FString>& OutErrors)
{
	FDataReader R(EconomyFile, OutErrors);
	const TSharedPtr<FJsonObject> Root = R.ParseText(Text);
	if (!Root.IsValid())
	{
		return false;
	}
	R.OnlyFields(Root, TEXT(""), { TEXT("populacao"), TEXT("demanda"), TEXT("impostos"), TEXT("falencia") , TEXT("migracao"), TEXT("classes"), TEXT("emprestimos"), TEXT("condominio"), TEXT("verba") });
	FEconomyConfig C;

	TSharedPtr<FJsonObject> Population;
	if (R.Object(Root, TEXT(""), TEXT("populacao"), Population))
	{
		const FString P = TEXT("populacao");
		R.OnlyFields(Population, P, { TEXT("pessoas_por_domicilio"), TEXT("fracao_que_trabalha"), TEXT("mudanca_por_dia") });
		R.Number(Population, P, TEXT("pessoas_por_domicilio"), 0.5, 20.0, C.PeoplePerHousehold);
		R.Number(Population, P, TEXT("fracao_que_trabalha"), 0.0, 1.0, C.WorkingShare);
		R.Number(Population, P, TEXT("mudanca_por_dia"), 0.001, 1.0, C.MoveInPerDay);
	}
	TSharedPtr<FJsonObject> Migration;
	if (R.Object(Root, TEXT(""), TEXT("migracao"), Migration))
	{
		const FString P = TEXT("migracao");
		R.OnlyFields(Migration, P, { TEXT("rodovia_dia"), TEXT("sem_conexao_dia"), TEXT("felicidade_minima"), TEXT("felicidade_cheia"), TEXT("desemprego_que_para"),
			TEXT("saida_por_dia"), TEXT("felicidade_que_expulsa") });
		R.Number(Migration, P, TEXT("rodovia_dia"), 0.0, 1e9, C.HighwayMigrationPerDay);
		R.Number(Migration, P, TEXT("sem_conexao_dia"), 0.0, 1e12, C.NoConnectionMigrationPerDay);
		R.Number(Migration, P, TEXT("felicidade_minima"), 0.0, 1.0, C.MigrationHappyMin);
		R.Number(Migration, P, TEXT("felicidade_cheia"), 0.0, 1.0, C.MigrationHappyFull);
		R.Number(Migration, P, TEXT("desemprego_que_para"), 0.01, 100.0, C.MigrationUnemploymentStop);
		R.Number(Migration, P, TEXT("saida_por_dia"), 0.0, 1.0, C.LeavePerDay);
		R.Number(Migration, P, TEXT("felicidade_que_expulsa"), 0.0, 1.0, C.LeaveBelowHappiness);
	}

	TSharedPtr<FJsonObject> Demand;
	if (R.Object(Root, TEXT(""), TEXT("demanda"), Demand))
	{
		const FString P = TEXT("demanda");
		R.OnlyFields(Demand, P, { TEXT("base"), TEXT("peso_vagas_livres"), TEXT("peso_desemprego"), TEXT("moradores_por_vaga_comercial"),
			TEXT("fracao_das_vagas_na_industria"), TEXT("fracao_das_vagas_no_escritorio"), TEXT("escala_minima"), TEXT("predios_por_dia_com_demanda_cheia"),
			TEXT("comercio"), TEXT("espalhamento") });
		// Espalhamento (11.2), opcional: sem o bloco, o lote é sorteado sem peso, como antes.
		TSharedPtr<FJsonObject> Spread;
		if (Demand->HasField(TEXT("espalhamento")) && R.Object(Demand, P, TEXT("espalhamento"), Spread))
		{
			const FString SP = TEXT("demanda.espalhamento");
			R.OnlyFields(Spread, SP, { TEXT("densidade_meia"), TEXT("borda_peso_por_domicilio") });
			R.Number(Spread, SP, TEXT("densidade_meia"), 1.0, 100000.0, C.SpreadDensityHalf);
			R.Number(Spread, SP, TEXT("borda_peso_por_domicilio"), 0.0, 100.0, C.EdgePenaltyPerHousehold);
		}
		// Comércio por tipo (M15), opcional.
		TSharedPtr<FJsonObject> Commerce;
		if (Demand->HasField(TEXT("comercio")) && R.Object(Demand, P, TEXT("comercio"), Commerce))
		{
			const FString CP = TEXT("demanda.comercio");
			R.OnlyFields(Commerce, CP, { TEXT("raio_dos_clientes_m"), TEXT("peso_do_mesmo_tipo_perto"), TEXT("avenida_kmh") });
			R.Number(Commerce, CP, TEXT("raio_dos_clientes_m"), 64.0, 10000.0, C.CommerceClientRadiusM);
			R.Number(Commerce, CP, TEXT("peso_do_mesmo_tipo_perto"), 0.0, 100.0, C.CommerceSameTypePenalty);
			R.Number(Commerce, CP, TEXT("avenida_kmh"), 10.0, 200.0, C.CommerceAvenueKmh);
		}
		TSharedPtr<FJsonObject> Base;
		if (R.Object(Demand, P, TEXT("base"), Base))
		{
			R.OnlyFields(Base, TEXT("demanda.base"), { RoleIds[0], RoleIds[1], RoleIds[2], RoleIds[3] });
			for (int32 k = 0; k < ZoneRoleCount; ++k)
			{
				if (k < RequiredRoles || Base->HasField(RoleIds[k]))
				{
					R.Number(Base, TEXT("demanda.base"), RoleIds[k], -1.0, 1.0, C.DemandBase[k]);
				}
			}
		}
		if (Demand->HasField(TEXT("fracao_das_vagas_no_escritorio")))
		{
			R.Number(Demand, P, TEXT("fracao_das_vagas_no_escritorio"), 0.0, 1.0, C.OfficeShareOfJobs);
		}
		R.Number(Demand, P, TEXT("peso_vagas_livres"), 0.0, 10.0, C.FreeJobsWeight);
		R.Number(Demand, P, TEXT("peso_desemprego"), 0.0, 10.0, C.UnemploymentWeight);
		R.Number(Demand, P, TEXT("moradores_por_vaga_comercial"), 0.5, 100.0, C.ResidentsPerCommercialJob);
		R.Number(Demand, P, TEXT("fracao_das_vagas_na_industria"), 0.0, 1.0, C.IndustryShareOfJobs);
		R.Number(Demand, P, TEXT("escala_minima"), 1.0, 100000.0, C.MinScale);
		R.Number(Demand, P, TEXT("predios_por_dia_com_demanda_cheia"), 0.0, 1000.0, C.BuildingsPerDayAtFullDemand);
	}

	TSharedPtr<FJsonObject> Taxes;
	if (R.Object(Root, TEXT(""), TEXT("impostos"), Taxes))
	{
		const FString P = TEXT("impostos");
		R.OnlyFields(Taxes, P, { TEXT("padrao_percentual"), TEXT("minimo_percentual"), TEXT("maximo_percentual"),
			TEXT("renda_tributavel_por_domicilio_mes"), TEXT("renda_tributavel_por_vaga_mes"), TEXT("efeito_na_demanda_por_ponto") });
		R.Integer32(Taxes, P, TEXT("minimo_percentual"), -100, 100, C.MinTax);
		R.Integer32(Taxes, P, TEXT("maximo_percentual"), 0, 100, C.MaxTax);
		R.Integer32(Taxes, P, TEXT("padrao_percentual"), -100, 100, C.DefaultTax);
		R.Number(Taxes, P, TEXT("renda_tributavel_por_domicilio_mes"), 0.0, 1000000.0, C.TaxableIncomePerHousehold);
		R.Number(Taxes, P, TEXT("renda_tributavel_por_vaga_mes"), 0.0, 1000000.0, C.TaxableIncomePerJob);
		R.Number(Taxes, P, TEXT("efeito_na_demanda_por_ponto"), 0.0, 1.0, C.DemandPerTaxPoint);
		if (C.MinTax > C.DefaultTax || C.DefaultTax > C.MaxTax)
		{
			R.Error(TEXT("impostos.padrao_percentual"), TEXT("precisa ficar entre o mínimo e o máximo"));
		}
	}

	// Verba por serviço (ciclo 5): sem o objeto, de 50% a 150% em passos de 10.
	TSharedPtr<FJsonObject> Funding;
	if (Root->HasField(TEXT("verba")) && R.Object(Root, TEXT(""), TEXT("verba"), Funding))
	{
		const FString P = TEXT("verba");
		R.OnlyFields(Funding, P, { TEXT("minima_percentual"), TEXT("maxima_percentual"), TEXT("passo_percentual") });
		R.Integer32(Funding, P, TEXT("minima_percentual"), 0, 100, C.FundingMin);
		R.Integer32(Funding, P, TEXT("maxima_percentual"), 100, 300, C.FundingMax);
		R.Integer32(Funding, P, TEXT("passo_percentual"), 1, 100, C.FundingStep);
	}

	// Classes (M14): sem o objeto, as três ficam com o padrão e a nota do lugar não pesa (dados de teste).
	TSharedPtr<FJsonObject> Classes;
	if (Root->HasField(TEXT("classes")) && R.Object(Root, TEXT(""), TEXT("classes"), Classes))
	{
		R.OnlyFields(Classes, TEXT("classes"), { ClassIds[0], ClassIds[1], ClassIds[2] });
		for (int32 Class = 0; Class < CitizenClassCount; ++Class)
		{
			const FString P = FDataReader::Join(TEXT("classes"), ClassIds[Class]);
			TSharedPtr<FJsonObject> Item;
			if (!R.Object(Classes, TEXT("classes"), ClassIds[Class], Item))
			{
				continue;
			}
			FEconomyConfig::FClass& Target = C.Classes[Class];
			R.OnlyFields(Item, P, { TEXT("nome"), TEXT("fracao_com_carro"), TEXT("renda"), TEXT("nota") });
			R.String(Item, P, TEXT("nome"), Target.Name);
			R.Number(Item, P, TEXT("fracao_com_carro"), 0.0, 1.0, Target.CarShare);
			R.Number(Item, P, TEXT("renda"), 0.0, 100.0, Target.IncomeFactor);
			TSharedPtr<FJsonObject> Score;
			if (R.Object(Item, P, TEXT("nota"), Score))
			{
				const FString ScorePath = FDataReader::Join(P, TEXT("nota"));
				R.OnlyFields(Score, ScorePath, { LayerIds[0], LayerIds[1], LayerIds[2], LayerIds[3], LayerIds[4], LayerIds[5], TEXT("base") });
				if (Score->HasField(TEXT("base")))
				{
					R.Number(Score, ScorePath, TEXT("base"), -10.0, 10.0, Target.BaseScore);
				}
				for (int32 Layer = 0; Layer < ClassLayerCount; ++Layer)
				{
					R.Number(Score, ScorePath, LayerIds[Layer], -10.0, 10.0, Target.Weight[Layer]);
				}
			}
		}
	}

	TSharedPtr<FJsonObject> Bankruptcy;
	if (R.Object(Root, TEXT(""), TEXT("falencia"), Bankruptcy))
	{
		R.OnlyFields(Bankruptcy, TEXT("falencia"), { TEXT("meses_no_vermelho") });
		R.Integer32(Bankruptcy, TEXT("falencia"), TEXT("meses_no_vermelho"), 1, 120, C.BankruptMonths);
	}

	// Condomínio (M18): opcional; sem o bloco, não há condomínio.
	if (Root->HasField(TEXT("condominio")))
	{
		TSharedPtr<FJsonObject> Condo;
		if (R.Object(Root, TEXT(""), TEXT("condominio"), Condo))
		{
			const FString P = TEXT("condominio");
			R.OnlyFields(Condo, P, { TEXT("mensalidade_padrao"), TEXT("custo_por_domicilio"), TEXT("custo_base"), TEXT("custo_por_metro_de_muro") });
			C.bCondos = true;
			R.Number(Condo, P, TEXT("mensalidade_padrao"), 0.0, 1e6, C.CondoDefaultFee);
			R.Number(Condo, P, TEXT("custo_por_domicilio"), 0.0, 1e6, C.CondoCostPerHousehold);
			R.Number(Condo, P, TEXT("custo_base"), 0.0, 1e8, C.CondoBaseCost);
			R.Number(Condo, P, TEXT("custo_por_metro_de_muro"), 0.0, 1e6, C.CondoWallCostPerM);
		}
	}

	// Banco (M18): opcional; sem o bloco, não há empréstimo.
	if (Root->HasField(TEXT("emprestimos")))
	{
		TSharedPtr<FJsonObject> Loans;
		if (R.Object(Root, TEXT(""), TEXT("emprestimos"), Loans))
		{
			R.OnlyFields(Loans, TEXT("emprestimos"), { TEXT("opcoes"), TEXT("maximo_ativos") });
			R.Integer32(Loans, TEXT("emprestimos"), TEXT("maximo_ativos"), 1, 20, C.MaxLoans);
			TArray<TSharedPtr<FJsonValue>> Options;
			if (R.Array(Loans, TEXT("emprestimos"), TEXT("opcoes"), 1, 10, Options))
			{
				for (int32 i = 0; i < Options.Num(); ++i)
				{
					const FString ItemPath = FDataReader::Index(TEXT("emprestimos.opcoes"), i);
					const TSharedPtr<FJsonObject>* Item = nullptr;
					if (!Options[i].IsValid() || !Options[i]->TryGetObject(Item))
					{
						R.Error(ItemPath, TEXT("esperado objeto"));
						continue;
					}
					R.OnlyFields(*Item, ItemPath, { TEXT("valor"), TEXT("meses"), TEXT("juros_mes") });
					FEconomyConfig::FLoanOption Option;
					R.Integer(*Item, ItemPath, TEXT("valor"), 1, 1000000000, Option.Amount);
					R.Integer32(*Item, ItemPath, TEXT("meses"), 1, 600, Option.Months);
					R.Number(*Item, ItemPath, TEXT("juros_mes"), 0.0, 0.5, Option.MonthlyRate);
					C.LoanOptions.Add(Option);
				}
			}
		}
	}

	if (R.ErrorCount() > 0)
	{
		return false;
	}
	Out = C;
	return true;
}

bool FCityData::ParseServices(const FString& UtilitiesText, const FString& ServicesText, FServicesConfig& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	FServicesConfig Config;
	{
		FDataReader R(UtilitiesFile, OutErrors);
		const TSharedPtr<FJsonObject> Root = R.ParseText(UtilitiesText);
		if (Root.IsValid())
		{
			R.OnlyFields(Root, TEXT(""), { TEXT("consumo_por_domicilio"), TEXT("consumo_por_vaga"), TEXT("dias_ate_abandonar"),
				TEXT("dias_abandonado_ate_sumir"), TEXT("predios"), TEXT("esgoto"), TEXT("lixo"), TEXT("correio"), TEXT("incendio") });
			// M15: esgoto, lixo e correio, opcionais (os dados de teste não têm).
			TSharedPtr<FJsonObject> Sewage;
			if (Root->HasField(TEXT("esgoto")) && R.Object(Root, TEXT(""), TEXT("esgoto"), Sewage))
			{
				R.OnlyFields(Sewage, TEXT("esgoto"), { TEXT("poluicao_por_consumo"), TEXT("felicidade_sem") });
				R.Number(Sewage, TEXT("esgoto"), TEXT("poluicao_por_consumo"), 0.0, 100.0, Config.SewagePollutionPerConsumption);
				R.Number(Sewage, TEXT("esgoto"), TEXT("felicidade_sem"), 0.0, 1.0, Config.NoSewageHappiness);
			}
			TSharedPtr<FJsonObject> Garbage;
			if (Root->HasField(TEXT("lixo")) && R.Object(Root, TEXT(""), TEXT("lixo"), Garbage))
			{
				R.OnlyFields(Garbage, TEXT("lixo"), { TEXT("por_predio_dia"), TEXT("custo_sem_destino"), TEXT("acumulo") });
				R.Number(Garbage, TEXT("lixo"), TEXT("por_predio_dia"), 0.0, 1000.0, Config.GarbagePerBuildingDay);
				R.Number(Garbage, TEXT("lixo"), TEXT("custo_sem_destino"), 0.0, 100000.0, Config.GarbageExportCostPerUnit);
				// Ciclo 18: lixo que acumula no prédio sem coleta, opcional.
				TSharedPtr<FJsonObject> Trash;
				if (Garbage->HasField(TEXT("acumulo")) && R.Object(Garbage, TEXT("lixo"), TEXT("acumulo"), Trash))
				{
					const FString P = TEXT("lixo.acumulo");
					R.OnlyFields(Trash, P, { TEXT("dias_para_sujar"), TEXT("valor_perdido"), TEXT("felicidade_perdida"), TEXT("populacao_minima") });
					R.Integer32(Trash, P, TEXT("dias_para_sujar"), 1, 365, Config.TrashDaysToDirty);
					R.Number(Trash, P, TEXT("valor_perdido"), 0.0, 1000.0, Config.TrashValue);
					R.Number(Trash, P, TEXT("felicidade_perdida"), 0.0, 1.0, Config.TrashHappiness);
					R.Integer(Trash, P, TEXT("populacao_minima"), 0, 10000000, Config.TrashMinPopulation);
				}
			}
			// Ciclo 7: incêndio, opcional (os dados de teste não têm).
			TSharedPtr<FJsonObject> Fire;
			if (Root->HasField(TEXT("incendio")) && R.Object(Root, TEXT(""), TEXT("incendio"), Fire))
			{
				const FString P = TEXT("incendio");
				R.OnlyFields(Fire, P, { TEXT("chance_dia_sem_bombeiro"), TEXT("chance_dia_com_bombeiro"), TEXT("dias_para_queimar"), TEXT("chance_de_passar"),
					TEXT("distancia_de_passar_m"), TEXT("populacao_minima") });
				R.Number(Fire, P, TEXT("chance_dia_sem_bombeiro"), 0.0, 1.0, Config.FireChanceUncovered);
				R.Number(Fire, P, TEXT("chance_dia_com_bombeiro"), 0.0, 1.0, Config.FireChanceCovered);
				R.Integer32(Fire, P, TEXT("dias_para_queimar"), 1, 365, Config.FireDaysToBurn);
				R.Number(Fire, P, TEXT("chance_de_passar"), 0.0, 1.0, Config.FireSpreadChance);
				R.Number(Fire, P, TEXT("distancia_de_passar_m"), 0.0, 200.0, Config.FireSpreadM);
				if (Fire->HasField(TEXT("populacao_minima")))
				{
					R.Integer(Fire, P, TEXT("populacao_minima"), 0, 10000000, Config.FireMinPopulation);
				}
			}
			TSharedPtr<FJsonObject> Post;
			if (Root->HasField(TEXT("correio")) && R.Object(Root, TEXT(""), TEXT("correio"), Post))
			{
				R.OnlyFields(Post, TEXT("correio"), { TEXT("escritorio_a_partir_do_nivel") });
				R.Integer32(Post, TEXT("correio"), TEXT("escritorio_a_partir_do_nivel"), 1, 99, Config.OfficePostLevel);
			}
			R.Number(Root, TEXT(""), TEXT("consumo_por_domicilio"), 0.0, 1000.0, Config.ConsumptionPerHousehold);
			R.Number(Root, TEXT(""), TEXT("consumo_por_vaga"), 0.0, 1000.0, Config.ConsumptionPerJob);
			R.Integer32(Root, TEXT(""), TEXT("dias_ate_abandonar"), 1, 3650, Config.DaysToAbandon);
			R.Integer32(Root, TEXT(""), TEXT("dias_abandonado_ate_sumir"), 1, 3650, Config.DaysToVanish);
			ReadPublicBuildings(R, Root, true, Config);
		}
	}
	{
		FDataReader R(ServicesFile, OutErrors);
		const TSharedPtr<FJsonObject> Root = R.ParseText(ServicesText);
		if (Root.IsValid())
		{
			R.OnlyFields(Root, TEXT(""), { TEXT("predios") });
			ReadPublicBuildings(R, Root, false, Config);
		}
	}
	for (const EServiceKind Kind : { EServiceKind::Power, EServiceKind::Water })
	{
		if (OutErrors.Num() == ErrorsBefore && !Config.Types.ContainsByPredicate([Kind](const FPublicBuildingType& Type) { return Type.Service == Kind; }))
		{
			OutErrors.Add(FString::Printf(TEXT("%s: falta um prédio de %s (sem ele nada cresce)"), UtilitiesFile, ServiceIds[static_cast<int32>(Kind)]));
		}
	}
	if (OutErrors.Num() > ErrorsBefore)
	{
		return false;
	}
	Out = MoveTemp(Config);
	return true;
}

bool FCityData::ParseTraffic(const FString& Text, FTrafficConfig& Out, TArray<FString>& OutErrors)
{
	FDataReader R(TrafficFile, OutErrors);
	const int32 ErrorsBefore = OutErrors.Num();
	const TSharedPtr<FJsonObject> Root = R.ParseText(Text);
	if (!Root.IsValid())
	{
		return false;
	}
	R.OnlyFields(Root, TEXT(""), { TEXT("veiculo"), TEXT("viagens"), TEXT("cruzamento"), TEXT("rotas"), TEXT("efeito"), TEXT("por_hora"),
		TEXT("pedestres"), TEXT("servico_publico"), TEXT("onibus"), TEXT("pedagio") });
	FTrafficConfig C;
	if (Root->HasField(TEXT("por_hora")))
	{
		TArray<TSharedPtr<FJsonValue>> Hours;
		if (R.Array(Root, TEXT(""), TEXT("por_hora"), 24, 24, Hours))
		{
			for (int32 h = 0; h < 24; ++h)
			{
				double V = 1.0;
				if (!Hours[h].IsValid() || !Hours[h]->TryGetNumber(V) || V < 0.0 || V > 10.0)
				{
					R.Error(FString::Printf(TEXT("por_hora[%d]"), h), TEXT("esperado número de 0 a 10"));
				}
				C.HourlyTrips[h] = V;
			}
		}
	}

	TSharedPtr<FJsonObject> Vehicle;
	if (R.Object(Root, TEXT(""), TEXT("veiculo"), Vehicle))
	{
		R.OnlyFields(Vehicle, TEXT("veiculo"), { TEXT("comprimento_m"), TEXT("distancia_minima_m"), TEXT("aceleracao_ms2") });
		R.Number(Vehicle, TEXT("veiculo"), TEXT("comprimento_m"), 1.0, 30.0, C.VehicleLengthM);
		R.Number(Vehicle, TEXT("veiculo"), TEXT("distancia_minima_m"), 0.1, 30.0, C.MinGapM);
		R.Number(Vehicle, TEXT("veiculo"), TEXT("aceleracao_ms2"), 0.1, 20.0, C.AccelerationMs2);
	}

	TSharedPtr<FJsonObject> Trips;
	if (R.Object(Root, TEXT(""), TEXT("viagens"), Trips))
	{
		const FString P = TEXT("viagens");
		R.OnlyFields(Trips, P, { TEXT("pessoas_por_veiculo"), TEXT("intervalo_entre_viagens_s"), TEXT("fracao_compras"), TEXT("fator_atraso"),
			TEXT("folga_atraso_s"), TEXT("espera_max_s"), TEXT("limite_veiculos") });
		R.Number(Trips, P, TEXT("pessoas_por_veiculo"), 1.0, 10000.0, C.PeoplePerVehicle);
		R.Number(Trips, P, TEXT("intervalo_entre_viagens_s"), 1.0, 100000.0, C.SecondsBetweenTrips);
		R.Number(Trips, P, TEXT("fracao_compras"), 0.0, 1.0, C.ShoppingShare);
		R.Number(Trips, P, TEXT("fator_atraso"), 1.0, 100.0, C.LateFactor);
		R.Number(Trips, P, TEXT("folga_atraso_s"), 0.0, 3600.0, C.LateAllowanceS);
		R.Number(Trips, P, TEXT("espera_max_s"), 1.0, 3600.0, C.MaxWaitS);
		R.Integer32(Trips, P, TEXT("limite_veiculos"), 0, 100000, C.MaxVehicles);
	}

	TSharedPtr<FJsonObject> Node;
	if (R.Object(Root, TEXT(""), TEXT("cruzamento"), Node))
	{
		R.OnlyFields(Node, TEXT("cruzamento"), { TEXT("vazao_por_segundo"), TEXT("vazao_sinal"), TEXT("vazao_pare"), TEXT("vazao_rotatoria"),
			TEXT("amarelo_s"), TEXT("ciclo_min_s"), TEXT("ciclo_max_s"), TEXT("perda_por_fase_s"), TEXT("espera_pare_s"),
			TEXT("custo_sinal"), TEXT("custo_pare"), TEXT("custo_preferencia"), TEXT("custo_rotatoria"), TEXT("custo_faixa_pedestre"),
			TEXT("custo_ajuste_sinal") });
		R.Number(Node, TEXT("cruzamento"), TEXT("vazao_por_segundo"), 0.1, 1000.0, C.NodeThroughputPerS);
		// M13: controles do cruzamento; cada campo é opcional, o padrão está no FTrafficConfig.
		const TPair<const TCHAR*, double*> Optional[] = { { TEXT("vazao_sinal"), &C.SignalThroughput }, { TEXT("vazao_pare"), &C.StopThroughput },
			{ TEXT("amarelo_s"), &C.YellowS }, { TEXT("ciclo_min_s"), &C.SignalCycleMinS }, { TEXT("ciclo_max_s"), &C.SignalCycleMaxS },
			{ TEXT("perda_por_fase_s"), &C.SignalLostPerPhaseS }, { TEXT("espera_pare_s"), &C.StopWaitS } };
		for (const TPair<const TCHAR*, double*>& Field : Optional)
		{
			if (Node->HasField(Field.Key))
			{
				R.Number(Node, TEXT("cruzamento"), Field.Key, 0.0, 600.0, *Field.Value);
			}
		}
		const TPair<const TCHAR*, double*> Costs[] = { { TEXT("custo_sinal"), &C.SignalCost }, { TEXT("custo_pare"), &C.StopCost },
			{ TEXT("custo_preferencia"), &C.YieldCost }, { TEXT("custo_faixa_pedestre"), &C.CrossingCost }, { TEXT("custo_ajuste_sinal"), &C.SignalTimingCost } };
		for (const TPair<const TCHAR*, double*>& Field : Costs)
		{
			if (Node->HasField(Field.Key))
			{
				R.Number(Node, TEXT("cruzamento"), Field.Key, 0.0, 1000000.0, *Field.Value);
			}
		}
		if (Node->HasField(TEXT("custo_rotatoria")))
		{
			TArray<TSharedPtr<FJsonValue>> Sizes;
			if (R.Array(Node, TEXT("cruzamento"), TEXT("custo_rotatoria"), 3, 3, Sizes))
			{
				for (int32 i = 0; i < 3; ++i)
				{
					double V = 0.0;
					if (!Sizes[i].IsValid() || !Sizes[i]->TryGetNumber(V) || V < 0.0 || V > 1000000.0)
					{
						R.Error(FString::Printf(TEXT("cruzamento.custo_rotatoria[%d]"), i), TEXT("esperado número de 0 a 1000000"));
						continue;
					}
					C.RoundaboutCost[i] = V;
				}
			}
		}
		if (Node->HasField(TEXT("vazao_rotatoria")))
		{
			TArray<TSharedPtr<FJsonValue>> Sizes;
			if (R.Array(Node, TEXT("cruzamento"), TEXT("vazao_rotatoria"), 3, 3, Sizes))
			{
				for (int32 i = 0; i < 3; ++i)
				{
					double V = 1.0;
					if (!Sizes[i].IsValid() || !Sizes[i]->TryGetNumber(V) || V <= 0.0 || V > 10.0)
					{
						R.Error(FString::Printf(TEXT("cruzamento.vazao_rotatoria[%d]"), i), TEXT("esperado número de 0 a 10"));
						continue;
					}
					C.RoundaboutThroughput[i] = V;
				}
			}
		}
		if (C.SignalCycleMinS < 10.0 || C.SignalCycleMaxS < C.SignalCycleMinS)
		{
			R.Error(TEXT("cruzamento.ciclo_min_s"), TEXT("ciclo mínimo de 10 s e o máximo acima do mínimo"));
		}
	}

	TSharedPtr<FJsonObject> Routes;
	if (R.Object(Root, TEXT(""), TEXT("rotas"), Routes))
	{
		R.OnlyFields(Routes, TEXT("rotas"), { TEXT("peso_congestionamento"), TEXT("recalcular_congestionamento_s"), TEXT("valor_do_tempo_por_hora") });
		if (Routes->HasField(TEXT("valor_do_tempo_por_hora")))
		{
			R.Number(Routes, TEXT("rotas"), TEXT("valor_do_tempo_por_hora"), 0.01, 1000000.0, C.ValueOfTimePerHour);
		}
		R.Number(Routes, TEXT("rotas"), TEXT("peso_congestionamento"), 0.0, 100.0, C.CongestionWeight);
		R.Number(Routes, TEXT("rotas"), TEXT("recalcular_congestionamento_s"), 0.05, 3600.0, C.CongestionRefreshS);
	}

	if (Root->HasField(TEXT("pedestres")))
	{
		TSharedPtr<FJsonObject> Walk;
		if (R.Object(Root, TEXT(""), TEXT("pedestres"), Walk))
		{
			R.OnlyFields(Walk, TEXT("pedestres"), { TEXT("pessoas_por_agente"), TEXT("velocidade_ms"), TEXT("distancia_max_m"), TEXT("fracao_a_pe"), TEXT("limite_agentes") });
			R.Number(Walk, TEXT("pedestres"), TEXT("pessoas_por_agente"), 1.0, 100.0, C.PedestrianGroup);
			R.Number(Walk, TEXT("pedestres"), TEXT("velocidade_ms"), 0.3, 5.0, C.WalkSpeedMs);
			R.Number(Walk, TEXT("pedestres"), TEXT("distancia_max_m"), 50.0, 5000.0, C.MaxWalkM);
			R.Number(Walk, TEXT("pedestres"), TEXT("fracao_a_pe"), 0.0, 1.0, C.WalkShare);
			R.Integer32(Walk, TEXT("pedestres"), TEXT("limite_agentes"), 0, 200000, C.MaxPedestrians);
		}
	}
	if (Root->HasField(TEXT("onibus")))
	{
		TSharedPtr<FJsonObject> Bus;
		if (R.Object(Root, TEXT(""), TEXT("onibus"), Bus))
		{
			const FString P = TEXT("onibus");
			FBusConfig& B = C.Bus;
			R.OnlyFields(Bus, P, { TEXT("lotacao"), TEXT("onibus_por_linha_max"), TEXT("pontos_por_linha_max"), TEXT("custo_mes_por_onibus"), TEXT("tarifa"),
				TEXT("custo_ponto"), TEXT("custo_linha"), TEXT("caminhada_ate_ponto_m"), TEXT("parada_s"), TEXT("espera_max_s"), TEXT("velocidade_media_kmh"),
				TEXT("custo_viagem_carro"), TEXT("chega_sem_onibus") });
			B.bEnabled = true;
			R.Number(Bus, P, TEXT("lotacao"), 1.0, 1000.0, B.Capacity);
			R.Integer32(Bus, P, TEXT("onibus_por_linha_max"), 1, 200, B.MaxBusesPerLine);
			R.Integer32(Bus, P, TEXT("pontos_por_linha_max"), 2, 200, B.MaxStopsPerLine);
			R.Number(Bus, P, TEXT("custo_mes_por_onibus"), 0.0, 1e7, B.BusCostPerMonth);
			R.Number(Bus, P, TEXT("tarifa"), 0.0, 1e4, B.Fare);
			R.Number(Bus, P, TEXT("custo_ponto"), 0.0, 1e7, B.StopCost);
			R.Number(Bus, P, TEXT("custo_linha"), 0.0, 1e7, B.LineCost);
			R.Number(Bus, P, TEXT("caminhada_ate_ponto_m"), 10.0, 5000.0, B.WalkToStopM);
			R.Number(Bus, P, TEXT("parada_s"), 0.0, 600.0, B.DwellS);
			R.Number(Bus, P, TEXT("espera_max_s"), 1.0, 1e5, B.MaxWaitS);
			R.Number(Bus, P, TEXT("velocidade_media_kmh"), 1.0, 200.0, B.SpeedKmh);
			R.Number(Bus, P, TEXT("custo_viagem_carro"), 0.0, 1e4, B.CarTripCost);
			R.Number(Bus, P, TEXT("chega_sem_onibus"), 0.0, 1.0, B.ReachWithoutMode);
		}
	}
	if (Root->HasField(TEXT("pedagio")))
	{
		TSharedPtr<FJsonObject> Toll;
		if (R.Object(Root, TEXT(""), TEXT("pedagio"), Toll))
		{
			const FString P = TEXT("pedagio");
			FTollConfig& T = C.Toll;
			R.OnlyFields(Toll, P, { TEXT("tarifa"), TEXT("vazao_por_segundo"), TEXT("custo"), TEXT("valor_do_tempo_por_classe") });
			T.bEnabled = true;
			R.Number(Toll, P, TEXT("vazao_por_segundo"), 0.05, 100.0, T.ThroughputPerS);
			R.Number(Toll, P, TEXT("custo"), 0.0, 1e8, T.Cost);
			TSharedPtr<FJsonObject> Tariff;
			if (R.Object(Toll, P, TEXT("tarifa"), Tariff))
			{
				R.OnlyFields(Tariff, TEXT("pedagio.tarifa"), { TEXT("carro"), TEXT("caminhao"), TEXT("onibus") });
				R.Number(Tariff, TEXT("pedagio.tarifa"), TEXT("carro"), 0.0, 1e5, T.Tariff[static_cast<int32>(EVehicleClass::Car)]);
				R.Number(Tariff, TEXT("pedagio.tarifa"), TEXT("caminhao"), 0.0, 1e5, T.Tariff[static_cast<int32>(EVehicleClass::Truck)]);
				R.Number(Tariff, TEXT("pedagio.tarifa"), TEXT("onibus"), 0.0, 1e5, T.Tariff[static_cast<int32>(EVehicleClass::Bus)]);
			}
			TArray<TSharedPtr<FJsonValue>> Values;
			if (R.Array(Toll, P, TEXT("valor_do_tempo_por_classe"), CitizenClassCount, CitizenClassCount, Values))
			{
				for (int32 c = 0; c < CitizenClassCount; ++c)
				{
					double V = 1.0;
					if (!Values[c].IsValid() || !Values[c]->TryGetNumber(V) || V <= 0.0 || V > 100.0)
					{
						R.Error(FString::Printf(TEXT("pedagio.valor_do_tempo_por_classe[%d]"), c), TEXT("esperado número de 0 a 100"));
						continue;
					}
					T.TimeValueByClass[c] = V;
				}
			}
		}
	}
	if (Root->HasField(TEXT("servico_publico")))
	{
		TSharedPtr<FJsonObject> Service;
		if (R.Object(Root, TEXT(""), TEXT("servico_publico"), Service))
		{
			R.OnlyFields(Service, TEXT("servico_publico"), { TEXT("viagens_por_segundo") });
			R.Number(Service, TEXT("servico_publico"), TEXT("viagens_por_segundo"), 0.0, 10.0, C.ServiceTripsPerS);
		}
	}

	TSharedPtr<FJsonObject> Effect;
	if (R.Object(Root, TEXT(""), TEXT("efeito"), Effect))
	{
		R.OnlyFields(Effect, TEXT("efeito"), { TEXT("janela_viagens") });
		R.Integer32(Effect, TEXT("efeito"), TEXT("janela_viagens"), 1, 100000, C.EffectWindowTrips);
	}

	if (OutErrors.Num() > ErrorsBefore)
	{
		return false;
	}
	Out = C;
	return true;
}

bool FCityData::ParseProgression(const FString& Text, const FRoadsConfig& Roads, const FServicesConfig& Services, FProgressionConfig& Out, TArray<FString>& OutErrors)
{
	FDataReader R(ProgressionFile, OutErrors);
	const int32 ErrorsBefore = OutErrors.Num();
	const TSharedPtr<FJsonObject> Root = R.ParseText(Text);
	if (!Root.IsValid())
	{
		return false;
	}
	R.OnlyFields(Root, TEXT(""), { TEXT("marcos") });
	FProgressionConfig C;
	C.RoadMilestone.Init(INDEX_NONE, Roads.Types.Num());
	C.PublicMilestone.Init(INDEX_NONE, Services.Types.Num());
	TArray<TSharedPtr<FJsonValue>> Items;
	if (R.Array(Root, TEXT(""), TEXT("marcos"), 1, 64, Items))
	{
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			const FString ItemPath = FDataReader::Index(TEXT("marcos"), i);
			const TSharedPtr<FJsonObject> Item = Items[i].IsValid() ? Items[i]->AsObject() : nullptr;
			if (!Item.IsValid())
			{
				R.Error(ItemPath, TEXT("esperado objeto"));
				continue;
			}
			R.OnlyFields(Item, ItemPath, { TEXT("id"), TEXT("nome"), TEXT("populacao"), TEXT("libera"), TEXT("terrenos"), TEXT("nivel_maximo") });
			FMilestone Milestone;
			R.String(Item, ItemPath, TEXT("id"), Milestone.Id);
			R.String(Item, ItemPath, TEXT("nome"), Milestone.Name);
			R.Integer(Item, ItemPath, TEXT("populacao"), 0, 1000000000, Milestone.Population);
			// Sem "terrenos", vale o do marco anterior.
			Milestone.Plots = C.Milestones.Num() > 0 ? C.Milestones.Last().Plots : 1;
			if (Item->HasField(TEXT("terrenos")))
			{
				R.Integer32(Item, ItemPath, TEXT("terrenos"), 1, 225, Milestone.Plots);
			}
			// Sem "nivel_maximo", vale o do marco anterior (M14); o primeiro sem o campo deixa subir até o 5.
			Milestone.MaxLevel = C.Milestones.Num() > 0 ? C.Milestones.Last().MaxLevel : 5;
			if (Item->HasField(TEXT("nivel_maximo")))
			{
				R.Integer32(Item, ItemPath, TEXT("nivel_maximo"), 1, 5, Milestone.MaxLevel);
			}
			if (i == 0 && Milestone.Population != 0)
			{
				R.Error(FDataReader::Join(ItemPath, TEXT("populacao")), TEXT("o primeiro marco é o começo da partida: populacao 0"));
			}
			if (i > 0 && C.Milestones.Num() > 0 && Milestone.Population <= C.Milestones.Last().Population)
			{
				R.Error(FDataReader::Join(ItemPath, TEXT("populacao")), TEXT("precisa ser maior que a do marco anterior"));
			}
			TArray<FString> Unlocks;
			R.StringList(Item, ItemPath, TEXT("libera"), 0, Unlocks);
			for (const FString& Id : Unlocks)
			{
				const int32 Road = Roads.FindType(Id);
				const int32 Public = Services.FindType(Id);
				if (Road != INDEX_NONE)
				{
					Milestone.RoadTypes.Add(Road);
				}
				else if (Public != INDEX_NONE)
				{
					Milestone.PublicTypes.Add(Public);
				}
				else
				{
					R.Error(FDataReader::Join(ItemPath, TEXT("libera")), FString::Printf(TEXT("\"%s\" não é tipo de estrada nem prédio público"), *Id));
					continue;
				}
				int32& Slot = Road != INDEX_NONE ? C.RoadMilestone[Road] : C.PublicMilestone[Public];
				if (Slot != INDEX_NONE)
				{
					R.Error(FDataReader::Join(ItemPath, TEXT("libera")), FString::Printf(TEXT("\"%s\" já é liberado por outro marco"), *Id));
				}
				Slot = C.Milestones.Num();
			}
			C.Milestones.Add(Milestone);
		}
	}
	for (int32 Type = 0; Type < Roads.Types.Num(); ++Type)
	{
		if (C.RoadMilestone[Type] == INDEX_NONE && Roads.Types[Type].bPlayerBuildable)
		{
			R.Error(TEXT("marcos"), FString::Printf(TEXT("nenhum marco libera a estrada \"%s\""), *Roads.Types[Type].Id));
		}
	}
	for (int32 Type = 0; Type < Services.Types.Num(); ++Type)
	{
		// A escola privada (M17) nasce sozinha: o jogador nunca constrói, então nenhum marco a libera.
		if (C.PublicMilestone[Type] == INDEX_NONE && !Services.Types[Type].bPrivateSchool)
		{
			R.Error(TEXT("marcos"), FString::Printf(TEXT("nenhum marco libera o prédio \"%s\""), *Services.Types[Type].Id));
		}
	}
	// Sem estrada inicial, energia e água desde o começo, a partida não sai do lugar.
	if (OutErrors.Num() == ErrorsBefore)
	{
		if (C.RoadMilestone[Roads.InitialTypeIndex] != 0)
		{
			R.Error(TEXT("marcos"), FString::Printf(TEXT("a estrada inicial \"%s\" precisa estar no primeiro marco"), *Roads.Types[Roads.InitialTypeIndex].Id));
		}
		for (const EServiceKind Kind : { EServiceKind::Power, EServiceKind::Water })
		{
			bool bFirst = false;
			for (int32 Type = 0; Type < Services.Types.Num(); ++Type)
			{
				bFirst |= Services.Types[Type].Service == Kind && C.PublicMilestone[Type] == 0;
			}
			if (!bFirst)
			{
				R.Error(TEXT("marcos"), FString::Printf(TEXT("o primeiro marco precisa liberar um prédio de %s"), ServiceKindId(Kind)));
			}
		}
	}
	if (OutErrors.Num() > ErrorsBefore)
	{
		return false;
	}
	Out = MoveTemp(C);
	return true;
}

bool FCityData::ParseLandValue(const FString& Text, FLandValueConfig& Out, TArray<FString>& OutErrors)
{
	FDataReader R(LandValueFile, OutErrors);
	const int32 ErrorsBefore = OutErrors.Num();
	const TSharedPtr<FJsonObject> Root = R.ParseText(Text);
	if (!Root.IsValid())
	{
		return false;
	}
	R.OnlyFields(Root, TEXT(""), { TEXT("grade_m"), TEXT("poluicao"), TEXT("valor"), TEXT("niveis"), TEXT("ruido"), TEXT("camadas"), TEXT("crime"), TEXT("doenca") });
	FLandValueConfig C;
	R.Number(Root, TEXT(""), TEXT("grade_m"), 8.0, 1024.0, C.GridM);

	TSharedPtr<FJsonObject> Pollution;
	if (R.Object(Root, TEXT(""), TEXT("poluicao"), Pollution))
	{
		const FString P = TEXT("poluicao");
		R.OnlyFields(Pollution, P, { TEXT("emissao_por_vaga"), TEXT("decaimento_dia"), TEXT("espalhamento_dia") });
		TSharedPtr<FJsonObject> Emission;
		if (R.Object(Pollution, P, TEXT("emissao_por_vaga"), Emission))
		{
			R.OnlyFields(Emission, TEXT("poluicao.emissao_por_vaga"), { RoleIds[0], RoleIds[1], RoleIds[2], RoleIds[3] });
			for (int32 Role = 0; Role < ZoneRoleCount; ++Role)
			{
				if (Role < RequiredRoles || Emission->HasField(RoleIds[Role]))
				{
					R.Number(Emission, TEXT("poluicao.emissao_por_vaga"), RoleIds[Role], 0.0, 1000.0, C.EmissionPerJob[Role]);
				}
			}
		}
		R.Number(Pollution, P, TEXT("decaimento_dia"), 0.0, 1.0, C.DecayPerDay);
		R.Number(Pollution, P, TEXT("espalhamento_dia"), 0.0, 1.0, C.SpreadPerDay);
	}

	// Crime (ciclo 6): opcional; sem o objeto, a cidade não tem crime.
	TSharedPtr<FJsonObject> Crime;
	if (Root->HasField(TEXT("crime")) && R.Object(Root, TEXT(""), TEXT("crime"), Crime))
	{
		const FString P = TEXT("crime");
		R.OnlyFields(Crime, P, { TEXT("por_morador"), TEXT("por_vaga"), TEXT("policia_corta"), TEXT("valor_por_crime") });
		R.Number(Crime, P, TEXT("por_vaga"), 0.0, 10.0, C.CrimePerJob);
		R.Number(Crime, P, TEXT("policia_corta"), 0.0, 1.0, C.CrimePoliceCut);
		R.Number(Crime, P, TEXT("valor_por_crime"), 0.0, 100.0, C.ValuePerCrime);
		TSharedPtr<FJsonObject> PerResident;
		if (R.Object(Crime, P, TEXT("por_morador"), PerResident))
		{
			const FString PR = TEXT("crime.por_morador");
			R.OnlyFields(PerResident, PR, { CitizenClassId(0), CitizenClassId(1), CitizenClassId(2) });
			for (int32 Class = 0; Class < CitizenClassCount; ++Class)
			{
				R.Number(PerResident, PR, CitizenClassId(Class), 0.0, 10.0, C.CrimePerResident[Class]);
			}
		}
	}

	// Doença (ciclo 8): opcional; sem o objeto, ninguém fica doente.
	TSharedPtr<FJsonObject> Sick;
	if (Root->HasField(TEXT("doenca")) && R.Object(Root, TEXT(""), TEXT("doenca"), Sick))
	{
		const FString P = TEXT("doenca");
		R.OnlyFields(Sick, P, { TEXT("base"), TEXT("por_poluicao"), TEXT("por_ruido"), TEXT("maxima"), TEXT("saude_corta"), TEXT("felicidade_por_doente"),
			TEXT("mortes_extras_por_doente"), TEXT("populacao_minima") });
		R.Number(Sick, P, TEXT("base"), 0.0, 1.0, C.SickBase);
		R.Number(Sick, P, TEXT("por_poluicao"), 0.0, 1.0, C.SickPerPollution);
		R.Number(Sick, P, TEXT("por_ruido"), 0.0, 1.0, C.SickPerNoise);
		R.Number(Sick, P, TEXT("maxima"), 0.0, 1.0, C.SickMax);
		R.Number(Sick, P, TEXT("saude_corta"), 0.0, 1.0, C.SickHealthCut);
		R.Number(Sick, P, TEXT("felicidade_por_doente"), 0.0, 5.0, C.SickHappiness);
		R.Number(Sick, P, TEXT("mortes_extras_por_doente"), 0.0, 100.0, C.SickDeaths);
		if (Sick->HasField(TEXT("populacao_minima")))
		{
			R.Integer(Sick, P, TEXT("populacao_minima"), 0, 10000000, C.SickMinPopulation);
		}
	}

	// Ruído (M14): opcional, com o padrão do FLandValueConfig.
	TSharedPtr<FJsonObject> Noise;
	if (Root->HasField(TEXT("ruido")) && R.Object(Root, TEXT(""), TEXT("ruido"), Noise))
	{
		const FString P = TEXT("ruido");
		R.OnlyFields(Noise, P, { TEXT("por_veiculo"), TEXT("por_vaga"), TEXT("decaimento_dia"), TEXT("espalhamento_dia") });
		R.Number(Noise, P, TEXT("por_veiculo"), 0.0, 1000.0, C.NoisePerVehicle);
		R.Number(Noise, P, TEXT("decaimento_dia"), 0.0, 1.0, C.NoiseDecayPerDay);
		R.Number(Noise, P, TEXT("espalhamento_dia"), 0.0, 1.0, C.NoiseSpreadPerDay);
		TSharedPtr<FJsonObject> PerJob;
		if (R.Object(Noise, P, TEXT("por_vaga"), PerJob))
		{
			R.OnlyFields(PerJob, TEXT("ruido.por_vaga"), { RoleIds[0], RoleIds[1], RoleIds[2], RoleIds[3] });
			for (int32 Role = 0; Role < ZoneRoleCount; ++Role)
			{
				if (PerJob->HasField(RoleIds[Role]))
				{
					R.Number(PerJob, TEXT("ruido.por_vaga"), RoleIds[Role], 0.0, 1000.0, C.NoisePerJob[Role]);
				}
			}
		}
	}
	TSharedPtr<FJsonObject> Layers;
	if (Root->HasField(TEXT("camadas")) && R.Object(Root, TEXT(""), TEXT("camadas"), Layers))
	{
		const FString P = TEXT("camadas");
		R.OnlyFields(Layers, P, { TEXT("poluicao_meia"), TEXT("ruido_meio"), TEXT("vagas_perto_meia") });
		R.Number(Layers, P, TEXT("poluicao_meia"), 0.01, 100000.0, C.PollutionHalf);
		R.Number(Layers, P, TEXT("ruido_meio"), 0.01, 100000.0, C.NoiseHalf);
		R.Number(Layers, P, TEXT("vagas_perto_meia"), 1.0, 1000000.0, C.JobsNearHalf);
	}

	TSharedPtr<FJsonObject> Value;
	if (R.Object(Root, TEXT(""), TEXT("valor"), Value))
	{
		const FString P = TEXT("valor");
		R.OnlyFields(Value, P, { TEXT("base"), TEXT("por_servico"), TEXT("por_poluicao"), TEXT("maximo"), TEXT("alcance_cheio_fracao") });
		R.Number(Value, P, TEXT("base"), 0.0, 1000.0, C.BaseValue);
		if (Value->HasField(TEXT("alcance_cheio_fracao")))
		{
			R.Number(Value, P, TEXT("alcance_cheio_fracao"), 0.0, 1.0, C.FullReachShare);
		}
		R.Number(Value, P, TEXT("por_poluicao"), 0.0, 1000.0, C.ValuePerPollution);
		R.Number(Value, P, TEXT("maximo"), 1.0, 10000.0, C.MaxValue);
		TSharedPtr<FJsonObject> PerService;
		if (R.Object(Value, P, TEXT("por_servico"), PerService))
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : PerService->Values)
			{
				const int32 Kind = FindServiceKind(Pair.Key);
				if (Kind == INDEX_NONE || IsUtility(static_cast<EServiceKind>(Kind)))
				{
					R.Error(FDataReader::Join(TEXT("valor.por_servico"), *Pair.Key), TEXT("use policia, bombeiro, saude ou lixo"));
					continue;
				}
				R.Number(PerService, TEXT("valor.por_servico"), *Pair.Key, 0.0, 1000.0, C.ServiceValue[Kind]);
			}
		}
	}

	TSharedPtr<FJsonObject> Levels;
	if (R.Object(Root, TEXT(""), TEXT("niveis"), Levels))
	{
		const FString P = TEXT("niveis");
		R.OnlyFields(Levels, P, { TEXT("valor_minimo"), TEXT("dias_para_subir"), TEXT("dias_para_descer"), TEXT("folga_para_descer"), TEXT("servicos_minimos"),
			TEXT("freio_area_m"), TEXT("freio_area_dias"), TEXT("freio_dia_fracao") });
		if (Levels->HasField(TEXT("freio_area_m")) || Levels->HasField(TEXT("freio_area_dias")))
		{
			R.Number(Levels, P, TEXT("freio_area_m"), 8.0, 10000.0, C.AreaLimitM);
			R.Integer32(Levels, P, TEXT("freio_area_dias"), 1, 3650, C.AreaLimitDays);
		}
		if (Levels->HasField(TEXT("freio_dia_fracao")))
		{
			R.Number(Levels, P, TEXT("freio_dia_fracao"), 0.0001, 1.0, C.DailyLimitShare);
		}
		TArray<TSharedPtr<FJsonValue>> Services;
		if (Levels->HasField(TEXT("servicos_minimos")) && R.Array(Levels, P, TEXT("servicos_minimos"), 1, 5, Services))
		{
			for (int32 i = 0; i < Services.Num(); ++i)
			{
				double Count = 0.0;
				if (!Services[i].IsValid() || !Services[i]->TryGetNumber(Count) || Count < 0.0 || Count > ServiceKindCount)
				{
					R.Error(FDataReader::Index(TEXT("niveis.servicos_minimos"), i), TEXT("esperado número de serviços de 0 a 7"));
					continue;
				}
				C.LevelServices.Add(FMath::RoundToInt32(Count));
			}
		}
		TArray<TSharedPtr<FJsonValue>> Minimums;
		if (R.Array(Levels, P, TEXT("valor_minimo"), 1, 5, Minimums))
		{
			for (int32 i = 0; i < Minimums.Num(); ++i)
			{
				double Minimum = 0.0;
				if (!Minimums[i].IsValid() || !Minimums[i]->TryGetNumber(Minimum) || Minimum < 0.0)
				{
					R.Error(FDataReader::Index(TEXT("niveis.valor_minimo"), i), TEXT("esperado número de 0 para cima"));
					continue;
				}
				if (C.LevelMinimum.Num() > 0 && Minimum <= C.LevelMinimum.Last())
				{
					R.Error(FDataReader::Index(TEXT("niveis.valor_minimo"), i), TEXT("cada nível pede mais que o anterior"));
				}
				C.LevelMinimum.Add(Minimum);
			}
		}
		R.Integer32(Levels, P, TEXT("dias_para_subir"), 1, 3650, C.DaysToLevelUp);
		R.Integer32(Levels, P, TEXT("dias_para_descer"), 1, 3650, C.DaysToLevelDown);
		R.Number(Levels, P, TEXT("folga_para_descer"), 0.0, 1000.0, C.LevelDownMargin);
	}
	if (OutErrors.Num() > ErrorsBefore)
	{
		return false;
	}
	Out = C;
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

	FString EconomyText;
	if (ReadFile(EconomyFile, EconomyText))
	{
		ParseEconomy(EconomyText, Loaded.Economy, OutErrors);
	}

	FString UtilitiesText, ServicesText;
	const bool bUtilitiesRead = ReadFile(UtilitiesFile, UtilitiesText);
	const bool bServicesRead = ReadFile(ServicesFile, ServicesText);
	if (bUtilitiesRead && bServicesRead)
	{
		ParseServices(UtilitiesText, ServicesText, Loaded.Services, OutErrors);
	}

	FString TrafficText;
	if (ReadFile(TrafficFile, TrafficText))
	{
		ParseTraffic(TrafficText, Loaded.Traffic, OutErrors);
	}

	FString LandValueText;
	if (ReadFile(LandValueFile, LandValueText))
	{
		ParseLandValue(LandValueText, Loaded.LandValue, OutErrors);
	}

	FString TerrainText;
	if (ReadFile(TerrainFile, TerrainText))
	{
		FTerrainConfig::Parse(TerrainText, Loaded.Terrain, OutErrors);
	}

	FString PlotsText;
	if (ReadFile(PlotsFile, PlotsText))
	{
		FPlotsConfig::Parse(PlotsText, Loaded.Plots, OutErrors);
	}

	FString PoliticsText;
	if (ReadFile(PoliticsFile, PoliticsText))
	{
		FPoliticsConfig::Parse(PoliticsText, Loaded.Politics, OutErrors);
	}

	FString WeatherText;
	if (ReadFile(WeatherFile, WeatherText))
	{
		FWeatherConfig::Parse(WeatherText, Loaded.Weather, OutErrors);
	}

	FString TradeText;
	if (ReadFile(TradeFile, TradeText) && FTradeConfig::Parse(TradeText, Loaded.Trade, OutErrors) && Loaded.Trade.bCreateConnection)
	{
		const int32 Type = Loaded.Roads.FindType(Loaded.Trade.ConnectionType);
		if (Type == INDEX_NONE)
		{
			OutErrors.Add(FString::Printf(TEXT("comercio.json: rodovia.tipo \"%s\" não está no estradas.json"), *Loaded.Trade.ConnectionType));
		}
	}

	// Educação (M17): opcional; sem o arquivo a população não tem idade nem educação.
	{
		FString EducationText;
		if (FFileHelper::LoadFileToString(EducationText, *FPaths::Combine(Directory, TEXT("educacao.json"))))
		{
			FEducationConfig::Parse(EducationText, Loaded.Education, OutErrors);
		}
	}
	// Dificuldade (11.3): opcional; sem o arquivo só existe a Normal (os dados como estão).
	{
		FString DifficultyText;
		Loaded.Difficulty = FDifficultyConfig();
		if (FFileHelper::LoadFileToString(DifficultyText, *FPaths::Combine(Directory, TEXT("dificuldade.json"))))
		{
			FDifficultyConfig::Parse(DifficultyText, Loaded.Difficulty, OutErrors);
		}
		if (Loaded.Difficulty.Presets.Num() == 0)
		{
			Loaded.Difficulty.Presets.Add(FDifficulty());
			Loaded.Difficulty.Default = 0;
		}
	}

	// Os marcos citam estradas e prédios públicos pelo id: só com os dois lidos sem erro.
	FString ProgressionText;
	if (ReadFile(ProgressionFile, ProgressionText) && OutErrors.Num() == ErrorsBefore)
	{
		ParseProgression(ProgressionText, Loaded.Roads, Loaded.Services, Loaded.Progression, OutErrors);
	}
	// Desbloqueio unificado (M14): precisa dos marcos e das políticas; o desbloqueios.json é opcional.
	if (OutErrors.Num() == ErrorsBefore)
	{
		FString UnlocksText;
		FFileHelper::LoadFileToString(UnlocksText, *FPaths::Combine(Directory, TEXT("desbloqueios.json")));
		FUnlocksConfig::Build(UnlocksText, Loaded, Loaded.Unlocks, OutErrors);
	}
	for (FBirthLevel& Rule : Loaded.Buildings.BirthLevels)
	{
		Rule.Milestone = Loaded.Progression.FindMilestone(Rule.MilestoneId);
		if (Rule.Milestone == INDEX_NONE && OutErrors.Num() == ErrorsBefore)
		{
			OutErrors.Add(FString::Printf(TEXT("predios.json: nivel_de_nascer: o marco \"%s\" não está no progressao.json"), *Rule.MilestoneId));
		}
	}

	if (OutErrors.Num() > ErrorsBefore)
	{
		return false;
	}
	Out = MoveTemp(Loaded);
	return true;
}

const TCHAR* EducationLevelId(int32 Level)
{
	static const TCHAR* Ids[EducationLevelCount] = { TEXT("nenhuma"), TEXT("fundamental"), TEXT("medio"), TEXT("superior"), TEXT("pos") };
	return Ids[FMath::Clamp(Level, 0, EducationLevelCount - 1)];
}

FText EducationLevelName(int32 Level)
{
	switch (FMath::Clamp(Level, 0, EducationLevelCount - 1))
	{
	case 0: return NSLOCTEXT("Quadra.Educacao", "NivelNenhuma", "sem estudo");
	case 1: return NSLOCTEXT("Quadra.Educacao", "NivelFundamental", "fundamental");
	case 2: return NSLOCTEXT("Quadra.Educacao", "NivelMedio", "médio");
	case 3: return NSLOCTEXT("Quadra.Educacao", "NivelSuperior", "superior");
	default: return NSLOCTEXT("Quadra.Educacao", "NivelPos", "pós");
	}
}

const TCHAR* AgeBandId(int32 Band)
{
	static const TCHAR* Ids[AgeBandCount] = { TEXT("0_5"), TEXT("6_14"), TEXT("15_17"), TEXT("18_24"), TEXT("25_64"), TEXT("65") };
	return Ids[FMath::Clamp(Band, 0, AgeBandCount - 1)];
}

bool FEducationConfig::Parse(const FString& Text, FEducationConfig& Out, TArray<FString>& OutErrors)
{
	FDataReader R(TEXT("educacao.json"), OutErrors);
	const int32 ErrorsBefore = OutErrors.Num();
	const TSharedPtr<FJsonObject> Root = R.ParseText(Text);
	if (!Root.IsValid())
	{
		return false;
	}
	FEducationConfig C;
	C.bEnabled = true;
	R.OnlyFields(Root, TEXT(""), { TEXT("dias_por_ano"), TEXT("faixas_anos"), TEXT("nascimentos_por_adulto_ano"), TEXT("mortes_por_ano"), TEXT("anos_de_estudo"),
		TEXT("chegada"), TEXT("trabalho"), TEXT("salario_por_nivel"), TEXT("decisao"), TEXT("privada"), TEXT("cemiterio") });
	R.Number(Root, TEXT(""), TEXT("dias_por_ano"), 1.0, 10000.0, C.DaysPerYear);
	R.Number(Root, TEXT(""), TEXT("nascimentos_por_adulto_ano"), 0.0, 1.0, C.BirthsPerAdultYear);
	// Uma lista de números com o tamanho certo.
	auto Numbers = [&R](const TSharedPtr<FJsonObject>& Parent, const FString& Path, const TCHAR* Field, int32 Count, double Min, double Max, double* Target)
	{
		TArray<TSharedPtr<FJsonValue>> Values;
		if (!R.Array(Parent, Path, Field, Count, Count, Values))
		{
			return;
		}
		for (int32 i = 0; i < Count; ++i)
		{
			double V = 0.0;
			if (!Values[i].IsValid() || !Values[i]->TryGetNumber(V) || V < Min || V > Max)
			{
				R.Error(FString::Printf(TEXT("%s%s%s[%d]"), *Path, Path.IsEmpty() ? TEXT("") : TEXT("."), Field, i), FString::Printf(TEXT("esperado número de %g a %g"), Min, Max));
				continue;
			}
			Target[i] = V;
		}
	};
	Numbers(Root, TEXT(""), TEXT("faixas_anos"), AgeBandCount, 1.0, 200.0, C.BandYears);
	Numbers(Root, TEXT(""), TEXT("mortes_por_ano"), AgeBandCount, 0.0, 1.0, C.DeathsPerYear);
	Numbers(Root, TEXT(""), TEXT("anos_de_estudo"), EducationLevelCount - 1, 0.1, 100.0, C.StageYears);
	Numbers(Root, TEXT(""), TEXT("salario_por_nivel"), EducationLevelCount, 0.0, 100.0, C.Salary);

	TSharedPtr<FJsonObject> Arrival;
	if (R.Object(Root, TEXT(""), TEXT("chegada"), Arrival))
	{
		const FString P = TEXT("chegada");
		R.OnlyFields(Arrival, P, { TEXT("idades"), TEXT("educacao_por_classe"), TEXT("puxa_para_vaga") });
		Numbers(Arrival, P, TEXT("idades"), AgeBandCount, 0.0, 1.0, C.ArrivalAges);
		R.Number(Arrival, P, TEXT("puxa_para_vaga"), 0.0, 1.0, C.ArrivalPullToJobs);
		TSharedPtr<FJsonObject> ByClass;
		if (R.Object(Arrival, P, TEXT("educacao_por_classe"), ByClass))
		{
			R.OnlyFields(ByClass, TEXT("chegada.educacao_por_classe"), { TEXT("baixa"), TEXT("media"), TEXT("alta") });
			for (int32 Class = 0; Class < CitizenClassCount; ++Class)
			{
				Numbers(ByClass, TEXT("chegada.educacao_por_classe"), CitizenClassId(Class), EducationLevelCount, 0.0, 1.0, C.ArrivalEducation[Class]);
			}
		}
	}

	TSharedPtr<FJsonObject> Work;
	if (R.Object(Root, TEXT(""), TEXT("trabalho"), Work))
	{
		const FString P = TEXT("trabalho");
		R.OnlyFields(Work, P, { TEXT("educacao_minima"), TEXT("produtividade_por_nivel"), TEXT("emigra_por_dia") });
		R.Number(Work, P, TEXT("produtividade_por_nivel"), 0.0, 1.0, C.ProductivityPerLevel);
		R.Number(Work, P, TEXT("emigra_por_dia"), 0.0, 1.0, C.EmigratePerDay);
		TSharedPtr<FJsonObject> Minimum;
		if (R.Object(Work, P, TEXT("educacao_minima"), Minimum))
		{
			const TCHAR* Roles[] = { TEXT("comercial"), TEXT("industrial"), TEXT("escritorio") };
			R.OnlyFields(Minimum, TEXT("trabalho.educacao_minima"), { Roles[0], Roles[1], Roles[2] });
			for (int32 r = 0; r < 3; ++r)
			{
				double Levels[5];
				for (int32 l = 0; l < 5; ++l)
				{
					Levels[l] = C.MinEducation[r + 1][l];
				}
				Numbers(Minimum, TEXT("trabalho.educacao_minima"), Roles[r], 5, 0.0, EducationLevelCount - 1, Levels);
				for (int32 l = 0; l < 5; ++l)
				{
					C.MinEducation[r + 1][l] = FMath::RoundToInt32(Levels[l]);
				}
			}
		}
	}

	TSharedPtr<FJsonObject> Decision;
	if (R.Object(Root, TEXT(""), TEXT("decisao"), Decision))
	{
		const FString P = TEXT("decisao");
		R.OnlyFields(Decision, P, { TEXT("k"), TEXT("horizonte_anos"), TEXT("mensalidade_em_salarios") });
		R.Number(Decision, P, TEXT("k"), 0.0, 100.0, C.DecisionK);
		R.Number(Decision, P, TEXT("horizonte_anos"), 1.0, 200.0, C.HorizonYears);
		Numbers(Decision, P, TEXT("mensalidade_em_salarios"), 4, 0.0, 10.0, C.Tuition);
	}

	TSharedPtr<FJsonObject> Private;
	if (R.Object(Root, TEXT(""), TEXT("privada"), Private))
	{
		const FString P = TEXT("privada");
		R.OnlyFields(Private, P, { TEXT("raio_m"), TEXT("minimo_sem_vaga"), TEXT("dias_entre"), TEXT("classe_minima"), TEXT("indenizacao_meses"), TEXT("mensalidade_mes") });
		R.Number(Private, P, TEXT("raio_m"), 10.0, 10000.0, C.PrivateRadiusM);
		R.Number(Private, P, TEXT("minimo_sem_vaga"), 1.0, 1e6, C.PrivateMinUnserved);
		R.Integer32(Private, P, TEXT("dias_entre"), 1, 1000, C.PrivateEveryDays);
		FString ClassId;
		if (R.String(Private, P, TEXT("classe_minima"), ClassId))
		{
			C.PrivateMinClass = FindCitizenClass(ClassId);
			if (C.PrivateMinClass == INDEX_NONE)
			{
				R.Error(TEXT("privada.classe_minima"), FString::Printf(TEXT("\"%s\" não é baixa, media nem alta"), *ClassId));
				C.PrivateMinClass = 1;
			}
		}
		R.Number(Private, P, TEXT("indenizacao_meses"), 0.0, 1000.0, C.ExpropriationMonths);
		Numbers(Private, P, TEXT("mensalidade_mes"), 4, 0.0, 1e6, C.TuitionMoneyPerMonth);
	}

	TSharedPtr<FJsonObject> Cemetery;
	if (R.Object(Root, TEXT(""), TEXT("cemiterio"), Cemetery))
	{
		R.OnlyFields(Cemetery, TEXT("cemiterio"), { TEXT("felicidade_sem") });
		R.Number(Cemetery, TEXT("cemiterio"), TEXT("felicidade_sem"), 0.0, 1.0, C.NoCemeteryHappiness);
	}
	if (OutErrors.Num() > ErrorsBefore)
	{
		return false;
	}
	Out = C;
	return true;
}
