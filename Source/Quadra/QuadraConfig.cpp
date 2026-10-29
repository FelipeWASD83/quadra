#include "QuadraConfig.h"
#include "DataReader.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"

#define LOCTEXT_NAMESPACE "Quadra.Config"

const TCHAR* QuadraMapId(EQuadraMap Map)
{
	static const TCHAR* Ids[QuadraMapCount] = { TEXT("nenhum"), TEXT("valor"), TEXT("poluicao"), TEXT("policia"), TEXT("bombeiro"),
		TEXT("saude"), TEXT("lixo"), TEXT("energia"), TEXT("agua"), TEXT("felicidade"), TEXT("aprovacao"), TEXT("terrenos"), TEXT("fertilidade"), TEXT("madeira"), TEXT("minerio"), TEXT("petroleo"),
		TEXT("agua_subterranea"), TEXT("trafego") };
	return Ids[static_cast<int32>(Map)];
}

FText QuadraMapName(EQuadraMap Map)
{
	switch (Map)
	{
	case EQuadraMap::LandValue: return LOCTEXT("MapaValor", "Valor do terreno");
	case EQuadraMap::Pollution: return LOCTEXT("MapaPoluicao", "Poluição");
	case EQuadraMap::Police: return LOCTEXT("MapaPolicia", "Polícia");
	case EQuadraMap::Fire: return LOCTEXT("MapaBombeiros", "Bombeiros");
	case EQuadraMap::Health: return LOCTEXT("MapaSaude", "Saúde");
	case EQuadraMap::Garbage: return LOCTEXT("MapaLixo", "Coleta de lixo");
	case EQuadraMap::Power: return LOCTEXT("MapaEnergia", "Energia");
	case EQuadraMap::Water: return LOCTEXT("MapaAgua", "Água");
	case EQuadraMap::Happiness: return LOCTEXT("MapaFelicidade", "Felicidade");
	case EQuadraMap::Approval: return LOCTEXT("MapaAprovacao", "Aprovação");
	case EQuadraMap::Plots: return LOCTEXT("MapaTerrenos", "Terrenos");
	case EQuadraMap::Fertility: return LOCTEXT("MapaFertilidade", "Fertilidade");
	case EQuadraMap::Wood: return LOCTEXT("MapaMadeira", "Madeira");
	case EQuadraMap::Ore: return LOCTEXT("MapaMinerio", "Minério");
	case EQuadraMap::Oil: return LOCTEXT("MapaPetroleo", "Petróleo");
	case EQuadraMap::Groundwater: return LOCTEXT("MapaAguaSubterranea", "Água subterrânea");
	case EQuadraMap::Traffic: return LOCTEXT("MapaTransito", "Trânsito");
	default: return LOCTEXT("MapaNenhum", "Nenhum");
	}
}

const TCHAR* QuadraWindowModeId(EQuadraWindowMode Mode)
{
	static const TCHAR* Ids[] = { TEXT("tela_cheia_sem_borda"), TEXT("tela_cheia"), TEXT("janela") };
	return Ids[static_cast<int32>(Mode)];
}

const TCHAR* QuadraAntiAliasingId(EQuadraAntiAliasing Mode)
{
	static const TCHAR* Ids[] = { TEXT("desligada"), TEXT("tsr"), TEXT("dlss") };
	return Ids[static_cast<int32>(Mode)];
}

const TCHAR* QuadraFrameGenId(EQuadraFrameGen Mode)
{
	static const TCHAR* Ids[] = { TEXT("desligada"), TEXT("dinamica"), TEXT("2x"), TEXT("3x"), TEXT("4x"), TEXT("5x"), TEXT("6x") };
	return Ids[static_cast<int32>(Mode)];
}

const TCHAR* QuadraReflexId(EQuadraReflex Mode)
{
	static const TCHAR* Ids[] = { TEXT("desligado"), TEXT("ligado"), TEXT("turbo") };
	return Ids[static_cast<int32>(Mode)];
}

namespace
{
	/** Lê um id de enum pela tabela de ids; erro com a lista do que vale. */
	template <typename TEnum>
	void ReadEnum(FDataReader& R, const TSharedPtr<FJsonObject>& Object, const FString& Path, const TCHAR* Field, const TCHAR* (*IdOf)(TEnum), TEnum& Out, bool bRequired)
	{
		if (!Object->HasField(Field) && !bRequired)
		{
			return;
		}
		FString Id;
		if (!R.String(Object, Path, Field, Id))
		{
			return;
		}
		TArray<FString> Valid;
		for (int32 i = 0; i < static_cast<int32>(TEnum::Count); ++i)
		{
			Valid.Add(IdOf(static_cast<TEnum>(i)));
			if (Id == Valid.Last())
			{
				Out = static_cast<TEnum>(i);
				return;
			}
		}
		R.Error(FDataReader::Join(Path, Field), FString::Printf(TEXT("\"%s\" não vale (use %s)"), *Id, *FString::Join(Valid, TEXT(", "))));
	}
}

void FQuadraGraphicsConfig::ReadSettings(FDataReader& R, const TSharedPtr<FJsonObject>& Object, const FString& Path, FQuadraGraphicsSettings& Out, bool bRequireAll) const
{
	R.OnlyFields(Object, Path, { TEXT("janela"), TEXT("resolucao_tela"), TEXT("qualidade"), TEXT("sombras"), TEXT("pos_processamento"), TEXT("texturas"), TEXT("efeitos"), TEXT("desfoque_movimento"),
		TEXT("suavizacao"), TEXT("escala"), TEXT("geracao_de_quadros"), TEXT("reflex"), TEXT("vsync"), TEXT("limite_fps") });
	ReadEnum(R, Object, Path, TEXT("janela"), &QuadraWindowModeId, Out.Window, bRequireAll);
	if (bRequireAll || Object->HasField(TEXT("resolucao_tela")))
	{
		FString Text;
		if (R.String(Object, Path, TEXT("resolucao_tela"), Text))
		{
			FString W, H;
			if (Text == TEXT("auto"))
			{
				Out.ScreenResolution = FIntPoint::ZeroValue;
			}
			else if (Text.Split(TEXT("x"), &W, &H) && W.IsNumeric() && H.IsNumeric() && FCString::Atoi(*W) >= 640 && FCString::Atoi(*H) >= 480
				&& FCString::Atoi(*W) <= 16384 && FCString::Atoi(*H) <= 16384)
			{
				Out.ScreenResolution = FIntPoint(FCString::Atoi(*W), FCString::Atoi(*H));
			}
			else
			{
				R.Error(FDataReader::Join(Path, TEXT("resolucao_tela")), FString::Printf(TEXT("\"%s\" não é \"auto\" nem LARGURAxALTURA (ex.: 2560x1440)"), *Text));
			}
		}
	}
	const TPair<const TCHAR*, int32*> Levels[] = { { TEXT("qualidade"), &Out.Quality }, { TEXT("sombras"), &Out.Shadows },
		{ TEXT("pos_processamento"), &Out.PostProcess }, { TEXT("texturas"), &Out.Textures }, { TEXT("efeitos"), &Out.Effects } };
	for (const TPair<const TCHAR*, int32*>& Level : Levels)
	{
		if (bRequireAll || Object->HasField(Level.Key))
		{
			R.Integer32(Object, Path, Level.Key, 0, 4, *Level.Value);
		}
	}
	if (bRequireAll || Object->HasField(TEXT("desfoque_movimento")))
	{
		R.Bool(Object, Path, TEXT("desfoque_movimento"), Out.bMotionBlur);
	}
	ReadEnum(R, Object, Path, TEXT("suavizacao"), &QuadraAntiAliasingId, Out.AntiAliasing, bRequireAll);
	if (bRequireAll || Object->HasField(TEXT("escala")))
	{
		FString Id;
		if (R.String(Object, Path, TEXT("escala"), Id))
		{
			const int32 Found = Scales.IndexOfByPredicate([&Id](const FQuadraScaleOption& Scale) { return Scale.Id == Id; });
			if (Found == INDEX_NONE)
			{
				R.Error(FDataReader::Join(Path, TEXT("escala")), FString::Printf(TEXT("\"%s\" não está em escalas"), *Id));
			}
			else
			{
				Out.Scale = Found;
			}
		}
	}
	ReadEnum(R, Object, Path, TEXT("geracao_de_quadros"), &QuadraFrameGenId, Out.FrameGen, bRequireAll);
	ReadEnum(R, Object, Path, TEXT("reflex"), &QuadraReflexId, Out.Reflex, bRequireAll);
	if (bRequireAll || Object->HasField(TEXT("vsync")))
	{
		R.Bool(Object, Path, TEXT("vsync"), Out.bVSync);
	}
	if (bRequireAll || Object->HasField(TEXT("limite_fps")))
	{
		int32 Limit = 0;
		if (R.Integer32(Object, Path, TEXT("limite_fps"), 0, 1000, Limit))
		{
			if (FrameLimits.Contains(Limit))
			{
				Out.FrameLimit = Limit;
			}
			else
			{
				R.Error(FDataReader::Join(Path, TEXT("limite_fps")), FString::Printf(TEXT("%d não está em limites_fps"), Limit));
			}
		}
	}
}

TSharedRef<FJsonObject> FQuadraGraphicsConfig::WriteSettings(const FQuadraGraphicsSettings& S) const
{
	TSharedRef<FJsonObject> Object = MakeShared<FJsonObject>();
	Object->SetStringField(TEXT("janela"), QuadraWindowModeId(S.Window));
	Object->SetStringField(TEXT("resolucao_tela"), S.ScreenResolution == FIntPoint::ZeroValue ? FString(TEXT("auto"))
		: FString::Printf(TEXT("%dx%d"), S.ScreenResolution.X, S.ScreenResolution.Y));
	Object->SetNumberField(TEXT("qualidade"), S.Quality);
	Object->SetNumberField(TEXT("sombras"), S.Shadows);
	Object->SetNumberField(TEXT("pos_processamento"), S.PostProcess);
	Object->SetNumberField(TEXT("texturas"), S.Textures);
	Object->SetNumberField(TEXT("efeitos"), S.Effects);
	Object->SetBoolField(TEXT("desfoque_movimento"), S.bMotionBlur);
	Object->SetStringField(TEXT("suavizacao"), QuadraAntiAliasingId(S.AntiAliasing));
	Object->SetStringField(TEXT("escala"), Scales.IsValidIndex(S.Scale) ? Scales[S.Scale].Id : FString());
	Object->SetStringField(TEXT("geracao_de_quadros"), QuadraFrameGenId(S.FrameGen));
	Object->SetStringField(TEXT("reflex"), QuadraReflexId(S.Reflex));
	Object->SetBoolField(TEXT("vsync"), S.bVSync);
	Object->SetNumberField(TEXT("limite_fps"), S.FrameLimit);
	return Object;
}

const TCHAR* QuadraActionId(EQuadraAction Action)
{
	static const TCHAR* Ids[QuadraActionCount] = {
		TEXT("mover_frente"), TEXT("mover_tras"), TEXT("mover_esquerda"), TEXT("mover_direita"),
		TEXT("girar_esquerda"), TEXT("girar_direita"), TEXT("aproximar"), TEXT("afastar"),
		TEXT("girar_com_mouse"), TEXT("confirmar"), TEXT("cancelar"),
		TEXT("ferramenta_selecionar"), TEXT("ferramenta_estrada"), TEXT("ferramenta_zona"), TEXT("ferramenta_demolir"), TEXT("ferramenta_servico"),
		TEXT("proximo_tipo"), TEXT("alternar_curva"),
		TEXT("pausar"), TEXT("acelerar"), TEXT("desacelerar"), TEXT("overlay"), TEXT("orcamento"), TEXT("graficos"), TEXT("mapa"),
		TEXT("inclinar_cima"), TEXT("inclinar_baixo"), TEXT("menu")
	};
	return Ids[static_cast<int32>(Action)];
}

FText QuadraActionName(EQuadraAction Action)
{
	switch (Action)
	{
	case EQuadraAction::MoveForward: return LOCTEXT("AcaoFrente", "Mover para a frente");
	case EQuadraAction::MoveBack: return LOCTEXT("AcaoTras", "Mover para trás");
	case EQuadraAction::MoveLeft: return LOCTEXT("AcaoEsquerda", "Mover para a esquerda");
	case EQuadraAction::MoveRight: return LOCTEXT("AcaoDireita", "Mover para a direita");
	case EQuadraAction::RotateLeft: return LOCTEXT("AcaoGirarEsquerda", "Girar para a esquerda");
	case EQuadraAction::RotateRight: return LOCTEXT("AcaoGirarDireita", "Girar para a direita");
	case EQuadraAction::ZoomIn: return LOCTEXT("AcaoAproximar", "Aproximar");
	case EQuadraAction::ZoomOut: return LOCTEXT("AcaoAfastar", "Afastar");
	case EQuadraAction::MouseRotate: return LOCTEXT("AcaoGirarMouse", "Girar e inclinar com o mouse (segurar)");
	case EQuadraAction::Confirm: return LOCTEXT("AcaoConfirmar", "Confirmar");
	case EQuadraAction::Cancel: return LOCTEXT("AcaoCancelar", "Cancelar");
	case EQuadraAction::ToolSelect: return LOCTEXT("AcaoSelecionar", "Ferramenta Selecionar");
	case EQuadraAction::ToolRoad: return LOCTEXT("AcaoEstrada", "Ferramenta Estrada");
	case EQuadraAction::ToolZone: return LOCTEXT("AcaoZona", "Ferramenta Zona");
	case EQuadraAction::ToolDemolish: return LOCTEXT("AcaoDemolir", "Ferramenta Demolir");
	case EQuadraAction::ToolService: return LOCTEXT("AcaoServicos", "Ferramenta Serviços");
	case EQuadraAction::NextType: return LOCTEXT("AcaoProximoTipo", "Próximo tipo");
	case EQuadraAction::ToggleCurve: return LOCTEXT("AcaoCurva", "Curva ligada ou desligada");
	case EQuadraAction::TogglePause: return LOCTEXT("AcaoPausar", "Pausar");
	case EQuadraAction::SpeedUp: return LOCTEXT("AcaoAcelerar", "Acelerar");
	case EQuadraAction::SpeedDown: return LOCTEXT("AcaoDesacelerar", "Desacelerar");
	case EQuadraAction::ToggleOverlay: return LOCTEXT("AcaoInfo", "Informações técnicas");
	case EQuadraAction::ToggleBudget: return LOCTEXT("AcaoOrcamento", "Orçamento");
	case EQuadraAction::ToggleGraphics: return LOCTEXT("AcaoGraficos", "Gráficos");
	case EQuadraAction::NextMap: return LOCTEXT("AcaoMapa", "Próximo mapa");
	case EQuadraAction::TiltUp: return LOCTEXT("AcaoInclinarCima", "Inclinar para cima");
	case EQuadraAction::TiltDown: return LOCTEXT("AcaoInclinarBaixo", "Inclinar para baixo");
	case EQuadraAction::Menu: return LOCTEXT("AcaoMenu", "Menu e voltar");
	default: return FText::GetEmpty();
	}
}

int32 QuadraFindTool(const FString& Id)
{
	for (int32 i = 0; i < QuadraToolCount; ++i)
	{
		if (Id == QuadraToolId(static_cast<EQuadraTool>(i)))
		{
			return i;
		}
	}
	return INDEX_NONE;
}

const TCHAR* QuadraToolId(EQuadraTool Tool)
{
	static const TCHAR* Ids[QuadraToolCount] = { TEXT("selecionar"), TEXT("estrada"), TEXT("zona"), TEXT("demolir"), TEXT("servico"), TEXT("terreno") };
	return Ids[static_cast<int32>(Tool)];
}

namespace
{
	void ReadCamera(FDataReader& R, const TSharedPtr<FJsonObject>& Root, FQuadraCameraConfig& C)
	{
		R.OnlyFields(Root, TEXT(""), { TEXT("pan"), TEXT("rotacao"), TEXT("zoom"), TEXT("inclinacao"), TEXT("lente"), TEXT("inicio") });

		TSharedPtr<FJsonObject> Pan;
		if (R.Object(Root, TEXT(""), TEXT("pan"), Pan))
		{
			R.OnlyFields(Pan, TEXT("pan"), { TEXT("velocidade_por_distancia"), TEXT("borda_px"), TEXT("borda_ativa") });
			R.Number(Pan, TEXT("pan"), TEXT("velocidade_por_distancia"), 0.05, 10.0, C.PanSpeedPerDistance);
			R.Integer32(Pan, TEXT("pan"), TEXT("borda_px"), 1, 200, C.EdgePixels);
			R.Bool(Pan, TEXT("pan"), TEXT("borda_ativa"), C.bEdgeScroll);
		}

		TSharedPtr<FJsonObject> Rotate;
		if (R.Object(Root, TEXT(""), TEXT("rotacao"), Rotate))
		{
			R.OnlyFields(Rotate, TEXT("rotacao"), { TEXT("graus_por_s_teclado"), TEXT("graus_por_px_mouse") });
			R.Number(Rotate, TEXT("rotacao"), TEXT("graus_por_s_teclado"), 1.0, 720.0, C.RotateDegPerSecond);
			R.Number(Rotate, TEXT("rotacao"), TEXT("graus_por_px_mouse"), 0.01, 5.0, C.RotateDegPerPixel);
		}

		TSharedPtr<FJsonObject> Tilt;
		if (R.Object(Root, TEXT(""), TEXT("inclinacao"), Tilt))
		{
			const FString P = TEXT("inclinacao");
			R.OnlyFields(Tilt, P, { TEXT("min_graus"), TEXT("max_graus"), TEXT("inicial_graus"), TEXT("graus_por_s_teclado"), TEXT("graus_por_px_mouse"), TEXT("folga_chao_m") });
			R.Number(Tilt, P, TEXT("min_graus"), 1.0, 89.0, C.PitchMinDeg);
			R.Number(Tilt, P, TEXT("max_graus"), 1.0, 89.9, C.PitchMaxDeg);
			R.Number(Tilt, P, TEXT("inicial_graus"), 1.0, 89.9, C.StartPitchDeg);
			R.Number(Tilt, P, TEXT("graus_por_s_teclado"), 1.0, 360.0, C.PitchDegPerSecond);
			R.Number(Tilt, P, TEXT("graus_por_px_mouse"), 0.01, 5.0, C.PitchDegPerPixel);
			R.Number(Tilt, P, TEXT("folga_chao_m"), 0.0, 100.0, C.GroundClearanceM);
			if (C.PitchMinDeg >= C.PitchMaxDeg)
			{
				R.Error(P, TEXT("min_graus precisa ser menor que max_graus"));
			}
			else if (C.StartPitchDeg < C.PitchMinDeg || C.StartPitchDeg > C.PitchMaxDeg)
			{
				R.Error(FDataReader::Join(P, TEXT("inicial_graus")), TEXT("precisa ficar entre a mínima e a máxima"));
			}
		}

		TSharedPtr<FJsonObject> Zoom;
		if (R.Object(Root, TEXT(""), TEXT("zoom"), Zoom))
		{
			R.OnlyFields(Zoom, TEXT("zoom"), { TEXT("distancia_min_m"), TEXT("distancia_max_m"), TEXT("distancia_inicial_m"),
				TEXT("passo_roda"), TEXT("suavizacao") });
			R.Number(Zoom, TEXT("zoom"), TEXT("distancia_min_m"), 5.0, 1000.0, C.MinDistanceM);
			R.Number(Zoom, TEXT("zoom"), TEXT("distancia_max_m"), 50.0, 20000.0, C.MaxDistanceM);
			R.Number(Zoom, TEXT("zoom"), TEXT("distancia_inicial_m"), 5.0, 20000.0, C.StartDistanceM);
			R.Number(Zoom, TEXT("zoom"), TEXT("passo_roda"), 0.01, 0.9, C.ZoomStep);
			R.Number(Zoom, TEXT("zoom"), TEXT("suavizacao"), 0.5, 100.0, C.ZoomSmoothing);
			if (C.MinDistanceM >= C.MaxDistanceM)
			{
				R.Error(TEXT("zoom"), TEXT("distancia_min_m precisa ser menor que distancia_max_m"));
			}
			else if (C.StartDistanceM < C.MinDistanceM || C.StartDistanceM > C.MaxDistanceM)
			{
				R.Error(TEXT("zoom.distancia_inicial_m"), TEXT("precisa ficar entre a mínima e a máxima"));
			}
		}

		TSharedPtr<FJsonObject> Lens;
		if (R.Object(Root, TEXT(""), TEXT("lente"), Lens))
		{
			R.OnlyFields(Lens, TEXT("lente"), { TEXT("fov_graus") });
			R.Number(Lens, TEXT("lente"), TEXT("fov_graus"), 20.0, 120.0, C.FovDeg);
		}

		TSharedPtr<FJsonObject> Start;
		if (R.Object(Root, TEXT(""), TEXT("inicio"), Start))
		{
			R.OnlyFields(Start, TEXT("inicio"), { TEXT("direcao_graus") });
			R.Number(Start, TEXT("inicio"), TEXT("direcao_graus"), -360.0, 360.0, C.StartYawDeg);
		}
	}

	void ReadInput(FDataReader& R, const TSharedPtr<FJsonObject>& Root, FQuadraInputConfig& C)
	{
		R.OnlyFields(Root, TEXT(""), { TEXT("acoes") });
		TSharedPtr<FJsonObject> Actions;
		if (!R.Object(Root, TEXT(""), TEXT("acoes"), Actions))
		{
			return;
		}
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Actions->Values)
		{
			bool bKnown = false;
			for (int32 i = 0; i < QuadraActionCount; ++i)
			{
				bKnown |= Pair.Key == QuadraActionId(static_cast<EQuadraAction>(i));
			}
			if (!bKnown)
			{
				R.Error(FDataReader::Join(TEXT("acoes"), *Pair.Key), TEXT("ação desconhecida"));
			}
		}
		for (int32 i = 0; i < QuadraActionCount; ++i)
		{
			const TCHAR* Id = QuadraActionId(static_cast<EQuadraAction>(i));
			TArray<FString> Names;
			if (!R.StringList(Actions, TEXT("acoes"), Id, 1, Names))
			{
				continue;
			}
			for (int32 k = 0; k < Names.Num(); ++k)
			{
				const FKey Key{ FName(*Names[k]) };
				if (!Key.IsValid())
				{
					R.Error(FDataReader::Index(FDataReader::Join(TEXT("acoes"), Id), k), FString::Printf(TEXT("tecla \"%s\" não existe na Unreal"), *Names[k]));
					continue;
				}
				C.Keys[i].Add(Key);
			}
		}
	}

	void ReadVisual(FDataReader& R, const TSharedPtr<FJsonObject>& Root, FQuadraVisualConfig& C)
	{
		R.OnlyFields(Root, TEXT(""), { TEXT("chao"), TEXT("terreno"), TEXT("luz"), TEXT("estradas"), TEXT("zonas"), TEXT("servicos"), TEXT("veiculos"), TEXT("mapas"), TEXT("cursor"), TEXT("hud") });

		TSharedPtr<FJsonObject> Ground;
		if (R.Object(Root, TEXT(""), TEXT("chao"), Ground))
		{
			R.OnlyFields(Ground, TEXT("chao"), { TEXT("cor"), TEXT("cor_linha"), TEXT("cor_linha_forte"), TEXT("cor_fora_do_mapa"),
				TEXT("celulas_por_linha_forte"), TEXT("espessura_linha_px") });
			R.Color(Ground, TEXT("chao"), TEXT("cor"), C.Ground);
			R.Color(Ground, TEXT("chao"), TEXT("cor_linha"), C.GridLine);
			R.Color(Ground, TEXT("chao"), TEXT("cor_linha_forte"), C.GridLineMajor);
			R.Color(Ground, TEXT("chao"), TEXT("cor_fora_do_mapa"), C.OutsideMap);
			R.Integer32(Ground, TEXT("chao"), TEXT("celulas_por_linha_forte"), 2, 64, C.CellsPerMajorLine);
			R.Number(Ground, TEXT("chao"), TEXT("espessura_linha_px"), 0.25, 8.0, C.GridLinePixels);
		}

		TSharedPtr<FJsonObject> Light;
		if (R.Object(Root, TEXT(""), TEXT("luz"), Light))
		{
			R.OnlyFields(Light, TEXT("luz"), { TEXT("sol_lux"), TEXT("sol_inclinacao_graus"), TEXT("sol_direcao_graus"), TEXT("ceu_intensidade") });
			R.Number(Light, TEXT("luz"), TEXT("sol_lux"), 0.0, 150000.0, C.SunLux);
			R.Number(Light, TEXT("luz"), TEXT("sol_inclinacao_graus"), -90.0, 0.0, C.SunPitchDeg);
			R.Number(Light, TEXT("luz"), TEXT("sol_direcao_graus"), -360.0, 360.0, C.SunYawDeg);
			R.Number(Light, TEXT("luz"), TEXT("ceu_intensidade"), 0.0, 20.0, C.SkyIntensity);
		}

		TSharedPtr<FJsonObject> Roads;
		if (R.Object(Root, TEXT(""), TEXT("estradas"), Roads))
		{
			const FString P = TEXT("estradas");
			R.OnlyFields(Roads, P, { TEXT("tipos"), TEXT("linha"), TEXT("largura_linha_m"), TEXT("previa_ok"), TEXT("previa_erro"),
				TEXT("demolir"), TEXT("altura_m"), TEXT("pedaco_m"), TEXT("ponte"), TEXT("aterro"), TEXT("ponte_espessura_m"), TEXT("pilar_cada_m"), TEXT("pilar_largura_m") });
			TSharedPtr<FJsonObject> Types;
			if (R.Object(Roads, P, TEXT("tipos"), Types))
			{
				// Os ids são conferidos contra o estradas.json depois, quando os dois arquivos já carregaram.
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Types->Values)
				{
					FLinearColor Color;
					if (R.Color(Types, TEXT("estradas.tipos"), *Pair.Key, Color))
					{
						C.RoadColors.Add(Pair.Key, Color);
					}
				}
			}
			R.Color(Roads, P, TEXT("linha"), C.RoadLine);
			R.Number(Roads, P, TEXT("largura_linha_m"), 0.05, 2.0, C.RoadLineWidthM);
			R.Color(Roads, P, TEXT("previa_ok"), C.PreviewOk);
			R.Color(Roads, P, TEXT("previa_erro"), C.PreviewBad);
			R.Color(Roads, P, TEXT("demolir"), C.DemolishHighlight);
			R.Number(Roads, P, TEXT("altura_m"), 0.005, 1.0, C.RoadHeightM);
			R.Number(Roads, P, TEXT("pedaco_m"), 32.0, 2048.0, C.RoadChunkM);
			R.Color(Roads, P, TEXT("ponte"), C.BridgeColor);
			R.Color(Roads, P, TEXT("aterro"), C.EmbankmentColor);
			R.Number(Roads, P, TEXT("ponte_espessura_m"), 0.2, 10.0, C.BridgeThicknessM);
			R.Number(Roads, P, TEXT("pilar_cada_m"), 4.0, 400.0, C.PillarEveryM);
			R.Number(Roads, P, TEXT("pilar_largura_m"), 0.2, 20.0, C.PillarWidthM);
		}

		TSharedPtr<FJsonObject> Terrain;
		if (R.Object(Root, TEXT(""), TEXT("terreno"), Terrain))
		{
			const FString P = TEXT("terreno");
			R.OnlyFields(Terrain, P, { TEXT("grama"), TEXT("grama_umida"), TEXT("grama_seca"), TEXT("terra"), TEXT("rocha"), TEXT("areia"), TEXT("borda"),
				TEXT("terra_inclinacao_graus"), TEXT("rocha_inclinacao_graus"), TEXT("areia_acima_da_agua_m"), TEXT("variacao"), TEXT("pedaco_celulas"),
				TEXT("forca_grade"), TEXT("borda_profundidade_m"), TEXT("agua_rasa"), TEXT("agua_funda"),
				TEXT("agua_funda_m") });
			R.Color(Terrain, P, TEXT("grama"), C.TerrainGrass);
			R.Color(Terrain, P, TEXT("grama_umida"), C.TerrainLush);
			R.Color(Terrain, P, TEXT("grama_seca"), C.TerrainDry);
			R.Color(Terrain, P, TEXT("terra"), C.TerrainDirt);
			R.Color(Terrain, P, TEXT("rocha"), C.TerrainRock);
			R.Color(Terrain, P, TEXT("areia"), C.TerrainSand);
			R.Color(Terrain, P, TEXT("borda"), C.TerrainEdge);
			R.Number(Terrain, P, TEXT("terra_inclinacao_graus"), 0.0, 89.0, C.DirtSlopeDeg);
			R.Number(Terrain, P, TEXT("rocha_inclinacao_graus"), 0.0, 89.0, C.RockSlopeDeg);
			R.Number(Terrain, P, TEXT("areia_acima_da_agua_m"), 0.0, 50.0, C.SandAboveWaterM);
			R.Number(Terrain, P, TEXT("variacao"), 0.0, 0.5, C.TerrainVariation);
			R.Integer32(Terrain, P, TEXT("pedaco_celulas"), 8, 256, C.TerrainChunkCells);
			R.Number(Terrain, P, TEXT("forca_grade"), 0.0, 1.0, C.GridStrength);
			R.Number(Terrain, P, TEXT("borda_profundidade_m"), 1.0, 500.0, C.EdgeDepthM);
			R.Color(Terrain, P, TEXT("agua_rasa"), C.WaterShallow);
			R.Color(Terrain, P, TEXT("agua_funda"), C.WaterDeep);
			R.Number(Terrain, P, TEXT("agua_funda_m"), 0.1, 100.0, C.WaterDeepM);
		}

		TSharedPtr<FJsonObject> Zones;
		if (R.Object(Root, TEXT(""), TEXT("zonas"), Zones))
		{
			const FString P = TEXT("zonas");
			R.OnlyFields(Zones, P, { TEXT("tipos"), TEXT("sem_zona"), TEXT("altura_celula_m"), TEXT("folga_predio_m"), TEXT("variacao_predio") });
			TSharedPtr<FJsonObject> Types;
			if (R.Object(Zones, P, TEXT("tipos"), Types))
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Types->Values)
				{
					const FString TypePath = FDataReader::Join(TEXT("zonas.tipos"), *Pair.Key);
					TSharedPtr<FJsonObject> Type;
					if (R.Object(Types, TEXT("zonas.tipos"), *Pair.Key, Type))
					{
						R.OnlyFields(Type, TypePath, { TEXT("celula"), TEXT("predio") });
						FLinearColor CellColor, BuildingColor;
						if (R.Color(Type, TypePath, TEXT("celula"), CellColor) && R.Color(Type, TypePath, TEXT("predio"), BuildingColor))
						{
							C.ZoneCellColors.Add(Pair.Key, CellColor);
							C.ZoneBuildingColors.Add(Pair.Key, BuildingColor);
						}
					}
				}
			}
			R.Color(Zones, P, TEXT("sem_zona"), C.UnzonedCell);
			R.Number(Zones, P, TEXT("altura_celula_m"), 0.005, 1.0, C.ZoneTileHeightM);
			R.Number(Zones, P, TEXT("folga_predio_m"), 0.0, 3.0, C.BuildingGapM);
			R.Number(Zones, P, TEXT("variacao_predio"), 0.0, 0.5, C.BuildingTint);
		}

		TSharedPtr<FJsonObject> Services;
		if (R.Object(Root, TEXT(""), TEXT("servicos"), Services))
		{
			const FString P = TEXT("servicos");
			R.OnlyFields(Services, P, { TEXT("tipos"), TEXT("sem_energia"), TEXT("sem_agua"), TEXT("abandonado"), TEXT("mistura_alerta"), TEXT("raio") });
			TSharedPtr<FJsonObject> Types;
			if (R.Object(Services, P, TEXT("tipos"), Types))
			{
				// Conferidos contra o utilidades.json e o servicos.json depois, como as estradas.
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Types->Values)
				{
					FLinearColor Color;
					if (R.Color(Types, TEXT("servicos.tipos"), *Pair.Key, Color))
					{
						C.ServiceColors.Add(Pair.Key, Color);
					}
				}
			}
			R.Color(Services, P, TEXT("sem_energia"), C.NoPower);
			R.Color(Services, P, TEXT("sem_agua"), C.NoWater);
			R.Color(Services, P, TEXT("abandonado"), C.Abandoned);
			R.Number(Services, P, TEXT("mistura_alerta"), 0.0, 1.0, C.AlertMix);
			R.Color(Services, P, TEXT("raio"), C.ServiceRadius);
		}

		TSharedPtr<FJsonObject> Vehicles;
		if (R.Object(Root, TEXT(""), TEXT("veiculos"), Vehicles))
		{
			const FString P = TEXT("veiculos");
			R.OnlyFields(Vehicles, P, { TEXT("cores"), TEXT("largura_m"), TEXT("altura_m") });
			TSharedPtr<FJsonObject> Colors;
			if (R.Object(Vehicles, P, TEXT("cores"), Colors))
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Colors->Values)
				{
					FLinearColor Color;
					if (R.Color(Colors, TEXT("veiculos.cores"), *Pair.Key, Color))
					{
						C.VehicleColors.Add(Color);
					}
				}
				if (Colors->Values.Num() == 0)
				{
					R.Error(TEXT("veiculos.cores"), TEXT("precisa de pelo menos uma cor"));
				}
			}
			R.Number(Vehicles, P, TEXT("largura_m"), 0.5, 10.0, C.VehicleWidthM);
			R.Number(Vehicles, P, TEXT("altura_m"), 0.5, 10.0, C.VehicleHeightM);
		}

		TSharedPtr<FJsonObject> Maps;
		if (R.Object(Root, TEXT(""), TEXT("mapas"), Maps))
		{
			const FString P = TEXT("mapas");
			R.OnlyFields(Maps, P, { TEXT("forca"), TEXT("valor"), TEXT("poluicao"), TEXT("poluicao_maxima"), TEXT("cobertura"), TEXT("energia_agua"), TEXT("trafego"), TEXT("recursos"), TEXT("terrenos") });
			R.Number(Maps, P, TEXT("forca"), 0.0, 1.0, C.MapStrength);
			R.Number(Maps, P, TEXT("poluicao_maxima"), 0.01, 100000.0, C.PollutionScale);
			TSharedPtr<FJsonObject> PlotColors;
			if (R.Object(Maps, P, TEXT("terrenos"), PlotColors))
			{
				const FString TP = TEXT("mapas.terrenos");
				R.OnlyFields(PlotColors, TP, { TEXT("seu"), TEXT("compravel"), TEXT("outro") });
				R.Color(PlotColors, TP, TEXT("seu"), C.PlotOwned);
				R.Color(PlotColors, TP, TEXT("compravel"), C.PlotBuyable);
				R.Color(PlotColors, TP, TEXT("outro"), C.PlotOther);
			}
			TSharedPtr<FJsonObject> Resources;
			if (R.Object(Maps, P, TEXT("recursos"), Resources))
			{
				const FString RP = TEXT("mapas.recursos");
				R.OnlyFields(Resources, RP, { TEXT("fertilidade"), TEXT("madeira"), TEXT("minerio"), TEXT("petroleo"), TEXT("agua_subterranea") });
				const TCHAR* Ids[] = { TEXT("fertilidade"), TEXT("madeira"), TEXT("minerio"), TEXT("petroleo"), TEXT("agua_subterranea") };
				for (int32 i = 0; i < UE_ARRAY_COUNT(Ids); ++i)
				{
					R.Color(Resources, RP, Ids[i], C.ResourceColors[i]);
				}
			}
			R.Color(Maps, P, TEXT("cobertura"), C.CoverageColor);
			auto ReadRamp = [&R, &Maps](const TCHAR* Field, FQuadraRamp& Out)
			{
				TSharedPtr<FJsonObject> Ramp;
				const FString Path = FDataReader::Join(TEXT("mapas"), Field);
				if (R.Object(Maps, TEXT("mapas"), Field, Ramp))
				{
					R.OnlyFields(Ramp, Path, { TEXT("baixo"), TEXT("medio"), TEXT("alto") });
					R.Color(Ramp, Path, TEXT("baixo"), Out.Low);
					R.Color(Ramp, Path, TEXT("medio"), Out.Mid);
					R.Color(Ramp, Path, TEXT("alto"), Out.High);
				}
			};
			ReadRamp(TEXT("valor"), C.ValueRamp);
			ReadRamp(TEXT("poluicao"), C.PollutionRamp);
			ReadRamp(TEXT("energia_agua"), C.UtilityRamp);
			ReadRamp(TEXT("trafego"), C.TrafficRamp);
		}

		TSharedPtr<FJsonObject> Cursor;
		if (R.Object(Root, TEXT(""), TEXT("cursor"), Cursor))
		{
			R.OnlyFields(Cursor, TEXT("cursor"), { TEXT("selecionar"), TEXT("estrada"), TEXT("zona"), TEXT("demolir"), TEXT("servico"), TEXT("terreno"), TEXT("altura_m") });
			for (int32 i = 0; i < QuadraToolCount; ++i)
			{
				R.Color(Cursor, TEXT("cursor"), QuadraToolId(static_cast<EQuadraTool>(i)), C.CursorColors[i]);
			}
			R.Number(Cursor, TEXT("cursor"), TEXT("altura_m"), 0.01, 10.0, C.CursorHeightM);
		}

		TSharedPtr<FJsonObject> Hud;
		if (R.Object(Root, TEXT(""), TEXT("hud"), Hud))
		{
			R.OnlyFields(Hud, TEXT("hud"), { TEXT("papel"), TEXT("papel_botao"), TEXT("papel_escuro"), TEXT("borda"), TEXT("texto"), TEXT("texto_fraco"),
				TEXT("rotulo"), TEXT("acao"), TEXT("acao_fundo"), TEXT("erro"), TEXT("sucesso"), TEXT("veu"),
				TEXT("tamanho_titulo"), TEXT("tamanho_fonte"), TEXT("tamanho_pequeno"), TEXT("tamanho_rotulo") });
			const TPair<const TCHAR*, FLinearColor*> Colors[] = {
				{ TEXT("papel"), &C.HudPaper }, { TEXT("papel_botao"), &C.HudButton }, { TEXT("papel_escuro"), &C.HudPaperDark },
				{ TEXT("borda"), &C.HudBorder }, { TEXT("texto"), &C.HudText }, { TEXT("texto_fraco"), &C.HudDim }, { TEXT("rotulo"), &C.HudLabel },
				{ TEXT("acao"), &C.HudAction }, { TEXT("acao_fundo"), &C.HudActionFill }, { TEXT("erro"), &C.HudError },
				{ TEXT("sucesso"), &C.HudSuccess }, { TEXT("veu"), &C.HudVeil } };
			for (const TPair<const TCHAR*, FLinearColor*>& Color : Colors)
			{
				R.Color(Hud, TEXT("hud"), Color.Key, *Color.Value);
			}
			R.Integer32(Hud, TEXT("hud"), TEXT("tamanho_titulo"), 8, 64, C.HudTitleSize);
			R.Integer32(Hud, TEXT("hud"), TEXT("tamanho_fonte"), 8, 48, C.HudFontSize);
			R.Integer32(Hud, TEXT("hud"), TEXT("tamanho_pequeno"), 8, 48, C.HudSmallSize);
			R.Integer32(Hud, TEXT("hud"), TEXT("tamanho_rotulo"), 8, 48, C.HudLabelSize);
		}
	}

	void ReadGraphics(FDataReader& R, const TSharedPtr<FJsonObject>& Root, FQuadraGraphicsConfig& C)
	{
		R.OnlyFields(Root, TEXT(""), { TEXT("limites_fps"), TEXT("escalas"), TEXT("padrao") });
		TArray<TSharedPtr<FJsonValue>> Limits;
		if (R.Array(Root, TEXT(""), TEXT("limites_fps"), 1, 32, Limits))
		{
			for (int32 i = 0; i < Limits.Num(); ++i)
			{
				double Value = -1.0;
				if (!Limits[i].IsValid() || !Limits[i]->TryGetNumber(Value) || Value < 0.0 || Value > 1000.0 || Value != FMath::FloorToDouble(Value))
				{
					R.Error(FDataReader::Index(TEXT("limites_fps"), i), TEXT("esperado inteiro de 0 (sem limite) a 1000"));
					continue;
				}
				C.FrameLimits.AddUnique(static_cast<int32>(Value));
			}
		}
		TArray<TSharedPtr<FJsonValue>> Scales;
		if (R.Array(Root, TEXT(""), TEXT("escalas"), 1, 16, Scales))
		{
			for (int32 i = 0; i < Scales.Num(); ++i)
			{
				const FString ItemPath = FDataReader::Index(TEXT("escalas"), i);
				const TSharedPtr<FJsonObject> Item = Scales[i].IsValid() ? Scales[i]->AsObject() : nullptr;
				if (!Item.IsValid())
				{
					R.Error(ItemPath, TEXT("esperado objeto"));
					continue;
				}
				R.OnlyFields(Item, ItemPath, { TEXT("id"), TEXT("nome"), TEXT("percentual") });
				FQuadraScaleOption Scale;
				R.String(Item, ItemPath, TEXT("id"), Scale.Id);
				R.String(Item, ItemPath, TEXT("nome"), Scale.Name);
				R.Number(Item, ItemPath, TEXT("percentual"), 25.0, 200.0, Scale.Percent);
				C.Scales.Add(Scale);
			}
		}
		TSharedPtr<FJsonObject> Defaults;
		if (R.Object(Root, TEXT(""), TEXT("padrao"), Defaults))
		{
			C.ReadSettings(R, Defaults, TEXT("padrao"), C.Defaults, true);
		}
	}

	void ReadMenus(FDataReader& R, const TSharedPtr<FJsonObject>& Root, FQuadraMenuConfig& C)
	{
		R.OnlyFields(Root, TEXT(""), { TEXT("categorias") });
		TArray<TSharedPtr<FJsonValue>> Categories;
		if (!R.Array(Root, TEXT(""), TEXT("categorias"), 1, 32, Categories))
		{
			return;
		}
		TSet<FString> CategoryIds;
		for (int32 i = 0; i < Categories.Num(); ++i)
		{
			const FString Path = FDataReader::Index(TEXT("categorias"), i);
			const TSharedPtr<FJsonObject> Object = Categories[i]->AsObject();
			if (!Object.IsValid())
			{
				R.Error(Path, TEXT("precisa ser um objeto"));
				continue;
			}
			R.OnlyFields(Object, Path, { TEXT("id"), TEXT("nome"), TEXT("icone"), TEXT("itens") });
			FQuadraMenuCategory Category;
			R.String(Object, Path, TEXT("id"), Category.Id);
			R.String(Object, Path, TEXT("nome"), Category.Name);
			R.String(Object, Path, TEXT("icone"), Category.Icon);
			if (CategoryIds.Contains(Category.Id))
			{
				R.Error(FDataReader::Join(Path, TEXT("id")), FString::Printf(TEXT("categoria \"%s\" repetida"), *Category.Id));
			}
			CategoryIds.Add(Category.Id);
			TArray<TSharedPtr<FJsonValue>> Items;
			if (R.Array(Object, Path, TEXT("itens"), 1, 32, Items))
			{
				TSet<FString> ItemIds;
				for (int32 k = 0; k < Items.Num(); ++k)
				{
					const FString ItemPath = FDataReader::Index(FDataReader::Join(Path, TEXT("itens")), k);
					const TSharedPtr<FJsonObject> ItemObject = Items[k]->AsObject();
					if (!ItemObject.IsValid())
					{
						R.Error(ItemPath, TEXT("precisa ser um objeto"));
						continue;
					}
					R.OnlyFields(ItemObject, ItemPath, { TEXT("id"), TEXT("nome"), TEXT("icone"), TEXT("ferramenta"), TEXT("tipo"), TEXT("alterna") });
					FQuadraMenuItem Item;
					R.String(ItemObject, ItemPath, TEXT("id"), Item.Id);
					R.String(ItemObject, ItemPath, TEXT("icone"), Item.Icon);
					if (ItemObject->HasField(TEXT("nome")))
					{
						R.String(ItemObject, ItemPath, TEXT("nome"), Item.Name);
					}
					FString Tool;
					if (R.String(ItemObject, ItemPath, TEXT("ferramenta"), Tool))
					{
						const int32 Found = QuadraFindTool(Tool);
						if (Found == INDEX_NONE || Found == static_cast<int32>(EQuadraTool::Select) || Found == static_cast<int32>(EQuadraTool::Demolish))
						{
							R.Error(FDataReader::Join(ItemPath, TEXT("ferramenta")), FString::Printf(TEXT("\"%s\" não é ferramenta de construção (estrada, zona, servico, terreno)"), *Tool));
						}
						else
						{
							Item.Tool = static_cast<EQuadraTool>(Found);
						}
					}
					const bool bType = ItemObject->HasField(TEXT("tipo"));
					const bool bToggle = ItemObject->HasField(TEXT("alterna"));
					if (bType == bToggle)
					{
						R.Error(ItemPath, TEXT("precisa de \"tipo\" ou de \"alterna\", um dos dois"));
					}
					else if (bType)
					{
						R.String(ItemObject, ItemPath, TEXT("tipo"), Item.Type);
					}
					else if (R.String(ItemObject, ItemPath, TEXT("alterna"), Item.Toggle) && (Item.Toggle != TEXT("curva") || Item.Tool != EQuadraTool::Road))
					{
						R.Error(FDataReader::Join(ItemPath, TEXT("alterna")), TEXT("só existe \"curva\", na ferramenta estrada"));
					}
					if (bToggle && Item.Name.IsEmpty())
					{
						R.Error(ItemPath, TEXT("item que alterna precisa de \"nome\""));
					}
					if (ItemIds.Contains(Item.Id))
					{
						R.Error(FDataReader::Join(ItemPath, TEXT("id")), FString::Printf(TEXT("item \"%s\" repetido"), *Item.Id));
					}
					ItemIds.Add(Item.Id);
					Category.Items.Add(MoveTemp(Item));
				}
			}
			C.Categories.Add(MoveTemp(Category));
		}
	}

	template <typename TConfig, typename TReadFn>
	void ReadFile(const FString& Directory, const TCHAR* FileName, TConfig& Out, TArray<FString>& Errors, TReadFn Read)
	{
		FDataReader R(FileName, Errors);
		const TSharedPtr<FJsonObject> Root = R.ParseFile(FPaths::Combine(Directory, FileName));
		if (Root.IsValid())
		{
			Read(R, Root, Out);
		}
	}
}

bool FQuadraPresentationConfig::LoadFromDirectory(const FString& Directory, FQuadraPresentationConfig& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	FQuadraPresentationConfig Loaded;
	ReadFile(Directory, TEXT("camera.json"), Loaded.Camera, OutErrors, &ReadCamera);
	ReadFile(Directory, TEXT("controles.json"), Loaded.Input, OutErrors, &ReadInput);
	ReadFile(Directory, TEXT("visual.json"), Loaded.Visual, OutErrors, &ReadVisual);
	ReadFile(Directory, TEXT("graficos.json"), Loaded.Graphics, OutErrors, &ReadGraphics);
	ReadFile(Directory, TEXT("menus.json"), Loaded.Menus, OutErrors, &ReadMenus);
	if (OutErrors.Num() > ErrorsBefore)
	{
		return false;
	}
	Out = MoveTemp(Loaded);
	return true;
}

#undef LOCTEXT_NAMESPACE
