#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

/** Uma linha do gráfico: os valores em ordem e a cor dela. */
struct FQuadraChartSeries
{
	TArray<float> Values;
	FLinearColor Color = FLinearColor::White;
};

/**
 * Gráfico de linhas do histórico (ciclo 15), desenhado direto no Slate. Pede as séries a cada quadro; a faixa
 * vertical é a dos valores (ou a fixa, se dada), e uma linha fina marca o zero quando ele cabe.
 */
class SQuadraChart final : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SQuadraChart) : _Height(64.f), _Thickness(2.f) {}
		SLATE_ARGUMENT(TFunction<void(TArray<FQuadraChartSeries>&)>, Series)
		/** Faixa fixa (Min < Max); senão, a dos valores, sempre com o zero dentro. */
		SLATE_ARGUMENT(TOptional<FVector2D>, Range)
		SLATE_ARGUMENT(float, Height)
		SLATE_ARGUMENT(float, Thickness)
		SLATE_ARGUMENT(FLinearColor, GridColor)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(120.f, Height); }

private:
	TFunction<void(TArray<FQuadraChartSeries>&)> Series;
	TOptional<FVector2D> Range;
	float Height = 64.f;
	float Thickness = 2.f;
	FLinearColor GridColor = FLinearColor(1.f, 1.f, 1.f, 0.15f);
};
