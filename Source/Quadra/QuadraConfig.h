#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

class FDataReader;
class FJsonObject;

/** Ações de entrada; as teclas de cada uma vêm do Data/controles.json. */
enum class EQuadraAction : uint8
{
	MoveForward,
	MoveBack,
	MoveLeft,
	MoveRight,
	RotateLeft,
	RotateRight,
	ZoomIn,
	ZoomOut,
	MouseRotate,
	Confirm,
	Cancel,
	ToolSelect,
	ToolRoad,
	ToolZone,
	ToolDemolish,
	ToolService,
	/** Próximo tipo da ferramenta: tipo de estrada, tipo de zona, prédio público. */
	NextType,
	ToggleCurve,
	TogglePause,
	SpeedUp,
	SpeedDown,
	ToggleOverlay,
	ToggleBudget,
	ToggleGraphics,
	/** Próximo mapa no chão (valor, poluição, cobertura, trânsito...). */
	NextMap,
	/** Inclinação da câmera pelo teclado (o mouse inclina arrastando com o botão do meio). */
	TiltUp,
	TiltDown,
	/** Esc: cancela o que a ferramenta tem pela metade; sem nada, abre a pausa; no menu, volta. */
	Menu,
	Count
};

/** Ferramentas do jogador. A ordem é a da barra do HUD. */
enum class EQuadraTool : uint8
{
	Select,
	Road,
	Zone,
	Demolish,
	/** Usinas, estação de água e prédios de serviço. */
	Service,
	/** Comprar terreno (M8). */
	Land,
	Count
};

/** Os mapas que pintam o chão (ou as ruas, no trânsito). A ordem é a do ciclo da tecla M. */
enum class EQuadraMap : uint8
{
	None,
	LandValue,
	Pollution,
	Police,
	Fire,
	Health,
	Garbage,
	Power,
	Water,
	/** Felicidade de quem mora e aprovação por bairro (M9). */
	Happiness,
	Approval,
	/** Terrenos seus, compráveis e os outros (M8). */
	Plots,
	/** Aptidão do solo (M7), na ordem do EResource. */
	Fertility,
	Wood,
	Ore,
	Oil,
	Groundwater,
	Traffic,
	Count
};
constexpr int32 QuadraMapCount = static_cast<int32>(EQuadraMap::Count);
/** Id no console (quadra.Overlay valor) e nome na tela. */
const TCHAR* QuadraMapId(EQuadraMap Map);
FText QuadraMapName(EQuadraMap Map);

/** Três cores para pintar de 0 a 1 (baixo, meio, alto). */
struct FQuadraRamp
{
	FLinearColor Low = FLinearColor::Red;
	FLinearColor Mid = FLinearColor::Yellow;
	FLinearColor High = FLinearColor::Green;

	FLinearColor Eval(double T) const
	{
		const float A = static_cast<float>(FMath::Clamp(T, 0.0, 1.0));
		return A < 0.5f ? FMath::Lerp(Low, Mid, A * 2.f) : FMath::Lerp(Mid, High, (A - 0.5f) * 2.f);
	}
};

/** Conversão de metros (simulação e JSON) para unidades da Unreal (cm). */
constexpr double QuadraUnitsPerMeter = 100.0;
/** As malhas básicas da engine (/Engine/BasicShapes) têm 100 uu de lado. */
constexpr double QuadraBasicShapeSizeUU = 100.0;

constexpr int32 QuadraActionCount = static_cast<int32>(EQuadraAction::Count);
constexpr int32 QuadraToolCount = static_cast<int32>(EQuadraTool::Count);

/** Nome da ação no controles.json. */
const TCHAR* QuadraActionId(EQuadraAction Action);
/** Nome da ação para o jogador (aba Teclas). */
FText QuadraActionName(EQuadraAction Action);
/** Nome da ferramenta nos JSON ("estrada", "zona"...). */
const TCHAR* QuadraToolId(EQuadraTool Tool);
/** Ferramenta pelo id ("estrada"); INDEX_NONE se não existe. */
int32 QuadraFindTool(const FString& Id);

/** Data/camera.json */
struct FQuadraCameraConfig
{
	double PanSpeedPerDistance = 1.0;
	int32 EdgePixels = 10;
	bool bEdgeScroll = true;
	double RotateDegPerSecond = 90.0;
	double RotateDegPerPixel = 0.3;
	double MinDistanceM = 30.0;
	double MaxDistanceM = 3500.0;
	double StartDistanceM = 450.0;
	double ZoomStep = 0.15;
	double ZoomSmoothing = 12.0;
	/** Inclinação acima do horizonte: um eixo próprio, o zoom não mexe nela. */
	double PitchMinDeg = 12.0;
	double PitchMaxDeg = 88.0;
	double StartPitchDeg = 50.0;
	double PitchDegPerSecond = 45.0;
	double PitchDegPerPixel = 0.25;
	/** A câmera nunca fica mais perto do chão que isto (metros). */
	double GroundClearanceM = 4.0;
	double FovDeg = 60.0;
	double StartYawDeg = 45.0;
};

/** Data/controles.json */
struct FQuadraInputConfig
{
	TArray<FKey> Keys[QuadraActionCount];
};

/** Data/visual.json */
struct FQuadraVisualConfig
{
	FLinearColor Ground;
	FLinearColor GridLine;
	FLinearColor GridLineMajor;
	FLinearColor OutsideMap;
	int32 CellsPerMajorLine = 8;
	double GridLinePixels = 1.2;

	double SunLux = 8.0;
	double SunPitchDeg = -52.0;
	double SunYawDeg = 35.0;
	double SkyIntensity = 1.0;

	/** Cor de cada tipo de estrada, pelo id do estradas.json. */
	TMap<FString, FLinearColor> RoadColors;
	FLinearColor RoadLine;
	double RoadLineWidthM = 0.25;
	FLinearColor PreviewOk;
	FLinearColor PreviewBad;
	FLinearColor DemolishHighlight;
	double RoadHeightM = 0.05;
	double RoadChunkM = 256.0;
	/** Pontes e aterros (M7). */
	FLinearColor BridgeColor;
	FLinearColor EmbankmentColor;
	double BridgeThicknessM = 1.2;
	double PillarEveryM = 24.0;
	double PillarWidthM = 2.0;

	/** Terreno (M7): cor por vértice tirada da inclinação, da umidade e da água. */
	FLinearColor TerrainGrass;
	FLinearColor TerrainLush;
	FLinearColor TerrainDry;
	FLinearColor TerrainDirt;
	FLinearColor TerrainRock;
	FLinearColor TerrainSand;
	FLinearColor TerrainEdge;
	double DirtSlopeDeg = 16.0;
	double RockSlopeDeg = 28.0;
	double SandAboveWaterM = 1.5;
	double TerrainVariation = 0.06;
	int32 TerrainChunkCells = 64;
	double GridStrength = 0.6;
	/** A parede da borda do mapa desce até este tanto abaixo do ponto mais baixo. */
	double EdgeDepthM = 20.0;
	FLinearColor WaterShallow;
	FLinearColor WaterDeep;
	double WaterDeepM = 6.0;

	/** Por id do zonas.json: cor da célula pintada e cor do prédio. */
	TMap<FString, FLinearColor> ZoneCellColors;
	TMap<FString, FLinearColor> ZoneBuildingColors;
	FLinearColor UnzonedCell;
	double ZoneTileHeightM = 0.04;
	double BuildingGapM = 0.8;
	double BuildingTint = 0.12;

	/** Por id do utilidades.json e do servicos.json: cor do prédio público. */
	TMap<FString, FLinearColor> ServiceColors;
	FLinearColor NoPower;
	FLinearColor NoWater;
	FLinearColor Abandoned;
	/** Quanto o prédio sem energia ou sem água puxa para a cor de alerta (0 a 1). */
	double AlertMix = 0.6;
	FLinearColor ServiceRadius;

	/** Cores sorteadas para os carros (cada vaga do tráfego fica com uma). */
	TArray<FLinearColor> VehicleColors;
	double VehicleWidthM = 1.9;
	double VehicleHeightM = 1.5;

	/** Mapas no chão (tecla M). */
	double MapStrength = 0.8;
	FQuadraRamp ValueRamp;
	FQuadraRamp PollutionRamp;
	/** Poluição que já pinta com a cor mais forte. */
	double PollutionScale = 8.0;
	FLinearColor CoverageColor;
	/** Uma cor por recurso, na ordem do EResource: a força da cor é quanto o solo tem. */
	FLinearColor ResourceColors[5];
	/** Mapa dos terrenos: seu, dá para comprar agora, os outros. */
	FLinearColor PlotOwned;
	FLinearColor PlotBuyable;
	FLinearColor PlotOther;
	FQuadraRamp UtilityRamp;
	FQuadraRamp TrafficRamp;

	FLinearColor CursorColors[QuadraToolCount];
	double CursorHeightM = 0.4;

	/** HUD e menus ("prancheta"): papel claro, tinta escura, azul só para ação. */
	FLinearColor HudPaper;
	FLinearColor HudButton;
	FLinearColor HudPaperDark;
	FLinearColor HudBorder;
	FLinearColor HudText;
	FLinearColor HudDim;
	FLinearColor HudLabel;
	FLinearColor HudAction;
	FLinearColor HudActionFill;
	FLinearColor HudError;
	FLinearColor HudSuccess;
	FLinearColor HudVeil;
	int32 HudTitleSize = 22;
	int32 HudFontSize = 15;
	int32 HudSmallSize = 13;
	int32 HudLabelSize = 11;
};

enum class EQuadraWindowMode : uint8
{
	Borderless,
	Fullscreen,
	Windowed,
	Count
};

/** Suavização e reconstrução da imagem: TSR vem na Unreal; DLSS só com os plugins da NVIDIA. */
enum class EQuadraAntiAliasing : uint8
{
	Off,
	TSR,
	DLSS,
	Count
};

/** Geração de quadros do DLSS: 2x nas RTX 40, até 6x e dinâmica nas RTX 50. */
enum class EQuadraFrameGen : uint8
{
	Off,
	Dynamic,
	X2,
	X3,
	X4,
	X5,
	X6,
	Count
};

enum class EQuadraReflex : uint8
{
	Off,
	On,
	Boost,
	Count
};

/** Ids usados no graficos.json e no arquivo salvo. */
const TCHAR* QuadraWindowModeId(EQuadraWindowMode Mode);
const TCHAR* QuadraAntiAliasingId(EQuadraAntiAliasing Mode);
const TCHAR* QuadraFrameGenId(EQuadraFrameGen Mode);
const TCHAR* QuadraReflexId(EQuadraReflex Mode);

/** Uma escala de resolução (percentual da tela renderizado antes do TSR ou do DLSS reconstruir). */
struct FQuadraScaleOption
{
	FString Id;
	FString Name;
	double Percent = 100.0;
};

/** O que o jogador escolheu no painel de gráficos. Qualidades vão de 0 (baixa) a 4 (cinemática). */
struct FQuadraGraphicsSettings
{
	EQuadraWindowMode Window = EQuadraWindowMode::Borderless;
	/** Tela cheia e janela; (0, 0) = a do monitor (janela: 75% dela). Sem borda usa sempre a do monitor. */
	FIntPoint ScreenResolution = FIntPoint::ZeroValue;
	int32 Quality = 3;
	int32 Shadows = 3;
	int32 PostProcess = 3;
	int32 Textures = 3;
	int32 Effects = 3;
	/** Borrão da câmera andando rápido; em city builder costuma atrapalhar ler a cidade. */
	bool bMotionBlur = false;
	EQuadraAntiAliasing AntiAliasing = EQuadraAntiAliasing::TSR;
	/** Índice em FQuadraGraphicsConfig::Scales. */
	int32 Scale = 0;
	EQuadraFrameGen FrameGen = EQuadraFrameGen::Off;
	EQuadraReflex Reflex = EQuadraReflex::On;
	bool bVSync = false;
	/** 0 = sem limite. */
	int32 FrameLimit = 0;
};

/** Data/graficos.json: as escolhas possíveis e o padrão de quem abre o jogo pela primeira vez. */
struct FQuadraGraphicsConfig
{
	TArray<int32> FrameLimits;
	TArray<FQuadraScaleOption> Scales;
	FQuadraGraphicsSettings Defaults;

	/**
	 * Lê um objeto de escolhas (o "padrao" do graficos.json ou o arquivo salvo).
	 * Campo que falta fica como em Out.
	 */
	void ReadSettings(FDataReader& R, const TSharedPtr<FJsonObject>& Object, const FString& Path, FQuadraGraphicsSettings& Out, bool bRequireAll) const;
	TSharedRef<FJsonObject> WriteSettings(const FQuadraGraphicsSettings& Settings) const;
};

/** Os JSON da apresentação (câmera, teclas, cores, gráficos). A simulação não lê nenhum deles. */
/** Um item de submenu: escolhe uma ferramenta e um tipo dela, ou liga e desliga uma opção dela (curva). */
struct FQuadraMenuItem
{
	FString Id;
	/** Vazio: o nome vem do tipo nos JSON da simulação (nome da estrada, da zona, do prédio). */
	FString Name;
	FString Icon;
	EQuadraTool Tool = EQuadraTool::Select;
	/** Id do tipo no JSON da ferramenta; "apagar" na zona. */
	FString Type;
	/** "curva": em vez de tipo, liga e desliga a curva da estrada. */
	FString Toggle;
};

/** Data/menus.json: a barra de categorias de construção embaixo da tela. */
struct FQuadraMenuCategory
{
	FString Id;
	FString Name;
	FString Icon;
	TArray<FQuadraMenuItem> Items;
};

struct FQuadraMenuConfig
{
	TArray<FQuadraMenuCategory> Categories;
};

struct FQuadraPresentationConfig
{
	FQuadraCameraConfig Camera;
	FQuadraInputConfig Input;
	FQuadraVisualConfig Visual;
	FQuadraGraphicsConfig Graphics;
	FQuadraMenuConfig Menus;

	/** Com qualquer erro devolve false e Out fica como estava. */
	static bool LoadFromDirectory(const FString& Directory, FQuadraPresentationConfig& Out, TArray<FString>& OutErrors);
};
