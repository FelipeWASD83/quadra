#include "SQuadraChart.h"
#include "Rendering/DrawElements.h"

void SQuadraChart::Construct(const FArguments& InArgs)
{
	Series = InArgs._Series;
	Range = InArgs._Range;
	Height = InArgs._Height;
	Thickness = InArgs._Thickness;
	GridColor = InArgs._GridColor;
}

int32 SQuadraChart::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	// Moldura: a base e o topo, finos.
	const TArray<FVector2D> Bottom = { FVector2D(0.f, Size.Y - 0.5f), FVector2D(Size.X, Size.Y - 0.5f) };
	const TArray<FVector2D> Top = { FVector2D(0.f, 0.5f), FVector2D(Size.X, 0.5f) };
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), Bottom, ESlateDrawEffect::None, GridColor, true, 1.f);
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), Top, ESlateDrawEffect::None, GridColor, true, 1.f);
	if (!Series)
	{
		return LayerId;
	}
	TArray<FQuadraChartSeries> Lines;
	Series(Lines);
	float Min = 0.f, Max = 0.f;
	int32 Count = 0;
	if (Range.IsSet() && Range->X < Range->Y)
	{
		Min = Range->X;
		Max = Range->Y;
	}
	else
	{
		for (const FQuadraChartSeries& Line : Lines)
		{
			for (const float V : Line.Values)
			{
				Min = FMath::Min(Min, V);
				Max = FMath::Max(Max, V);
			}
		}
		Max = Max > Min ? Max : Min + 1.f;
	}
	for (const FQuadraChartSeries& Line : Lines)
	{
		Count = FMath::Max(Count, Line.Values.Num());
	}
	const float Span = Max - Min;
	auto Y = [&](float V) { return Size.Y - 1.f - (FMath::Clamp(V, Min, Max) - Min) / Span * (Size.Y - 2.f); };
	if (Min < 0.f && Max > 0.f)
	{
		const TArray<FVector2D> Zero = { FVector2D(0.f, Y(0.f)), FVector2D(Size.X, Y(0.f)) };
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), Zero, ESlateDrawEffect::None, GridColor, true, 1.f);
	}
	for (const FQuadraChartSeries& Line : Lines)
	{
		if (Line.Values.Num() < 2)
		{
			continue;
		}
		TArray<FVector2D> Points;
		Points.Reserve(Line.Values.Num());
		const float Step = Size.X / FMath::Max(1, Count - 1);
		// Série mais curta encosta na direita (os meses mais novos ficam alinhados).
		const int32 Offset = Count - Line.Values.Num();
		for (int32 i = 0; i < Line.Values.Num(); ++i)
		{
			Points.Add(FVector2D((i + Offset) * Step, Y(Line.Values[i])));
		}
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Line.Color, true, Thickness);
	}
	return LayerId + 1;
}
