#include "QuadraConfig.h"
#include "Materials/MaterialInterface.h"
#include "Components/MeshComponent.h"
#include "StaticMeshResources.h"
#include "Engine/StaticMesh.h"
#include "BuildingShape.h"
#include "CityData.h"
#include "DataReader.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"

#define LOCTEXT_NAMESPACE "Quadra.Config"

const TCHAR* QuadraMapId(EQuadraMap Map)
{
	static const TCHAR* Ids[QuadraMapCount] = { TEXT("nenhum"), TEXT("valor"), TEXT("poluicao"), TEXT("ruido"), TEXT("policia"), TEXT("bombeiro"),
		TEXT("saude"), TEXT("lixo"), TEXT("energia"), TEXT("agua"), TEXT("felicidade"), TEXT("aprovacao"), TEXT("classe"), TEXT("nivel"), TEXT("terrenos"), TEXT("fertilidade"),
		TEXT("madeira"), TEXT("minerio"), TEXT("petroleo"), TEXT("agua_subterranea"), TEXT("trafego"),
		TEXT("esgoto"), TEXT("lazer"), TEXT("correio"), TEXT("biblioteca"), TEXT("onibus"),
		TEXT("educacao"), TEXT("escola_fundamental"), TEXT("escola_media"), TEXT("escola_superior"), TEXT("escola_pos"), TEXT("vagas_livres"), TEXT("crime"), TEXT("doenca") };
	return Ids[static_cast<int32>(Map)];
}

FText QuadraMapName(EQuadraMap Map)
{
	switch (Map)
	{
	case EQuadraMap::LandValue: return LOCTEXT("MapaValor", "Valor do terreno");
	case EQuadraMap::Pollution: return LOCTEXT("MapaPoluicao", "Poluição");
	case EQuadraMap::Noise: return LOCTEXT("MapaRuido", "Ruído");
	case EQuadraMap::CitizenClass: return LOCTEXT("MapaClasse", "Classe de quem mora");
	case EQuadraMap::BuildingLevel: return LOCTEXT("MapaNivel", "Nível dos prédios");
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
	case EQuadraMap::Sewage: return LOCTEXT("MapaEsgoto", "Esgoto");
	case EQuadraMap::Leisure: return LOCTEXT("MapaLazer", "Parques e praças");
	case EQuadraMap::Post: return LOCTEXT("MapaCorreio", "Correio");
	case EQuadraMap::Library: return LOCTEXT("MapaBiblioteca", "Biblioteca");
	case EQuadraMap::Transit: return LOCTEXT("MapaOnibus", "Pontos de ônibus");
	case EQuadraMap::Education: return LOCTEXT("MapaEducacao", "Educação de quem mora");
	case EQuadraMap::SchoolPrimary: return LOCTEXT("MapaEscolaFundamental", "Escola fundamental");
	case EQuadraMap::SchoolSecondary: return LOCTEXT("MapaEscolaMedia", "Ensino médio");
	case EQuadraMap::SchoolHigher: return LOCTEXT("MapaEscolaSuperior", "Faculdade e universidade");
	case EQuadraMap::SchoolPost: return LOCTEXT("MapaEscolaPos", "Pós-graduação");
	case EQuadraMap::OpenJobs: return LOCTEXT("MapaVagasLivres", "Vagas abertas");
	case EQuadraMap::Crime: return LOCTEXT("MapaCrime", "Crime");
	case EQuadraMap::Disease: return LOCTEXT("MapaDoenca", "Doença");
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

const TCHAR* QuadraIndirectLightId(EQuadraIndirectLight Mode)
{
	static const TCHAR* Ids[] = { TEXT("desligada"), TEXT("tela"), TEXT("completa") };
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
		TEXT("suavizacao"), TEXT("escala"), TEXT("geracao_de_quadros"), TEXT("reflex"), TEXT("vsync"), TEXT("limite_fps"), TEXT("reflexos_ultra"), TEXT("luz_indireta") });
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
	ReadEnum(R, Object, Path, TEXT("luz_indireta"), &QuadraIndirectLightId, Out.IndirectLight, bRequireAll);
	if (bRequireAll || Object->HasField(TEXT("vsync")))
	{
		R.Bool(Object, Path, TEXT("vsync"), Out.bVSync);
	}
	if (bRequireAll || Object->HasField(TEXT("reflexos_ultra")))
	{
		R.Bool(Object, Path, TEXT("reflexos_ultra"), Out.bUltraReflections);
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
	Object->SetBoolField(TEXT("reflexos_ultra"), S.bUltraReflections);
	Object->SetStringField(TEXT("luz_indireta"), QuadraIndirectLightId(S.IndirectLight));
	return Object;
}

const TCHAR* QuadraActionId(EQuadraAction Action)
{
	static const TCHAR* Ids[QuadraActionCount] = {
		TEXT("mover_frente"), TEXT("mover_tras"), TEXT("mover_esquerda"), TEXT("mover_direita"),
		TEXT("girar_esquerda"), TEXT("girar_direita"), TEXT("aproximar"), TEXT("afastar"),
		TEXT("girar_com_mouse"), TEXT("confirmar"), TEXT("cancelar"),
		TEXT("barra_1"), TEXT("barra_2"), TEXT("barra_3"), TEXT("barra_4"), TEXT("barra_5"), TEXT("barra_6"), TEXT("barra_7"), TEXT("barra_8"), TEXT("barra_9"), TEXT("barra_10"),
		TEXT("proximo_tipo"), TEXT("alternar_curva"),
		TEXT("pausar"), TEXT("acelerar"), TEXT("desacelerar"), TEXT("overlay"), TEXT("orcamento"), TEXT("graficos"), TEXT("mapa"),
		TEXT("inclinar_cima"), TEXT("inclinar_baixo"), TEXT("menu"), TEXT("foto_ultra")
	};
	return Ids[static_cast<int32>(Action)];
}

FKey QuadraPadKey(EQuadraAction Action)
{
	switch (Action)
	{
	case EQuadraAction::Confirm: return EKeys::Gamepad_FaceButton_Bottom;
	case EQuadraAction::Cancel: return EKeys::Gamepad_FaceButton_Right;
	case EQuadraAction::ToggleBudget: return EKeys::Gamepad_FaceButton_Left;
	case EQuadraAction::TogglePause: return EKeys::Gamepad_FaceButton_Top;
	case EQuadraAction::SpeedDown: return EKeys::Gamepad_LeftShoulder;
	case EQuadraAction::SpeedUp: return EKeys::Gamepad_RightShoulder;
	case EQuadraAction::NextType: return EKeys::Gamepad_RightThumbstick;
	case EQuadraAction::NextMap: return EKeys::Gamepad_Special_Left;
	case EQuadraAction::Menu: return EKeys::Gamepad_Special_Right;
	default: return EKeys::Invalid;
	}
}

FText QuadraPadName(const FKey& Key)
{
	const TCHAR* Name = Key == EKeys::Gamepad_FaceButton_Bottom ? TEXT("A") : Key == EKeys::Gamepad_FaceButton_Right ? TEXT("B")
		: Key == EKeys::Gamepad_FaceButton_Left ? TEXT("X") : Key == EKeys::Gamepad_FaceButton_Top ? TEXT("Y")
		: Key == EKeys::Gamepad_LeftShoulder ? TEXT("LB") : Key == EKeys::Gamepad_RightShoulder ? TEXT("RB")
		: Key == EKeys::Gamepad_RightThumbstick ? TEXT("RS") : Key == EKeys::Gamepad_Special_Left ? TEXT("View")
		: Key == EKeys::Gamepad_Special_Right ? TEXT("Menu") : TEXT("");
	return FText::AsCultureInvariant(Name);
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
	case EQuadraAction::PhotoUltra: return LOCTEXT("AcaoFotoUltra", "Foto em path tracing (Ultra)");
	default:
		if (QuadraBarSlot(Action) != INDEX_NONE)
		{
			return FText::Format(LOCTEXT("AcaoBarra", "Barra de construção, botão {0}"), QuadraBarSlot(Action) + 1);
		}
		return FText::GetEmpty();
	}
}

int32 QuadraBarSlot(EQuadraAction Action)
{
	const int32 Slot = static_cast<int32>(Action) - static_cast<int32>(EQuadraAction::Bar1);
	return Slot >= 0 && Slot < QuadraBarSlotCount ? Slot : INDEX_NONE;
}

EQuadraAction QuadraBarAction(int32 Slot)
{
	return Slot >= 0 && Slot < QuadraBarSlotCount ? static_cast<EQuadraAction>(static_cast<int32>(EQuadraAction::Bar1) + Slot) : EQuadraAction::Count;
}

bool QuadraIsRetiredActionId(const FString& Id)
{
	// Até a 5.0.0 as teclas eram por ferramenta e ficaram fora da ordem da barra.
	return Id == TEXT("ferramenta_selecionar") || Id == TEXT("ferramenta_estrada") || Id == TEXT("ferramenta_zona")
		|| Id == TEXT("ferramenta_demolir") || Id == TEXT("ferramenta_servico");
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
	static const TCHAR* Ids[QuadraToolCount] = { TEXT("selecionar"), TEXT("estrada"), TEXT("zona"), TEXT("demolir"), TEXT("servico"), TEXT("terreno"),
		TEXT("sentido"), TEXT("controle"), TEXT("faixa"), TEXT("bairro"), TEXT("ponto_onibus"), TEXT("linha_onibus"), TEXT("pedagio"), TEXT("condominio"), TEXT("distrito") };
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
		R.OnlyFields(Root, TEXT(""), { TEXT("chao"), TEXT("terreno"), TEXT("luz"), TEXT("estradas"), TEXT("zonas"), TEXT("servicos"), TEXT("veiculos"), TEXT("mapas"), TEXT("cursor"), TEXT("hud"), TEXT("formas"), TEXT("arvores"), TEXT("pedestres"), TEXT("clima"), TEXT("onibus"), TEXT("civico") });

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
			R.OnlyFields(Light, TEXT("luz"), { TEXT("sol_lux"), TEXT("sol_inclinacao_graus"), TEXT("sol_direcao_graus"), TEXT("ceu_intensidade"), TEXT("nascer_hora"),
				TEXT("por_do_sol_hora"), TEXT("lua_lux"), TEXT("lua_cor"), TEXT("nuvens"), TEXT("nevoa_densidade"), TEXT("noite_exposicao"), TEXT("dia_ev_minimo") });
			R.Number(Light, TEXT("luz"), TEXT("sol_lux"), 0.0, 150000.0, C.SunLux);
			R.Number(Light, TEXT("luz"), TEXT("sol_inclinacao_graus"), -90.0, 0.0, C.SunPitchDeg);
			R.Number(Light, TEXT("luz"), TEXT("sol_direcao_graus"), -360.0, 360.0, C.SunYawDeg);
			R.Number(Light, TEXT("luz"), TEXT("ceu_intensidade"), 0.0, 20.0, C.SkyIntensity);
			R.Number(Light, TEXT("luz"), TEXT("nascer_hora"), 0.0, 12.0, C.SunriseHour);
			R.Number(Light, TEXT("luz"), TEXT("por_do_sol_hora"), 12.0, 24.0, C.SunsetHour);
			R.Number(Light, TEXT("luz"), TEXT("lua_lux"), 0.0, 100.0, C.MoonLux);
			R.Color(Light, TEXT("luz"), TEXT("lua_cor"), C.MoonColor);
			R.Bool(Light, TEXT("luz"), TEXT("nuvens"), C.bClouds);
			R.Number(Light, TEXT("luz"), TEXT("nevoa_densidade"), 0.0, 1.0, C.FogDensity);
			R.Number(Light, TEXT("luz"), TEXT("noite_exposicao"), -15.0, 5.0, C.NightExposureBias);
			R.Number(Light, TEXT("luz"), TEXT("dia_ev_minimo"), -10.0, 20.0, C.DayMinEv);
		}

		TSharedPtr<FJsonObject> Roads;
		if (R.Object(Root, TEXT(""), TEXT("estradas"), Roads))
		{
			const FString P = TEXT("estradas");
			R.OnlyFields(Roads, P, { TEXT("tipos"), TEXT("linha"), TEXT("largura_linha_m"), TEXT("previa_ok"), TEXT("previa_erro"),
				TEXT("demolir"), TEXT("altura_m"), TEXT("pedaco_m"), TEXT("ponte"), TEXT("aterro"), TEXT("ponte_espessura_m"), TEXT("pilar_cada_m"), TEXT("pilar_largura_m"),
				TEXT("poste_cada_m"), TEXT("poste_altura_m"), TEXT("cor_poste"), TEXT("poste_luzes"), TEXT("poste_alcance_m"), TEXT("poste_candelas"), TEXT("cor_luz_poste"), TEXT("canteiro"), TEXT("faixa_pedestre"), TEXT("meio_fio"), TEXT("calcada") });
			// M13, opcionais: sem o campo fica a cor do código.
			const TPair<const TCHAR*, FLinearColor*> Extras[] = { { TEXT("canteiro"), &C.MedianColor }, { TEXT("faixa_pedestre"), &C.CrossingColor }, { TEXT("meio_fio"), &C.CurbColor }, { TEXT("calcada"), &C.SidewalkColor } };
			for (const TPair<const TCHAR*, FLinearColor*>& Extra : Extras)
			{
				if (Roads->HasField(Extra.Key))
				{
					R.Color(Roads, P, Extra.Key, *Extra.Value);
				}
			}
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
			R.Number(Roads, P, TEXT("poste_cada_m"), 8.0, 1000.0, C.LampEveryM);
			R.Number(Roads, P, TEXT("poste_altura_m"), 2.0, 30.0, C.LampHeightM);
			R.Color(Roads, P, TEXT("cor_poste"), C.LampColor);
			R.Integer32(Roads, P, TEXT("poste_luzes"), 0, 1000, C.LampLights);
			R.Number(Roads, P, TEXT("poste_alcance_m"), 5.0, 100.0, C.LampReachM);
			R.Number(Roads, P, TEXT("poste_candelas"), 0.0, 10000.0, C.LampCandela);
			R.Color(Roads, P, TEXT("cor_luz_poste"), C.LampLightColor);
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
			R.OnlyFields(Services, P, { TEXT("tipos"), TEXT("sem_energia"), TEXT("sem_agua"), TEXT("abandonado"), TEXT("queimando"), TEXT("mistura_alerta"), TEXT("raio") });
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
			if (Services->HasField(TEXT("queimando")))
			{
				R.Color(Services, P, TEXT("queimando"), C.Burning);
			}
			R.Number(Services, P, TEXT("mistura_alerta"), 0.0, 1.0, C.AlertMix);
			R.Color(Services, P, TEXT("raio"), C.ServiceRadius);
		}

		TSharedPtr<FJsonObject> Shapes;
		if (R.Object(Root, TEXT(""), TEXT("formas"), Shapes))
		{
			const FString P = TEXT("formas");
			R.OnlyFields(Shapes, P, { TEXT("estilos"), TEXT("estilo_publico"), TEXT("estilos_publicos"), TEXT("paredes"), TEXT("telhados"), TEXT("toldos"), TEXT("plantacao"),
				TEXT("acabamento"), TEXT("escuro"), TEXT("vidro"), TEXT("piso"), TEXT("madeira"), TEXT("metal") });
			const FString KnownStyles = FString::Join(FBuildingGrammar::Styles(), TEXT(", "));
			TSharedPtr<FJsonObject> Styles;
			if (R.Object(Shapes, P, TEXT("estilos"), Styles))
			{
				// Os tipos são conferidos contra o predios.json depois, como as cores das zonas.
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Styles->Values)
				{
					FString Style;
					if (R.String(Styles, TEXT("formas.estilos"), *Pair.Key, Style))
					{
						if (FBuildingGrammar::IsStyle(Style))
						{
							C.BuildingStyles.Add(Pair.Key, Style);
						}
						else
						{
							R.Error(FDataReader::Join(TEXT("formas.estilos"), *Pair.Key), FString::Printf(TEXT("estilo \"%s\" não existe (tem %s)"), *Style, *KnownStyles));
						}
					}
				}
			}
			TSharedPtr<FJsonObject> PublicStyles;
			if (Shapes->HasField(TEXT("estilos_publicos")) && R.Object(Shapes, P, TEXT("estilos_publicos"), PublicStyles))
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : PublicStyles->Values)
				{
					FString Style;
					if (R.String(PublicStyles, TEXT("formas.estilos_publicos"), *Pair.Key, Style))
					{
						if (FBuildingGrammar::IsStyle(Style))
						{
							C.PublicStyles.Add(Pair.Key, Style);
						}
						else
						{
							R.Error(FDataReader::Join(TEXT("formas.estilos_publicos"), *Pair.Key), FString::Printf(TEXT("estilo \"%s\" não existe (tem %s)"), *Style, *KnownStyles));
						}
					}
				}
			}
			if (R.String(Shapes, P, TEXT("estilo_publico"), C.PublicStyle) && !FBuildingGrammar::IsStyle(C.PublicStyle))
			{
				R.Error(FDataReader::Join(P, TEXT("estilo_publico")), FString::Printf(TEXT("estilo \"%s\" não existe (tem %s)"), *C.PublicStyle, *KnownStyles));
			}
			TSharedPtr<FJsonObject> Walls;
			if (R.Object(Shapes, P, TEXT("paredes"), Walls))
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Walls->Values)
				{
					TArray<FLinearColor> Palette;
					if (R.ColorList(Walls, TEXT("formas.paredes"), *Pair.Key, 1, Palette))
					{
						C.WallPalettes.Add(Pair.Key, Palette);
					}
				}
			}
			R.ColorList(Shapes, P, TEXT("telhados"), 1, C.RoofPalette);
			R.ColorList(Shapes, P, TEXT("toldos"), 1, C.AccentPalette);
			R.ColorList(Shapes, P, TEXT("plantacao"), 1, C.CropPalette);
			R.Color(Shapes, P, TEXT("acabamento"), C.TrimColor);
			R.Color(Shapes, P, TEXT("escuro"), C.DarkColor);
			R.Color(Shapes, P, TEXT("vidro"), C.GlassColor);
			R.Color(Shapes, P, TEXT("piso"), C.PavementColor);
			R.Color(Shapes, P, TEXT("madeira"), C.WoodColor);
			R.Color(Shapes, P, TEXT("metal"), C.MetalColor);
		}

		TSharedPtr<FJsonObject> Trees;
		if (R.Object(Root, TEXT(""), TEXT("arvores"), Trees))
		{
			const FString P = TEXT("arvores");
			R.OnlyFields(Trees, P, { TEXT("pedaco_m"), TEXT("espaco_m"), TEXT("variacoes"), TEXT("floresta_limiar"), TEXT("campo"), TEXT("rua_cada_m"), TEXT("quintal"), TEXT("folga_estrada_m"),
				TEXT("inclinacao_max_graus"), TEXT("lod1_tela"), TEXT("lod2_tela"), TEXT("sombra"), TEXT("cor_casca"), TEXT("especies"), TEXT("distancia_max_m") });
			R.Number(Trees, P, TEXT("pedaco_m"), 128.0, 4096.0, C.TreeChunkM);
			R.Number(Trees, P, TEXT("espaco_m"), 3.0, 64.0, C.TreeSpacingM);
			R.Integer32(Trees, P, TEXT("variacoes"), 1, 8, C.TreeVariants);
			R.Number(Trees, P, TEXT("floresta_limiar"), 0.0, 1.0, C.ForestThreshold);
			R.Number(Trees, P, TEXT("campo"), 0.0, 1.0, C.MeadowChance);
			R.Number(Trees, P, TEXT("rua_cada_m"), 0.0, 200.0, C.StreetTreeEveryM);
			R.Number(Trees, P, TEXT("quintal"), 0.0, 1.0, C.GardenTreeChance);
			R.Number(Trees, P, TEXT("folga_estrada_m"), 0.0, 50.0, C.TreeRoadClearanceM);
			R.Number(Trees, P, TEXT("inclinacao_max_graus"), 0.0, 90.0, C.TreeMaxSlopeDeg);
			double Lod1 = C.TreeLod1Screen, Lod2 = C.TreeLod2Screen;
			R.Number(Trees, P, TEXT("lod1_tela"), 0.001, 1.0, Lod1);
			R.Number(Trees, P, TEXT("lod2_tela"), 0.0001, 1.0, Lod2);
			C.TreeLod1Screen = static_cast<float>(Lod1);
			C.TreeLod2Screen = static_cast<float>(FMath::Min(Lod2, Lod1));
			R.Bool(Trees, P, TEXT("sombra"), C.bTreeShadows);
			R.Number(Trees, P, TEXT("distancia_max_m"), 0.0, 100000.0, C.TreeCullM);
			R.Color(Trees, P, TEXT("cor_casca"), C.BarkColor);
			TArray<TSharedPtr<FJsonValue>> Species;
			if (R.Array(Trees, P, TEXT("especies"), 1, 16, Species))
			{
				for (int32 i = 0; i < Species.Num(); ++i)
				{
					const FString ItemPath = FDataReader::Index(TEXT("arvores.especies"), i);
					const TSharedPtr<FJsonObject> Item = Species[i].IsValid() ? Species[i]->AsObject() : nullptr;
					if (!Item.IsValid())
					{
						R.Error(ItemPath, TEXT("esperado objeto"));
						continue;
					}
					R.OnlyFields(Item, ItemPath, { TEXT("id"), TEXT("forma"), TEXT("altura_m"), TEXT("tronco_raio_m"), TEXT("niveis"), TEXT("filhos"), TEXT("angulo_graus"),
						TEXT("encurta"), TEXT("folha_m"), TEXT("folhas_por_ponta"), TEXT("sobe"), TEXT("folhas"), TEXT("peso"), TEXT("terreno_min"), TEXT("terreno_max") });
					FQuadraTreeKind Kind;
					FTreeSpecies& S = Kind.Species;
					R.String(Item, ItemPath, TEXT("id"), S.Id);
					FString Form;
					if (R.String(Item, ItemPath, TEXT("forma"), Form) && !FTreeGenerator::ParseForm(Form, S.Form))
					{
						R.Error(FDataReader::Join(ItemPath, TEXT("forma")), FString::Printf(TEXT("esperado galhos, conifera ou palmeira, veio \"%s\""), *Form));
					}
					R.Number(Item, ItemPath, TEXT("altura_m"), 1.0, 60.0, S.HeightM);
					R.Number(Item, ItemPath, TEXT("tronco_raio_m"), 0.02, 3.0, S.TrunkRadiusM);
					R.Integer32(Item, ItemPath, TEXT("niveis"), 1, 6, S.Depth);
					R.Integer32(Item, ItemPath, TEXT("filhos"), 1, 5, S.Children);
					R.Number(Item, ItemPath, TEXT("angulo_graus"), 0.0, 90.0, S.AngleDeg);
					R.Number(Item, ItemPath, TEXT("encurta"), 0.3, 1.0, S.LengthRatio);
					R.Number(Item, ItemPath, TEXT("folha_m"), 0.1, 10.0, S.LeafSizeM);
					R.Integer32(Item, ItemPath, TEXT("folhas_por_ponta"), 1, 8, S.LeavesPerTip);
					R.Number(Item, ItemPath, TEXT("sobe"), 0.0, 1.0, S.Upward);
					R.ColorList(Item, ItemPath, TEXT("folhas"), 1, Kind.LeafColors);
					R.Number(Item, ItemPath, TEXT("peso"), 0.0, 100.0, Kind.Weight);
					R.Number(Item, ItemPath, TEXT("terreno_min"), 0.0, 1.0, Kind.TerrainMin);
					R.Number(Item, ItemPath, TEXT("terreno_max"), 0.0, 1.0, Kind.TerrainMax);
					C.TreeKinds.Add(Kind);
				}
			}
		}

		if (Root->HasField(TEXT("onibus")))
		{
			TSharedPtr<FJsonObject> Bus;
			if (R.Object(Root, TEXT(""), TEXT("onibus"), Bus))
			{
				R.OnlyFields(Bus, TEXT("onibus"), { TEXT("cores_linhas"), TEXT("abrigo"), TEXT("sem_linha") });
				C.BusLineColors.Reset();
				R.ColorList(Bus, TEXT("onibus"), TEXT("cores_linhas"), 1, C.BusLineColors);
				R.Color(Bus, TEXT("onibus"), TEXT("abrigo"), C.StopShelterColor);
				R.Color(Bus, TEXT("onibus"), TEXT("sem_linha"), C.StopIdleColor);
			}
		}

		if (Root->HasField(TEXT("civico")))
		{
			TSharedPtr<FJsonObject> Civic;
			if (R.Object(Root, TEXT(""), TEXT("civico"), Civic))
			{
				const FString P = TEXT("civico");
				R.OnlyFields(Civic, P, { TEXT("cabine"), TEXT("faixa_pedagio"), TEXT("vidro_cabine"), TEXT("muro"), TEXT("portaria"), TEXT("altura_muro_m"), TEXT("pedaco_muro_m") });
				R.Color(Civic, P, TEXT("cabine"), C.TollFrameColor);
				R.Color(Civic, P, TEXT("faixa_pedagio"), C.TollStripeColor);
				R.Color(Civic, P, TEXT("vidro_cabine"), C.TollGlassColor);
				R.Color(Civic, P, TEXT("muro"), C.CondoWallColor);
				R.Color(Civic, P, TEXT("portaria"), C.CondoGateColor);
				R.Number(Civic, P, TEXT("altura_muro_m"), 0.5, 10.0, C.CondoWallHeightM);
				R.Number(Civic, P, TEXT("pedaco_muro_m"), 1.0, 20.0, C.CondoWallStepM);
			}
		}

		TSharedPtr<FJsonObject> Vehicles;
		if (R.Object(Root, TEXT(""), TEXT("veiculos"), Vehicles))
		{
			const FString P = TEXT("veiculos");
			R.OnlyFields(Vehicles, P, { TEXT("cores"), TEXT("tipos"), TEXT("quadros_vat") });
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
			R.Integer32(Vehicles, P, TEXT("quadros_vat"), 2, 64, C.VehicleVatFrames);
			TArray<TSharedPtr<FJsonValue>> Kinds;
			if (R.Array(Vehicles, P, TEXT("tipos"), 1, 16, Kinds))
			{
				for (int32 i = 0; i < Kinds.Num(); ++i)
				{
					const FString ItemPath = FDataReader::Index(TEXT("veiculos.tipos"), i);
					const TSharedPtr<FJsonObject> Item = Kinds[i].IsValid() ? Kinds[i]->AsObject() : nullptr;
					if (!Item.IsValid())
					{
						R.Error(ItemPath, TEXT("esperado objeto"));
						continue;
					}
					R.OnlyFields(Item, ItemPath, { TEXT("id"), TEXT("forma"), TEXT("peso"), TEXT("comprimento_m"), TEXT("largura_m"), TEXT("altura_m"), TEXT("variacoes"), TEXT("cores"), TEXT("cores2"), TEXT("servico") });
					FQuadraVehicleKind Kind;
					R.String(Item, ItemPath, TEXT("id"), Kind.Id);
					if (Item->HasField(TEXT("servico")))
					{
						R.Bool(Item, ItemPath, TEXT("servico"), Kind.bService);
					}
					FString Shape;
					if (R.String(Item, ItemPath, TEXT("forma"), Shape) && !QuadraAgentMeshes::ParseVehicleShape(Shape, Kind.Spec.Shape))
					{
						R.Error(FDataReader::Join(ItemPath, TEXT("forma")), FString::Printf(TEXT("esperado carro, moto, caminhao ou onibus, veio \"%s\""), *Shape));
					}
					R.Number(Item, ItemPath, TEXT("peso"), 0.0, 100.0, Kind.Weight);
					R.Number(Item, ItemPath, TEXT("comprimento_m"), 1.0, 30.0, Kind.Spec.LengthM);
					R.Number(Item, ItemPath, TEXT("largura_m"), 0.4, 5.0, Kind.Spec.WidthM);
					R.Number(Item, ItemPath, TEXT("altura_m"), 0.8, 6.0, Kind.Spec.HeightM);
					R.Integer32(Item, ItemPath, TEXT("variacoes"), 1, 8, Kind.Variants);
					if (Item->HasField(TEXT("cores")))
					{
						R.ColorList(Item, ItemPath, TEXT("cores"), 1, Kind.Colors);
					}
					R.ColorList(Item, ItemPath, TEXT("cores2"), 1, Kind.Colors2);
					C.VehicleKinds.Add(Kind);
				}
			}
		}

		TSharedPtr<FJsonObject> Weather;
		if (R.Object(Root, TEXT(""), TEXT("clima"), Weather))
		{
			const FString P = TEXT("clima");
			R.OnlyFields(Weather, P, { TEXT("caixa_m"), TEXT("chuva"), TEXT("neve"), TEXT("molha_s"), TEXT("seca_s"), TEXT("neve_cobre_s"), TEXT("neve_derrete_s"),
				TEXT("neblina_densidade"), TEXT("nuvens_tiram_sol"), TEXT("raio_lux"), TEXT("raio_cor") });
			R.Number(Weather, P, TEXT("caixa_m"), 4.0, 200.0, C.WeatherBoxM);
			TSharedPtr<FJsonObject> Rain;
			if (R.Object(Weather, P, TEXT("chuva"), Rain))
			{
				const FString PR = TEXT("clima.chuva");
				R.OnlyFields(Rain, PR, { TEXT("gotas"), TEXT("velocidade_ms"), TEXT("comprimento_m"), TEXT("largura_m"), TEXT("opacidade"), TEXT("inclinacao"), TEXT("cor") });
				R.Integer32(Rain, PR, TEXT("gotas"), 1, 20000, C.RainDrops);
				R.Number(Rain, PR, TEXT("velocidade_ms"), 0.1, 100.0, C.RainSpeedMs);
				R.Number(Rain, PR, TEXT("comprimento_m"), 0.01, 10.0, C.RainLengthM);
				R.Number(Rain, PR, TEXT("largura_m"), 0.001, 1.0, C.RainWidthM);
				R.Number(Rain, PR, TEXT("opacidade"), 0.0, 1.0, C.RainOpacity);
				R.Number(Rain, PR, TEXT("inclinacao"), -2.0, 2.0, C.RainSlant);
				R.Color(Rain, PR, TEXT("cor"), C.RainColor);
			}
			TSharedPtr<FJsonObject> Snow;
			if (R.Object(Weather, P, TEXT("neve"), Snow))
			{
				const FString PS = TEXT("clima.neve");
				R.OnlyFields(Snow, PS, { TEXT("flocos"), TEXT("velocidade_ms"), TEXT("tamanho_m"), TEXT("opacidade"), TEXT("balanco_m"), TEXT("cor") });
				R.Integer32(Snow, PS, TEXT("flocos"), 1, 20000, C.SnowFlakes);
				R.Number(Snow, PS, TEXT("velocidade_ms"), 0.05, 20.0, C.SnowSpeedMs);
				R.Number(Snow, PS, TEXT("tamanho_m"), 0.005, 1.0, C.SnowSizeM);
				R.Number(Snow, PS, TEXT("opacidade"), 0.0, 1.0, C.SnowOpacity);
				R.Number(Snow, PS, TEXT("balanco_m"), 0.0, 10.0, C.SnowSwayM);
				R.Color(Snow, PS, TEXT("cor"), C.SnowColor);
			}
			R.Number(Weather, P, TEXT("molha_s"), 0.1, 10000.0, C.WetSeconds);
			R.Number(Weather, P, TEXT("seca_s"), 0.1, 10000.0, C.DrySeconds);
			R.Number(Weather, P, TEXT("neve_cobre_s"), 0.1, 10000.0, C.SnowCoverSeconds);
			R.Number(Weather, P, TEXT("neve_derrete_s"), 0.1, 10000.0, C.SnowMeltSeconds);
			R.Number(Weather, P, TEXT("neblina_densidade"), 0.0, 1.0, C.WeatherFogDensity);
			R.Number(Weather, P, TEXT("nuvens_tiram_sol"), 0.0, 1.0, C.CloudsDimSun);
			R.Number(Weather, P, TEXT("raio_lux"), 0.0, 1000.0, C.LightningLux);
			R.Color(Weather, P, TEXT("raio_cor"), C.LightningColor);
		}

		TSharedPtr<FJsonObject> People;
		if (R.Object(Root, TEXT(""), TEXT("pedestres"), People))
		{
			const FString P = TEXT("pedestres");
			R.OnlyFields(People, P, { TEXT("quantidade"), TEXT("raio_m"), TEXT("velocidade_min_ms"), TEXT("velocidade_max_ms"), TEXT("calcada_m"), TEXT("passada_m"),
				TEXT("variacoes"), TEXT("quadros_vat"), TEXT("camisas"), TEXT("calcas"), TEXT("peles") });
			R.Integer32(People, P, TEXT("quantidade"), 0, 50000, C.PedestrianCount);
			R.Number(People, P, TEXT("raio_m"), 50.0, 5000.0, C.PedestrianRadiusM);
			R.Number(People, P, TEXT("velocidade_min_ms"), 0.1, 5.0, C.PedestrianMinSpeedMs);
			R.Number(People, P, TEXT("velocidade_max_ms"), 0.1, 5.0, C.PedestrianMaxSpeedMs);
			C.PedestrianMaxSpeedMs = FMath::Max(C.PedestrianMaxSpeedMs, C.PedestrianMinSpeedMs);
			R.Number(People, P, TEXT("calcada_m"), 0.0, 10.0, C.PedestrianSidewalkM);
			R.Number(People, P, TEXT("passada_m"), 0.3, 5.0, C.PedestrianStrideM);
			R.Integer32(People, P, TEXT("variacoes"), 1, 32, C.PedestrianVariants);
			R.Integer32(People, P, TEXT("quadros_vat"), 2, 64, C.PedestrianVatFrames);
			R.ColorList(People, P, TEXT("camisas"), 1, C.ShirtColors);
			R.ColorList(People, P, TEXT("calcas"), 1, C.PantsColors);
			R.ColorList(People, P, TEXT("peles"), 1, C.SkinColors);
		}

		TSharedPtr<FJsonObject> Maps;
		if (R.Object(Root, TEXT(""), TEXT("mapas"), Maps))
		{
			const FString P = TEXT("mapas");
			R.OnlyFields(Maps, P, { TEXT("forca"), TEXT("valor"), TEXT("poluicao"), TEXT("poluicao_maxima"), TEXT("cobertura"), TEXT("energia_agua"), TEXT("trafego"), TEXT("recursos"), TEXT("terrenos"),
				TEXT("ruido"), TEXT("ruido_maximo"), TEXT("crime_maximo"), TEXT("classes") });
			R.Number(Maps, P, TEXT("forca"), 0.0, 1.0, C.MapStrength);
			R.Number(Maps, P, TEXT("poluicao_maxima"), 0.01, 100000.0, C.PollutionScale);
			R.Number(Maps, P, TEXT("ruido_maximo"), 0.01, 100000.0, C.NoiseScale);
			if (Maps->HasField(TEXT("crime_maximo")))
			{
				R.Number(Maps, P, TEXT("crime_maximo"), 0.01, 100000.0, C.CrimeScale);
			}
			TSharedPtr<FJsonObject> ClassColors;
			if (R.Object(Maps, P, TEXT("classes"), ClassColors))
			{
				const FString CP = TEXT("mapas.classes");
				R.OnlyFields(ClassColors, CP, { CitizenClassId(0), CitizenClassId(1), CitizenClassId(2) });
				for (int32 Class = 0; Class < 3; ++Class)
				{
					R.Color(ClassColors, CP, CitizenClassId(Class), C.ClassColors[Class]);
				}
			}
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
			ReadRamp(TEXT("ruido"), C.NoiseRamp);
			ReadRamp(TEXT("energia_agua"), C.UtilityRamp);
			ReadRamp(TEXT("trafego"), C.TrafficRamp);
		}

		TSharedPtr<FJsonObject> Cursor;
		if (R.Object(Root, TEXT(""), TEXT("cursor"), Cursor))
		{
			R.OnlyFields(Cursor, TEXT("cursor"), { TEXT("selecionar"), TEXT("estrada"), TEXT("zona"), TEXT("demolir"), TEXT("servico"), TEXT("terreno"),
				TEXT("sentido"), TEXT("controle"), TEXT("faixa"), TEXT("bairro"), TEXT("ponto_onibus"), TEXT("linha_onibus"), TEXT("pedagio"), TEXT("condominio"), TEXT("distrito"), TEXT("altura_m") });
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
				TEXT("rotulo"), TEXT("acao"), TEXT("acao_fundo"), TEXT("acao_cheia"), TEXT("erro"), TEXT("sucesso"), TEXT("veu"),
				TEXT("raio_painel"), TEXT("raio_botao"), TEXT("tamanho_titulo"), TEXT("tamanho_grande"), TEXT("tamanho_fonte"),
				TEXT("lado"), TEXT("lado_fio"), TEXT("placa_lado"), TEXT("placa_fio") });
			const TPair<const TCHAR*, FLinearColor*> Colors[] = {
				{ TEXT("papel"), &C.HudPaper }, { TEXT("papel_botao"), &C.HudButton }, { TEXT("papel_escuro"), &C.HudPaperDark },
				{ TEXT("borda"), &C.HudBorder }, { TEXT("texto"), &C.HudText }, { TEXT("texto_fraco"), &C.HudDim }, { TEXT("rotulo"), &C.HudLabel },
				{ TEXT("acao"), &C.HudAction }, { TEXT("acao_fundo"), &C.HudActionFill }, { TEXT("erro"), &C.HudError },
				{ TEXT("sucesso"), &C.HudSuccess }, { TEXT("veu"), &C.HudVeil }, { TEXT("acao_cheia"), &C.HudActionSolid },
				{ TEXT("lado"), &C.HudSide }, { TEXT("lado_fio"), &C.HudSideLine }, { TEXT("placa_lado"), &C.HudPlateSide }, { TEXT("placa_fio"), &C.HudPlateLine } };
			for (const TPair<const TCHAR*, FLinearColor*>& Color : Colors)
			{
				R.Color(Hud, TEXT("hud"), Color.Key, *Color.Value);
			}
			const TPair<const TCHAR*, float*> Sizes[] = { { TEXT("tamanho_titulo"), &C.HudTitleSize }, { TEXT("tamanho_grande"), &C.HudBigSize }, { TEXT("tamanho_fonte"), &C.HudFontSize } };
			for (const TPair<const TCHAR*, float*>& Size : Sizes)
			{
				double Value = *Size.Value;
				R.Number(Hud, TEXT("hud"), Size.Key, 8.0, 64.0, Value);
				*Size.Value = static_cast<float>(Value);
			}
			double PanelRadius = C.HudPanelRadius, ButtonRadius = C.HudButtonRadius;
			R.Number(Hud, TEXT("hud"), TEXT("raio_painel"), 0.0, 48.0, PanelRadius);
			R.Number(Hud, TEXT("hud"), TEXT("raio_botao"), 0.0, 48.0, ButtonRadius);
			C.HudPanelRadius = static_cast<float>(PanelRadius);
			C.HudButtonRadius = static_cast<float>(ButtonRadius);
		}
	}

	void ReadGraphics(FDataReader& R, const TSharedPtr<FJsonObject>& Root, FQuadraGraphicsConfig& C)
	{
		R.OnlyFields(Root, TEXT(""), { TEXT("limites_fps"), TEXT("escalas"), TEXT("padrao"), TEXT("foto_amostras") });
		R.Integer32(Root, TEXT(""), TEXT("foto_amostras"), 1, 4096, C.PhotoSamples);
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
					// Sentido e faixa de pedestres (M13), ponto e linha de ônibus (M16) não têm tipo: o item só escolhe a ferramenta.
					const bool bUntyped = Item.Tool == EQuadraTool::Oneway || Item.Tool == EQuadraTool::Crossing || Item.Tool == EQuadraTool::BusStop || Item.Tool == EQuadraTool::BusLine
						|| Item.Tool == EQuadraTool::Toll || Item.Tool == EQuadraTool::Condo || Item.Tool == EQuadraTool::Ward;
					if (bUntyped)
					{
						if (bType || bToggle)
						{
							R.Error(ItemPath, FString::Printf(TEXT("a ferramenta \"%s\" não leva \"tipo\" nem \"alterna\""), QuadraToolId(Item.Tool)));
						}
						else if (Item.Name.IsEmpty())
						{
							R.Error(ItemPath, TEXT("item sem tipo precisa de \"nome\""));
						}
					}
					else if (bType == bToggle)
					{
						R.Error(ItemPath, TEXT("precisa de \"tipo\" ou de \"alterna\", um dos dois"));
					}
					else if (bType)
					{
						R.String(ItemObject, ItemPath, TEXT("tipo"), Item.Type);
					}
					else if (R.String(ItemObject, ItemPath, TEXT("alterna"), Item.Toggle) && ((Item.Toggle != TEXT("curva") && Item.Toggle != TEXT("converter")) || Item.Tool != EQuadraTool::Road))
					{
						R.Error(FDataReader::Join(ItemPath, TEXT("alterna")), TEXT("só existem \"curva\" e \"converter\", na ferramenta estrada"));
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

	void ReadAudio(FDataReader& R, const TSharedPtr<FJsonObject>& Root, FQuadraAudioConfig& C)
	{
		R.OnlyFields(Root, TEXT(""), { TEXT("camadas"), TEXT("perto_m"), TEXT("longe_m"), TEXT("raio_zonas_m"), TEXT("predios_cidade_cheia"), TEXT("predios_industria_cheia"),
			TEXT("troca_camada_s"), TEXT("trovao"), TEXT("trovao_atraso_s") });
		TSharedPtr<FJsonObject> Layers;
		if (R.Object(Root, TEXT(""), TEXT("camadas"), Layers))
		{
			R.OnlyFields(Layers, TEXT("camadas"), { TEXT("cidade"), TEXT("industria"), TEXT("natureza"), TEXT("noite"), TEXT("chuva"), TEXT("vento") });
			for (int32 i = 0; i < QuadraAmbienceCount; ++i)
			{
				const TCHAR* Id = FQuadraAudioConfig::LayerId(static_cast<EQuadraAmbience>(i));
				TSharedPtr<FJsonObject> Layer;
				const FString P = FDataReader::Join(TEXT("camadas"), Id);
				if (R.Object(Layers, TEXT("camadas"), Id, Layer))
				{
					R.OnlyFields(Layer, P, { TEXT("som"), TEXT("ganho") });
					R.String(Layer, P, TEXT("som"), C.LayerSound[i]);
					double Gain = 1.0;
					R.Number(Layer, P, TEXT("ganho"), 0.0, 4.0, Gain);
					C.LayerGain[i] = static_cast<float>(Gain);
				}
			}
		}
		R.Number(Root, TEXT(""), TEXT("perto_m"), 1.0, 100000.0, C.NearM);
		R.Number(Root, TEXT(""), TEXT("longe_m"), 1.0, 100000.0, C.FarM);
		if (C.FarM <= C.NearM)
		{
			R.Error(TEXT("longe_m"), TEXT("precisa ser maior que perto_m"));
		}
		R.Number(Root, TEXT(""), TEXT("raio_zonas_m"), 10.0, 10000.0, C.ZoneRadiusM);
		R.Number(Root, TEXT(""), TEXT("predios_cidade_cheia"), 1.0, 10000.0, C.FullCityBuildings);
		R.Number(Root, TEXT(""), TEXT("predios_industria_cheia"), 1.0, 10000.0, C.FullIndustryBuildings);
		R.Number(Root, TEXT(""), TEXT("troca_camada_s"), 0.01, 60.0, C.LayerFadeS);
		R.String(Root, TEXT(""), TEXT("trovao"), C.ThunderSound);
		TArray<TSharedPtr<FJsonValue>> Delay;
		if (R.Array(Root, TEXT(""), TEXT("trovao_atraso_s"), 2, 2, Delay))
		{
			Delay[0]->TryGetNumber(C.ThunderMinDelayS);
			Delay[1]->TryGetNumber(C.ThunderMaxDelayS);
			if (C.ThunderMinDelayS < 0.0 || C.ThunderMaxDelayS < C.ThunderMinDelayS)
			{
				R.Error(TEXT("trovao_atraso_s"), TEXT("esperado [mínimo, máximo] com 0 <= mínimo <= máximo"));
			}
		}
	}

	/** O musica.json também é lido pelo gerar_musica.py: aqui confere a receita e guarda as playlists. */
	void ReadMusic(FDataReader& R, const TSharedPtr<FJsonObject>& Root, FQuadraAudioConfig& C)
	{
		R.OnlyFields(Root, TEXT(""), { TEXT("taxa"), TEXT("faixas"), TEXT("playlists"), TEXT("troca_s"), TEXT("repeticoes"), TEXT("pausa_entre_faixas_s") });
		int32 Rate = 0;
		R.Integer32(Root, TEXT(""), TEXT("taxa"), 8000, 96000, Rate);
		static const TSet<FString> Keys = { TEXT("C"), TEXT("C#"), TEXT("D"), TEXT("D#"), TEXT("E"), TEXT("F"), TEXT("F#"), TEXT("G"), TEXT("G#"), TEXT("A"), TEXT("A#"), TEXT("B") };
		static const TSet<FString> Modes = { TEXT("maior"), TEXT("menor"), TEXT("dorico"), TEXT("lidio"), TEXT("mixolidio") };
		static const TSet<FString> Instruments = { TEXT("pad"), TEXT("baixo"), TEXT("piano"), TEXT("dedilhado") };
		TArray<TSharedPtr<FJsonValue>> Items;
		if (R.Array(Root, TEXT(""), TEXT("faixas"), 1, 64, Items))
		{
			for (int32 i = 0; i < Items.Num(); ++i)
			{
				const FString P = FDataReader::Index(TEXT("faixas"), i);
				const TSharedPtr<FJsonObject> Item = Items[i].IsValid() ? Items[i]->AsObject() : nullptr;
				if (!Item.IsValid())
				{
					R.Error(P, TEXT("esperado objeto"));
					continue;
				}
				R.OnlyFields(Item, P, { TEXT("id"), TEXT("semente"), TEXT("tom"), TEXT("modo"), TEXT("bpm"), TEXT("instrumentos"), TEXT("bateria"), TEXT("brilho"), TEXT("setimas"), TEXT("reverb") });
				FString Id, Key, Mode;
				R.String(Item, P, TEXT("id"), Id);
				int32 Seed = 0;
				R.Integer32(Item, P, TEXT("semente"), 0, MAX_int32, Seed);
				if (R.String(Item, P, TEXT("tom"), Key) && !Keys.Contains(Key))
				{
					R.Error(FDataReader::Join(P, TEXT("tom")), FString::Printf(TEXT("tom \"%s\" não existe"), *Key));
				}
				if (R.String(Item, P, TEXT("modo"), Mode) && !Modes.Contains(Mode))
				{
					R.Error(FDataReader::Join(P, TEXT("modo")), FString::Printf(TEXT("modo \"%s\" não existe (maior, menor, dorico, lidio, mixolidio)"), *Mode));
				}
				double Bpm = 0.0;
				R.Number(Item, P, TEXT("bpm"), 30.0, 240.0, Bpm);
				TArray<FString> Used;
				if (R.StringList(Item, P, TEXT("instrumentos"), 1, Used))
				{
					for (const FString& Name : Used)
					{
						if (!Instruments.Contains(Name))
						{
							R.Error(FDataReader::Join(P, TEXT("instrumentos")), FString::Printf(TEXT("instrumento \"%s\" não existe (pad, baixo, piano, dedilhado)"), *Name));
						}
					}
				}
				for (const TCHAR* Optional : { TEXT("brilho"), TEXT("reverb") })
				{
					if (Item->HasField(Optional))
					{
						double Value = 0.0;
						R.Number(Item, P, Optional, 0.0, 1.0, Value);
					}
				}
				for (const TCHAR* Optional : { TEXT("bateria"), TEXT("setimas") })
				{
					if (Item->HasField(Optional))
					{
						bool bValue = false;
						R.Bool(Item, P, Optional, bValue);
					}
				}
				if (C.Tracks.Contains(Id))
				{
					R.Error(FDataReader::Join(P, TEXT("id")), FString::Printf(TEXT("\"%s\" repetida"), *Id));
				}
				C.Tracks.Add(Id);
			}
		}
		TSharedPtr<FJsonObject> Playlists;
		if (R.Object(Root, TEXT(""), TEXT("playlists"), Playlists))
		{
			R.OnlyFields(Playlists, TEXT("playlists"), { TEXT("dia"), TEXT("noite"), TEXT("chuva"), TEXT("neve"), TEXT("tempestade") });
			for (const TCHAR* Moment : { TEXT("dia"), TEXT("noite"), TEXT("chuva"), TEXT("neve"), TEXT("tempestade") })
			{
				TArray<FString> List;
				if (R.StringList(Playlists, TEXT("playlists"), Moment, 1, List))
				{
					for (const FString& Track : List)
					{
						if (!C.Tracks.Contains(Track))
						{
							R.Error(FDataReader::Join(TEXT("playlists"), Moment), FString::Printf(TEXT("faixa \"%s\" não está em faixas"), *Track));
						}
					}
					C.Playlists.Add(Moment, List);
				}
			}
		}
		R.Number(Root, TEXT(""), TEXT("troca_s"), 0.0, 60.0, C.CrossfadeS);
		R.Integer32(Root, TEXT(""), TEXT("repeticoes"), 1, 100, C.Repeats);
		R.Number(Root, TEXT(""), TEXT("pausa_entre_faixas_s"), 0.0, 600.0, C.PauseS);
	}

	/** Texto que pode ser vazio (vaga vazia = o gerado por código); o leitor comum recusa vazio. */
	void SlotText(FDataReader& R, const TSharedPtr<FJsonObject>& Object, const FString& Path, const TCHAR* Field, FString& Out)
	{
		const TSharedPtr<FJsonValue> Value = Object->TryGetField(Field);
		if (!Value.IsValid() || Value->Type != EJson::String)
		{
			R.Error(FDataReader::Join(Path, Field), TEXT("esperado texto (vazio = gerado por código)"));
			return;
		}
		Out = Value->AsString();
	}

	void ReadSlot(FDataReader& R, const TSharedPtr<FJsonObject>& Object, const FString& Path, FQuadraAssetSlot& Slot, bool bSound)
	{
		if (bSound)
		{
			R.OnlyFields(Object, Path, { TEXT("som") });
			SlotText(R, Object, Path, TEXT("som"), Slot.Sound);
		}
		else
		{
			R.OnlyFields(Object, Path, { TEXT("malha"), TEXT("materiais"), TEXT("lods_tela"), TEXT("variacoes") });
			SlotText(R, Object, Path, TEXT("malha"), Slot.Mesh);
			if (Object->HasField(TEXT("materiais")))
			{
				R.StringList(Object, Path, TEXT("materiais"), 0, Slot.Materials);
			}
			if (Object->HasField(TEXT("lods_tela")))
			{
				TArray<TSharedPtr<FJsonValue>> Sizes;
				if (R.Array(Object, Path, TEXT("lods_tela"), 0, 7, Sizes))
				{
					for (int32 i = 0; i < Sizes.Num(); ++i)
					{
						double Size = 0.0;
						if (!Sizes[i].IsValid() || !Sizes[i]->TryGetNumber(Size) || Size <= 0.0 || Size > 1.0)
						{
							R.Error(FDataReader::Index(FDataReader::Join(Path, TEXT("lods_tela")), i), TEXT("esperado número de 0 a 1"));
						}
						Slot.LodScreenSizes.Add(static_cast<float>(Size));
					}
				}
			}
			if (Object->HasField(TEXT("variacoes")))
			{
				R.Integer32(Object, Path, TEXT("variacoes"), 0, 16, Slot.Variants);
			}
		}
		// Só asset de dentro do projeto ou da engine: caminho de disco solto não carrega.
		for (const FString* Asset : { &Slot.Mesh, &Slot.Sound })
		{
			if (!Asset->IsEmpty() && !Asset->StartsWith(TEXT("/Game/")) && !Asset->StartsWith(TEXT("/Engine/")))
			{
				R.Error(Path, FString::Printf(TEXT("\"%s\": o caminho começa com /Game/ ou /Engine/"), **Asset));
			}
		}
		for (const FString& Material : Slot.Materials)
		{
			if (!Material.StartsWith(TEXT("/Game/")) && !Material.StartsWith(TEXT("/Engine/")))
			{
				R.Error(FDataReader::Join(Path, TEXT("materiais")), FString::Printf(TEXT("\"%s\": o caminho começa com /Game/ ou /Engine/"), *Material));
			}
		}
	}

	void ReadSlotMap(FDataReader& R, const TSharedPtr<FJsonObject>& Root, const TCHAR* Field, TMap<FString, FQuadraAssetSlot>& Out, bool bSound)
	{
		TSharedPtr<FJsonObject> Group;
		if (R.Object(Root, TEXT(""), Field, Group))
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Group->Values)
			{
				TSharedPtr<FJsonObject> Item;
				if (R.Object(Group, Field, *Pair.Key, Item))
				{
					ReadSlot(R, Item, FDataReader::Join(Field, *Pair.Key), Out.Add(Pair.Key), bSound);
				}
			}
		}
	}

	void ReadAssets(FDataReader& R, const TSharedPtr<FJsonObject>& Root, FQuadraAssetsConfig& C)
	{
		R.OnlyFields(Root, TEXT(""), { TEXT("veiculos"), TEXT("pedestre"), TEXT("arvores"), TEXT("predios"), TEXT("musica") });
		ReadSlotMap(R, Root, TEXT("veiculos"), C.Vehicles, false);
		TSharedPtr<FJsonObject> Pedestrian;
		if (R.Object(Root, TEXT(""), TEXT("pedestre"), Pedestrian))
		{
			ReadSlot(R, Pedestrian, TEXT("pedestre"), C.Pedestrian, false);
		}
		ReadSlotMap(R, Root, TEXT("arvores"), C.Trees, false);
		ReadSlotMap(R, Root, TEXT("predios"), C.Buildings, false);
		ReadSlotMap(R, Root, TEXT("musica"), C.Music, true);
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

const TCHAR* FQuadraAudioConfig::LayerId(EQuadraAmbience Layer)
{
	static const TCHAR* Ids[QuadraAmbienceCount] = { TEXT("cidade"), TEXT("industria"), TEXT("natureza"), TEXT("noite"), TEXT("chuva"), TEXT("vento") };
	return Ids[static_cast<int32>(Layer)];
}

UStaticMesh* QuadraAssets::LoadMesh(const FQuadraAssetSlot* Slot)
{
	if (!Slot || !Slot->HasMesh())
	{
		return nullptr;
	}
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Slot->Mesh, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh)
	{
		UE_LOG(LogTemp, Warning, TEXT("assets.json: a malha %s não carregou; fica a gerada por código."), *Slot->Mesh);
		return nullptr;
	}
	if (Slot->LodScreenSizes.Num() > 0)
	{
		if (FStaticMeshRenderData* RenderData = Mesh->GetRenderData())
		{
			for (int32 i = 0; i < Slot->LodScreenSizes.Num() && i + 1 < RenderData->LODResources.Num(); ++i)
			{
				RenderData->ScreenSize[i + 1].Default = Slot->LodScreenSizes[i];
			}
		}
	}
	return Mesh;
}

void QuadraAssets::ApplyMaterials(const FQuadraAssetSlot* Slot, UMeshComponent* Component)
{
	if (!Slot || !Component)
	{
		return;
	}
	for (int32 i = 0; i < Slot->Materials.Num(); ++i)
	{
		if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *Slot->Materials[i]))
		{
			Component->SetMaterial(i, Material);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("assets.json: o material %s não carregou."), *Slot->Materials[i]);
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
	ReadFile(Directory, TEXT("audio.json"), Loaded.Audio, OutErrors, &ReadAudio);
	ReadFile(Directory, TEXT("musica.json"), Loaded.Audio, OutErrors, &ReadMusic);
	ReadFile(Directory, TEXT("assets.json"), Loaded.Assets, OutErrors, &ReadAssets);
	// As vagas apontam para os tipos do visual.json e do musica.json: cada tipo tem a dele, e nenhuma vaga sobra.
	{
		auto Expect = [&OutErrors](const TCHAR* Group, const TMap<FString, FQuadraAssetSlot>& Slots, const TArray<FString>& Ids)
		{
			for (const FString& Id : Ids)
			{
				if (!Slots.Contains(Id))
				{
					OutErrors.Add(FString::Printf(TEXT("assets.json: %s: falta a vaga \"%s\""), Group, *Id));
				}
			}
			for (const TPair<FString, FQuadraAssetSlot>& Pair : Slots)
			{
				if (!Ids.Contains(Pair.Key))
				{
					OutErrors.Add(FString::Printf(TEXT("assets.json: %s.%s: esse tipo não existe"), Group, *Pair.Key));
				}
			}
		};
		TArray<FString> VehicleIds, TreeIds;
		for (const FQuadraVehicleKind& Kind : Loaded.Visual.VehicleKinds)
		{
			VehicleIds.Add(Kind.Id);
		}
		for (const FQuadraTreeKind& Kind : Loaded.Visual.TreeKinds)
		{
			TreeIds.Add(Kind.Species.Id);
		}
		Expect(TEXT("veiculos"), Loaded.Assets.Vehicles, VehicleIds);
		Expect(TEXT("arvores"), Loaded.Assets.Trees, TreeIds);
		Expect(TEXT("musica"), Loaded.Assets.Music, Loaded.Audio.Tracks);
	}
	if (OutErrors.Num() > ErrorsBefore)
	{
		return false;
	}
	Out = MoveTemp(Loaded);
	return true;
}

#undef LOCTEXT_NAMESPACE
