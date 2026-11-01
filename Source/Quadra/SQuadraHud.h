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
 * HUD em Slate puro (UMG precisaria de Widget Blueprint). Painéis presos nos
 * cantos: caixa e população em cima à esquerda (com o orçamento e a lista de
 * mapas abrindo embaixo), data, velocidade e os botões do jogo em cima à
 * direita, a barra de construção embaixo no centro (Selecionar, Demolir e as
 * categorias do menus.json, cada uma com o submenu dos tipos e a tecla 1 a 8
 * na ordem da tela), régua de escala embaixo à esquerda e legenda do mapa
 * embaixo à direita. Tudo que tem tecla tem botão. Todo texto é FText; trocar
 * de idioma refaz o HUD.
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
	void SetBudgetTab(EQuadraBudgetTab Tab) { BudgetTab = Tab; }
	/** Lista de mapas aberta (botão Mapas); o roteiro de teste abre para a foto. */
	bool IsMapPickerOpen() const { return bMapPicker; }
	void SetMapPickerOpen(bool bOpen) { bMapPicker = bOpen; }
	/** O botão de velocidade ativo está mostrando a de verdade ("50x (real 23x)"); roteiro de teste. */
	bool IsShowingRealSpeed() const { return bShowRealSpeed; }
	/** Botões da barra numa fileira só: largura de cada um e se está só com ícones (roteiro de teste). */
	float GetBarButtonWidth() const { return BarButtonWidth; }
	bool IsBarIconsOnly() const { return bBarIconsOnly; }
	/** A barra de construção (para o roteiro de clique achar o botão pelo selo da tecla quando só há ícones). */
	TSharedPtr<SWidget> GetBuildBar() const;

private:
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
	/**
	 * Aba comprida do orçamento numa rolagem que para em cima da barra de construção (ciclo 5): no monitor largo o
	 * orçamento fica embaixo do painel de cima, e com altura fixa a lista entrava por trás da barra e da régua.
	 */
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
	TSharedRef<SWidget> MakeDatePanel(bool bReady);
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
	FText PoliticsText() const;
	/** Moradores por classe, desemprego de cada uma e quantos têm carro (M14). */
	FText ClassesText() const;
	FText MigrationText() const;
	float NarrowLift() const;
	FText WarningText() const;
	/** Zonas travadas e o que falta para cada uma (11.2), embaixo das barras de demanda. */
	FText LockedZonesText() const;
	int32 SeenWarnings = 0;
	FText MilestoneToastText() const;
	FText ToastTitleText() const { return ToastTitle; }
	bool IsToastVisible() const;
	FText MapLegendText() const;
	FText DateText() const;
	FText ToolStatusText() const;
	FText OverlayText() const;
	FText ErrorText() const;
	FText RulerText(int32 Part) const;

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
	/** Largura de cada botão da barra e se ela está só com ícones (monitor em pé, idioma de palavra longa). */
	float BarButtonWidth = 112.f;
	bool bBarIconsOnly = false;
	bool FittedOnce = false;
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
	EQuadraBudgetTab BudgetTab = EQuadraBudgetTab::Summary;

	float DpiScale = 1.f;
	/** Monitor em pé: os dois painéis de cima não cabem lado a lado. */
	bool bNarrow = false;
	float ViewWidth = 3440.f;
	TSharedPtr<class SBox> BuildBarBox;
	double RulerMeters = 0.0;
	float RulerWidth = 0.f;
};
