#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SCompoundWidget.h"

class AQuadraPlayerController;
class UQuadraCitySubsystem;
struct FQuadraVisualConfig;

/**
 * HUD em Slate puro (UMG precisaria de Widget Blueprint). Painéis presos nos
 * cantos: dinheiro e população em cima à esquerda, data e velocidade em cima
 * à direita, ferramentas embaixo no centro. No ultrawide os cantos ficam nos
 * cantos e o meio da tela fica livre para a cidade.
 */
class SQuadraHud : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SQuadraHud) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UQuadraCitySubsystem>, City)
		SLATE_ARGUMENT(TWeakObjectPtr<AQuadraPlayerController>, Controller)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TSharedRef<SWidget> MakePanel(const TSharedRef<SWidget>& Content);
	TSharedRef<SWidget> MakeText(TAttribute<FText> Text, int32 SizeOffset, bool bBold, const FLinearColor& Color);
	TSharedRef<SWidget> MakeButton(const FString& Label, TFunction<bool()> IsActive, TFunction<void()> OnClick);
	TSharedRef<SWidget> MakeSpeedButtons();
	TSharedRef<SWidget> MakeToolButtons();
	/** Barras R, C e I: sobem com demanda positiva, descem com negativa. */
	TSharedRef<SWidget> MakeDemandBars();
	TSharedRef<SWidget> MakeBudgetPanel();
	TSharedRef<SWidget> MakeGraphicsPanel();
	TSharedRef<SWidget> MakeMapLegend();
	void ChangeTax(int32 Zone, int32 Delta);

	FText MoneyText() const;
	FText BudgetSummaryText() const;
	FText BankruptText() const;
	FText PopulationText() const;
	FText MilestoneText() const;
	FText MilestoneToastText() const;
	bool IsToastVisible() const;
	FText MapLegendText() const;
	FText DateText() const;
	FText ToolStatusText() const;
	FText OverlayText() const;
	FText ErrorText() const;

	TWeakObjectPtr<UQuadraCitySubsystem> City;
	TWeakObjectPtr<AQuadraPlayerController> Controller;

	FLinearColor TextColor;
	FLinearColor DimColor;
	FLinearColor HighlightColor;
	FLinearColor ErrorColor;
	FLinearColor ButtonColor;
	int32 FontSize = 15;

	FSlateRoundedBoxBrush PanelBrush = FSlateRoundedBoxBrush(FLinearColor::Black, 6.f);
	FSlateRoundedBoxBrush BarBrush = FSlateRoundedBoxBrush(FLinearColor::White, 2.f);
	TArray<FLinearColor> ZoneColors;
	FButtonStyle ButtonStyle;
	mutable double SmoothedFrameSeconds = 1.0 / 60.0;
	/** Marco que o HUD já mostrou; quando a simulação passa dele, aparece o aviso. */
	mutable int32 SeenMilestone = INDEX_NONE;
	mutable double ToastUntil = 0.0;
	mutable FString ToastMessage;
};
