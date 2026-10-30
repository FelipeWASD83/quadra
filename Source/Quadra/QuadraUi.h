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
	/** Pílula escura com contorno fino. */
	Normal,
	/** Azul cheio: a ação principal da tela (uma por tela). */
	Primary,
	/** Sem contorno, só o texto: ação secundária dentro de uma linha. */
	Quiet
};

/**
 * O sistema visual do HUD e dos menus (5.1.0): painéis azul-marinho
 * translúcidos e bem arredondados, botões em pílula, rótulos em mono, azul
 * claro só onde dá para clicar e agir, e a tecla de cada ação num selo no
 * botão. As cores, os raios e os tamanhos vêm do visual.json (seção hud); os
 * pincéis moram aqui e vivem enquanto algum widget segurar este objeto.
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
	float PanelRadius = 18.f;
	float ButtonRadius = 14.f;
	int32 TitleSize = 22;
	int32 FontSize = 15;
	int32 SmallSize = 13;
	int32 LabelSize = 11;

	FSlateFontInfo Font(bool bBold, int32 Size) const;
	FSlateFontInfo Mono(int32 Size) const;

	TSharedRef<SWidget> Panel(const TSharedRef<SWidget>& Content, const FMargin& Padding = FMargin(S4, S3)) const;
	TSharedRef<SWidget> TextBlock(const TAttribute<FText>& InText, int32 Size, bool bBold, const TAttribute<FSlateColor>& Color, float WrapAt = 0.f) const;
	TSharedRef<SWidget> Title(const FText& InText) const;
	/** Rótulo de prancheta: mono, pequeno, cinza, em maiúsculas. */
	TSharedRef<SWidget> Caption(const FText& InText) const;
	/** KeyHint não vazio aparece num selo à direita do rótulo (a tecla da ação). */
	TSharedRef<SWidget> Button(const TAttribute<FText>& InLabel, TFunction<void()> OnClick, TFunction<bool()> IsActive = nullptr,
		EQuadraButton Kind = EQuadraButton::Normal, const TAttribute<bool>& Enabled = true, float MinWidth = 0.f,
		const TAttribute<FText>& KeyHint = TAttribute<FText>()) const;
	/** Selo pequeno com a tecla ("B", "F10", "3"); some quando o texto é vazio. */
	TSharedRef<SWidget> KeyBadge(const TAttribute<FText>& Key) const;
	/** A primeira tecla da ação, curta para caber no selo; vazio se for do mouse ou não tiver tecla. */
	FText KeyHint(EQuadraAction InAction) const;
	/** Linha fina de 1 px, a divisória da prancheta. */
	TSharedRef<SWidget> Rule() const;
	/** "‹ valor ›" para opções que andam de passo em passo; Blocked não vazio trava e diz por quê. */
	TSharedRef<SWidget> StepperRow(const TAttribute<FText>& InLabel, TFunction<FText()> Value, TFunction<void(int32)> Change,
		TFunction<FText()> Blocked, float LabelWidth, float ValueWidth) const;
	/**
	 * Botão de ícone com rótulo embaixo (barra de categorias e submenu). Detail é
	 * a segunda linha em mono (custo ou requisito); Locked apaga o botão inteiro.
	 */
	/**
	 * MaxWidth > 0 prende a largura (a barra no monitor em pé divide o espaço por igual; o rótulo quebra em
	 * duas linhas); 0 deixa crescer até 1,6x com o rótulo. bIconOnly esconde o rótulo e põe o nome na dica.
	 */
	TSharedRef<SWidget> IconButton(const FString& Icon, const TAttribute<FText>& Label, const TAttribute<FText>& Detail, TFunction<void()> OnClick,
		TFunction<bool()> IsActive, TFunction<bool()> IsLocked, float Width, const TAttribute<FText>& KeyHint = TAttribute<FText>(),
		float MaxWidth = 0.f, bool bIconOnly = false) const;
	/** Ícone desenhado pelo Ferramentas/desenhar_icones_jogo.py; nulo se o arquivo não existe. */
	const FSlateBrush* Icon(const FString& Id) const;
	/** Arte do menu (Content/Quadra/Arte/<nome>.png, do Ferramentas/gerar_arte_menu.ps1) no tamanho dela; nulo se não existe. */
	const FSlateBrush* Art(const FString& Name) const;
	/** Degradê da cor do painel, cheio à esquerda e sumindo à direita: segura o texto do menu em cima da arte. */
	const FSlateBrush* Scrim() const;
	/** A marca do jogo: quatro quarteirões de cantos redondos, um aceso. Size é o lado do quadrado inteiro. */
	TSharedRef<SWidget> Logo(float Size) const;
	/** As linhas do painel de gráficos (F10 e aba Gráficos das configurações). */
	TSharedRef<SWidget> GraphicsRows(float LabelWidth, float ValueWidth) const;

	const FSlateBrush* Solid() const { return &SolidBrush; }
	const FSlateBrush* Rounded() const { return &BarBrush; }
	/** Pincel de painel com outro fundo (o mesmo raio e a mesma borda). */
	const FSlateBrush* PanelBrushOf() const { return &PanelBrush; }
	const FEditableTextBoxStyle& TextBoxStyle() const { return FieldStyle; }
	const FScrollBarStyle& ScrollStyle() const { return ScrollBar; }

	/** Som de clique (respeita o volume da interface). */
	void Click() const;

	TWeakObjectPtr<UQuadraCitySubsystem> City;

private:
	void Init(UQuadraCitySubsystem* InCity);

	FSlateRoundedBoxBrush PanelBrush = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
	FSlateRoundedBoxBrush NormalBrush = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
	FSlateRoundedBoxBrush HoverBrush = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
	FSlateRoundedBoxBrush PressedBrush = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
	FSlateRoundedBoxBrush ActiveBrush = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
	FSlateRoundedBoxBrush PrimaryBrush = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
	FSlateRoundedBoxBrush PrimaryHoverBrush = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
	FSlateRoundedBoxBrush DisabledBrush = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
	FSlateRoundedBoxBrush QuietHoverBrush = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
	FSlateRoundedBoxBrush FieldBrush = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
	FSlateRoundedBoxBrush FieldFocusBrush = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
	FSlateRoundedBoxBrush BarBrush = FSlateRoundedBoxBrush(FLinearColor::White, 2.f);
	FSlateRoundedBoxBrush BadgeBrush = FSlateRoundedBoxBrush(FLinearColor::White, 6.f);
	FSlateRoundedBoxBrush TileBrush = FSlateRoundedBoxBrush(FLinearColor::White, 6.f);
	mutable TSharedPtr<FSlateImageBrush> ScrimBrush;
	FSlateRoundedBoxBrush IconNormalBrush = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
	FSlateRoundedBoxBrush IconHoverBrush = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
	FSlateRoundedBoxBrush IconActiveBrush = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
	FSlateRoundedBoxBrush IconDisabledBrush = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
	FSlateColorBrush SolidBrush = FSlateColorBrush(FLinearColor::White);
	FSlateNoResource NoBrush;
	mutable TMap<FString, TSharedPtr<FSlateImageBrush>> Icons;
	/** As texturas dos ícones ficam vivas enquanto este objeto existir (o coletor de lixo não as vê de outro jeito). */
	mutable TArray<TStrongObjectPtr<class UTexture2D>> IconTextures;
	FButtonStyle BareButton;
	FEditableTextBoxStyle FieldStyle;
	FScrollBarStyle ScrollBar;
};
