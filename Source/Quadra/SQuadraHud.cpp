#include "SQuadraHud.h"
#include "WardCommands.h"
#include "SQuadraChart.h"
#include "Transit.h"
#include "TransitCommands.h"
#include "Education.h"
#include "EducationCommands.h"
#include "PoliticsCommands.h"
#include "BankCommands.h"
#include "CivicCommands.h"
#include "Condo.h"
#include "Unlocks.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "QuadraCitySubsystem.h"
#include "QuadraFormat.h"
#include "QuadraPlayerController.h"
#include "QuadraText.h"
#include "QuadraUi.h"
#include "QuadraNavigator.h"
#include "SQuadraPiece.h"
#include "QuadraPhotoMode.h"
#include "District.h"
#include "EconomyCommands.h"
#include "Misc/App.h"
#include "Internationalization/Culture.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SGridPanel.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Framework/Application/SlateApplication.h"

#define LOCTEXT_NAMESPACE "Quadra.Hud"

namespace
{
	/** Units of 1080p (the view is 2580 x 1080 at 3440 x 1440). */
	constexpr float ScreenMargin = FQuadraUi::S5;
	constexpr float PlateHeight = 104.f;
	constexpr float BodyTop = 156.f;
	constexpr float TrayWidth = 240.f;
	constexpr float TrayIconWidth = 78.f;
	constexpr float TileWidth = 181.f;
	constexpr float TileGap = 8.f;
	constexpr float RightWidth = 690.f;
	/** Under this width the alerts leave the top row; under the second one the interface gets compact. */
	constexpr float NarrowWidth = 2200.f;
	constexpr float CompactWidth = 1780.f;
	constexpr float TinyWidth = 1200.f;
	constexpr float RulerMinWidth = 90.f;
	constexpr float RulerMaxWidth = 200.f;
	/** Service names come in lower case, for the middle of a sentence. */
	FText Capitalized(const FText& Name)
	{
		const FString S = Name.ToString();
		return FText::AsCultureInvariant(S.Left(1).ToUpper() + S.Mid(1));
	}

	constexpr int32 MaxAlerts = 6;
	/** Text wraps at the width it gets (FQuadraUi::TextBlock). */
	constexpr float Wrap = -1.f;

	FText WeatherName(const FString& Id)
	{
		return Id == TEXT("limpo") ? LOCTEXT("TempoLimpo", "Limpo")
			: Id == TEXT("nublado") ? LOCTEXT("TempoNublado", "Nublado")
			: Id == TEXT("chuva") ? LOCTEXT("TempoChuva", "Chuva")
			: Id == TEXT("tempestade") ? LOCTEXT("TempoTempestade", "Tempestade")
			: Id == TEXT("neblina") ? LOCTEXT("TempoNeblina", "Neblina")
			: Id == TEXT("neve") ? LOCTEXT("TempoNeve", "Neve")
			: FText::AsCultureInvariant(Id);
	}

	EVisibility ShownIf(bool bShown)
	{
		return bShown ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
	}
}

void SQuadraHud::Construct(const FArguments& InArgs)
{
	City = InArgs._City;
	Controller = InArgs._Controller;
	Ui = InArgs._Ui;
	const FQuadraUi& U = *Ui;
	// Só os painéis pegam clique; o resto da tela é do mapa.
	SetVisibility(EVisibility::SelfHitTestInvisible);
	AddMetadata(MakeShared<FQuadraLayer>(FQuadraNavigator::HudPriority));

	const UQuadraCitySubsystem* CitySubsystem = City.Get();
	const bool bReady = CitySubsystem && CitySubsystem->IsReady();
	if (!bReady)
	{
		ChildSlot.HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(ScreenMargin)
		[
			U.Panel(U.TextBlock(TAttribute<FText>::CreateSP(this, &SQuadraHud::ErrorText), U.FontSize, false, FSlateColor(U.Error)))
		];
		return;
	}

	const TSharedRef<SWidget> Graphics = U.Panel(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S3)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[U.Title(LOCTEXT("Graficos", "Gráficos"))]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				U.Button(LOCTEXT("Fechar", "Fechar"), [this]() { if (City.IsValid()) { City->SetGraphicsPanelVisible(false); } }, nullptr,
					EQuadraButton::Normal, true, 0.f, Key(EQuadraAction::ToggleGraphics))
			]
		]
		+ SVerticalBox::Slot().AutoHeight()[U.GraphicsRows(360.f, 280.f)],
		FMargin(FQuadraUi::S5, FQuadraUi::S4));
	Graphics->AddMetadata(MakeShared<FQuadraLayer>(FQuadraNavigator::WindowPriority));

	ChildSlot
	[
		SNew(SOverlay)
		// No menu principal a partida ainda não começou: só o menu aparece. O jogador também pode esconder tudo.
		.Visibility_Lambda([this]()
		{
			// Atrás da pausa e do fim de jogo ele fica, apagado; atrás de uma tela larga sobrariam pedaços dele pelos lados.
			const EQuadraMenu Menu = City.IsValid() ? City->GetMenu() : EQuadraMenu::Main;
			const bool bBehind = Menu == EQuadraMenu::None || Menu == EQuadraMenu::Pause || Menu == EQuadraMenu::GameOver;
			const bool bHidden = City.IsValid() && (!bBehind || City->GetUserSettings().HudMode == EQuadraHudMode::None);
			return ShownIf(!bHidden);
		})

		// Em cima: a cidade à esquerda, os alertas no meio e o tempo à direita.
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Top).Padding(ScreenMargin)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)[MakeStatusPlate()]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Top).Padding(TAttribute<FMargin>::CreateLambda([this]() { return FMargin(bNarrow ? 0.f : FQuadraUi::S5, 0.f); }))
			[
				SNew(SBox).Visibility_Lambda([this]() { return ShownIf(!bNarrow); })[MakeAlerts(false)]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)[MakeRightColumn()]
		]
		// Na tela estreita os alertas descem para o vão ao lado do submenu.
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(TAttribute<FMargin>::CreateLambda([this]()
			{
				return FMargin(0.f, BodyTop, AreAlertsUnderButtons() || !RightColumn.IsValid() ? ScreenMargin : static_cast<float>(RightColumn->GetDesiredSize().X) + ScreenMargin * 2.f, 0.f);
			}))
		[
			SNew(SBox).Visibility_Lambda([this]() { return ShownIf(bNarrow && !City->IsBudgetVisible() && !IsCrowded() && !(bTiny && bMapPicker)); })
			.Padding(TAttribute<FMargin>::CreateLambda([this]() { return FMargin(0.f, AreAlertsUnderButtons() ? 64.f : 0.f, 0.f, 0.f); }))
			[
				MakeAlerts(true)
			]
		]

		// À esquerda: a bandeja de ferramentas e as peças da categoria aberta.
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(ScreenMargin, BodyTop, 0.f, ScreenMargin)
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return ShownIf(!City->IsBudgetVisible()); })
			[
				SAssignNew(BuildBarBox, SBox)[MakeBuildBar()]
			]
		]

		// Embaixo, no meio: o que está na mão e quanto custa; em cima dele, os avisos que passam.
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(TAttribute<FMargin>::CreateLambda([this]()
			{
				return FMargin(bTiny ? TrayIconWidth + ScreenMargin * 2.f : ScreenMargin, ScreenMargin, ScreenMargin, ScreenMargin);
			}))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SBox).MaxDesiredWidth(680.f)
				.Visibility_Lambda([this]() { return IsToastVisible() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				[
					U.Panel(SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							U.TextBlock(TAttribute<FText>::CreateLambda([this]() { return ToastTitle; }), U.BigSize, true, FSlateColor(U.Text), 620.f)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, 0.f)
						[
							U.TextBlock(TAttribute<FText>::CreateSP(this, &SQuadraHud::MilestoneToastText), U.FontSize, false, FSlateColor(U.Text), 620.f)
						], FMargin(FQuadraUi::S5, FQuadraUi::S3))
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, FQuadraUi::S3, 0.f, 0.f)[MakeToolChip()]
			// Com o controle na mão e nenhuma ferramenta: como se chega nos botões.
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SBox)
				.Visibility_Lambda([this]()
				{
					const bool bIdle = Controller.IsValid() && Controller->IsUsingPad() && Controller->GetActiveTool() == EQuadraTool::Select;
					return bIdle && !City->IsBudgetVisible() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
				})
				[
					U.Panel(U.TextBlock(LOCTEXT("DicaControle", "Direcional: botões    A: confirmar    B: voltar"), U.FontSize, false, FSlateColor(U.Text)), FMargin(20.f, 11.f))
				]
			]
		]

		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(ScreenMargin)
		[
			SNew(SVerticalBox)
			.Visibility_Lambda([this]() { return ShownIf(!City->IsBudgetVisible()); })
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
			[
				SNew(SBox)
				.Visibility_Lambda([this]() { return ShownIf(City->GetMapMode() != EQuadraMap::None && !IsCrowded()); })
				[
					MakeMapLegend()
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, FQuadraUi::S3, 0.f, 0.f)
			[
				SNew(SBox)
				.Visibility_Lambda([this]() { return RulerMeters > 0.0 && !bTiny && City->GetUserSettings().HudMode == EQuadraHudMode::Full ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				[
					MakeRuler()
				]
			]
		]

		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill).Padding(ScreenMargin, BodyTop, ScreenMargin, ScreenMargin)
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return ShownIf(City->IsBudgetVisible()); })
			[
				MakeBudgetWindow()
			]
		]

		// F3: ferramenta de desenvolvimento, só pela tecla ou pela aba Jogo das configurações.
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return City->IsOverlayVisible() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				U.Panel(U.TextBlock(TAttribute<FText>::CreateSP(this, &SQuadraHud::OverlayText), 12.f, false, FSlateColor(U.Text)))
			]
		]

		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(ScreenMargin)
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return ShownIf(City->IsGraphicsPanelVisible() && !City->IsMenuOpen()); })
			[
				Graphics
			]
		]

		// Falência: o tempo parou e só resta o menu.
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(ScreenMargin)
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return City->IsReady() && City->GetSim().GetEconomy().IsBankrupt() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				U.Panel(U.TextBlock(TAttribute<FText>::CreateSP(this, &SQuadraHud::BankruptText), U.BigSize, true, FSlateColor(U.Error), 640.f), FMargin(FQuadraUi::S6))
			]
		]

		// Mira do controle: sem mouse, a ferramenta age no meio da tela.
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(28.f).HeightOverride(28.f)
			.Visibility_Lambda([this]() { return Controller.IsValid() && Controller->IsUsingPad() && !City->IsMenuOpen() && !City->IsBudgetVisible() && !Ui->GetNavigator()->IsFocusVisible() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				SNew(SOverlay)
				+ SOverlay::Slot()[U.Glyph(EQuadraGlyph::Plus, FSlateColor(U.Text), 28.f)]
				+ SOverlay::Slot().Padding(1.5f)[U.Glyph(EQuadraGlyph::Plus, FSlateColor(FLinearColor::White), 25.f)]
			]
		]
	];
}

// ---------------------------------------------------------------- placas de cima

TSharedRef<SWidget> SQuadraHud::MakeStatusPlate()
{
	const FQuadraUi& U = *Ui;
	auto Full = [this]() { return !bCompact && City->GetUserSettings().HudMode == EQuadraHudMode::Full; };
	auto Divider = [&U]()
	{
		return SNew(SBox).WidthOverride(2.f).HeightOverride(PlateHeight - 28.f)[SNew(SImage).Image(U.Solid()).ColorAndOpacity(FSlateColor(U.Border))];
	};
	auto Share = [this, &U](const FText& Name, TFunction<double()> Value)
	{
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				U.TextBlock(TAttribute<FText>::CreateLambda([Value]() { return QuadraFormat::Percent(Value()); }), U.BigSize, true, FSlateColor(U.Text))
			]
			+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(Name, U.FontSize, false, FSlateColor(U.Dim))];
	};
	auto Balance = [this]() { return City->IsReady() ? City->GetSim().GetEconomy().GetProjection().Balance() : int64(0); };
	return U.Panel(SNew(SBox).HeightOverride(PlateHeight).VAlign(VAlign_Center)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).MinDesiredWidth(196.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					U.TextBlock(TAttribute<FText>::CreateSP(this, &SQuadraHud::MoneyText), U.TitleSize, true,
						TAttribute<FSlateColor>::CreateLambda([this]() { return FSlateColor(City->IsReady() && City->GetSim().GetMoney() < 0 ? Ui->Error : Ui->Text); }))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					U.TextBlock(TAttribute<FText>::CreateLambda([this, Balance]()
						{
							const int64 Value = Balance();
							const FText Money = QuadraFormat::Money(Value, City->GetSim().GetData().General.Currency);
							return FText::Format(Value > 0 ? LOCTEXT("GanhaPorMes", "+{0} por mês") : LOCTEXT("PerdePorMes", "{0} por mês"), Money);
						}), U.FontSize, true, TAttribute<FSlateColor>::CreateLambda([this, Balance]() { return FSlateColor(Balance() < 0 ? Ui->Error : Ui->Success); }))
				]
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S5, 0.f)[Divider()]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).MinDesiredWidth_Lambda([this]() { return FOptionalSize(bTiny ? 0.f : 280.f); }).MaxDesiredWidth(360.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)
					[
						U.TextBlock(TAttribute<FText>::CreateLambda([this]() { return QuadraFormat::Integer(City->GetSim().GetPopulation()); }), U.BigSize, true, FSlateColor(U.Text))
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(FQuadraUi::S2, 0.f, 0.f, 1.f)
					[
						SNew(SBox).Visibility_Lambda([this]() { return bTiny ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
						[
							U.TextBlock(LOCTEXT("Moradores", "moradores"), U.FontSize, false, FSlateColor(U.Dim))
						]
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox).Visibility_Lambda([this]() { return bTiny ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
					[
						U.TextBlock(LOCTEXT("Moradores", "moradores"), U.FontSize, false, FSlateColor(U.Dim))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S1)
				[
					SNew(SBox).Visibility_Lambda([this]() { return bTiny ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
					[
					U.Bar([this]()
					{
						const FCitySimulation& Sim = City->GetSim();
						const FProgression& Progress = Sim.GetProgression();
						const TArray<FMilestone>& Steps = Sim.GetData().Progression.Milestones;
						const int32 Next = Progress.GetNext(Sim.GetData());
						if (!Steps.IsValidIndex(Next))
						{
							return 1.0;
						}
						const double From = Steps.IsValidIndex(Progress.GetReached()) ? Steps[Progress.GetReached()].Population : 0.0;
						return (Sim.GetPopulation() - From) / FMath::Max(1.0, Steps[Next].Population - From);
					}, FSlateColor(U.Text), 10.f)
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox).Visibility_Lambda([this]() { return bTiny ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
					[
						U.TextBlock(TAttribute<FText>::CreateSP(this, &SQuadraHud::MilestoneText), U.FontSize, false, FSlateColor(U.Dim))
					]
				]
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SHorizontalBox)
			.Visibility_Lambda([Full]() { return Full() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S5, 0.f)[Divider()]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				Share(LOCTEXT("Felizes", "felizes"), [this]() { return City->GetSim().GetPolitics().GetHappiness(); })
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S5, 0.f, 0.f, 0.f)
			[
				Share(LOCTEXT("Aprovam", "aprovam"), [this]() { return City->GetSim().GetPolitics().GetApproval(); })
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S5, 0.f)[Divider()]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[MakeDemandBars()]
		]
	], FMargin(22.f, 0.f));
}

TSharedRef<SWidget> SQuadraHud::MakeRightColumn()
{
	const FQuadraUi& U = *Ui;
	auto Entry = [this, &U](const TSharedRef<SHorizontalBox>& Row, const FText& Name, TFunction<void()> OnClick, TFunction<bool()> IsActive, const TAttribute<FText>& KeyHint,
		const TAttribute<bool>& Enabled = true)
	{
		FQuadraPieceButton Args;
		Args.OnClick = MoveTemp(OnClick);
		Args.IsActive = IsActive;
		Args.Enabled = Enabled;
		Args.bShadow = true;
		Args.Padding = FMargin(FQuadraUi::S3, 5.f);
		Args.Content = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[U.TextBlock(Name, U.FontSize, false, U.PieceInk(IsActive, nullptr, EQuadraButton::Normal, Enabled))]
			+ SHorizontalBox::Slot().AutoWidth().Padding(FQuadraUi::S2, 0.f, 0.f, 0.f)
			[
				SNew(SBox).Visibility_Lambda([this, KeyHint]() { return bCompact || KeyHint.Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
				[
					U.KeyBadge(KeyHint, U.PieceInk(IsActive, nullptr, EQuadraButton::Normal, Enabled, true))
				]
			];
		return U.PieceButton(MoveTemp(Args));
	};
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	auto Add = [&Row](const TSharedRef<SWidget>& Widget) { Row->AddSlot().FillContentWidth(1.f).Padding(Row->NumSlots() > 0 ? 10.f : 0.f, 0.f, 0.f, 0.f)[Widget]; };
	Add(Entry(Row, LOCTEXT("BotaoOrcamentoSo", "Orçamento"), [this]() { City->SetBudgetVisible(!City->IsBudgetVisible()); },
		[this]() { return City->IsBudgetVisible(); }, Key(EQuadraAction::ToggleBudget)));
	// A tecla M troca de mapa em sequência; o botão abre a lista para escolher direto.
	Add(Entry(Row, LOCTEXT("BotaoMapasSo", "Mapas"), [this]() { bMapPicker = !bMapPicker; },
		[this]() { return bMapPicker || City->GetMapMode() != EQuadraMap::None; }, Key(EQuadraAction::NextMap)));
	if (City->GetSim().GetOptions().Sandbox.WeatherControl())
	{
		// Sandbox com clima (11.3): tempo e hora na mão.
		Add(Entry(Row, LOCTEXT("BotaoClima", "Clima"), [this]() { City->SetSandboxPanelVisible(!City->IsSandboxPanelVisible()); },
			[this]() { return City->IsSandboxPanelVisible(); }, FText::GetEmpty()));
	}
	// A foto em path tracing precisa de placa com ray tracing; sem ela o botão fica apagado.
	Add(Entry(Row, LOCTEXT("BotaoFoto", "Foto"), [this]() { if (Controller.IsValid()) { Controller->TakeUltraPhoto(); } }, nullptr, Key(EQuadraAction::PhotoUltra),
		TAttribute<bool>::CreateLambda([]() { return AQuadraPhotoMode::IsSupported(); })));
	Add(Entry(Row, LOCTEXT("BotaoMenuSo", "Menu"), [this]() { City->OpenMenu(EQuadraMenu::Pause); }, nullptr, Key(EQuadraAction::Menu)));

	auto Drop = [this](TFunction<bool()> Shown, const TSharedRef<SWidget>& Content)
	{
		return SNew(SBox).Padding(0.f, FQuadraUi::S3, 0.f, 0.f).Visibility_Lambda([this, Shown]() { return ShownIf(!City->IsBudgetVisible() && Shown()); })[Content];
	};
	return SAssignNew(RightColumn, SBox).MinDesiredWidth_Lambda([this]() { return FOptionalSize(bCompact ? 0.f : RightWidth); })
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[MakeTimePlate()]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S3, 0.f, 0.f)
		[
			SNew(SBox).Visibility_Lambda([this]() { return ShownIf(!City->IsBudgetVisible() && !IsCrowded()); })[Row]
		]
		+ SVerticalBox::Slot().AutoHeight()[Drop([this]() { return bMapPicker; }, MakeMapPicker())]
		+ SVerticalBox::Slot().AutoHeight()[Drop([this]() { return City->IsSandboxPanelVisible() && City->GetSim().GetOptions().Sandbox.WeatherControl(); }, MakeSandboxPanel())]
		// Ciclo 14: painel do prédio clicado.
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
		[
			Drop([this]()
			{
				const int32 Selected = Controller.IsValid() ? Controller->GetSelectedBuilding() : INDEX_NONE;
				const FRoadEdgeId Road = Controller.IsValid() ? Controller->GetSelectedRoad() : FRoadEdgeId();
				return City->IsReady() && (City->GetSim().GetBuildings().IsAlive(Selected) || City->GetSim().GetRoads().IsAlive(Road));
			}, MakeBuildingPanel())
		]
	];
}

TSharedRef<SWidget> SQuadraHud::MakeTimePlate()
{
	const FQuadraUi& U = *Ui;
	return U.Panel(SNew(SBox).HeightOverride(PlateHeight).VAlign(VAlign_Center)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(0.f, 0.f, FQuadraUi::S4, 0.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
			[
				U.TextBlock(TAttribute<FText>::CreateSP(this, &SQuadraHud::DateText), U.BigSize, true, FSlateColor(U.Text))
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
			[
				U.TextBlock(TAttribute<FText>::CreateLambda([this]()
				{
					// Ciclo 13: por uns segundos depois do salvamento automático.
					if (FPlatformTime::Seconds() - City->GetLastAutosaveTime() < 5.0)
					{
						return LOCTEXT("SalvoCurto", "cidade salva");
					}
					const FCitySimulation& Sim = City->GetSim();
					const TArray<FWeatherState>& States = Sim.GetData().Weather.States;
					const int32 State = Sim.GetWeather().GetCurrent();
					const FText Hour = FText::Format(LOCTEXT("HoraDoDia", "{0}h"), FMath::FloorToInt32(Sim.GetClock().GetHourOfDay()));
					return States.IsValidIndex(State) ? FText::Format(LOCTEXT("HoraETempo", "{0}, {1}"), Hour, WeatherName(States[State].Id).ToLower()) : Hour;
				}), U.FontSize, false, FSlateColor(U.Dim))
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[MakeSpeedButtons()]
	], FMargin(22.f, 0.f));
}

// ---------------------------------------------------------------- alertas e ferramenta na mão

TSharedRef<SWidget> SQuadraHud::MakeAlerts(bool bColumn)
{
	const FQuadraUi& U = *Ui;
	const TSharedRef<SWrapBox> Row = SNew(SWrapBox).UseAllottedSize(true).HAlign(HAlign_Center).InnerSlotPadding(FVector2D(FQuadraUi::S3, FQuadraUi::S2));
	const TSharedRef<SVerticalBox> Column = SNew(SVerticalBox);
	for (int32 i = 0; i < MaxAlerts; ++i)
	{
		FQuadraPieceButton Args;
		Args.bShadow = true;
		Args.Side = U.Error;
		Args.Padding = FMargin(FQuadraUi::S3, 4.f, FQuadraUi::S4, 4.f);
		Args.OnClick = [this, i]() { AnswerAlert(i); };
		Args.Content = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(30.f).HeightOverride(30.f)
				[
					SNew(SImage).ColorAndOpacity(FSlateColor(U.Error)).Image_Lambda([this, i]() { return Alerts.IsValidIndex(i) ? Ui->Icon(Alerts[i].Icon) : nullptr; })
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.f, 0.f, 0.f, 0.f)
			[
				U.TextBlock(TAttribute<FText>::CreateLambda([this, i]() { return Alerts.IsValidIndex(i) ? Alerts[i].Name : FText::GetEmpty(); }), U.FontSize, true, FSlateColor(U.Text))
			];
		const TSharedRef<SWidget> Chip = SNew(SBox).Tag(TEXT("urgente"))
			.Visibility_Lambda([this, i]() { return Alerts.IsValidIndex(i) ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })[U.PieceButton(MoveTemp(Args))];
		if (bColumn)
		{
			Column->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 0.f, 0.f, FQuadraUi::S2)[Chip];
		}
		else
		{
			Row->AddSlot()[Chip];
		}
	}
	return bColumn ? StaticCastSharedRef<SWidget>(Column) : StaticCastSharedRef<SWidget>(Row);
}

void SQuadraHud::AnswerAlert(int32 Index)
{
	if (!Alerts.IsValidIndex(Index))
	{
		return;
	}
	const FAlert Alert = Alerts[Index];
	// O clique leva aonde se resolve, e o aviso inteiro (com os números) aparece embaixo.
	ShowNotice(Alert.Name, Alert.Help, 9.0);
	if (Alert.bPolicies)
	{
		SetBudgetTab(EQuadraBudgetTab::Policies);
		City->SetBudgetVisible(true);
		return;
	}
	const int32 Category = City->GetPresentation().Menus.Categories.IndexOfByPredicate([&Alert](const FQuadraMenuCategory& C) { return C.Id == Alert.Category; });
	if (Category != INDEX_NONE && Controller.IsValid())
	{
		Controller->ChooseBarSlot(QuadraBarFixedSlots + Category);
	}
}

TSharedRef<SWidget> SQuadraHud::MakeToolChip()
{
	const FQuadraUi& U = *Ui;
	return SNew(SBox)
	.Visibility_Lambda([this]()
	{
		const bool bBuilding = Controller.IsValid() && Controller->GetActiveTool() != EQuadraTool::Select && !ToolStatusText().IsEmpty();
		return bBuilding && !City->IsBudgetVisible() && !(bTiny && bMapPicker) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
	})
	[
		U.Panel(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(30.f).HeightOverride(30.f)
				[
					SNew(SImage).ColorAndOpacity(FSlateColor(U.Text)).Image_Lambda([this]() { return Ui->Icon(ActiveIcon()); })
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S3, 0.f, 0.f, 0.f)
			[
				U.TextBlock(TAttribute<FText>::CreateSP(this, &SQuadraHud::ToolStatusText), U.FontSize, true, FSlateColor(U.Text), 680.f)
			], FMargin(20.f, 11.f))
	];
}

FString SQuadraHud::ActiveIcon() const
{
	if (Controller.IsValid() && Controller->GetActiveTool() == EQuadraTool::Demolish)
	{
		return TEXT("demolir");
	}
	for (const FQuadraMenuCategory& Category : City->GetPresentation().Menus.Categories)
	{
		for (const FQuadraMenuItem& Item : Category.Items)
		{
			if (Item.Toggle.IsEmpty() && Controller.IsValid() && Controller->IsMenuItemActive(Item))
			{
				return Item.Icon;
			}
		}
	}
	return TEXT("selecionar");
}

bool SQuadraHud::CloseTop()
{
	if (City->IsGraphicsPanelVisible())
	{
		City->SetGraphicsPanelVisible(false);
		return true;
	}
	if (City->IsBudgetVisible())
	{
		City->SetBudgetVisible(false);
		return true;
	}
	if (bMapPicker)
	{
		bMapPicker = false;
		return true;
	}
	if (City->IsSandboxPanelVisible())
	{
		City->SetSandboxPanelVisible(false);
		return true;
	}
	return false;
}

bool SQuadraHud::StepBudgetTab(int32 Delta)
{
	if (!City->IsBudgetVisible())
	{
		return false;
	}
	static const EQuadraBudgetTab Order[] = { EQuadraBudgetTab::Taxes, EQuadraBudgetTab::Funding, EQuadraBudgetTab::Policies, EQuadraBudgetTab::Bank };
	int32 Now = 0;
	for (int32 i = 0; i < UE_ARRAY_COUNT(Order); ++i)
	{
		Now = Order[i] == BudgetTab ? i : Now;
	}
	BudgetTab = Order[(Now + Delta + UE_ARRAY_COUNT(Order)) % UE_ARRAY_COUNT(Order)];
	return true;
}

TAttribute<FText> SQuadraHud::Key(EQuadraAction Action) const
{
	TWeakPtr<FQuadraUi> WeakUi = Ui;
	return TAttribute<FText>::CreateLambda([WeakUi, Action]()
	{
		const TSharedPtr<FQuadraUi> U = WeakUi.Pin();
		return U.IsValid() ? U->KeyHint(Action) : FText::GetEmpty();
	});
}

// ---------------------------------------------------------------- barra de construção

int32 SQuadraHud::CategoryOfActiveTool() const
{
	const AQuadraPlayerController* PC = Controller.Get();
	if (!PC || !City.IsValid() || !City->IsReady())
	{
		return INDEX_NONE;
	}
	const TArray<FQuadraMenuCategory>& Categories = City->GetPresentation().Menus.Categories;
	for (int32 c = 0; c < Categories.Num(); ++c)
	{
		for (const FQuadraMenuItem& Item : Categories[c].Items)
		{
			if (Item.Toggle.IsEmpty() && PC->IsMenuItemActive(Item))
			{
				return c;
			}
		}
	}
	return INDEX_NONE;
}

void SQuadraHud::FollowActiveTool()
{
	const AQuadraPlayerController* PC = Controller.Get();
	if (!PC)
	{
		return;
	}
	const uint8 Tool = static_cast<uint8>(PC->GetActiveTool());
	if (Tool == LastActiveTool)
	{
		return;
	}
	LastActiveTool = Tool;
	const EQuadraTool Active = PC->GetActiveTool();
	// Selecionar e Demolir fecham o submenu; ferramenta de construção abre o da categoria dela.
	OpenCategory = Active == EQuadraTool::Select || Active == EQuadraTool::Demolish ? INDEX_NONE : CategoryOfActiveTool();
}

bool SQuadraHud::IsItemLocked(const FQuadraMenuItem& Item) const
{
	return Controller.IsValid() && Controller->IsMenuItemLocked(Item);
}

FText SQuadraHud::ItemName(int32 Category, const FQuadraMenuItem& Item) const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	const FCityData& Data = City->GetSim().GetData();
	if (!Item.Name.IsEmpty())
	{
		const FString& CategoryId = City->GetPresentation().Menus.Categories[Category].Id;
		return QuadraText::Data(FString::Printf(TEXT("menus.%s.%s.nome"), *CategoryId, *Item.Id), Item.Name);
	}
	if (Item.Tool == EQuadraTool::Road)
	{
		const int32 Type = Data.Roads.FindType(Item.Type);
		return Type == INDEX_NONE ? FText::AsCultureInvariant(Item.Type) : QuadraText::Name(TEXT("estradas"), Data.Roads.Types[Type].Id, Data.Roads.Types[Type].Name);
	}
	if (Item.Tool == EQuadraTool::Zone)
	{
		const int32 Type = Data.Zones.FindType(Item.Type);
		return Type == INDEX_NONE ? FText::AsCultureInvariant(Item.Type) : QuadraText::Name(TEXT("zonas"), Data.Zones.Types[Type].Id, Data.Zones.Types[Type].Name);
	}
	const int32 Type = Data.Services.FindType(Item.Type);
	return Type == INDEX_NONE ? FText::AsCultureInvariant(Item.Type) : QuadraText::Name(TEXT("servicos"), Data.Services.Types[Type].Id, Data.Services.Types[Type].Name);
}

FText SQuadraHud::ItemDetail(const FQuadraMenuItem& Item) const
{
	if (!City.IsValid() || !City->IsReady() || Item.Type.IsEmpty())
	{
		return FText::GetEmpty();
	}
	const FCitySimulation& Sim = City->GetSim();
	const FCityData& Data = Sim.GetData();
	// O requisito que falta (M14): marco de população vira "Cidade, 2.000 hab."; prédio e governo, o texto do desbloqueio.
	auto Requirement = [&Data, &Sim](EUnlockKind Kind, int32 Index)
	{
		const int32 Item = Data.Unlocks.Find(Kind, Index);
		if (Item != INDEX_NONE)
		{
			for (const FUnlockRequirement& R : Data.Unlocks.Items[Item].Requirements)
			{
				if (R.Type == FUnlockRequirement::EType::Milestone && R.Indices.Num() > 0 && Sim.GetProgression().GetReached() < R.Indices[0])
				{
					const int32 Milestone = R.Indices[0];
					return FText::Format(LOCTEXT("LiberaCom", "{0}, {1} hab."), FProgression::MilestoneName(Data, Milestone),
						QuadraText::Number(Data.Progression.Milestones.IsValidIndex(Milestone) ? Data.Progression.Milestones[Milestone].Population : 0));
				}
			}
		}
		return Sim.UnlockReason(Kind, Index);
	};
	if (Item.Tool == EQuadraTool::Road)
	{
		const int32 Type = Data.Roads.FindType(Item.Type);
		if (Type == INDEX_NONE)
		{
			return FText::GetEmpty();
		}
		if (!Sim.IsUnlocked(EUnlockKind::Road, Type))
		{
			return Requirement(EUnlockKind::Road, Type);
		}
		return FText::Format(LOCTEXT("CustoPorMetro", "{0}/m"), QuadraFormat::Money(FMath::RoundToInt64(Data.Roads.Types[Type].CostPerM), Data.General.Currency));
	}
	if (Item.Tool == EQuadraTool::Service)
	{
		const int32 Type = Data.Services.FindType(Item.Type);
		if (Type == INDEX_NONE)
		{
			return FText::GetEmpty();
		}
		if (!Sim.IsUnlocked(EUnlockKind::Public, Type))
		{
			return Requirement(EUnlockKind::Public, Type);
		}
		return QuadraFormat::Money(Data.Services.Types[Type].Cost, Data.General.Currency);
	}
	if (Item.Tool == EQuadraTool::Zone)
	{
		// Zona bloqueada (M14: o escritório pede o marco Cidade) mostra o que falta; a liberada não tem custo.
		const int32 Type = Data.Zones.FindType(Item.Type);
		return Type != INDEX_NONE && !Sim.IsUnlocked(EUnlockKind::Zone, Type) ? Requirement(EUnlockKind::Zone, Type) : FText::GetEmpty();
	}
	return FText::GetEmpty();
}

TSharedRef<SWidget> SQuadraHud::MakeSubmenu(int32 Category)
{
	const FQuadraUi& U = *Ui;
	const FQuadraMenuCategory& Cat = City->GetPresentation().Menus.Categories[Category];
	// Categoria comprida ganha a quarta coluna, para caber na altura da tela.
	const int32 Columns = Cat.Items.Num() > 9 ? 4 : 3;
	const float Inner = Columns * TileWidth + (Columns - 1) * TileGap;
	TSharedRef<SGridPanel> Row = SNew(SGridPanel);
	for (int32 i = 0; i < Cat.Items.Num(); ++i)
	{
		const FQuadraMenuItem Item = Cat.Items[i];
		Row->AddSlot(i % Columns, i / Columns).Padding(i % Columns > 0 ? TileGap : 0.f, i >= Columns ? 6.f : 0.f, 0.f, 0.f)
		[
			U.IconButton(Item.Icon,
				TAttribute<FText>::CreateLambda([this, Category, Item]() { return ItemName(Category, Item); }),
				TAttribute<FText>::CreateLambda([this, Item]() { return ItemDetail(Item); }),
				[this, Item]()
				{
					if (Controller.IsValid())
					{
						Controller->ChooseMenuItem(Item);
						// Peça escolhida: teclado e controle voltam para a cidade, para construir.
						Ui->GetNavigator()->ClearFocus();
					}
				},
				[this, Item]() { return Controller.IsValid() && Controller->IsMenuItemActive(Item); },
				[this, Item]() { return IsItemLocked(Item); },
				TileWidth)
		];
	}
	const bool bDistrict = Cat.Items.ContainsByPredicate([](const FQuadraMenuItem& Item) { return Item.Tool == EQuadraTool::District; });
	const bool bBusLines = Cat.Items.ContainsByPredicate([](const FQuadraMenuItem& Item) { return Item.Tool == EQuadraTool::BusLine; });
	const bool bEducation = Cat.Id == TEXT("educacao");
	const bool bCondos = Cat.Items.ContainsByPredicate([](const FQuadraMenuItem& Item) { return Item.Tool == EQuadraTool::Condo; });
	const bool bWards = Cat.Items.ContainsByPredicate([](const FQuadraMenuItem& Item) { return Item.Tool == EQuadraTool::Ward; });
	const bool bSignals = Cat.Items.ContainsByPredicate([](const FQuadraMenuItem& Item) { return Item.Tool == EQuadraTool::Control; });
	return U.Panel(SNew(SBox).WidthOverride(Inner + 26.f)
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, FQuadraUi::S4, FQuadraUi::S2)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				U.TextBlock(QuadraText::Data(FString::Printf(TEXT("menus.%s.nome"), *Cat.Id), Cat.Name), U.BigSize, true, FSlateColor(U.Text))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S3, 0.f, 0.f, 0.f)
			[
				U.Button(LOCTEXT("Fechar", "Fechar"), [this]() { OpenCategory = INDEX_NONE; }, nullptr, EQuadraButton::Quiet)
			]
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).MaxDesiredHeight_Lambda([this]() { return FOptionalSize(FMath::Max(200.f, ViewHeight - BodyTop - ScreenMargin - (bTiny ? 170.f : 110.f))); })
			[
				SNew(SScrollBox).Style(&U.ScrollBoxStyle()).ScrollBarStyle(&U.ScrollStyle()).ScrollBarThickness(FVector2D(10.f, 10.f))
				+ SScrollBox::Slot().Padding(0.f, 2.f, FQuadraUi::S4, FQuadraUi::S2)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[Row]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S3, 0.f, 0.f)
					[
						bDistrict ? MakeDistrictOptions() : bBusLines ? MakeBusLines() : bEducation ? MakeEducationPanel() : bCondos ? MakeCondoList() : bSignals ? MakeSignalPanel() : bWards ? MakeWardList() : SNullWidget::NullWidget
					]
				]
			]
		]
	], FMargin(18.f, FQuadraUi::S3, 0.f, FQuadraUi::S3));
}

TSharedRef<SWidget> SQuadraHud::MakeEducationPanel()
{
	const FQuadraUi& U = *Ui;
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	auto Number = [](double V) { return FText::AsNumber(FMath::RoundToInt64(V)); };
	// Resumo: gente por idade e educação, estudo por etapa, vagas abertas, fuga de cérebros e cemitério.
	Rows->AddSlot().AutoHeight()
	[
		U.TextBlock(TAttribute<FText>::CreateLambda([this, Number]()
		{
			if (!City.IsValid() || !City->IsReady())
			{
				return FText::GetEmpty();
			}
			const FCitySimulation& Sim = City->GetSim();
			if (!Sim.GetData().Education.bEnabled)
			{
				return LOCTEXT("EducacaoDesligada", "Esta partida não tem idade nem educação.");
			}
			const FEducationStats& S = Sim.GetEducation().GetStats();
			const FCityStats& C = Sim.GetEconomy().GetStats();
			FFormatNamedArguments A;
			A.Add(TEXT("Criancas"), Number(S.PeopleByBand[0] + S.PeopleByBand[1]));
			A.Add(TEXT("Jovens"), Number(S.PeopleByBand[2] + S.PeopleByBand[3]));
			A.Add(TEXT("Adultos"), Number(S.PeopleByBand[4]));
			A.Add(TEXT("Idosos"), Number(S.PeopleByBand[5]));
			A.Add(TEXT("Nenhuma"), Number(S.Adults[0]));
			A.Add(TEXT("Fund"), Number(S.Adults[1]));
			A.Add(TEXT("Medio"), Number(S.Adults[2]));
			A.Add(TEXT("Sup"), Number(S.Adults[3]));
			A.Add(TEXT("Pos"), Number(S.Adults[4]));
			A.Add(TEXT("V0"), FText::AsNumber(C.FreeJobsByLevel[0]));
			A.Add(TEXT("V1"), FText::AsNumber(C.FreeJobsByLevel[1]));
			A.Add(TEXT("V2"), FText::AsNumber(C.FreeJobsByLevel[2]));
			A.Add(TEXT("V3"), FText::AsNumber(C.FreeJobsByLevel[3]));
			A.Add(TEXT("V4"), FText::AsNumber(C.FreeJobsByLevel[4]));
			A.Add(TEXT("Embora"), Number(S.Emigrated));
			A.Add(TEXT("Nasceram"), Number(S.Born));
			A.Add(TEXT("Morreram"), Number(S.Died));
			A.Add(TEXT("Ocupados"), Number(S.Buried));
			A.Add(TEXT("Lugares"), Number(S.Graves));
			const FText Cemetery = S.bCemeteryFull ? LOCTEXT("CemiterioCheio", "falta lugar no cemitério (a felicidade cai)") : FText::Format(LOCTEXT("CemiterioOk", "cemitério {Ocupados} de {Lugares}"), A);
			A.Add(TEXT("Cemiterio"), Cemetery);
			return FText::Format(LOCTEXT("MapaNome", "{0}\n{1}"),
				FText::Format(LOCTEXT("EducacaoResumoGente", "{Criancas} crianças, {Jovens} jovens, {Adultos} adultos e {Idosos} idosos. Adultos por estudo: {Nenhuma} sem, {Fund} fundamental, {Medio} médio, {Sup} superior, {Pos} pós."), A),
				FText::Format(LOCTEXT("EducacaoResumoVagas", "Vagas de emprego abertas pela educação que pedem: {V0} sem exigência, {V1} fundamental, {V2} médio, {V3} superior, {V4} pós. Foram embora por falta de vaga: {Embora}. Nasceram {Nasceram}, morreram {Morreram}; {Cemiterio}."), A));
		}), U.FontSize, false, FSlateColor(U.Text), Wrap)
	];
	const FText StageNames[SchoolStageCount] = { LOCTEXT("EtapaFundamental", "Fundamental"), LOCTEXT("EtapaMedio", "Médio"), LOCTEXT("EtapaSuperior", "Superior"), LOCTEXT("EtapaPos", "Pós") };
	for (int32 Stage = 0; Stage < SchoolStageCount; ++Stage)
	{
		const FText Name = StageNames[Stage];
		Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, 0.f)
		[
			U.TextBlock(TAttribute<FText>::CreateLambda([this, Stage, Name, Number]()
			{
				if (!City.IsValid() || !City->IsReady() || !City->GetSim().GetData().Education.bEnabled)
				{
					return FText::GetEmpty();
				}
				const FEducationStats& S = City->GetSim().GetEducation().GetStats();
				FFormatNamedArguments A;
				A.Add(TEXT("Etapa"), Name);
				A.Add(TEXT("Estudam"), Number(S.Enrolled[Stage]));
				A.Add(TEXT("Querem"), Number(S.Wanting[Stage]));
				A.Add(TEXT("Publicas"), Number(S.Seats[Stage]));
				A.Add(TEXT("Privadas"), Number(S.PrivateSeats[Stage]));
				A.Add(TEXT("NaPrivada"), Number(S.EnrolledPrivate[Stage]));
				A.Add(TEXT("Chance"), QuadraFormat::Percent(S.Chance[Stage]));
				return FText::Format(LOCTEXT("EducacaoEtapa", "{Etapa}: {Estudam} estudando ({NaPrivada} em privada) de {Querem} que querem; vagas {Publicas} públicas e {Privadas} privadas; seguem estudando {Chance}."), A);
			}), U.FontSize, false, FSlateColor(U.Dim), Wrap)
		];
	}
	// As escolas privadas: cada uma com o botão de desapropriar (paga a indenização e o lugar fica livre).
	constexpr int32 MaxRows = 8;
	auto PrivateAt = [this](int32 Row) -> int32
	{
		if (!City.IsValid() || !City->IsReady())
		{
			return INDEX_NONE;
		}
		const FCitySimulation& Sim = City->GetSim();
		int32 Found = INDEX_NONE, Seen = 0;
		Sim.GetBuildings().ForEach([&](int32 Index, const FBuilding& B)
		{
			if (Found == INDEX_NONE && B.IsPublic() && Sim.GetData().Services.Types[B.PublicType].bPrivateSchool && Seen++ == Row)
			{
				Found = Index;
			}
		});
		return Found;
	};
	for (int32 Row = 0; Row < MaxRows; ++Row)
	{
		Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			.Visibility_Lambda([PrivateAt, Row]() { return PrivateAt(Row) != INDEX_NONE ? EVisibility::Visible : EVisibility::Collapsed; })
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				U.TextBlock(TAttribute<FText>::CreateLambda([this, PrivateAt, Row]()
				{
					const int32 School = PrivateAt(Row);
					if (School == INDEX_NONE)
					{
						return FText::GetEmpty();
					}
					const FCitySimulation& Sim = City->GetSim();
					const FPublicBuildingType& T = Sim.GetData().Services.Types[Sim.GetBuildings().Get(School).PublicType];
					return FText::Format(LOCTEXT("PrivadaLinha", "{0}, {1} vagas: desapropriar custa {2}"), QuadraText::Name(TEXT("servicos"), T.Id, T.Name),
						FText::AsNumber(FMath::RoundToInt64(T.Capacity)), QuadraFormat::Money(FCmdExpropriateSchool::Indemnity(Sim, School), Sim.GetData().General.Currency));
				}), U.FontSize, false, FSlateColor(U.Text), Wrap)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S2, 0.f, 0.f, 0.f)
			[
				U.Button(LOCTEXT("Desapropriar", "Desapropriar"), [this, PrivateAt, Row]()
				{
					const int32 School = PrivateAt(Row);
					if (School != INDEX_NONE)
					{
						City->Enqueue(MakeUnique<FCmdExpropriateSchool>(School));
					}
				}, nullptr, EQuadraButton::Quiet)
			]
		];
	}
	return Rows;
}

TSharedRef<SWidget> SQuadraHud::MakeBusLines()
{
	const FQuadraUi& U = *Ui;
	// Uma fileira por linha viva (até MaxRows): números do último dia, menos e mais ônibus, apagar.
	constexpr int32 MaxRows = 12;
	auto LineAt = [this](int32 Row) -> int32
	{
		if (!City.IsValid() || !City->IsReady())
		{
			return INDEX_NONE;
		}
		const FTransitSystem& Transit = City->GetSim().GetTransit();
		for (int32 L = 0, Seen = 0; L < Transit.NumLineSlots(); ++L)
		{
			if (Transit.IsLineAlive(L) && Seen++ == Row)
			{
				return L;
			}
		}
		return INDEX_NONE;
	};
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S1)
	[
		U.TextBlock(TAttribute<FText>::CreateLambda([this]()
		{
			if (!City.IsValid() || !City->IsReady())
			{
				return FText::GetEmpty();
			}
			const FCitySimulation& Sim = City->GetSim();
			const FTransitSystem& Transit = Sim.GetTransit();
			if (!Sim.GetData().Traffic.Bus.bEnabled)
			{
				return LOCTEXT("OnibusDesligado", "Esta partida não tem ônibus.");
			}
			return Transit.CountLines() == 0
				? LOCTEXT("SemLinhas", "Nenhuma linha ainda. Ponha uma garagem, alguns pontos e desenhe a linha clicando neles.")
				: FText::Format(LOCTEXT("LinhasResumo", "{0} linha(s), {1} ônibus, {2} ponto(s). Tarifa {3} por pessoa; cada ônibus custa {4} por mês."),
					Transit.CountLines(), Transit.TotalBuses(), Transit.CountStops(),
					QuadraFormat::Money(FMath::RoundToInt64(Sim.GetData().Traffic.Bus.Fare), Sim.GetData().General.Currency),
					QuadraFormat::Money(FMath::RoundToInt64(Sim.GetData().Traffic.Bus.BusCostPerMonth), Sim.GetData().General.Currency));
		}), U.FontSize, false, FSlateColor(U.Dim), Wrap)
	];
	for (int32 Row = 0; Row < MaxRows; ++Row)
	{
		auto Buses = [this, LineAt, Row](int32 Delta)
		{
			const int32 Line = LineAt(Row);
			if (Line != INDEX_NONE)
			{
				City->Enqueue(MakeUnique<FCmdSetLineBuses>(Line, City->GetSim().GetTransit().GetLine(Line).WantedBuses + Delta));
			}
		};
		// Texto em cima e botões embaixo: no monitor em pé a linha inteira não cabe ao lado dos botões.
		Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, 0.f)
		[
			SNew(SVerticalBox)
			.Visibility_Lambda([LineAt, Row]() { return LineAt(Row) != INDEX_NONE ? EVisibility::Visible : EVisibility::Collapsed; })
			+ SVerticalBox::Slot().AutoHeight()
			[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, FQuadraUi::S2, 0.f)
			[
				SNew(SBox).WidthOverride(14.f).HeightOverride(14.f)
				[
					SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
					.BorderBackgroundColor_Lambda([this, LineAt, Row]()
					{
						const int32 Line = LineAt(Row);
						const TArray<FLinearColor>& Colors = City->GetPresentation().Visual.BusLineColors;
						return Line != INDEX_NONE && Colors.Num() ? FSlateColor(Colors[City->GetSim().GetTransit().GetLine(Line).Color % Colors.Num()]) : FSlateColor(FLinearColor::Gray);
					})
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				U.TextBlock(TAttribute<FText>::CreateLambda([this, LineAt, Row]()
				{
					const int32 Line = LineAt(Row);
					if (Line == INDEX_NONE)
					{
						return FText::GetEmpty();
					}
					const FCitySimulation& Sim = City->GetSim();
					const FTransitSystem& Transit = Sim.GetTransit();
					const FBusLine& L = Transit.GetLine(Line);
					FFormatNamedArguments Args;
					Args.Add(TEXT("Numero"), Row + 1);
					Args.Add(TEXT("Pontos"), L.Stops.Num());
					Args.Add(TEXT("Onibus"), L.WantedBuses);
					Args.Add(TEXT("Passageiros"), FMath::RoundToInt64(L.PeopleAvgDay * 30.0));
					Args.Add(TEXT("Lotacao"), QuadraFormat::Percent(L.LoadDay));
					Args.Add(TEXT("Esperando"), FMath::RoundToInt64(Transit.WaitingAt(Line)));
					Args.Add(TEXT("Receita"), QuadraFormat::Money(FMath::RoundToInt64(L.FareAvgDay * 30.0), Sim.GetData().General.Currency));
					Args.Add(TEXT("Custo"), QuadraFormat::Money(FMath::RoundToInt64(L.WantedBuses * Sim.GetData().Traffic.Bus.BusCostPerMonth), Sim.GetData().General.Currency));
					Args.Add(TEXT("Intervalo"), FMath::RoundToInt64(Transit.HeadwaySeconds(Line, Sim.GetData())));
					return FText::Format(LOCTEXT("LinhaLinha", "Linha {Numero}: {Pontos} pontos, {Onibus} ônibus (um a cada {Intervalo} s). Por mês: {Passageiros} passageiros, receita {Receita}, custo {Custo}. Lotação {Lotacao}, {Esperando} esperando."), Args);
				}), U.FontSize, false, FSlateColor(U.Text), Wrap)
			]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(22.f, 2.f, 0.f, 0.f)
			[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				U.Button(LOCTEXT("MenosOnibus", "Menos ônibus"), [Buses]() { Buses(-1); }, nullptr, EQuadraButton::Quiet)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S1, 0.f, 0.f, 0.f)
			[
				U.Button(LOCTEXT("MaisOnibus", "Mais ônibus"), [Buses]() { Buses(1); }, nullptr, EQuadraButton::Quiet)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S1, 0.f, 0.f, 0.f)
			[
				U.Button(LOCTEXT("ApagarLinha", "Apagar"), [this, LineAt, Row]()
				{
					const int32 Line = LineAt(Row);
					if (Line != INDEX_NONE)
					{
						City->Enqueue(MakeUnique<FCmdRemoveBusLine>(Line));
					}
				}, nullptr, EQuadraButton::Quiet)
			]
			]
		];
	}
	return Rows;
}

TSharedRef<SWidget> SQuadraHud::MakeSignalPanel()
{
	const FQuadraUi& U = *Ui;
	// O cruzamento do painel: o último clicado com o controle de cruzamento, se ainda existe e tem sinal.
	auto SignalNode = [this]() -> FRoadNodeId
	{
		if (!City.IsValid() || !City->IsReady() || !Controller.IsValid())
		{
			return FRoadNodeId();
		}
		const FRoadNodeId* Selected = Controller->GetToolMutable(EQuadraTool::Control).SelectedNode();
		const FCitySimulation& Sim = City->GetSim();
		return Selected && Selected->IsSet() && Sim.GetRoads().IsAlive(*Selected)
			&& FTrafficSystem::EffectiveControl(Sim.GetRoads(), Sim.GetData(), *Selected) == ENodeControl::Signal ? *Selected : FRoadNodeId();
	};
	// Muda ciclo e divisão a partir do que vale agora (o automático vira à mão no primeiro clique).
	auto Change = [this, SignalNode](double CycleDelta, double SplitDelta, bool bAuto)
	{
		const FRoadNodeId Node = SignalNode();
		if (!Node.IsSet())
		{
			return;
		}
		const FCitySimulation& Sim = City->GetSim();
		const FTrafficConfig& T = Sim.GetData().Traffic;
		double Cycle = 60.0, Green0 = 30.0;
		Sim.GetTraffic().GetSignalTiming(Sim.GetRoads(), Sim.GetData(), Node, Cycle, Green0);
		const double NewCycle = FMath::Clamp(FMath::RoundToDouble(Cycle + CycleDelta), T.SignalCycleMinS, T.SignalCycleMaxS);
		const double NewSplit = FMath::Clamp(FMath::RoundToDouble((Green0 / FMath::Max(1.0, Cycle) + SplitDelta) * 20.0) / 20.0, 0.25, 0.75);
		City->Enqueue(MakeUnique<FCmdSetSignalTiming>(Node, bAuto ? 0.f : static_cast<float>(NewCycle), bAuto ? 0.f : static_cast<float>(NewSplit)));
	};
	TSharedRef<SWrapBox> Buttons = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(FQuadraUi::S2, 0.f))
		.Visibility_Lambda([SignalNode]() { return SignalNode().IsSet() ? EVisibility::Visible : EVisibility::Collapsed; });
	const TPair<FText, TFunction<void()>> Actions[] = {
		{ LOCTEXT("CicloMenos", "Ciclo −5 s"), [Change]() { Change(-5.0, 0.0, false); } },
		{ LOCTEXT("CicloMais", "Ciclo +5 s"), [Change]() { Change(5.0, 0.0, false); } },
		{ LOCTEXT("VerdeMenos", "Verde da 1ª fase −5%"), [Change]() { Change(0.0, -0.05, false); } },
		{ LOCTEXT("VerdeMais", "Verde da 1ª fase +5%"), [Change]() { Change(0.0, 0.05, false); } },
		{ LOCTEXT("SinalAutomatico", "Automático"), [Change]() { Change(0.0, 0.0, true); } },
	};
	for (int32 i = 0; i < UE_ARRAY_COUNT(Actions); ++i)
	{
		Buttons->AddSlot()
		[
			U.Button(Actions[i].Key, Actions[i].Value, nullptr, EQuadraButton::Quiet)
		];
	}
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S1)
		[
			U.TextBlock(TAttribute<FText>::CreateLambda([this, SignalNode]()
			{
				if (!City.IsValid() || !City->IsReady())
				{
					return FText::GetEmpty();
				}
				const FRoadNodeId Node = SignalNode();
				if (!Node.IsSet())
				{
					return LOCTEXT("SinalComo", "Sinal: escolha Sinal, clique num cruzamento com sinal e ajuste aqui o ciclo e quanto do verde vai para cada fase.");
				}
				const FCitySimulation& Sim = City->GetSim();
				const FRoadNode& N = Sim.GetRoads().GetNode(Node);
				double Cycle = 60.0, Green0 = 30.0;
				Sim.GetTraffic().GetSignalTiming(Sim.GetRoads(), Sim.GetData(), Node, Cycle, Green0);
				FFormatNamedArguments Args;
				Args.Add(TEXT("Ciclo"), FMath::RoundToInt32(Cycle));
				Args.Add(TEXT("Fase1"), FMath::RoundToInt32(Green0));
				Args.Add(TEXT("Fase2"), FMath::RoundToInt32(Cycle - Green0));
				Args.Add(TEXT("Modo"), N.SignalCycleS > 0.f || N.SignalSplit > 0.f
					? LOCTEXT("SinalAMao", "ajustado à mão") : LOCTEXT("SinalAuto", "automático, pelo movimento de cada braço"));
				Args.Add(TEXT("Custo"), QuadraFormat::Money(FMath::RoundToInt64(Sim.GetData().Traffic.SignalTimingCost), Sim.GetData().General.Currency));
				return FText::Format(LOCTEXT("SinalLinha", "Sinal do cruzamento: ciclo de {Ciclo} s, verde de {Fase1} s numa fase e {Fase2} s na outra ({Modo}). Cada ajuste custa {Custo}."), Args);
			}), U.FontSize, false, FSlateColor(U.Dim), Wrap)
		]
		+ SVerticalBox::Slot().AutoHeight()[Buttons];
}

FDistrictRequest* SQuadraHud::DistrictOptions() const
{
	return Controller.IsValid() ? Controller->GetToolMutable(EQuadraTool::District).DistrictOptions() : nullptr;
}

TSharedRef<SWidget> SQuadraHud::MakeDistrictOptions()
{
	const FQuadraUi& U = *Ui;
	// Tipos de via que a cidade constrói, para escolher a principal e a local do bairro.
	auto StepType = [this](int32 FDistrictRequest::* Field, int32 Delta)
	{
		FDistrictRequest* Options = DistrictOptions();
		if (!Options || !City.IsValid() || !City->IsReady())
		{
			return;
		}
		const TArray<FRoadType>& Types = City->GetSim().GetData().Roads.Types;
		int32 Type = Options->*Field;
		for (int32 Tries = 0; Tries < Types.Num(); ++Tries)
		{
			Type = (Type + Delta + Types.Num()) % Types.Num();
			if (Types[Type].bPlayerBuildable && Types[Type].Access == ERoadAccess::Free)
			{
				break;
			}
		}
		Options->*Field = Type;
	};
	auto TypeText = [this](int32 FDistrictRequest::* Field)
	{
		const FDistrictRequest* Options = DistrictOptions();
		if (!Options || !City.IsValid() || !City->IsReady() || !City->GetSim().GetData().Roads.Types.IsValidIndex(Options->*Field))
		{
			return FText::GetEmpty();
		}
		const FRoadType& Type = City->GetSim().GetData().Roads.Types[Options->*Field];
		return QuadraText::Name(TEXT("estradas"), Type.Id, Type.Name);
	};
	const float LabelW = 0.f;
	const float ValueW = 210.f;
	TSharedRef<SVerticalBox> Row = SNew(SVerticalBox);
	Row->AddSlot().AutoHeight().Padding(0.f, 2.f)
	[
		U.StepperRow(LOCTEXT("BairroQuarteirao", "Quarteirão"),
			[this]() { const FDistrictRequest* O = DistrictOptions(); return O ? FText::Format(LOCTEXT("BairroMetros", "{0} m"), FText::AsNumber(FMath::RoundToInt32(O->BlockM))) : FText::GetEmpty(); },
			[this](int32 Delta) { if (FDistrictRequest* O = DistrictOptions()) { O->BlockM = FMath::Clamp(O->BlockM + Delta * 16.0, 48.0, 240.0); } },
			nullptr, LabelW, ValueW)
	];
	Row->AddSlot().AutoHeight().Padding(0.f, 2.f)
	[
		U.StepperRow(LOCTEXT("BairroPrincipal", "Via principal"), [TypeText]() { return TypeText(&FDistrictRequest::MainType); },
			[StepType](int32 Delta) { StepType(&FDistrictRequest::MainType, Delta); }, nullptr, LabelW, ValueW)
	];
	Row->AddSlot().AutoHeight().Padding(0.f, 2.f)
	[
		U.StepperRow(LOCTEXT("BairroLocal", "Via local"), [TypeText]() { return TypeText(&FDistrictRequest::LocalType); },
			[StepType](int32 Delta) { StepType(&FDistrictRequest::LocalType, Delta); }, nullptr, LabelW, ValueW)
	];
	Row->AddSlot().AutoHeight().Padding(0.f, 2.f)
	[
		U.StepperRow(LOCTEXT("BairroGiro", "Giro"),
			[this]() { const FDistrictRequest* O = DistrictOptions(); return O ? FText::Format(LOCTEXT("BairroGraus", "{0}°"), FText::AsNumber(FMath::RoundToInt32(O->AngleDeg))) : FText::GetEmpty(); },
			[this](int32 Delta) { if (FDistrictRequest* O = DistrictOptions()) { O->AngleDeg = FMath::Fmod(O->AngleDeg + Delta * 15.0 + 360.0, 360.0); } },
			nullptr, LabelW, ValueW)
	];
	Row->AddSlot().AutoHeight().Padding(0.f, 2.f)
	[
		U.Button(LOCTEXT("BairroZonear", "Zonear junto"),
			[this]() { if (FDistrictRequest* O = DistrictOptions()) { O->bZone = !O->bZone; } },
			[this]() { const FDistrictRequest* O = DistrictOptions(); return O && O->bZone; })
	];
	Row->AddSlot().AutoHeight().Padding(0.f, 2.f)
	[
		U.Button(LOCTEXT("BairroDesfazer", "Desfazer o último bairro"),
			[this]() { if (City.IsValid()) { City->Enqueue(MakeUnique<FCmdUndoDistrict>()); } },
			nullptr, EQuadraButton::Normal,
			TAttribute<bool>::CreateLambda([this]() { return City.IsValid() && City->IsReady() && City->GetSim().GetLastDistrict().bValid; }))
	];
	return Row;
}

TSharedRef<SWidget> SQuadraHud::MakeBuildBar()
{
	const FQuadraUi& U = *Ui;
	// A bandeja: as duas ferramentas fixas e as categorias, em grupos (circulação, zonas, redes, serviços).
	const TSharedRef<SVerticalBox> Bar = SNew(SVerticalBox);
	auto Add = [this, &U, &Bar](const FString& IconId, const TAttribute<FText>& Name, int32 Slot, bool bNewGroup, TFunction<void()> OnClick, TFunction<bool()> IsActive)
	{
		Bar->AddSlot().AutoHeight().Padding(0.f, Bar->NumSlots() == 0 ? 0.f : bNewGroup ? 14.f : 4.f, 0.f, 0.f)
		[
			U.ToolRow(IconId, bCompact ? TAttribute<FText>(FText::GetEmpty()) : Name, bCompact ? TAttribute<FText>(FText::GetEmpty()) : Key(QuadraBarAction(Slot)), MoveTemp(OnClick), MoveTemp(IsActive))
		];
	};
	const TPair<EQuadraTool, FString> Fixed[] = { { EQuadraTool::Select, TEXT("selecionar") }, { EQuadraTool::Demolish, TEXT("demolir") } };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Fixed); ++i)
	{
		const EQuadraTool Tool = Fixed[i].Key;
		Add(Fixed[i].Value, TAttribute<FText>::CreateLambda([this, Tool]() { return Controller.IsValid() ? Controller->GetTool(Tool).GetName() : FText::GetEmpty(); }), i, false,
			[this, Tool]() { if (Controller.IsValid()) { Controller->SetActiveTool(Tool); } },
			[this, Tool]() { return Controller.IsValid() && Controller->GetActiveTool() == Tool; });
	}
	const TArray<FQuadraMenuCategory>& Categories = City->GetPresentation().Menus.Categories;
	static const TSet<FString> GroupStarts = { TEXT("estradas"), TEXT("zoneamento"), TEXT("utilidades"), TEXT("servicos") };
	for (int32 c = 0; c < Categories.Num(); ++c)
	{
		const FQuadraMenuCategory& Cat = Categories[c];
		Add(Cat.Icon, QuadraText::Data(FString::Printf(TEXT("menus.%s.nome"), *Cat.Id), Cat.Name), QuadraBarFixedSlots + c, GroupStarts.Contains(Cat.Id),
			// Igual à tecla: pega o último item usado na categoria e abre o submenu. Na categoria já aberta, só fecha.
			[this, c]()
			{
				if (OpenCategory == c)
				{
					OpenCategory = INDEX_NONE;
					return;
				}
				OpenCategory = c;
				if (Controller.IsValid())
				{
					Controller->ChooseBarSlot(QuadraBarFixedSlots + c);
				}
			},
			[this, c]() { return OpenCategory == c || (OpenCategory == INDEX_NONE && CategoryOfActiveTool() == c); });
	}

	TSharedRef<SWidgetSwitcher> Submenus = SNew(SWidgetSwitcher)
		.WidgetIndex_Lambda([this]() { return FMath::Max(0, OpenCategory); });
	for (int32 c = 0; c < Categories.Num(); ++c)
	{
		Submenus->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Top)[MakeSubmenu(c)];
	}

	const float Room = ViewHeight - BodyTop - ScreenMargin - 34.f;
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)
		[
			U.Panel(SNew(SBox).WidthOverride(bCompact ? TrayIconWidth : TrayWidth).MaxDesiredHeight(FMath::Max(160.f, Room))
			[
				SNew(SScrollBox).Style(&U.ScrollBoxStyle()).ScrollBarStyle(&U.ScrollStyle()).ScrollBarVisibility(EVisibility::Collapsed)
				+ SScrollBox::Slot().Padding(FQuadraUi::S3, FQuadraUi::S2)[Bar]
			], FMargin(0.f, FQuadraUi::S1))
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(FQuadraUi::S4, 0.f, 0.f, 0.f)
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return ShownIf(OpenCategory != INDEX_NONE); })
			[
				Submenus
			]
		];
}

// ---------------------------------------------------------------- orçamento

TSharedRef<SWidget> SQuadraHud::MakeBudgetColumns()
{
	const TSharedRef<SWidget> Middle = SNew(SWidgetSwitcher)
		.WidgetIndex_Lambda([this]() { return BudgetTab == EQuadraBudgetTab::Funding ? 1 : BudgetTab == EQuadraBudgetTab::Policies ? 2 : BudgetTab == EQuadraBudgetTab::Bank ? 3 : 0; })
		+ SWidgetSwitcher::Slot()[MakeBudgetTaxes()]
		+ SWidgetSwitcher::Slot()[MakeBudgetFunding()]
		+ SWidgetSwitcher::Slot()[MakeBudgetPolicies()]
		+ SWidgetSwitcher::Slot()[MakeBudgetBank()];
	if (bCompact)
	{
		// Interface muito aumentada: uma coluna só, com o que se mexe em cima.
		return BudgetScroll(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Middle]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S5)[MakeBudgetSummary()]
			+ SVerticalBox::Slot().AutoHeight()[MakeBudgetHistory()]);
	}
	// Três colunas lado a lado: o que entra e sai, o que dá para mexer, e no que isso está dando.
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)[MakeBudgetSummary()]
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(bNarrow ? 20.f : 36.f, 0.f)[Middle]
		+ SHorizontalBox::Slot().FillWidth(1.f)[MakeBudgetHistory()];
}

TSharedRef<SWidget> SQuadraHud::MakeBudgetWindow()
{
	const FQuadraUi& U = *Ui;
	const TPair<EQuadraBudgetTab, FText> TabNames[] = { { EQuadraBudgetTab::Taxes, LOCTEXT("AbaImpostos", "Impostos") }, { EQuadraBudgetTab::Funding, LOCTEXT("AbaVerbas", "Verbas") },
		{ EQuadraBudgetTab::Policies, LOCTEXT("AbaPoliticas", "Políticas") }, { EQuadraBudgetTab::Bank, LOCTEXT("AbaBanco", "Banco") } };
	TSharedRef<SHorizontalBox> Tabs = SNew(SHorizontalBox);
	Tabs->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, FQuadraUi::S6, 0.f)[U.Title(LOCTEXT("Orcamento", "Orçamento"))];
	for (const TPair<EQuadraBudgetTab, FText>& Entry : TabNames)
	{
		const EQuadraBudgetTab Tab = Entry.Key;
		Tabs->AddSlot().AutoWidth().Padding(0.f, 0.f, 10.f, 0.f)
		[
			U.Button(Entry.Value, [this, Tab]() { SetBudgetTab(Tab); }, [this, Tab]() { return BudgetTab == Tab; }, EQuadraButton::Normal, true, 112.f)
		];
	}
	Tabs->AddSlot().FillWidth(1.f);
	Tabs->AddSlot().AutoWidth()
	[
		U.Button(LOCTEXT("Fechar", "Fechar"), [this]() { City->SetBudgetVisible(false); }, nullptr, EQuadraButton::Normal, true, 0.f, Key(EQuadraAction::ToggleBudget))
	];
	const TSharedRef<SWidget> Board = U.Panel(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S4)[Tabs]
		+ SVerticalBox::Slot().FillHeight(1.f)[SAssignNew(BudgetBody, SBox)[MakeBudgetColumns()]], FMargin(28.f, FQuadraUi::S4, 28.f, FQuadraUi::S4));
	Board->AddMetadata(MakeShared<FQuadraLayer>(FQuadraNavigator::WindowPriority));
	return Board;
}

TSharedRef<SWidget> SQuadraHud::MakeBudgetSummary()
{
	const FQuadraUi& U = *Ui;
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S2)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[U.TextBlock(LOCTEXT("SaldoMes", "Saldo do mês"), U.BigSize, true, FSlateColor(U.Text))]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			U.TextBlock(TAttribute<FText>::CreateLambda([this]()
				{
					const FCitySimulation& Sim = City->GetSim();
					const int64 Value = Sim.GetEconomy().GetProjection().Balance();
					const FText Money = QuadraFormat::Money(Value, Sim.GetData().General.Currency);
					return Value > 0 ? FText::Format(LOCTEXT("ComMais", "+{0}"), Money) : Money;
				}), U.TitleSize, true, TAttribute<FSlateColor>::CreateLambda([this]() { return FSlateColor(City->GetSim().GetEconomy().GetProjection().Balance() < 0 ? Ui->Error : Ui->Success); }))
		]
	];
	// Uma linha por conta, com a barra na escala da maior delas. Conta zerada não aparece.
	using FPick = TFunction<int64(const FMonthReport&)>;
	struct FAccount { FText Name; FPick Pick; FLinearColor Color; };
	TSharedRef<TArray<FAccount>> Accounts = MakeShared<TArray<FAccount>>();
	const FLinearColor Expense = FLinearColor(FColor(0x6E, 0x7A, 0x82));
	const FCityData& Zones = City->GetSim().GetData();
	for (int32 Zone = 0; Zone < Zones.Zones.Types.Num(); ++Zone)
	{
		if (Zones.Zones.Types[Zone].BuildingZone == INDEX_NONE)
		{
			Accounts->Add({ QuadraText::Name(TEXT("zonas"), Zones.Zones.Types[Zone].Id, Zones.Zones.Types[Zone].Name),
				[Zone](const FMonthReport& R) { return R.TaxIncome.IsValidIndex(Zone) ? R.TaxIncome[Zone] : int64(0); }, ZoneColors.IsValidIndex(Zone) ? ZoneColors[Zone] : U.Text });
		}
	}
	Accounts->Add({ LOCTEXT("Exportacao", "Exportação"), [](const FMonthReport& R) { return R.ExportIncome; }, U.Text });
	Accounts->Add({ LOCTEXT("TarifasOnibus", "Tarifas de ônibus"), [](const FMonthReport& R) { return R.FareIncome; }, U.Text });
	Accounts->Add({ LOCTEXT("ReceitaPedagio", "Pedágios"), [](const FMonthReport& R) { return R.TollIncome; }, U.Text });
	Accounts->Add({ LOCTEXT("ContaCondominios", "Condomínios"), [](const FMonthReport& R) { return R.CondoTaxIncome; }, U.Text });
	Accounts->Add({ LOCTEXT("ContaServicos", "Serviços"), [](const FMonthReport& R) { return -R.ServiceUpkeep; }, Expense });
	Accounts->Add({ LOCTEXT("ContaEstradas", "Estradas"), [](const FMonthReport& R) { return -R.RoadUpkeep; }, Expense });
	Accounts->Add({ LOCTEXT("ContaPredios", "Prédios"), [](const FMonthReport& R) { return -R.BuildingUpkeep; }, Expense });
	Accounts->Add({ LOCTEXT("CustoOnibus", "Ônibus rodando"), [](const FMonthReport& R) { return -R.BusCost; }, Expense });
	Accounts->Add({ LOCTEXT("LixoParaFora", "Lixo levado para fora"), [](const FMonthReport& R) { return -R.GarbageCost; }, Expense });
	Accounts->Add({ LOCTEXT("PerdidoTransito", "Perdido no trânsito"), [](const FMonthReport& R) { return -R.TrafficLoss; }, Expense });
	Accounts->Add({ LOCTEXT("ContaInsumo", "Falta de insumo"), [](const FMonthReport& R) { return -R.IndustryLoss; }, Expense });
	Accounts->Add({ LOCTEXT("ParcelasEmprestimo", "Parcelas de empréstimo"), [](const FMonthReport& R) { return -R.LoanPayment; }, Expense });
	auto Report = [this]() -> const FMonthReport& { return City->GetSim().GetEconomy().GetProjection(); };
	auto Largest = [Accounts, Report]()
	{
		int64 Most = 1;
		for (const FAccount& A : *Accounts)
		{
			Most = FMath::Max(Most, FMath::Abs(A.Pick(Report())));
		}
		return static_cast<double>(Most);
	};
	for (int32 i = 0; i < Accounts->Num(); ++i)
	{
		const FPick Pick = (*Accounts)[i].Pick;
		Rows->AddSlot().AutoHeight()
		[
			SNew(SBox).HeightOverride(37.f).VAlign(VAlign_Center)
			.Visibility_Lambda([Pick, Report]() { return Pick(Report()) != 0 ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(0.5f).VAlign(VAlign_Center)[U.TextBlock((*Accounts)[i].Name, U.FontSize, false, FSlateColor(U.Text))]
				+ SHorizontalBox::Slot().FillWidth(0.42f).VAlign(VAlign_Center).Padding(FQuadraUi::S3, 0.f)
				[
					U.Bar([Pick, Report, Largest]() { return static_cast<double>(FMath::Abs(Pick(Report()))) / Largest(); }, FSlateColor((*Accounts)[i].Color))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).MinDesiredWidth(118.f).HAlign(HAlign_Right)
					[
					U.TextBlock(TAttribute<FText>::CreateLambda([this, Pick, Report]()
					{
						const int64 Value = Pick(Report());
						const FText Money = QuadraFormat::Money(Value, City->GetSim().GetData().General.Currency);
						return Value > 0 ? FText::Format(LOCTEXT("ComMais", "+{0}"), Money) : Money;
					}), U.FontSize, true, FSlateColor(U.Text))
					]
				]
			]
		];
	}
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S3)[U.Rule()];
	// O que saiu da tela principal e só interessa a quem veio olhar os números.
	auto Note = [this, &U, &Rows](FText (SQuadraHud::*Getter)() const)
	{
		const TAttribute<FText> Content = TAttribute<FText>::CreateSP(this, Getter);
		Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S2)[U.TextBlock(Content, U.FontSize, false, FSlateColor(U.Dim), Wrap)];
	};
	Note(&SQuadraHud::PopulationText);
	Note(&SQuadraHud::ClassesText);
	Note(&SQuadraHud::MigrationText);
	Rows->AddSlot().AutoHeight()
	[
		SNew(STextBlock)
		.Text_Lambda([this]()
		{
			if (!City.IsValid() || !City->IsReady())
			{
				return FText::GetEmpty();
			}
			const FCitySimulation& Sim = City->GetSim();
			const FEconomy& Economy = Sim.GetEconomy();
			FText Text = FText::Format(LOCTEXT("ATempo", "{0} chegam ao trabalho a tempo."), QuadraFormat::Percent(Economy.GetCommuteEfficiency()));
			if (Sim.GetData().Trade.bEnabled)
			{
				const FMonthReport& P = Economy.GetProjection();
				Text = Economy.GetTrade().bConnected
					? FText::Format(LOCTEXT("Rodovia", "{0}\nRodovia no mês: entram {1}, saem {2}, ficam parados {3}."), Text,
						QuadraFormat::Integer(P.ImportedUnits), QuadraFormat::Integer(P.ExportedUnits), QuadraFormat::Integer(P.StuckUnits))
					: FText::Format(LOCTEXT("SemRodovia", "{0}\nA indústria não está ligada na rodovia de fora: sem insumo de fora e sem venda."), Text);
				if (Sim.GetData().Trade.HasGoods())
				{
					// Ciclo 9: as mercadorias no mês, e quanto do que o comércio pede chegou.
					const FGoodsFigures& G = Economy.GetTrade().Goods;
					Text = FText::Format(LOCTEXT("Mercadorias", "{0}\nMercadorias no mês: a indústria faz {1}, o comércio pede {2} e recebe {3} (vêm de fora {4})."), Text,
						QuadraFormat::Integer(FMath::RoundToInt64(G.Produced * 30.0)), QuadraFormat::Integer(FMath::RoundToInt64(G.Demand * 30.0)),
						QuadraFormat::Percent(G.Satisfaction), QuadraFormat::Percent(G.ImportShare));
				}
			}
			const FMonthReport& Last = Economy.GetLastMonth();
			if (Last.Month > 0)
			{
				const FDateTime Month(Last.Year, Last.Month, 1);
				Text = FText::Format(LOCTEXT("MesPassado", "{0}\nMês passado ({1}): {2}"), Text,
					FText::AsCultureInvariant(Month.ToString(TEXT("%m/%Y"))), QuadraFormat::Money(Last.Balance(), Sim.GetData().General.Currency));
			}
			if (Economy.GetMonthsInRed() > 0)
			{
				Text = FText::Format(LOCTEXT("NoVermelho", "{0}\nNo vermelho há {1} mês(es); com {2} a cidade quebra."), Text, Economy.GetMonthsInRed(), Sim.GetData().Economy.BankruptMonths);
			}
			return Text;
		})
		.Font(U.Font(false, U.FontSize)).ColorAndOpacity(FSlateColor(U.Dim)).AutoWrapText(true)
	];
	return BudgetScroll(Rows);
}

TSharedRef<SWidget> SQuadraHud::MakeBudgetTaxes()
{
	const FQuadraUi& U = *Ui;
	const FCityData& Data = City->GetSim().GetData();
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S2)[U.TextBlock(LOCTEXT("ImpostoPorZonaTitulo", "Imposto por zona"), U.BigSize, true, FSlateColor(U.Text))];
	for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
	{
		// P5: a zona de densidade segue o imposto da origem e não tem linha própria.
		if (Data.Zones.Types[Zone].BuildingZone != INDEX_NONE)
		{
			continue;
		}
		const FText Name = QuadraText::Name(TEXT("zonas"), Data.Zones.Types[Zone].Id, Data.Zones.Types[Zone].Name);
		const int32 MaxTax = FMath::Max(1, Data.Economy.MaxTax);
		Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S1)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[U.IconImage(Data.Zones.Types[Zone].Id, FSlateColor(U.Text))]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S3, 0.f, 0.f, 0.f)
			[
				// As wide as the figure, and the bar takes what is left.
				SNew(SBox).MinDesiredWidth(176.f)[SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(Name, U.FontSize, true, FSlateColor(U.Text))]
				+ SVerticalBox::Slot().AutoHeight()
				[
					U.TextBlock(TAttribute<FText>::CreateLambda([this, Zone]()
					{
						const FCitySimulation& Sim = City->GetSim();
						const TArray<int64>& Income = Sim.GetEconomy().GetProjection().TaxIncome;
						return FText::Format(LOCTEXT("Rende", "rende {0}"), QuadraFormat::Money(Income.IsValidIndex(Zone) ? Income[Zone] : 0, Sim.GetData().General.Currency));
					}), U.FontSize, false, FSlateColor(U.Dim))
				]]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(FQuadraUi::S3, 0.f, FQuadraUi::S4, 0.f)
			[
				U.Bar([this, Zone, MaxTax]() { return static_cast<double>(City->GetSim().GetEconomy().GetTax(Zone)) / MaxTax; }, FSlateColor(ZoneColors.IsValidIndex(Zone) ? ZoneColors[Zone] : U.Text))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				U.Stepper([this, Zone]() { return FText::Format(LOCTEXT("Porcento", "{0}%"), City->GetSim().GetEconomy().GetTax(Zone)); },
					[this, Zone](int32 Delta) { ChangeTax(Zone, Delta); }, true, 110.f)
			]
		];
	}

	// M9: faixa de renda (soma ao imposto residencial pelo nível da casa) e comércio exterior.
	// M17: com educação, a faixa é por nível de educação de quem mora, no lugar das três de renda.
	const bool bEducation = City->GetSim().GetData().Education.bEnabled;
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S4, 0.f, FQuadraUi::S2)
	[
		U.TextBlock(bEducation ? LOCTEXT("ImpostoPorEstudo", "Por estudo de quem mora") : LOCTEXT("ImpostoPorRenda", "Por renda de quem mora"), U.BigSize, true, FSlateColor(U.Text))
	];
	TArray<TPair<EExtraTax, FText>> Extras;
	if (bEducation)
	{
		Extras.Add({ EExtraTax::EduNone, LOCTEXT("FaixaSemEstudo", "Sem estudo") });
		Extras.Add({ EExtraTax::EduPrimary, LOCTEXT("FaixaFundamental", "Fundamental") });
		Extras.Add({ EExtraTax::EduSecondary, LOCTEXT("FaixaMedioEdu", "Ensino médio") });
		Extras.Add({ EExtraTax::EduHigher, LOCTEXT("FaixaSuperior", "Superior") });
		Extras.Add({ EExtraTax::EduPost, LOCTEXT("FaixaPos", "Pós-graduação") });
	}
	else
	{
		Extras.Add({ EExtraTax::LowIncome, LOCTEXT("FaixaBaixa", "Renda baixa (nível 1)") });
		Extras.Add({ EExtraTax::MiddleIncome, LOCTEXT("FaixaMedia", "Renda média (nível 2)") });
		Extras.Add({ EExtraTax::HighIncome, LOCTEXT("FaixaAlta", "Renda alta (nível 3)") });
	}
	Extras.Add({ EExtraTax::Import, LOCTEXT("TarifaImportacao", "Tarifa de importação") });
	Extras.Add({ EExtraTax::Export, LOCTEXT("ImpostoExportacao", "Imposto de exportação") });
	if (Data.Economy.bCondos)
	{
		Extras.Add({ EExtraTax::Condo, LOCTEXT("ImpostoCondominioCurto", "Mensalidade de condomínio") });
	}
	auto TaxLock = [this]() { return FeatureLock(static_cast<uint8>(EUnlockFeature::AdvancedTaxes)); };
	for (const TPair<EExtraTax, FText>& Extra : Extras)
	{
		const EExtraTax Kind = Extra.Key;
		Rows->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			U.StepperRow(Extra.Value,
				[this, Kind]()
				{
					if (!City.IsValid() || !City->IsReady())
					{
						return FText::GetEmpty();
					}
					const int32 Points = FCmdSetExtraTax::Current(City->GetSim(), Kind);
					return Kind == EExtraTax::Import || Kind == EExtraTax::Export || Kind == EExtraTax::Condo ? FText::Format(LOCTEXT("Porcento", "{0}%"), Points)
						: FText::AsCultureInvariant(FString::Printf(TEXT("%+d"), Points));
				},
				[this, Kind](int32 Delta)
				{
					if (City.IsValid() && City->IsReady())
					{
						City->Enqueue(MakeUnique<FCmdSetExtraTax>(Kind, FCmdSetExtraTax::Current(City->GetSim(), Kind) + Delta));
					}
				},
				TaxLock, 0.f, 110.f)
		];
	}
	return BudgetScroll(Rows);
}

TSharedRef<SWidget> SQuadraHud::MakeBudgetPolicies()
{
	const FQuadraUi& U = *Ui;
	const FCityData& Data = City->GetSim().GetData();
	const FPoliticsConfig& C = Data.Politics;
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	auto Ready = [this]() { return City.IsValid() && City->IsReady(); };

	// Situação: felicidade, aprovação (e para onde ela vai), agitação, exército.
	Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S2)
	[
		U.TextBlock(TAttribute<FText>::CreateLambda([this, Ready]()
		{
			if (!Ready())
			{
				return FText::GetEmpty();
			}
			const FPolitics& P = City->GetSim().GetPolitics();
			return FText::Format(LOCTEXT("SituacaoPolitica", "Felicidade {0}. Aprovação {1}, indo para {2}. Agitação {3}. Exército com {4} do que a cidade pede; risco de golpe {5}."),
				QuadraFormat::Percent(P.GetHappiness()), QuadraFormat::Percent(P.GetApproval()), QuadraFormat::Percent(P.GetApprovalTarget()),
				QuadraFormat::Percent(P.GetUnrest()), QuadraFormat::Percent(FMath::Min(1.0, P.GetArmyStrength())), QuadraFormat::Percent(P.GetCoupRisk()));
		}), U.FontSize, false, FSlateColor(U.Text), Wrap)
	];

	// M18: governo, políticas e exército saem da prefeitura e do quartel; o aviso diz o que falta.
	Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S2)
	[
		U.TextBlock(TAttribute<FText>::CreateLambda([this]()
		{
			TArray<FText> Missing;
			for (const EUnlockFeature F : { EUnlockFeature::Government, EUnlockFeature::Policies, EUnlockFeature::Army })
			{
				const FText Lock = FeatureLock(static_cast<uint8>(F));
				if (!Lock.IsEmpty())
				{
					Missing.Add(Lock);
				}
			}
			return Missing.Num() ? FText::Format(LOCTEXT("TravasPolitica", "Ainda travado: {0}"), FText::Join(FText::AsCultureInvariant(TEXT("; ")), Missing)) : FText::GetEmpty();
		}), U.FontSize, false, FSlateColor(U.Error), Wrap)
	];

	// Governo.
	TSharedRef<SWrapBox> Governments = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(FQuadraUi::S2, 0.f));
	for (int32 Gov = 0; Gov < C.Governments.Num(); ++Gov)
	{
		Governments->AddSlot()
		[
			U.Button(QuadraText::Name(TEXT("governos"), C.Governments[Gov].Id, C.Governments[Gov].Name),
				[this, Gov]() { if (City.IsValid() && City->IsReady()) { City->Enqueue(MakeUnique<FCmdSetGovernment>(Gov)); } },
				[this, Gov]() { return City.IsValid() && City->IsReady() && City->GetSim().GetPolitics().GetGovernment() == Gov; },
				EQuadraButton::Normal,
				TAttribute<bool>::CreateLambda([this]() { return FeatureLock(static_cast<uint8>(EUnlockFeature::Government)).IsEmpty(); }))
		];
	}
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S1)[U.Caption(LOCTEXT("Governo", "Governo"))];
	Rows->AddSlot().AutoHeight()[Governments];
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, FQuadraUi::S2)
	[
		U.TextBlock(FText::Format(LOCTEXT("TrocaGoverno", "Trocar custa {0} e derruba {1} da aprovação. A república aguenta mais antes da revolta; a ditadura reprime com o exército, mas o exército mal pago dá golpe."),
			QuadraFormat::Money(C.GovernmentChangeCost, Data.General.Currency), QuadraFormat::Percent(C.GovernmentChangeShock)),
			U.FontSize, false, FSlateColor(U.Dim), Wrap)
	];

	// Exército.
	Rows->AddSlot().AutoHeight().Padding(0.f, 2.f)
	[
		U.StepperRow(LOCTEXT("Exercito", "Exército"),
			[this, Ready]()
			{
				if (!Ready())
				{
					return FText::GetEmpty();
				}
				const FCitySimulation& Sim = City->GetSim();
				const TArray<int64>& Costs = Sim.GetData().Politics.ArmyLevelCost;
				const int32 Level = Sim.GetPolitics().GetArmyLevel();
				return FText::Format(LOCTEXT("ExercitoValor", "nível {0}, {1}/mês"), Level,
					QuadraFormat::Money(Costs.IsValidIndex(Level) ? Costs[Level] : 0, Sim.GetData().General.Currency));
			},
			[this, Ready](int32 Delta)
			{
				if (Ready())
				{
					City->Enqueue(MakeUnique<FCmdSetArmy>(City->GetSim().GetPolitics().GetArmyLevel() + Delta));
				}
			},
			[this]() { return FeatureLock(static_cast<uint8>(EUnlockFeature::Army)); }, 0.f, 250.f)
	];

	// Políticas.
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S2, 0.f, FQuadraUi::S1)[U.Caption(LOCTEXT("Politicas", "Políticas"))];
	for (int32 Policy = 0; Policy < C.Policies.Num(); ++Policy)
	{
		const FPolicyType& P = C.Policies[Policy];
		TArray<FText> Only;
		for (const int32 Gov : P.Governments)
		{
			Only.Add(QuadraText::Name(TEXT("governos"), C.Governments[Gov].Id, C.Governments[Gov].Name));
		}
		const FText Detail = FText::Format(LOCTEXT("PoliticaDetalhe", "{0}/mês · {1}"), QuadraFormat::Money(P.CostPerMonth, Data.General.Currency), QuadraText::JoinAnd(Only));
		Rows->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0.f, 0.f, FQuadraUi::S3, 0.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(QuadraText::Name(TEXT("politicas"), P.Id, P.Name), U.FontSize, true, FSlateColor(U.Text))]
				+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(Detail, U.FontSize, false, FSlateColor(U.Label), Wrap)]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				U.Button(TAttribute<FText>::CreateLambda([this, Policy]()
					{
						return City.IsValid() && City->IsReady() && City->GetSim().GetPolitics().IsPolicyActive(Policy) ? LOCTEXT("Ligada", "Ligada") : LOCTEXT("Desligada", "Desligada");
					}),
					[this, Policy]()
					{
						if (City.IsValid() && City->IsReady())
						{
							City->Enqueue(MakeUnique<FCmdSetPolicy>(Policy, !City->GetSim().GetPolitics().IsPolicyActive(Policy)));
						}
					},
					[this, Policy]() { return City.IsValid() && City->IsReady() && City->GetSim().GetPolitics().IsPolicyActive(Policy); },
					EQuadraButton::Normal,
					TAttribute<bool>::CreateLambda([this, Policy]()
					{
						// Travada pela prefeitura, só desliga (save antigo pode ter política ligada).
						return City.IsValid() && City->IsReady() && City->GetSim().GetPolitics().IsPolicyAllowed(Policy, City->GetSim().GetData())
							&& (FeatureLock(static_cast<uint8>(EUnlockFeature::Policies)).IsEmpty() || City->GetSim().GetPolitics().IsPolicyActive(Policy));
					}),
					110.f)
			]
		];
	}
	// A lista cresce com as políticas do JSON: rola dentro de uma altura que cabe na tela.
	return BudgetScroll(Rows);
}

FText SQuadraHud::FeatureLock(uint8 Feature) const
{
	if (!City.IsValid() || !City->IsReady() || City->GetSim().IsUnlocked(EUnlockKind::Feature, Feature))
	{
		return FText::GetEmpty();
	}
	return City->GetSim().UnlockReason(EUnlockKind::Feature, Feature);
}

TSharedRef<SWidget> SQuadraHud::MakeBudgetHistory()
{
	const FQuadraUi& U = *Ui;
	const FQuadraVisualConfig& Visual = City->GetPresentation().Visual;
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	auto Samples = [this]() -> const TArray<FHistorySample>*
	{
		return City.IsValid() && City->IsReady() ? &City->GetSim().GetHistory().GetSamples() : nullptr;
	};
	Rows->AddSlot().AutoHeight()
	[
		SNew(SBox)
		.Visibility_Lambda([Samples]() { const TArray<FHistorySample>* S = Samples(); return !S || S->Num() < 2 ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		[
			U.TextBlock(LOCTEXT("HistoricoVazio", "Os gráficos começam no primeiro mês fechado."), U.FontSize, false, FSlateColor(U.Dim), Wrap)
		]
	];
	// Um gráfico: título, o valor do último mês à direita e as linhas.
	auto Chart = [&](const FText& Title, TFunction<FText(const FHistorySample&)> Now, TFunction<void(const TArray<FHistorySample>&, TArray<FQuadraChartSeries>&)> Build,
		TOptional<FVector2D> Range)
	{
		Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S2, 0.f, FQuadraUi::S1)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)[U.TextBlock(Title, U.FontSize, true, FSlateColor(U.Text))]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				U.TextBlock(TAttribute<FText>::CreateLambda([Samples, Now]()
				{
					const TArray<FHistorySample>* S = Samples();
					return S && S->Num() > 0 ? Now(S->Last()) : FText::GetEmpty();
				}), U.FontSize, false, FSlateColor(U.Dim))
			]
		];
		Rows->AddSlot().AutoHeight()
		[
			SNew(SQuadraChart)
			.Height(76.f)
			.Thickness(3.f)
			.Range(Range)
			.GridColor(U.Text)
			.Series([Samples, Build](TArray<FQuadraChartSeries>& Out)
			{
				if (const TArray<FHistorySample>* S = Samples())
				{
					Build(*S, Out);
				}
			})
		];
	};
	auto One = [](const TArray<FHistorySample>& S, TArray<FQuadraChartSeries>& Out, const FLinearColor& Color, TFunction<float(const FHistorySample&)> Get)
	{
		FQuadraChartSeries& Line = Out.AddDefaulted_GetRef();
		Line.Color = Color;
		for (const FHistorySample& Sample : S)
		{
			Line.Values.Add(Get(Sample));
		}
	};
	const FString Currency = City->GetSim().GetData().General.Currency;
	const FLinearColor Action = U.Action, Success = U.Success, Error = U.Error;
	const FLinearColor Second = FLinearColor(FColor(0x7F, 0x64, 0xBC));
	Chart(LOCTEXT("GraficoPopulacao", "População"), [](const FHistorySample& S) { return QuadraFormat::Integer(S.Population); },
		[One, Action](const TArray<FHistorySample>& S, TArray<FQuadraChartSeries>& Out) { One(S, Out, Action, [](const FHistorySample& X) { return static_cast<float>(X.Population); }); }, {});
	Chart(LOCTEXT("GraficoCaixa", "Caixa"), [Currency](const FHistorySample& S) { return QuadraFormat::Money(S.Money, Currency); },
		[One, Action](const TArray<FHistorySample>& S, TArray<FQuadraChartSeries>& Out) { One(S, Out, Action, [](const FHistorySample& X) { return static_cast<float>(X.Money); }); }, {});
	Chart(LOCTEXT("GraficoReceitaEDespesa", "Receita e despesa"),
		[Currency](const FHistorySample& S) { return FText::Format(LOCTEXT("ReceitaMenosDespesa", "{0} / {1}"), QuadraFormat::Money(S.Income, Currency), QuadraFormat::Money(S.Expenses, Currency)); },
		[One, Success, Error](const TArray<FHistorySample>& S, TArray<FQuadraChartSeries>& Out)
		{
			One(S, Out, Success, [](const FHistorySample& X) { return static_cast<float>(X.Income); });
			One(S, Out, Error, [](const FHistorySample& X) { return static_cast<float>(X.Expenses); });
		}, {});
	Chart(LOCTEXT("GraficoFelicidadeAprovacao", "Felicidade e aprovação"),
		[](const FHistorySample& S) { return FText::Format(LOCTEXT("DoisPercentuais", "{0} / {1}"), QuadraFormat::Percent(S.Happiness), QuadraFormat::Percent(S.Approval)); },
		[One, Second, Action](const TArray<FHistorySample>& S, TArray<FQuadraChartSeries>& Out)
		{
			One(S, Out, Action, [](const FHistorySample& X) { return X.Happiness; });
			One(S, Out, Second, [](const FHistorySample& X) { return X.Approval; });
		}, FVector2D(0.0, 1.0));
	Chart(LOCTEXT("GraficoDesemprego", "Desemprego"), [](const FHistorySample& S) { return QuadraFormat::Percent(S.Unemployment); },
		[One, Action](const TArray<FHistorySample>& S, TArray<FQuadraChartSeries>& Out) { One(S, Out, Action, [](const FHistorySample& X) { return X.Unemployment; }); }, FVector2D(0.0, 0.5));
	// Demanda nas cores das zonas, como as barras do canto.
	FLinearColor ZoneColor[3] = { Action, Action, Action };
	const TCHAR* ZoneIds[3] = { TEXT("residencial"), TEXT("comercial"), TEXT("industrial") };
	for (int32 k = 0; k < 3; ++k)
	{
		if (const FLinearColor* Found = Visual.ZoneCellColors.Find(ZoneIds[k]))
		{
			ZoneColor[k] = Found->CopyWithNewOpacity(1.f);
		}
	}
	Chart(LOCTEXT("GraficoDemanda", "Demanda de moradia, comércio e indústria"), [](const FHistorySample&) { return FText::GetEmpty(); },
		[One, ZoneColor](const TArray<FHistorySample>& S, TArray<FQuadraChartSeries>& Out)
		{
			for (int32 k = 0; k < 3; ++k)
			{
				One(S, Out, ZoneColor[k], [k](const FHistorySample& X) { return X.Demand[k]; });
			}
		}, FVector2D(-1.0, 1.0));
	return BudgetScroll(Rows);
}

TSharedRef<SWidget> SQuadraHud::MakeBudgetFunding()
{
	const FQuadraUi& U = *Ui;
	const FCityData& Data = City->GetSim().GetData();
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	auto Ready = [this]() { return City.IsValid() && City->IsReady(); };
	Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S2)
	[
		U.TextBlock(FText::Format(LOCTEXT("VerbaComo", "Verba de cada serviço, de {0}% a {1}% do normal: a capacidade e a manutenção andam junto, e o alcance vai de 75% a 125%."),
			Data.Economy.FundingMin, Data.Economy.FundingMax), U.FontSize, false, FSlateColor(U.Label), Wrap)
	];
	// Só os serviços que têm prédio público (o transporte e os prédios que liberam não têm capacidade a dividir).
	const EServiceKind Kinds[] = { EServiceKind::Power, EServiceKind::Water, EServiceKind::Sewage, EServiceKind::Police, EServiceKind::Fire, EServiceKind::Health,
		EServiceKind::Garbage, EServiceKind::Leisure, EServiceKind::Post, EServiceKind::Library, EServiceKind::Education, EServiceKind::Cemetery };
	for (const EServiceKind Kind : Kinds)
	{
		if (!Data.Services.Types.ContainsByPredicate([Kind](const FPublicBuildingType& T) { return T.Service == Kind && !T.bPrivateSchool; }))
		{
			continue;
		}
		Rows->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			U.StepperRow(Capitalized(ServiceKindName(Kind)),
				[this, Ready, Kind]()
				{
					if (!Ready())
					{
						return FText::GetEmpty();
					}
					// A manutenção dos prédios deste serviço com a verba de agora.
					const FCitySimulation& Sim = City->GetSim();
					const double Share = Sim.GetEconomy().GetExtras().FundingShare(Kind);
					double Upkeep = 0.0;
					Sim.GetBuildings().ForEach([&](int32, const FBuilding& B)
					{
						if (B.IsPublic() && Sim.GetData().Services.Types[B.PublicType].Service == Kind && !Sim.GetData().Services.Types[B.PublicType].bPrivateSchool)
						{
							Upkeep += Sim.GetData().Services.Types[B.PublicType].UpkeepPerMonth * Share;
						}
					});
					return FText::Format(LOCTEXT("VerbaValor", "{0}% · {1}/mês"), Sim.GetEconomy().GetExtras().Funding[static_cast<int32>(Kind)],
						QuadraFormat::Money(FMath::RoundToInt64(Upkeep), Sim.GetData().General.Currency));
				},
				[this, Ready, Kind](int32 Delta)
				{
					if (Ready())
					{
						const FCitySimulation& Sim = City->GetSim();
						const FEconomyConfig& E = Sim.GetData().Economy;
						const int32 Now = Sim.GetEconomy().GetExtras().Funding[static_cast<int32>(Kind)];
						City->Enqueue(MakeUnique<FCmdSetFunding>(Kind, FMath::Clamp(Now + Delta * E.FundingStep, E.FundingMin, E.FundingMax)));
					}
				},
				nullptr, 0.f, 250.f)
		];
	}
	return BudgetScroll(Rows);
}

TSharedRef<SWidget> SQuadraHud::BudgetScroll(const TSharedRef<SWidget>& Rows)
{
	return SNew(SScrollBox).Style(&Ui->ScrollBoxStyle()).ScrollBarStyle(&Ui->ScrollStyle()).ScrollBarThickness(FVector2D(10.f, 10.f))
		+ SScrollBox::Slot().Padding(0.f, FQuadraUi::S1, FQuadraUi::S4, FQuadraUi::S3)[Rows];
}

TSharedRef<SWidget> SQuadraHud::MakeBudgetBank()
{
	const FQuadraUi& U = *Ui;
	const FCityData& Data = City->GetSim().GetData();
	const FEconomyConfig& E = Data.Economy;
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	auto Ready = [this]() { return City.IsValid() && City->IsReady(); };
	auto Lock = [this]() { return FeatureLock(static_cast<uint8>(EUnlockFeature::Loans)); };
	Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S2)
	[
		U.TextBlock(TAttribute<FText>::CreateLambda([this, Ready, Lock]()
		{
			if (!Ready())
			{
				return FText::GetEmpty();
			}
			const FText Locked = Lock();
			return !Locked.IsEmpty() ? FText::Format(LOCTEXT("BancoTravado", "O banco ainda não abriu: {0}."), Locked)
				: FText::Format(LOCTEXT("BancoComo", "O dinheiro entra na hora; a parcela fixa sai todo mês até acabar. Quitar paga o que falta de uma vez, sem os juros que viriam. No máximo {0} ao mesmo tempo."), City->GetSim().GetData().Economy.MaxLoans);
		}), U.FontSize, false, FSlateColor(U.Dim), Wrap)
	];
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S1)[U.Caption(LOCTEXT("Ofertas", "Ofertas"))];
	for (int32 Option = 0; Option < E.LoanOptions.Num(); ++Option)
	{
		const FEconomyConfig::FLoanOption& O = E.LoanOptions[Option];
		const int64 Payment = FEconomy::LoanPaymentOf(O.Amount, O.MonthlyRate, O.Months);
		FFormatNamedArguments Args;
		Args.Add(TEXT("Valor"), QuadraFormat::Money(O.Amount, Data.General.Currency));
		Args.Add(TEXT("Meses"), O.Months);
		Args.Add(TEXT("Juros"), FText::AsCultureInvariant(FString::Printf(TEXT("%.1f%%"), O.MonthlyRate * 100.0)));
		Args.Add(TEXT("Parcela"), QuadraFormat::Money(Payment, Data.General.Currency));
		Args.Add(TEXT("Total"), QuadraFormat::Money(Payment * O.Months, Data.General.Currency));
		const FText Detail = FText::Format(LOCTEXT("OfertaDetalhe", "{Meses} parcelas de {Parcela} ({Juros} ao mês, {Total} no fim)"), Args);
		Rows->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0.f, 0.f, FQuadraUi::S3, 0.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(QuadraFormat::Money(O.Amount, Data.General.Currency), U.FontSize, true, FSlateColor(U.Text))]
				+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(Detail, U.FontSize, false, FSlateColor(U.Label), Wrap)]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				U.Button(LOCTEXT("PegarEmprestimo", "Pegar"),
					[this, Ready, Option]() { if (Ready()) { City->Enqueue(MakeUnique<FCmdTakeLoan>(Option)); } },
					nullptr, EQuadraButton::Normal,
					TAttribute<bool>::CreateLambda([this, Ready, Option]() { return Ready() && City->GetSim().Preview(FCmdTakeLoan(Option)).bOk; }),
					110.f)
			]
		];
	}
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S3, 0.f, FQuadraUi::S1)[U.Caption(LOCTEXT("EmprestimosAtivos", "Empréstimos ativos"))];
	Rows->AddSlot().AutoHeight()
	[
		U.TextBlock(TAttribute<FText>::CreateLambda([this, Ready]()
		{
			return Ready() && City->GetSim().GetEconomy().GetLoans().Num() == 0 ? LOCTEXT("SemEmprestimos", "Nenhum. A cidade não deve nada ao banco.") : FText::GetEmpty();
		}), U.FontSize, false, FSlateColor(U.Dim), Wrap)
	];
	for (int32 Loan = 0; Loan < FMath::Max(1, E.MaxLoans); ++Loan)
	{
		auto Alive = [this, Ready, Loan]() { return Ready() && City->GetSim().GetEconomy().GetLoans().IsValidIndex(Loan); };
		Rows->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SHorizontalBox)
			.Visibility_Lambda([Alive]() { return Alive() ? EVisibility::Visible : EVisibility::Collapsed; })
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0.f, 0.f, FQuadraUi::S3, 0.f)
			[
				U.TextBlock(TAttribute<FText>::CreateLambda([this, Alive, Loan]()
				{
					if (!Alive())
					{
						return FText::GetEmpty();
					}
					const FCitySimulation& Sim = City->GetSim();
					const FLoan& L = Sim.GetEconomy().GetLoans()[Loan];
					return FText::Format(LOCTEXT("EmprestimoLinha", "Falta {0}: {1} por mês, {2} parcela(s)"),
						QuadraFormat::Money(FMath::CeilToInt64(L.Remaining), Sim.GetData().General.Currency),
						QuadraFormat::Money(L.Payment, Sim.GetData().General.Currency), L.MonthsLeft);
				}), U.FontSize, false, FSlateColor(U.Text), Wrap)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				U.Button(LOCTEXT("Quitar", "Quitar"),
					[this, Alive, Loan]() { if (Alive()) { City->Enqueue(MakeUnique<FCmdRepayLoan>(Loan)); } },
					nullptr, EQuadraButton::Quiet,
					TAttribute<bool>::CreateLambda([this, Alive, Loan]() { return Alive() && City->GetSim().Preview(FCmdRepayLoan(Loan)).bOk; }),
					110.f)
			]
		];
	}
	return BudgetScroll(Rows);
}

const TArray<int64>& SQuadraHud::WardResidents() const
{
	const double Now = FPlatformTime::Seconds();
	if (Now - WardCacheAt < 0.5 || !City.IsValid() || !City->IsReady())
	{
		return WardResidentCache;
	}
	WardCacheAt = Now;
	const FCityWards& Wards = City->GetSim().GetWards();
	WardResidentCache.Init(0, Wards.NumSlots());
	if (Wards.Count() > 0)
	{
		City->GetSim().GetBuildings().ForEach([&](int32, const FBuilding& B)
		{
			const int32 Ward = B.IsPublic() ? INDEX_NONE : Wards.Find(B.Center);
			if (Ward != INDEX_NONE)
			{
				WardResidentCache[Ward] += B.Occupants;
			}
		});
	}
	return WardResidentCache;
}

TSharedRef<SWidget> SQuadraHud::MakeWardList()
{
	const FQuadraUi& U = *Ui;
	constexpr int32 MaxRows = 8;
	static_assert(MaxRows >= FCityWards::MaxWards, "a lista precisa mostrar todos os distritos");
	auto WardAt = [this](int32 Row) -> int32
	{
		if (!City.IsValid() || !City->IsReady())
		{
			return INDEX_NONE;
		}
		const FCityWards& Wards = City->GetSim().GetWards();
		for (int32 W = 0, Seen = 0; W < Wards.NumSlots(); ++W)
		{
			if (Wards.IsAlive(W) && Seen++ == Row)
			{
				return W;
			}
		}
		return INDEX_NONE;
	};
	const FPoliticsConfig& Politics = City->GetSim().GetData().Politics;
	TArray<int32> LocalPolicies;
	for (int32 P = 0; P < Politics.Policies.Num(); ++P)
	{
		if (Politics.Policies[P].bWard)
		{
			LocalPolicies.Add(P);
		}
	}
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S1)
	[
		U.TextBlock(TAttribute<FText>::CreateLambda([this]()
		{
			if (!City.IsValid() || !City->IsReady())
			{
				return FText::GetEmpty();
			}
			return City->GetSim().GetWards().Count() == 0
				? LOCTEXT("DistritosVazio", "Nenhum distrito. Com a ferramenta Distrito, arraste uma área: dentro dela dá para mudar o imposto e ligar políticas só ali.")
				: FText::Format(LOCTEXT("DistritosResumo", "{0} distrito(s). O imposto do distrito soma pontos ao da zona; a política no distrito custa pela parte da população que mora nele."),
					City->GetSim().GetWards().Count());
		}), U.FontSize, false, FSlateColor(U.Dim), Wrap)
	];
	for (int32 Row = 0; Row < MaxRows; ++Row)
	{
		TSharedRef<SWrapBox> Buttons = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(FQuadraUi::S2, 0.f));
		auto Tax = [this, WardAt, Row](int32 Delta)
		{
			const int32 Ward = WardAt(Row);
			if (Ward != INDEX_NONE)
			{
				City->Enqueue(MakeUnique<FCmdSetWardTax>(Ward, FMath::Clamp(City->GetSim().GetWards().Get(Ward).TaxDelta + Delta, -FCityWards::MaxTaxDelta, FCityWards::MaxTaxDelta)));
			}
		};
		Buttons->AddSlot()[U.Button(LOCTEXT("ImpostoMenos", "Imposto -1"), [Tax]() { Tax(-1); }, nullptr, EQuadraButton::Normal)];
		Buttons->AddSlot()[U.Button(LOCTEXT("ImpostoMais", "Imposto +1"), [Tax]() { Tax(1); }, nullptr, EQuadraButton::Normal)];
		for (const int32 Policy : LocalPolicies)
		{
			const FPolicyType& Type = Politics.Policies[Policy];
			Buttons->AddSlot()
			[
				U.Button(QuadraText::Name(TEXT("politicas"), Type.Id, Type.Name),
					[this, WardAt, Row, Policy]()
					{
						const int32 Ward = WardAt(Row);
						if (Ward != INDEX_NONE)
						{
							City->Enqueue(MakeUnique<FCmdSetWardPolicy>(Ward, Policy, !City->GetSim().GetWards().HasPolicy(Ward, Policy)));
						}
					},
					[this, WardAt, Row, Policy]() { const int32 Ward = WardAt(Row); return Ward != INDEX_NONE && City->GetSim().GetWards().HasPolicy(Ward, Policy); },
					EQuadraButton::Normal)
			];
		}
		Buttons->AddSlot()
		[
			U.Button(LOCTEXT("TirarDistrito", "Tirar"), [this, WardAt, Row]()
			{
				const int32 Ward = WardAt(Row);
				if (Ward != INDEX_NONE)
				{
					City->Enqueue(MakeUnique<FCmdRemoveWard>(Ward));
				}
			}, nullptr, EQuadraButton::Quiet)
		];
		Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S2, 0.f, 0.f)
		[
			// Texto em cima e botões embaixo: no monitor em pé a linha inteira não cabe ao lado dos botões.
			SNew(SVerticalBox)
			.Visibility_Lambda([WardAt, Row]() { return WardAt(Row) != INDEX_NONE ? EVisibility::Visible : EVisibility::Collapsed; })
			+ SVerticalBox::Slot().AutoHeight()
			[
				U.TextBlock(TAttribute<FText>::CreateLambda([this, WardAt, Row]()
				{
					const int32 Ward = WardAt(Row);
					if (Ward == INDEX_NONE)
					{
						return FText::GetEmpty();
					}
					const FWard& W = City->GetSim().GetWards().Get(Ward);
					const TArray<int64>& People = WardResidents();
					return FText::Format(LOCTEXT("DistritoLinha", "Distrito {0}: {1} morador(es), {2} área(s), imposto {3} ponto(s) sobre o da zona"),
						W.Number, QuadraFormat::Integer(People.IsValidIndex(Ward) ? People[Ward] : 0), W.Areas.Num(),
						FText::AsCultureInvariant(FString::Printf(TEXT("%+d"), W.TaxDelta)));
				}), U.FontSize, false, FSlateColor(U.Text), Wrap)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, 0.f)[Buttons]
		];
	}
	return Rows;
}

const TArray<int32>& SQuadraHud::CondoHouseholds() const
{
	const double Now = FPlatformTime::Seconds();
	if (Now - CondoCacheAt < 0.5 || !City.IsValid() || !City->IsReady())
	{
		return CondoHouseholdCache;
	}
	CondoCacheAt = Now;
	const FCitySimulation& Sim = City->GetSim();
	const FCondominiums& Condos = Sim.GetCondos();
	CondoHouseholdCache.Init(0, Condos.NumSlots());
	if (Condos.Count() == 0)
	{
		return CondoHouseholdCache;
	}
	const FCityData& Data = Sim.GetData();
	Sim.GetBuildings().ForEach([&](int32, const FBuilding& B)
	{
		if (B.IsPublic() || B.bAbandoned || !Data.Buildings.Types.IsValidIndex(B.Type) || Data.Buildings.Types[B.Type].Households <= 0)
		{
			return;
		}
		const int32 Condo = Condos.Find(B.Center);
		if (Condo != INDEX_NONE)
		{
			CondoHouseholdCache[Condo] += FMath::Min(Data.Buildings.Types[B.Type].Households, FMath::FloorToInt32(B.Occupants / Data.Economy.PeoplePerHousehold));
		}
	});
	return CondoHouseholdCache;
}

TSharedRef<SWidget> SQuadraHud::MakeCondoList()
{
	const FQuadraUi& U = *Ui;
	constexpr int32 MaxRows = 10;
	auto CondoAt = [this](int32 Row) -> int32
	{
		if (!City.IsValid() || !City->IsReady())
		{
			return INDEX_NONE;
		}
		const FCondominiums& Condos = City->GetSim().GetCondos();
		for (int32 C = 0, Seen = 0; C < Condos.NumSlots(); ++C)
		{
			if (Condos.IsAlive(C) && Seen++ == Row)
			{
				return C;
			}
		}
		return INDEX_NONE;
	};
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S1)
	[
		U.TextBlock(TAttribute<FText>::CreateLambda([this]()
		{
			if (!City.IsValid() || !City->IsReady())
			{
				return FText::GetEmpty();
			}
			const FCitySimulation& Sim = City->GetSim();
			const FEconomyConfig& E = Sim.GetData().Economy;
			if (!E.bCondos)
			{
				return LOCTEXT("SemCondominios", "Esta partida não tem condomínio.");
			}
			return Sim.GetCondos().Count() == 0
				? FText::Format(LOCTEXT("CondominiosVazio", "Nenhum condomínio. A mensalidade paga segurança e coleta próprias a partir de {0} por domicílio; a prefeitura cobra imposto sobre ela."),
					QuadraFormat::Money(FMath::RoundToInt64(E.CondoCostPerHousehold), Sim.GetData().General.Currency))
				: FText::Format(LOCTEXT("CondominiosResumo", "{0} condomínio(s). Com mensalidade de pelo menos {1} por domicílio a segurança e a coleta são deles."),
					Sim.GetCondos().Count(), QuadraFormat::Money(FMath::RoundToInt64(E.CondoCostPerHousehold), Sim.GetData().General.Currency));
		}), U.FontSize, false, FSlateColor(U.Dim), Wrap)
	];
	for (int32 Row = 0; Row < MaxRows; ++Row)
	{
		auto Fee = [this, CondoAt, Row](double Delta)
		{
			const int32 Condo = CondoAt(Row);
			if (Condo != INDEX_NONE)
			{
				City->Enqueue(MakeUnique<FCmdSetCondoFee>(Condo, FMath::Max(0.0, City->GetSim().GetCondos().Get(Condo).Fee + Delta)));
			}
		};
		Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, 0.f)
		[
			// Texto em cima e botões embaixo: no monitor em pé a linha inteira não cabe ao lado dos botões.
			SNew(SVerticalBox)
			.Visibility_Lambda([CondoAt, Row]() { return CondoAt(Row) != INDEX_NONE ? EVisibility::Visible : EVisibility::Collapsed; })
			+ SVerticalBox::Slot().AutoHeight()
			[
				U.TextBlock(TAttribute<FText>::CreateLambda([this, CondoAt, Row]()
				{
					const int32 Condo = CondoAt(Row);
					if (Condo == INDEX_NONE)
					{
						return FText::GetEmpty();
					}
					const FCitySimulation& Sim = City->GetSim();
					const FCondo& C = Sim.GetCondos().Get(Condo);
					const TArray<int32>& Households = CondoHouseholds();
					FFormatNamedArguments Args;
					Args.Add(TEXT("Numero"), Row + 1);
					Args.Add(TEXT("Largura"), FMath::RoundToInt32(C.Box.GetSize().X));
					Args.Add(TEXT("Fundo"), FMath::RoundToInt32(C.Box.GetSize().Y));
					Args.Add(TEXT("Domicilios"), Households.IsValidIndex(Condo) ? Households[Condo] : 0);
					Args.Add(TEXT("Mensalidade"), QuadraFormat::Money(FMath::RoundToInt64(C.Fee), Sim.GetData().General.Currency));
					Args.Add(TEXT("Estado"), Sim.GetCondos().IsFunded(Condo, Sim.GetData())
						? LOCTEXT("CondominioPago", "segurança e coleta próprias") : LOCTEXT("CondominioSemDinheiro", "mensalidade não paga a segurança"));
					return FText::Format(LOCTEXT("CondominioLinha", "Condomínio {Numero}: {Largura} x {Fundo} m, {Domicilios} domicílio(s), mensalidade {Mensalidade}; {Estado}."), Args);
				}), U.FontSize, false, FSlateColor(U.Text), Wrap)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f)
			[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				U.Button(LOCTEXT("MensalidadeMenos", "Mensalidade −"), [Fee]() { Fee(-5.0); }, nullptr, EQuadraButton::Quiet)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S1, 0.f, 0.f, 0.f)
			[
				U.Button(LOCTEXT("MensalidadeMais", "Mensalidade +"), [Fee]() { Fee(5.0); }, nullptr, EQuadraButton::Quiet)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S1, 0.f, 0.f, 0.f)
			[
				U.Button(LOCTEXT("TirarCondominio", "Tirar"), [this, CondoAt, Row]()
				{
					const int32 Condo = CondoAt(Row);
					if (Condo != INDEX_NONE)
					{
						City->Enqueue(MakeUnique<FCmdRemoveCondo>(Condo));
					}
				}, nullptr, EQuadraButton::Quiet)
			]
			]
		];
	}
	return Rows;
}

void SQuadraHud::ChangeTax(int32 Zone, int32 Delta)
{
	if (City.IsValid() && City->IsReady())
	{
		City->Enqueue(MakeUnique<FCmdSetTax>(Zone, City->GetSim().GetEconomy().GetTax(Zone) + Delta));
	}
}

// ---------------------------------------------------------------- partes pequenas

void SQuadraHud::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	DpiScale = FMath::Max(0.1f, AllottedGeometry.Scale);
	ViewWidth = AllottedGeometry.GetLocalSize().X;
	ViewHeight = AllottedGeometry.GetLocalSize().Y;
	bNarrow = ViewWidth < NarrowWidth;
	bTiny = ViewWidth < TinyWidth;
	UpdateRuler();
	FollowActiveTool();
	FitBuildBar();
	RefreshAlerts(InCurrentTime);
	if (City.IsValid() && City->IsReady())
	{
		// Velocidade de verdade: passos por segundo medidos contra os do 1x. Só aparece depois de 1,5 s abaixo
		// de 90% do pedido, para não piscar com a variação normal do quadro nem na troca de velocidade.
		const FCityClock& Clock = City->GetSim().GetClock();
		const double Requested = Clock.GetMultiplier();
		RealMultiplier = City->GetStepsPerSecond() * Clock.GetStepSeconds();
		const double Now = FPlatformTime::Seconds();
		if (Clock.GetSpeedIndex() != SlowSpeedIndex || !QuadraFormat::IsSpeedBehind(Requested, RealMultiplier))
		{
			SlowSince = 0.0;
			SlowSpeedIndex = Clock.GetSpeedIndex();
		}
		else if (SlowSince == 0.0)
		{
			SlowSince = Now;
		}
		bShowRealSpeed = SlowSince > 0.0 && Now - SlowSince > 1.5;
	}
	if (Controller.IsValid() && Controller->GetBarRequestSerial() != SeenBarRequest)
	{
		SeenBarRequest = Controller->GetBarRequestSerial();
		OpenCategory = Controller->GetBarRequestCategory();
		// Ferramenta pega pela tecla com o orçamento aberto: o quadro sai da frente da cidade.
		if (City.IsValid() && City->IsBudgetVisible())
		{
			City->SetBudgetVisible(false);
		}
	}
	if (City.IsValid() && City->IsReady())
	{
		const int32 Warnings = City->GetSim().GetPolitics().GetWarningCount();
		if (Warnings > SeenWarnings)
		{
			City->PlaySound(EQuadraSound::Refused);
		}
		SeenWarnings = Warnings;
	}
}

void SQuadraHud::FitBuildBar()
{
	if (!City.IsValid() || !City->IsReady() || !BuildBarBox.IsValid())
	{
		return;
	}
	const bool bWanted = ViewWidth < CompactWidth;
	if (bWanted == bCompact && FMath::IsNearlyEqual(FittedHeight, ViewHeight, 1.f))
	{
		return;
	}
	bCompact = bWanted;
	FittedHeight = ViewHeight;
	BuildBarBox->SetContent(MakeBuildBar());
	if (BudgetBody.IsValid())
	{
		BudgetBody->SetContent(MakeBudgetColumns());
	}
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
	// Metros por pixel no meio da tela: dois raios, 100 px um do outro, até o relevo.
	constexpr float ProbePixels = 100.f;
	const UQuadraCitySubsystem* CityPtr = City.Get();
	auto Ground = [PC, CityPtr](const FVector2D& Screen, FVector& Out)
	{
		FVector Origin, Dir;
		return PC->DeprojectScreenPositionToWorld(Screen.X, Screen.Y, Origin, Dir) && CityPtr->TraceGround(Origin, Dir, Out);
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

TSharedRef<SWidget> SQuadraHud::MakeRuler()
{
	const FQuadraUi& U = *Ui;
	auto Bar = [this, &U](float Width, float Height)
	{
		return SNew(SBox).WidthOverride(Width > 0.f ? FOptionalSize(Width) : FOptionalSize()).HeightOverride(Height)[SNew(SImage).Image(U.Solid()).ColorAndOpacity(FSlateColor(U.Text))];
	};
	return U.Panel(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride_Lambda([this]() { return FOptionalSize(RulerWidth); }).HeightOverride(12.f)
			[
				SNew(SOverlay)
				+ SOverlay::Slot().HAlign(HAlign_Left)[Bar(3.f, 12.f)]
				+ SOverlay::Slot().HAlign(HAlign_Right)[Bar(3.f, 12.f)]
				+ SOverlay::Slot().VAlign(VAlign_Bottom)[Bar(0.f, 3.f)]
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S3, 0.f, 0.f, 0.f)
		[
			U.TextBlock(TAttribute<FText>::CreateLambda([this]()
			{
				const bool bKm = RulerMeters >= 1000.0;
				return FText::Format(bKm ? LOCTEXT("Km", "{0} km") : LOCTEXT("M", "{0} m"), FText::AsNumber(bKm ? RulerMeters / 1000.0 : RulerMeters));
			}), U.FontSize, false, FSlateColor(U.Text))
		], FMargin(FQuadraUi::S4, 9.f));
}

TSharedRef<SWidget> SQuadraHud::MakeDemandBars()
{
	constexpr float Step = 60.f;
	const FQuadraUi& U = *Ui;
	const FCityData& Data = City->GetSim().GetData();
	const FQuadraVisualConfig& Visual = City->GetPresentation().Visual;
	ZoneColors.Reset();
	TArray<SQuadraSkyline::FZone> Shapes;
	TSharedRef<SHorizontalBox> Icons = SNew(SHorizontalBox);
	for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
	{
		const FLinearColor* Found = Visual.ZoneCellColors.Find(Data.Zones.Types[Zone].Id);
		ZoneColors.Add(Found ? Found->CopyWithNewOpacity(1.f) : FLinearColor::Gray);
		// A zona de densidade (ciclo 11) tem o mesmo papel da origem: o prédio da origem já diz a demanda.
		if (Data.Zones.Types[Zone].BuildingZone != INDEX_NONE)
		{
			continue;
		}
		SQuadraSkyline::FZone& Shape = Shapes.AddDefaulted_GetRef();
		Shape.Color = ZoneColors[Zone];
		Shape.Shape = FMath::Min(Shapes.Num() - 1, 3);
		Shape.Demand = [this, Zone]() { return City.IsValid() && City->IsReady() ? City->GetSim().GetEconomy().GetDemand(Zone) : 0.0; };
		Icons->AddSlot().AutoWidth()
		[
			SNew(SBox).WidthOverride(Step).HAlign(HAlign_Center)
			[
				// Zona travada: o ícone fica apagado (o submenu diz o que falta).
				U.IconImage(Data.Zones.Types[Zone].Id, TAttribute<FSlateColor>::CreateLambda([this, Zone]()
				{
					return FSlateColor(City->GetSim().IsUnlocked(EUnlockKind::Zone, Zone) ? Ui->Text : Ui->SideLine);
				}), 26.f)
			]
		];
	}
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[SNew(SQuadraSkyline).Zones(Shapes).Ground(U.Text).Step(Step).Above(42.f).Below(18.f)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f)[Icons];
}

TSharedRef<SWidget> SQuadraHud::MakeSpeedButtons()
{
	const FQuadraUi& U = *Ui;
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	const FCityClock& Clock = City->GetSim().GetClock();
	const int32 Count = Clock.GetSpeedCount();
	for (int32 i = 0; i < Count; ++i)
	{
		const double Multiplier = Clock.GetSpeed(i).Multiplier;
		auto IsActive = [this, i]() { return City->IsReady() && City->GetSim().GetClock().GetSpeedIndex() == i; };
		FQuadraPieceButton Args;
		Args.OnClick = [this, i]() { City->SetSpeedIndex(i); };
		Args.IsActive = IsActive;
		Args.Padding = FMargin(FQuadraUi::S3, 0.f);
		Args.MinSize = FVector2D(50.0, 50.0);
		if (Multiplier <= 0.0)
		{
			Args.Content = U.Glyph(EQuadraGlyph::Pause, U.PieceInk(IsActive), 22.f);
		}
		else
		{
			const FText Base = QuadraFormat::Speed(Multiplier);
			Args.Content = U.TextBlock(TAttribute<FText>::CreateLambda([this, IsActive, Base, Multiplier]()
			{
				if (!IsActive() || !bShowRealSpeed)
				{
					return Base;
				}
				// With no room for both, the speed it is really going at is the one that matters.
				return bTiny ? QuadraFormat::Speed(RealMultiplier) : QuadraFormat::SpeedWithReal(Multiplier, RealMultiplier);
			}), U.FontSize, false, U.PieceInk(IsActive));
		}
		TSharedPtr<SWidget> Button;
		Row->AddSlot().AutoWidth().Padding(i > 0 ? 6.f : 0.f, 0.f, 0.f, 0.f)
		[
			SNew(SBox)
			// Na interface compacta ficam a pausa, a normal, a mais rápida e a que está valendo.
			.Visibility_Lambda([this, i, Count, IsActive]() { return ShownIf(!bCompact || i <= 1 || i == Count - 1 || IsActive()); })
			[
				SAssignNew(Button, SBox)[U.PieceButton(MoveTemp(Args))]
			]
		];
		if (Multiplier <= 0.0)
		{
			PauseButton = Button;
		}
	}
	return Row;
}

TSharedRef<SWidget> SQuadraHud::MakeBuildingPanel()
{
	const FQuadraUi& U = *Ui;
	constexpr float Width = 460.f;
	return SNew(SBox).WidthOverride(Width)
	[
		U.Panel(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(SWidgetSwitcher)
					.WidgetIndex_Lambda([this]() { return Controller.IsValid() && Controller->GetSelectedRoad().IsSet() ? 1 : 0; })
					+ SWidgetSwitcher::Slot()[U.Caption(LOCTEXT("PainelPredio", "Prédio"))]
					+ SWidgetSwitcher::Slot()[U.Caption(LOCTEXT("PainelTrecho", "Trecho"))]
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					U.Button(LOCTEXT("Fechar", "Fechar"), [this]() { if (Controller.IsValid()) { Controller->ClearSelection(); } }, nullptr, EQuadraButton::Quiet)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, FQuadraUi::S2)
			[
				U.TextBlock(TAttribute<FText>::CreateSP(this, &SQuadraHud::BuildingPanelTitle), U.BigSize, true, FSlateColor(U.Text), Width - FQuadraUi::S5 * 2.f)
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				U.TextBlock(TAttribute<FText>::CreateSP(this, &SQuadraHud::BuildingPanelText), U.FontSize, false, FSlateColor(U.Text), Width - FQuadraUi::S5 * 2.f)
			])
	];
}

FText SQuadraHud::BuildingPanelTitle() const
{
	// Ciclo 17: o trecho escolhido usa o mesmo painel.
	const FRoadEdgeId Road = Controller.IsValid() ? Controller->GetSelectedRoad() : FRoadEdgeId();
	if (City.IsValid() && City->IsReady() && City->GetSim().GetRoads().IsAlive(Road))
	{
		const FCityData& Data = City->GetSim().GetData();
		const FRoadEdge& E = City->GetSim().GetRoads().GetEdge(Road);
		const FRoadType& Type = Data.Roads.Types[E.Type];
		return QuadraText::Name(TEXT("estradas"), Type.Id, Type.Name);
	}
	const int32 Index = Controller.IsValid() ? Controller->GetSelectedBuilding() : INDEX_NONE;
	if (!City.IsValid() || !City->IsReady() || !City->GetSim().GetBuildings().IsAlive(Index))
	{
		return FText::GetEmpty();
	}
	const FCityData& Data = City->GetSim().GetData();
	const FBuildingType& Type = Data.Buildings.Types[City->GetSim().GetBuildings().Get(Index).Type];
	return FText::Format(LOCTEXT("PredioTitulo", "{0}, nível {1}"), QuadraText::Name(TEXT("predios"), Type.Id, Type.Name), Type.Level);
}

FText SQuadraHud::BuildingPanelText() const
{
	const FRoadEdgeId Road = Controller.IsValid() ? Controller->GetSelectedRoad() : FRoadEdgeId();
	if (City.IsValid() && City->IsReady() && City->GetSim().GetRoads().IsAlive(Road))
	{
		const FCitySimulation& Sim = City->GetSim();
		const FCityData& Data = Sim.GetData();
		const FRoadEdge& E = Sim.GetRoads().GetEdge(Road);
		const FRoadType& Type = Data.Roads.Types[E.Type];
		TArray<FText> Lines;
		Lines.Add(FText::Format(LOCTEXT("TrechoMedidas", "{0} m · {1} faixa(s) por sentido · {2} km/h"),
			FText::AsNumber(FMath::RoundToInt64(E.Length)), Type.LanesPerDirection, FText::AsNumber(FMath::RoundToInt64(Type.SpeedKmh))));
		Lines.Add(E.Oneway == ERoadOneway::Both ? LOCTEXT("TrechoMaoDupla", "Mão dupla") : LOCTEXT("TrechoMaoUnica", "Mão única"));
		// Ocupação da última leitura do trânsito, por sentido (de A para B é o sentido do desenho).
		const FTrafficSystem& Traffic = Sim.GetTraffic();
		if (E.Oneway == ERoadOneway::Both)
		{
			Lines.Add(FText::Format(LOCTEXT("TrechoOcupacaoDois", "Ocupação agora: {0} num sentido, {1} no outro"),
				QuadraFormat::Percent(Traffic.GetOccupancy(Road.Index, 0)), QuadraFormat::Percent(Traffic.GetOccupancy(Road.Index, 1))));
		}
		else
		{
			Lines.Add(FText::Format(LOCTEXT("TrechoOcupacaoUm", "Ocupação agora: {0}"),
				QuadraFormat::Percent(Traffic.GetOccupancy(Road.Index, E.Oneway == ERoadOneway::AtoB ? 0 : 1))));
		}
		Lines.Add(FText::Format(LOCTEXT("TrechoManutencao", "Manutenção: {0} por mês"),
			QuadraFormat::Money(FMath::RoundToInt64(E.Length * Type.UpkeepPerMMonth), Data.General.Currency)));
		if (Traffic.GetEdgeToll(Road.Index) > 0.0)
		{
			Lines.Add(FText::Format(LOCTEXT("TrechoPedagio", "Pedágio: {0} por passagem"), QuadraFormat::Money(FMath::RoundToInt64(Traffic.GetEdgeToll(Road.Index)), Data.General.Currency)));
		}
		if (!Type.bPlayerBuildable)
		{
			Lines.Add(LOCTEXT("TrechoDeFora", "Rodovia de fora: a cidade não constrói nem demole."));
		}
		else
		{
			Lines.Add(LOCTEXT("TrechoConverter", "Para trocar o tipo sem demolir: Estradas, modo Converter."));
		}
		return FText::Join(FText::AsCultureInvariant(TEXT("\n")), Lines);
	}
	const int32 Index = Controller.IsValid() ? Controller->GetSelectedBuilding() : INDEX_NONE;
	if (!City.IsValid() || !City->IsReady() || !City->GetSim().GetBuildings().IsAlive(Index))
	{
		return FText::GetEmpty();
	}
	const FCitySimulation& Sim = City->GetSim();
	const FCityData& Data = Sim.GetData();
	const FBuilding& B = Sim.GetBuildings().Get(Index);
	const FBuildingType& Type = Data.Buildings.Types[B.Type];
	const bool bHousing = Data.Zones.Types.IsValidIndex(B.Zone) && Data.Zones.Types[B.Zone].Role == EZoneRole::Housing;
	TArray<FText> Lines;
	const FText ZoneName = Data.Zones.Types.IsValidIndex(B.Zone) ? QuadraText::Name(TEXT("zonas"), Data.Zones.Types[B.Zone].Id, Data.Zones.Types[B.Zone].Name) : FText::GetEmpty();
	Lines.Add(bHousing ? FText::Format(LOCTEXT("PredioZonaClasse", "{0}, classe {1}"), ZoneName, CitizenClassName(FMath::Clamp(B.Class, 0, CitizenClassCount - 1))) : ZoneName);
	if (bHousing)
	{
		const int32 Capacity = FMath::RoundToInt32(Type.Households * Data.Economy.PeoplePerHousehold);
		Lines.Add(FText::Format(LOCTEXT("PredioMoradores", "Moradores: {0} de {1} ({2} domicílio(s))"), B.Occupants, Capacity, Type.Households));
	}
	else
	{
		Lines.Add(FText::Format(LOCTEXT("PredioVagas", "Vagas: {0}"), Type.Jobs));
	}
	Lines.Add(FText::Format(LOCTEXT("PredioValor", "Valor do terreno: {0}"), FText::AsNumber(FMath::RoundToInt64(B.LandValue))));
	auto Yes = [](bool b) { return b ? LOCTEXT("Tem", "tem") : LOCTEXT("Falta", "falta"); };
	Lines.Add(FText::Format(LOCTEXT("PredioRedes", "Energia: {0} · água: {1} · esgoto: {2}"), Yes(B.bPower), Yes(B.bWater), Yes(B.bSewage)));
	if (Sim.TrashDirtOf(B) > 0.0)
	{
		// O contador para no dobro do prazo de sujar: dali em diante só "mais de".
		Lines.Add(B.TrashDays >= Data.Services.TrashDaysToDirty * 2
			? FText::Format(LOCTEXT("PredioLixoMuito", "Sem coleta de lixo há mais de {0} dias: perde valor e felicidade."), B.TrashDays)
			: FText::Format(LOCTEXT("PredioLixo", "Sem coleta de lixo há {0} dia(s): perde valor e felicidade."), B.TrashDays));
	}
	if (B.bAbandoned)
	{
		Lines.Add(LOCTEXT("PredioAbandonado", "Abandonado: ninguém mora nem trabalha aqui."));
		return FText::Join(FText::AsCultureInvariant(TEXT("\n")), Lines);
	}

	// O que falta para subir, pela mesma conta da simulação.
	const FCitySimulation::FLevelReport R = Sim.DescribeLevel(Index);
	Lines.Add(FText::GetEmpty());
	if (R.bTop)
	{
		Lines.Add(LOCTEXT("PredioNoTopo", "Já está no nível mais alto desta zona."));
	}
	else if (R.Ready())
	{
		Lines.Add(FText::Format(LOCTEXT("PredioPronto", "Pronto para o nível {0}: sobe em {1} dia(s), se a rede tiver folga."), R.Level + 1, FMath::Max(0, R.DaysNeeded - R.DaysReady)));
	}
	else
	{
		Lines.Add(FText::Format(LOCTEXT("PredioFalta", "Para o nível {0} falta:"), R.Level + 1));
		if (!R.bMilestone)
		{
			Lines.Add(FText::Format(LOCTEXT("FaltaMarco", "· a cidade crescer: o marco de agora deixa até o nível {0}"), R.MilestoneLevel));
		}
		if (R.Value < R.ValueNeeded)
		{
			Lines.Add(FText::Format(LOCTEXT("FaltaValor", "· valor do terreno {0} (tem {1})"), FText::AsNumber(FMath::RoundToInt64(R.ValueNeeded)), FText::AsNumber(FMath::RoundToInt64(R.Value))));
		}
		if (R.Services < R.ServicesNeeded)
		{
			Lines.Add(FText::Format(LOCTEXT("FaltaServicos", "· {0} serviço(s) atendendo (tem {1})"), R.ServicesNeeded, R.Services));
		}
		if (!R.bPower || !R.bWater)
		{
			Lines.Add(LOCTEXT("FaltaRede", "· energia e água"));
		}
		if (!R.bDemand)
		{
			Lines.Add(LOCTEXT("FaltaProcura", "· procura de moradia da classe dele"));
		}
		if (!R.bPost)
		{
			Lines.Add(LOCTEXT("FaltaCorreio", "· correio no alcance"));
		}
	}
	return FText::Join(FText::AsCultureInvariant(TEXT("\n")), Lines);
}

const FQuadraRamp* SQuadraHud::MapRamp() const
{
	if (!City.IsValid())
	{
		return nullptr;
	}
	const FQuadraVisualConfig& Visual = City->GetPresentation().Visual;
	switch (City.IsValid() ? City->GetMapMode() : EQuadraMap::None)
	{
	case EQuadraMap::LandValue:
	case EQuadraMap::Happiness:
	case EQuadraMap::Approval:
	case EQuadraMap::BuildingLevel: return &Visual.ValueRamp;
	case EQuadraMap::Pollution:
	case EQuadraMap::Disease: return &Visual.PollutionRamp;
	case EQuadraMap::Noise:
	case EQuadraMap::Crime: return &Visual.NoiseRamp;
	case EQuadraMap::Power:
	case EQuadraMap::Water:
	case EQuadraMap::Sewage: return &Visual.UtilityRamp;
	case EQuadraMap::Education: return &Visual.ValueRamp;
	case EQuadraMap::OpenJobs: return &Visual.PollutionRamp;
	case EQuadraMap::Traffic: return &Visual.TrafficRamp;
	default: return nullptr;
	}
}

TSharedRef<SWidget> SQuadraHud::MakeMapLegend()
{
	constexpr float Swatch = 16.f;
	const FQuadraUi& U = *Ui;
	auto Ramp = [this]() { return MapRamp(); };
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
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S1)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[U.Caption(LOCTEXT("LegendaMapa", "Legenda do mapa"))]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S3, 0.f, 0.f, 0.f)
			[
				U.Stepper([]() { return FText::GetEmpty(); }, [this](int32 Delta) { StepMap(Delta); }, true, 0.f)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S1, 0.f, 0.f, 0.f)
			[
				U.Button(LOCTEXT("Fechar", "Fechar"), [this]() { if (City.IsValid()) { City->SetMapMode(EQuadraMap::None); } }, nullptr, EQuadraButton::Quiet)
			]
		]
		+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(TAttribute<FText>::CreateSP(this, &SQuadraHud::MapLegendText), U.FontSize, false, FSlateColor(U.Text), 420.f)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S2, 0.f, 0.f)[Swatches]);
}

void SQuadraHud::StepMap(int32 Delta)
{
	if (!City.IsValid())
	{
		return;
	}
	// Anda pelos mapas pulando o "nenhum": quem quer sair usa o Fechar.
	int32 Map = static_cast<int32>(City->GetMapMode());
	do
	{
		Map = (Map + Delta + QuadraMapCount) % QuadraMapCount;
	}
	while (Map == static_cast<int32>(EQuadraMap::None));
	City->SetMapMode(static_cast<EQuadraMap>(Map));
}

TSharedRef<SWidget> SQuadraHud::MakeMapPicker()
{
	const FQuadraUi& U = *Ui;
	TSharedRef<SWrapBox> Grid = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(FQuadraUi::S2, FQuadraUi::S1));
	for (int32 i = 0; i < QuadraMapCount; ++i)
	{
		const EQuadraMap Map = static_cast<EQuadraMap>(i);
		Grid->AddSlot()
		[
			U.Button(QuadraMapName(Map),
				[this, Map]() { if (City.IsValid()) { City->SetMapMode(Map); } },
				[this, Map]() { return City.IsValid() && City->GetMapMode() == Map; })
		];
	}
	// The status plate stays beside it on a small screen, and what does not fit scrolls.
	constexpr float TinyPickerWidth = 480.f, PickerFrame = 170.f;
	const TSharedRef<SWidget> Picker = SNew(SBox).WidthOverride_Lambda([this, TinyPickerWidth]() { return FOptionalSize(bTiny ? TinyPickerWidth : RightWidth); })
	[
		U.Panel(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S2)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[U.Caption(LOCTEXT("MapasNoChao", "Mapa no chão"))]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					U.Button(LOCTEXT("Fechar", "Fechar"), [this]() { bMapPicker = false; }, nullptr, EQuadraButton::Quiet)
				]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).MaxDesiredHeight_Lambda([this, PickerFrame]() { return FOptionalSize(FMath::Max(160.f, ViewHeight - BodyTop - ScreenMargin - PickerFrame)); })
				[
					SNew(SScrollBox).Style(&U.ScrollBoxStyle()).ScrollBarStyle(&U.ScrollStyle()).ScrollBarThickness(FVector2D(10.f, 10.f))
					+ SScrollBox::Slot().Padding(0.f, 2.f, 0.f, FQuadraUi::S2)[Grid]
				]
			], FMargin(FQuadraUi::S4, FQuadraUi::S3))
	];
	Picker->AddMetadata(MakeShared<FQuadraLayer>(FQuadraNavigator::PanelPriority));
	return Picker;
}

// ---------------------------------------------------------------- textos

FText SQuadraHud::BankruptText() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	return FText::Format(LOCTEXT("Faliu", "A cidade faliu: {0} meses seguidos no vermelho. O tempo parou; carregue um save pelo menu (Esc)."),
		City->GetSim().GetEconomy().GetMonthsInRed());
}

FText SQuadraHud::MoneyText() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	const FCitySimulation& Sim = City->GetSim();
	if (Sim.GetOptions().Sandbox.InfiniteMoney())
	{
		return LOCTEXT("DinheiroSemFim", "sem limite");
	}
	return QuadraFormat::Money(Sim.GetMoney(), Sim.GetData().General.Currency);
}

TSharedRef<SWidget> SQuadraHud::MakeSandboxPanel()
{
	const FQuadraUi& U = *Ui;
	const FCityData& Data = City->GetSim().GetData();
	// Um botão por tempo do clima.json, com o nome traduzido aqui (os ids são fixos do jogo).
	TSharedRef<SWrapBox> Weathers = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(FQuadraUi::S1, FQuadraUi::S1));
	for (int32 State = 0; State < Data.Weather.States.Num(); ++State)
	{
		Weathers->AddSlot()
		[
			U.Button(WeatherName(Data.Weather.States[State].Id), [this, State]() { if (City.IsValid()) { City->GetSim().SandboxWeather(State); } }, nullptr, EQuadraButton::Normal, true)
		];
	}
	auto Shift = [this](double Hours)
	{
		if (City.IsValid())
		{
			City->GetSim().SandboxHourOffset(City->GetSim().GetOptions().Sandbox.HourOffset + Hours);
		}
	};
	return U.Panel(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S2)[U.Title(LOCTEXT("SandboxTitulo", "Clima e hora"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S1)[U.Caption(LOCTEXT("SandboxTempo", "Tempo agora"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S3)[Weathers]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S1)
		[
			SNew(STextBlock)
			.Font(U.Font(false, U.FontSize))
			.ColorAndOpacity(FSlateColor(U.Dim))
			.Text_Lambda([this]()
			{
				const double Hour = City.IsValid() && City->IsReady() ? City->GetSim().GetClock().GetHourOfDay() : 0.0;
				const int32 Minutes = FMath::FloorToInt32(Hour * 60.0);
				return FText::Format(LOCTEXT("SandboxHora", "Hora: {0}:{1}"), FText::AsNumber(Minutes / 60), FText::AsCultureInvariant(FString::Printf(TEXT("%02d"), Minutes % 60)));
			})
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[U.Button(LOCTEXT("MenosUmaHora", "-1 h"), [Shift]() { Shift(-1.0); }, nullptr, EQuadraButton::Normal, true)]
			+ SHorizontalBox::Slot().AutoWidth().Padding(FQuadraUi::S1, 0.f, 0.f, 0.f)[U.Button(LOCTEXT("MaisUmaHora", "+1 h"), [Shift]() { Shift(1.0); }, nullptr, EQuadraButton::Normal, true)]
			+ SHorizontalBox::Slot().AutoWidth().Padding(FQuadraUi::S1, 0.f, 0.f, 0.f)[U.Button(LOCTEXT("MaisSeisHoras", "+6 h"), [Shift]() { Shift(6.0); }, nullptr, EQuadraButton::Normal, true)]
		],
		FMargin(FQuadraUi::S4, FQuadraUi::S3));
}

FText SQuadraHud::PopulationText() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	const FCityStats& S = City->GetSim().GetEconomy().GetStats();
	return FText::Format(LOCTEXT("EmpregosDe", "{0} de {1} empregos ocupados."),
		QuadraFormat::Integer(S.Employed), QuadraFormat::Integer(S.Jobs));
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
	const int32 Next = Progress.GetNext(Data);
	return Next == INDEX_NONE ? LOCTEXT("TodosMarcosCurto", "todos os marcos alcançados")
		: FText::Format(LOCTEXT("ProximoMarcoCurto", "{0} com {1}"), FProgression::MilestoneName(Data, Next), QuadraFormat::Integer(Data.Progression.Milestones[Next].Population));
}

FText SQuadraHud::ClassesText() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	const FCityStats& S = City->GetSim().GetEconomy().GetStats();
	if (S.Residents <= 0)
	{
		return FText::GetEmpty();
	}
	return FText::Format(LOCTEXT("ClassesFrase", "Classe baixa {0}, média {1} e alta {2}. Com carro, {3}."),
		QuadraFormat::Integer(S.ResidentsByClass[0]), QuadraFormat::Integer(S.ResidentsByClass[1]), QuadraFormat::Integer(S.ResidentsByClass[2]),
		QuadraFormat::Percent(static_cast<double>(S.CarOwners) / S.Residents));
}

TSharedPtr<SWidget> SQuadraHud::GetBuildBar() const
{
	return BuildBarBox;
}

FText SQuadraHud::MigrationText() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	const FMigrationDay& M = City->GetSim().GetEconomy().GetMigration();
	if (M.Capacity < 1.0)
	{
		return LOCTEXT("SemConexaoGente", "Ninguém chega: ligue as casas na rodovia de fora ou construa uma conexão externa.");
	}
	// Ninguém quer vir (ciclo 4): diz o porquê, com os números. A vila do Difícil ficava parada sem saber a razão.
	const FCitySimulation& Sim = City->GetSim();
	const FEconomyConfig& E = Sim.GetData().Economy;
	if (M.Attraction <= 0.0 && Sim.GetPopulation() > 0)
	{
		const double Happy = Sim.GetPolitics().GetHappiness();
		if (Happy < E.MigrationHappyMin)
		{
			return FText::Format(LOCTEXT("MigracaoInfeliz", "Ninguém quer vir morar: a felicidade está em {0} e abaixo de {1} ninguém se muda. Praça, escola, posto e menos poluição ajudam."),
				FText::AsPercent(Happy), FText::AsPercent(E.MigrationHappyMin));
		}
		return FText::Format(LOCTEXT("MigracaoDesemprego", "Ninguém quer vir morar: o desemprego está em {0} e com {1} ou mais ninguém se muda. Faltam vagas: comércio, indústria ou escritório."),
			FText::AsPercent(Sim.GetEconomy().GetStats().UnemploymentRate()), FText::AsPercent(E.MigrationUnemploymentStop));
	}
	if (M.Capacity >= 1e9)
	{
		return FText::Format(LOCTEXT("MigracaoLivre", "Hoje chegaram {0} e saíram {1}."), M.Arrived, M.Left);
	}
	return FText::Format(LOCTEXT("Migracao", "Hoje chegaram {0} e saíram {1}; as conexões levam até {2} por dia."), M.Arrived, M.Left,
		FText::AsNumber(FMath::RoundToInt64(M.Capacity)));
}

void SQuadraHud::RefreshAlerts(double Now)
{
	if (Now < NextAlerts || !City.IsValid() || !City->IsReady())
	{
		return;
	}
	NextAlerts = Now + 0.5;
	Alerts.Reset();
	// Nome curto na peça, o ícone de quem resolve e a frase inteira para depois do clique.
	auto Add = [this](const TCHAR* Icon, const FText& Name, const FText& Help, const TCHAR* Category, bool bPolicies = false)
	{
		Alerts.Add({ Icon, Name, Help, Category, bPolicies });
	};
	const FCitySimulation& Sim = City->GetSim();
	const FPolitics& P = Sim.GetPolitics();
	const int32 Days = P.DaysToNextStage(Sim.GetData());
	if (P.GetStage() >= 2)
	{
		const FText Text = Days == 1 ? LOCTEXT("AvisoGreveAmanha", "Greve geral: comércio e indústria rendem menos. No ritmo de hoje, revolta amanhã.")
			: Days > 0 ? FText::Format(LOCTEXT("AvisoGreve", "Greve geral: comércio e indústria rendem menos. No ritmo de hoje, revolta em uns {0} dias."), Days)
			: LOCTEXT("AvisoGreveParada", "Greve geral: comércio e indústria rendem menos. A agitação parou de subir.");
		Add(TEXT("governo"), LOCTEXT("AlertaGreve", "Greve geral"), Text, TEXT("governo"), true);
	}
	else if (P.GetStage() == 1)
	{
		const FText Text = Days == 1 ? LOCTEXT("AvisoProtestoAmanha", "Protestos: o comércio rende menos. No ritmo de hoje, greve amanhã.")
			: Days > 0 ? FText::Format(LOCTEXT("AvisoProtesto", "Protestos: o comércio rende menos. No ritmo de hoje, greve em uns {0} dias."), Days)
			: LOCTEXT("AvisoProtestoParado", "Protestos: o comércio rende menos. A agitação parou de subir.");
		Add(TEXT("governo"), LOCTEXT("AlertaProtesto", "Protestos na rua"), Text, TEXT("governo"), true);
	}
	// Exército (ciclo 3): avisa antes da população em que ele cobra soldo, e diz o que fazer.
	const FPoliticsConfig& PoliticsConfig = Sim.GetData().Politics;
	if (PoliticsConfig.Governments.IsValidIndex(P.GetGovernment()) && !Sim.GetOptions().Sandbox.NoGameOver())
	{
		const FGovernmentType& Government = PoliticsConfig.Governments[P.GetGovernment()];
		const bool bArmyOpen = Sim.IsUnlocked(EUnlockKind::Feature, static_cast<int32>(EUnlockFeature::Army));
		const FText MinPopulation = FText::AsNumber(Government.CoupMinPopulation);
		switch (FPolitics::ArmyAlert(Sim.GetPopulation(), P.GetArmyStrength(), P.GetCoupRisk(), bArmyOpen, Government, PoliticsConfig))
		{
		case EArmyAlert::SoonBarracks:
			Add(TEXT("quartel"), LOCTEXT("AlertaQuartel", "Falta um quartel"), FText::Format(LOCTEXT("AvisoQuartelEmBreve", "Com {0} habitantes o exército passa a cobrar soldo. Construa um quartel (menu Governo) antes disso, ou há risco de golpe."), MinPopulation), TEXT("governo"), false);
			break;
		case EArmyAlert::SoonPay:
			Add(TEXT("quartel"), LOCTEXT("AlertaSoldo", "Exército sem soldo"), FText::Format(LOCTEXT("AvisoSoldoEmBreve", "Com {0} habitantes o exército passa a cobrar soldo. Pague no orçamento (aba Políticas) antes disso, ou há risco de golpe."), MinPopulation), TEXT("governo"), true);
			break;
		case EArmyAlert::CoupBarracks:
			Add(TEXT("quartel"), LOCTEXT("AlertaGolpe", "Risco de golpe"), LOCTEXT("AvisoGolpeQuartel", "O exército está sem pagamento: risco de golpe. Construa um quartel (menu Governo) para poder pagar o soldo."), TEXT("governo"), false);
			break;
		case EArmyAlert::CoupPay:
			Add(TEXT("quartel"), LOCTEXT("AlertaGolpe", "Risco de golpe"), LOCTEXT("AvisoGolpeSoldo", "O exército está insatisfeito com o pagamento: risco de golpe. Aumente o soldo no orçamento (aba Políticas)."), TEXT("governo"), true);
			break;
		default:
			break;
		}
	}
	// Energia e água (11.2): sem folga nada novo cresce nem sobe de nível; faltando, o prédio é abandonado.
	const FCityServices& Services = Sim.GetServices();
	for (const EServiceKind Kind : { EServiceKind::Power, EServiceKind::Water })
	{
		const FServiceTotals& T = Services.GetTotals(Kind);
		const FText Asked = FText::AsNumber(FMath::RoundToInt64(T.Demand));
		const FText Given = FText::AsNumber(FMath::RoundToInt64(T.Capacity));
		const bool bPower = Kind == EServiceKind::Power;
		if (T.Demand > 0.0 && T.Unserved > 0)
		{
			Add(bPower ? TEXT("usina") : TEXT("estacao_agua"), bPower ? LOCTEXT("AlertaFaltaEnergia", "Falta energia") : LOCTEXT("AlertaFaltaAgua", "Falta água"), FText::Format(bPower
				? LOCTEXT("AvisoFaltaEnergia", "Falta energia: a cidade pede {0} e as usinas dão {1}. Prédio sem energia por 10 dias é abandonado.")
				: LOCTEXT("AvisoFaltaAgua", "Falta água: a cidade pede {0} e as estações dão {1}. Prédio sem água por 10 dias é abandonado."), Asked, Given), TEXT("utilidades"));
		}
		else if (T.Capacity > 0.0 && T.Demand > T.Capacity * 0.9)
		{
			Add(bPower ? TEXT("usina") : TEXT("estacao_agua"), bPower ? LOCTEXT("AlertaEnergiaLimite", "Energia no limite") : LOCTEXT("AlertaAguaLimite", "Água no limite"), FText::Format(bPower
				? LOCTEXT("AvisoEnergiaNoLimite", "Energia no limite ({0} de {1}): sem folga, nada novo cresce e ninguém sobe de nível.")
				: LOCTEXT("AvisoAguaNoLimite", "Água no limite ({0} de {1}): sem folga, nada novo cresce e ninguém sobe de nível."), Asked, Given), TEXT("utilidades"));
		}
	}
	const FServiceTotals& Sewage = Services.GetTotals(EServiceKind::Sewage);
	if (Sim.GetData().Services.SewagePollutionPerConsumption > 0.0 && Sewage.Unserved > 0 && Sim.GetEconomy().GetStats().Residents > 0)
	{
		Add(TEXT("tratamento_esgoto"), Sewage.Providers == 0 ? LOCTEXT("AlertaSemEsgoto", "Esgoto sem tratamento") : LOCTEXT("AlertaEsgotoLimite", "Esgoto no limite"), Sewage.Providers == 0
			? LOCTEXT("AvisoSemEsgoto", "Sem tratamento de esgoto: a cidade polui e fica menos feliz.")
			: FText::Format(LOCTEXT("AvisoFaltaEsgoto", "Esgoto no limite ({0} de {1}): o que passa polui e deixa a cidade menos feliz."),
				FText::AsNumber(FMath::RoundToInt64(Sewage.Demand)), FText::AsNumber(FMath::RoundToInt64(Sewage.Capacity))), TEXT("utilidades"));
	}
	// Incêndio (ciclo 7): quantos prédios queimam, e quantos sem bombeiro (esses vão ao chão).
	{
		int32 Burning = 0;
		int32 Unprotected = 0;
		Sim.GetBuildings().ForEach([&](int32, const FBuilding& B)
		{
			if (B.FireDays > 0)
			{
				++Burning;
				Unprotected += B.HasCoverage(static_cast<int32>(EServiceKind::Fire)) ? 0 : 1;
			}
		});
		if (Burning > 0)
		{
			Add(TEXT("bombeiros"), Unprotected > 0 ? LOCTEXT("AlertaFogoSemBombeiro", "Fogo sem bombeiro") : LOCTEXT("AlertaIncendio", "Incêndio"), Unprotected > 0
				? FText::Format(LOCTEXT("AvisoIncendioSemBombeiro", "Incêndio: {0} prédio(s) pegando fogo, {1} sem bombeiro perto. Sem bombeiro, o prédio queima até o chão em poucos dias."),
					Burning, Unprotected)
				: FText::Format(LOCTEXT("AvisoIncendio", "Incêndio: {0} prédio(s) pegando fogo; os bombeiros estão a caminho."), Burning), TEXT("servicos"));
		}
	}
	// Lixo coletado sem aterro com espaço nem reciclagem: vai para fora, e a conta chega no fim do mês.
	const FGarbageDay& Garbage = Services.GetGarbage();
	if (Garbage.Exported > 0.0)
	{
		Add(TEXT("aterro"), LOCTEXT("AlertaLixo", "Lixo sem aterro"), FText::Format(LOCTEXT("AvisoLixoParaFora", "Lixo sem aterro: {0} por dia vai para fora e custa {1} por mês. Construa um aterro ou uma reciclagem."),
			FText::AsNumber(FMath::RoundToInt64(Garbage.Exported)),
			QuadraFormat::Money(FMath::RoundToInt64(Garbage.Exported * Sim.GetData().Services.GarbageExportCostPerUnit * 30.0), Sim.GetData().General.Currency)), TEXT("servicos"));
	}
	else if (Garbage.LandfillCapacity > 0.0 && Garbage.Landfilled > 0.0 &&(Garbage.LandfillCapacity - Garbage.LandfillStored) / Garbage.Landfilled < 30.0)
	{
		Add(TEXT("aterro"), LOCTEXT("AlertaAterro", "Aterro quase cheio"), FText::Format(LOCTEXT("AvisoAterroEnchendo", "Aterro quase cheio: enche em {0} dias. Depois o lixo vai para fora, e isso custa caro."),
			FText::AsNumber(FMath::Max<int64>(1, FMath::RoundToInt64((Garbage.LandfillCapacity - Garbage.LandfillStored) / Garbage.Landfilled)))), TEXT("servicos"));
	}
	// Demanda sem lugar para crescer: a zona pede e não tem lote livre pintado (zona que ainda nem começou não avisa).
	const FCityData& Data = Sim.GetData();
	for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
	{
		if (Sim.GetEconomy().GetDemand(Zone) > 0.3 && Sim.GetFreeLots(Zone) == 0 && Sim.GetBuildings().CountInZone(Zone) > 0 && Sim.IsUnlocked(EUnlockKind::Zone, Zone))
		{
			const FText Name = QuadraText::Name(TEXT("zonas"), Data.Zones.Types[Zone].Id, Data.Zones.Types[Zone].Name);
			Add(*Data.Zones.Types[Zone].Id, FText::Format(LOCTEXT("AlertaZona", "Falta área: {0}"), Name.ToLower()),
				FText::Format(LOCTEXT("AvisoSemLote", "{0} tem demanda e nenhum lote livre: pinte mais área dessa zona."), Name), TEXT("zoneamento"));
		}
	}
	// Ninguém chega ou ninguém quer vir: sem isto a cidade parada não se explica.
	const FMigrationDay& Migration = Sim.GetEconomy().GetMigration();
	if (Migration.Capacity < 1.0 || (Migration.Attraction <= 0.0 && Sim.GetPopulation() > 0))
	{
		const bool bClosed = Migration.Capacity < 1.0;
		Add(bClosed ? TEXT("rodovia_urbana") : TEXT("residencial"), bClosed ? LOCTEXT("AlertaSemRodovia", "Sem ligação com a rodovia") : LOCTEXT("AlertaNinguemVem", "Ninguém quer vir morar"),
			MigrationText(), bClosed ? TEXT("estradas") : TEXT("servicos"));
	}
	Alerts.SetNum(FMath::Min(Alerts.Num(), MaxAlerts));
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
		ToastMessage = FText::Format(LOCTEXT("NovoMarco", "{0}! Liberou {1}."), FProgression::MilestoneName(Sim.GetData(), Reached),
			FProgression::DescribeUnlocks(Sim.GetData(), Reached));
		ToastUntil = FPlatformTime::Seconds() + ToastSeconds;
		ToastTitle = LOCTEXT("MarcoAlcancado", "Marco alcançado");
		SeenMilestone = Reached;
	}
	// O que libera por população (a avenida com 1000 habitantes, 11.2) avisa quando abre; o que já estava aberto ao
	// carregar a cidade não avisa.
	const FCityData& Data = Sim.GetData();
	for (const FUnlockItem& Item : Data.Unlocks.Items)
	{
		if ((Item.Kind != EUnlockKind::Road && Item.Kind != EUnlockKind::Public)
			|| !Item.Requirements.ContainsByPredicate([](const FUnlockRequirement& R) { return R.Type == FUnlockRequirement::EType::Population; })
			|| SeenPopulationUnlocks.Contains(Item.Key) || !Sim.IsUnlocked(Item.Kind, Item.Index))
		{
			continue;
		}
		SeenPopulationUnlocks.Add(Item.Key);
		// No sandbox com tudo liberado não houve conquista nenhuma: sem aviso.
		if (bSeenPopulationReady && !Sim.GetOptions().Sandbox.AllUnlocked())
		{
			const FText Name = Item.Kind == EUnlockKind::Road
				? QuadraText::Name(TEXT("estradas"), Data.Roads.Types[Item.Index].Id, Data.Roads.Types[Item.Index].Name)
				: QuadraText::Name(TEXT("servicos"), Data.Services.Types[Item.Index].Id, Data.Services.Types[Item.Index].Name);
			int64 Population = 0;
			for (const FUnlockRequirement& R : Item.Requirements)
			{
				Population = R.Type == FUnlockRequirement::EType::Population ? FMath::Max(Population, R.Value) : Population;
			}
			ToastTitle = LOCTEXT("Liberado", "Liberado");
			ToastMessage = FText::Format(LOCTEXT("LiberadoPorPopulacao", "{0} com {1} habitantes."), Name, QuadraText::Number(Population));
			ToastUntil = FPlatformTime::Seconds() + 6.0;
		}
	}
	bSeenPopulationReady = true;
	return FPlatformTime::Seconds() < ToastUntil;
}

void SQuadraHud::ShowNotice(const FText& Title, const FText& Message, double Seconds)
{
	ToastTitle = Title;
	ToastMessage = Message;
	ToastUntil = FPlatformTime::Seconds() + Seconds;
}

FText SQuadraHud::MilestoneToastText() const
{
	return ToastMessage;
}

FText SQuadraHud::MapLegendText() const
{
	if (!City.IsValid())
	{
		return FText::GetEmpty();
	}
	const EQuadraMap Map = City->GetMapMode();
	FText Help;
	switch (Map)
	{
	case EQuadraMap::LandValue: Help = LOCTEXT("AjudaValor", "Vermelho barato, verde caro. Sobe com serviço, cai com poluição."); break;
	case EQuadraMap::Pollution: Help = LOCTEXT("AjudaPoluicao", "A indústria polui; a poluição espalha e some aos poucos."); break;
	case EQuadraMap::Noise: Help = LOCTEXT("AjudaRuido", "Trânsito, indústria e comércio fazem barulho; a classe alta foge dele."); break;
	case EQuadraMap::Disease: Help = LOCTEXT("AjudaDoenca", "Poluição e barulho deixam gente doente; doente fica menos feliz e morre mais cedo. Posto de saúde e hospital tratam."); break;
	case EQuadraMap::Crime: Help = LOCTEXT("AjudaCrime", "Sai de onde mora e trabalha muita gente sem polícia; tira felicidade e valor do terreno. Delegacia e cadeia cortam."); break;
	case EQuadraMap::CitizenClass: Help = LOCTEXT("AjudaClasse", "Amarelo: classe baixa. Azul: média. Roxo: alta. Cor forte: quase só ela mora ali."); break;
	case EQuadraMap::BuildingLevel: Help = LOCTEXT("AjudaNivel", "Vermelho: nível 1. Verde: nível 5. Sobe com valor, serviço, demanda da classe e o marco da cidade."); break;
	case EQuadraMap::Police:
	case EQuadraMap::Fire:
	case EQuadraMap::Health:
	case EQuadraMap::Garbage:
	case EQuadraMap::Leisure:
	case EQuadraMap::Post:
	case EQuadraMap::Library: Help = LOCTEXT("AjudaCobertura", "Azul: aonde o serviço chega."); break;
	case EQuadraMap::Education: Help = LOCTEXT("AjudaEducacao", "Educação média dos adultos de cada pedaço: vermelho sem estudo, verde com pós."); break;
	case EQuadraMap::SchoolPrimary:
	case EQuadraMap::SchoolSecondary:
	case EQuadraMap::SchoolHigher:
	case EQuadraMap::SchoolPost: Help = LOCTEXT("AjudaEscola", "Azul: há escola desta etapa ao alcance pelo caminho das ruas (pública ou privada)."); break;
	case EQuadraMap::OpenJobs: Help = LOCTEXT("AjudaVagas", "Vagas abertas: forte onde o emprego não acha gente com a educação que pede."); break;
	case EQuadraMap::Transit: Help = LOCTEXT("AjudaOnibus", "Azul: dá para ir a pé até um ponto com linha. Sem carro e longe disso, a pessoa não chega ao trabalho."); break;
	case EQuadraMap::Sewage: Help = LOCTEXT("AjudaEsgoto", "Verde: prédios com esgoto. Vermelho: sem, poluindo e menos felizes."); break;
	case EQuadraMap::Power:
	case EQuadraMap::Water: Help = LOCTEXT("AjudaRede", "Verde: prédios atendidos. Vermelho: sem."); break;
	case EQuadraMap::Happiness: Help = LOCTEXT("AjudaFelicidade", "Felicidade de quem mora: vermelho triste, verde feliz. Serviço, emprego e ar limpo sobem; imposto e poluição descem."); break;
	case EQuadraMap::Approval: Help = LOCTEXT("AjudaAprovacao", "Aprovação do governo por bairro: segue a da cidade, mais alta onde o povo é mais feliz."); break;
	case EQuadraMap::Plots: Help = LOCTEXT("AjudaTerrenos", "Verde: seus. Amarelo: dá para comprar agora. Cinza: ainda não."); break;
	case EQuadraMap::Fertility:
	case EQuadraMap::Wood:
	case EQuadraMap::Ore:
	case EQuadraMap::Oil:
	case EQuadraMap::Groundwater: Help = LOCTEXT("AjudaRecurso", "Cor forte: o solo tem muito. Sem cor: quase nada."); break;
	case EQuadraMap::Traffic: Help = LOCTEXT("AjudaTransito", "Ruas pela ocupação: verde livre, vermelho cheia."); break;
	default: break;
	}
	const FQuadraRamp* Ramp = MapRamp();
	const FQuadraVisualConfig& Visual = City->GetPresentation().Visual;
	if (City->GetUserSettings().bColorBlind && (Ramp == &Visual.ValueRamp || Ramp == &Visual.UtilityRamp || Ramp == &Visual.TrafficRamp))
	{
		Help = LOCTEXT("AjudaDaltonico", "Azul: bem. Laranja: mal.");
	}
	return FText::Format(LOCTEXT("MapaNome", "{0}\n{1}"), QuadraMapName(Map), Help);
}

FText SQuadraHud::DateText() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	return QuadraFormat::Date(City->GetSim().GetClock().GetDate());
}

FText SQuadraHud::ToolStatusText() const
{
	return Controller.IsValid() ? Controller->GetToolStatus() : FText::GetEmpty();
}

FText SQuadraHud::OverlayText() const
{
	// Painel do F3: ferramenta de desenvolvimento, fica em pt-BR (não é texto de jogador).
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
	Lines.Add(FString::Printf(TEXT("idioma: %s"), *FInternationalization::Get().GetCurrentCulture()->GetName()));
	if (Controller.IsValid())
	{
		const FQuadraCursor& Cursor = Controller->GetCursor();
		Lines.Add(Cursor.bOnGround
			? FString::Printf(TEXT("cursor %.1f, %.1f m  célula %d, %d%s"), Cursor.WorldM.X, Cursor.WorldM.Y, Cursor.Cell.X, Cursor.Cell.Y, Cursor.bInsideMap ? TEXT("") : TEXT(" (fora)"))
			: FString(TEXT("cursor fora do chão")));
	}
	return FText::AsCultureInvariant(FString::Join(Lines, TEXT("\n")));
}

FText SQuadraHud::ErrorText() const
{
	if (!City.IsValid())
	{
		return FText::GetEmpty();
	}
	// O motivo de cada erro cita arquivo e campo do JSON: fica como o leitor escreveu (ferramenta de quem edita os dados).
	const TArray<FString>& Errors = City->GetDataErrors();
	FString Detail;
	for (int32 i = 0; i < FMath::Min(Errors.Num(), 8); ++i)
	{
		Detail += TEXT("\n") + Errors[i];
	}
	if (Errors.Num() > 8)
	{
		Detail += FString::Printf(TEXT("\n... +%d"), Errors.Num() - 8);
	}
	return FText::Format(LOCTEXT("ErroDados", "Os dados do jogo têm erro; corrija em Data/ e rode quadra.RecarregarDados no console.{0}"), FText::AsCultureInvariant(Detail));
}

#undef LOCTEXT_NAMESPACE
