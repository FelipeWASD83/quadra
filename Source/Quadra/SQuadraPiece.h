#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Widgets/SCompoundWidget.h"

/** How one piece of the scale model looks right now. */
struct FQuadraPieceLook
{
	FLinearColor Face = FLinearColor::White;
	FLinearColor Side = FLinearColor::Gray;
	/** Hairline between the face and the side, and under the side. */
	FLinearColor Line = FLinearColor::Black;
	/** Height of the piece above the board: hover raises, press sinks. 0 to Room top + bottom. */
	float Height = 5.f;
	bool bFocused = false;
};

/**
 * A piece cut from foam board: a flat face and the side showing below it. Buttons, plates and tiles are all this
 * widget; what changes is the look. The ground stays still and the face (with the content) moves with the height.
 */
class SQuadraPiece : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SQuadraPiece)
		: _Rest(5.f), _Lift(4.f), _Radius(3.f), _Shadow(false), _HAlign(HAlign_Fill), _VAlign(VAlign_Fill)
	{}
		SLATE_ARGUMENT(TFunction<FQuadraPieceLook()>, Look)
		/** Height at rest, and how much taller it can get: both reserve room so nothing around it moves. */
		SLATE_ARGUMENT(float, Rest)
		SLATE_ARGUMENT(float, Lift)
		SLATE_ARGUMENT(float, Radius)
		/** Soft shadow for pieces lying directly on the city. */
		SLATE_ARGUMENT(bool, Shadow)
		SLATE_ARGUMENT(FMargin, Padding)
		SLATE_ARGUMENT(FLinearColor, FocusColor)
		SLATE_ARGUMENT(EHorizontalAlignment, HAlign)
		SLATE_ARGUMENT(EVerticalAlignment, VAlign)
		SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	TFunction<FQuadraPieceLook()> Look;
	float Rest = 5.f;
	float Lift = 4.f;
	bool bShadow = false;
	FSlateRoundedBoxBrush Brush = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
	FSlateRoundedBoxBrush ShadowBrush = FSlateRoundedBoxBrush(FLinearColor::White, 10.f);
	FSlateRoundedBoxBrush RingBrush = FSlateRoundedBoxBrush(FLinearColor::Transparent, 7.f);
	FSlateRoundedBoxBrush HaloBrush = FSlateRoundedBoxBrush(FLinearColor::Transparent, 7.f);
};

/** The demand of the zones as four little buildings that grow; a dashed pit when there is too much of one. */
class SQuadraSkyline : public SLeafWidget
{
public:
	struct FZone
	{
		FLinearColor Color;
		/** 0 house, 1 shop, 2 factory, 3 offices. */
		int32 Shape = 0;
		TFunction<double()> Demand;
	};

	SLATE_BEGIN_ARGS(SQuadraSkyline) : _Step(60.f), _Above(44.f), _Below(20.f) {}
		SLATE_ARGUMENT(TArray<FZone>, Zones)
		SLATE_ARGUMENT(FLinearColor, Ground)
		SLATE_ARGUMENT(float, Step)
		SLATE_ARGUMENT(float, Above)
		SLATE_ARGUMENT(float, Below)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(Zones.Num() * Step, Above + Below); }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	TArray<FZone> Zones;
	FLinearColor Ground;
	float Step = 60.f;
	float Above = 44.f;
	float Below = 20.f;
};
