#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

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
	Count
};

/** Conversão de metros (simulação e JSON) para unidades da Unreal (cm). */
constexpr double QuadraUnitsPerMeter = 100.0;

constexpr int32 QuadraActionCount = static_cast<int32>(EQuadraAction::Count);
constexpr int32 QuadraToolCount = static_cast<int32>(EQuadraTool::Count);

/** Nome da ação no controles.json. */
const TCHAR* QuadraActionId(EQuadraAction Action);
/** Nome da ferramenta nos JSON ("estrada", "zona"...). */
const TCHAR* QuadraToolId(EQuadraTool Tool);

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
	double PitchNearDeg = 28.0;
	double PitchFarDeg = 72.0;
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

	FLinearColor CursorColors[QuadraToolCount];
	double CursorHeightM = 0.4;

	FLinearColor HudBackground;
	FLinearColor HudButton;
	FLinearColor HudText;
	FLinearColor HudDim;
	FLinearColor HudHighlight;
	FLinearColor HudError;
	int32 HudFontSize = 15;
};

/** Os JSON da apresentação (câmera, teclas, cores). A simulação não lê nenhum deles. */
struct FQuadraPresentationConfig
{
	FQuadraCameraConfig Camera;
	FQuadraInputConfig Input;
	FQuadraVisualConfig Visual;

	/** Com qualquer erro devolve false e Out fica como estava. */
	static bool LoadFromDirectory(const FString& Directory, FQuadraPresentationConfig& Out, TArray<FString>& OutErrors);
};
