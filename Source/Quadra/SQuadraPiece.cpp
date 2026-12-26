#include "SQuadraPiece.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/ArrangedChildren.h"
#include "Layout/LayoutUtils.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

void SQuadraPiece::Construct(const FArguments& InArgs)
{
	Look = InArgs._Look;
	Rest = InArgs._Rest;
	Lift = InArgs._Lift;
	bShadow = InArgs._Shadow;
	const float Radius = InArgs._Radius;
	Brush = FSlateRoundedBoxBrush(FLinearColor::White, Radius);
	ShadowBrush = FSlateRoundedBoxBrush(FLinearColor::White, Radius + 8.f);
	// Dark ring with a light halo outside: reads on the white boards and on the city at night.
	RingBrush = FSlateRoundedBoxBrush(FLinearColor::Transparent, Radius + 5.f, InArgs._FocusColor, 4.f);
	HaloBrush = FSlateRoundedBoxBrush(FLinearColor::Transparent, Radius + 7.f, FLinearColor::White, 2.f);
	ChildSlot
	.HAlign(InArgs._HAlign)
	.VAlign(InArgs._VAlign)
	.Padding(FMargin(InArgs._Padding.Left, InArgs._Padding.Top + Lift, InArgs._Padding.Right, InArgs._Padding.Bottom + Rest))
	[
		InArgs._Content.Widget
	];
}

void SQuadraPiece::OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const
{
	const EVisibility ChildVisibility = ChildSlot.GetWidget()->GetVisibility();
	if (!ArrangedChildren.Accepts(ChildVisibility))
	{
		return;
	}
	const FMargin Padding = ChildSlot.GetPadding();
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const AlignmentArrangeResult X = AlignChild<Orient_Horizontal>(GSlateFlowDirection, Size.X, ChildSlot, Padding);
	const AlignmentArrangeResult Y = AlignChild<Orient_Vertical>(Size.Y, ChildSlot, Padding);
	const float Raise = Look ? Look().Height - Rest : 0.f;
	ArrangedChildren.AddWidget(ChildVisibility, AllottedGeometry.MakeChild(ChildSlot.GetWidget(),
		FVector2D(X.Offset, Y.Offset - Raise), FVector2D(X.Size, Y.Size)));
}

int32 SQuadraPiece::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FQuadraPieceLook L = Look ? Look() : FQuadraPieceLook();
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	const float FaceTop = Lift + Rest - L.Height;
	const float FaceBottom = Size.Y - L.Height;
	auto Box = [&](float Left, float Top, float Right, float Bottom, const FSlateBrush& InBrush, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(FVector2f(Right - Left, Bottom - Top), FSlateLayoutTransform(FVector2f(Left, Top))),
			&InBrush, ESlateDrawEffect::None, Color);
		++LayerId;
	};
	if (bShadow)
	{
		// Many faint layers instead of a few: with three, each edge could be seen.
		constexpr int32 Layers = 10;
		for (int32 i = Layers; i >= 1; --i)
		{
			const float Grow = i * 1.6f;
			Box(-Grow + 3.f, FaceTop + 9.f, Size.X + Grow - 3.f, Size.Y + 3.f + Grow, ShadowBrush, FLinearColor(0.f, 0.005f, 0.01f, 0.012f + 0.004f * (Layers - i)));
		}
	}
	if (L.Height > 0.f)
	{
		Box(0.f, FaceTop, Size.X, Size.Y, Brush, L.Line);
		Box(0.f, FaceTop, Size.X, Size.Y - 1.5f, Brush, L.Side);
		Box(0.f, FaceTop, Size.X, FaceBottom + 1.f, Brush, L.Line);
	}
	Box(0.f, FaceTop, Size.X, FaceBottom, Brush, L.Face);
	if (L.bFocused)
	{
		Box(-8.f, FaceTop - 8.f, Size.X + 8.f, Size.Y + 8.f, HaloBrush, FLinearColor::Transparent);
		Box(-6.f, FaceTop - 6.f, Size.X + 6.f, Size.Y + 6.f, RingBrush, FLinearColor::Transparent);
	}
	return SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
}

void SQuadraSkyline::Construct(const FArguments& InArgs)
{
	Zones = InArgs._Zones;
	Ground = InArgs._Ground;
	Step = InArgs._Step;
	Above = InArgs._Above;
	Below = InArgs._Below;
}

int32 SQuadraSkyline::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FSlateResourceHandle Resource = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*White);
	const FSlateRenderTransform& Transform = AllottedGeometry.ToPaintGeometry().GetAccumulatedRenderTransform();
	// Convex outline as a fan, plus an antialiased line around it.
	auto Fill = [&](const TArray<FVector2f>& Points, const FLinearColor& Color)
	{
		TArray<FSlateVertex> Vertices;
		TArray<SlateIndex> Indices;
		for (const FVector2f& P : Points)
		{
			Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, P, FVector2f(0.5f, 0.5f), Color.ToFColor(true)));
		}
		for (int32 i = 2; i < Points.Num(); ++i)
		{
			Indices.Append({ static_cast<SlateIndex>(0), static_cast<SlateIndex>(i - 1), static_cast<SlateIndex>(i) });
		}
		FSlateDrawElement::MakeCustomVerts(OutDrawElements, LayerId, Resource, Vertices, Indices, nullptr, 0, 0);
		TArray<FVector2f> Outline = Points;
		Outline.Add(Points[0]);
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), Outline, ESlateDrawEffect::None, Color, true, 1.f);
	};
	const float Width = Step * 0.7f;
	const float Base = Above;
	for (int32 i = 0; i < Zones.Num(); ++i)
	{
		const float X = i * Step + (Step - Width) * 0.5f;
		const double Demand = Zones[i].Demand ? FMath::Clamp(Zones[i].Demand(), -1.0, 1.0) : 0.0;
		const FLinearColor& Color = Zones[i].Color;
		if (Demand >= 0.0)
		{
			// Always a low foundation, so zero demand still reads as an empty lot.
			const float H = 3.f + static_cast<float>(Demand) * (Above - 5.f);
			const float Top = Base - H;
			const float Roof = FMath::Min(H * 0.45f, 14.f);
			switch (Zones[i].Shape)
			{
			case 0:
				Fill({ { X, Base }, { X, Top + Roof }, { X + Width * 0.5f, Top }, { X + Width, Top + Roof }, { X + Width, Base } }, Color);
				break;
			case 1:
				Fill({ { X, Base }, { X, Top }, { X + Width, Top }, { X + Width, Base } }, Color);
				Fill({ { X - 3.f, Top }, { X + Width + 3.f, Top }, { X + Width + 3.f, Top + FMath::Min(6.f, H) }, { X - 3.f, Top + FMath::Min(6.f, H) } }, Color);
				break;
			case 2:
				// Saw roof and a chimney.
				Fill({ { X, Base }, { X, Top + Roof }, { X + Width, Top + Roof }, { X + Width, Base } }, Color);
				Fill({ { X, Top + Roof }, { X + Width * 0.33f, Top + Roof * 0.35f }, { X + Width * 0.33f, Top + Roof } }, Color);
				Fill({ { X + Width * 0.33f, Top + Roof }, { X + Width * 0.66f, Top + Roof * 0.35f }, { X + Width * 0.66f, Top + Roof } }, Color);
				Fill({ { X + Width * 0.76f, Top }, { X + Width, Top }, { X + Width, Top + Roof }, { X + Width * 0.76f, Top + Roof } }, Color);
				break;
			default:
				Fill({ { X + Width * 0.18f, Base }, { X + Width * 0.18f, Top }, { X + Width * 0.82f, Top }, { X + Width * 0.82f, Base } }, Color);
				break;
			}
		}
		else
		{
			const float Depth = FMath::Max(4.f, static_cast<float>(-Demand) * (Below - 3.f));
			auto Dashes = [&](FVector2f A, FVector2f B)
			{
				const float Length = (B - A).Size();
				const FVector2f Dir = (B - A) / FMath::Max(1.f, Length);
				for (float D = 0.f; D < Length; D += 9.f)
				{
					const TArray<FVector2f> Dash = { A + Dir * D, A + Dir * FMath::Min(D + 5.f, Length) };
					FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), Dash, ESlateDrawEffect::None, Color, true, 3.f);
				}
			};
			Dashes({ X, Base }, { X, Base + Depth });
			Dashes({ X, Base + Depth }, { X + Width, Base + Depth });
			Dashes({ X + Width, Base + Depth }, { X + Width, Base });
		}
	}
	const TArray<FVector2f> Street = { { 0.f, Base + 1.f }, { Zones.Num() * Step, Base + 1.f } };
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(), Street, ESlateDrawEffect::None, Ground, true, 3.f);
	return LayerId + 1;
}
