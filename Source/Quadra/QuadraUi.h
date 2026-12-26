#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateImageBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SWidget.h"
#include "UObject/StrongObjectPtr.h"
#include "QuadraConfig.h"

class UQuadraCitySubsystem;

enum class EQuadraButton : uint8
{
	/** Peça branca. */
	Normal,
	/** Peça escura e mais alta: a ação principal da tela (uma por tela), e quem recebe o foco primeiro. */
	Primary,
	/** Peça branca baixinha: ação secundária dentro de uma linha. */
	Quiet
};

/** Marks drawn with bars, so they stay sharp at any interface size. */
enum class EQuadraGlyph : uint8
{
	Minus,
	Plus,
	Pause
};

class FQuadraNavigator;

enum class EQuadraPieceState : uint8 { Hover, Focus, Pressed };

/** Everything a button made of foam board can be told; the shortcuts in FQuadraUi fill it. */
struct FQuadraPieceButton
{
	TSharedPtr<SWidget> Content;
	TFunction<void()> OnClick;
	TFunction<bool()> IsActive;
	/** Locked still takes the click, to refuse with a sound: the reason is written on the piece. */
	TFunction<bool()> IsLocked;
	TAttribute<bool> Enabled = true;
	EQuadraButton Kind = EQuadraButton::Normal;
	FMargin Padding = FMargin(14.f, 5.f);
	FVector2D MinSize = FVector2D(0.0, 48.0);
	EHorizontalAlignment HAlign = HAlign_Center;
	/** For pieces lying on the city instead of on a plate. */
	bool bShadow = false;
	/** Side of another colour (the red edge of an alert). */
	TOptional<FLinearColor> Side;
	/** Where the focus of keyboard and controller lands when the screen opens. */
	bool bPreferred = false;
	TSharedPtr<class SButton>* OutButton = nullptr;
};

/**
 * O sistema visual do HUD e dos menus (13.0): a interface é a maquete do
 * arquiteto. Placas e botões são peças de papel-pluma com espessura
 * (SQuadraPiece); a escolhida é a escura e mais alta; cor só entra quando é
 * informação (zona, alerta, saldo). As cores, os raios e os tamanhos vêm do
 * visual.json (seção hud). Todo botão se registra no navegador, então teclado
 * e controle chegam em tudo o que o mouse alcança.
 */
class FQuadraUi : public TSharedFromThis<FQuadraUi>
{
public:
	static TSharedRef<FQuadraUi> Create(UQuadraCitySubsystem* City);

	/** Escala de espaço (4/8/12/16/24/32). */
	static constexpr float S1 = 4.f;
	static constexpr float S2 = 8.f;
	static constexpr float S3 = 12.f;
	static constexpr float S4 = 16.f;
	static constexpr float S5 = 24.f;
	static constexpr float S6 = 32.f;

	FLinearColor Paper, ButtonFill, PaperDark, Border, Text, Dim, Label, Action, ActionFill, ActionSolid, Error, Success, Veil;
	FLinearColor Side, SideLine, PlateSide, PlateLine;
	float PanelRadius = 4.f;
	float ButtonRadius = 3.f;
	/** Three sizes for everything (1.3 between neighbours); below FontSize a letter gets under 18 px at 1080p. */
	float TitleSize = 28.5f;
	float BigSize = 21.5f;
	float FontSize = 16.5f;

	/** Atkinson Hyperlegible Next, with digits of the same width; other alphabets use the engine's font. */
	FSlateFontInfo Font(bool bBold, float Size) const;

	TSharedRef<FQuadraNavigator> GetNavigator() const { return Navigator.ToSharedRef(); }

	/** Any button: the shortcuts below end here. */
	TSharedRef<SWidget> PieceButton(FQuadraPieceButton Args) const;
	/** Colour of what is written on a piece, following its state. bDim for the second line. */
	TAttribute<FSlateColor> PieceInk(TFunction<bool()> IsActive, TFunction<bool()> IsLocked = nullptr, EQuadraButton Kind = EQuadraButton::Normal,
		const TAttribute<bool>& Enabled = true, bool bDim = false) const;
	TSharedRef<SWidget> Glyph(EQuadraGlyph Kind, const TAttribute<FSlateColor>& Color, float Size = 22.f) const;
	TSharedRef<SWidget> IconImage(const FString& Id, const TAttribute<FSlateColor>& Color, float Size = 30.f) const;
	/** One tool of the tray: icon, name and key in a row. */
	TSharedRef<SWidget> ToolRow(const FString& IconId, const TAttribute<FText>& InLabel, const TAttribute<FText>& KeyHint, TFunction<void()> OnClick, TFunction<bool()> IsActive) const;
	/** "- value +", with the value in the middle. */
	TSharedRef<SWidget> Stepper(TFunction<FText()> Value, TFunction<void(int32)> Change, const TAttribute<bool>& Enabled, float ValueWidth) const;
	/** Bar of a share from 0 to 1. */
	TSharedRef<SWidget> Bar(TFunction<double()> Share, const TAttribute<FSlateColor>& Color, float Height = 14.f) const;

	TSharedRef<SWidget> Panel(const TSharedRef<SWidget>& Content, const FMargin& Padding = FMargin(S4, S3)) const;
	/** WrapAt: 0 never wraps, negative wraps at the width it gets. */
	TSharedRef<SWidget> TextBlock(const TAttribute<FText>& InText, float Size, bool bBold, const TAttribute<FSlateColor>& Color, float WrapAt = 0.f) const;
	TSharedRef<SWidget> Title(const FText& InText) const;
	/** Nome de um grupo de linhas. */
	TSharedRef<SWidget> Caption(const FText& InText) const;
	/** KeyHint não vazio aparece num selo à direita do rótulo (a tecla da ação). */
	TSharedRef<SWidget> Button(const TAttribute<FText>& InLabel, TFunction<void()> OnClick, TFunction<bool()> IsActive = nullptr,
		EQuadraButton Kind = EQuadraButton::Normal, const TAttribute<bool>& Enabled = true, float MinWidth = 0.f,
		const TAttribute<FText>& KeyHint = TAttribute<FText>()) const;
	/** The key of an action, dimmer, beside its name; collapses when empty. */
	TSharedRef<SWidget> KeyBadge(const TAttribute<FText>& Key, const TAttribute<FSlateColor>& Color) const;
	/** A primeira tecla da ação, curta para caber no selo; vazio se for do mouse ou não tiver tecla. */
	FText KeyHint(EQuadraAction InAction) const;
	/** Linha fina de 1 px, a divisória. */
	TSharedRef<SWidget> Rule() const;
	/** "‹ valor ›" para opções que andam de passo em passo; Blocked não vazio trava e diz por quê. */
	/** LabelWidth 0: the name fills the row and the value stays at the right edge. */
	TSharedRef<SWidget> StepperRow(const TAttribute<FText>& InLabel, TFunction<FText()> Value, TFunction<void(int32)> Change,
		TFunction<FText()> Blocked, float LabelWidth, float ValueWidth) const;
	/** Peça do submenu: ícone, nome e, embaixo, custo ou o que falta para liberar. */
	TSharedRef<SWidget> IconButton(const FString& Icon, const TAttribute<FText>& Label, const TAttribute<FText>& Detail, TFunction<void()> OnClick,
		TFunction<bool()> IsActive, TFunction<bool()> IsLocked, float Width, float Height = 132.f) const;
	/** Ícone desenhado pelo Ferramentas/desenhar_icones_jogo.py; nulo se o arquivo não existe. */
	const FSlateBrush* Icon(const FString& Id) const;
	/** Arte do menu (Content/Quadra/Arte/<nome>.png, do Ferramentas/render_menu_models.py) no tamanho dela; nulo se não existe. */
	const FSlateBrush* Art(const FString& Name) const;
	/** As linhas do painel de gráficos (F10 e aba Gráficos das configurações). */
	TSharedRef<SWidget> GraphicsRows(float LabelWidth, float ValueWidth) const;

	const FSlateBrush* Solid() const { return &SolidBrush; }
	const FSlateBrush* Rounded() const { return &BarBrush; }
	const FEditableTextBoxStyle& TextBoxStyle() const { return FieldStyle; }
	const FScrollBarStyle& ScrollStyle() const { return ScrollBar; }
	/** No dark band where the list goes on: the cut row already says it. */
	const FScrollBoxStyle& ScrollBoxStyle() const { return ScrollBox; }

	/** Som de clique (respeita o volume da interface). */
	void Click() const;

	TWeakObjectPtr<UQuadraCitySubsystem> City;
	/** Buttons made while this is set stay in that state: the sheet of pieces of the test. */
	TOptional<EQuadraPieceState> SheetState;

private:
	void Init(UQuadraCitySubsystem* InCity);

	FSlateRoundedBoxBrush FieldBrush = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
	FSlateRoundedBoxBrush FieldFocusBrush = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
	FSlateRoundedBoxBrush BarBrush = FSlateRoundedBoxBrush(FLinearColor::White, 2.f);
	FSlateColorBrush SolidBrush = FSlateColorBrush(FLinearColor::White);
	FSlateNoResource NoBrush;
	mutable TMap<FString, TSharedPtr<FSlateImageBrush>> Icons;
	/** As texturas dos ícones ficam vivas enquanto este objeto existir (o coletor de lixo não as vê de outro jeito). */
	mutable TArray<TStrongObjectPtr<class UTexture2D>> IconTextures;
	FButtonStyle BareButton;
	FEditableTextBoxStyle FieldStyle;
	FScrollBarStyle ScrollBar;
	FScrollBoxStyle ScrollBox;
	TSharedPtr<FQuadraNavigator> Navigator;
	TSharedPtr<const FCompositeFont> Typeface;
};
