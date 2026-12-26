#include "QuadraUi.h"
#include "QuadraCitySubsystem.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SGridPanel.h"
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
		ActionSolid = V.HudActionSolid;
		PanelRadius = V.HudPanelRadius;
		ButtonRadius = V.HudButtonRadius;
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
		Paper = FLinearColor(0.004f, 0.007f, 0.018f, 0.92f);
		ButtonFill = FLinearColor(0.008f, 0.016f, 0.042f);
		PaperDark = FLinearColor(0.016f, 0.034f, 0.1f);
		Border = FLinearColor(0.33f, 0.53f, 1.f, 0.16f);
		Text = FLinearColor(0.82f, 0.87f, 0.96f);
		Dim = Label = FLinearColor(0.37f, 0.45f, 0.62f);
		Action = FLinearColor(0.2f, 0.46f, 1.f);
		ActionFill = FLinearColor(0.013f, 0.047f, 0.17f);
		ActionSolid = FLinearColor(0.028f, 0.16f, 0.78f);
		Error = FLinearColor(1.f, 0.19f, 0.17f);
		Success = FLinearColor(0.11f, 0.7f, 0.33f);
		Veil = FLinearColor(0.f, 0.f, 0.f, 0.6f);
	}

	const float Radius = ButtonRadius;
	constexpr float Line = 1.f;
	const FLinearColor SoftAction = Action.CopyWithNewOpacity(0.55f);
	PanelBrush = FSlateRoundedBoxBrush(Paper, PanelRadius, Border, Line);
	NormalBrush = FSlateRoundedBoxBrush(ButtonFill, Radius, Border, Line);
	HoverBrush = FSlateRoundedBoxBrush(PaperDark, Radius, SoftAction, Line);
	PressedBrush = FSlateRoundedBoxBrush(PaperDark * 0.8f, Radius, Action, Line);
	ActiveBrush = FSlateRoundedBoxBrush(ActionFill, Radius, Action, Line);
	PrimaryBrush = FSlateRoundedBoxBrush(ActionSolid, Radius, ActionSolid, Line);
	PrimaryHoverBrush = FSlateRoundedBoxBrush(ActionSolid * 1.25f, Radius, Action, Line);
	DisabledBrush = FSlateRoundedBoxBrush(ButtonFill.CopyWithNewOpacity(ButtonFill.A * 0.5f), Radius, Border.CopyWithNewOpacity(Border.A * 0.6f), Line);
	QuietHoverBrush = FSlateRoundedBoxBrush(PaperDark, Radius);
	FieldBrush = FSlateRoundedBoxBrush(ButtonFill, Radius * 0.6f, Border, Line);
	FieldFocusBrush = FSlateRoundedBoxBrush(ButtonFill, Radius * 0.6f, Action, Line);
	BarBrush = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
	BadgeBrush = FSlateRoundedBoxBrush(Paper.CopyWithNewOpacity(1.f), 6.f, Border, Line);
	// Os botões grandes da barra: cantos um pouco mais abertos que os da pílula, para lerem como peças.
	const float IconRadius = Radius + 2.f;
	IconNormalBrush = FSlateRoundedBoxBrush(ButtonFill, IconRadius, Border, Line);
	IconHoverBrush = FSlateRoundedBoxBrush(PaperDark, IconRadius, SoftAction, Line);
	IconActiveBrush = FSlateRoundedBoxBrush(ActionFill, IconRadius, Action, Line);
	IconDisabledBrush = FSlateRoundedBoxBrush(ButtonFill.CopyWithNewOpacity(ButtonFill.A * 0.5f), IconRadius, Border.CopyWithNewOpacity(Border.A * 0.6f), Line);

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

FText FQuadraUi::KeyHint(EQuadraAction InAction) const
{
	// The build bar has more buttons than key slots: QuadraBarAction gives Count for the extra ones,
	// which must not index the key list.
	if (!City.IsValid() || !City->IsReady() || InAction == EQuadraAction::Count)
	{
		return FText::GetEmpty();
	}
	const FQuadraInputConfig Input = City->GetInputConfig();
	const TArray<FKey>& Keys = Input.Keys[static_cast<int32>(InAction)];
	if (Keys.Num() == 0 || Keys[0].IsMouseButton())
	{
		return FText::GetEmpty();
	}
	const FName Name = Keys[0].GetFName();
	if (Name == EKeys::Escape.GetFName())
	{
		return FText::AsCultureInvariant(TEXT("Esc"));
	}
	if (Name == EKeys::SpaceBar.GetFName())
	{
		return NSLOCTEXT("Quadra.Ui", "TeclaEspacoCurta", "Espaço");
	}
	return Keys[0].GetDisplayName(false);
}

TSharedRef<SWidget> FQuadraUi::KeyBadge(const TAttribute<FText>& Key) const
{
	return SNew(SBorder)
		.BorderImage(&BadgeBrush)
		.Padding(FMargin(5.f, 1.f))
		.Visibility_Lambda([Key]() { return Key.Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		[
			SNew(STextBlock).Text(Key).Font(Mono(LabelSize)).ColorAndOpacity(FSlateColor(Dim))
		];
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

const FSlateBrush* FQuadraUi::Art(const FString& Name) const
{
	const FString Key = TEXT("arte:") + Name;
	if (const TSharedPtr<FSlateImageBrush>* Found = Icons.Find(Key))
	{
		return Found->Get();
	}
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Quadra/Arte"), Name + TEXT(".png")));
	TSharedPtr<FSlateImageBrush> Brush;
	if (UTexture2D* Texture = IFileManager::Get().FileExists(*Path) ? FImageUtils::ImportFileAsTexture2D(Path) : nullptr)
	{
		IconTextures.Emplace(Texture);
		Brush = MakeShared<FSlateImageBrush>(Texture, FVector2D(Texture->GetSizeX(), Texture->GetSizeY()));
	}
	Icons.Add(Key, Brush);
	return Brush.Get();
}

const FSlateBrush* FQuadraUi::Scrim() const
{
	if (ScrimBrush.IsValid())
	{
		return ScrimBrush.Get();
	}
	constexpr int32 Width = 256;
	UTexture2D* Texture = UTexture2D::CreateTransient(Width, 1, PF_B8G8R8A8);
	if (!Texture)
	{
		return &SolidBrush;
	}
	const FColor Base = Paper.CopyWithNewOpacity(1.f).ToFColor(true);
	FColor* Pixels = static_cast<FColor*>(Texture->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE));
	for (int32 x = 0; x < Width; ++x)
	{
		// Cheio no primeiro terço (onde fica o painel) e sumindo suave até a metade da tela.
		const float T = FMath::Clamp((x / float(Width - 1) - 0.3f) / 0.5f, 0.f, 1.f);
		FColor Pixel = Base;
		Pixel.A = static_cast<uint8>(FMath::RoundToInt(255.f * 0.94f * (1.f - FMath::SmoothStep(0.f, 1.f, T))));
		Pixels[x] = Pixel;
	}
	Texture->GetPlatformData()->Mips[0].BulkData.Unlock();
	Texture->SRGB = true;
	Texture->UpdateResource();
	IconTextures.Emplace(Texture);
	ScrimBrush = MakeShared<FSlateImageBrush>(Texture, FVector2D(Width, 1.0));
	return ScrimBrush.Get();
}

TSharedRef<SWidget> FQuadraUi::Logo(float Size) const
{
	const float Gap = FMath::Max(2.f, Size * 0.1f);
	const float Tile = (Size - Gap) * 0.5f;
	auto Block = [this, Tile](const FLinearColor& Color)
	{
		return SNew(SBox).WidthOverride(Tile).HeightOverride(Tile)[SNew(SImage).Image(&TileBrush).ColorAndOpacity(FSlateColor(Color))];
	};
	// Quatro quarteirões; o de cima à direita é o que está sendo construído.
	return SNew(SGridPanel)
		+ SGridPanel::Slot(0, 0).Padding(0.f, 0.f, Gap, Gap)[Block(Text.CopyWithNewOpacity(0.9f))]
		+ SGridPanel::Slot(1, 0).Padding(0.f, 0.f, 0.f, Gap)[Block(ActionSolid)]
		+ SGridPanel::Slot(0, 1).Padding(0.f, 0.f, Gap, 0.f)[Block(Text.CopyWithNewOpacity(0.55f))]
		+ SGridPanel::Slot(1, 1)[Block(Text.CopyWithNewOpacity(0.9f))];
}

TSharedRef<SWidget> FQuadraUi::IconButton(const FString& InIcon, const TAttribute<FText>& InLabel, const TAttribute<FText>& Detail, TFunction<void()> OnClick,
	TFunction<bool()> IsActive, TFunction<bool()> IsLocked, float Width, const TAttribute<FText>& KeyHint, float MaxWidth, bool bIconOnly) const
{
	TSharedRef<const FQuadraUi> Self = AsShared();
	auto Locked = [IsLocked]() { return IsLocked && IsLocked(); };
	auto Active = [IsActive]() { return IsActive && IsActive(); };
	TSharedPtr<SButton> Button;
	TSharedRef<SWidget> Result = SAssignNew(Button, SButton)
		.ButtonStyle(&BareButton)
		.IsFocusable(false)
		.ToolTipText(bIconOnly ? InLabel : TAttribute<FText>())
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
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
		SNew(SBorder)
		.Padding(FMargin(S2, S2 + 2.f, S2, S1 + 2.f))
		.BorderImage_Lambda([Self, Weak, Active, Locked]() -> const FSlateBrush*
		{
			const TSharedPtr<SButton> B = Weak.Pin();
			if (Active())
			{
				return &Self->IconActiveBrush;
			}
			if (Locked())
			{
				return &Self->IconDisabledBrush;
			}
			return B.IsValid() && (B->IsHovered() || B->IsPressed()) ? &Self->IconHoverBrush : &Self->IconNormalBrush;
		})
		[
			// Cresce com o rótulo (alemão e russo têm palavras longas) até 1,6x, ou até o MaxWidth; dali em diante quebra linha.
			SNew(SBox).MinDesiredWidth(Width - S2 * 2.f).MaxDesiredWidth(MaxWidth > 0.f ? MaxWidth - S2 * 2.f : (Width - S2 * 2.f) * 1.6f)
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
					.Visibility(bIconOnly ? EVisibility::Collapsed : EVisibility::Visible)
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock).Text(Detail).Font(Mono(LabelSize)).Justification(ETextJustify::Center)
					.AutoWrapText(true).ColorAndOpacity(FSlateColor(Label))
					.Visibility_Lambda([Detail]() { return Detail.Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
				]
			]
		]
		]
		// A tecla do botão no canto de cima, por cima do fundo.
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(5.f)
		[
			KeyBadge(KeyHint)
		]);
	return Result;
}

TSharedRef<SWidget> FQuadraUi::Rule() const
{
	return SNew(SBox).HeightOverride(1.f)[SNew(SImage).Image(&SolidBrush).ColorAndOpacity(FSlateColor(Border))];
}

TSharedRef<SWidget> FQuadraUi::Button(const TAttribute<FText>& InLabel, TFunction<void()> OnClick, TFunction<bool()> IsActive,
	EQuadraButton Kind, const TAttribute<bool>& Enabled, float MinWidth, const TAttribute<FText>& KeyHint) const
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
		.Padding(FMargin(S4, S1 + 3.f))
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
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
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
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(S2, 0.f, 0.f, 0.f)
				[
					SNew(SBox)
					.Visibility_Lambda([KeyHint]() { return KeyHint.Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
					[
						KeyBadge(KeyHint)
					]
				]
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
