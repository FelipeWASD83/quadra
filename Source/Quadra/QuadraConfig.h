#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "TreeShape.h"
#include "QuadraAgentMeshes.h"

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
	/**
	 * Os botões da barra de construção, na ordem da tela: 1 é Selecionar, 2 é
	 * Demolir e os seguintes são as categorias do menus.json. Mudou a ordem lá,
	 * as teclas acompanham.
	 */
	Bar1,
	Bar2,
	Bar3,
	Bar4,
	Bar5,
	Bar6,
	Bar7,
	Bar8,
	Bar9,
	Bar10,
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
	/** Foto em path tracing (M11, Ultra): pausa, junta a luz e grava em Saved/Fotos. */
	PhotoUltra,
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
	/** M13: inverter o sentido da mão única, controle de cruzamento, faixa de pedestres e bairro inteiro. */
	Oneway,
	Control,
	Crossing,
	District,
	/** M16: pôr e tirar ponto de ônibus; desenhar linha (e o painel das linhas). */
	BusStop,
	BusLine,
	/** M18: pôr e tirar cabine de pedágio; desenhar condomínio (e o painel dos condomínios). */
	Toll,
	Condo,
	/** Ciclo 16: desenhar distrito (imposto e políticas locais). */
	Ward,
	Count
};

/** Os mapas que pintam o chão (ou as ruas, no trânsito). A ordem é a do ciclo da tecla M. */
enum class EQuadraMap : uint8
{
	None,
	LandValue,
	Pollution,
	/** Ruído do trânsito, da indústria e do comércio (M14). */
	Noise,
	Police,
	Fire,
	Health,
	Garbage,
	Power,
	Water,
	/** Felicidade de quem mora e aprovação por bairro (M9). */
	Happiness,
	Approval,
	/** Classe que mais mora em cada pedaço e o nível dos prédios (M14). */
	CitizenClass,
	BuildingLevel,
	/** Terrenos seus, compráveis e os outros (M8). */
	Plots,
	/** Aptidão do solo (M7), na ordem do EResource. */
	Fertility,
	Wood,
	Ore,
	Oil,
	Groundwater,
	Traffic,
	/** Esgoto (rede, como a água) e a cobertura de lazer, correio e biblioteca (M15). */
	Sewage,
	Leisure,
	Post,
	Library,
	/** Onde se anda até um ponto de ônibus com linha (M16). */
	Transit,
	/** M17: educação média de quem mora, cobertura de cada etapa de escola e vagas de emprego abertas. */
	Education,
	SchoolPrimary,
	SchoolSecondary,
	SchoolHigher,
	SchoolPost,
	OpenJobs,
	/** Ciclo 6: crime por célula (gente sem polícia). */
	Crime,
	/** Ciclo 8: parte dos moradores doente (poluição e ruído sem saúde). */
	Disease,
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
constexpr int32 QuadraBarSlotCount = 10;
/** Botões fixos no começo da barra, antes das categorias: Selecionar e Demolir. */
constexpr int32 QuadraBarFixedSlots = 2;
/** Posição na barra (0 a 7) da ação; INDEX_NONE se não é tecla da barra. */
int32 QuadraBarSlot(EQuadraAction Action);
EQuadraAction QuadraBarAction(int32 Slot);
/** Ids das ações que saíram (ferramenta_estrada e afins): configurações salvas com eles carregam sem erro. */
bool QuadraIsRetiredActionId(const FString& Id);
constexpr int32 QuadraToolCount = static_cast<int32>(EQuadraTool::Count);

/** Nome da ação no controles.json. */
const TCHAR* QuadraActionId(EQuadraAction Action);
/** Nome da ação para o jogador (aba Teclas). */
FText QuadraActionName(EQuadraAction Action);
/** Controller button of the action; invalid when it has none. They stay when the player changes the keyboard. */
FKey QuadraPadKey(EQuadraAction Action);
/** What is written on that button ("A", "RB"...). */
FText QuadraPadName(const FKey& Key);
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
/** Uma espécie de árvore do visual.json (M11): como cresce, as cores e onde nasce. */
struct FQuadraTreeKind
{
	FTreeSpecies Species;
	TArray<FLinearColor> LeafColors;
	double Weight = 1.0;
	/** Faixa da altura do terreno (0 = o ponto mais baixo do mapa, 1 = o mais alto) onde ela aparece. */
	double TerrainMin = 0.0;
	double TerrainMax = 1.0;
};

/** Um tipo de veículo do visual.json (M11): forma, tamanho, quantas aparências e as cores. */
struct FQuadraVehicleKind
{
	FString Id;
	QuadraAgentMeshes::FVehicleSpec Spec;
	double Weight = 1.0;
	int32 Variants = 1;
	/** Cor 1 (lataria); vazia usa veiculos.cores. */
	TArray<FLinearColor> Colors;
	/** Cor 2 (carga, faixa do ônibus, jaqueta do motoqueiro). */
	TArray<FLinearColor> Colors2;
	/** Veículo de serviço público (M13): só aparece nas viagens de serviço, nunca no sorteio dos outros. */
	bool bService = false;
};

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
	/** Dia e noite (M11): horas do nascer e do pôr do sol, a lua, nuvens e névoa. */
	double SunriseHour = 6.0;
	double SunsetHour = 18.0;
	double MoonLux = 0.5;
	FLinearColor MoonColor = FLinearColor(0.6f, 0.7f, 1.0f);
	bool bClouds = true;
	/** Quanto a exposição desce à noite, em stops (negativo escurece). */
	double NightExposureBias = -3.0;
	/** Darkest scene (EV100) the automatic exposure still compensates for by day: a street of lawns does not turn white. */
	double DayMinEv = 1.5;
	double FogDensity = 0.002;
	/** Postes de luz ao longo das estradas. */
	double LampEveryM = 36.0;
	double LampHeightM = 7.0;
	/** Real lights on the lamps nearest to the view (13.0); the others keep the painted pool on the asphalt. */
	int32 LampLights = 200;
	double LampReachM = 24.0;
	double LampCandela = 140.0;
	FLinearColor LampLightColor = FLinearColor(1.f, 0.78f, 0.5f);
	FLinearColor LampColor = FLinearColor(0.1f, 0.1f, 0.11f);

	/** Cor de cada tipo de estrada, pelo id do estradas.json. */
	TMap<FString, FLinearColor> RoadColors;
	FLinearColor RoadLine;
	double RoadLineWidthM = 0.25;
	/** M13: canteiro central, faixa de pedestres e borda (meio-fio) da ilha da rotatória. */
	FLinearColor MedianColor = FLinearColor(0.16f, 0.25f, 0.09f);
	FLinearColor CrossingColor = FLinearColor(0.85f, 0.83f, 0.78f);
	FLinearColor CurbColor = FLinearColor(0.6f, 0.6f, 0.58f);
	/** Sidewalk (13.0): how much of it lies over the road and over the lot, and how high it stands. */
	FLinearColor SidewalkColor = FLinearColor(0.42f, 0.40f, 0.37f);
	double SidewalkInnerM = 0.8;
	double SidewalkOuterM = 1.2;
	double SidewalkLiftM = 0.14;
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
	/** Ciclo 7: prédio pegando fogo. */
	FLinearColor Burning = FLinearColor(0.35f, 0.08f, 0.03f);
	/** Quanto o prédio sem energia ou sem água puxa para a cor de alerta (0 a 1). */
	double AlertMix = 0.6;
	FLinearColor ServiceRadius;

	/** Formas dos prédios (M11): estilo da gramática por tipo do predios.json e a paleta de cada papel. */
	TMap<FString, FString> BuildingStyles;
	FString PublicStyle = TEXT("publico");
	/** Estilo de cada prédio público pelo id (M15: usinas, esgoto, hospital, aterro, parque, praça); os outros usam o PublicStyle. */
	TMap<FString, FString> PublicStyles;
	/** Por id do zonas.json: os tons de parede sorteados para os prédios da zona. */
	TMap<FString, TArray<FLinearColor>> WallPalettes;
	TArray<FLinearColor> RoofPalette;
	TArray<FLinearColor> AccentPalette;
	TArray<FLinearColor> CropPalette;
	FLinearColor TrimColor;
	FLinearColor DarkColor;
	FLinearColor GlassColor;
	FLinearColor PavementColor;
	FLinearColor WoodColor;
	FLinearColor MetalColor;

	/** Árvores (M11): espécies, quantas variações de cada, e onde plantar. */
	TArray<FQuadraTreeKind> TreeKinds;
	int32 TreeVariants = 3;
	double TreeChunkM = 1024.0;
	double TreeSpacingM = 9.0;
	/** A floresta começa onde a madeira do terreno passa deste valor (0 a 1). */
	double ForestThreshold = 0.25;
	/** Chance de árvore solta no campo, fora da floresta. */
	double MeadowChance = 0.015;
	/** City trees (13.0): one every this many meters on each sidewalk (0 = none), and the chance on each empty lot cell. */
	double StreetTreeEveryM = 18.0;
	double GardenTreeChance = 0.14;
	double TreeRoadClearanceM = 3.0;
	double TreeMaxSlopeDeg = 35.0;
	float TreeLod1Screen = 0.3f;
	float TreeLod2Screen = 0.06f;
	bool bTreeShadows = true;
	/** Longe disto (m) a árvore some (0 = nunca). */
	double TreeCullM = 4000.0;
	FLinearColor BarkColor;

	/** Clima (M11): a caixa de chuva e neve em volta da câmera, e quanto tempo de jogo molha, seca, cobre e derrete. */
	double WeatherBoxM = 24.0;
	int32 RainDrops = 450;
	double RainSpeedMs = 9.0;
	double RainLengthM = 0.7;
	double RainWidthM = 0.02;
	double RainOpacity = 0.35;
	double RainSlant = 0.15;
	FLinearColor RainColor;
	int32 SnowFlakes = 500;
	double SnowSpeedMs = 1.2;
	double SnowSizeM = 0.07;
	double SnowOpacity = 0.9;
	double SnowSwayM = 0.4;
	FLinearColor SnowColor;
	double WetSeconds = 25.0;
	double DrySeconds = 150.0;
	double SnowCoverSeconds = 90.0;
	double SnowMeltSeconds = 300.0;
	double WeatherFogDensity = 0.04;
	/** Quanto o céu fechado tira do sol (0 a 1). */
	double CloudsDimSun = 0.65;
	double LightningLux = 10.0;
	FLinearColor LightningColor;

	/** Cores sorteadas para os carros (cada vaga do tráfego fica com uma). */
	TArray<FLinearColor> VehicleColors;
	/** Veículos paramétricos (M11) e os quadros da animação das rodas. */
	TArray<FQuadraVehicleKind> VehicleKinds;
	int32 VehicleVatFrames = 16;
	/** Ônibus (M16): a cor de cada linha, na ordem, e o abrigo do ponto (sem linha, mais apagado). */
	TArray<FLinearColor> BusLineColors = { FLinearColor(0.80f, 0.20f, 0.15f), FLinearColor(0.10f, 0.35f, 0.75f), FLinearColor(0.15f, 0.55f, 0.25f) };
	FLinearColor StopShelterColor = FLinearColor(0.55f, 0.58f, 0.62f);
	FLinearColor StopIdleColor = FLinearColor(0.35f, 0.36f, 0.38f);
	/** Pedágio e condomínio (M18): estrutura, faixa e vidro da cabine; muro, portaria, altura do muro e o tamanho de cada pedaço. */
	FLinearColor TollFrameColor = FLinearColor(0.85f, 0.84f, 0.80f);
	FLinearColor TollStripeColor = FLinearColor(0.89f, 0.71f, 0.24f);
	FLinearColor TollGlassColor = FLinearColor(0.25f, 0.35f, 0.42f);
	FLinearColor CondoWallColor = FLinearColor(0.84f, 0.80f, 0.73f);
	FLinearColor CondoGateColor = FLinearColor(0.48f, 0.42f, 0.35f);
	double CondoWallHeightM = 2.4;
	double CondoWallStepM = 4.0;

	/** Pedestres (M11): só desenho, andando nas calçadas perto da câmera. */
	int32 PedestrianCount = 2500;
	double PedestrianRadiusM = 600.0;
	double PedestrianMinSpeedMs = 1.0;
	double PedestrianMaxSpeedMs = 1.6;
	/** Da beira da pista até o meio da calçada. */
	double PedestrianSidewalkM = 1.0;
	/** Quanto o pedestre anda num ciclo de dois passos. */
	double PedestrianStrideM = 1.5;
	int32 PedestrianVariants = 8;
	int32 PedestrianVatFrames = 16;
	TArray<FLinearColor> ShirtColors;
	TArray<FLinearColor> PantsColors;
	TArray<FLinearColor> SkinColors;

	/** Mapas no chão (tecla M). */
	double MapStrength = 0.8;
	FQuadraRamp ValueRamp;
	FQuadraRamp PollutionRamp;
	/** Poluição que já pinta com a cor mais forte. */
	double PollutionScale = 8.0;
	/** Ruído (M14): escala e cores; e a cor de cada classe no mapa de classe. */
	double NoiseScale = 6.0;
	FQuadraRamp NoiseRamp;
	/** Ciclo 6: o crime que pinta a cor cheia no mapa (as cores são as do ruído). */
	double CrimeScale = 4.0;
	FLinearColor ClassColors[3];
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

	/** HUD e menus ("maquete"): peças brancas com espessura, tinta escura, cor só onde é informação. */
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
	/** Fundo do botão principal (o texto dele é branco). */
	FLinearColor HudActionSolid;
	/** Side of a piece and the hairline around it; side of the big plates. */
	FLinearColor HudSide;
	FLinearColor HudSideLine;
	FLinearColor HudPlateSide;
	FLinearColor HudPlateLine;
	float HudPanelRadius = 4.f;
	float HudButtonRadius = 3.f;
	/** Points of Slate: 1 pt = 1.333 px at 1080p. */
	float HudTitleSize = 28.5f;
	float HudBigSize = 21.5f;
	float HudFontSize = 16.5f;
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

/** How the light that bounces around is worked out (13.0): Lumen with the ray tracing of the card, in screen space, or not at all. */
enum class EQuadraIndirectLight : uint8
{
	Off,
	Screen,
	Full,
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
const TCHAR* QuadraIndirectLightId(EQuadraIndirectLight Mode);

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
	/** Ultra (M11): reflexos do Lumen por ray tracing de hardware. Não entra na meta de 60 fps. */
	bool bUltraReflections = false;
	EQuadraIndirectLight IndirectLight = EQuadraIndirectLight::Full;
};

/** Data/graficos.json: as escolhas possíveis e o padrão de quem abre o jogo pela primeira vez. */
struct FQuadraGraphicsConfig
{
	TArray<int32> FrameLimits;
	TArray<FQuadraScaleOption> Scales;
	FQuadraGraphicsSettings Defaults;
	/** Amostras por pixel da foto em path tracing (uma por quadro). */
	int32 PhotoSamples = 128;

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

/** Camadas do ambiente (M11), na ordem do mixer do AQuadraAudio. */
enum class EQuadraAmbience : uint8
{
	City,
	Industry,
	Nature,
	Night,
	Rain,
	Wind,
	Count
};
constexpr int32 QuadraAmbienceCount = static_cast<int32>(EQuadraAmbience::Count);

/** Data/audio.json e Data/musica.json (M11): o mixer do ambiente e as playlists da música. */
struct FQuadraAudioConfig
{
	FString LayerSound[QuadraAmbienceCount];
	float LayerGain[QuadraAmbienceCount] = { 1.f, 1.f, 1.f, 1.f, 1.f, 1.f };
	double NearM = 150.0;
	double FarM = 1500.0;
	double ZoneRadiusM = 300.0;
	double FullCityBuildings = 40.0;
	double FullIndustryBuildings = 15.0;
	double LayerFadeS = 2.5;
	FString ThunderSound;
	double ThunderMinDelayS = 0.4;
	double ThunderMaxDelayS = 3.0;

	/** As faixas que existem (musica.json, faixas[].id) e as playlists por momento: dia, noite, chuva, neve, tempestade. */
	TArray<FString> Tracks;
	TMap<FString, TArray<FString>> Playlists;
	double CrossfadeS = 4.0;
	int32 Repeats = 2;
	double PauseS = 6.0;

	static const TCHAR* LayerId(EQuadraAmbience Layer);
};

/**
 * Uma vaga do Data/assets.json (M11): vazia, o jogo usa o que gera por código;
 * com malha (ou som), usa o asset dali, sem mexer em código.
 */
struct FQuadraAssetSlot
{
	/** Caminho do asset (/Game/... ou /Engine/...); vazio = o gerado por código. */
	FString Mesh;
	/** Material por slot da malha; vazio = os da própria malha. */
	TArray<FString> Materials;
	/** Tamanho na tela de cada LOD a partir do segundo; vazio = o da malha. */
	TArray<float> LodScreenSizes;
	/** Quantas aparências o gerador faz quando a vaga está vazia (0 = o que o visual.json diz). */
	int32 Variants = 0;
	/** Faixa de música: o som que entra no lugar da faixa gerada. */
	FString Sound;

	bool HasMesh() const { return !Mesh.IsEmpty(); }
};

class UStaticMesh;
class UMeshComponent;

namespace QuadraAssets
{
	/** A malha da vaga, ou nulo (vaga vazia ou asset que não carrega: aí vale o gerado, com aviso no log). */
	UStaticMesh* LoadMesh(const FQuadraAssetSlot* Slot);
	/** Põe os materiais da vaga no componente (os que estiverem escritos). */
	void ApplyMaterials(const FQuadraAssetSlot* Slot, UMeshComponent* Component);
}

/** Data/assets.json: vagas por tipo; as chaves são conferidas contra os outros JSON. */
struct FQuadraAssetsConfig
{
	TMap<FString, FQuadraAssetSlot> Vehicles;
	FQuadraAssetSlot Pedestrian;
	/** Por id de espécie do visual.json. */
	TMap<FString, FQuadraAssetSlot> Trees;
	/** Por id do predios.json (casa, prédio de cada nível, comércio, indústria). */
	TMap<FString, FQuadraAssetSlot> Buildings;
	/** Por id de faixa do musica.json. */
	TMap<FString, FQuadraAssetSlot> Music;

	const FQuadraAssetSlot* FindVehicle(const FString& Id) const { return Vehicles.Find(Id); }
	const FQuadraAssetSlot* FindTree(const FString& Id) const { return Trees.Find(Id); }
	const FQuadraAssetSlot* FindBuilding(const FString& Id) const { return Buildings.Find(Id); }
	const FQuadraAssetSlot* FindMusic(const FString& Id) const { return Music.Find(Id); }
};

struct FQuadraPresentationConfig
{
	FQuadraCameraConfig Camera;
	FQuadraInputConfig Input;
	FQuadraVisualConfig Visual;
	FQuadraGraphicsConfig Graphics;
	FQuadraMenuConfig Menus;
	FQuadraAudioConfig Audio;
	FQuadraAssetsConfig Assets;

	/** Com qualquer erro devolve false e Out fica como estava. */
	static bool LoadFromDirectory(const FString& Directory, FQuadraPresentationConfig& Out, TArray<FString>& OutErrors);
};
