#include "SQuadraHud.h"
#include "QuadraCitySubsystem.h"
#include "QuadraFormat.h"
#include "QuadraPlayerController.h"
#include "Misc/App.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr float ScreenMargin = 16.f;
	constexpr float PanelPaddingX = 14.f;
	constexpr float PanelPaddingY = 10.f;
	constexpr float Gap = 6.f;
}

void SQuadraHud::Construct(const FArguments& InArgs)
{
	City = InArgs._City;
	Controller = InArgs._Controller;

	const UQuadraCitySubsystem* CitySubsystem = City.Get();
	if (CitySubsystem && CitySubsystem->GetDataErrors().Num() == 0)
	{
		const FQuadraVisualConfig& Visual = CitySubsystem->GetPresentation().Visual;
		TextColor = Visual.HudText;
		DimColor = Visual.HudDim;
		HighlightColor = Visual.HudHighlight;
		ErrorColor = Visual.HudError;
		ButtonColor = Visual.HudButton;
		FontSize = Visual.HudFontSize;
		PanelBrush = FSlateRoundedBoxBrush(Visual.HudBackground, 6.f);
	}
	else
	{
		// Sem visual.json válido o HUD ainda precisa mostrar o erro.
		TextColor = FLinearColor::White;
		DimColor = FLinearColor::Gray;
		HighlightColor = FLinearColor::Yellow;
		ErrorColor = FLinearColor::Red;
		ButtonColor = FLinearColor(0.1f, 0.1f, 0.1f);
		PanelBrush = FSlateRoundedBoxBrush(FLinearColor(0.f, 0.f, 0.f, 0.85f), 6.f);
	}

	ButtonStyle = FButtonStyle()
		.SetNormal(FSlateRoundedBoxBrush(FLinearColor(0.85f, 0.85f, 0.85f), 4.f))
		.SetHovered(FSlateRoundedBoxBrush(FLinearColor::White, 4.f))
		.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.7f, 0.7f, 0.7f), 4.f))
		.SetNormalPadding(FMargin(10.f, 4.f))
		.SetPressedPadding(FMargin(10.f, 5.f, 10.f, 3.f));

	const bool bReady = CitySubsystem && CitySubsystem->IsReady();
	auto Text = [this](FText (SQuadraHud::*Getter)() const)
	{
		return TAttribute<FText>::CreateSP(this, Getter);
	};

	ChildSlot
	[
		SNew(SOverlay)
		.Visibility(EVisibility::SelfHitTestInvisible)

		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(ScreenMargin)
		[
			SNew(SVerticalBox)
			.Visibility(bReady ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed)
			+ SVerticalBox::Slot().AutoHeight()
			[
				MakePanel(SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[MakeText(Text(&SQuadraHud::MoneyText), 6, true, TextColor)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f)[MakeText(Text(&SQuadraHud::PopulationText), 0, false, DimColor)])
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, Gap * 2.f, 0.f, 0.f)
			[
				SNew(SBox)
				.Visibility_Lambda([this]() { return City.IsValid() && City->IsOverlayVisible() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				[
					MakePanel(MakeText(Text(&SQuadraHud::OverlayText), -2, false, TextColor))
				]
			]
		]

		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(ScreenMargin)
		[
			SNew(SBox)
			.Visibility(bReady ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed)
			[
				MakePanel(SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, Gap * 2.f, 0.f)
					[
						MakeText(Text(&SQuadraHud::DateText), 4, true, TextColor)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						bReady ? MakeSpeedButtons() : SNullWidget::NullWidget
					])
			]
		]

		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(ScreenMargin)
		[
			SNew(SBox)
			.Visibility(bReady ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed)
			[
				MakePanel(SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[MakeToolButtons()]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, Gap, 0.f, 0.f)
					[
						MakeText(Text(&SQuadraHud::ToolStatusText), -1, false, DimColor)
					])
			]
		]

		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(ScreenMargin)
		[
			SNew(SBox)
			.Visibility(bReady ? EVisibility::Collapsed : EVisibility::HitTestInvisible)
			[
				MakePanel(MakeText(Text(&SQuadraHud::ErrorText), 0, false, ErrorColor))
			]
		]
	];
}

TSharedRef<SWidget> SQuadraHud::MakePanel(const TSharedRef<SWidget>& Content)
{
	return SNew(SBorder)
		.BorderImage(&PanelBrush)
		.Padding(FMargin(PanelPaddingX, PanelPaddingY))
		[
			Content
		];
}

TSharedRef<SWidget> SQuadraHud::MakeText(TAttribute<FText> InText, int32 SizeOffset, bool bBold, const FLinearColor& Color)
{
	return SNew(STextBlock)
		.Text(InText)
		.Font(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", FMath::Max(8, FontSize + SizeOffset)))
		.ColorAndOpacity(FSlateColor(Color));
}

TSharedRef<SWidget> SQuadraHud::MakeButton(const FString& Label, TFunction<bool()> IsActive, TFunction<void()> OnClick)
{
	return SNew(SButton)
		.ButtonStyle(&ButtonStyle)
		.IsFocusable(false)
		.ButtonColorAndOpacity_Lambda([this, IsActive]() { return FSlateColor(IsActive() ? HighlightColor : ButtonColor); })
		.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
		[
			SNew(STextBlock)
			.Text(FText::FromString(Label))
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", FontSize))
			.ColorAndOpacity_Lambda([this, IsActive]() { return FSlateColor(IsActive() ? PanelBrush.TintColor.GetSpecifiedColor().CopyWithNewOpacity(1.f) : TextColor); })
		];
}

TSharedRef<SWidget> SQuadraHud::MakeSpeedButtons()
{
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	const FCityClock& Clock = City->GetSim().GetClock();
	for (int32 i = 0; i < Clock.GetSpeedCount(); ++i)
	{
		Row->AddSlot().AutoWidth().Padding(i > 0 ? Gap * 0.5f : 0.f, 0.f, 0.f, 0.f)
		[
			MakeButton(Clock.GetSpeed(i).Id,
				[this, i]() { return City.IsValid() && City->IsReady() && City->GetSim().GetClock().GetSpeedIndex() == i; },
				[this, i]() { if (City.IsValid()) { City->SetSpeedIndex(i); } })
		];
	}
	return Row;
}

TSharedRef<SWidget> SQuadraHud::MakeToolButtons()
{
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	if (!Controller.IsValid())
	{
		return Row;
	}
	for (int32 i = 0; i < QuadraToolCount; ++i)
	{
		const EQuadraTool Tool = static_cast<EQuadraTool>(i);
		Row->AddSlot().AutoWidth().Padding(i > 0 ? Gap : 0.f, 0.f, 0.f, 0.f)
		[
			MakeButton(FString::Printf(TEXT("%d  %s"), i + 1, *Controller->GetTool(Tool).GetName()),
				[this, Tool]() { return Controller.IsValid() && Controller->GetActiveTool() == Tool; },
				[this, Tool]() { if (Controller.IsValid()) { Controller->SetActiveTool(Tool); } })
		];
	}
	return Row;
}

FText SQuadraHud::MoneyText() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	const FCitySimulation& Sim = City->GetSim();
	return FText::FromString(QuadraFormat::Money(Sim.GetMoney(), Sim.GetData().General.Currency));
}

FText SQuadraHud::PopulationText() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	return FText::FromString(FString::Printf(TEXT("População %s"), *QuadraFormat::Integer(City->GetSim().GetPopulation())));
}

FText SQuadraHud::DateText() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	return FText::FromString(QuadraFormat::Date(City->GetSim().GetClock().GetDate()));
}

FText SQuadraHud::ToolStatusText() const
{
	return Controller.IsValid() ? FText::FromString(Controller->GetToolStatus()) : FText::GetEmpty();
}

FText SQuadraHud::OverlayText() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	SmoothedFrameSeconds = FMath::Lerp(SmoothedFrameSeconds, FApp::GetDeltaTime(), 0.05);
	const FCitySimulation& Sim = City->GetSim();
	const FCityClock& Clock = Sim.GetClock();

	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("fps %.0f  (%.1f ms)"), SmoothedFrameSeconds > 0.0 ? 1.0 / SmoothedFrameSeconds : 0.0, SmoothedFrameSeconds * 1000.0));
	Lines.Add(FString::Printf(TEXT("simulação %.2f ms/quadro, %.1f passos/s (alvo %.0f)%s"),
		City->GetSimMsPerFrame(), City->GetStepsPerSecond(), City->GetTargetStepsPerSecond(), Clock.IsLagging() ? TEXT("  ATRASADA") : TEXT("")));
	Lines.Add(FString::Printf(TEXT("passo %lld  dia %lld  velocidade %s"), Clock.GetStepIndex(), Clock.GetDayIndex(), *Clock.GetSpeed(Clock.GetSpeedIndex()).Id));
	Lines.Add(FString::Printf(TEXT("passos descartados %lld"), Clock.GetDroppedStepsTotal()));
	Lines.Add(FString::Printf(TEXT("dinheiro %lld  população %lld"), Sim.GetMoney(), Sim.GetPopulation()));
	Lines.Add(FString::Printf(TEXT("comandos: %d pendentes, %lld feitos, %lld recusados"), Sim.GetPendingCount(), Sim.GetAppliedCount(), Sim.GetRejectedCount()));
	const FRoadGraph& Roads = Sim.GetRoads();
	Lines.Add(FString::Printf(TEXT("estradas: %d nós, %d trechos, %.2f km (versão %lld)"), Roads.NumNodes(), Roads.NumEdges(), Roads.TotalLength() / 1000.0, Roads.GetVersion()));
	TArray<FString> PerZone;
	for (int32 Zone = 0; Zone < Sim.GetData().Zones.Types.Num(); ++Zone)
	{
		PerZone.Add(FString::Printf(TEXT("%s %d/%d"), *Sim.GetData().Zones.Types[Zone].Id.Left(3), Sim.GetZones().CountZoned(Zone), Sim.GetBuildings().CountInZone(Zone)));
	}
	Lines.Add(FString::Printf(TEXT("zonas: %d células, %d prédios (células/prédios: %s)"), Sim.GetZones().NumCells(), Sim.GetBuildings().Num(), *FString::Join(PerZone, TEXT(", "))));
	if (Sim.GetRecentCommands().Num() > 0)
	{
		Lines.Add(FString::Printf(TEXT("último: %s"), *Sim.GetRecentCommands().Last().Text));
	}
	if (Controller.IsValid())
	{
		const FQuadraCursor& Cursor = Controller->GetCursor();
		Lines.Add(Cursor.bOnGround
			? FString::Printf(TEXT("cursor %.1f, %.1f m  célula %d, %d%s"), Cursor.WorldM.X, Cursor.WorldM.Y, Cursor.Cell.X, Cursor.Cell.Y, Cursor.bInsideMap ? TEXT("") : TEXT(" (fora)"))
			: FString(TEXT("cursor fora do chão")));
	}
	return FText::FromString(FString::Join(Lines, TEXT("\n")));
}

FText SQuadraHud::ErrorText() const
{
	if (!City.IsValid())
	{
		return FText::GetEmpty();
	}
	const TArray<FString>& Errors = City->GetDataErrors();
	TArray<FString> Lines;
	Lines.Add(TEXT("Os dados do jogo têm erro; corrija em Data/ e rode quadra.RecarregarDados no console."));
	for (int32 i = 0; i < FMath::Min(Errors.Num(), 8); ++i)
	{
		Lines.Add(Errors[i]);
	}
	if (Errors.Num() > 8)
	{
		Lines.Add(FString::Printf(TEXT("... e mais %d (veja o log)"), Errors.Num() - 8));
	}
	return FText::FromString(FString::Join(Lines, TEXT("\n")));
}
