#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "QuadraConfig.h"

class AQuadraPlayerController;
class FQuadraUi;
class SHorizontalBox;
class UQuadraCitySubsystem;
struct FQuadraMenuItem;
struct FDistrictRequest;

/** Abas da janela de orçamento. Políticas chega no M9; a aba já existe. */
enum class EQuadraBudgetTab : uint8
{
	Summary,
	Taxes,
	/** Ciclo 5: verba de cada serviço. */
	Funding,
	Policies,
	/** M18: empréstimos do banco. */
	Bank,
	/** Ciclo 15: gráficos mês a mês. */
	History,
	Count
};

/**
 * HUD em Slate puro (UMG precisaria de Widget Blueprint), em peças de maquete
 * (FQuadraUi). Em cima à esquerda, a placa da cidade (caixa, moradores e o
 * próximo marco, felicidade, aprovação e a demanda como quatro prédios); no
 * meio, os alertas, que levam aonde se resolve; em cima à direita, o tempo e
 * os botões do jogo, com a lista de mapas e o prédio clicado abrindo embaixo.
 * À esquerda, a bandeja de ferramentas com as peças da categoria ao lado;
 * embaixo, a ferramenta na mão, a legenda do mapa e a régua. O orçamento é um
 * quadro de tela cheia. Tudo que tem tecla tem botão. Trocar de idioma refaz o HUD.
 */
class SQuadraHud : public SCompoundWidget
{
public:
	/** Aviso no alto da tela por uns segundos (o mesmo lugar do marco novo): a foto Ultra usa. */
	void ShowNotice(const FText& Title, const FText& Message, double Seconds);
	SLATE_BEGIN_ARGS(SQuadraHud) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UQuadraCitySubsystem>, City)
		SLATE_ARGUMENT(TWeakObjectPtr<AQuadraPlayerController>, Controller)
		SLATE_ARGUMENT(TSharedPtr<FQuadraUi>, Ui)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

	/** Régua de escala em metros (para o roteiro de teste). */
	double GetRulerMeters() const { return RulerMeters; }
	/** Categoria aberta na barra de construção; INDEX_NONE se nenhuma (roteiro de teste). */
	int32 GetOpenCategory() const { return OpenCategory; }
	void SetOpenCategory(int32 Category) { OpenCategory = Category; }
	/** Resumo e histórico estão sempre à vista: pedir um deles só abre o quadro na primeira aba. */
	void SetBudgetTab(EQuadraBudgetTab Tab) { BudgetTab = Tab == EQuadraBudgetTab::Summary || Tab == EQuadraBudgetTab::History ? EQuadraBudgetTab::Taxes : Tab; }
	/** Fecha a janela de cima (gráficos, orçamento, mapas, clima); falso se não há nenhuma. */
	bool CloseTop();
	/** Aba anterior ou seguinte do orçamento; falso com ele fechado. */
	bool StepBudgetTab(int32 Delta);
	int32 GetAlertCount() const { return Alerts.Num(); }
	/** O botão de pausa não tem texto: o roteiro de clique acha por aqui. */
	TSharedPtr<SWidget> GetPauseButton() const { return PauseButton; }
	/** Lista de mapas aberta (botão Mapas); o roteiro de teste abre para a foto. */
	bool IsMapPickerOpen() const { return bMapPicker; }
	void SetMapPickerOpen(bool bOpen) { bMapPicker = bOpen; }
	/** O botão de velocidade ativo está mostrando a de verdade ("50x (real 23x)"); roteiro de teste. */
	bool IsShowingRealSpeed() const { return bShowRealSpeed; }
	/** Interface compacta (tela pequena ou interface muito aumentada): bandeja só com ícones. */
	/** Tiny view with a submenu open: the submenu takes the room of the buttons, alerts and map key. */
	bool IsCrowded() const { return bTiny && OpenCategory != INDEX_NONE; }
	/** The alerts go under the buttons on the right when the submenu needs the room beside it. */
	bool AreAlertsUnderButtons() const { return bCompact || OpenCategory != INDEX_NONE; }
	bool IsBarIconsOnly() const { return bCompact; }
	/** A barra de construção (para o roteiro de clique achar o botão pelo selo da tecla quando só há ícones). */
	TSharedPtr<SWidget> GetBuildBar() const;

private:
	struct FAlert
	{
		FString Icon;
		FText Name;
		FText Help;
		/** Categoria do menus.json que resolve. */
		FString Category;
		bool bPolicies = false;
	};
	TArray<FAlert> Alerts;
	double NextAlerts = 0.0;
	void RefreshAlerts(double Now);
	void AnswerAlert(int32 Index);
	TSharedRef<SWidget> MakeAlerts(bool bColumn);
	TSharedRef<SWidget> MakeStatusPlate();
	TSharedRef<SWidget> MakeTimePlate();
	TSharedRef<SWidget> MakeRightColumn();
	TSharedRef<SWidget> MakeToolChip();
	FString ActiveIcon() const;
	/** As cores do mapa ligado; nulo quando ele não vai de um extremo a outro. */
	const struct FQuadraRamp* MapRamp() const;
	TSharedRef<SWidget> MakeBudgetColumns();
	TSharedPtr<SBox> BudgetBody;
	TSharedPtr<SWidget> PauseButton;
	TSharedRef<SWidget> MakeSpeedButtons();
	TSharedRef<SWidget> MakeBuildBar();
	TSharedRef<SWidget> MakeSubmenu(int32 Category);
	/** Opções da ferramenta Bairro (M13), embaixo dos moldes. */
	TSharedRef<SWidget> MakeDistrictOptions();
	/** M16: as linhas de ônibus (números, menos e mais ônibus, apagar), embaixo do menu que tem a ferramenta Linha. */
	TSharedRef<SWidget> MakeBusLines();
	/** M17: educação da cidade e as escolas privadas (com desapropriar), embaixo do menu Educação. */
	TSharedRef<SWidget> MakeEducationPanel();
	/** M19: o sinal do cruzamento escolhido com o controle de cruzamento (ciclo e divisão do verde). */
	TSharedRef<SWidget> MakeSignalPanel();
	FDistrictRequest* DistrictOptions() const;
	TSharedRef<SWidget> MakeDemandBars();
	TSharedRef<SWidget> MakeBudgetWindow();
	TSharedRef<SWidget> MakeBudgetSummary();
	TSharedRef<SWidget> MakeBudgetTaxes();
	TSharedRef<SWidget> MakeBudgetPolicies();
	/** M18: ofertas do banco e empréstimos ativos. */
	TSharedRef<SWidget> MakeBudgetBank();
	TSharedRef<SWidget> MakeBudgetFunding();
	TSharedRef<SWidget> MakeBudgetHistory();
	/** Coluna do orçamento que rola quando não cabe. */
	TSharedRef<SWidget> BudgetScroll(const TSharedRef<SWidget>& Rows);
	/** M18: lista dos condomínios (mensalidade, quem mora, tirar), embaixo do menu de zoneamento. */
	TSharedRef<SWidget> MakeCondoList();
	/** Vazio se o recurso está liberado; senão o que falta (o prédio que libera). */
	FText FeatureLock(uint8 Feature) const;
	/** Domicílios ocupados por condomínio, refeitos de meio em meio segundo (a lista lê toda hora). */
	const TArray<int32>& CondoHouseholds() const;
	/** Ciclo 16: lista dos distritos (submenu do Governo) e quantos moram em cada um (recontado a cada meio segundo). */
	TSharedRef<SWidget> MakeWardList();
	const TArray<int64>& WardResidents() const;
	mutable TArray<int64> WardResidentCache;
	mutable double WardCacheAt = -1.0;
	mutable TArray<int32> CondoHouseholdCache;
	mutable double CondoCacheAt = -1.0;
	TSharedRef<SWidget> MakeMapLegend();
	/** Ciclo 14: o painel do prédio clicado com Selecionar. */
	TSharedRef<SWidget> MakeBuildingPanel();
	FText BuildingPanelTitle() const;
	FText BuildingPanelText() const;
	TSharedRef<SWidget> MakeMapPicker();
	/** Sandbox com clima (11.3): botões de tempo e de hora. */
	TSharedRef<SWidget> MakeSandboxPanel();
	void StepMap(int32 Delta);
	TSharedRef<SWidget> MakeRuler();
	void ChangeTax(int32 Zone, int32 Delta);
	void UpdateRuler();
	/** Abre o submenu da ferramenta que acabou de ser escolhida pelo teclado. */
	void FollowActiveTool();

	/** Selo da tecla da ação (lê a tecla de agora: trocar no menu muda o selo). */
	TAttribute<FText> Key(EQuadraAction Action) const;
	FText ItemName(int32 Category, const FQuadraMenuItem& Item) const;
	FText ItemDetail(const FQuadraMenuItem& Item) const;
	bool IsItemLocked(const FQuadraMenuItem& Item) const;
	int32 CategoryOfActiveTool() const;

	FText MoneyText() const;
	FText BankruptText() const;
	FText PopulationText() const;
	FText MilestoneText() const;
	/** Moradores por classe, desemprego de cada uma e quantos têm carro (M14). */
	FText ClassesText() const;
	FText MigrationText() const;
	int32 SeenWarnings = 0;
	FText MilestoneToastText() const;
	FText ToastTitleText() const { return ToastTitle; }
	bool IsToastVisible() const;
	FText MapLegendText() const;
	FText DateText() const;
	FText ToolStatusText() const;
	FText OverlayText() const;
	FText ErrorText() const;

	TWeakObjectPtr<UQuadraCitySubsystem> City;
	TWeakObjectPtr<AQuadraPlayerController> Controller;
	TSharedPtr<FQuadraUi> Ui;

	TArray<FLinearColor> ZoneColors;
	mutable double SmoothedFrameSeconds = 1.0 / 60.0;
	/** Marco que o HUD já mostrou; quando a simulação passa dele, aparece o aviso. */
	mutable int32 SeenMilestone = INDEX_NONE;
	/** Itens que pedem população além do marco (a avenida) já avisados; vazio até a primeira olhada. */
	mutable TSet<FString> SeenPopulationUnlocks;
	mutable bool bSeenPopulationReady = false;
	mutable double ToastUntil = 0.0;
	mutable FText ToastMessage;
	mutable FText ToastTitle;

	int32 OpenCategory = INDEX_NONE;
	bool bCompact = false;
	/** Under 1200 units (1080p with the interface at 200%): only what cannot be missing. */
	bool bTiny = false;
	float FittedHeight = 0.f;
	/** Refaz a barra quando a largura da tela pede outra divisão. */
	void FitBuildBar();
	/** Desde quando a simulação anda abaixo do pedido (0 = não está); a velocidade de verdade aparece depois de um tempo. */
	double SlowSince = 0.0;
	int32 SlowSpeedIndex = INDEX_NONE;
	bool bShowRealSpeed = false;
	double RealMultiplier = 0.0;
	int32 SeenBarRequest = 0;
	bool bMapPicker = false;
	uint8 LastActiveTool = 0;
	EQuadraBudgetTab BudgetTab = EQuadraBudgetTab::Taxes;

	float DpiScale = 1.f;
	/** Os alertas não cabem na fila de cima. */
	bool bNarrow = false;
	float ViewWidth = 2580.f;
	float ViewHeight = 1080.f;
	TSharedPtr<class SBox> BuildBarBox;
	TSharedPtr<class SBox> RightColumn;
	double RulerMeters = 0.0;
	float RulerWidth = 0.f;
};
