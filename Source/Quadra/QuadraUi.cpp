#include "QuadraUi.h"
#include "QuadraCitySubsystem.h"
#include "QuadraNavigator.h"
#include "SQuadraPiece.h"
#include "Fonts/CompositeFont.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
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

namespace
{
	/** The game's letters over the engine's default font, which keeps answering for the alphabets ours does not have. */
	TSharedRef<const FCompositeFont> MakeTypeface()
	{
		const TSharedRef<const FCompositeFont> Default = FCoreStyle::GetDefaultFont();
		const FString Regular = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Slate/Quadra-Regular.ttf"));
		const FString Bold = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Slate/Quadra-Bold.ttf"));
		if (!IFileManager::Get().FileExists(*Regular) || !IFileManager::Get().FileExists(*Bold))
		{
			return Default;
		}
		const TSharedRef<FStandaloneCompositeFont> Font = MakeShared<FStandaloneCompositeFont>();
		static_cast<FCompositeFont&>(*Font) = *Default;
		Font->DefaultTypeface = FTypeface();
		Font->DefaultTypeface.AppendFont(TEXT("Regular"), Regular, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		Font->DefaultTypeface.AppendFont(TEXT("Bold"), Bold, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		// Cyrillic, and the signs around it that our file does not bring.
		FCompositeSubFont& Cyrillic = Font->SubTypefaces.InsertDefaulted_GetRef(0);
		Cyrillic.Typeface = Default->DefaultTypeface;
		Cyrillic.CharacterRanges.Add(FInt32Range(FInt32Range::BoundsType::Inclusive(0x0400), FInt32Range::BoundsType::Inclusive(0x052F)));
		return Font;
	}
}

void FQuadraUi::Init(UQuadraCitySubsystem* InCity)
{
	City = InCity;
	Navigator = MakeShared<FQuadraNavigator>();
	static const TSharedRef<const FCompositeFont> SharedTypeface = MakeTypeface();
	Typeface = SharedTypeface;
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
		Side = V.HudSide;
		SideLine = V.HudSideLine;
		PlateSide = V.HudPlateSide;
		PlateLine = V.HudPlateLine;
		PanelRadius = V.HudPanelRadius;
		ButtonRadius = V.HudButtonRadius;
		Error = V.HudError;
		Success = V.HudSuccess;
		Veil = V.HudVeil;
		TitleSize = V.HudTitleSize;
		BigSize = V.HudBigSize;
		FontSize = V.HudFontSize;
	}
	else
	{
		// Sem visual.json válido o HUD ainda precisa mostrar o erro.
		Paper = FLinearColor(0.85f, 0.88f, 0.89f);
		ButtonFill = FLinearColor::White;
		PaperDark = Side = PlateSide = Border = FLinearColor(0.68f, 0.72f, 0.75f);
		SideLine = PlateLine = FLinearColor(0.3f, 0.35f, 0.38f);
		Text = Action = ActionFill = ActionSolid = FLinearColor(0.014f, 0.021f, 0.026f);
		Dim = Label = FLinearColor(0.078f, 0.105f, 0.125f);
		Error = FLinearColor(0.45f, 0.02f, 0.013f);
		Success = FLinearColor(0.028f, 0.147f, 0.023f);
		Veil = FLinearColor(0.f, 0.f, 0.f, 0.6f);
	}

	FieldBrush = FSlateRoundedBoxBrush(ButtonFill, ButtonRadius, SideLine, 1.5f);
	FieldFocusBrush = FSlateRoundedBoxBrush(ButtonFill, ButtonRadius, Text, 4.f);
	BarBrush = FSlateRoundedBoxBrush(FLinearColor::White, 2.f);

	BareButton = FButtonStyle()
		.SetNormal(NoBrush).SetHovered(NoBrush).SetPressed(NoBrush).SetDisabled(NoBrush)
		.SetNormalPadding(FMargin(0.f)).SetPressedPadding(FMargin(0.f));

	FieldStyle = FEditableTextBoxStyle()
		.SetBackgroundImageNormal(FieldBrush)
		.SetBackgroundImageHovered(FieldBrush)
		.SetBackgroundImageFocused(FieldFocusBrush)
		.SetBackgroundImageReadOnly(FieldBrush)
		.SetPadding(FMargin(S3, S2 + 2.f))
		.SetFont(Font(false, FontSize))
		.SetForegroundColor(FSlateColor(Text))
		.SetFocusedForegroundColor(FSlateColor(Text));

	const FSlateRoundedBoxBrush Track(PaperDark, 3.f);
	const FSlateRoundedBoxBrush Thumb(SideLine, 3.f);
	const FSlateRoundedBoxBrush ThumbHover(Dim, 3.f);
	ScrollBox = FScrollBoxStyle().SetTopShadowBrush(NoBrush).SetBottomShadowBrush(NoBrush).SetLeftShadowBrush(NoBrush).SetRightShadowBrush(NoBrush);
	ScrollBar = FScrollBarStyle()
		.SetVerticalBackgroundImage(Track).SetHorizontalBackgroundImage(Track)
		.SetVerticalTopSlotImage(NoBrush).SetVerticalBottomSlotImage(NoBrush)
		.SetHorizontalTopSlotImage(NoBrush).SetHorizontalBottomSlotImage(NoBrush)
		.SetNormalThumbImage(Thumb).SetHoveredThumbImage(ThumbHover).SetDraggedThumbImage(ThumbHover)
		.SetThickness(10.f);
}

FSlateFontInfo FQuadraUi::Font(bool bBold, float Size) const
{
	return FSlateFontInfo(Typeface, FMath::Max(8.f, Size), bBold ? TEXT("Bold") : TEXT("Regular"));
}

FText FQuadraUi::KeyHint(EQuadraAction InAction) const
{
	// The build bar has more buttons than key slots: QuadraBarAction gives Count for the extra ones,
	// which must not index the key list.
	if (!City.IsValid() || !City->IsReady() || InAction == EQuadraAction::Count)
	{
		return FText::GetEmpty();
	}
	if (Navigator->IsUsingPad())
	{
		return QuadraPadName(QuadraPadKey(InAction));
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

TSharedRef<SWidget> FQuadraUi::KeyBadge(const TAttribute<FText>& Key, const TAttribute<FSlateColor>& Color) const
{
	return SNew(STextBlock).Text(Key).Font(Font(false, FontSize)).ColorAndOpacity(Color)
		.Visibility_Lambda([Key]() { return Key.Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; });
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
	FQuadraPieceLook Plate;
	Plate.Face = Paper;
	Plate.Side = PlateSide;
	Plate.Line = PlateLine;
	Plate.Height = 7.f;
	return SNew(SQuadraPiece).Look([Plate]() { return Plate; }).Rest(7.f).Lift(0.f).Radius(PanelRadius).Shadow(true).Padding(Padding)[Content];
}

TSharedRef<SWidget> FQuadraUi::TextBlock(const TAttribute<FText>& InText, float Size, bool bBold, const TAttribute<FSlateColor>& Color, float WrapAt) const
{
	return SNew(STextBlock).Text(InText).Font(Font(bBold, Size)).ColorAndOpacity(Color).WrapTextAt(FMath::Max(0.f, WrapAt)).AutoWrapText(WrapAt < 0.f);
}

TSharedRef<SWidget> FQuadraUi::Title(const FText& InText) const
{
	return TextBlock(InText, TitleSize, true, FSlateColor(Text));
}

TSharedRef<SWidget> FQuadraUi::Caption(const FText& InText) const
{
	return TextBlock(InText, FontSize, true, FSlateColor(Text));
}

TSharedRef<SWidget> FQuadraUi::Glyph(EQuadraGlyph Kind, const TAttribute<FSlateColor>& Color, float Size) const
{
	const float Thick = Size * 0.2f;
	auto Stroke = [&](float Width, float Height) { return SNew(SBox).WidthOverride(Width).HeightOverride(Height)[SNew(SImage).Image(&SolidBrush).ColorAndOpacity(Color)]; };
	const TSharedRef<SOverlay> Marks = SNew(SOverlay);
	if (Kind == EQuadraGlyph::Pause)
	{
		Marks->AddSlot().HAlign(HAlign_Left).Padding(Size * 0.15f, 0.f, 0.f, 0.f)[Stroke(Size * 0.24f, Size)];
		Marks->AddSlot().HAlign(HAlign_Right).Padding(0.f, 0.f, Size * 0.15f, 0.f)[Stroke(Size * 0.24f, Size)];
	}
	else
	{
		Marks->AddSlot().VAlign(VAlign_Center)[Stroke(Size, Thick)];
		if (Kind == EQuadraGlyph::Plus)
		{
			Marks->AddSlot().HAlign(HAlign_Center)[Stroke(Thick, Size)];
		}
	}
	return SNew(SBox).WidthOverride(Size).HeightOverride(Size).Visibility(EVisibility::HitTestInvisible)[Marks];
}

TSharedRef<SWidget> FQuadraUi::IconImage(const FString& Id, const TAttribute<FSlateColor>& Color, float Size) const
{
	const FSlateBrush* Brush = Icon(Id);
	return SNew(SBox).WidthOverride(Size).HeightOverride(Size).Visibility(Brush ? EVisibility::HitTestInvisible : EVisibility::Collapsed)
		[SNew(SImage).Image(Brush).ColorAndOpacity(Color)];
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

TAttribute<FSlateColor> FQuadraUi::PieceInk(TFunction<bool()> IsActive, TFunction<bool()> IsLocked, EQuadraButton Kind, const TAttribute<bool>& Enabled, bool bDim) const
{
	const FLinearColor Ink = bDim ? Dim : Text;
	const FLinearColor Off = Dim;
	const FLinearColor OnDark = bDim ? FLinearColor(FColor(0xD5, 0xDC, 0xDF)) : FLinearColor::White;
	return TAttribute<FSlateColor>::CreateLambda([=]()
	{
		if (!Enabled.Get(true) || (IsLocked && IsLocked()))
		{
			return FSlateColor(Off);
		}
		return FSlateColor(Kind == EQuadraButton::Primary || (IsActive && IsActive()) ? OnDark : Ink);
	});
}

TSharedRef<SWidget> FQuadraUi::PieceButton(FQuadraPieceButton Args) const
{
	TSharedRef<const FQuadraUi> Self = AsShared();
	const TFunction<void()> OnClick = Args.OnClick;
	const TFunction<bool()> IsActive = Args.IsActive;
	const TFunction<bool()> IsLocked = Args.IsLocked;
	const EQuadraButton Kind = Args.Kind;
	const TOptional<FLinearColor> OwnSide = Args.Side;
	const TOptional<EQuadraPieceState> Show = SheetState;
	auto Press = [Self, OnClick, IsLocked]()
	{
		if (IsLocked && IsLocked())
		{
			if (Self->City.IsValid())
			{
				Self->City->PlaySound(EQuadraSound::Refused);
			}
			return;
		}
		Self->Click();
		if (OnClick)
		{
			OnClick();
		}
	};
	const TSharedRef<SButton> Button = SNew(SButton)
		.ButtonStyle(&BareButton)
		.ContentPadding(0.f)
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		.IsFocusable(false)
		.IsEnabled(Args.Enabled)
		.OnClicked_Lambda([Press]() { Press(); return FReply::Handled(); });
	const SButton* Raw = &Button.Get();
	// Raw is the parent of the piece: while the piece is painted, the button exists.
	auto Look = [Self, Raw, IsActive, IsLocked, Kind, OwnSide, Show]()
	{
		FQuadraPieceLook L;
		L.Face = Self->ButtonFill;
		L.Side = OwnSide.Get(Self->Side);
		L.Line = OwnSide.Get(Self->SideLine);
		L.bFocused = Self->Navigator->IsFocused(Raw) || Show == EQuadraPieceState::Focus;
		const bool bHover = Raw->IsHovered() || L.bFocused || Show == EQuadraPieceState::Hover;
		if (!Raw->IsEnabled() || (IsLocked && IsLocked()))
		{
			L.Face = Self->PaperDark;
			L.Height = 2.f;
			return L;
		}
		const bool bActive = IsActive && IsActive();
		if (bActive || Kind == EQuadraButton::Primary)
		{
			L.Face = Self->ActionSolid;
			L.Side = L.Line = FLinearColor(FColor(0x0A, 0x0E, 0x10));
		}
		const float Rest = bActive ? 9.f : Kind == EQuadraButton::Quiet ? 3.f : 5.f;
		L.Height = Raw->IsPressed() || Show == EQuadraPieceState::Pressed ? 2.f : bHover && !bActive ? Rest + 2.f : Rest;
		return L;
	};
	Button->SetContent(
		SNew(SQuadraPiece).Look(Look).Rest(5.f).Lift(4.f).Radius(ButtonRadius).Shadow(Args.bShadow).FocusColor(Text)
		[
			SNew(SBox).MinDesiredWidth(static_cast<float>(Args.MinSize.X)).MinDesiredHeight(static_cast<float>(Args.MinSize.Y) - 5.f)
			.HAlign(Args.HAlign).VAlign(VAlign_Center).Padding(Args.Padding)
			[
				Args.Content.IsValid() ? Args.Content.ToSharedRef() : SNullWidget::NullWidget
			]
		]);
	Navigator->Register(Button, Press, Args.bPreferred || Kind == EQuadraButton::Primary);
	if (Args.OutButton)
	{
		*Args.OutButton = Button;
	}
	return Button;
}

TSharedRef<SWidget> FQuadraUi::IconButton(const FString& InIcon, const TAttribute<FText>& InLabel, const TAttribute<FText>& Detail, TFunction<void()> OnClick,
	TFunction<bool()> IsActive, TFunction<bool()> IsLocked, float Width, float Height) const
{
	const TAttribute<FSlateColor> Ink = PieceInk(IsActive, IsLocked);
	FQuadraPieceButton Args;
	Args.OnClick = MoveTemp(OnClick);
	Args.IsActive = IsActive;
	Args.IsLocked = IsLocked;
	Args.Padding = FMargin(6.f, 4.f);
	Args.MinSize = FVector2D(Width, Height);
	Args.Content = SNew(SBox).WidthOverride(Width - 12.f)
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[IconImage(InIcon, Ink, 40.f)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, S1, 0.f, 0.f)
		[
			SNew(STextBlock).Text(InLabel).Font(Font(false, FontSize)).Justification(ETextJustify::Center).AutoWrapText(true).ColorAndOpacity(Ink).LineHeightPercentage(0.92f)
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock).Text(Detail).Font(Font(false, FontSize)).Justification(ETextJustify::Center).AutoWrapText(true).LineHeightPercentage(0.92f)
			.ColorAndOpacity(PieceInk(IsActive, IsLocked, EQuadraButton::Normal, true, true))
			.Visibility_Lambda([Detail]() { return Detail.Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		]
	];
	return PieceButton(MoveTemp(Args));
}

TSharedRef<SWidget> FQuadraUi::ToolRow(const FString& IconId, const TAttribute<FText>& InLabel, const TAttribute<FText>& KeyHint, TFunction<void()> OnClick, TFunction<bool()> IsActive) const
{
	const TAttribute<FSlateColor> Ink = PieceInk(IsActive);
	FQuadraPieceButton Args;
	Args.OnClick = MoveTemp(OnClick);
	Args.IsActive = IsActive;
	Args.Padding = FMargin(10.f, 0.f, 8.f, 0.f);
	Args.HAlign = HAlign_Fill;
	Args.Content = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[IconImage(IconId, Ink)]
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(10.f, 0.f, S2, 0.f)[TextBlock(InLabel, FontSize, false, Ink)]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[KeyBadge(KeyHint, PieceInk(IsActive, nullptr, EQuadraButton::Normal, true, true))];
	return PieceButton(MoveTemp(Args));
}

TSharedRef<SWidget> FQuadraUi::Rule() const
{
	return SNew(SBox).HeightOverride(1.f)[SNew(SImage).Image(&SolidBrush).ColorAndOpacity(FSlateColor(Border))];
}

TSharedRef<SWidget> FQuadraUi::Button(const TAttribute<FText>& InLabel, TFunction<void()> OnClick, TFunction<bool()> IsActive,
	EQuadraButton Kind, const TAttribute<bool>& Enabled, float MinWidth, const TAttribute<FText>& KeyHint) const
{
	FQuadraPieceButton Args;
	Args.OnClick = MoveTemp(OnClick);
	Args.IsActive = IsActive;
	Args.Enabled = Enabled;
	Args.Kind = Kind;
	Args.MinSize.X = MinWidth;
	if (Kind == EQuadraButton::Quiet)
	{
		Args.MinSize.Y = 42.f;
	}
	Args.Content = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			TextBlock(InLabel, FontSize, Kind == EQuadraButton::Primary, PieceInk(IsActive, nullptr, Kind, Enabled))
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).Padding(S3, 0.f, 0.f, 0.f)
			.Visibility_Lambda([KeyHint]() { return KeyHint.Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			[
				KeyBadge(KeyHint, PieceInk(IsActive, nullptr, Kind, Enabled, true))
			]
		];
	return PieceButton(MoveTemp(Args));
}

TSharedRef<SWidget> FQuadraUi::Stepper(TFunction<FText()> Value, TFunction<void(int32)> Change, const TAttribute<bool>& Enabled, float ValueWidth) const
{
	auto End = [this, &Change, &Enabled](EQuadraGlyph Kind, int32 Delta)
	{
		FQuadraPieceButton Args;
		Args.OnClick = [Change, Delta]() { Change(Delta); };
		Args.Enabled = Enabled;
		Args.Padding = FMargin(0.f);
		Args.MinSize = FVector2D(42.0, 42.0);
		Args.Content = Glyph(Kind, PieceInk(nullptr, nullptr, EQuadraButton::Normal, Enabled));
		return PieceButton(MoveTemp(Args));
	};
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[End(EQuadraGlyph::Minus, -1)]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).MinDesiredWidth(ValueWidth).HAlign(HAlign_Center).Padding(S2, 0.f)
			[
				TextBlock(TAttribute<FText>::CreateLambda([Value]() { return Value(); }), FontSize, true, PieceInk(nullptr, nullptr, EQuadraButton::Normal, Enabled))
			]
		]
		+ SHorizontalBox::Slot().AutoWidth()[End(EQuadraGlyph::Plus, 1)];
}

TSharedRef<SWidget> FQuadraUi::Bar(TFunction<double()> Share, const TAttribute<FSlateColor>& Color, float Height) const
{
	// Two stretching slots: the bar follows the width of the column at any interface size.
	TAttribute<float> Filled = TAttribute<float>::CreateLambda([Share]() { return static_cast<float>(FMath::Clamp(Share(), 0.0001, 1.0)); });
	TAttribute<float> Empty = TAttribute<float>::CreateLambda([Share]() { return static_cast<float>(FMath::Clamp(1.0 - Share(), 0.0001, 1.0)); });
	return SNew(SBox).HeightOverride(Height).Visibility(EVisibility::HitTestInvisible)
	[
		SNew(SOverlay)
		+ SOverlay::Slot()[SNew(SImage).Image(&BarBrush).ColorAndOpacity(FSlateColor(PaperDark))]
		+ SOverlay::Slot()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(Filled)[SNew(SImage).Image(&BarBrush).ColorAndOpacity(Color)]
			+ SHorizontalBox::Slot().FillWidth(Empty)[SNullWidget::NullWidget]
		]
	];
}

TSharedRef<SWidget> FQuadraUi::StepperRow(const TAttribute<FText>& InLabel, TFunction<FText()> Value, TFunction<void(int32)> Change,
	TFunction<FText()> Blocked, float LabelWidth, float ValueWidth) const
{
	auto IsFree = [Blocked]() { return !Blocked || Blocked().IsEmpty(); };
	const TAttribute<bool> Enabled = TAttribute<bool>::CreateLambda(IsFree);
	// No label width: the name takes what is left and the value goes to the right edge.
	const bool bFill = LabelWidth <= 0.f;
	const float Wrap = bFill ? -1.f : LabelWidth - S2;
	if (bFill)
	{
		// The value goes to the right edge, or to a line of its own when the column is narrow (large interface).
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SWrapBox).UseAllottedSize(true)
				+ SWrapBox::Slot().VAlign(VAlign_Center).Padding(0.f, 0.f, S4, 0.f)[TextBlock(InLabel, FontSize, false, FSlateColor(Text))]
				+ SWrapBox::Slot().FillEmptySpace(true).HAlign(HAlign_Right).VAlign(VAlign_Center)[Stepper(MoveTemp(Value), MoveTemp(Change), Enabled, ValueWidth)]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock)
				.Visibility_Lambda([IsFree]() { return IsFree() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
				.Text_Lambda([Blocked]() { return Blocked ? Blocked() : FText::GetEmpty(); })
				.Font(Font(false, FontSize))
				.ColorAndOpacity(FSlateColor(Dim))
				.AutoWrapText(true)
			];
	}
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	Row->AddSlot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(LabelWidth)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[TextBlock(InLabel, FontSize, false, FSlateColor(Text), Wrap)]
				// Por que a opção está travada nesta máquina (sem RTX 40, sem plugin, sem TSR...).
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Visibility_Lambda([IsFree]() { return IsFree() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
					.Text_Lambda([Blocked]() { return Blocked ? Blocked() : FText::GetEmpty(); })
					.Font(Font(false, FontSize))
					.ColorAndOpacity(FSlateColor(Dim))
					.AutoWrapText(true)
				]
			]
		];
	Row->AddSlot().AutoWidth().VAlign(VAlign_Center)[Stepper(MoveTemp(Value), MoveTemp(Change), Enabled, ValueWidth)];
	return Row;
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
