#include "QuadraUi.h"
#include "QuadraCitySubsystem.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "HAL/FileManager.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"

TSharedRef<FQuadraUi> FQuadraUi::Create(UQuadraCitySubsystem* City)
{
	TSharedRef<FQuadraUi> Ui = MakeShared<FQuadraUi>();
	Ui->Init(City);
	return Ui;
}

void FQuadraUi::Init(UQuadraCitySubsystem* InCity)
{
	City = InCity;
	if (InCity && InCity->GetDataErrors().Num() == 0)
	{
		const FQuadraVisualConfig& V = InCity->GetPresentation().Visual;
		Paper = V.HudPaper;
		ButtonFill = V.HudButton;
		PaperDark = V.HudPaperDark;
		Border = V.HudBorder;
		Text = V.HudText;
		Dim = V.HudDim;
		Label = V.HudLabel;
		Action = V.HudAction;
		ActionFill = V.HudActionFill;
		Error = V.HudError;
		Success = V.HudSuccess;
		Veil = V.HudVeil;
		TitleSize = V.HudTitleSize;
		FontSize = V.HudFontSize;
		SmallSize = V.HudSmallSize;
		LabelSize = V.HudLabelSize;
	}
	else
	{
		// Sem visual.json válido o HUD ainda precisa mostrar o erro.
		Paper = ButtonFill = FLinearColor(0.9f, 0.88f, 0.82f, 0.95f);
		PaperDark = FLinearColor(0.78f, 0.75f, 0.68f);
		Border = FLinearColor(0.f, 0.f, 0.f, 0.2f);
		Text = FLinearColor(0.012f, 0.016f, 0.02f);
		Dim = Label = FLinearColor(0.11f, 0.13f, 0.15f);
		Action = FLinearColor(0.014f, 0.11f, 0.42f);
		ActionFill = FLinearColor(0.72f, 0.79f, 0.89f);
		Error = FLinearColor(0.45f, 0.02f, 0.01f);
		Success = FLinearColor(0.03f, 0.21f, 0.08f);
		Veil = FLinearColor(0.f, 0.f, 0.f, 0.45f);
	}

	constexpr float Radius = 3.f;
	constexpr float Line = 1.f;
	PanelBrush = FSlateRoundedBoxBrush(Paper, Radius, Border, Line);
	NormalBrush = FSlateRoundedBoxBrush(ButtonFill, Radius, Border, Line);
	HoverBrush = FSlateRoundedBoxBrush(PaperDark, Radius, Dim, Line);
	PressedBrush = FSlateRoundedBoxBrush(PaperDark * 0.92f, Radius, Text, Line);
	ActiveBrush = FSlateRoundedBoxBrush(ActionFill, Radius, Action, Line);
	PrimaryBrush = FSlateRoundedBoxBrush(Action, Radius, Action, Line);
	PrimaryHoverBrush = FSlateRoundedBoxBrush(Action * 0.82f, Radius, Action * 0.82f, Line);
	DisabledBrush = FSlateRoundedBoxBrush(ButtonFill.CopyWithNewOpacity(ButtonFill.A * 0.5f), Radius, Border.CopyWithNewOpacity(Border.A * 0.6f), Line);
	QuietHoverBrush = FSlateRoundedBoxBrush(PaperDark, Radius);
	FieldBrush = FSlateRoundedBoxBrush(FLinearColor::White, Radius, Border, Line);
	FieldFocusBrush = FSlateRoundedBoxBrush(FLinearColor::White, Radius, Action, Line);
	BarBrush = FSlateRoundedBoxBrush(FLinearColor::White, 2.f);

	BareButton = FButtonStyle()
		.SetNormal(NoBrush).SetHovered(NoBrush).SetPressed(NoBrush).SetDisabled(NoBrush)
		.SetNormalPadding(FMargin(0.f)).SetPressedPadding(FMargin(0.f));

	FieldStyle = FEditableTextBoxStyle()
		.SetBackgroundImageNormal(FieldBrush)
		.SetBackgroundImageHovered(FieldBrush)
		.SetBackgroundImageFocused(FieldFocusBrush)
		.SetBackgroundImageReadOnly(FieldBrush)
		.SetPadding(FMargin(S2, S1 + 2.f))
		.SetFont(Font(false, FontSize))
		.SetForegroundColor(FSlateColor(Text));

	FSlateRoundedBoxBrush Thumb(Dim.CopyWithNewOpacity(0.45f), 3.f);
	FSlateRoundedBoxBrush ThumbHover(Dim.CopyWithNewOpacity(0.7f), 3.f);
	ScrollBar = FScrollBarStyle()
		.SetVerticalBackgroundImage(NoBrush).SetHorizontalBackgroundImage(NoBrush)
		.SetVerticalTopSlotImage(NoBrush).SetVerticalBottomSlotImage(NoBrush)
		.SetHorizontalTopSlotImage(NoBrush).SetHorizontalBottomSlotImage(NoBrush)
		.SetNormalThumbImage(Thumb).SetHoveredThumbImage(ThumbHover).SetDraggedThumbImage(ThumbHover)
		.SetThickness(6.f);
}

FSlateFontInfo FQuadraUi::Font(bool bBold, int32 Size) const
{
	return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", FMath::Max(8, Size));
}

FSlateFontInfo FQuadraUi::Mono(int32 Size) const
{
	return FCoreStyle::GetDefaultFontStyle("Mono", FMath::Max(8, Size));
}

void FQuadraUi::Click() const
{
	if (City.IsValid())
	{
		City->PlaySound(EQuadraSound::Click);
	}
}

TSharedRef<SWidget> FQuadraUi::Panel(const TSharedRef<SWidget>& Content, const FMargin& Padding) const
{
	return SNew(SBorder).BorderImage(&PanelBrush).Padding(Padding)[Content];
}

TSharedRef<SWidget> FQuadraUi::TextBlock(const TAttribute<FText>& InText, int32 Size, bool bBold, const TAttribute<FSlateColor>& Color, float WrapAt) const
{
	return SNew(STextBlock).Text(InText).Font(Font(bBold, Size)).ColorAndOpacity(Color).WrapTextAt(WrapAt);
}

TSharedRef<SWidget> FQuadraUi::Title(const FText& InText) const
{
	return TextBlock(InText, TitleSize, true, FSlateColor(Text));
}

TSharedRef<SWidget> FQuadraUi::Caption(const FText& InText) const
{
	return SNew(STextBlock).Text(InText.ToUpper()).Font(Mono(LabelSize)).ColorAndOpacity(FSlateColor(Label));
}

const FSlateBrush* FQuadraUi::Icon(const FString& Id) const
{
	if (const TSharedPtr<FSlateImageBrush>* Found = Icons.Find(Id))
	{
		return Found->Get();
	}
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Quadra/Icones"), Id + TEXT(".png")));
	TSharedPtr<FSlateImageBrush> Brush;
	// O PNG vira textura em tempo de jogo: o ícone não precisa de asset importado no Content.
	if (UTexture2D* Texture = IFileManager::Get().FileExists(*Path) ? FImageUtils::ImportFileAsTexture2D(Path) : nullptr)
	{
		IconTextures.Emplace(Texture);
		Brush = MakeShared<FSlateImageBrush>(Texture, FVector2D(32.0, 32.0));
	}
	Icons.Add(Id, Brush);
	return Brush.Get();
}

TSharedRef<SWidget> FQuadraUi::IconButton(const FString& InIcon, const TAttribute<FText>& InLabel, const TAttribute<FText>& Detail, TFunction<void()> OnClick,
	TFunction<bool()> IsActive, TFunction<bool()> IsLocked, float Width) const
{
	TSharedRef<const FQuadraUi> Self = AsShared();
	auto Locked = [IsLocked]() { return IsLocked && IsLocked(); };
	auto Active = [IsActive]() { return IsActive && IsActive(); };
	TSharedPtr<SButton> Button;
	TSharedRef<SWidget> Result = SAssignNew(Button, SButton)
		.ButtonStyle(&BareButton)
		.IsFocusable(false)
		.OnClicked_Lambda([Self, OnClick, Locked]()
		{
			if (Locked())
			{
				Self->City.IsValid() ? Self->City->PlaySound(EQuadraSound::Refused) : void();
				return FReply::Handled();
			}
			Self->Click();
			OnClick();
			return FReply::Handled();
		});
	TWeakPtr<SButton> Weak = Button;
	const FSlateBrush* IconBrush = Icon(InIcon);
	auto InkColor = [Self, Active, Locked]() { return FSlateColor(Locked() ? Self->Label : Active() ? Self->Action : Self->Text); };
	Button->SetContent(
		SNew(SBorder)
		.Padding(FMargin(S2, S2, S2, S1 + 2.f))
		.BorderImage_Lambda([Self, Weak, Active, Locked]() -> const FSlateBrush*
		{
			const TSharedPtr<SButton> B = Weak.Pin();
			if (Active())
			{
				return &Self->ActiveBrush;
			}
			if (Locked())
			{
				return &Self->DisabledBrush;
			}
			return B.IsValid() && (B->IsHovered() || B->IsPressed()) ? &Self->HoverBrush : &Self->NormalBrush;
		})
		[
			// Cresce com o rótulo (alemão e russo têm palavras longas) até 1,6x; dali em diante quebra linha.
			SNew(SBox).MinDesiredWidth(Width - S2 * 2.f).MaxDesiredWidth((Width - S2 * 2.f) * 1.6f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(SBox).WidthOverride(32.f).HeightOverride(32.f)
					.Visibility(IconBrush ? EVisibility::Visible : EVisibility::Collapsed)
					[
						SNew(SImage).Image(IconBrush).ColorAndOpacity_Lambda(InkColor)
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, S1, 0.f, 0.f)
				[
					SNew(STextBlock).Text(InLabel).Font(Font(false, SmallSize)).Justification(ETextJustify::Center)
					.AutoWrapText(true).ColorAndOpacity_Lambda(InkColor)
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock).Text(Detail).Font(Mono(LabelSize)).Justification(ETextJustify::Center)
					.AutoWrapText(true).ColorAndOpacity(FSlateColor(Label))
					.Visibility_Lambda([Detail]() { return Detail.Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
				]
			]
		]);
	return Result;
}

TSharedRef<SWidget> FQuadraUi::Rule() const
{
	return SNew(SBox).HeightOverride(1.f)[SNew(SImage).Image(&SolidBrush).ColorAndOpacity(FSlateColor(Border))];
}

TSharedRef<SWidget> FQuadraUi::Button(const TAttribute<FText>& InLabel, TFunction<void()> OnClick, TFunction<bool()> IsActive,
	EQuadraButton Kind, const TAttribute<bool>& Enabled, float MinWidth) const
{
	TSharedRef<const FQuadraUi> Self = AsShared();
	TSharedPtr<SButton> Button;
	TSharedRef<SWidget> Result = SAssignNew(Button, SButton)
		.ButtonStyle(&BareButton)
		.IsFocusable(false)
		.IsEnabled(Enabled)
		.OnClicked_Lambda([Self, OnClick]() { Self->Click(); OnClick(); return FReply::Handled(); });
	TWeakPtr<SButton> Weak = Button;
	auto Active = [IsActive]() { return IsActive && IsActive(); };
	Button->SetContent(
		SNew(SBorder)
		.Padding(FMargin(S3, S1 + 2.f))
		.BorderImage_Lambda([Self, Weak, Active, Kind]() -> const FSlateBrush*
		{
			const TSharedPtr<SButton> B = Weak.Pin();
			const bool bEnabled = !B.IsValid() || B->IsEnabled();
			const bool bHover = B.IsValid() && B->IsHovered();
			const bool bPressed = B.IsValid() && B->IsPressed();
			if (!bEnabled)
			{
				if (Kind == EQuadraButton::Quiet)
				{
					return &Self->NoBrush;
				}
				return &Self->DisabledBrush;
			}
			if (Active())
			{
				return &Self->ActiveBrush;
			}
			switch (Kind)
			{
			case EQuadraButton::Primary: return bHover || bPressed ? &Self->PrimaryHoverBrush : &Self->PrimaryBrush;
			case EQuadraButton::Quiet:
				if (bHover || bPressed)
				{
					return &Self->QuietHoverBrush;
				}
				return &Self->NoBrush;
			default: return bPressed ? &Self->PressedBrush : bHover ? &Self->HoverBrush : &Self->NormalBrush;
			}
		})
		.HAlign(HAlign_Center)
		[
			SNew(SBox).MinDesiredWidth(MinWidth > 0.f ? MinWidth - S3 * 2.f : 0.f).HAlign(HAlign_Center)
			[
				SNew(STextBlock)
				.Text(InLabel)
				.Font(Font(Kind == EQuadraButton::Primary, FontSize - 1))
				.ColorAndOpacity_Lambda([Self, Weak, Active, Kind]()
				{
					const TSharedPtr<SButton> B = Weak.Pin();
					if (B.IsValid() && !B->IsEnabled())
					{
						return FSlateColor(Self->Label);
					}
					if (Active())
					{
						return FSlateColor(Self->Action);
					}
					return FSlateColor(Kind == EQuadraButton::Primary ? FLinearColor::White : Kind == EQuadraButton::Quiet ? Self->Action : Self->Text);
				})
			]
		]);
	return Result;
}

TSharedRef<SWidget> FQuadraUi::StepperRow(const TAttribute<FText>& InLabel, TFunction<FText()> Value, TFunction<void(int32)> Change,
	TFunction<FText()> Blocked, float LabelWidth, float ValueWidth) const
{
	TSharedRef<const FQuadraUi> Self = AsShared();
	auto IsFree = [Blocked]() { return !Blocked || Blocked().IsEmpty(); };
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(LabelWidth)
				[
					TextBlock(InLabel, SmallSize, false, FSlateColor(Dim), LabelWidth - S2)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth()[Button(FText::AsCultureInvariant(TEXT("‹")), [Change]() { Change(-1); }, nullptr, EQuadraButton::Normal, TAttribute<bool>::CreateLambda(IsFree), 32.f)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(ValueWidth).HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Text_Lambda([Value]() { return Value(); })
					.Font(Font(true, SmallSize))
					.ColorAndOpacity_Lambda([Self, IsFree]() { return FSlateColor(IsFree() ? Self->Text : Self->Label); })
				]
			]
			+ SHorizontalBox::Slot().AutoWidth()[Button(FText::AsCultureInvariant(TEXT("›")), [Change]() { Change(1); }, nullptr, EQuadraButton::Normal, TAttribute<bool>::CreateLambda(IsFree), 32.f)]
		]
		// Por que a opção está travada nesta máquina (sem RTX 40, sem plugin, sem TSR...).
		+ SVerticalBox::Slot().AutoHeight().Padding(LabelWidth, S1 * 0.5f, 0.f, 0.f)
		[
			SNew(STextBlock)
			.Visibility_Lambda([IsFree]() { return IsFree() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			.Text_Lambda([Blocked]() { return Blocked ? Blocked() : FText::GetEmpty(); })
			.Font(Mono(LabelSize))
			.ColorAndOpacity(FSlateColor(Label))
			.WrapTextAt(ValueWidth + 64.f)
		];
}

TSharedRef<SWidget> FQuadraUi::GraphicsRows(float LabelWidth, float ValueWidth) const
{
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	if (!City.IsValid() || !City->IsReady())
	{
		return Rows;
	}
	TWeakObjectPtr<UQuadraCitySubsystem> WeakCity = City;
	for (int32 i = 0; i < QuadraGraphicsOptionCount; ++i)
	{
		const EQuadraGraphicsOption Option = static_cast<EQuadraGraphicsOption>(i);
		Rows->AddSlot().AutoHeight().Padding(0.f, i > 0 ? S1 : 0.f, 0.f, 0.f)
		[
			StepperRow(City->GetGraphics().GetLabel(Option),
				[WeakCity, Option]() { return WeakCity.IsValid() ? WeakCity->GetGraphics().GetValue(Option) : FText::GetEmpty(); },
				[WeakCity, Option](int32 Delta) { if (WeakCity.IsValid() && WeakCity->IsReady()) { WeakCity->GetGraphics().Step(Option, Delta); } },
				[WeakCity, Option]() { return WeakCity.IsValid() ? WeakCity->GetGraphics().GetBlockedReason(Option) : FText::GetEmpty(); },
				LabelWidth, ValueWidth)
		];
	}
	return Rows;
}
