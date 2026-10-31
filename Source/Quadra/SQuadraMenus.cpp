#include "SQuadraMenus.h"
#include "QuadraFormat.h"
#include "QuadraText.h"
#include "QuadraUi.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "Quadra.Menus"

namespace
{
	constexpr float MenuButtonWidth = 300.f;
	constexpr float SettingsWidth = 720.f;
	constexpr float ListHeight = 400.f;
	constexpr float MessageSeconds = 6.0;
	constexpr float ConfirmSeconds = 4.0;
	constexpr float VolumeStep = 0.05f;
	constexpr float CameraStep = 0.25f;
	constexpr float CameraMin = 0.25f;
	constexpr float CameraMax = 3.f;
	constexpr float SettingsLabelWidth = 240.f;
	constexpr float SettingsValueWidth = 250.f;

	int32 MenuIndex(EQuadraMenu Menu)
	{
		switch (Menu)
		{
		case EQuadraMenu::Main: return 0;
		case EQuadraMenu::Pause: return 1;
		case EQuadraMenu::Settings: return 2;
		case EQuadraMenu::Load: return 3;
		case EQuadraMenu::Save: return 4;
		case EQuadraMenu::GameOver: return 5;
		default: return 1;
		}
	}

	FText TabName(EQuadraSettingsTab Tab)
	{
		switch (Tab)
		{
		case EQuadraSettingsTab::Video: return LOCTEXT("AbaVideo", "Vídeo");
		case EQuadraSettingsTab::Audio: return LOCTEXT("AbaAudio", "Áudio");
		case EQuadraSettingsTab::Language: return LOCTEXT("AbaIdioma", "Idioma");
		case EQuadraSettingsTab::Camera: return LOCTEXT("AbaCamera", "Câmera");
		default: return LOCTEXT("AbaControles", "Controles");
		}
	}

	/** Nome da tecla para o jogador: a Unreal dá as de seta, mouse e sinais em inglês. */
	FText KeyName(const FKey& Key)
	{
		const FName Name = Key.GetFName();
		if (Name == EKeys::Up.GetFName()) { return LOCTEXT("TeclaCima", "Seta para cima"); }
		if (Name == EKeys::Down.GetFName()) { return LOCTEXT("TeclaBaixo", "Seta para baixo"); }
		if (Name == EKeys::Left.GetFName()) { return LOCTEXT("TeclaEsquerda", "Seta para a esquerda"); }
		if (Name == EKeys::Right.GetFName()) { return LOCTEXT("TeclaDireita", "Seta para a direita"); }
		if (Name == EKeys::MouseScrollUp.GetFName()) { return LOCTEXT("TeclaRodinhaCima", "Rodinha para cima"); }
		if (Name == EKeys::MouseScrollDown.GetFName()) { return LOCTEXT("TeclaRodinhaBaixo", "Rodinha para baixo"); }
		if (Name == EKeys::LeftMouseButton.GetFName()) { return LOCTEXT("TeclaBotaoEsquerdo", "Botão esquerdo"); }
		if (Name == EKeys::RightMouseButton.GetFName()) { return LOCTEXT("TeclaBotaoDireito", "Botão direito"); }
		if (Name == EKeys::MiddleMouseButton.GetFName()) { return LOCTEXT("TeclaBotaoMeio", "Botão do meio"); }
		if (Name == EKeys::SpaceBar.GetFName()) { return LOCTEXT("TeclaEspaco", "Espaço"); }
		if (Name == EKeys::PageUp.GetFName()) { return LOCTEXT("TeclaPageUp", "Page Up"); }
		if (Name == EKeys::PageDown.GetFName()) { return LOCTEXT("TeclaPageDown", "Page Down"); }
		if (Name == EKeys::Add.GetFName()) { return LOCTEXT("TeclaMaisNumerico", "+ do teclado numérico"); }
		if (Name == EKeys::Subtract.GetFName()) { return LOCTEXT("TeclaMenosNumerico", "- do teclado numérico"); }
		if (Name == EKeys::Escape.GetFName()) { return FText::AsCultureInvariant(TEXT("Esc")); }
		if (Name == EKeys::Hyphen.GetFName()) { return FText::AsCultureInvariant(TEXT("-")); }
		if (Name == EKeys::Equals.GetFName()) { return FText::AsCultureInvariant(TEXT("=")); }
		return Key.GetDisplayName();
	}

	/** Nome sugerido para um save novo: quadra-AAAA-MM-DD da data do jogo (só letras de nome de arquivo, em qualquer idioma). */
	FString SuggestedSlot(const UQuadraCitySubsystem& City)
	{
		return City.IsReady() ? FString::Printf(TEXT("quadra-%s"), *City.GetSim().GetClock().GetDate().ToString(TEXT("%Y-%m-%d"))) : FString(TEXT("quadra"));
	}
}

void SQuadraMenus::Construct(const FArguments& InArgs)
{
	City = InArgs._City;
	Ui = InArgs._Ui;
	const FQuadraUi& U = *Ui;
	// Fica por cima do HUD a tela toda: sem isto, mesmo com o menu fechado, ele pegava o clique e os botões do HUD nunca recebiam.
	// Com um menu aberto quem segura o clique é o véu de dentro.
	SetVisibility(EVisibility::SelfHitTestInvisible);

	ChildSlot
	[
		SNew(SOverlay)
		.Visibility_Lambda([this]() { return City.IsValid() && City->IsReady() && City->IsMenuOpen() ? EVisibility::Visible : EVisibility::Collapsed; })
		// Véu sobre a cidade: segura o clique para nada passar para o mapa. No menu principal quem cobre é a arte.
		+ SOverlay::Slot()
		[
			SNew(SImage).Image(U.Solid()).ColorAndOpacity_Lambda([this]()
			{
				const bool bMain = City.IsValid() && City->GetMenu() == EQuadraMenu::Main;
				const bool bArt = Ui->Art(TEXT("menu-larga")) || Ui->Art(TEXT("menu-alta"));
				return FSlateColor(bMain && bArt ? FLinearColor::Transparent : bMain ? Ui->Paper.CopyWithNewOpacity(1.f) : Ui->Veil);
			})
		]
		// Arte do menu principal: foto da cidade em path tracing, cobrindo a tela sem distorcer.
		+ SOverlay::Slot()
		[
			SNew(SScaleBox)
			.Stretch(EStretch::ScaleToFill)
			.Visibility_Lambda([this]() { return City.IsValid() && City->GetMenu() == EQuadraMenu::Main ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				SNew(SImage).Image_Lambda([this]() -> const FSlateBrush*
				{
					const FSlateBrush* Wide = Ui->Art(TEXT("menu-larga"));
					const FSlateBrush* Tall = Ui->Art(TEXT("menu-alta"));
					return bTallScreen ? (Tall ? Tall : Wide) : (Wide ? Wide : Tall);
				})
			]
		]
		+ SOverlay::Slot()
		[
			SNew(SImage).Image(U.Scrim())
			.Visibility_Lambda([this]() { return City.IsValid() && City->GetMenu() == EQuadraMenu::Main ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		]
		+ SOverlay::Slot()
		[
			SNew(SWidgetSwitcher)
			.WidgetIndex_Lambda([this]() { return City.IsValid() ? MenuIndex(City->GetMenu()) : 1; })
			+ SWidgetSwitcher::Slot()[MakeMain()]
			+ SWidgetSwitcher::Slot()[MakePause()]
			+ SWidgetSwitcher::Slot()[MakeSettings()]
			+ SWidgetSwitcher::Slot()[MakeLoad()]
			+ SWidgetSwitcher::Slot()[MakeSave()]
			+ SWidgetSwitcher::Slot()[MakeGameOver()]
		]
	];
	// Refeito no meio de um menu (troca de idioma): a lista de saves precisa aparecer já cheia.
	LastMenu = City.IsValid() ? City->GetMenu() : EQuadraMenu::None;
	if (LastMenu == EQuadraMenu::Load || LastMenu == EQuadraMenu::Save)
	{
		RefreshSaves();
	}
}

void SQuadraMenus::SetTab(EQuadraSettingsTab InTab)
{
	if (City.IsValid())
	{
		City->SetSettingsTab(static_cast<int32>(InTab));
	}
}

EQuadraSettingsTab SQuadraMenus::GetTab() const
{
	const int32 Tab = City.IsValid() ? City->GetSettingsTab() : 0;
	return static_cast<EQuadraSettingsTab>(FMath::Clamp(Tab, 0, static_cast<int32>(EQuadraSettingsTab::Count) - 1));
}

void SQuadraMenus::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	bTallScreen = AllottedGeometry.GetLocalSize().Y > AllottedGeometry.GetLocalSize().X;
	const EQuadraMenu Now = City.IsValid() ? City->GetMenu() : EQuadraMenu::None;
	if (Now == LastMenu)
	{
		return;
	}
	CancelCapture();
	ArmedConfirm.Reset();
	MessageUntil = 0.0;
	if (Now == EQuadraMenu::Load || Now == EQuadraMenu::Save)
	{
		RefreshSaves();
	}
	if (Now == EQuadraMenu::Save && SaveName.IsValid() && City.IsValid())
	{
		SaveName->SetText(FText::AsCultureInvariant(SuggestedSlot(*City)));
	}
	// Teclado volta para o jogo ao fechar e ao trocar de tela (a caixa de nome segurava o foco).
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
	LastMenu = Now;
}

// ---------------------------------------------------------------- telas

TSharedRef<SWidget> SQuadraMenus::MenuButton(const FText& Label, TFunction<void()> OnClick, bool bPrimary, const FString& ConfirmId)
{
	TAttribute<FText> Text = Label;
	if (!ConfirmId.IsEmpty())
	{
		Text = TAttribute<FText>::CreateLambda([this, Label, ConfirmId]()
		{
			const bool bArmed = ArmedConfirm == ConfirmId && FPlatformTime::Seconds() < ArmedUntil;
			return bArmed ? FText::Format(LOCTEXT("CliqueDeNovo", "{0}? clique de novo"), Label) : Label;
		});
	}
	return SNew(SBox).Padding(0.f, FQuadraUi::S1)
	[
		Ui->Button(Text, [this, OnClick, ConfirmId]()
		{
			if (ConfirmId.IsEmpty() || Confirm(ConfirmId))
			{
				OnClick();
			}
		}, nullptr, bPrimary ? EQuadraButton::Primary : EQuadraButton::Normal, true, MenuButtonWidth)
	];
}

TSharedRef<SWidget> SQuadraMenus::MessageLine()
{
	return SNew(SBox).Padding(0.f, FQuadraUi::S2, 0.f, 0.f)
	.Visibility_Lambda([this]() { return FPlatformTime::Seconds() < MessageUntil ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
	[
		SNew(STextBlock)
		.Text_Lambda([this]() { return Message; })
		.Font(Ui->Font(false, Ui->SmallSize))
		.ColorAndOpacity_Lambda([this]() { return FSlateColor(bMessageOk ? Ui->Success : Ui->Error); })
		.WrapTextAt(SettingsWidth - FQuadraUi::S6)
	];
}

TSharedRef<SWidget> SQuadraMenus::MakeMain()
{
	const FQuadraUi& U = *Ui;
	// Sem caixa: a marca, o nome e os botões ficam direto sobre o degradê, à esquerda da arte.
	return SNew(SBox).HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(FMargin(FQuadraUi::S6 * 3.f, FQuadraUi::S6))
	[
		SNew(SBox).WidthOverride(MenuButtonWidth + FQuadraUi::S6 * 2.f)
		[
		SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S5)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, FQuadraUi::S4, 0.f)[U.Logo(60.f)]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text(FText::AsCultureInvariant(TEXT("Quadra"))).Font(U.Font(true, U.TitleSize * 3)).ColorAndOpacity(FSlateColor(U.Text))
				]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				U.TextBlock(LOCTEXT("Subtitulo", "Construa a sua cidade, quadra por quadra."), U.FontSize + 1, false, FSlateColor(U.Dim), MenuButtonWidth + FQuadraUi::S6)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, FQuadraUi::S5)
			[
				U.Caption(FText::Format(LOCTEXT("Versao", "versão {0}"), FText::AsCultureInvariant(UQuadraCitySubsystem::GameVersion())))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox)
				.Visibility_Lambda([this]() { return City.IsValid() && City->HasSessionStarted() ? EVisibility::Visible : EVisibility::Collapsed; })
				[
					MenuButton(LOCTEXT("Continuar", "Continuar"), [this]() { if (City.IsValid()) { City->CloseMenu(); } }, true)
				]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				// Com partida em andamento, cidade nova joga a atual fora: pede o segundo clique.
				SNew(SWidgetSwitcher)
				.WidgetIndex_Lambda([this]() { return City.IsValid() && City->HasSessionStarted() ? 1 : 0; })
				+ SWidgetSwitcher::Slot()[MenuButton(LOCTEXT("CidadeNova", "Cidade nova"), [this]() { if (City.IsValid()) { City->StartNewFromMenu(); } }, true)]
				+ SWidgetSwitcher::Slot()[MenuButton(LOCTEXT("CidadeNova", "Cidade nova"), [this]() { if (City.IsValid()) { City->StartNewFromMenu(); } }, false, TEXT("nova"))]
			]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("Carregar", "Carregar"), [this]() { if (City.IsValid()) { City->OpenMenu(EQuadraMenu::Load); } }, false)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("Configuracoes", "Configurações"), [this]() { if (City.IsValid()) { City->OpenMenu(EQuadraMenu::Settings); } }, false)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("Sair", "Sair"), [this]() { Quit(); }, false)]
			+ SVerticalBox::Slot().AutoHeight()[MessageLine()]
		]
	];
}

TSharedRef<SWidget> SQuadraMenus::MakePause()
{
	const FQuadraUi& U = *Ui;
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		U.Panel(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[U.Caption(LOCTEXT("TempoParado", "O tempo está parado"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S1)[U.Title(LOCTEXT("Pausa", "Pausa"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S3)
			[
				U.TextBlock(TAttribute<FText>::CreateLambda([this]() { return WorldSummary(); }), U.SmallSize, false, FSlateColor(U.Dim), MenuButtonWidth)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S3)[U.Rule()]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("Continuar", "Continuar"), [this]() { if (City.IsValid()) { City->CloseMenu(); } }, true)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("Salvar", "Salvar"), [this]() { if (City.IsValid()) { City->OpenMenu(EQuadraMenu::Save); } }, false)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("Carregar", "Carregar"), [this]() { if (City.IsValid()) { City->OpenMenu(EQuadraMenu::Load); } }, false)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("Configuracoes", "Configurações"), [this]() { if (City.IsValid()) { City->OpenMenu(EQuadraMenu::Settings); } }, false)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("MenuPrincipal", "Sair para o menu"), [this]() { if (City.IsValid()) { City->OpenMenu(EQuadraMenu::Main); } }, false)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("SairDoJogo", "Sair do jogo"), [this]() { Quit(); }, false, TEXT("sair"))]
			+ SVerticalBox::Slot().AutoHeight()[MessageLine()],
			FMargin(FQuadraUi::S6, FQuadraUi::S5))
	];
}

FText SQuadraMenus::WorldSummary() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	const FWorldOptions& Options = City->GetSim().GetOptions();
	const FCityData& Data = City->GetSim().GetBaseData();
	// Personalizado é qualquer dificuldade que não bate com uma predefinição (ou foi marcada assim).
	const int32 Preset = Data.Difficulty.Find(Options.Difficulty.Id);
	const bool bCustom = Preset == INDEX_NONE || !Data.Difficulty.Presets[Preset].SameValues(Options.Difficulty);
	const FText Difficulty = bCustom ? LOCTEXT("Personalizado", "Personalizado")
		: QuadraText::Name(TEXT("dificuldades"), Options.Difficulty.Id, Data.Difficulty.Presets[Preset].Name);
	const FText Mode = Options.Sandbox.bEnabled ? LOCTEXT("ModoSandbox", "sandbox") : LOCTEXT("ModoCarreira", "carreira");
	const FText Name = Options.CityName.IsEmpty() ? FText::GetEmpty() : FText::Format(LOCTEXT("NomeDaCidade", "{0}: "), FText::AsCultureInvariant(Options.CityName));
	return FText::Format(LOCTEXT("ResumoMundo", "{0}dificuldade {1}, modo {2}, semente {3}"), Name, Difficulty, Mode, FText::AsCultureInvariant(FString::FromInt(Options.Seed)));
}

TSharedRef<SWidget> SQuadraMenus::MakeGameOver()
{
	const FQuadraUi& U = *Ui;
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		U.Panel(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[U.Caption(LOCTEXT("FimDeJogo", "Fim de jogo"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S3)
			[
				SNew(STextBlock)
				.Text_Lambda([this]()
				{
					const bool bCoup = City.IsValid() && City->IsReady() && City->GetSim().GetPolitics().GetGameOver() == EGameOver::Coup;
					return bCoup ? LOCTEXT("GolpeTitulo", "Golpe militar") : LOCTEXT("RevoltaTitulo", "A cidade se revoltou");
				})
				.Font(U.Font(true, U.TitleSize))
				.ColorAndOpacity(FSlateColor(U.Text))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S3)
			[
				U.TextBlock(TAttribute<FText>::CreateLambda([this]()
				{
					const bool bCoup = City.IsValid() && City->IsReady() && City->GetSim().GetPolitics().GetGameOver() == EGameOver::Coup;
					return bCoup
						? LOCTEXT("GolpeTexto", "O exército, sem pagamento, tomou o governo. A cidade não é mais sua.")
						: LOCTEXT("RevoltaTexto", "Depois dos protestos e da greve, a população derrubou o governo. A cidade não é mais sua.");
				}), U.FontSize, false, FSlateColor(U.Text), 520.f)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S3)[U.Rule()]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("CidadeNova", "Cidade nova"), [this]() { if (City.IsValid()) { City->StartNewFromMenu(); } }, true)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("Carregar", "Carregar"), [this]() { if (City.IsValid()) { City->OpenMenu(EQuadraMenu::Load); } }, false)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("MenuPrincipal", "Sair para o menu"), [this]() { if (City.IsValid()) { City->OpenMenu(EQuadraMenu::Main); } }, false)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("SairDoJogo", "Sair do jogo"), [this]() { Quit(); }, false, TEXT("sair"))],
			FMargin(FQuadraUi::S6, FQuadraUi::S5))
	];
}

TSharedRef<SWidget> SQuadraMenus::Footer(TFunction<void()> OnReset)
{
	const FQuadraUi& U = *Ui;
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	if (OnReset)
	{
		Row->AddSlot().FillWidth(1.f).HAlign(HAlign_Left)[U.Button(LOCTEXT("Restaurar", "Restaurar o padrão desta aba"), OnReset, nullptr, EQuadraButton::Quiet)];
	}
	else
	{
		Row->AddSlot().FillWidth(1.f);
	}
	Row->AddSlot().AutoWidth()[U.Button(LOCTEXT("Voltar", "Voltar  Esc"), [this]() { if (City.IsValid()) { City->BackFromMenu(); } }, nullptr, EQuadraButton::Normal, true, 120.f)];
	return Row;
}

TSharedRef<SWidget> SQuadraMenus::MakeSettings()
{
	const FQuadraUi& U = *Ui;
	TSharedRef<SHorizontalBox> Tabs = SNew(SHorizontalBox);
	for (int32 i = 0; i < static_cast<int32>(EQuadraSettingsTab::Count); ++i)
	{
		const EQuadraSettingsTab ThisTab = static_cast<EQuadraSettingsTab>(i);
		Tabs->AddSlot().AutoWidth().Padding(i > 0 ? FQuadraUi::S1 : 0.f, 0.f, 0.f, 0.f)
		[
			U.Button(TabName(ThisTab), [this, ThisTab]() { CancelCapture(); SetTab(ThisTab); },
				[this, ThisTab]() { return GetTab() == ThisTab; }, EQuadraButton::Normal, true, 104.f)
		];
	}
	auto Reset = [this]()
	{
		if (!City.IsValid() || !City->IsReady())
		{
			return;
		}
		const FQuadraUserSettings& Defaults = City->GetUserDefaults();
		const EQuadraSettingsTab Tab = GetTab();
		switch (Tab)
		{
		case EQuadraSettingsTab::Video:
			City->GetGraphics().ResetToDefaults();
			break;
		case EQuadraSettingsTab::Audio:
			ChangeSettings([&Defaults](FQuadraUserSettings& S) { FMemory::Memcpy(S.Volume, Defaults.Volume, sizeof(S.Volume)); });
			break;
		case EQuadraSettingsTab::Language:
			ChangeSettings([](FQuadraUserSettings& S) { S.Language.Reset(); });
			break;
		case EQuadraSettingsTab::Camera:
			ChangeSettings([&Defaults](FQuadraUserSettings& S) { S.PanSpeed = Defaults.PanSpeed; S.RotateSpeed = Defaults.RotateSpeed; S.ZoomSpeed = Defaults.ZoomSpeed; });
			break;
		default:
			ChangeSettings([](FQuadraUserSettings& S) { S.KeyOverrides.Reset(); });
			break;
		}
		ShowMessage(FText::Format(LOCTEXT("PadraoRestaurado", "{0}: padrão restaurado"), TabName(Tab)), true);
	};
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		SNew(SBox).WidthOverride(SettingsWidth)
		[
			U.Panel(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[U.Caption(LOCTEXT("GravadoAoMudar", "Gravado ao mudar"))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S3)[U.Title(LOCTEXT("Configuracoes", "Configurações"))]
				+ SVerticalBox::Slot().AutoHeight()[Tabs]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S3)[U.Rule()]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox).MinDesiredHeight(ListHeight)
					[
						SNew(SWidgetSwitcher)
						.WidgetIndex_Lambda([this]() { return static_cast<int32>(GetTab()); })
						+ SWidgetSwitcher::Slot()[City.IsValid() && City->IsReady() ? U.GraphicsRows(SettingsLabelWidth, SettingsValueWidth) : SNullWidget::NullWidget]
						+ SWidgetSwitcher::Slot()[MakeAudioTab()]
						+ SWidgetSwitcher::Slot()[MakeLanguageTab()]
						+ SWidgetSwitcher::Slot()[MakeCameraTab()]
						+ SWidgetSwitcher::Slot()[MakeKeysTab()]
					]
				]
				+ SVerticalBox::Slot().AutoHeight()[MessageLine()]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S3, 0.f, 0.f)[Footer(Reset)],
				FMargin(FQuadraUi::S5, FQuadraUi::S4))
		]
	];
}

TSharedRef<SWidget> SQuadraMenus::MakeAudioTab()
{
	const FQuadraUi& U = *Ui;
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	for (int32 i = 0; i < QuadraVolumeCount; ++i)
	{
		Rows->AddSlot().AutoHeight().Padding(0.f, i > 0 ? FQuadraUi::S2 : 0.f, 0.f, 0.f)
		[
			U.StepperRow(FQuadraUserSettings::VolumeName(static_cast<EQuadraVolume>(i)),
				[this, i]() { return City.IsValid() ? QuadraFormat::Percent(City->GetUserSettings().Volume[i]) : FText::GetEmpty(); },
				[this, i](int32 Delta) { ChangeSettings([i, Delta](FQuadraUserSettings& S) { S.Volume[i] = FMath::Clamp(FMath::RoundToFloat((S.Volume[i] + Delta * VolumeStep) / VolumeStep) * VolumeStep, 0.f, 1.f); }); },
				nullptr, SettingsLabelWidth, 120.f)
		];
	}
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S4, 0.f, 0.f)
	[
		U.TextBlock(LOCTEXT("AjudaVolume", "Cada grupo é multiplicado pelo volume geral. Interface: cliques e recusas. Efeitos: construir, demolir e marcos. A música chega numa próxima versão."),
			U.SmallSize, false, FSlateColor(U.Dim), SettingsWidth - FQuadraUi::S6 * 2.f)
	];
	return Rows;
}

TSharedRef<SWidget> SQuadraMenus::MakeLanguageTab()
{
	const FQuadraUi& U = *Ui;
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	// Primeiro "o do Windows", depois os dez, cada um escrito na própria língua (quem não lê o idioma atual acha o seu).
	TArray<FString> Choices = { FString() };
	Choices.Append(FQuadraUserSettings::Languages());
	TSharedRef<SHorizontalBox> Columns = SNew(SHorizontalBox);
	TSharedPtr<SVerticalBox> Column;
	for (int32 i = 0; i < Choices.Num(); ++i)
	{
		if (i % 6 == 0)
		{
			Columns->AddSlot().AutoWidth().Padding(i > 0 ? FQuadraUi::S3 : 0.f, 0.f, 0.f, 0.f)[SAssignNew(Column, SVerticalBox)];
		}
		const FString Culture = Choices[i];
		const FText Label = Culture.IsEmpty()
			? FText::Format(LOCTEXT("DoWindows", "O do Windows ({0})"), FQuadraUserSettings::LanguageNativeName(FQuadraUserSettings::ResolveLanguage(FString())))
			: FQuadraUserSettings::LanguageNativeName(Culture);
		Column->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S1 * 0.5f)
		[
			U.Button(Label, [this, Culture]() { ChangeSettings([Culture](FQuadraUserSettings& S) { S.Language = Culture; }); },
				[this, Culture]() { return City.IsValid() && City->GetUserSettings().Language == Culture; }, EQuadraButton::Normal, true, 300.f)
		];
	}
	Rows->AddSlot().AutoHeight()[Columns];
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S4, 0.f, 0.f)
	[
		U.TextBlock(LOCTEXT("AjudaIdioma", "A tradução para outros idiomas foi feita sem revisão de quem fala a língua; pode ter erro de tom."),
			U.SmallSize, false, FSlateColor(U.Dim), SettingsWidth - FQuadraUi::S6 * 2.f)
	];
	return Rows;
}

TSharedRef<SWidget> SQuadraMenus::MakeCameraTab()
{
	const FQuadraUi& U = *Ui;
	struct FField { FText Name; float FQuadraUserSettings::* Member; };
	const FField Fields[] = {
		{ LOCTEXT("CameraMovimento", "Velocidade de movimento"), &FQuadraUserSettings::PanSpeed },
		{ LOCTEXT("CameraGiro", "Velocidade de giro e inclinação"), &FQuadraUserSettings::RotateSpeed },
		{ LOCTEXT("CameraZoom", "Passo do zoom"), &FQuadraUserSettings::ZoomSpeed },
	};
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	for (int32 i = 0; i < UE_ARRAY_COUNT(Fields); ++i)
	{
		const FField Field = Fields[i];
		Rows->AddSlot().AutoHeight().Padding(0.f, i > 0 ? FQuadraUi::S2 : 0.f, 0.f, 0.f)
		[
			U.StepperRow(Field.Name,
				[this, Field]()
				{
					FNumberFormattingOptions Options;
					Options.MinimumFractionalDigits = 2;
					Options.MaximumFractionalDigits = 2;
					return City.IsValid() ? FText::Format(LOCTEXT("Multiplicador", "{0}x"), FText::AsNumber(City->GetUserSettings().*Field.Member, &Options)) : FText::GetEmpty();
				},
				[this, Field](int32 Delta) { ChangeSettings([Field, Delta](FQuadraUserSettings& S) { S.*Field.Member = FMath::Clamp(S.*Field.Member + Delta * CameraStep, CameraMin, CameraMax); }); },
				nullptr, SettingsLabelWidth, 120.f)
		];
	}
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S4, 0.f, 0.f)
	[
		U.TextBlock(LOCTEXT("AjudaCamera", "1x é a velocidade padrão. Para inclinar a câmera, segure o botão do meio e arraste para cima ou para baixo, ou use Page Up e Page Down."),
			U.SmallSize, false, FSlateColor(U.Dim), SettingsWidth - FQuadraUi::S6 * 2.f)
	];
	return Rows;
}

TSharedRef<SWidget> SQuadraMenus::MakeKeysTab()
{
	const FQuadraUi& U = *Ui;
	TSharedRef<SScrollBox> Scroll = SAssignNew(KeysScroll, SScrollBox).ScrollBarStyle(&U.ScrollStyle());
	for (int32 i = 0; i < QuadraActionCount; ++i)
	{
		const EQuadraAction Action = static_cast<EQuadraAction>(i);
		// Esc fica fixo: é ele que cancela a troca e fecha o menu, não dá para perder.
		if (Action == EQuadraAction::Menu)
		{
			continue;
		}
		Scroll->AddSlot().Padding(0.f, FQuadraUi::S1 * 0.5f, FQuadraUi::S3, FQuadraUi::S1 * 0.5f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				U.TextBlock(QuadraActionName(Action), U.SmallSize, false, FSlateColor(U.Text), 270.f)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S2, 0.f)
			[
				SNew(SBox).WidthOverride(220.f)
				[
					SNew(STextBlock)
					.Text_Lambda([this, Action]() { return Capturing == Action ? LOCTEXT("ApertarTecla", "aperte uma tecla (Esc cancela)") : KeysText(Action); })
					.Font(U.Mono(U.LabelSize + 1))
					.ColorAndOpacity_Lambda([this, Action]() { return FSlateColor(Capturing == Action ? Ui->Action : Ui->Dim); })
					.AutoWrapText(true)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				U.Button(LOCTEXT("Trocar", "Trocar"), [this, Action]() { StartCapture(Action); },
					[this, Action]() { return Capturing == Action; }, EQuadraButton::Normal, true, 104.f)
			]
		];
	}
	return SNew(SBox).HeightOverride(ListHeight)[Scroll];
}

TSharedRef<SWidget> SQuadraMenus::MakeLoad()
{
	const FQuadraUi& U = *Ui;
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		SNew(SBox).WidthOverride(SettingsWidth)
		[
			U.Panel(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[U.Caption(FText::AsCultureInvariant(TEXT("Saved/SaveGames")))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S3)[U.Title(LOCTEXT("CarregarCidade", "Carregar cidade"))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S2)[U.Rule()]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox).HeightOverride(ListHeight)
					[
						SNew(SScrollBox).ScrollBarStyle(&U.ScrollStyle())
						+ SScrollBox::Slot()[SAssignNew(LoadList, SVerticalBox)]
					]
				]
				+ SVerticalBox::Slot().AutoHeight()[MessageLine()]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S3, 0.f, 0.f)[Footer(nullptr)],
				FMargin(FQuadraUi::S5, FQuadraUi::S4))
		]
	];
}

TSharedRef<SWidget> SQuadraMenus::MakeSave()
{
	const FQuadraUi& U = *Ui;
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		SNew(SBox).WidthOverride(SettingsWidth)
		[
			U.Panel(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[U.Caption(LOCTEXT("LetrasNumeros", "Letras, números, - e _"))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S3)[U.Title(LOCTEXT("SalvarCidade", "Salvar cidade"))]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, FQuadraUi::S2, 0.f)
					[
						SAssignNew(SaveName, SEditableTextBox)
						.Style(&U.TextBoxStyle())
						.OnTextCommitted_Lambda([this](const FText&, ETextCommit::Type Commit) { if (Commit == ETextCommit::OnEnter) { DoSave(); } })
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						U.Button(TAttribute<FText>::CreateLambda([this]()
						{
							const FString Slot = SaveName.IsValid() ? SaveName->GetText().ToString() : FString();
							const bool bExists = City.IsValid() && City->ListSaves().ContainsByPredicate([&Slot](const FQuadraSaveInfo& Info) { return Info.Slot == Slot; });
							return bExists ? LOCTEXT("Substituir", "Substituir") : LOCTEXT("Salvar", "Salvar");
						}), [this]() { DoSave(); }, nullptr, EQuadraButton::Primary, true, 140.f)
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S4, 0.f, FQuadraUi::S2)[U.Caption(LOCTEXT("SavesExistentes", "Saves que já existem (clique para usar o nome)"))]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox).HeightOverride(ListHeight * 0.7f)
					[
						SNew(SScrollBox).ScrollBarStyle(&U.ScrollStyle())
						+ SScrollBox::Slot()[SAssignNew(SaveList, SVerticalBox)]
					]
				]
				+ SVerticalBox::Slot().AutoHeight()[MessageLine()]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S3, 0.f, 0.f)[Footer(nullptr)],
				FMargin(FQuadraUi::S5, FQuadraUi::S4))
		]
	];
}

void SQuadraMenus::RefreshSaves()
{
	if (!City.IsValid() || !LoadList.IsValid() || !SaveList.IsValid() || !City->IsReady())
	{
		return;
	}
	const FQuadraUi& U = *Ui;
	LoadList->ClearChildren();
	SaveList->ClearChildren();
	const TArray<FQuadraSaveInfo> Saves = City->ListSaves();
	SaveRows = Saves.Num();
	const FString& Currency = City->GetSim().GetData().General.Currency;
	if (Saves.Num() == 0)
	{
		LoadList->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S2)[U.TextBlock(LOCTEXT("NenhumSave", "Nenhum save ainda. Salve pela pausa (Esc, depois Salvar)."), U.SmallSize, false, FSlateColor(U.Dim))];
		SaveList->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S2)[U.TextBlock(LOCTEXT("NenhumAinda", "Nenhum ainda."), U.SmallSize, false, FSlateColor(U.Dim))];
		return;
	}
	for (int32 i = 0; i < Saves.Num(); ++i)
	{
		const FQuadraSaveInfo& Info = Saves[i];
		const FText Details = Info.bReadable
			? FText::Format(LOCTEXT("DetalheSave", "{0} · {1} · v{2} · salvo {3}"), Info.CityDate, QuadraFormat::Money(Info.Money, Currency),
				FText::AsCultureInvariant(Info.GameVersion), QuadraFormat::FileTime(Info.Modified))
			: LOCTEXT("SaveQuebrado", "arquivo não abre (cortado ou de outro jogo)");
		const FString Slot = Info.Slot;
		if (i > 0)
		{
			LoadList->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S2)[U.Rule()];
		}
		LoadList->AddSlot().AutoHeight().Padding(0.f, 0.f, FQuadraUi::S3, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(FText::AsCultureInvariant(Slot), U.FontSize, true, FSlateColor(U.Text))]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(Details).Font(U.Mono(U.LabelSize)).ColorAndOpacity(FSlateColor(Info.bReadable ? U.Label : U.Error)).AutoWrapText(true)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S2, 0.f)
			[
				U.Button(TAttribute<FText>::CreateLambda([this, Slot]()
				{
					const bool bArmed = ArmedConfirm == TEXT("apagar:") + Slot && FPlatformTime::Seconds() < ArmedUntil;
					return bArmed ? LOCTEXT("ApagarMesmo", "Apagar mesmo?") : LOCTEXT("Apagar", "Apagar");
				}), [this, Slot]()
				{
					if (!Confirm(TEXT("apagar:") + Slot) || !City.IsValid())
					{
						return;
					}
					FText Result;
					const bool bOk = City->DeleteSave(Slot, Result);
					ShowMessage(Result, bOk);
					RefreshSaves();
				}, nullptr, EQuadraButton::Quiet)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				U.Button(LOCTEXT("Carregar", "Carregar"), [this, Slot]()
				{
					FText Result;
					if (City.IsValid() && !City->LoadFromMenu(Slot, Result))
					{
						ShowMessage(FText::Format(LOCTEXT("NaoCarregou", "Não carregou {0}: {1}"), FText::AsCultureInvariant(Slot), Result), false);
					}
				}, nullptr, EQuadraButton::Normal, Info.bReadable, 120.f)
			]
		];
		SaveList->AddSlot().AutoHeight().Padding(0.f, 0.f, FQuadraUi::S3, FQuadraUi::S1)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				U.Button(FText::AsCultureInvariant(Slot), [this, Slot]() { if (SaveName.IsValid()) { SaveName->SetText(FText::AsCultureInvariant(Slot)); } }, nullptr, EQuadraButton::Quiet)
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(FQuadraUi::S2, 0.f, 0.f, 0.f)
			[
				SNew(STextBlock).Text(Details).Font(U.Mono(U.LabelSize)).ColorAndOpacity(FSlateColor(U.Label)).AutoWrapText(true)
			]
		];
	}
}

// ---------------------------------------------------------------- ações

void SQuadraMenus::ShowMessage(const FText& Text, bool bOk)
{
	Message = Text;
	bMessageOk = bOk;
	MessageUntil = FPlatformTime::Seconds() + MessageSeconds;
	if (!bOk && City.IsValid())
	{
		City->PlaySound(EQuadraSound::Refused);
	}
}

bool SQuadraMenus::Confirm(const FString& Id)
{
	const double Now = FPlatformTime::Seconds();
	if (ArmedConfirm == Id && Now < ArmedUntil)
	{
		ArmedConfirm.Reset();
		return true;
	}
	ArmedConfirm = Id;
	ArmedUntil = Now + ConfirmSeconds;
	return false;
}

void SQuadraMenus::DoSave()
{
	if (!City.IsValid() || !SaveName.IsValid())
	{
		return;
	}
	const FString Slot = SaveName->GetText().ToString().TrimStartAndEnd();
	FText Result;
	const bool bOk = City->SaveFromMenu(Slot, Result);
	ShowMessage(bOk ? FText::Format(LOCTEXT("SalvoComo", "Salvo como {0}"), FText::AsCultureInvariant(Slot)) : FText::Format(LOCTEXT("NaoSalvou", "Não salvou: {0}"), Result), bOk);
	if (bOk)
	{
		RefreshSaves();
	}
}

void SQuadraMenus::Quit()
{
	if (City.IsValid() && City->GetWorld())
	{
		UKismetSystemLibrary::QuitGame(City->GetWorld(), nullptr, EQuitPreference::Quit, false);
	}
}

void SQuadraMenus::ChangeSettings(TFunction<void(FQuadraUserSettings&)> Edit)
{
	if (!City.IsValid())
	{
		return;
	}
	FQuadraUserSettings Settings = City->GetUserSettings();
	Edit(Settings);
	City->SetUserSettings(Settings);
}

FText SQuadraMenus::KeysText(EQuadraAction Action) const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	TArray<FText> Names;
	for (const FKey& Key : City->GetInputConfig().Keys[static_cast<int32>(Action)])
	{
		Names.Add(KeyName(Key));
	}
	return FText::Join(FText::AsCultureInvariant(TEXT(", ")), Names);
}

void SQuadraMenus::StartCapture(EQuadraAction Action)
{
	Capturing = Action;
	if (KeysScroll.IsValid())
	{
		KeysScroll->SetConsumeMouseWheel(EConsumeMouseWheel::Never);
	}
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetKeyboardFocus(SharedThis(this), EFocusCause::SetDirectly);
	}
}

void SQuadraMenus::CancelCapture()
{
	if (Capturing == EQuadraAction::Count)
	{
		return;
	}
	Capturing = EQuadraAction::Count;
	if (KeysScroll.IsValid())
	{
		KeysScroll->SetConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible);
	}
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
}

void SQuadraMenus::FinishCapture(const FKey& Key)
{
	const EQuadraAction Action = Capturing;
	CancelCapture();
	if (Action == EQuadraAction::Count || !City.IsValid() || !City->IsReady())
	{
		return;
	}
	const FString Id = QuadraActionId(Action);
	ChangeSettings([&Id, &Key](FQuadraUserSettings& S) { S.KeyOverrides.Add(Id, { Key }); });
	// A troca vale mesmo repetida (às vezes é de propósito), mas o jogador fica sabendo.
	TArray<FText> Others;
	const FQuadraInputConfig Input = City->GetInputConfig();
	for (int32 i = 0; i < QuadraActionCount; ++i)
	{
		if (i != static_cast<int32>(Action) && Input.Keys[i].Contains(Key))
		{
			Others.Add(QuadraActionName(static_cast<EQuadraAction>(i)));
		}
	}
	ShowMessage(Others.Num() > 0
		? FText::Format(LOCTEXT("TeclaRepetida", "{0} agora é {1}, que também faz: {2}"), QuadraActionName(Action), KeyName(Key), FText::Join(FText::AsCultureInvariant(TEXT(", ")), Others))
		: FText::Format(LOCTEXT("TeclaNova", "{0} agora é {1}"), QuadraActionName(Action), KeyName(Key)), Others.Num() == 0);
}

void SQuadraMenus::SimulateRebind(EQuadraAction Action, const FKey& Key)
{
	Capturing = Action;
	FinishCapture(Key);
}

FReply SQuadraMenus::OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (Capturing == EQuadraAction::Count)
	{
		return FReply::Unhandled();
	}
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		CancelCapture();
	}
	else
	{
		FinishCapture(InKeyEvent.GetKey());
	}
	return FReply::Handled();
}

FReply SQuadraMenus::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape && City.IsValid() && City->IsMenuOpen())
	{
		City->BackFromMenu();
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SQuadraMenus::OnPreviewMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (Capturing == EQuadraAction::Count)
	{
		return FReply::Unhandled();
	}
	const FKey Button = MouseEvent.GetEffectingButton();
	// Clique esquerdo fora da linha de Confirmar cancela (é como o jogador clica em outra coisa).
	if (Button == EKeys::LeftMouseButton && Capturing != EQuadraAction::Confirm)
	{
		CancelCapture();
		return FReply::Unhandled();
	}
	FinishCapture(Button);
	return FReply::Handled();
}

FReply SQuadraMenus::OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (Capturing == EQuadraAction::Count)
	{
		return FReply::Unhandled();
	}
	FinishCapture(MouseEvent.GetWheelDelta() > 0.f ? EKeys::MouseScrollUp : EKeys::MouseScrollDown);
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
