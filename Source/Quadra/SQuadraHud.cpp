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
#include "QuadraPhotoMode.h"
#include "District.h"
#include "EconomyCommands.h"
#include "Misc/App.h"
#include "Internationalization/Culture.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Rendering/SlateRenderer.h"

#define LOCTEXT_NAMESPACE "Quadra.Hud"

namespace
{
	constexpr float ScreenMargin = FQuadraUi::S4;
	/** A régua fica entre estes tamanhos na tela (unidades do Slate). */
	constexpr float RulerMinWidth = 90.f;
	constexpr float RulerMaxWidth = 220.f;
	constexpr float RulerHeight = 6.f;
	/** Abaixo desta largura (unidades do Slate) os painéis de cima não cabem lado a lado. */
	constexpr float NarrowWidth = 1400.f;
	/** Quanto a régua sobe na tela estreita para não encostar na barra de construção. */
	constexpr float NarrowRulerLift = 150.f;
	constexpr float CategoryWidth = 112.f;
	/** Abaixo disto por botão o rótulo não cabe nem em duas linhas: a barra fica só com ícones. */
	constexpr float IconOnlyWidth = 84.f;
	/** Quanto o botão da barra passa da largura pedida (borda e arredondamento), medido na foto em 1080 de largura. */
	constexpr float BarButtonChrome = 4.f;
	constexpr float BarDividerPadding = FQuadraUi::S3;
	constexpr float ItemWidth = 132.f;
	constexpr float BudgetWidth = 460.f;
}

void SQuadraHud::Construct(const FArguments& InArgs)
{
	City = InArgs._City;
	Controller = InArgs._Controller;
	Ui = InArgs._Ui;
	const FQuadraUi& U = *Ui;
	// Só os painéis pegam clique; o resto da tela é do mapa.
	SetVisibility(EVisibility::SelfHitTestInvisible);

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
						+ SVerticalBox::Slot().AutoHeight()[U.Caption(LOCTEXT("Caixa", "Caixa"))]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Text(Text(&SQuadraHud::MoneyText))
							.Font(U.Font(true, U.TitleSize))
							.ColorAndOpacity_Lambda([this]() { return FSlateColor(City.IsValid() && City->IsReady() && City->GetSim().GetMoney() < 0 ? Ui->Error : Ui->Text); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, 0.f)[U.TextBlock(Text(&SQuadraHud::PopulationText), U.SmallSize, false, FSlateColor(U.Text), 420.f)]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, 0.f)[U.TextBlock(Text(&SQuadraHud::ClassesText), U.SmallSize, false, FSlateColor(U.Dim), 420.f)]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, 0.f)[U.TextBlock(Text(&SQuadraHud::MilestoneText), U.SmallSize, false, FSlateColor(U.Dim), 420.f)]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, 0.f)[U.TextBlock(Text(&SQuadraHud::PoliticsText), U.SmallSize, false, FSlateColor(U.Text), 420.f)]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, 0.f)[U.TextBlock(Text(&SQuadraHud::MigrationText), U.SmallSize, false, FSlateColor(U.Dim), 420.f)]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, 0.f)
						[
							SNew(STextBlock)
							.Text(Text(&SQuadraHud::WarningText))
							.Font(U.Font(true, U.SmallSize))
							.ColorAndOpacity(FSlateColor(U.Error))
							.AutoWrapText(true)
							.WrapTextAt(420.f)
							.Visibility_Lambda([this]() { return WarningText().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S3, 0.f, 0.f).HAlign(HAlign_Left)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth()
							[
								U.Button(LOCTEXT("BotaoOrcamentoSo", "Orçamento"),
									[this]() { if (City.IsValid()) { City->SetBudgetVisible(!City->IsBudgetVisible()); } },
									[this]() { return City.IsValid() && City->IsBudgetVisible(); },
									EQuadraButton::Normal, true, 0.f, Key(EQuadraAction::ToggleBudget))
							]
							+ SHorizontalBox::Slot().AutoWidth().Padding(FQuadraUi::S2, 0.f, 0.f, 0.f)
							[
								// A tecla M troca de mapa em sequência; o botão abre a lista para escolher direto.
								U.Button(LOCTEXT("BotaoMapasSo", "Mapas"),
									[this]() { bMapPicker = !bMapPicker; },
									[this]() { return bMapPicker || (City.IsValid() && City->GetMapMode() != EQuadraMap::None); },
									EQuadraButton::Normal, true, 0.f, Key(EQuadraAction::NextMap))
							]
							// Sandbox com clima (11.3): tempo e hora na mão.
							+ SHorizontalBox::Slot().AutoWidth().Padding(FQuadraUi::S2, 0.f, 0.f, 0.f)
							[
								SNew(SBox)
								.Visibility_Lambda([this]() { return City.IsValid() && City->IsReady() && City->GetSim().GetOptions().Sandbox.WeatherControl() ? EVisibility::Visible : EVisibility::Collapsed; })
								[
									U.Button(LOCTEXT("BotaoSandbox", "Clima e hora"),
										[this]() { if (City.IsValid()) { City->SetSandboxPanelVisible(!City->IsSandboxPanelVisible()); } },
										[this]() { return City.IsValid() && City->IsSandboxPanelVisible(); }, EQuadraButton::Normal, true)
								]
							]
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(FQuadraUi::S5, 0.f, 0.f, 0.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S1)[U.Caption(LOCTEXT("Demanda", "Demanda"))]
						+ SVerticalBox::Slot().AutoHeight()[bReady ? MakeDemandBars() : SNullWidget::NullWidget]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, 0.f)
						[
							SNew(STextBlock)
							.Text(Text(&SQuadraHud::LockedZonesText))
							.Font(U.Font(false, U.SmallSize))
							.ColorAndOpacity(FSlateColor(U.Dim))
							.AutoWrapText(true)
							.WrapTextAt(200.f)
							.Visibility_Lambda([this]() { return LockedZonesText().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
						]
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
				.Visibility_Lambda([this]() { return bMapPicker ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
				[
					bReady ? MakeMapPicker() : SNullWidget::NullWidget
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, FQuadraUi::S2, 0.f, 0.f)
			[
				SNew(SBox)
				.Visibility_Lambda([this]()
				{
					return City.IsValid() && City->IsSandboxPanelVisible() && City->IsReady() && City->GetSim().GetOptions().Sandbox.WeatherControl() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
				})
				[
					bReady ? MakeSandboxPanel() : SNullWidget::NullWidget
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, FQuadraUi::S2, 0.f, 0.f)
			[
				SNew(SBox)
				.Visibility_Lambda([this]() { return City.IsValid() && City->IsBudgetVisible() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
				[
					bReady ? MakeBudgetWindow() : SNullWidget::NullWidget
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
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[U.Title(LOCTEXT("Graficos", "Gráficos"))]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							U.Button(LOCTEXT("Fechar", "Fechar"), [this]() { if (City.IsValid()) { City->SetGraphicsPanelVisible(false); } }, nullptr,
								EQuadraButton::Quiet, true, 0.f, Key(EQuadraAction::ToggleGraphics))
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S2, 0.f, FQuadraUi::S3)[U.Rule()]
					+ SVerticalBox::Slot().AutoHeight()[bReady ? U.GraphicsRows(220.f, 250.f) : SNullWidget::NullWidget],
					FMargin(FQuadraUi::S5, FQuadraUi::S4))
			]
		]

		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(ScreenMargin)
		[
			SNew(SBox)
			.Visibility(Shown(true))
			[
				SAssignNew(BuildBarBox, SBox)[bReady ? MakeBuildBar() : SNullWidget::NullWidget]
			]
		]

		// Em tela estreita a barra de construção ocupa a largura toda: a régua sobe acima dela.
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom)
			.Padding(TAttribute<FMargin>::CreateLambda([this]() { return FMargin(ScreenMargin, ScreenMargin, ScreenMargin, ScreenMargin + (bNarrow ? NarrowLift() : 0.f)); }))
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

		// Ciclo 14: painel do prédio clicado, no meio do lado direito (o mapa fica embaixo e a data em cima).
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(ScreenMargin)
		[
			SNew(SBox)
			.Visibility_Lambda([this, bReady]()
			{
				const int32 Selected = Controller.IsValid() ? Controller->GetSelectedBuilding() : INDEX_NONE;
				const FRoadEdgeId Road = Controller.IsValid() ? Controller->GetSelectedRoad() : FRoadEdgeId();
				const bool bAny = City.IsValid() && City->IsReady() && (City->GetSim().GetBuildings().IsAlive(Selected) || City->GetSim().GetRoads().IsAlive(Road));
				return bReady && bAny ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
			})
			[
				bReady ? MakeBuildingPanel() : SNullWidget::NullWidget
			]
		]

		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)
			.Padding(TAttribute<FMargin>::CreateLambda([this]() { return FMargin(ScreenMargin, ScreenMargin, ScreenMargin, ScreenMargin + (bNarrow ? NarrowLift() : 0.f)); }))
		[
			SNew(SBox)
			.Visibility_Lambda([this, bReady]() { return bReady && City.IsValid() && City->GetMapMode() != EQuadraMap::None ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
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
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(STextBlock).Text_Lambda([this]() { return ToastTitle.ToUpper(); }).Font(U.Mono(U.LabelSize)).ColorAndOpacity(FSlateColor(U.Label))]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[U.TextBlock(Text(&SQuadraHud::MilestoneToastText), U.FontSize + 2, true, FSlateColor(U.Action), 640.f)])
			]
		]

		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(ScreenMargin)
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return City.IsValid() && City->IsReady() && City->GetSim().GetEconomy().IsBankrupt() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				U.Panel(U.TextBlock(Text(&SQuadraHud::BankruptText), U.FontSize + 2, true, FSlateColor(U.Error), 640.f))
			]
		]
	];
}

TSharedRef<SWidget> SQuadraHud::MakeDatePanel(bool bReady)
{
	const FQuadraUi& U = *Ui;
	// Em cima a data e a velocidade; embaixo os botões do jogo, cada um com a tecla dele.
	return U.Panel(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0.f, 0.f, FQuadraUi::S4, 0.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[U.Caption(LOCTEXT("Data", "Data"))]
				+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(TAttribute<FText>::CreateSP(this, &SQuadraHud::DateText), U.FontSize + 2, true, FSlateColor(U.Text))]
				// Ciclo 13: por uns segundos depois do salvamento automático.
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Text(LOCTEXT("SalvoAutomatico", "Salvo automaticamente"))
					.Font(U.Font(false, U.SmallSize))
					.ColorAndOpacity(FSlateColor(U.Dim))
					.Visibility_Lambda([this]()
					{
						return City.IsValid() && FPlatformTime::Seconds() - City->GetLastAutosaveTime() < 5.0 ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
					})
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				bReady ? MakeSpeedButtons() : SNullWidget::NullWidget
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S2, 0.f, 0.f)[U.Rule()]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, FQuadraUi::S2, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				U.Button(LOCTEXT("BotaoInfo", "Info"),
					[this]() { if (City.IsValid()) { City->SetOverlayVisible(!City->IsOverlayVisible()); } },
					[this]() { return City.IsValid() && City->IsOverlayVisible(); },
					EQuadraButton::Normal, true, 0.f, Key(EQuadraAction::ToggleOverlay))
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(FQuadraUi::S1, 0.f, 0.f, 0.f)
			[
				// A foto em path tracing precisa de placa com ray tracing; sem ela o botão fica apagado.
				U.Button(LOCTEXT("BotaoFoto", "Foto"),
					[this]() { if (Controller.IsValid()) { Controller->TakeUltraPhoto(); } },
					nullptr, EQuadraButton::Normal, TAttribute<bool>::CreateLambda([]() { return AQuadraPhotoMode::IsSupported(); }), 0.f,
					Key(EQuadraAction::PhotoUltra))
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(FQuadraUi::S1, 0.f, 0.f, 0.f)
			[
				U.Button(LOCTEXT("BotaoGraficosSo", "Gráficos"),
					[this]() { if (City.IsValid()) { City->SetGraphicsPanelVisible(!City->IsGraphicsPanelVisible()); } },
					[this]() { return City.IsValid() && City->IsGraphicsPanelVisible(); },
					EQuadraButton::Normal, true, 0.f, Key(EQuadraAction::ToggleGraphics))
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(FQuadraUi::S1, 0.f, 0.f, 0.f)
			[
				U.Button(LOCTEXT("BotaoMenuSo", "Menu"),
					[this]() { if (City.IsValid()) { City->OpenMenu(EQuadraMenu::Pause); } },
					nullptr, EQuadraButton::Normal, true, 0.f, Key(EQuadraAction::Menu))
			]
		]);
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
	// Quebra linha quando não cabe (Estradas tem nove vias; o monitor em pé tem 1080 de largura).
	TSharedRef<SWrapBox> Row = SNew(SWrapBox)
		.PreferredSize_Lambda([this]() { return FMath::Max(400.f, ViewWidth - ScreenMargin * 2.f - FQuadraUi::S3 * 2.f - 8.f); })
		.InnerSlotPadding(FVector2D(FQuadraUi::S1, FQuadraUi::S1));
	for (int32 i = 0; i < Cat.Items.Num(); ++i)
	{
		const FQuadraMenuItem Item = Cat.Items[i];
		Row->AddSlot()
		[
			U.IconButton(Item.Icon,
				TAttribute<FText>::CreateLambda([this, Category, Item]() { return ItemName(Category, Item); }),
				TAttribute<FText>::CreateLambda([this, Item]() { return ItemDetail(Item); }),
				[this, Item]() { if (Controller.IsValid()) { Controller->ChooseMenuItem(Item); } },
				[this, Item]() { return Controller.IsValid() && Controller->IsMenuItemActive(Item); },
				[this, Item]() { return IsItemLocked(Item); },
				ItemWidth)
		];
	}
	const bool bDistrict = Cat.Items.ContainsByPredicate([](const FQuadraMenuItem& Item) { return Item.Tool == EQuadraTool::District; });
	const bool bBusLines = Cat.Items.ContainsByPredicate([](const FQuadraMenuItem& Item) { return Item.Tool == EQuadraTool::BusLine; });
	const bool bEducation = Cat.Id == TEXT("educacao");
	const bool bCondos = Cat.Items.ContainsByPredicate([](const FQuadraMenuItem& Item) { return Item.Tool == EQuadraTool::Condo; });
	const bool bWards = Cat.Items.ContainsByPredicate([](const FQuadraMenuItem& Item) { return Item.Tool == EQuadraTool::Ward; });
	const bool bSignals = Cat.Items.ContainsByPredicate([](const FQuadraMenuItem& Item) { return Item.Tool == EQuadraTool::Control; });
	return U.Panel(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S2)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				U.Caption(QuadraText::Data(FString::Printf(TEXT("menus.%s.nome"), *Cat.Id), Cat.Name))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S3, 0.f, 0.f, 0.f)
			[
				U.Button(LOCTEXT("Fechar", "Fechar"), [this]() { OpenCategory = INDEX_NONE; }, nullptr, EQuadraButton::Quiet)
			]
		]
		+ SVerticalBox::Slot().AutoHeight()[Row]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S2, 0.f, 0.f)
		[
			bDistrict ? MakeDistrictOptions() : bBusLines ? MakeBusLines() : bEducation ? MakeEducationPanel() : bCondos ? MakeCondoList() : bSignals ? MakeSignalPanel() : bWards ? MakeWardList() : SNullWidget::NullWidget
		], FMargin(FQuadraUi::S3, FQuadraUi::S3));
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
		}), U.SmallSize, false, FSlateColor(U.Text), 1000.f)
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
			}), U.SmallSize, false, FSlateColor(U.Dim), 1000.f)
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
				}), U.SmallSize, false, FSlateColor(U.Text), 760.f)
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
		}), U.SmallSize, false, FSlateColor(U.Dim), 900.f)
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
				}), U.SmallSize, false, FSlateColor(U.Text), 900.f)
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
	TSharedRef<SHorizontalBox> Buttons = SNew(SHorizontalBox)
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
		Buttons->AddSlot().AutoWidth().Padding(i > 0 ? FQuadraUi::S1 : 0.f, 0.f, 0.f, 0.f)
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
			}), U.SmallSize, false, FSlateColor(U.Dim), 900.f)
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
	const float LabelW = 120.f;
	const float ValueW = 130.f;
	TSharedRef<SWrapBox> Row = SNew(SWrapBox)
		.PreferredSize_Lambda([this]() { return FMath::Max(400.f, ViewWidth - ScreenMargin * 2.f - FQuadraUi::S3 * 2.f - 8.f); })
		.InnerSlotPadding(FVector2D(FQuadraUi::S4, FQuadraUi::S1));
	Row->AddSlot()
	[
		U.StepperRow(LOCTEXT("BairroQuarteirao", "Quarteirão"),
			[this]() { const FDistrictRequest* O = DistrictOptions(); return O ? FText::Format(LOCTEXT("BairroMetros", "{0} m"), FText::AsNumber(FMath::RoundToInt32(O->BlockM))) : FText::GetEmpty(); },
			[this](int32 Delta) { if (FDistrictRequest* O = DistrictOptions()) { O->BlockM = FMath::Clamp(O->BlockM + Delta * 16.0, 48.0, 240.0); } },
			nullptr, LabelW, ValueW)
	];
	Row->AddSlot()
	[
		U.StepperRow(LOCTEXT("BairroPrincipal", "Via principal"), [TypeText]() { return TypeText(&FDistrictRequest::MainType); },
			[StepType](int32 Delta) { StepType(&FDistrictRequest::MainType, Delta); }, nullptr, LabelW, ValueW)
	];
	Row->AddSlot()
	[
		U.StepperRow(LOCTEXT("BairroLocal", "Via local"), [TypeText]() { return TypeText(&FDistrictRequest::LocalType); },
			[StepType](int32 Delta) { StepType(&FDistrictRequest::LocalType, Delta); }, nullptr, LabelW, ValueW)
	];
	Row->AddSlot()
	[
		U.StepperRow(LOCTEXT("BairroGiro", "Giro"),
			[this]() { const FDistrictRequest* O = DistrictOptions(); return O ? FText::Format(LOCTEXT("BairroGraus", "{0}°"), FText::AsNumber(FMath::RoundToInt32(O->AngleDeg))) : FText::GetEmpty(); },
			[this](int32 Delta) { if (FDistrictRequest* O = DistrictOptions()) { O->AngleDeg = FMath::Fmod(O->AngleDeg + Delta * 15.0 + 360.0, 360.0); } },
			nullptr, LabelW, ValueW)
	];
	Row->AddSlot()
	[
		U.Button(LOCTEXT("BairroZonear", "Zonear junto"),
			[this]() { if (FDistrictRequest* O = DistrictOptions()) { O->bZone = !O->bZone; } },
			[this]() { const FDistrictRequest* O = DistrictOptions(); return O && O->bZone; })
	];
	Row->AddSlot()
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
	// Uma fileira só: no monitor em pé os botões dividem a largura por igual (FitBuildBar), e o rótulo quebra em
	// duas linhas; se nem assim couber, só o ícone, com o nome na dica.
	TSharedRef<SHorizontalBox> Bar = SNew(SHorizontalBox);
	const float MaxWidth = BarButtonWidth < CategoryWidth * 1.6f ? BarButtonWidth : 0.f;
	const float Width = FMath::Min(CategoryWidth, BarButtonWidth);
	const TPair<EQuadraTool, FString> Fixed[] = { { EQuadraTool::Select, TEXT("selecionar") }, { EQuadraTool::Demolish, TEXT("demolir") } };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Fixed); ++i)
	{
		const EQuadraTool Tool = Fixed[i].Key;
		Bar->AddSlot().AutoWidth().Padding(i > 0 ? FQuadraUi::S1 : 0.f, 0.f, 0.f, 0.f)
		[
			U.IconButton(Fixed[i].Value,
				TAttribute<FText>::CreateLambda([this, Tool]() { return Controller.IsValid() ? Controller->GetTool(Tool).GetName() : FText::GetEmpty(); }),
				FText::GetEmpty(),
				[this, Tool]() { if (Controller.IsValid()) { Controller->SetActiveTool(Tool); } },
				[this, Tool]() { return Controller.IsValid() && Controller->GetActiveTool() == Tool; },
				nullptr, Width, Key(QuadraBarAction(i)), MaxWidth, bBarIconsOnly)
		];
	}
	// Divisória fina entre as ferramentas fixas e as categorias de construção.
	Bar->AddSlot().AutoWidth().Padding(BarDividerPadding, FQuadraUi::S2)
	[
		SNew(SBox).WidthOverride(1.f)[SNew(SImage).Image(U.Solid()).ColorAndOpacity(FSlateColor(U.Border))]
	];
	const TArray<FQuadraMenuCategory>& Categories = City->GetPresentation().Menus.Categories;
	for (int32 c = 0; c < Categories.Num(); ++c)
	{
		const FQuadraMenuCategory& Cat = Categories[c];
		Bar->AddSlot().AutoWidth().Padding(c > 0 ? FQuadraUi::S1 : 0.f, 0.f, 0.f, 0.f)
		[
			U.IconButton(Cat.Icon,
				QuadraText::Data(FString::Printf(TEXT("menus.%s.nome"), *Cat.Id), Cat.Name),
				FText::GetEmpty(),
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
				[this, c]() { return OpenCategory == c || (OpenCategory == INDEX_NONE && CategoryOfActiveTool() == c); },
				nullptr, Width, Key(QuadraBarAction(QuadraBarFixedSlots + c)), MaxWidth, bBarIconsOnly)
		];
	}

	TSharedRef<SWidgetSwitcher> Submenus = SNew(SWidgetSwitcher)
		.WidgetIndex_Lambda([this]() { return FMath::Max(0, OpenCategory); });
	for (int32 c = 0; c < Categories.Num(); ++c)
	{
		Submenus->AddSlot()[MakeSubmenu(c)];
	}

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, FQuadraUi::S2)
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return OpenCategory != INDEX_NONE ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			[
				Submenus
			]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			U.Panel(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Bar]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, FQuadraUi::S2, 0.f, 0.f)
				[
					U.TextBlock(TAttribute<FText>::CreateSP(this, &SQuadraHud::ToolStatusText), U.SmallSize, false, FSlateColor(U.Dim), 900.f)
				], FMargin(FQuadraUi::S3, FQuadraUi::S2))
		];
}

// ---------------------------------------------------------------- orçamento

TSharedRef<SWidget> SQuadraHud::MakeBudgetWindow()
{
	const FQuadraUi& U = *Ui;
	const FText TabNames[] = { LOCTEXT("AbaResumo", "Resumo"), LOCTEXT("AbaImpostos", "Impostos"), LOCTEXT("AbaVerbas", "Verbas"), LOCTEXT("AbaPoliticas", "Políticas"),
		LOCTEXT("AbaBanco", "Banco"), LOCTEXT("AbaHistorico", "Histórico") };
	TSharedRef<SHorizontalBox> Tabs = SNew(SHorizontalBox);
	for (int32 i = 0; i < static_cast<int32>(EQuadraBudgetTab::Count); ++i)
	{
		const EQuadraBudgetTab Tab = static_cast<EQuadraBudgetTab>(i);
		Tabs->AddSlot().AutoWidth().Padding(i > 0 ? FQuadraUi::S1 : 0.f, 0.f, 0.f, 0.f)
		[
			U.Button(TabNames[i], [this, Tab]() { BudgetTab = Tab; }, [this, Tab]() { return BudgetTab == Tab; })
		];
	}
	Tabs->AddSlot().FillWidth(1.f);
	Tabs->AddSlot().AutoWidth()
	[
		U.Button(LOCTEXT("Fechar", "Fechar"), [this]() { if (City.IsValid()) { City->SetBudgetVisible(false); } }, nullptr, EQuadraButton::Quiet)
	];
	// Largura mínima: o rótulo das abas cresce em alemão e russo.
	return SNew(SBox).MinDesiredWidth(BudgetWidth)
	[
		U.Panel(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[U.Caption(LOCTEXT("ProjecaoMes", "Projeção do mês"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S2)[U.Title(LOCTEXT("Orcamento", "Orçamento"))]
			+ SVerticalBox::Slot().AutoHeight()[Tabs]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S2)[U.Rule()]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SWidgetSwitcher)
				.WidgetIndex_Lambda([this]() { return static_cast<int32>(BudgetTab); })
				+ SWidgetSwitcher::Slot()[MakeBudgetSummary()]
				+ SWidgetSwitcher::Slot()[MakeBudgetTaxes()]
				+ SWidgetSwitcher::Slot()[MakeBudgetFunding()]
				+ SWidgetSwitcher::Slot()[MakeBudgetPolicies()]
				+ SWidgetSwitcher::Slot()[MakeBudgetBank()]
				+ SWidgetSwitcher::Slot()[MakeBudgetHistory()]
			], FMargin(FQuadraUi::S4, FQuadraUi::S3))
	];
}

TSharedRef<SWidget> SQuadraHud::MakeBudgetSummary()
{
	const FQuadraUi& U = *Ui;
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	// Uma linha "rótulo ... valor" por conta; o valor fica à direita para a coluna de números se alinhar.
	auto Line = [&U, &Rows](const FText& Label, TFunction<FText()> Value, bool bStrong)
	{
		Rows->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0.f, 0.f, FQuadraUi::S3, 0.f)
			[
				U.TextBlock(Label, U.SmallSize, bStrong, FSlateColor(bStrong ? U.Text : U.Dim), BudgetWidth * 0.55f)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text_Lambda([Value]() { return Value(); }).Font(U.Font(bStrong, U.SmallSize)).ColorAndOpacity(FSlateColor(U.Text))
			]
		];
	};
	auto Money = [this](TFunction<int64(const FMonthReport&)> Pick)
	{
		return [this, Pick]()
		{
			if (!City.IsValid() || !City->IsReady())
			{
				return FText::GetEmpty();
			}
			const FCitySimulation& Sim = City->GetSim();
			return QuadraFormat::Money(Pick(Sim.GetEconomy().GetProjection()), Sim.GetData().General.Currency);
		};
	};
	Line(LOCTEXT("ReceitaImpostos", "Receita de impostos"), Money([](const FMonthReport& R) { int64 Sum = 0; for (const int64 V : R.TaxIncome) { Sum += V; } return Sum; }), false);
	Line(LOCTEXT("ManutencaoEstradas", "Manutenção das estradas"), Money([](const FMonthReport& R) { return -R.RoadUpkeep; }), false);
	Line(LOCTEXT("ManutencaoPredios", "Manutenção dos prédios"), Money([](const FMonthReport& R) { return -R.BuildingUpkeep; }), false);
	Line(LOCTEXT("ManutencaoServicos", "Manutenção dos serviços"), Money([](const FMonthReport& R) { return -R.ServiceUpkeep; }), false);
	Line(LOCTEXT("LixoParaFora", "Lixo levado para fora"), Money([](const FMonthReport& R) { return -R.GarbageCost; }), false);
	Line(LOCTEXT("TarifasOnibus", "Tarifas de ônibus"), Money([](const FMonthReport& R) { return R.FareIncome; }), false);
	Line(LOCTEXT("CustoOnibus", "Ônibus rodando"), Money([](const FMonthReport& R) { return -R.BusCost; }), false);
	Line(LOCTEXT("ReceitaPedagio", "Pedágios"), Money([](const FMonthReport& R) { return R.TollIncome; }), false);
	Line(LOCTEXT("ReceitaCondominio", "Imposto sobre condomínios"), Money([](const FMonthReport& R) { return R.CondoTaxIncome; }), false);
	Line(LOCTEXT("ParcelasEmprestimo", "Parcelas de empréstimo"), Money([](const FMonthReport& R) { return -R.LoanPayment; }), false);
	Line(LOCTEXT("Exportacao", "Exportação"), Money([](const FMonthReport& R) { return R.ExportIncome; }), false);
	Line(LOCTEXT("PerdidoTransito", "Perdido no trânsito"), Money([](const FMonthReport& R) { return -R.TrafficLoss; }), false);
	Line(LOCTEXT("PerdidoInsumo", "Perdido por falta de insumo e mercadoria"), Money([](const FMonthReport& R) { return -R.IndustryLoss; }), false);
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S1)[U.Rule()];
	Line(LOCTEXT("SaldoMes", "Saldo do mês"), Money([](const FMonthReport& R) { return R.Balance(); }), true);
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S2, 0.f, 0.f)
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
		.Font(U.Font(false, U.SmallSize)).ColorAndOpacity(FSlateColor(U.Dim)).AutoWrapText(true)
	];
	return Rows;
}

TSharedRef<SWidget> SQuadraHud::MakeBudgetTaxes()
{
	const FQuadraUi& U = *Ui;
	const FCityData& Data = City->GetSim().GetData();
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S2)
	[
		U.TextBlock(LOCTEXT("ImpostoPorZona", "Imposto por zona. Mais imposto rende mais e derruba a demanda."), U.SmallSize, false, FSlateColor(U.Dim), BudgetWidth - FQuadraUi::S6)
	];
	for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
	{
		// P5: a zona de densidade segue o imposto da origem e não tem linha própria.
		if (Data.Zones.Types[Zone].BuildingZone != INDEX_NONE)
		{
			continue;
		}
		const FText Name = QuadraText::Name(TEXT("zonas"), Data.Zones.Types[Zone].Id, Data.Zones.Types[Zone].Name);
		Rows->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0.f, 0.f, FQuadraUi::S3, 0.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(Name, U.SmallSize, true, FSlateColor(U.Text))]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Text_Lambda([this, Zone]()
					{
						if (!City.IsValid() || !City->IsReady())
						{
							return FText::GetEmpty();
						}
						const FCitySimulation& Sim = City->GetSim();
						const TArray<int64>& Income = Sim.GetEconomy().GetProjection().TaxIncome;
						return FText::Format(LOCTEXT("RendeNoMes", "rende {0} no mês"), QuadraFormat::Money(Income.IsValidIndex(Zone) ? Income[Zone] : 0, Sim.GetData().General.Currency));
					})
					.Font(U.Mono(U.LabelSize)).ColorAndOpacity(FSlateColor(U.Label))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth()[U.Button(FText::AsCultureInvariant(TEXT("−")), [this, Zone]() { ChangeTax(Zone, -1); }, nullptr, EQuadraButton::Normal, true, 32.f)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(64.f).HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Text_Lambda([this, Zone]() { return City.IsValid() && City->IsReady() ? FText::Format(LOCTEXT("Porcento", "{0}%"), City->GetSim().GetEconomy().GetTax(Zone)) : FText::GetEmpty(); })
					.Font(U.Font(true, U.SmallSize)).ColorAndOpacity(FSlateColor(U.Text))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth()[U.Button(FText::AsCultureInvariant(TEXT("+")), [this, Zone]() { ChangeTax(Zone, 1); }, nullptr, EQuadraButton::Normal, true, 32.f)]
		];
	}

	// M9: faixa de renda (soma ao imposto residencial pelo nível da casa) e comércio exterior.
	// M17: com educação, a faixa é por nível de educação de quem mora, no lugar das três de renda.
	const bool bEducation = City->GetSim().GetData().Education.bEnabled;
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S3, 0.f, FQuadraUi::S1)
	[
		U.TextBlock(bEducation
			? LOCTEXT("ImpostoExtraEducacao", "A faixa por educação soma pontos ao imposto residencial pela educação dos adultos da casa; imposto baixo num nível faz mais gente estudar até ele. Tarifa e exportação valem para o que passa pela rodovia.")
			: LOCTEXT("ImpostoExtra", "Faixa de renda soma pontos ao imposto residencial pelo nível da casa. Tarifa e exportação valem para o que passa pela rodovia."),
			U.SmallSize, false, FSlateColor(U.Dim), BudgetWidth - FQuadraUi::S6)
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
		Extras.Add({ EExtraTax::Condo, LOCTEXT("ImpostoCondominio", "Imposto sobre a mensalidade dos condomínios") });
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
						: FText::Format(LOCTEXT("Pontos", "{0} pontos"), FText::AsCultureInvariant(FString::Printf(TEXT("%+d"), Points)));
				},
				[this, Kind](int32 Delta)
				{
					if (City.IsValid() && City->IsReady())
					{
						City->Enqueue(MakeUnique<FCmdSetExtraTax>(Kind, FCmdSetExtraTax::Current(City->GetSim(), Kind) + Delta));
					}
				},
				TaxLock, BudgetWidth * 0.5f, 130.f)
		];
	}
	return Rows;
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
		}), U.SmallSize, false, FSlateColor(U.Text), BudgetWidth - FQuadraUi::S6)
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
		}), U.SmallSize, false, FSlateColor(U.Error), BudgetWidth - FQuadraUi::S6)
	];

	// Governo.
	TSharedRef<SHorizontalBox> Governments = SNew(SHorizontalBox);
	for (int32 Gov = 0; Gov < C.Governments.Num(); ++Gov)
	{
		Governments->AddSlot().AutoWidth().Padding(0.f, 0.f, FQuadraUi::S2, 0.f)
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
			U.LabelSize + 1, false, FSlateColor(U.Dim), BudgetWidth - FQuadraUi::S6)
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
			[this]() { return FeatureLock(static_cast<uint8>(EUnlockFeature::Army)); }, BudgetWidth * 0.35f, 220.f)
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
				+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(QuadraText::Name(TEXT("politicas"), P.Id, P.Name), U.SmallSize, true, FSlateColor(U.Text))]
				+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(Detail, U.LabelSize, false, FSlateColor(U.Label), BudgetWidth * 0.6f)]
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
	Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S2)
	[
		U.TextBlock(TAttribute<FText>::CreateLambda([Samples]()
			{
				const TArray<FHistorySample>* S = Samples();
				return !S || S->Num() == 0 ? LOCTEXT("HistoricoVazio", "Os gráficos começam no primeiro mês fechado.")
					: FText::Format(LOCTEXT("HistoricoMeses", "Um ponto por mês fechado: {0} mês(es)."), S->Num());
			}), U.LabelSize, false, FSlateColor(U.Label), BudgetWidth - FQuadraUi::S6)
	];
	// Um gráfico: título, o valor do último mês à direita e as linhas.
	auto Chart = [&](const FText& Title, TFunction<FText(const FHistorySample&)> Now, TFunction<void(const TArray<FHistorySample>&, TArray<FQuadraChartSeries>&)> Build,
		TOptional<FVector2D> Range)
	{
		Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S2, 0.f, FQuadraUi::S1)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)[U.TextBlock(Title, U.SmallSize, true, FSlateColor(U.Text))]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				U.TextBlock(TAttribute<FText>::CreateLambda([Samples, Now]()
				{
					const TArray<FHistorySample>* S = Samples();
					return S && S->Num() > 0 ? Now(S->Last()) : FText::GetEmpty();
				}), U.SmallSize, false, FSlateColor(U.Dim))
			]
		];
		Rows->AddSlot().AutoHeight()
		[
			SNew(SQuadraChart)
			.Height(56.f)
			.Range(Range)
			.GridColor(U.Border)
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
	Chart(LOCTEXT("GraficoPopulacao", "População"), [](const FHistorySample& S) { return QuadraFormat::Integer(S.Population); },
		[One, Action](const TArray<FHistorySample>& S, TArray<FQuadraChartSeries>& Out) { One(S, Out, Action, [](const FHistorySample& X) { return static_cast<float>(X.Population); }); }, {});
	Chart(LOCTEXT("GraficoCaixa", "Caixa"), [Currency](const FHistorySample& S) { return QuadraFormat::Money(S.Money, Currency); },
		[One, Action](const TArray<FHistorySample>& S, TArray<FQuadraChartSeries>& Out) { One(S, Out, Action, [](const FHistorySample& X) { return static_cast<float>(X.Money); }); }, {});
	Chart(LOCTEXT("GraficoReceitaDespesa", "Receita (verde) e despesa (vermelho) do mês"),
		[Currency](const FHistorySample& S) { return FText::Format(LOCTEXT("ReceitaMenosDespesa", "{0} / {1}"), QuadraFormat::Money(S.Income, Currency), QuadraFormat::Money(S.Expenses, Currency)); },
		[One, Success, Error](const TArray<FHistorySample>& S, TArray<FQuadraChartSeries>& Out)
		{
			One(S, Out, Success, [](const FHistorySample& X) { return static_cast<float>(X.Income); });
			One(S, Out, Error, [](const FHistorySample& X) { return static_cast<float>(X.Expenses); });
		}, {});
	Chart(LOCTEXT("GraficoFelicidade", "Felicidade (verde) e aprovação (azul)"),
		[](const FHistorySample& S) { return FText::Format(LOCTEXT("DoisPercentuais", "{0} / {1}"), QuadraFormat::Percent(S.Happiness), QuadraFormat::Percent(S.Approval)); },
		[One, Success, Action](const TArray<FHistorySample>& S, TArray<FQuadraChartSeries>& Out)
		{
			One(S, Out, Success, [](const FHistorySample& X) { return X.Happiness; });
			One(S, Out, Action, [](const FHistorySample& X) { return X.Approval; });
		}, FVector2D(0.0, 1.0));
	Chart(LOCTEXT("GraficoDesemprego", "Desemprego"), [](const FHistorySample& S) { return QuadraFormat::Percent(S.Unemployment); },
		[One, Error](const TArray<FHistorySample>& S, TArray<FQuadraChartSeries>& Out) { One(S, Out, Error, [](const FHistorySample& X) { return X.Unemployment; }); }, FVector2D(0.0, 0.5));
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
			Data.Economy.FundingMin, Data.Economy.FundingMax), U.LabelSize, false, FSlateColor(U.Label), BudgetWidth - FQuadraUi::S6)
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
			U.StepperRow(ServiceKindName(Kind),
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
				[]() { return FText::GetEmpty(); }, BudgetWidth * 0.35f, 220.f)
		];
	}
	return BudgetScroll(Rows);
}

TSharedRef<SWidget> SQuadraHud::BudgetScroll(const TSharedRef<SWidget>& Rows)
{
	TSharedPtr<SScrollBox> Scroll;
	TSharedRef<SBox> Box = SNew(SBox)[SAssignNew(Scroll, SScrollBox) + SScrollBox::Slot()[Rows]];
	TWeakPtr<SScrollBox> Weak = Scroll;
	Box->SetMaxDesiredHeight(TAttribute<FOptionalSize>::CreateLambda([this, Weak]() -> FOptionalSize
	{
		// Do topo da rolagem até a barra de construção (com a folga dela), em unidades do HUD; entre 160 e 560.
		const TSharedPtr<SScrollBox> Pinned = Weak.Pin();
		const FGeometry& Hud = GetCachedGeometry();
		if (!Pinned.IsValid() || Hud.GetLocalSize().Y <= 0.f)
		{
			return 560.f;
		}
		const float Top = Hud.AbsoluteToLocal(Pinned->GetCachedGeometry().GetAbsolutePosition()).Y;
		const float Room = Hud.GetLocalSize().Y - NarrowLift() - FQuadraUi::S4 - Top;
		return FMath::Clamp(Room, 160.f, 560.f);
	}));
	return Box;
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
		}), U.SmallSize, false, FSlateColor(U.Dim), BudgetWidth - FQuadraUi::S6)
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
				+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(QuadraFormat::Money(O.Amount, Data.General.Currency), U.SmallSize, true, FSlateColor(U.Text))]
				+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(Detail, U.LabelSize, false, FSlateColor(U.Label), BudgetWidth * 0.6f)]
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
		}), U.SmallSize, false, FSlateColor(U.Dim), BudgetWidth - FQuadraUi::S6)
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
				}), U.SmallSize, false, FSlateColor(U.Text), BudgetWidth * 0.6f)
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
	return Rows;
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
		}), U.SmallSize, false, FSlateColor(U.Dim), 900.f)
	];
	for (int32 Row = 0; Row < MaxRows; ++Row)
	{
		TSharedRef<SHorizontalBox> Buttons = SNew(SHorizontalBox);
		auto Tax = [this, WardAt, Row](int32 Delta)
		{
			const int32 Ward = WardAt(Row);
			if (Ward != INDEX_NONE)
			{
				City->Enqueue(MakeUnique<FCmdSetWardTax>(Ward, FMath::Clamp(City->GetSim().GetWards().Get(Ward).TaxDelta + Delta, -FCityWards::MaxTaxDelta, FCityWards::MaxTaxDelta)));
			}
		};
		Buttons->AddSlot().AutoWidth()[U.Button(LOCTEXT("ImpostoMenos", "Imposto -1"), [Tax]() { Tax(-1); }, nullptr, EQuadraButton::Normal)];
		Buttons->AddSlot().AutoWidth().Padding(FQuadraUi::S1, 0.f, 0.f, 0.f)[U.Button(LOCTEXT("ImpostoMais", "Imposto +1"), [Tax]() { Tax(1); }, nullptr, EQuadraButton::Normal)];
		for (const int32 Policy : LocalPolicies)
		{
			const FPolicyType& Type = Politics.Policies[Policy];
			Buttons->AddSlot().AutoWidth().Padding(FQuadraUi::S1, 0.f, 0.f, 0.f)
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
		Buttons->AddSlot().AutoWidth().Padding(FQuadraUi::S2, 0.f, 0.f, 0.f)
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
				}), U.SmallSize, false, FSlateColor(U.Text), 900.f)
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
		}), U.SmallSize, false, FSlateColor(U.Dim), 900.f)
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
				}), U.SmallSize, false, FSlateColor(U.Text), 900.f)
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
	bNarrow = AllottedGeometry.GetLocalSize().X < NarrowWidth;
	ViewWidth = AllottedGeometry.GetLocalSize().X;
	UpdateRuler();
	FollowActiveTool();
	FitBuildBar();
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
	const int32 Buttons = QuadraBarFixedSlots + City->GetPresentation().Menus.Categories.Num();
	// O que sobra para os botões: tela menos margens, folga do painel, divisória e os vãos entre eles.
	const float Room = ViewWidth - ScreenMargin * 2.f - FQuadraUi::S3 * 2.f - (BarDividerPadding * 2.f + 1.f) - FQuadraUi::S1 * (Buttons - 1) - 8.f;
	// O rótulo só pode crescer 1,6x se a fileira inteira couber assim; senão todos dividem o espaço por igual.
	// Cada botão sai um pouco mais largo que a largura pedida (a borda); com dez botões isso estourava o monitor em pé.
	float Width = Room / FMath::Max(1, Buttons) - BarButtonChrome;
	Width = Width >= CategoryWidth * 1.6f ? CategoryWidth * 2.f : FMath::FloorToFloat(Width);
	if (FMath::IsNearlyEqual(Width, BarButtonWidth, 1.f) && FittedOnce)
	{
		return;
	}
	FittedOnce = true;
	// Rótulo quebra em duas linhas, mas palavra não quebra: se a palavra mais longa de algum botão não couber
	// (Außenverkehr no monitor em pé), a barra fica só com ícones e o nome vai para a dica.
	bool bIconsOnly = Width < IconOnlyWidth;
	if (!bIconsOnly && Width < CategoryWidth * 2.f && FSlateApplication::IsInitialized() && Controller.IsValid())
	{
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const FSlateFontInfo LabelFont = Ui->Font(false, Ui->SmallSize);
		TArray<FText> Labels = { Controller->GetTool(EQuadraTool::Select).GetName(), Controller->GetTool(EQuadraTool::Demolish).GetName() };
		for (const FQuadraMenuCategory& Cat : City->GetPresentation().Menus.Categories)
		{
			Labels.Add(QuadraText::Data(FString::Printf(TEXT("menus.%s.nome"), *Cat.Id), Cat.Name));
		}
		const float Inside = Width - FQuadraUi::S2 * 2.f;
		for (const FText& Label : Labels)
		{
			TArray<FString> Words;
			Label.ToString().ParseIntoArrayWS(Words);
			for (const FString& Word : Words)
			{
				bIconsOnly |= Measure->Measure(Word, LabelFont).X > Inside;
			}
		}
	}
	BarButtonWidth = Width;
	bBarIconsOnly = bIconsOnly;
	BuildBarBox->SetContent(MakeBuildBar());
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

FText SQuadraHud::RulerText(int32 Part) const
{
	if (Part == 0)
	{
		return FText::AsCultureInvariant(TEXT("0"));
	}
	const double Value = RulerMeters * Part * 0.5;
	const bool bKm = RulerMeters >= 1000.0;
	FNumberFormattingOptions Options;
	Options.MaximumFractionalDigits = 1;
	const FText Number = FText::AsNumber(bKm ? Value / 1000.0 : Value, &Options);
	if (Part < 2)
	{
		return Number;
	}
	return FText::Format(bKm ? LOCTEXT("Km", "{0} km") : LOCTEXT("M", "{0} m"), Number);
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
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S1)[U.Caption(LOCTEXT("Escala", "Escala"))]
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
			SNew(SBox).WidthOverride_Lambda([this]() { return FOptionalSize(RulerWidth + 48.f); })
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
		// A zona de densidade (ciclo 11) tem o mesmo papel da origem: a barra da origem já diz a demanda.
		if (Data.Zones.Types[Zone].BuildingZone != INDEX_NONE)
		{
			continue;
		}
		auto Height = [this, Zone, HalfHeight](bool bPositive)
		{
			const double Demand = City.IsValid() && City->IsReady() ? City->GetSim().GetEconomy().GetDemand(Zone) : 0.0;
			return FOptionalSize(static_cast<float>(FMath::Max(0.0, bPositive ? Demand : -Demand)) * HalfHeight);
		};
		// A letra embaixo da barra é a inicial do nome no idioma de agora (R, C, I em pt-BR).
		const FString Initial = QuadraText::Name(TEXT("zonas"), Data.Zones.Types[Zone].Id, Data.Zones.Types[Zone].Name).ToString().Left(1).ToUpper();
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
						SNew(SImage).Image(U.Rounded()).ColorAndOpacity(FSlateColor(U.Border))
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
								SNew(SImage).Image(U.Rounded()).ColorAndOpacity(FSlateColor(ZoneColors[Zone]))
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
								SNew(SImage).Image(U.Rounded()).ColorAndOpacity(FSlateColor(ZoneColors[Zone] * 0.6f))
							]
						]
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, FQuadraUi::S1, 0.f, 0.f)
			[
				SNew(STextBlock).Text(FText::AsCultureInvariant(Initial)).Font(U.Mono(U.LabelSize)).ColorAndOpacity(FSlateColor(U.Dim))
			]
		];
	}
	return Row;
}

TSharedRef<SWidget> SQuadraHud::MakeSpeedButtons()
{
	const FQuadraUi& U = *Ui;
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	const FCityClock& Clock = City->GetSim().GetClock();
	for (int32 i = 0; i < Clock.GetSpeedCount(); ++i)
	{
		const double Multiplier = Clock.GetSpeed(i).Multiplier;
		const FText Base = Multiplier <= 0.0 ? LOCTEXT("Pausa", "pausa") : QuadraFormat::Speed(Multiplier);
		const TAttribute<FText> Label = TAttribute<FText>::CreateLambda([this, i, Base, Multiplier]()
		{
			const bool bActive = City.IsValid() && City->IsReady() && City->GetSim().GetClock().GetSpeedIndex() == i;
			return bActive && bShowRealSpeed ? QuadraFormat::SpeedWithReal(Multiplier, RealMultiplier) : Base;
		});
		Row->AddSlot().AutoWidth().Padding(i > 0 ? FQuadraUi::S1 : 0.f, 0.f, 0.f, 0.f)
		[
			U.Button(Label,
				[this, i]() { if (City.IsValid()) { City->SetSpeedIndex(i); } },
				[this, i]() { return City.IsValid() && City->IsReady() && City->GetSim().GetClock().GetSpeedIndex() == i; },
				EQuadraButton::Normal, true, 48.f)
		];
	}
	return Row;
}

TSharedRef<SWidget> SQuadraHud::MakeBuildingPanel()
{
	const FQuadraUi& U = *Ui;
	constexpr float Width = 380.f;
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
				U.TextBlock(TAttribute<FText>::CreateSP(this, &SQuadraHud::BuildingPanelTitle), U.FontSize + 2, true, FSlateColor(U.Text), Width - FQuadraUi::S5 * 2.f)
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				U.TextBlock(TAttribute<FText>::CreateSP(this, &SQuadraHud::BuildingPanelText), U.SmallSize, false, FSlateColor(U.Text), Width - FQuadraUi::S5 * 2.f)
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

TSharedRef<SWidget> SQuadraHud::MakeMapLegend()
{
	constexpr float Swatch = 16.f;
	const FQuadraUi& U = *Ui;
	const FQuadraVisualConfig& Visual = City->GetPresentation().Visual;
	auto Ramp = [this, &Visual]() -> const FQuadraRamp*
	{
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
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S1)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[U.Caption(LOCTEXT("LegendaMapa", "Legenda do mapa"))]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S3, 0.f, 0.f, 0.f)
			[
				U.Button(FText::AsCultureInvariant(TEXT("‹")), [this]() { StepMap(-1); }, nullptr, EQuadraButton::Normal, true, 36.f)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S1, 0.f, 0.f, 0.f)
			[
				U.Button(FText::AsCultureInvariant(TEXT("›")), [this]() { StepMap(1); }, nullptr, EQuadraButton::Normal, true, 36.f)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S1, 0.f, 0.f, 0.f)
			[
				U.Button(LOCTEXT("Fechar", "Fechar"), [this]() { if (City.IsValid()) { City->SetMapMode(EQuadraMap::None); } }, nullptr, EQuadraButton::Quiet)
			]
		]
		+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(TAttribute<FText>::CreateSP(this, &SQuadraHud::MapLegendText), U.SmallSize, false, FSlateColor(U.Text), 360.f)]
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
	TSharedRef<SWrapBox> Grid = SNew(SWrapBox).PreferredSize(BudgetWidth).InnerSlotPadding(FVector2D(FQuadraUi::S1, FQuadraUi::S1));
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
	return SNew(SBox).MaxDesiredWidth(BudgetWidth + FQuadraUi::S6)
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
			+ SVerticalBox::Slot().AutoHeight()[Grid], FMargin(FQuadraUi::S4, FQuadraUi::S3))
	];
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
		return LOCTEXT("DinheiroInfinito", "infinito (sandbox)");
	}
	return QuadraFormat::Money(Sim.GetMoney(), Sim.GetData().General.Currency);
}

TSharedRef<SWidget> SQuadraHud::MakeSandboxPanel()
{
	const FQuadraUi& U = *Ui;
	const FCityData& Data = City->GetSim().GetData();
	// Um botão por tempo do clima.json, com o nome traduzido aqui (os ids são fixos do jogo).
	auto WeatherName = [](const FString& Id)
	{
		return Id == TEXT("limpo") ? LOCTEXT("TempoLimpo", "Limpo")
			: Id == TEXT("nublado") ? LOCTEXT("TempoNublado", "Nublado")
			: Id == TEXT("chuva") ? LOCTEXT("TempoChuva", "Chuva")
			: Id == TEXT("tempestade") ? LOCTEXT("TempoTempestade", "Tempestade")
			: Id == TEXT("neblina") ? LOCTEXT("TempoNeblina", "Neblina")
			: Id == TEXT("neve") ? LOCTEXT("TempoNeve", "Neve")
			: FText::AsCultureInvariant(Id);
	};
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
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S3)[SNew(SBox).WidthOverride(380.f)[Weathers]]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S1)
		[
			SNew(STextBlock)
			.Font(U.Font(false, U.SmallSize))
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
	return FText::Format(LOCTEXT("Populacao", "População {0} · empregos {1} de {2}"), QuadraFormat::Integer(S.Residents),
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
	const FText Current = FProgression::MilestoneName(Data, Progress.GetReached());
	const int32 Next = Progress.GetNext(Data);
	if (Next == INDEX_NONE)
	{
		return FText::Format(LOCTEXT("TodosMarcos", "{0} · todos os marcos alcançados"), Current);
	}
	return FText::Format(LOCTEXT("ProximoMarco", "{0} · próximo: {1} com {2} habitantes (libera {3})"), Current, FProgression::MilestoneName(Data, Next),
		QuadraFormat::Integer(Data.Progression.Milestones[Next].Population), FProgression::DescribeUnlocks(Data, Next));
}

FText SQuadraHud::PoliticsText() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	const FPolitics& P = City->GetSim().GetPolitics();
	return FText::Format(LOCTEXT("FelicidadeAprovacao", "Felicidade {0} · Aprovação {1}"), QuadraFormat::Percent(P.GetHappiness()), QuadraFormat::Percent(P.GetApproval()));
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
	return FText::Format(LOCTEXT("Classes", "Baixa {0} · média {1} · alta {2} · com carro {3}"),
		QuadraFormat::Integer(S.ResidentsByClass[0]), QuadraFormat::Integer(S.ResidentsByClass[1]), QuadraFormat::Integer(S.ResidentsByClass[2]),
		QuadraFormat::Percent(static_cast<double>(S.CarOwners) / S.Residents));
}

TSharedPtr<SWidget> SQuadraHud::GetBuildBar() const
{
	return BuildBarBox;
}

float SQuadraHud::NarrowLift() const
{
	// A barra pode quebrar em duas fileiras (e o submenu abre em cima dela): a régua e a legenda sobem a altura dela.
	return BuildBarBox.IsValid() ? BuildBarBox->GetDesiredSize().Y + FQuadraUi::S2 : NarrowRulerLift;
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

FText SQuadraHud::WarningText() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	const FCitySimulation& Sim = City->GetSim();
	const FPolitics& P = Sim.GetPolitics();
	const int32 Days = P.DaysToNextStage(Sim.GetData());
	FText Text;
	if (P.GetStage() >= 2)
	{
		Text = Days == 1 ? LOCTEXT("AvisoGreveAmanha", "Greve geral: comércio e indústria rendem menos. No ritmo de hoje, revolta amanhã.")
			: Days > 0 ? FText::Format(LOCTEXT("AvisoGreve", "Greve geral: comércio e indústria rendem menos. No ritmo de hoje, revolta em uns {0} dias."), Days)
			: LOCTEXT("AvisoGreveParada", "Greve geral: comércio e indústria rendem menos. A agitação parou de subir.");
	}
	else if (P.GetStage() == 1)
	{
		Text = Days == 1 ? LOCTEXT("AvisoProtestoAmanha", "Protestos: o comércio rende menos. No ritmo de hoje, greve amanhã.")
			: Days > 0 ? FText::Format(LOCTEXT("AvisoProtesto", "Protestos: o comércio rende menos. No ritmo de hoje, greve em uns {0} dias."), Days)
			: LOCTEXT("AvisoProtestoParado", "Protestos: o comércio rende menos. A agitação parou de subir.");
	}
	auto Add = [&Text](const FText& More)
	{
		Text = Text.IsEmpty() ? More : FText::Format(LOCTEXT("DoisAvisos", "{0}\n{1}"), Text, More);
	};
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
			Add(FText::Format(LOCTEXT("AvisoQuartelEmBreve", "Com {0} habitantes o exército passa a cobrar soldo. Construa um quartel (menu Governo) antes disso, ou há risco de golpe."), MinPopulation));
			break;
		case EArmyAlert::SoonPay:
			Add(FText::Format(LOCTEXT("AvisoSoldoEmBreve", "Com {0} habitantes o exército passa a cobrar soldo. Pague no orçamento (aba Políticas) antes disso, ou há risco de golpe."), MinPopulation));
			break;
		case EArmyAlert::CoupBarracks:
			Add(LOCTEXT("AvisoGolpeQuartel", "O exército está sem pagamento: risco de golpe. Construa um quartel (menu Governo) para poder pagar o soldo."));
			break;
		case EArmyAlert::CoupPay:
			Add(LOCTEXT("AvisoGolpeSoldo", "O exército está insatisfeito com o pagamento: risco de golpe. Aumente o soldo no orçamento (aba Políticas)."));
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
			Add(FText::Format(bPower
				? LOCTEXT("AvisoFaltaEnergia", "Falta energia: a cidade pede {0} e as usinas dão {1}. Prédio sem energia por 10 dias é abandonado.")
				: LOCTEXT("AvisoFaltaAgua", "Falta água: a cidade pede {0} e as estações dão {1}. Prédio sem água por 10 dias é abandonado."), Asked, Given));
		}
		else if (T.Capacity > 0.0 && T.Demand > T.Capacity * 0.9)
		{
			Add(FText::Format(bPower
				? LOCTEXT("AvisoEnergiaNoLimite", "Energia no limite ({0} de {1}): sem folga, nada novo cresce e ninguém sobe de nível.")
				: LOCTEXT("AvisoAguaNoLimite", "Água no limite ({0} de {1}): sem folga, nada novo cresce e ninguém sobe de nível."), Asked, Given));
		}
	}
	const FServiceTotals& Sewage = Services.GetTotals(EServiceKind::Sewage);
	if (Sim.GetData().Services.SewagePollutionPerConsumption > 0.0 && Sewage.Unserved > 0 && Sim.GetEconomy().GetStats().Residents > 0)
	{
		Add(Sewage.Providers == 0
			? LOCTEXT("AvisoSemEsgoto", "Sem tratamento de esgoto: a cidade polui e fica menos feliz.")
			: FText::Format(LOCTEXT("AvisoFaltaEsgoto", "Esgoto no limite ({0} de {1}): o que passa polui e deixa a cidade menos feliz."),
				FText::AsNumber(FMath::RoundToInt64(Sewage.Demand)), FText::AsNumber(FMath::RoundToInt64(Sewage.Capacity))));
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
			Add(Unprotected > 0
				? FText::Format(LOCTEXT("AvisoIncendioSemBombeiro", "Incêndio: {0} prédio(s) pegando fogo, {1} sem bombeiro perto. Sem bombeiro, o prédio queima até o chão em poucos dias."),
					Burning, Unprotected)
				: FText::Format(LOCTEXT("AvisoIncendio", "Incêndio: {0} prédio(s) pegando fogo; os bombeiros estão a caminho."), Burning));
		}
	}
	// Lixo coletado sem aterro com espaço nem reciclagem: vai para fora, e a conta chega no fim do mês.
	const FGarbageDay& Garbage = Services.GetGarbage();
	if (Garbage.Exported > 0.0)
	{
		Add(FText::Format(LOCTEXT("AvisoLixoParaFora", "Lixo sem aterro: {0} por dia vai para fora e custa {1} por mês. Construa um aterro ou uma reciclagem."),
			FText::AsNumber(FMath::RoundToInt64(Garbage.Exported)),
			QuadraFormat::Money(FMath::RoundToInt64(Garbage.Exported * Sim.GetData().Services.GarbageExportCostPerUnit * 30.0), Sim.GetData().General.Currency)));
	}
	else if (Garbage.LandfillCapacity > 0.0 && Garbage.Landfilled > 0.0 &&(Garbage.LandfillCapacity - Garbage.LandfillStored) / Garbage.Landfilled < 30.0)
	{
		Add(FText::Format(LOCTEXT("AvisoAterroEnchendo", "Aterro quase cheio: enche em {0} dias. Depois o lixo vai para fora, e isso custa caro."),
			FText::AsNumber(FMath::Max<int64>(1, FMath::RoundToInt64((Garbage.LandfillCapacity - Garbage.LandfillStored) / Garbage.Landfilled)))));
	}
	// Demanda sem lugar para crescer: a zona pede e não tem lote livre pintado (zona que ainda nem começou não avisa).
	const FCityData& Data = Sim.GetData();
	for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
	{
		if (Sim.GetEconomy().GetDemand(Zone) > 0.3 && Sim.GetFreeLots(Zone) == 0 && Sim.GetBuildings().CountInZone(Zone) > 0 && Sim.IsUnlocked(EUnlockKind::Zone, Zone))
		{
			Add(FText::Format(LOCTEXT("AvisoSemLote", "{0} tem demanda e nenhum lote livre: pinte mais área dessa zona."),
				QuadraText::Name(TEXT("zonas"), Data.Zones.Types[Zone].Id, Data.Zones.Types[Zone].Name)));
		}
	}
	return Text;
}

FText SQuadraHud::LockedZonesText() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	// A zona travada não tem demanda (11.2): embaixo das barras, o que falta para liberar.
	const FCitySimulation& Sim = City->GetSim();
	const FCityData& Data = Sim.GetData();
	TArray<FText> Lines;
	for (int32 Zone = 0; Zone < Data.Zones.Types.Num(); ++Zone)
	{
		if (!Sim.IsUnlocked(EUnlockKind::Zone, Zone))
		{
			Lines.Add(FText::Format(LOCTEXT("ZonaTravada", "{0}: {1}"), QuadraText::Name(TEXT("zonas"), Data.Zones.Types[Zone].Id, Data.Zones.Types[Zone].Name),
				Sim.GetUnlocks().MissingReason(EUnlockKind::Zone, Zone, Sim)));
		}
	}
	return FText::Join(FText::AsCultureInvariant(TEXT("\n")), Lines);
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
