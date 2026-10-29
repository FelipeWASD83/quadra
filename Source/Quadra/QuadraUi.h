#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateImageBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SWidget.h"
#include "UObject/StrongObjectPtr.h"

class UQuadraCitySubsystem;

enum class EQuadraButton : uint8
{
	/** Contorno fino sobre o papel. */
	Normal,
	/** Azul cheio: a ação principal da tela (uma por tela). */
	Primary,
	/** Sem contorno, só o texto: ação secundária dentro de uma linha. */
	Quiet
};

/**
 * O sistema visual "prancheta" do HUD e dos menus: papel claro, tinta escura,
 * régua e rótulos em mono, azul só onde dá para clicar e agir. As cores e os
 * tamanhos vêm do visual.json (seção hud); os pincéis moram aqui e vivem
 * enquanto algum widget segurar este objeto.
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

	FLinearColor Paper, ButtonFill, PaperDark, Border, Text, Dim, Label, Action, ActionFill, Error, Success, Veil;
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
	TSharedRef<SWidget> Button(const TAttribute<FText>& InLabel, TFunction<void()> OnClick, TFunction<bool()> IsActive = nullptr,
		EQuadraButton Kind = EQuadraButton::Normal, const TAttribute<bool>& Enabled = true, float MinWidth = 0.f) const;
	/** Linha fina de 1 px, a divisória da prancheta. */
	TSharedRef<SWidget> Rule() const;
	/** "‹ valor ›" para opções que andam de passo em passo; Blocked não vazio trava e diz por quê. */
	TSharedRef<SWidget> StepperRow(const TAttribute<FText>& InLabel, TFunction<FText()> Value, TFunction<void(int32)> Change,
		TFunction<FText()> Blocked, float LabelWidth, float ValueWidth) const;
	/**
	 * Botão de ícone com rótulo embaixo (barra de categorias e submenu). Detail é
	 * a segunda linha em mono (custo ou requisito); Locked apaga o botão inteiro.
	 */
	TSharedRef<SWidget> IconButton(const FString& Icon, const TAttribute<FText>& Label, const TAttribute<FText>& Detail, TFunction<void()> OnClick,
		TFunction<bool()> IsActive, TFunction<bool()> IsLocked, float Width) const;
	/** Ícone desenhado pelo Ferramentas/desenhar_icones_jogo.py; nulo se o arquivo não existe. */
	const FSlateBrush* Icon(const FString& Id) const;
	/** As linhas do painel de gráficos (F10 e aba Gráficos das configurações). */
	TSharedRef<SWidget> GraphicsRows(float LabelWidth, float ValueWidth) const;

	const FSlateBrush* Solid() const { return &SolidBrush; }
	const FSlateBrush* Rounded() const { return &BarBrush; }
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
	FSlateColorBrush SolidBrush = FSlateColorBrush(FLinearColor::White);
	FSlateNoResource NoBrush;
	mutable TMap<FString, TSharedPtr<FSlateImageBrush>> Icons;
	/** As texturas dos ícones ficam vivas enquanto este objeto existir (o coletor de lixo não as vê de outro jeito). */
	mutable TArray<TStrongObjectPtr<class UTexture2D>> IconTextures;
	FButtonStyle BareButton;
	FEditableTextBoxStyle FieldStyle;
	FScrollBarStyle ScrollBar;
};
