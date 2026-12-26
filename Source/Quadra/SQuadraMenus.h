#pragma once

#include "CoreMinimal.h"
#include "QuadraCitySubsystem.h"
#include "Widgets/SCompoundWidget.h"

class FQuadraUi;
class SEditableTextBox;
class SVerticalBox;

/** Abas da tela de configurações, na ordem dos botões. */
enum class EQuadraSettingsTab : uint8
{
	Video,
	Audio,
	Language,
	Camera,
	Controls,
	/** Ciclo 13: salvamento automático. */
	Game,
	Count
};

/**
 * Menu principal, pausa, configurações (vídeo, áudio, idioma, câmera,
 * controles), carregar e salvar. O estado (qual tela está aberta, qual aba)
 * mora no subsistema; aqui só se desenha e se repassa o clique. Com menu
 * aberto o tempo para e as ferramentas não respondem (o controle confere).
 */
class SQuadraMenus : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SQuadraMenus) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UQuadraCitySubsystem>, City)
		SLATE_ARGUMENT(TSharedPtr<FQuadraUi>, Ui)
	SLATE_END_ARGS()

	virtual ~SQuadraMenus() override;
	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply OnPreviewMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

	/** Para o roteiro de teste: abre uma aba e diz quantas linhas a lista de saves tem. */
	void SetTab(EQuadraSettingsTab InTab);
	EQuadraSettingsTab GetTab() const;
	int32 GetSaveRows() const { return SaveRows; }
	/** Aba anterior ou seguinte das configurações (LB e RB); falso em outra tela. */
	bool StepTab(int32 Delta);
	/** Esperando a tecla nova: teclado e controle não navegam. */
	bool IsCapturing() const { return Capturing != EQuadraAction::Count; }
	/** Para o roteiro de teste: começa a trocar a tecla de uma ação e recebe a tecla como se fosse apertada. */
	void SimulateRebind(EQuadraAction Action, const FKey& Key);

private:
	/** A maquete do menu cobre a tela (antes de a partida começar, atrás de todas as telas). */
	bool IsModelShown() const;
	FString ShownArt() const;
	void HideWorld(bool bHide);
	bool bWorldHidden = false;
	/** Partida andando, ou um save para carregar. */
	bool HasSomethingToContinue() const;
	FText ContinueDetail() const;
	TSharedRef<SWidget> BlockLabel(int32 Block, const FText& Label, const TAttribute<FText>& Detail, bool bBig, TFunction<void()> OnClick);
	/** Placa larga com título, Voltar e a ação da tela em cima. */
	TSharedRef<SWidget> Wide(const FText& Heading, const TSharedRef<SWidget>& Content, TFunction<void()> OnReset = nullptr, const TSharedPtr<SWidget>& Action = nullptr,
		bool bFixedHeight = false);
	TSharedRef<SWidget> List(const TSharedRef<SWidget>& Rows);
	TSharedRef<SWidget> Scroll(const TSharedRef<SWidget>& Content);
	TSharedRef<SWidget> MakeMain();
	TSharedRef<SWidget> MakePause();
	TSharedRef<SWidget> MakeGameOver();
	/** Nome, dificuldade, modo e semente do mundo (11.3), na pausa. */
	FText WorldSummary() const;
	/** Criação do mundo (12.0): as opções do rascunho do subsistema, a prévia e o Começar. */
	TSharedRef<SWidget> MakeNewWorld();
	TSharedRef<SWidget> MakeNewWorldLayout();
	void RefreshWorldBoxes();
	bool IsCustomDifficulty() const;
	void EditDraft(TFunction<void(FWorldOptions&)> Edit);
	TSharedRef<SWidget> MakeSettings();
	TSharedRef<SWidget> MakeLoad();
	TSharedRef<SWidget> MakeSave();
	TSharedRef<SWidget> MakeAudioTab();
	TSharedRef<SWidget> MakeLanguageTab();
	TSharedRef<SWidget> MakeCameraTab();
	TSharedRef<SWidget> MakeGameTab();
	TSharedRef<SWidget> MakeKeysTab();
	/** Coluna de botões grandes do menu principal e da pausa. */
	TSharedRef<SWidget> MenuButton(const FText& Label, TFunction<void()> OnClick, bool bPrimary, const FString& ConfirmId = FString());
	TSharedRef<SWidget> MessageLine();

	void RefreshSaves();
	void ShowMessage(const FText& Text, bool bOk);
	void ChangeSettings(TFunction<void(FQuadraUserSettings&)> Edit);
	void StartCapture(EQuadraAction Action);
	void FinishCapture(const FKey& Key);
	void CancelCapture();
	FText KeysText(EQuadraAction Action) const;
	/** Botão com confirmação: o primeiro clique arma, o segundo faz. */
	bool Confirm(const FString& Id);
	void DoSave();
	void Quit();

	TWeakObjectPtr<UQuadraCitySubsystem> City;
	TSharedPtr<FQuadraUi> Ui;
	TSharedPtr<SVerticalBox> LoadList;
	TSharedPtr<SVerticalBox> SaveList;
	TSharedPtr<SEditableTextBox> SaveName;
	TArray<TSharedPtr<SEditableTextBox>> CityNameBoxes;
	TArray<TSharedPtr<SEditableTextBox>> SeedBoxes;
	/** Enquanto espera a tecla, a lista não come a rodinha (ela pode ser a tecla nova). */
	TSharedPtr<class SScrollBox> KeysScroll;

	EQuadraMenu LastMenu = EQuadraMenu::None;
	FVector2D ViewSize = FVector2D(2580.0, 1080.0);
	/** Continuar, Cidade nova, Carregar, Configurações: quem está sob o mouse ou em foco acende o quarteirão. */
	TSharedPtr<class SButton> MainButtons[4];
	int32 ArtLoaded = 0;
	FQuadraSaveInfo LatestSave;
	TSet<FString> SlotNames;
	EQuadraAction Capturing = EQuadraAction::Count;
	int32 SaveRows = 0;

	FText Message;
	bool bMessageOk = true;
	double MessageUntil = 0.0;
	FString ArmedConfirm;
	double ArmedUntil = 0.0;
};
