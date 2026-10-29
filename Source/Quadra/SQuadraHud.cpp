#include "SQuadraHud.h"
#include "QuadraCitySubsystem.h"
#include "QuadraFormat.h"
#include "QuadraPlayerController.h"
#include "QuadraUi.h"
#include "EconomyCommands.h"
#include "Misc/App.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr float ScreenMargin = FQuadraUi::S4;
	/** A régua fica entre estes tamanhos na tela (unidades do Slate). */
	constexpr float RulerMinWidth = 90.f;
	constexpr float RulerMaxWidth = 220.f;
	constexpr float RulerHeight = 6.f;
	/** Abaixo desta largura (unidades do Slate) os painéis de cima não cabem lado a lado. */
	constexpr float NarrowWidth = 1400.f;
	constexpr float NarrowRulerLift = 96.f;
}

void SQuadraHud::Construct(const FArguments& InArgs)
{
	City = InArgs._City;
	Controller = InArgs._Controller;
	Ui = InArgs._Ui;
	const FQuadraUi& U = *Ui;

	const UQuadraCitySubsystem* CitySubsystem = City.Get();
	const bool bReady = CitySubsystem && CitySubsystem->IsReady();
	auto Text = [this](FText (SQuadraHud::*Getter)() const)
	{
		return TAttribute<FText>::CreateSP(this, Getter);
	};
	auto Shown = [bReady](bool bShow) { return bReady && bShow ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; };

	ChildSlot
	[
		SNew(SOverlay)
		// No menu principal a partida ainda não começou: só o menu aparece.
		.Visibility_Lambda([this]() { return City.IsValid() && City->GetMenu() == EQuadraMenu::Main ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible; })

		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(ScreenMargin)
		[
			SNew(SVerticalBox)
			.Visibility(Shown(true))
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
			[
				U.Panel(SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[U.Caption(TEXT("Caixa"))]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Text(Text(&SQuadraHud::MoneyText))
							.Font(U.Font(true, U.TitleSize))
							.ColorAndOpacity_Lambda([this]() { return FSlateColor(City.IsValid() && City->IsReady() && City->GetSim().GetMoney() < 0 ? Ui->Error : Ui->Text); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, 0.f)[U.TextBlock(Text(&SQuadraHud::PopulationText), U.SmallSize, false, FSlateColor(U.Text))]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, 0.f)[U.TextBlock(Text(&SQuadraHud::MilestoneText), U.SmallSize, false, FSlateColor(U.Dim), 420.f)]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S3, 0.f, 0.f).HAlign(HAlign_Left)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth()
							[
								U.Button(FText::FromString(TEXT("Orçamento  B")),
									[this]() { if (City.IsValid()) { City->SetBudgetVisible(!City->IsBudgetVisible()); } },
									[this]() { return City.IsValid() && City->IsBudgetVisible(); })
							]
							+ SHorizontalBox::Slot().AutoWidth().Padding(FQuadraUi::S2, 0.f, 0.f, 0.f)
							[
								U.Button(FText::FromString(TEXT("Mapas  M")),
									[this]() { if (City.IsValid()) { City->CycleMapMode(); } },
									[this]() { return City.IsValid() && City->GetMapMode() != EQuadraMap::None; })
							]
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(FQuadraUi::S5, 0.f, 0.f, 0.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S1)[U.Caption(TEXT("Demanda"))]
						+ SVerticalBox::Slot().AutoHeight()[bReady ? MakeDemandBars() : SNullWidget::NullWidget]
					])
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, FQuadraUi::S2, 0.f, 0.f)
			[
				SNew(SBox)
				.Visibility_Lambda([this]() { return bNarrow ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
				[
					MakeDatePanel(bReady)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, FQuadraUi::S2, 0.f, 0.f)
			[
				SNew(SBox)
				.Visibility_Lambda([this]() { return City.IsValid() && City->IsBudgetVisible() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
				[
					bReady ? MakeBudgetPanel() : SNullWidget::NullWidget
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, FQuadraUi::S2, 0.f, 0.f)
			[
				SNew(SBox)
				.Visibility_Lambda([this]() { return City.IsValid() && City->IsOverlayVisible() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				[
					U.Panel(SNew(STextBlock).Text(Text(&SQuadraHud::OverlayText)).Font(U.Mono(U.LabelSize)).ColorAndOpacity(FSlateColor(U.Text)))
				]
			]
		]

		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(ScreenMargin)
		[
			SNew(SBox)
			.Visibility_Lambda([this, bReady]() { return bReady && !bNarrow ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			[
				MakeDatePanel(bReady)
			]
		]

		// Painel de gráficos no meio da tela: nos cantos ele cobre o F3 e o orçamento no monitor em pé.
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(ScreenMargin)
		[
			SNew(SBox)
			.Visibility_Lambda([this, bReady]() { return bReady && City.IsValid() && City->IsGraphicsPanelVisible() && !City->IsMenuOpen() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			[
				U.Panel(SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[U.Caption(TEXT("F10 fecha"))]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S3)[U.Title(TEXT("Gráficos"))]
					+ SVerticalBox::Slot().AutoHeight()[bReady ? U.GraphicsRows(190.f, 230.f) : SNullWidget::NullWidget],
					FMargin(FQuadraUi::S5, FQuadraUi::S4))
			]
		]

		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(ScreenMargin)
		[
			SNew(SBox)
			.Visibility(Shown(true))
			[
				U.Panel(SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[MakeToolButtons()]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, FQuadraUi::S2, 0.f, 0.f)
					[
						U.TextBlock(Text(&SQuadraHud::ToolStatusText), U.SmallSize, false, FSlateColor(U.Dim))
					])
			]
		]

		// Em tela estreita a barra de ferramentas ocupa a largura toda: a régua sobe acima dela.
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom)
			.Padding(TAttribute<FMargin>::CreateLambda([this]() { return FMargin(ScreenMargin, ScreenMargin, ScreenMargin, ScreenMargin + (bNarrow ? NarrowRulerLift : 0.f)); }))
		[
			SNew(SBox)
			.Visibility_Lambda([this, bReady]() { return bReady && RulerMeters > 0.0 ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
			[
				MakeRuler()
			]
		]

		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(ScreenMargin)
		[
			SNew(SBox)
			.Visibility(bReady ? EVisibility::Collapsed : EVisibility::HitTestInvisible)
			[
				U.Panel(U.TextBlock(Text(&SQuadraHud::ErrorText), U.SmallSize, false, FSlateColor(U.Error)))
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
				U.Panel(SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[U.Caption(TEXT("Marco alcançado"))]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[U.TextBlock(Text(&SQuadraHud::MilestoneToastText), U.FontSize + 2, true, FSlateColor(U.Action))])
			]
		]

		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(ScreenMargin)
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return City.IsValid() && City->IsReady() && City->GetSim().GetEconomy().IsBankrupt() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				U.Panel(U.TextBlock(Text(&SQuadraHud::BankruptText), U.FontSize + 2, true, FSlateColor(U.Error)))
			]
		]
	];
}

TSharedRef<SWidget> SQuadraHud::MakeDatePanel(bool bReady)
{
	const FQuadraUi& U = *Ui;
	return U.Panel(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, FQuadraUi::S4, 0.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[U.Caption(TEXT("Data"))]
			+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(TAttribute<FText>::CreateSP(this, &SQuadraHud::DateText), U.FontSize + 2, true, FSlateColor(U.Text))]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			bReady ? MakeSpeedButtons() : SNullWidget::NullWidget
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S4, 0.f, 0.f, 0.f)
		[
			U.Button(FText::FromString(TEXT("Gráficos  F10")),
				[this]() { if (City.IsValid()) { City->SetGraphicsPanelVisible(!City->IsGraphicsPanelVisible()); } },
				[this]() { return City.IsValid() && City->IsGraphicsPanelVisible(); })
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S2, 0.f, 0.f, 0.f)
		[
			U.Button(FText::FromString(TEXT("Menu  Esc")),
				[this]() { if (City.IsValid()) { City->OpenMenu(EQuadraMenu::Pause); } })
		]);
}

void SQuadraHud::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	DpiScale = FMath::Max(0.1f, AllottedGeometry.Scale);
	bNarrow = AllottedGeometry.GetLocalSize().X < NarrowWidth;
	UpdateRuler();
}

void SQuadraHud::UpdateRuler()
{
	RulerMeters = 0.0;
	AQuadraPlayerController* PC = Controller.Get();
	if (!PC || !City.IsValid() || !City->IsReady())
	{
		return;
	}
	int32 Width = 0, Height = 0;
	PC->GetViewportSize(Width, Height);
	if (Width <= 0 || Height <= 0)
	{
		return;
	}
	// Metros por pixel no meio da tela: dois raios, 100 px um do outro, até o chão (Z = 0).
	constexpr float ProbePixels = 100.f;
	auto Ground = [PC](const FVector2D& Screen, FVector& Out)
	{
		FVector Origin, Dir;
		if (!PC->DeprojectScreenPositionToWorld(Screen.X, Screen.Y, Origin, Dir) || Dir.Z > -KINDA_SMALL_NUMBER)
		{
			return false;
		}
		Out = Origin + Dir * (-Origin.Z / Dir.Z);
		return true;
	};
	const FVector2D Center(Width * 0.5, Height * 0.5);
	FVector A, B;
	if (!Ground(Center, A) || !Ground(Center + FVector2D(ProbePixels, 0.0), B))
	{
		return;
	}
	const double MetersPerPixel = FVector::Dist(A, B) / QuadraUnitsPerMeter / ProbePixels;
	if (MetersPerPixel <= 0.0)
	{
		return;
	}
	// Comprimento redondo (1, 2 ou 5 vezes potência de 10) que caiba entre os limites da tela.
	const double MetersPerUnit = MetersPerPixel * DpiScale;
	const double Wanted = MetersPerUnit * RulerMaxWidth;
	const double Power = FMath::Pow(10.0, FMath::FloorToDouble(FMath::LogX(10.0, Wanted)));
	double Meters = Power;
	for (const double Step : { 5.0, 2.0, 1.0 })
	{
		if (Step * Power <= Wanted)
		{
			Meters = Step * Power;
			break;
		}
	}
	RulerMeters = Meters;
	RulerWidth = FMath::Clamp(static_cast<float>(Meters / MetersPerUnit), RulerMinWidth * 0.5f, RulerMaxWidth);
}

FText SQuadraHud::RulerText(int32 Part) const
{
	const double Value = RulerMeters * Part * 0.5;
	if (Part == 0)
	{
		return FText::FromString(TEXT("0"));
	}
	const bool bKm = RulerMeters >= 1000.0;
	const double Shown = bKm ? Value / 1000.0 : Value;
	const FString Number = FMath::IsNearlyEqual(Shown, FMath::RoundToDouble(Shown)) ? FString::Printf(TEXT("%.0f"), Shown) : FString::Printf(TEXT("%.1f"), Shown);
	return FText::FromString(Part == 2 ? Number + (bKm ? TEXT(" km") : TEXT(" m")) : Number);
}

TSharedRef<SWidget> SQuadraHud::MakeRuler()
{
	const FQuadraUi& U = *Ui;
	auto Half = [this]() { return FOptionalSize(RulerWidth * 0.5f); };
	auto Label = [this, &U](int32 Part)
	{
		return SNew(STextBlock).Text_Lambda([this, Part]() { return RulerText(Part); }).Font(U.Mono(U.LabelSize)).ColorAndOpacity(FSlateColor(U.Text));
	};
	// Régua de mapa: meia barra cheia, meia vazada, com o zero, o meio e o total escritos embaixo.
	return U.Panel(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S1)[U.Caption(TEXT("Escala"))]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride_Lambda(Half).HeightOverride(RulerHeight)
				[
					SNew(SImage).Image(U.Solid()).ColorAndOpacity(FSlateColor(U.Text))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride_Lambda(Half).HeightOverride(RulerHeight)
				[
					SNew(SBorder).BorderImage(U.Solid()).BorderBackgroundColor(FSlateColor(U.Text)).Padding(1.f)
					[
						SNew(SImage).Image(U.Solid()).ColorAndOpacity(FSlateColor(U.Paper.CopyWithNewOpacity(1.f)))
					]
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, 0.f)
		[
			SNew(SBox).WidthOverride_Lambda([this]() { return FOptionalSize(RulerWidth + 40.f); })
			[
				SNew(SOverlay)
				+ SOverlay::Slot().HAlign(HAlign_Left)[Label(0)]
				+ SOverlay::Slot().HAlign(HAlign_Left).Padding(TAttribute<FMargin>::CreateLambda([this]() { return FMargin(RulerWidth * 0.5f - 8.f, 0.f, 0.f, 0.f); }))[Label(1)]
				+ SOverlay::Slot().HAlign(HAlign_Left).Padding(TAttribute<FMargin>::CreateLambda([this]() { return FMargin(RulerWidth - 8.f, 0.f, 0.f, 0.f); }))[Label(2)]
			]
		], FMargin(FQuadraUi::S3, FQuadraUi::S2));
}

TSharedRef<SWidget> SQuadraHud::MakeDemandBars()
{
	constexpr float BarWidth = 20.f;
	constexpr float HalfHeight = 30.f;
	const FQuadraUi& U = *Ui;
	const FCityData& Data = City->GetSim().GetData();
	const FQuadraVisualConfig& Visual = City->GetPresentation().Visual;
	ZoneColors.Reset();
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
	{
		const FLinearColor* Found = Visual.ZoneCellColors.Find(Data.Zones.Types[Zone].Id);
		ZoneColors.Add(Found ? Found->CopyWithNewOpacity(1.f) : FLinearColor::White);
		auto Height = [this, Zone, HalfHeight](bool bPositive)
		{
			const double Demand = City.IsValid() && City->IsReady() ? City->GetSim().GetEconomy().GetDemand(Zone) : 0.0;
			return FOptionalSize(static_cast<float>(FMath::Max(0.0, bPositive ? Demand : -Demand)) * HalfHeight);
		};
		Row->AddSlot().AutoWidth().Padding(Zone > 0 ? FQuadraUi::S2 : 0.f, 0.f, 0.f, 0.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SOverlay)
				// Trilho da altura toda, para a barra ser lida como medidor.
				+ SOverlay::Slot()
				[
					SNew(SBox).WidthOverride(BarWidth).HeightOverride(HalfHeight * 2.f + 1.f)
					[
						SNew(SImage).Image(U.Solid()).ColorAndOpacity(FSlateColor(U.Border))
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
								SNew(SImage).Image(U.Solid()).ColorAndOpacity(FSlateColor(ZoneColors[Zone]))
							]
						]
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SBox).WidthOverride(BarWidth).HeightOverride(1.f)
						[
							SNew(SImage).Image(U.Solid()).ColorAndOpacity(FSlateColor(U.Text))
						]
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SBox).WidthOverride(BarWidth).HeightOverride(HalfHeight).VAlign(VAlign_Top)
						[
							SNew(SBox).HeightOverride_Lambda([Height]() { return Height(false); })
							[
								SNew(SImage).Image(U.Solid()).ColorAndOpacity(FSlateColor(ZoneColors[Zone] * 0.6f))
							]
						]
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, FQuadraUi::S1, 0.f, 0.f)
			[
				SNew(STextBlock).Text(FText::FromString(Data.Zones.Types[Zone].Name.Left(1).ToUpper())).Font(U.Mono(U.LabelSize)).ColorAndOpacity(FSlateColor(U.Dim))
			]
		];
	}
	return Row;
}

TSharedRef<SWidget> SQuadraHud::MakeBudgetPanel()
{
	const FQuadraUi& U = *Ui;
	const FCityData& Data = City->GetSim().GetData();
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	Rows->AddSlot().AutoHeight()[U.Caption(TEXT("Projeção do mês"))];
	Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S2)[U.TextBlock(FText::FromString(TEXT("Orçamento")), U.FontSize + 2, true, FSlateColor(U.Text))];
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
		Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S1 * 0.5f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0.f, 0.f, FQuadraUi::S4, 0.f)
			[
				SNew(STextBlock).Text_Lambda(ZoneLine).Font(U.Font(false, U.SmallSize)).ColorAndOpacity(FSlateColor(U.Text))
			]
			+ SHorizontalBox::Slot().AutoWidth()[U.Button(FText::FromString(TEXT("−")), [this, Zone]() { ChangeTax(Zone, -1); }, nullptr, EQuadraButton::Normal, true, 32.f)]
			+ SHorizontalBox::Slot().AutoWidth().Padding(FQuadraUi::S1, 0.f, 0.f, 0.f)[U.Button(FText::FromString(TEXT("+")), [this, Zone]() { ChangeTax(Zone, 1); }, nullptr, EQuadraButton::Normal, true, 32.f)]
		];
	}
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S3)[U.Rule()];
	Rows->AddSlot().AutoHeight()
	[
		SNew(STextBlock).Text(TAttribute<FText>::CreateSP(this, &SQuadraHud::BudgetSummaryText))
		.Font(U.Font(false, U.SmallSize)).ColorAndOpacity(FSlateColor(U.Dim))
	];
	return U.Panel(Rows);
}

void SQuadraHud::ChangeTax(int32 Zone, int32 Delta)
{
	if (City.IsValid() && City->IsReady())
	{
		City->Enqueue(MakeUnique<FCmdSetTax>(Zone, City->GetSim().GetEconomy().GetTax(Zone) + Delta));
	}
}

TSharedRef<SWidget> SQuadraHud::MakeSpeedButtons()
{
	const FQuadraUi& U = *Ui;
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	const FCityClock& Clock = City->GetSim().GetClock();
	for (int32 i = 0; i < Clock.GetSpeedCount(); ++i)
	{
		Row->AddSlot().AutoWidth().Padding(i > 0 ? FQuadraUi::S1 : 0.f, 0.f, 0.f, 0.f)
		[
			U.Button(FText::FromString(Clock.GetSpeed(i).Id),
				[this, i]() { if (City.IsValid()) { City->SetSpeedIndex(i); } },
				[this, i]() { return City.IsValid() && City->IsReady() && City->GetSim().GetClock().GetSpeedIndex() == i; },
				EQuadraButton::Normal, true, 48.f)
		];
	}
	return Row;
}

TSharedRef<SWidget> SQuadraHud::MakeToolButtons()
{
	const FQuadraUi& U = *Ui;
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	if (!Controller.IsValid())
	{
		return Row;
	}
	for (int32 i = 0; i < QuadraToolCount; ++i)
	{
		const EQuadraTool Tool = static_cast<EQuadraTool>(i);
		Row->AddSlot().AutoWidth().Padding(i > 0 ? FQuadraUi::S2 : 0.f, 0.f, 0.f, 0.f)
		[
			U.Button(FText::FromString(FString::Printf(TEXT("%d  %s"), i + 1, *Controller->GetTool(Tool).GetName())),
				[this, Tool]() { if (Controller.IsValid()) { Controller->SetActiveTool(Tool); } },
				[this, Tool]() { return Controller.IsValid() && Controller->GetActiveTool() == Tool; },
				EQuadraButton::Normal, true, 120.f)
		];
	}
	return Row;
}

TSharedRef<SWidget> SQuadraHud::MakeMapLegend()
{
	constexpr float Swatch = 16.f;
	const FQuadraUi& U = *Ui;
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
		Swatches->AddSlot().AutoWidth()
		[
			SNew(SBox).WidthOverride(Swatch * 3.f).HeightOverride(Swatch * 0.75f)
			[
				SNew(SImage).Image(U.Solid()).ColorAndOpacity_Lambda([this, Ramp, i]()
				{
					const FQuadraRamp* R = Ramp();
					if (!R)
					{
						return FSlateColor(City.IsValid() ? City->GetPresentation().Visual.CoverageColor.CopyWithNewOpacity(1.f) : FLinearColor::Blue);
					}
					return FSlateColor((i == 0 ? R->Low : i == 1 ? R->Mid : R->High).CopyWithNewOpacity(1.f));
				})
			]
		];
	}
	return U.Panel(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[U.Caption(TEXT("Legenda do mapa"))]
		+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(TAttribute<FText>::CreateSP(this, &SQuadraHud::MapLegendText), U.SmallSize, false, FSlateColor(U.Text), 360.f)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S2, 0.f, 0.f)[Swatches]);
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
	return FText::FromString(FString::Printf(TEXT("A cidade faliu: %d meses seguidos no vermelho. O tempo parou; carregue um save pelo menu (Esc)."),
		City->GetSim().GetEconomy().GetMonthsInRed()));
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
		City->GetSimMsPerFrame(), City->GetStepsPerSecond(), City->GetTargetStepsPerSecond(), City->LaggedRecently() ? TEXT("  atrasou no último segundo") : TEXT("")));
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
