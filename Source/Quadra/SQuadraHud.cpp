#include "SQuadraHud.h"
#include "QuadraCitySubsystem.h"
#include "QuadraFormat.h"
#include "QuadraPlayerController.h"
#include "EconomyCommands.h"
#include "Widgets/Images/SImage.h"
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
				MakePanel(SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Text(Text(&SQuadraHud::MoneyText))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", FontSize + 6))
							.ColorAndOpacity_Lambda([this]() { return FSlateColor(City.IsValid() && City->IsReady() && City->GetSim().GetMoney() < 0 ? ErrorColor : TextColor); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f)[MakeText(Text(&SQuadraHud::PopulationText), 0, false, DimColor)]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f)[MakeText(Text(&SQuadraHud::MilestoneText), -2, false, DimColor)]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, Gap, 0.f, 0.f).HAlign(HAlign_Left)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth()
							[
								MakeButton(TEXT("Orçamento (B)"),
									[this]() { return City.IsValid() && City->IsBudgetVisible(); },
									[this]() { if (City.IsValid()) { City->SetBudgetVisible(!City->IsBudgetVisible()); } })
							]
							+ SHorizontalBox::Slot().AutoWidth().Padding(Gap, 0.f, 0.f, 0.f)
							[
								MakeButton(TEXT("Mapas (M)"),
									[this]() { return City.IsValid() && City->GetMapMode() != EQuadraMap::None; },
									[this]() { if (City.IsValid()) { City->CycleMapMode(); } })
							]
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Gap * 3.f, 0.f, 0.f, 0.f)
					[
						bReady ? MakeDemandBars() : SNullWidget::NullWidget
					])
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, Gap * 2.f, 0.f, 0.f)
			[
				SNew(SBox)
				.Visibility_Lambda([this]() { return City.IsValid() && City->IsBudgetVisible() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
				[
					bReady ? MakeBudgetPanel() : SNullWidget::NullWidget
				]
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
			SNew(SVerticalBox)
			.Visibility(bReady ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
			[
				MakePanel(SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, Gap * 2.f, 0.f)
					[
						MakeText(Text(&SQuadraHud::DateText), 4, true, TextColor)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						bReady ? MakeSpeedButtons() : SNullWidget::NullWidget
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Gap * 2.f, 0.f, 0.f, 0.f)
					[
						MakeButton(TEXT("Gráficos (F10)"),
							[this]() { return City.IsValid() && City->IsGraphicsPanelVisible(); },
							[this]() { if (City.IsValid()) { City->SetGraphicsPanelVisible(!City->IsGraphicsPanelVisible()); } })
					])
			]
		]

		// Menu de opções no meio da tela: nos cantos ele cobre o F3 e o orçamento no monitor em pé.
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(ScreenMargin)
		[
			SNew(SBox)
			.Visibility_Lambda([this, bReady]() { return bReady && City.IsValid() && City->IsGraphicsPanelVisible() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			[
				bReady ? MakeGraphicsPanel() : SNullWidget::NullWidget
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

		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(ScreenMargin)
		[
			SNew(SBox)
			.Visibility_Lambda([this, bReady]() { return bReady && City.IsValid() && City->GetMapMode() != EQuadraMap::None ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				bReady ? MakeMapLegend() : SNullWidget::NullWidget
			]
		]

		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(ScreenMargin)
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return IsToastVisible() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				MakePanel(MakeText(Text(&SQuadraHud::MilestoneToastText), 2, true, HighlightColor))
			]
		]

		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(ScreenMargin)
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return City.IsValid() && City->IsReady() && City->GetSim().GetEconomy().IsBankrupt() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				MakePanel(MakeText(Text(&SQuadraHud::BankruptText), 4, true, ErrorColor))
			]
		]
	];
}

TSharedRef<SWidget> SQuadraHud::MakeDemandBars()
{
	constexpr float BarWidth = 20.f;
	constexpr float HalfHeight = 36.f;
	const FCityData& Data = City->GetSim().GetData();
	const FQuadraVisualConfig& Visual = City->GetPresentation().Visual;
	ZoneColors.Reset();
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
	{
		const FLinearColor* Found = Visual.ZoneCellColors.Find(Data.Zones.Types[Zone].Id);
		ZoneColors.Add(Found ? *Found : FLinearColor::White);
		auto Height = [this, Zone, HalfHeight](bool bPositive)
		{
			const double Demand = City.IsValid() && City->IsReady() ? City->GetSim().GetEconomy().GetDemand(Zone) : 0.0;
			return FOptionalSize(static_cast<float>(FMath::Max(0.0, bPositive ? Demand : -Demand)) * HalfHeight);
		};
		Row->AddSlot().AutoWidth().Padding(Zone > 0 ? Gap : 0.f, 0.f, 0.f, 0.f)
		[
			SNew(SOverlay)
			// Trilho apagado da altura toda, para a barra ser lida como medidor.
			+ SOverlay::Slot().VAlign(VAlign_Top)
			[
				SNew(SBox).WidthOverride(BarWidth).HeightOverride(HalfHeight * 2.f + 2.f)
				[
					SNew(SImage).Image(&BarBrush).ColorAndOpacity(FSlateColor(DimColor.CopyWithNewOpacity(0.18f)))
				]
			]
			+ SOverlay::Slot()
			[
			SNew(SVerticalBox)
			// Metade de cima: demanda positiva, cresce para cima a partir do meio.
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).WidthOverride(BarWidth).HeightOverride(HalfHeight).VAlign(VAlign_Bottom)
				[
					SNew(SBox).HeightOverride_Lambda([Height]() { return Height(true); })
					[
						SNew(SImage).Image(&BarBrush).ColorAndOpacity(FSlateColor(ZoneColors[Zone]))
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).WidthOverride(BarWidth).HeightOverride(2.f)
				[
					SNew(SImage).Image(&BarBrush).ColorAndOpacity(FSlateColor(DimColor))
				]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).WidthOverride(BarWidth).HeightOverride(HalfHeight).VAlign(VAlign_Top)
				[
					SNew(SBox).HeightOverride_Lambda([Height]() { return Height(false); })
					[
						SNew(SImage).Image(&BarBrush).ColorAndOpacity(FSlateColor(ZoneColors[Zone] * 0.55f))
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 2.f, 0.f, 0.f)
			[
				MakeText(FText::FromString(Data.Zones.Types[Zone].Name.Left(1)), -3, true, DimColor)
			]
			]
		];
	}
	return Row;
}

TSharedRef<SWidget> SQuadraHud::MakeBudgetPanel()
{
	const FCityData& Data = City->GetSim().GetData();
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, Gap)[MakeText(FText::FromString(TEXT("Orçamento do mês (projeção)")), 0, true, TextColor)];
	for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
	{
		auto ZoneLine = [this, Zone]()
		{
			if (!City.IsValid() || !City->IsReady())
			{
				return FText::GetEmpty();
			}
			const FCitySimulation& Sim = City->GetSim();
			const TArray<int64>& Income = Sim.GetEconomy().GetProjection().TaxIncome;
			return FText::FromString(FString::Printf(TEXT("%s: %s   imposto %d%%"), *Sim.GetData().Zones.Types[Zone].Name,
				*QuadraFormat::Money(Income.IsValidIndex(Zone) ? Income[Zone] : 0, Sim.GetData().General.Currency), Sim.GetEconomy().GetTax(Zone)));
		};
		Rows->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0.f, 0.f, Gap * 2.f, 0.f)
			[
				SNew(STextBlock).Text_Lambda(ZoneLine).Font(FCoreStyle::GetDefaultFontStyle("Regular", FontSize - 1)).ColorAndOpacity(FSlateColor(TextColor))
			]
			+ SHorizontalBox::Slot().AutoWidth()[MakeButton(TEXT("−"), []() { return false; }, [this, Zone]() { ChangeTax(Zone, -1); })]
			+ SHorizontalBox::Slot().AutoWidth().Padding(Gap * 0.5f, 0.f, 0.f, 0.f)[MakeButton(TEXT("+"), []() { return false; }, [this, Zone]() { ChangeTax(Zone, 1); })]
		];
	}
	Rows->AddSlot().AutoHeight().Padding(0.f, Gap, 0.f, 0.f)
	[
		SNew(STextBlock).Text(TAttribute<FText>::CreateSP(this, &SQuadraHud::BudgetSummaryText))
		.Font(FCoreStyle::GetDefaultFontStyle("Regular", FontSize - 1)).ColorAndOpacity(FSlateColor(DimColor))
	];
	return MakePanel(Rows);
}

void SQuadraHud::ChangeTax(int32 Zone, int32 Delta)
{
	if (City.IsValid() && City->IsReady())
	{
		City->Enqueue(MakeUnique<FCmdSetTax>(Zone, City->GetSim().GetEconomy().GetTax(Zone) + Delta));
	}
}

TSharedRef<SWidget> SQuadraHud::MakeGraphicsPanel()
{
	constexpr float LabelWidth = 190.f;
	constexpr float ValueWidth = 230.f;
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, Gap)[MakeText(FText::FromString(TEXT("Gráficos")), 0, true, TextColor)];
	for (int32 i = 0; i < QuadraGraphicsOptionCount; ++i)
	{
		const EQuadraGraphicsOption Option = static_cast<EQuadraGraphicsOption>(i);
		auto Blocked = [this, Option]() { return City.IsValid() ? City->GetGraphics().GetBlockedReason(Option) : FString(); };
		auto Change = [this, Option](int32 Delta)
		{
			if (City.IsValid() && City->IsReady())
			{
				City->GetGraphics().Step(Option, Delta);
			}
		};
		Rows->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(LabelWidth)
				[
					SNew(STextBlock).Text(FText::FromString(City->GetGraphics().GetLabel(Option)))
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", FontSize - 1)).ColorAndOpacity(FSlateColor(DimColor))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth()[MakeButton(TEXT("<"), []() { return false; }, [Change]() { Change(-1); })]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(ValueWidth).HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Text_Lambda([this, Option]() { return City.IsValid() ? FText::FromString(City->GetGraphics().GetValue(Option)) : FText::GetEmpty(); })
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", FontSize - 1))
					.ColorAndOpacity_Lambda([this, Blocked]() { return FSlateColor(Blocked().IsEmpty() ? TextColor : DimColor); })
				]
			]
			+ SHorizontalBox::Slot().AutoWidth()[MakeButton(TEXT(">"), []() { return false; }, [Change]() { Change(1); })]
		];
		// Por que a opção está travada nesta máquina (sem RTX 40, sem plugin, sem TSR...).
		Rows->AddSlot().AutoHeight().Padding(LabelWidth, 0.f, 0.f, 2.f)
		[
			SNew(STextBlock)
			.Visibility_Lambda([Blocked]() { return Blocked().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			.Text_Lambda([Blocked]() { return FText::FromString(Blocked()); })
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", FontSize - 3)).ColorAndOpacity(FSlateColor(HighlightColor))
			.WrapTextAt(LabelWidth + ValueWidth)
		];
	}
	return MakePanel(Rows);
}

FText SQuadraHud::BudgetSummaryText() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	const FCitySimulation& Sim = City->GetSim();
	const FEconomy& Economy = Sim.GetEconomy();
	const FString& Currency = Sim.GetData().General.Currency;
	const FMonthReport& Now = Economy.GetProjection();
	const FMonthReport& Last = Economy.GetLastMonth();
	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("Manutenção das estradas: %s"), *QuadraFormat::Money(Now.RoadUpkeep, Currency)));
	Lines.Add(FString::Printf(TEXT("Manutenção dos prédios: %s"), *QuadraFormat::Money(Now.BuildingUpkeep, Currency)));
	Lines.Add(FString::Printf(TEXT("Manutenção dos serviços: %s"), *QuadraFormat::Money(Now.ServiceUpkeep, Currency)));
	Lines.Add(FString::Printf(TEXT("Perdido no trânsito: %s (%.0f%% chegam ao trabalho a tempo)"), *QuadraFormat::Money(Now.TrafficLoss, Currency),
		Economy.GetCommuteEfficiency() * 100.0));
	Lines.Add(FString::Printf(TEXT("Saldo do mês: %s"), *QuadraFormat::Money(Now.Balance(), Currency)));
	if (Last.Month > 0)
	{
		Lines.Add(FString::Printf(TEXT("Mês passado (%02d/%d): %s"), Last.Month, Last.Year, *QuadraFormat::Money(Last.Balance(), Currency)));
	}
	if (Economy.GetMonthsInRed() > 0)
	{
		Lines.Add(FString::Printf(TEXT("No vermelho há %d mês(es); com %d a cidade quebra"), Economy.GetMonthsInRed(), Sim.GetData().Economy.BankruptMonths));
	}
	return FText::FromString(FString::Join(Lines, TEXT("\n")));
}

FText SQuadraHud::BankruptText() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	return FText::FromString(FString::Printf(TEXT("A cidade faliu: %d meses seguidos no vermelho. O tempo parou; carregue um save (quadra.Carregar nome)."),
		City->GetSim().GetEconomy().GetMonthsInRed()));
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
	const FCityStats& S = City->GetSim().GetEconomy().GetStats();
	return FText::FromString(FString::Printf(TEXT("População %s · empregos %s de %s"), *QuadraFormat::Integer(S.Residents),
		*QuadraFormat::Integer(S.Employed), *QuadraFormat::Integer(S.Jobs)));
}

FText SQuadraHud::MilestoneText() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	const FCitySimulation& Sim = City->GetSim();
	const FCityData& Data = Sim.GetData();
	const FProgression& Progress = Sim.GetProgression();
	const TArray<FMilestone>& Milestones = Data.Progression.Milestones;
	const FString Current = Milestones.IsValidIndex(Progress.GetReached()) ? Milestones[Progress.GetReached()].Name : FString();
	const int32 Next = Progress.GetNext(Data);
	if (Next == INDEX_NONE)
	{
		return FText::FromString(FString::Printf(TEXT("%s · todos os marcos alcançados"), *Current));
	}
	return FText::FromString(FString::Printf(TEXT("%s · próximo: %s com %s habitantes (libera %s)"), *Current, *Milestones[Next].Name,
		*QuadraFormat::Integer(Milestones[Next].Population), *FProgression::DescribeUnlocks(Data, Next)));
}

bool SQuadraHud::IsToastVisible() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return false;
	}
	const FCitySimulation& Sim = City->GetSim();
	const int32 Reached = Sim.GetProgression().GetReached();
	if (SeenMilestone == INDEX_NONE)
	{
		SeenMilestone = Reached;
	}
	if (Reached > SeenMilestone)
	{
		// Marco novo: o aviso fica uns segundos no alto da tela.
		constexpr double ToastSeconds = 6.0;
		const FMilestone& M = Sim.GetData().Progression.Milestones[Reached];
		ToastMessage = FString::Printf(TEXT("Novo marco: %s! Liberou %s."), *M.Name, *FProgression::DescribeUnlocks(Sim.GetData(), Reached));
		ToastUntil = FPlatformTime::Seconds() + ToastSeconds;
		SeenMilestone = Reached;
	}
	return FPlatformTime::Seconds() < ToastUntil;
}

FText SQuadraHud::MilestoneToastText() const
{
	return FText::FromString(ToastMessage);
}

FText SQuadraHud::MapLegendText() const
{
	if (!City.IsValid())
	{
		return FText::GetEmpty();
	}
	const EQuadraMap Map = City->GetMapMode();
	const TCHAR* Help = TEXT("");
	switch (Map)
	{
	case EQuadraMap::LandValue: Help = TEXT("Vermelho barato, verde caro. Sobe com serviço, cai com poluição."); break;
	case EQuadraMap::Pollution: Help = TEXT("A indústria polui; a poluição espalha e some aos poucos."); break;
	case EQuadraMap::Police:
	case EQuadraMap::Fire:
	case EQuadraMap::Health:
	case EQuadraMap::Garbage: Help = TEXT("Azul: aonde o serviço chega."); break;
	case EQuadraMap::Power:
	case EQuadraMap::Water: Help = TEXT("Verde: prédios atendidos. Vermelho: sem."); break;
	case EQuadraMap::Traffic: Help = TEXT("Ruas pela ocupação: verde livre, vermelho cheia."); break;
	default: break;
	}
	return FText::FromString(FString::Printf(TEXT("Mapa: %s (M troca)\n%s"), QuadraMapName(Map), Help));
}

TSharedRef<SWidget> SQuadraHud::MakeMapLegend()
{
	constexpr float Swatch = 18.f;
	const FQuadraVisualConfig& Visual = City->GetPresentation().Visual;
	auto Ramp = [this, &Visual]() -> const FQuadraRamp*
	{
		switch (City.IsValid() ? City->GetMapMode() : EQuadraMap::None)
		{
		case EQuadraMap::LandValue: return &Visual.ValueRamp;
		case EQuadraMap::Pollution: return &Visual.PollutionRamp;
		case EQuadraMap::Power:
		case EQuadraMap::Water: return &Visual.UtilityRamp;
		case EQuadraMap::Traffic: return &Visual.TrafficRamp;
		default: return nullptr;
		}
	};
	TSharedRef<SHorizontalBox> Swatches = SNew(SHorizontalBox);
	for (int32 i = 0; i < 3; ++i)
	{
		Swatches->AddSlot().AutoWidth().Padding(i > 0 ? 2.f : 0.f, 0.f, 0.f, 0.f)
		[
			SNew(SBox).WidthOverride(Swatch * 2.f).HeightOverride(Swatch)
			[
				SNew(SImage).Image(&BarBrush).ColorAndOpacity_Lambda([this, Ramp, i]()
				{
					const FQuadraRamp* R = Ramp();
					if (!R)
					{
						return FSlateColor(City.IsValid() ? City->GetPresentation().Visual.CoverageColor : FLinearColor::Blue);
					}
					return FSlateColor(i == 0 ? R->Low : i == 1 ? R->Mid : R->High);
				})
			]
		];
	}
	return MakePanel(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[MakeText(TAttribute<FText>::CreateSP(this, &SQuadraHud::MapLegendText), -1, false, TextColor)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, Gap, 0.f, 0.f)[Swatches]);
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
	const FCityStats& Stats = Sim.GetEconomy().GetStats();
	Lines.Add(FString::Printf(TEXT("moradores %lld/%lld  trabalhadores %lld  vagas %lld  desemprego %.0f%%"),
		Stats.Residents, Stats.HousingCapacity, Stats.Workforce, Stats.Jobs, Stats.UnemploymentRate() * 100.0));
	TArray<FString> DemandParts;
	for (int32 Zone = 0; Zone < Sim.GetData().Zones.Types.Num(); ++Zone)
	{
		DemandParts.Add(FString::Printf(TEXT("%s %+.2f"), *Sim.GetData().Zones.Types[Zone].Id.Left(3), Sim.GetEconomy().GetDemand(Zone)));
	}
	Lines.Add(FString::Printf(TEXT("demanda: %s  mês: %+lld"), *FString::Join(DemandParts, TEXT(", ")), Sim.GetEconomy().GetProjection().Balance()));
	const FProgression& Progress = Sim.GetProgression();
	const FLandValueGrid& Land = Sim.GetLandValue();
	const TArray<FMilestone>& Milestones = Sim.GetData().Progression.Milestones;
	Lines.Add(FString::Printf(TEXT("marco: %s (maior população %lld)  terreno: poluição máxima %.2f, subiram %lld, desceram %lld  mapa: %s"),
		Milestones.IsValidIndex(Progress.GetReached()) ? *Milestones[Progress.GetReached()].Id : TEXT("-"), Progress.GetBestPopulation(),
		Land.GetMaxPollution(), Land.GetLevelUps(), Land.GetLevelDowns(), QuadraMapId(City->GetMapMode())));
	const FCityServices& Services = Sim.GetServices();
	TArray<FString> ServiceParts;
	for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
	{
		const FServiceTotals& T = Services.GetTotals(static_cast<EServiceKind>(Kind));
		ServiceParts.Add(FString::Printf(TEXT("%s %.0f/%.0f (sem %d)"), *FString(ServiceKindId(static_cast<EServiceKind>(Kind))).Left(3), T.Used, T.Capacity, T.Unserved));
	}
	Lines.Add(FString::Printf(TEXT("serviços: %s"), *FString::Join(ServiceParts, TEXT(", "))));
	Lines.Add(FString::Printf(TEXT("redes %d  abandonados %d"), Services.NumComponents(), Services.GetAbandoned()));
	const FTrafficStats& Traffic = Sim.GetTraffic().GetStats();
	Lines.Add(FString::Printf(TEXT("trânsito: %d veículos, %.0f km/h de média, chegaram %lld (atrasadas %lld), desistiram %lld, sem caminho %lld"),
		Traffic.Vehicles, Traffic.MeanSpeedKmh, Traffic.Arrived, Traffic.Late, Traffic.GaveUp, Traffic.NoRoute));
	Lines.Add(FString::Printf(TEXT("    a tempo: trabalho %.0f%%, compras %.0f%%  rotas: cache %lld/%lld"),
		Traffic.CommuteEfficiency * 100.0, Traffic.ShoppingEfficiency * 100.0, Traffic.CacheHits, Traffic.CacheHits + Traffic.CacheMisses));
	// Duas linhas: a escolha e o que o motor recebeu; numa só ela alarga o painel do dinheiro.
	Lines.Add(FString::Printf(TEXT("gráficos: %s"), *City->GetGraphics().Describe().Replace(TEXT(" | "), TEXT("\n    "))));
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
