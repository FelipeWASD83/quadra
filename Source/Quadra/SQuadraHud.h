#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class AQuadraPlayerController;
class FQuadraUi;
class UQuadraCitySubsystem;

/**
 * HUD em Slate puro (UMG precisaria de Widget Blueprint). Painéis de papel
 * presos nos cantos: caixa e população em cima à esquerda, data e velocidade
 * em cima à direita, ferramentas embaixo no centro, régua de escala embaixo à
 * esquerda. No ultrawide os cantos ficam nos cantos e o meio da tela fica livre
 * para a cidade.
 */
class SQuadraHud : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SQuadraHud) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UQuadraCitySubsystem>, City)
		SLATE_ARGUMENT(TWeakObjectPtr<AQuadraPlayerController>, Controller)
		SLATE_ARGUMENT(TSharedPtr<FQuadraUi>, Ui)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

	/** Régua de escala: comprimento em metros e largura na tela (unidades do Slate). Para o roteiro de teste. */
	double GetRulerMeters() const { return RulerMeters; }

private:
	TSharedRef<SWidget> MakeSpeedButtons();
	TSharedRef<SWidget> MakeToolButtons();
	/** Barras R, C e I: sobem com demanda positiva, descem com negativa. */
	TSharedRef<SWidget> MakeDemandBars();
	TSharedRef<SWidget> MakeBudgetPanel();
	TSharedRef<SWidget> MakeMapLegend();
	TSharedRef<SWidget> MakeRuler();
	/** Data, velocidades, gráficos e menu. Em tela larga fica no canto direito; estreita, embaixo do caixa. */
	TSharedRef<SWidget> MakeDatePanel(bool bReady);
	void ChangeTax(int32 Zone, int32 Delta);
	void UpdateRuler();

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
	FText RulerText(int32 Part) const;

	TWeakObjectPtr<UQuadraCitySubsystem> City;
	TWeakObjectPtr<AQuadraPlayerController> Controller;
	TSharedPtr<FQuadraUi> Ui;

	TArray<FLinearColor> ZoneColors;
	mutable double SmoothedFrameSeconds = 1.0 / 60.0;
	/** Marco que o HUD já mostrou; quando a simulação passa dele, aparece o aviso. */
	mutable int32 SeenMilestone = INDEX_NONE;
	mutable double ToastUntil = 0.0;
	mutable FString ToastMessage;

	float DpiScale = 1.f;
	/** Monitor em pé: os dois painéis de cima não cabem lado a lado. */
	bool bNarrow = false;
	double RulerMeters = 0.0;
	float RulerWidth = 0.f;
};
