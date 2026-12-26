#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CitySimulation.h"
#include "RoadProfile.h"
#include "QuadraConfig.h"
#include "QuadraGraphics.h"
#include "QuadraUserSettings.h"
#include "QuadraCitySubsystem.generated.h"

/** Telas por cima do jogo. Com qualquer uma aberta o tempo para e as ferramentas não respondem. */
enum class EQuadraMenu : uint8
{
	None,
	Main,
	Pause,
	Settings,
	Load,
	Save,
	/** Revolta ou golpe (M9): a partida acabou. */
	GameOver,
	/** Criação do mundo (12.0): opções, prévia do mapa e o terreno inicial. */
	NewWorld
};

/** Sons de interface e da cidade (Content/Quadra/Sons, gerados pelo preparar.ps1). */
enum class EQuadraSound : uint8
{
	Click,
	Build,
	Demolish,
	Refused,
	Milestone,
	Count
};

/** Um save da pasta, para a lista do menu. */
struct FQuadraSaveInfo
{
	FString Slot;
	FDateTime Modified;
	FString GameVersion;
	FText CityDate;
	int64 Money = 0;
	bool bReadable = true;
};

class AQuadraAudio;

/**
 * Dono da simulação no mundo do jogo. Só faz três coisas: avança o relógio no
 * Tick, entrega comandos à simulação e expõe o estado para quem desenha.
 * Toda regra de jogo mora no FCitySimulation (módulo QuadraSim).
 */
UCLASS()
class QUADRA_API UQuadraCitySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Os dados carregaram e a partida está rodando. */
	bool IsReady() const { return Sim.IsValid(); }
	const TArray<FString>& GetDataErrors() const { return DataErrors; }

	FCitySimulation& GetSim() { return *Sim; }
	const FCitySimulation& GetSim() const { return *Sim; }
	const FQuadraPresentationConfig& GetPresentation() const { return Presentation; }
	/** Altura do chão (ou da água) no ponto, em metros. */
	double GroundM(const FVector2D& PointM) const;
	/** Raio da tela até o relevo, em unidades da Unreal (o cursor e a régua usam). */
	bool TraceGround(const FVector& OriginUU, const FVector& DirectionUU, FVector& OutHitUU) const;
	/** Altura do tabuleiro ao longo do trecho; calculada na primeira vez e guardada até o grafo ou o relevo mudar. */
	const FRoadProfile* GetRoadProfile(FRoadEdgeId Edge) const;

	void Enqueue(TUniquePtr<FCityCommand> Command);

	void SetSpeedIndex(int32 Index);
	void TogglePause();
	void ChangeSpeed(int32 Delta);

	bool SaveGame(const FString& Slot, FText& OutMessage);
	bool LoadGame(const FString& Slot, FText& OutMessage);
	/** Relê todos os JSON. Com erro, nada muda e a mensagem diz o quê. */
	bool ReloadData(FString& OutMessage);
	/** Estado em JSON; com bToFile grava em Saved/QuadraDebug e devolve o caminho. */
	FString DumpState(bool bToFile, FString& OutPath) const;

	bool IsOverlayVisible() const { return bOverlay; }
	void SetOverlayVisible(bool bVisible) { bOverlay = bVisible; }

	bool IsBudgetVisible() const { return bBudget; }
	void SetBudgetVisible(bool bVisible) { bBudget = bVisible; }
	/** Painel de clima e hora do sandbox (11.3). */
	bool IsSandboxPanelVisible() const { return bSandboxPanel; }
	void SetSandboxPanelVisible(bool bVisible) { bSandboxPanel = bVisible; }

	EQuadraMap GetMapMode() const { return MapMode; }
	void SetMapMode(EQuadraMap Map) { MapMode = Map; }
	void CycleMapMode() { MapMode = static_cast<EQuadraMap>((static_cast<int32>(MapMode) + 1) % QuadraMapCount); }

	bool IsGraphicsPanelVisible() const { return bGraphicsPanel; }
	void SetGraphicsPanelVisible(bool bVisible) { bGraphicsPanel = bVisible; }
	FQuadraGraphics& GetGraphics() { return Graphics; }
	const FQuadraGraphics& GetGraphics() const { return Graphics; }

	/** quadra.DesenharGrafo: linhas e pontos do grafo cru por cima das estradas. */
	bool IsGraphDrawn() const { return bDrawGraph; }
	void SetGraphDrawn(bool bDraw) { bDrawGraph = bDraw; }

	double GetSimMsPerFrame() const { return SimMsSmoothed; }
	double GetStepsPerSecond() const { return StepsPerSecond; }
	double GetTargetStepsPerSecond() const;
	int32 GetStepsLastFrame() const { return StepsLastFrame; }
	/** A simulação jogou passo fora em algum quadro do último segundo (o aviso do F3 não pisca mais por quadro). */
	bool LaggedRecently() const { return FPlatformTime::Seconds() - LastLagSeconds < 1.0; }

	/** Dispara depois de uma recarga de dados bem-sucedida, para câmera, entrada e HUD relerem. */
	FSimpleMulticastDelegate OnDataReloaded;
	/** Dispara quando o jogador muda as configurações (câmera, teclas, volume). */
	FSimpleMulticastDelegate OnSettingsChanged;

	const FQuadraUserSettings& GetUserSettings() const { return UserSettings; }
	const FQuadraUserSettings& GetUserDefaults() const { return UserDefaults; }
	void SetUserSettings(const FQuadraUserSettings& Settings);
	/** Volta tudo ao padrão do configuracoes.json e do controles.json. */
	void ResetUserSettings();
	/** Câmera e teclas do JSON com o que o jogador mudou por cima. */
	FQuadraCameraConfig GetCameraConfig() const;
	FQuadraInputConfig GetInputConfig() const;

	EQuadraMenu GetMenu() const { return Menu; }
	bool IsMenuOpen() const { return Menu != EQuadraMenu::None; }
	/** Abre uma tela; a primeira pausa o tempo, fechar a última devolve a velocidade. */
	void OpenMenu(EQuadraMenu NewMenu);
	void CloseMenu();
	/** Configurações, carregar e salvar voltam para quem as abriu (principal ou pausa). */
	void BackFromMenu();
	/** Partida nova com os dados de agora. */
	void NewGame();
	/** Mundo novo com as opções da tela de criação (11.3); quadra.Mundo também usa. */
	void NewWorld(const FWorldOptions& Options);
	/** Tela de criação (12.0): rascunho novo (padrão, semente sorteada) e a tela aberta. */
	void OpenWorldCreation();
	FWorldOptions& GetWorldDraft() { return WorldDraft; }
	const FWorldOptions& GetWorldDraft() const { return WorldDraft; }
	/** Começa o mundo do rascunho e fecha o menu. */
	void StartWorldFromDraft();
	/** A prévia do mapa do rascunho (gerada em segundo plano enquanto a tela está aberta). */
	const class FQuadraWorldPreview* GetWorldPreview() const { return WorldPreview.Get(); }
	/** Sobe a cada partida nova, mundo novo ou save carregado: quem desenha refaz câmera e céu. */
	int32 GetWorldSerial() const { return WorldSerial; }
	/** Botões dos menus: fecham o menu quando dá certo e a partida segue na velocidade de antes. */
	void StartNewFromMenu();
	bool LoadFromMenu(const FString& Slot, FText& OutMessage);
	/** Grava a velocidade de antes do menu, não a pausa que o menu pôs. */
	bool SaveFromMenu(const FString& Slot, FText& OutMessage);
	/** Já houve partida nesta sessão (o menu principal mostra "Continuar"). */
	bool HasSessionStarted() const { return bSessionStarted; }
	TArray<FQuadraSaveInfo> ListSaves() const;
	bool DeleteSave(const FString& Slot, FText& OutMessage);

	/** Aplica o idioma das configurações (ou o do Windows) e refaz HUD e menus. */
	void ApplyLanguage();
	/** Roteiro de teste: troca o idioma sem gravar nada. */
	void SetLanguageForTest(const FString& Culture);
	/** Dispara depois de trocar o idioma: HUD e menus se refazem com os textos novos. */
	FSimpleMulticastDelegate OnLanguageChanged;
	/** A aba aberta das configurações sobrevive a refazer os menus (trocar idioma refaz tudo). */
	int32 GetSettingsTab() const { return SettingsTab; }
	void SetSettingsTab(int32 Tab) { SettingsTab = Tab; }

	void RegisterAudio(AQuadraAudio* InAudio);
	AQuadraAudio* GetAudio() const;
	void PlaySound(EQuadraSound Sound) const;

	static FString DataDirectory();
	static FString SaveDirectory();
	static FString GameVersion();

	/** Confere o que liga um arquivo ao outro (cor de cada tipo de estrada no visual.json). */
	static void CrossCheck(const FCityData& Data, const FQuadraPresentationConfig& InPresentation, TArray<FString>& OutErrors);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	TUniquePtr<FCitySimulation> Sim;
	FQuadraPresentationConfig Presentation;
	TArray<FString> DataErrors;
	FQuadraGraphics Graphics;
	bool bGraphicsReady = false;
	FQuadraUserSettings UserDefaults;
	FQuadraUserSettings UserSettings;
	/** Map ramps as the visual.json has them; the option for colour blindness replaces the ones in use. */
	TArray<FQuadraRamp> NormalRamps;
	void ApplyMapColors();
	EQuadraMenu Menu = EQuadraMenu::None;
	EQuadraMenu MenuReturn = EQuadraMenu::None;
	int32 SpeedBeforeMenu = INDEX_NONE;
	bool bSessionStarted = false;
	FWorldOptions WorldDraft;
	TSharedPtr<class FQuadraWorldPreview> WorldPreview;
	int32 WorldSerial = 0;
	int32 SettingsTab = 0;
	FString AppliedCulture;
	TWeakObjectPtr<AQuadraAudio> Audio;
	mutable TMap<FRoadEdgeId, FRoadProfile> ProfileCache;
	mutable int64 ProfileRoadVersion = -1;
	mutable int64 ProfileTerrainVersion = -1;

	int32 LastRunningSpeed = INDEX_NONE;
	bool bOverlay = false;
	bool bDrawGraph = false;
	bool bBudget = false;
	bool bSandboxPanel = false;
	bool bGraphicsPanel = false;
	EQuadraMap MapMode = EQuadraMap::None;

	double SimMsSmoothed = 0.0;
	double LastLagSeconds = -1000.0;
	int32 StepsLastFrame = 0;
	/** Salvamento automático (ciclo 13): segundos de tempo andando desde o último e quando ele foi (relógio da máquina). */
	double AutosaveSeconds = 0.0;
	double LastAutosaveTime = -1000.0;
	void Autosave();
public:
	/** Quando foi o último salvamento automático (FPlatformTime::Seconds); o HUD mostra o aviso por uns segundos. */
	double GetLastAutosaveTime() const { return LastAutosaveTime; }
private:
	double StepsPerSecond = 0.0;
	double RateWindowSeconds = 0.0;
	int64 RateWindowSteps = 0;
};
