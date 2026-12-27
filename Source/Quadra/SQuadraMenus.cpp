#include "SQuadraMenus.h"
#include "QuadraFormat.h"
#include "QuadraText.h"
#include "QuadraWorldPreview.h"
#include "HAL/PlatformApplicationMisc.h"
#include "QuadraNavigator.h"
#include "QuadraUi.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SConstraintCanvas.h"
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
	constexpr float MenuButtonWidth = 380.f;
	/** Largest size of the wide screens; smaller views get what fits. */
	constexpr float WideWidth = 1400.f;
	constexpr float WideHeight = 900.f;
	/** A list with two saves does not need the whole height. */
	constexpr float ShortHeight = 420.f;
	constexpr float TabsWidth = 230.f;
	constexpr double MessageSeconds = 6.0;
	constexpr double ConfirmSeconds = 4.0;
	constexpr float VolumeStep = 0.05f;
	constexpr float CameraStep = 0.25f;
	constexpr float CameraMin = 0.25f;
	constexpr float CameraMax = 3.f;
	constexpr float SizeStep = 0.1f;
	constexpr float SettingsValueWidth = 300.f;
	/** Name on the left up to the edge, and text that wraps at the width it gets. */
	constexpr float MenuFill = 0.f;
	constexpr float MenuWrap = -1.f;

	/** The menu picture (Ferramentas/render_menu_models.py). On a narrower screen it is cut mostly on the right. */
	const FVector2D ArtSize(3440.0, 1440.0);
	constexpr double ArtCutLeft = 0.35;

	/** One option of the main menu: the block of the scale model it lives in. */
	struct FBlock
	{
		const TCHAR* Art;
		/** Where the bottom middle of the label goes, 0 to 1 of the picture: the front edge of the block. */
		FVector2D Label;
	};
	const FBlock Blocks[] = {
		{ TEXT("menu-continue"), FVector2D(0.4094, 0.7829) },
		{ TEXT("menu-new"), FVector2D(0.6391, 0.9397) },
		{ TEXT("menu-load"), FVector2D(0.7111, 0.5909) },
		{ TEXT("menu-settings"), FVector2D(0.4947, 0.4602) },
	};

	/** Where the picture lands so that it covers the view without distorting: X, Y, width, height. */
	FMargin ArtRect(const FVector2D& View)
	{
		const double Scale = FMath::Max(View.X / ArtSize.X, View.Y / ArtSize.Y);
		const FVector2D Size = ArtSize * Scale;
		return FMargin((View.X - Size.X) * ArtCutLeft, (View.Y - Size.Y) * 0.5, Size.X, Size.Y);
	}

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
		case EQuadraMenu::NewWorld: return 6;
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
		case EQuadraSettingsTab::Game: return LOCTEXT("AbaJogo", "Jogo");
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

	const TSharedRef<SWidget> Screens[] = { MakeMain(), MakePause(), MakeSettings(), MakeLoad(), MakeSave(), MakeGameOver(), MakeNewWorld() };
	const TSharedRef<SWidgetSwitcher> Switcher = SNew(SWidgetSwitcher).WidgetIndex_Lambda([this]() { return City.IsValid() ? MenuIndex(City->GetMenu()) : 1; });
	for (const TSharedRef<SWidget>& Screen : Screens)
	{
		// One layer each, so the focus of keyboard and controller comes back to where it was on every screen.
		const TSharedRef<SBox> Layer = SNew(SBox).Visibility(EVisibility::SelfHitTestInvisible)[Screen];
		Layer->AddMetadata(MakeShared<FQuadraLayer>(FQuadraNavigator::MenuPriority));
		Switcher->AddSlot()[Layer];
	}

	ChildSlot
	[
		SNew(SOverlay)
		.Visibility_Lambda([this]() { return City.IsValid() && City->IsReady() && City->IsMenuOpen() ? EVisibility::Visible : EVisibility::Collapsed; })
		// Véu sobre a cidade: segura o clique para nada passar para o mapa. Antes de a partida começar, quem cobre é a maquete.
		+ SOverlay::Slot()
		[
			SNew(SImage).Image(U.Solid()).ColorAndOpacity_Lambda([this]() { return FSlateColor(IsModelShown() ? Ui->Paper.CopyWithNewOpacity(1.f) : Ui->Veil); })
		]
		+ SOverlay::Slot()
		[
			SNew(SConstraintCanvas)
			.Visibility_Lambda([this]() { return IsModelShown() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			+ SConstraintCanvas::Slot().Anchors(FAnchors(0.f, 0.f)).Alignment(FVector2D::ZeroVector).Offset_Lambda([this]() { return ArtRect(ViewSize); })
			[
				SNew(SImage).Image_Lambda([this]() { return Ui->Art(ShownArt()); })
			]
		]
		+ SOverlay::Slot()[Switcher]
	];
	// Refeito no meio de um menu (troca de idioma): a lista de saves precisa aparecer já cheia.
	LastMenu = City.IsValid() ? City->GetMenu() : EQuadraMenu::None;
	if (LastMenu != EQuadraMenu::None)
	{
		RefreshSaves();
	}
}

SQuadraMenus::~SQuadraMenus()
{
	HideWorld(false);
}

bool SQuadraMenus::IsModelShown() const
{
	if (!City.IsValid())
	{
		return false;
	}
	const EQuadraMenu Menu = City->GetMenu();
	return Menu == EQuadraMenu::Main || Menu == EQuadraMenu::NewWorld
		|| (!City->HasSessionStarted() && (Menu == EQuadraMenu::Settings || Menu == EQuadraMenu::Load));
}

FString SQuadraMenus::ShownArt() const
{
	const EQuadraMenu Menu = City.IsValid() ? City->GetMenu() : EQuadraMenu::Main;
	int32 Shown = Menu == EQuadraMenu::NewWorld ? 1 : Menu == EQuadraMenu::Load ? 2 : Menu == EQuadraMenu::Settings ? 3 : INDEX_NONE;
	if (Menu == EQuadraMenu::Main)
	{
		// The block under the mouse or the focus gets its colours; with neither, the main action has them.
		Shown = HasSomethingToContinue() ? 0 : 1;
		for (int32 i = 0; i < UE_ARRAY_COUNT(MainButtons); ++i)
		{
			const TSharedPtr<SButton>& B = MainButtons[i];
			if (B.IsValid() && (B->IsHovered() || Ui->GetNavigator()->IsFocused(B.Get())))
			{
				Shown = i;
			}
		}
	}
	return Shown == INDEX_NONE ? FString(TEXT("menu")) : FString(Blocks[Shown].Art);
}

bool SQuadraMenus::HasSomethingToContinue() const
{
	return City.IsValid() && (City->HasSessionStarted() || !LatestSave.Slot.IsEmpty());
}

void SQuadraMenus::HideWorld(bool bHide)
{
	// The scale model covers everything: drawing the city behind it would only heat the graphics card.
	if (UGameViewportClient* Viewport = City.IsValid() && City->GetWorld() ? City->GetWorld()->GetGameViewport() : nullptr)
	{
		if (bHide != bWorldHidden)
		{
			Viewport->bDisableWorldRendering = bHide;
			bWorldHidden = bHide;
		}
	}
}

bool SQuadraMenus::StepTab(int32 Delta)
{
	if (!City.IsValid() || City->GetMenu() != EQuadraMenu::Settings)
	{
		return false;
	}
	const int32 Count = static_cast<int32>(EQuadraSettingsTab::Count);
	SetTab(static_cast<EQuadraSettingsTab>((static_cast<int32>(GetTab()) + Delta + Count) % Count));
	return true;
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
	ViewSize = FVector2D(AllottedGeometry.GetLocalSize());
	const EQuadraMenu Now = City.IsValid() ? City->GetMenu() : EQuadraMenu::None;
	HideWorld(IsModelShown());
	// The pictures are read from the disk one per frame while the first one is already up, so the first hover does not stall.
	if (Now == EQuadraMenu::Main && ArtLoaded < UE_ARRAY_COUNT(Blocks) && Ui->Art(Blocks[ArtLoaded].Art))
	{
		++ArtLoaded;
	}
	// As caixas de nome e semente seguem o rascunho (troca de idioma refaz a tela; a do outro formato fica igual).
	if (Now == EQuadraMenu::NewWorld)
	{
		RefreshWorldBoxes();
	}
	if (Now == LastMenu)
	{
		return;
	}
	CancelCapture();
	ArmedConfirm.Reset();
	MessageUntil = 0.0;
	if (Now != EQuadraMenu::None)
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
		.Font(Ui->Font(true, Ui->FontSize))
		.ColorAndOpacity_Lambda([this]() { return FSlateColor(bMessageOk ? Ui->Success : Ui->Error); })
		.AutoWrapText(true)
	];
}

TSharedRef<SWidget> SQuadraMenus::BlockLabel(int32 Block, const FText& Label, const TAttribute<FText>& Detail, bool bBig, TFunction<void()> OnClick)
{
	const FQuadraUi& U = *Ui;
	const EQuadraButton Kind = bBig ? EQuadraButton::Primary : EQuadraButton::Normal;
	const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(Label, bBig ? U.TitleSize * 1.37f : U.BigSize, true, U.PieceInk(nullptr, nullptr, Kind))];
	if (bBig)
	{
		Lines->AddSlot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f)
		[
			SNew(STextBlock).Text(Detail).Font(U.Font(false, U.FontSize)).ColorAndOpacity(U.PieceInk(nullptr, nullptr, Kind, true, true))
			.Visibility_Lambda([Detail]() { return Detail.Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		];
	}
	FQuadraPieceButton Args;
	Args.Content = Lines;
	Args.OnClick = MoveTemp(OnClick);
	Args.Kind = Kind;
	Args.bShadow = true;
	Args.bPreferred = bBig;
	Args.HAlign = HAlign_Left;
	Args.Padding = bBig ? FMargin(26.f, 14.f, 26.f, 16.f) : FMargin(22.f, 11.f);
	Args.OutButton = &MainButtons[Block];
	return U.PieceButton(MoveTemp(Args));
}

TSharedRef<SWidget> SQuadraMenus::MakeMain()
{
	const FQuadraUi& U = *Ui;
	// A maquete é o menu: cada opção é um quarteirão, e o nome dela fica preso na beira da frente dele.
	const TSharedRef<SConstraintCanvas> Canvas = SNew(SConstraintCanvas).Visibility(EVisibility::SelfHitTestInvisible);
	auto Place = [this, &Canvas](int32 Block, TFunction<bool()> Shown, const TSharedRef<SWidget>& Label)
	{
		constexpr float AboveEdge = 14.f;
		Canvas->AddSlot().Anchors(FAnchors(0.f, 0.f)).AutoSize(true).Alignment(FVector2D(0.5, 1.0))
			.Offset(TAttribute<FMargin>::CreateLambda([this, Block, AboveEdge]()
			{
				const FMargin Art = ArtRect(ViewSize);
				return FMargin(Art.Left + Blocks[Block].Label.X * Art.Right, Art.Top + Blocks[Block].Label.Y * Art.Bottom - AboveEdge, 0.f, 0.f);
			}))
			[
				SNew(SBox).Visibility_Lambda([Shown]() { return !Shown || Shown() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })[Label]
			];
	};
	auto Open = [this](EQuadraMenu Menu) { return [this, Menu]() { if (City.IsValid()) { City->OpenMenu(Menu); } }; };
	// Cidade nova abre a criação do mundo (12.0); com partida em andamento, quem pede o segundo clique é o Começar de lá.
	auto New = [this]() { if (City.IsValid()) { City->OpenWorldCreation(); } };
	Place(3, nullptr, BlockLabel(3, LOCTEXT("Configuracoes", "Configurações"), FText::GetEmpty(), false, Open(EQuadraMenu::Settings)));
	Place(2, nullptr, BlockLabel(2, LOCTEXT("Carregar", "Carregar"), FText::GetEmpty(), false, Open(EQuadraMenu::Load)));
	Place(1, nullptr, SNew(SWidgetSwitcher)
		.WidgetIndex_Lambda([this]() { return HasSomethingToContinue() ? 1 : 0; })
		+ SWidgetSwitcher::Slot()[BlockLabel(1, LOCTEXT("CidadeNova", "Cidade nova"), LOCTEXT("Subtitulo", "Construa a sua cidade, quadra por quadra."), true, New)]
		+ SWidgetSwitcher::Slot()[BlockLabel(1, LOCTEXT("CidadeNova", "Cidade nova"), FText::GetEmpty(), false, New)]);
	Place(0, [this]() { return HasSomethingToContinue(); }, BlockLabel(0, LOCTEXT("Continuar", "Continuar"),
		TAttribute<FText>::CreateLambda([this]() { return ContinueDetail(); }), true, [this]()
		{
			if (!City.IsValid())
			{
				return;
			}
			if (City->HasSessionStarted())
			{
				City->CloseMenu();
				return;
			}
			// Antes de a partida começar, continuar é voltar para a última cidade salva.
			FText Result;
			const FString Slot = LatestSave.Slot;
			if (!City->LoadFromMenu(Slot, Result))
			{
				ShowMessage(FText::Format(LOCTEXT("NaoCarregou", "Não carregou {0}: {1}"), FText::AsCultureInvariant(Slot), Result), false);
			}
		}));

	FQuadraPieceButton QuitArgs;
	QuitArgs.Content = U.TextBlock(LOCTEXT("SairDoJogo", "Sair do jogo"), U.FontSize, false, U.PieceInk(nullptr));
	QuitArgs.OnClick = [this]() { Quit(); };
	QuitArgs.bShadow = true;
	QuitArgs.Padding = FMargin(20.f, 5.f);
	return SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot()[Canvas]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(FQuadraUi::S6)[U.PieceButton(MoveTemp(QuitArgs))]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(FQuadraUi::S6)
		[
			SNew(SBox).MaxDesiredWidth(760.f)
			.Visibility_Lambda([this]() { return FPlatformTime::Seconds() < MessageUntil ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				U.Panel(MessageLine())
			]
		];
}

FText SQuadraMenus::ContinueDetail() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FText::GetEmpty();
	}
	const FCitySimulation& Sim = City->GetSim();
	if (!City->HasSessionStarted())
	{
		return LatestSave.Slot.IsEmpty() ? FText::GetEmpty() : FText::Format(LOCTEXT("DetalheUltimoSave", "{0}, {1}, {2}"), FText::AsCultureInvariant(LatestSave.Slot),
			LatestSave.CityDate, QuadraFormat::Money(LatestSave.Money, Sim.GetData().General.Currency));
	}
	const FText People = FText::Format(LOCTEXT("Moradores", "{0} moradores"), QuadraFormat::Integer(Sim.GetPopulation()));
	const FString& Name = Sim.GetOptions().CityName;
	return FText::Format(LOCTEXT("DetalheUltimoSave", "{0}, {1}, {2}"), Name.IsEmpty() ? LOCTEXT("SuaCidade", "Sua cidade") : FText::AsCultureInvariant(Name), People,
		QuadraFormat::Date(Sim.GetClock().GetDate()));
}

TSharedRef<SWidget> SQuadraMenus::MakePause()
{
	const FQuadraUi& U = *Ui;
	auto Open = [this](EQuadraMenu Menu) { return [this, Menu]() { if (City.IsValid()) { City->OpenMenu(Menu); } }; };
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		U.Panel(Scroll(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[U.Title(LOCTEXT("Pausa", "Pausa"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, FQuadraUi::S4)
			[
				U.TextBlock(TAttribute<FText>::CreateLambda([this]() { return WorldSummary(); }), U.FontSize, false, FSlateColor(U.Dim), MenuButtonWidth)
			]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("Continuar", "Continuar"), [this]() { if (City.IsValid()) { City->CloseMenu(); } }, true)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("Salvar", "Salvar"), Open(EQuadraMenu::Save), false)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("Carregar", "Carregar"), Open(EQuadraMenu::Load), false)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("Configuracoes", "Configurações"), Open(EQuadraMenu::Settings), false)]
			// Sair fica longe do resto: é o clique que não se quer dar sem querer.
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S5, 0.f, 0.f)[MenuButton(LOCTEXT("MenuPrincipal", "Sair para o menu"), Open(EQuadraMenu::Main), false)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("SairDoJogo", "Sair do jogo"), [this]() { Quit(); }, false, TEXT("sair"))]
			+ SVerticalBox::Slot().AutoHeight()[MessageLine()]),
			FMargin(FQuadraUi::S6, FQuadraUi::S5))
	];
}

TSharedRef<SWidget> SQuadraMenus::Scroll(const TSharedRef<SWidget>& Content)
{
	// Interface muito aumentada ou tela baixa: rola em vez de cortar.
	return SNew(SBox).MaxDesiredHeight_Lambda([this]() { return FOptionalSize(FMath::Max(200.0, ViewSize.Y - 120.0)); })
	[
		SNew(SScrollBox).Style(&Ui->ScrollBoxStyle()).ScrollBarStyle(&Ui->ScrollStyle()).ScrollBarThickness(FVector2D(10.f, 10.f))
		+ SScrollBox::Slot().Padding(0.f, 0.f, 0.f, FQuadraUi::S2)[Content]
	];
}

TSharedRef<SWidget> SQuadraMenus::Wide(const FText& Heading, const TSharedRef<SWidget>& Content, TFunction<void()> OnReset, const TSharedPtr<SWidget>& Action, bool bFixedHeight)
{
	const FQuadraUi& U = *Ui;
	const TSharedRef<SHorizontalBox> Head = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[U.Title(Heading)];
	if (OnReset)
	{
		Head->AddSlot().AutoWidth().Padding(0.f, 0.f, 10.f, 0.f)[U.Button(LOCTEXT("RestaurarAba", "Voltar ao padrão"), MoveTemp(OnReset))];
	}
	Head->AddSlot().AutoWidth()
	[
		U.Button(LOCTEXT("VoltarSo", "Voltar"), [this]() { if (City.IsValid()) { City->BackFromMenu(); } }, nullptr, EQuadraButton::Normal, true, 0.f,
			TAttribute<FText>::CreateLambda([this]() { return Ui->GetNavigator()->IsUsingPad() ? QuadraPadName(EKeys::Gamepad_FaceButton_Right) : FText::AsCultureInvariant(TEXT("Esc")); }))
	];
	if (Action.IsValid())
	{
		Head->AddSlot().AutoWidth().Padding(10.f, 0.f, 0.f, 0.f)[Action.ToSharedRef()];
	}
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		SNew(SBox)
		.WidthOverride_Lambda([this]() { return FOptionalSize(FMath::Min<float>(WideWidth, ViewSize.X - 48.0)); })
		.MinDesiredHeight_Lambda([this, bFixedHeight]() { return FOptionalSize(FMath::Min<float>(bFixedHeight ? WideHeight : ShortHeight, ViewSize.Y - 48.0)); })
		.MaxDesiredHeight_Lambda([this]() { return FOptionalSize(FMath::Min<float>(WideHeight, ViewSize.Y - 48.0)); })
		[
			U.Panel(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Head]
				+ SVerticalBox::Slot().AutoHeight()[MessageLine()]
				+ SVerticalBox::Slot().FillHeight(1.f).Padding(0.f, FQuadraUi::S4, 0.f, 0.f)[Content],
				FMargin(28.f, 20.f))
		]
	];
}

TSharedRef<SWidget> SQuadraMenus::List(const TSharedRef<SWidget>& Rows)
{
	return SNew(SScrollBox).Style(&Ui->ScrollBoxStyle()).ScrollBarStyle(&Ui->ScrollStyle()).ScrollBarThickness(FVector2D(10.f, 10.f))
		+ SScrollBox::Slot().Padding(0.f, FQuadraUi::S1, FQuadraUi::S4, FQuadraUi::S3)[Rows];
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
			// O que a cidade chegou a ser: o fim conta a partida, não só a derrota.
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S4)
			[
				U.TextBlock(TAttribute<FText>::CreateLambda([this]() { return City.IsValid() && City->HasSessionStarted() ? ContinueDetail() : FText::GetEmpty(); }), U.BigSize, true, FSlateColor(U.Text), 520.f)
			]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("CidadeNova", "Cidade nova"), [this]() { if (City.IsValid()) { City->OpenWorldCreation(); } }, true)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("Carregar", "Carregar"), [this]() { if (City.IsValid()) { City->OpenMenu(EQuadraMenu::Load); } }, false)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S4, 0.f, 0.f)[MenuButton(LOCTEXT("MenuPrincipal", "Sair para o menu"), [this]() { if (City.IsValid()) { City->OpenMenu(EQuadraMenu::Main); } }, false)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(LOCTEXT("SairDoJogo", "Sair do jogo"), [this]() { Quit(); }, false, TEXT("sair"))],
			FMargin(FQuadraUi::S6, FQuadraUi::S5))
	];
}

TSharedRef<SWidget> SQuadraMenus::MakeSettings()
{
	const FQuadraUi& U = *Ui;
	TSharedRef<SVerticalBox> Tabs = SNew(SVerticalBox);
	for (int32 i = 0; i < static_cast<int32>(EQuadraSettingsTab::Count); ++i)
	{
		const EQuadraSettingsTab ThisTab = static_cast<EQuadraSettingsTab>(i);
		Tabs->AddSlot().AutoHeight().Padding(0.f, i > 0 ? FQuadraUi::S1 : 0.f, 0.f, 0.f)
		[
			U.Button(TabName(ThisTab), [this, ThisTab]() { CancelCapture(); SetTab(ThisTab); }, [this, ThisTab]() { return GetTab() == ThisTab; })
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
			ChangeSettings([&Defaults](FQuadraUserSettings& S) { S.PanSpeed = Defaults.PanSpeed; S.RotateSpeed = Defaults.RotateSpeed; S.ZoomSpeed = Defaults.ZoomSpeed; S.bInvertTilt = Defaults.bInvertTilt; });
			break;
		case EQuadraSettingsTab::Game:
			ChangeSettings([&Defaults](FQuadraUserSettings& S) 
			{
				S.AutosaveMinutes = Defaults.AutosaveMinutes;
				S.InterfaceSize = Defaults.InterfaceSize;
				S.HudMode = Defaults.HudMode;
				S.bColorBlind = Defaults.bColorBlind;
			});
			break;
		default:
			ChangeSettings([](FQuadraUserSettings& S) { S.KeyOverrides.Reset(); });
			break;
		}
		ShowMessage(FText::Format(LOCTEXT("PadraoRestaurado", "{0}: padrão restaurado"), TabName(Tab)), true);
	};
	return Wide(LOCTEXT("Configuracoes", "Configurações"), SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 40.f, 0.f)[SNew(SBox).WidthOverride(TabsWidth)[List(Tabs)]]
		+ SHorizontalBox::Slot().FillWidth(1.f)
		[
			SNew(SWidgetSwitcher)
			.WidgetIndex_Lambda([this]() { return static_cast<int32>(GetTab()); })
			+ SWidgetSwitcher::Slot()[List(City.IsValid() && City->IsReady() ? U.GraphicsRows(MenuFill, SettingsValueWidth) : SNullWidget::NullWidget)]
			+ SWidgetSwitcher::Slot()[List(MakeAudioTab())]
			+ SWidgetSwitcher::Slot()[List(MakeLanguageTab())]
			+ SWidgetSwitcher::Slot()[List(MakeCameraTab())]
			+ SWidgetSwitcher::Slot()[MakeKeysTab()]
			+ SWidgetSwitcher::Slot()[List(MakeGameTab())]
		], Reset, nullptr, true);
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
				nullptr, MenuFill, 140.f)
		];
	}
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S4, 0.f, 0.f)
	[
		U.TextBlock(LOCTEXT("AjudaVolumeGrupos", "Cada grupo é multiplicado pelo volume geral. Interface: cliques e recusas. Efeitos: construir, demolir e marcos."),
			U.FontSize, false, FSlateColor(U.Dim), MenuWrap)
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
				[this, Culture]() { return City.IsValid() && City->GetUserSettings().Language == Culture; }, EQuadraButton::Normal, true, 340.f)
		];
	}
	Rows->AddSlot().AutoHeight()[Columns];
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S4, 0.f, 0.f)
	[
		U.TextBlock(LOCTEXT("AjudaIdioma", "A tradução para outros idiomas foi feita sem revisão de quem fala a língua; pode ter erro de tom."),
			U.FontSize, false, FSlateColor(U.Dim), MenuWrap)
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
				nullptr, MenuFill, 140.f)
		];
	}
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S2, 0.f, 0.f)
	[
		U.StepperRow(LOCTEXT("CameraInverter", "Inverter a inclinação"),
			[this]() { return City.IsValid() && City->GetUserSettings().bInvertTilt ? LOCTEXT("SimMaiusculo", "Sim") : LOCTEXT("NaoMaiusculo", "Não"); },
			[this](int32 Delta) { ChangeSettings([Delta](FQuadraUserSettings& S) { S.bInvertTilt = Delta > 0; }); }, nullptr, MenuFill, 140.f)
	];
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S4, 0.f, 0.f)
	[
		U.TextBlock(LOCTEXT("AjudaCamera", "1x é a velocidade padrão. Para inclinar a câmera, segure o botão do meio e arraste para cima ou para baixo, ou use Page Up e Page Down."),
			U.FontSize, false, FSlateColor(U.Dim), MenuWrap)
	];
	return Rows;
}

TSharedRef<SWidget> SQuadraMenus::MakeGameTab()
{
	const FQuadraUi& U = *Ui;
	auto Row = [&U](const FText& Name, TFunction<FText()> Value, TFunction<void(int32)> Change)
	{
		return SNew(SBox).Padding(0.f, FQuadraUi::S1)[U.StepperRow(Name, MoveTemp(Value), MoveTemp(Change), nullptr, MenuFill, SettingsValueWidth)];
	};
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			Row(LOCTEXT("TamanhoInterface", "Tamanho da interface"), [this]() { return City.IsValid() ? QuadraFormat::Percent(City->GetUserSettings().InterfaceSize) : FText::GetEmpty(); },
				[this](int32 Delta)
				{
					ChangeSettings([Delta](FQuadraUserSettings& S)
					{
						S.InterfaceSize = FMath::Clamp(FMath::RoundToFloat(S.InterfaceSize / SizeStep + Delta) * SizeStep, FQuadraUserSettings::MinInterfaceSize, FQuadraUserSettings::MaxInterfaceSize);
					});
				})
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			Row(LOCTEXT("InformacaoNaTela", "Informação na tela"), [this]()
				{
					const EQuadraHudMode Mode = City.IsValid() ? City->GetUserSettings().HudMode : EQuadraHudMode::Full;
					return Mode == EQuadraHudMode::Full ? LOCTEXT("HudCompleta", "Completa") : Mode == EQuadraHudMode::Minimal ? LOCTEXT("HudMinima", "Mínima") : LOCTEXT("HudNenhuma", "Nenhuma");
				},
				[this](int32 Delta)
				{
					ChangeSettings([Delta](FQuadraUserSettings& S)
					{
						S.HudMode = static_cast<EQuadraHudMode>(FMath::Clamp(static_cast<int32>(S.HudMode) - Delta, 0, static_cast<int32>(EQuadraHudMode::Count) - 1));
					});
				})
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			Row(LOCTEXT("CoresDosMapas", "Cores dos mapas"), [this]() { return City.IsValid() && City->GetUserSettings().bColorBlind ? LOCTEXT("CoresDaltonico", "Azul e laranja") : LOCTEXT("CoresPadrao", "Verde e vermelho"); },
				[this](int32 Delta) { ChangeSettings([Delta](FQuadraUserSettings& S) { S.bColorBlind = Delta > 0; }); })
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			U.StepperRow(LOCTEXT("SalvamentoAutomatico", "Salvamento automático"),
				[this]()
				{
					if (!City.IsValid())
					{
						return FText::GetEmpty();
					}
					const int32 Minutes = City->GetUserSettings().AutosaveMinutes;
					return Minutes > 0 ? FText::Format(LOCTEXT("ACadaMinutos", "a cada {0} min"), Minutes) : LOCTEXT("Desligado", "desligado");
				},
				[this](int32 Delta) { ChangeSettings([Delta](FQuadraUserSettings& S) { S.AutosaveMinutes = FMath::Clamp(S.AutosaveMinutes + Delta * 5, 0, 60); }); },
				nullptr, MenuFill, SettingsValueWidth)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S4, 0.f, 0.f)
		[
			U.TextBlock(TAttribute<FText>::CreateLambda([this]()
				{
					const int32 Slots = City.IsValid() ? City->GetUserSettings().AutosaveSlots : 3;
					return FText::Format(LOCTEXT("AjudaSalvamento", "Enquanto o tempo anda, a cidade é salva sozinha em {0} saves que se revezam ({1} a {2}), sempre no mais velho. Pausado ou com um menu aberto, não salva."),
						Slots, FText::AsCultureInvariant(FQuadraUserSettings::AutosaveSlot(1)), FText::AsCultureInvariant(FQuadraUserSettings::AutosaveSlot(Slots)));
				}),
				U.FontSize, false, FSlateColor(U.Dim), MenuWrap)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S5, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				U.TextBlock(FText::Format(LOCTEXT("Versao", "versão {0}"), FText::AsCultureInvariant(UQuadraCitySubsystem::GameVersion())), U.FontSize, false, FSlateColor(U.Dim))
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				U.Button(LOCTEXT("PainelTecnico", "Painel técnico"), [this]() { if (City.IsValid()) { City->SetOverlayVisible(!City->IsOverlayVisible()); } },
					[this]() { return City.IsValid() && City->IsOverlayVisible(); }, EQuadraButton::Normal, true, 0.f, TAttribute<FText>::CreateLambda([this]() { return Ui->KeyHint(EQuadraAction::ToggleOverlay); }))
			]
		];
}

TSharedRef<SWidget> SQuadraMenus::MakeKeysTab()
{
	const FQuadraUi& U = *Ui;
	TSharedRef<SScrollBox> Rows = SAssignNew(KeysScroll, SScrollBox).Style(&U.ScrollBoxStyle()).ScrollBarStyle(&U.ScrollStyle()).ScrollBarThickness(FVector2D(10.f, 10.f));
	for (int32 i = 0; i < QuadraActionCount; ++i)
	{
		const EQuadraAction Action = static_cast<EQuadraAction>(i);
		// Esc fica fixo: é ele que cancela a troca e fecha o menu, não dá para perder.
		if (Action == EQuadraAction::Menu)
		{
			continue;
		}
		Rows->AddSlot().Padding(0.f, 1.f, FQuadraUi::S4, 1.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				U.TextBlock(QuadraActionName(Action), U.FontSize, false, FSlateColor(U.Text), MenuWrap)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S2, 0.f)
			[
				SNew(SBox).WidthOverride_Lambda([this]() { return FOptionalSize(ViewSize.X < 1200.0 ? 230.f : 330.f); })
				[
					SNew(STextBlock)
					.Text_Lambda([this, Action]() { return Capturing == Action ? LOCTEXT("ApertarTecla", "aperte uma tecla (Esc cancela)") : KeysText(Action); })
					.Font(U.Font(true, U.FontSize))
					.Justification(ETextJustify::Right)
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
	return Rows;
}

TSharedRef<SWidget> SQuadraMenus::MakeLoad()
{
	return Wide(LOCTEXT("CarregarCidade", "Carregar cidade"), List(SAssignNew(LoadList, SVerticalBox)));
}

TSharedRef<SWidget> SQuadraMenus::MakeSave()
{
	const FQuadraUi& U = *Ui;
	return Wide(LOCTEXT("SalvarCidade", "Salvar cidade"), SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 0.f)
			[
				SAssignNew(SaveName, SEditableTextBox)
				.Style(&U.TextBoxStyle())
				.HintText(LOCTEXT("NomeDoSave", "nome com letras, números, - e _"))
				.OnTextCommitted_Lambda([this](const FText&, ETextCommit::Type Commit) { if (Commit == ETextCommit::OnEnter) { DoSave(); } })
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				U.Button(TAttribute<FText>::CreateLambda([this]()
				{
					const FString Slot = SaveName.IsValid() ? SaveName->GetText().ToString() : FString();
					return SlotNames.Contains(Slot) ? LOCTEXT("Substituir", "Substituir") : LOCTEXT("Salvar", "Salvar");
				}), [this]() { DoSave(); }, nullptr, EQuadraButton::Primary, true, 160.f)
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S5, 0.f, FQuadraUi::S1)[U.Caption(LOCTEXT("SavesExistentes", "Saves que já existem (clique para usar o nome)"))]
		+ SVerticalBox::Slot().FillHeight(1.f)[List(SAssignNew(SaveList, SVerticalBox))]);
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
	LatestSave = FQuadraSaveInfo();
	SlotNames.Reset();
	for (const FQuadraSaveInfo& Info : Saves)
	{
		SlotNames.Add(Info.Slot);
		if (Info.bReadable && (LatestSave.Slot.IsEmpty() || Info.Modified > LatestSave.Modified))
		{
			LatestSave = Info;
		}
	}
	const FString& Currency = City->GetSim().GetData().General.Currency;
	if (Saves.Num() == 0)
	{
		LoadList->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S2)[U.TextBlock(LOCTEXT("NenhumSave", "Nenhum save ainda. Salve pela pausa (Esc, depois Salvar)."), U.FontSize, false, FSlateColor(U.Dim))];
		SaveList->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S2)[U.TextBlock(LOCTEXT("NenhumAinda", "Nenhum ainda."), U.FontSize, false, FSlateColor(U.Dim))];
		return;
	}
	for (int32 i = 0; i < Saves.Num(); ++i)
	{
		const FQuadraSaveInfo& Info = Saves[i];
		const FText Details = Info.bReadable
			? FText::Format(LOCTEXT("DetalheDoSave", "{0}, {1}. Salvo {2}, na versão {3}."), Info.CityDate, QuadraFormat::Money(Info.Money, Currency),
				QuadraFormat::FileTime(Info.Modified), FText::AsCultureInvariant(Info.GameVersion))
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
				+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(FText::AsCultureInvariant(Slot), U.BigSize, true, FSlateColor(U.Text))]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(Details).Font(U.Font(false, U.FontSize)).ColorAndOpacity(FSlateColor(Info.bReadable ? U.Dim : U.Error)).AutoWrapText(true)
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
			+ SHorizontalBox::Slot().FillWidth(0.35f).HAlign(HAlign_Left)
			[
				U.Button(FText::AsCultureInvariant(Slot), [this, Slot]() { if (SaveName.IsValid()) { SaveName->SetText(FText::AsCultureInvariant(Slot)); } }, nullptr, EQuadraButton::Quiet)
			]
			+ SHorizontalBox::Slot().FillWidth(0.65f).VAlign(VAlign_Center).Padding(FQuadraUi::S4, 0.f, 0.f, 0.f)
			[
				SNew(STextBlock).Text(Details).Font(U.Font(false, U.FontSize)).ColorAndOpacity(FSlateColor(U.Dim)).AutoWrapText(true)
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

// ---------------------------------------------------------------- criação do mundo (12.0)

namespace
{
	constexpr float WorldLabelWidth = 250.f;
	constexpr float WorldValueWidth = 380.f;
	constexpr float PreviewSize = 640.f;
	const int32 MapSides[] = { 3, 5, 7 };
	const double ResourceSteps[] = { 0.5, 1.0, 2.0 };
	const double DaySteps[] = { 0.5, 1.0, 2.0 };
	const double NightSteps[] = { 0.25, -1.0, 0.5 };
	const double RainSteps[] = { 0.5, 1.0, 2.0 };
	const double SnowSteps[] = { 0.0, 1.0, 2.0 };

	/** Índice do valor mais perto numa lista de escolhas (o rascunho pode ter vindo do padrão). */
	template <typename T, int32 N>
	int32 NearestOf(const T (&Steps)[N], T Value)
	{
		int32 Best = 0;
		for (int32 i = 1; i < N; ++i)
		{
			Best = FMath::Abs(static_cast<double>(Steps[i] - Value)) < FMath::Abs(static_cast<double>(Steps[Best] - Value)) ? i : Best;
		}
		return Best;
	}

	template <typename T, int32 N>
	T StepOf(const T (&Steps)[N], T Value, int32 Delta)
	{
		return Steps[FMath::Clamp(NearestOf(Steps, Value) + Delta, 0, N - 1)];
	}

	FText ReliefName(EReliefKind Kind)
	{
		switch (Kind)
		{
		case EReliefKind::Plains: return LOCTEXT("RelevoPlanicie", "Planície");
		case EReliefKind::Mountains: return LOCTEXT("RelevoMontanhoso", "Montanhoso");
		case EReliefKind::River: return LOCTEXT("RelevoRio", "Com rio");
		case EReliefKind::Lakes: return LOCTEXT("RelevoLagos", "Com lagos");
		default: return LOCTEXT("RelevoNormal", "Normal");
		}
	}

	FText DifficultyFieldName(int32 Field)
	{
		switch (Field)
		{
		case 0: return LOCTEXT("DifReceita", "Receita de impostos");
		case 1: return LOCTEXT("DifImigracao", "Imigração");
		case 2: return LOCTEXT("DifEmigracao", "Emigração");
		case 3: return LOCTEXT("DifObra", "Custo de construção");
		case 4: return LOCTEXT("DifManutencao", "Custo de manutenção");
		case 5: return LOCTEXT("DifDinheiro", "Dinheiro inicial");
		case 6: return LOCTEXT("DifTerrenos", "Custo dos terrenos");
		case 7: return LOCTEXT("DifFelicidade", "Sensibilidade da felicidade");
		case 8: return LOCTEXT("DifRevolta", "Limiar de revolta");
		default: return LOCTEXT("DifJuros", "Juros de empréstimo");
		}
	}

	FText YesNo(bool bYes) { return bYes ? LOCTEXT("Sim", "sim") : LOCTEXT("Nao", "não"); }
	FText Times(double Value) { return FText::Format(LOCTEXT("Vezes", "x {0}"), FText::AsNumber(Value, &FNumberFormattingOptions().SetMaximumFractionalDigits(2))); }
}

bool SQuadraMenus::IsCustomDifficulty() const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return false;
	}
	const FDifficulty& D = City->GetWorldDraft().Difficulty;
	const FDifficultyConfig& Config = City->GetSim().GetBaseData().Difficulty;
	const int32 Preset = Config.Find(D.Id);
	return Preset == INDEX_NONE || !Config.Presets[Preset].SameValues(D);
}

void SQuadraMenus::EditDraft(TFunction<void(FWorldOptions&)> Edit)
{
	if (City.IsValid() && City->IsReady())
	{
		Edit(City->GetWorldDraft());
	}
}

TSharedRef<SWidget> SQuadraMenus::MakeNewWorld()
{
	return MakeNewWorldLayout();
}

TSharedRef<SWidget> SQuadraMenus::MakeNewWorldLayout()
{
	const FQuadraUi& U = *Ui;
	auto Draft = [this]() -> const FWorldOptions* { return City.IsValid() && City->IsReady() ? &City->GetWorldDraft() : nullptr; };
	auto Base = [this]() -> const FCityData* { return City.IsValid() && City->IsReady() ? &City->GetSim().GetBaseData() : nullptr; };
	auto Row = [&U](const FText& Label, TFunction<FText()> Value, TFunction<void(int32)> Change)
	{
		return SNew(SBox).Padding(0.f, 2.f)[U.StepperRow(Label, MoveTemp(Value), MoveTemp(Change), nullptr, MenuFill, WorldValueWidth)];
	};
	TSharedRef<SVerticalBox> Options = SNew(SVerticalBox);

	// Nome e semente.
	Options->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S2)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride_Lambda([this]() { return FOptionalSize(ViewSize.X < 1200.0 ? 172.f : WorldLabelWidth); })[U.TextBlock(LOCTEXT("NomeCidade", "Nome da cidade"), U.FontSize, false, FSlateColor(U.Text))]]
		+ SHorizontalBox::Slot().FillWidth(1.f)
		[
			SAssignNew(CityNameBoxes.AddDefaulted_GetRef(), SEditableTextBox)
			.Style(&U.TextBoxStyle())
			.HintText(LOCTEXT("NomeCidadeDica", "sem nome"))
			.OnTextChanged_Lambda([this](const FText& Text) { EditDraft([&Text](FWorldOptions& O) { O.CityName = Text.ToString().Left(40); }); })
		]
	];
	Options->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S2)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride_Lambda([this]() { return FOptionalSize(ViewSize.X < 1200.0 ? 172.f : WorldLabelWidth); })[U.TextBlock(LOCTEXT("Semente", "Semente"), U.FontSize, false, FSlateColor(U.Text))]]
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, FQuadraUi::S2, 0.f)
		[
			SAssignNew(SeedBoxes.AddDefaulted_GetRef(), SEditableTextBox)
			.Style(&U.TextBoxStyle())
			.OnTextCommitted_Lambda([this](const FText& Text, ETextCommit::Type)
			{
				int32 Seed = 0;
				if (LexTryParseString(Seed, *Text.ToString().TrimStartAndEnd()))
				{
					EditDraft([Seed](FWorldOptions& O) { O.Seed = Seed; });
				}
				RefreshWorldBoxes();
			})
		]
		+ SHorizontalBox::Slot().AutoWidth()[U.Button(LOCTEXT("Sortear", "Sortear"), [this]()
		{
			EditDraft([](FWorldOptions& O) { O.Seed = FMath::RandRange(1, 99999999); });
			RefreshWorldBoxes();
		})]
		+ SHorizontalBox::Slot().AutoWidth().Padding(FQuadraUi::S1, 0.f, 0.f, 0.f)[U.Button(LOCTEXT("Copiar", "Copiar"), [this, Draft]()
		{
			if (const FWorldOptions* O = Draft())
			{
				FPlatformApplicationMisc::ClipboardCopy(*FString::FromInt(O->Seed));
				ShowMessage(LOCTEXT("SementeCopiada", "semente copiada"), true);
			}
		})]
	];

	// Mapa.
	Options->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S2, 0.f, FQuadraUi::S1)[U.Caption(LOCTEXT("Mapa", "Mapa"))];
	Options->AddSlot().AutoHeight()[Row(LOCTEXT("TamanhoMapa", "Tamanho"), [Draft, Base]()
	{
		const FWorldOptions* O = Draft();
		const FCityData* B = Base();
		const int32 Sides = O && B ? (O->PlotsPerSide > 0 ? O->PlotsPerSide : B->Plots.Side) : 5;
		const double Km = B ? B->General.MapSizeM() / FMath::Max(1, B->Plots.Side) * Sides / 1000.0 : 0.0;
		const FText Size = Sides <= 3 ? LOCTEXT("MapaPequeno", "Pequeno") : Sides >= 7 ? LOCTEXT("MapaGrande", "Grande") : LOCTEXT("MapaMedio", "Médio");
		return FText::Format(LOCTEXT("TamanhoValor", "{0}, {1} x {1} terrenos ({2} km)"), Size, Sides, FText::AsNumber(Km, &FNumberFormattingOptions().SetMaximumFractionalDigits(1)));
	}, [this, Base](int32 Delta)
	{
		const int32 Default = Base() ? Base()->Plots.Side : 5;
		EditDraft([Delta, Default](FWorldOptions& O)
		{
			// Trocar o tamanho muda a grade: o terreno inicial volta para o do meio.
			O.PlotsPerSide = StepOf(MapSides, O.PlotsPerSide > 0 ? O.PlotsPerSide : Default, Delta);
			O.StartPlot = INDEX_NONE;
		});
	})];
	Options->AddSlot().AutoHeight()[Row(LOCTEXT("Relevo", "Relevo"), [Draft]() { return Draft() ? ReliefName(Draft()->Relief) : FText::GetEmpty(); }, [this](int32 Delta)
	{
		EditDraft([Delta](FWorldOptions& O) { O.Relief = static_cast<EReliefKind>(FMath::Clamp(static_cast<int32>(O.Relief) + Delta, 0, static_cast<int32>(EReliefKind::Count) - 1)); });
	})];
	Options->AddSlot().AutoHeight()[Row(LOCTEXT("Recursos", "Recursos"), [Draft]()
	{
		const int32 i = Draft() ? NearestOf(ResourceSteps, Draft()->Resources) : 1;
		return i == 0 ? LOCTEXT("RecursosPoucos", "Poucos") : i == 2 ? LOCTEXT("RecursosMuitos", "Muitos") : LOCTEXT("RecursosNormal", "Normal");
	}, [this](int32 Delta) { EditDraft([Delta](FWorldOptions& O) { O.Resources = StepOf(ResourceSteps, O.Resources, Delta); }); })];

	// Clima.
	Options->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S2, 0.f, FQuadraUi::S1)[U.Caption(LOCTEXT("Clima", "Clima"))];
	Options->AddSlot().AutoHeight()[Row(LOCTEXT("DuracaoDia", "Dia e noite"), [Draft, Base]()
	{
		const double Scale = Draft() ? Draft()->DayLength : 1.0;
		const double Minutes = Base() ? Base()->General.LightCycleSteps * Base()->General.StepSeconds * Scale / 60.0 : 0.0;
		return FText::Format(LOCTEXT("DuracaoDiaValor", "{0} min em 1x"), FText::AsNumber(FMath::RoundToInt32(Minutes)));
	}, [this](int32 Delta) { EditDraft([Delta](FWorldOptions& O) { O.DayLength = StepOf(DaySteps, O.DayLength, Delta); }); })];
	Options->AddSlot().AutoHeight()[Row(LOCTEXT("Noite", "Noite"), [Draft]()
	{
		const int32 i = Draft() ? NearestOf(NightSteps, Draft()->NightShare) : 1;
		return i == 0 ? LOCTEXT("NoiteCurta", "Curta (um quarto)") : i == 2 ? LOCTEXT("NoiteLonga", "Longa (metade)") : LOCTEXT("NoiteNormal", "Normal (um terço)");
	}, [this](int32 Delta) { EditDraft([Delta](FWorldOptions& O) { O.NightShare = StepOf(NightSteps, O.NightShare, Delta); }); })];
	Options->AddSlot().AutoHeight()[Row(LOCTEXT("Chuva", "Chuva"), [Draft]()
	{
		const int32 i = Draft() ? NearestOf(RainSteps, Draft()->Rain) : 1;
		return i == 0 ? LOCTEXT("Pouca", "Pouca") : i == 2 ? LOCTEXT("Muita", "Muita") : LOCTEXT("ChuvaNormal", "Normal");
	}, [this](int32 Delta) { EditDraft([Delta](FWorldOptions& O) { O.Rain = StepOf(RainSteps, O.Rain, Delta); }); })];
	Options->AddSlot().AutoHeight()[Row(LOCTEXT("Neve", "Neve"), [Draft]()
	{
		const int32 i = Draft() ? NearestOf(SnowSteps, Draft()->Snow) : 1;
		return i == 0 ? LOCTEXT("Nenhuma", "Nenhuma") : i == 2 ? LOCTEXT("MuitaNeve", "Muita") : LOCTEXT("NeveNormal", "Normal");
	}, [this](int32 Delta) { EditDraft([Delta](FWorldOptions& O) { O.Snow = StepOf(SnowSteps, O.Snow, Delta); }); })];

	// Dificuldade: as predefinições e o Personalizado, que abre os dez números.
	Options->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S2, 0.f, FQuadraUi::S1)[U.Caption(LOCTEXT("DificuldadeEModo", "Dificuldade e modo"))];
	Options->AddSlot().AutoHeight()[Row(LOCTEXT("Dificuldade", "Dificuldade"), [this, Draft, Base]()
	{
		if (!Draft() || !Base() || IsCustomDifficulty())
		{
			return LOCTEXT("Personalizado", "Personalizado");
		}
		const FDifficultyConfig& Config = Base()->Difficulty;
		const FDifficulty& P = Config.Presets[Config.Find(Draft()->Difficulty.Id)];
		return QuadraText::Name(TEXT("dificuldades"), P.Id, P.Name);
	}, [this, Base](int32 Delta)
	{
		if (!Base())
		{
			return;
		}
		const FDifficultyConfig& Config = Base()->Difficulty;
		// Ordem: as predefinições e, no fim, o Personalizado (começa da que estava).
		const int32 Count = Config.Presets.Num() + 1;
		const int32 Now = IsCustomDifficulty() ? Count - 1 : Config.Find(City->GetWorldDraft().Difficulty.Id);
		const int32 Next = FMath::Clamp(Now + Delta, 0, Count - 1);
		EditDraft([&Config, Next, Count](FWorldOptions& O)
		{
			if (Next < Count - 1)
			{
				O.Difficulty = Config.Presets[Next];
			}
			else
			{
				O.Difficulty.Id = TEXT("personalizado");
			}
		});
	})];
	for (int32 Field = 0; Field < FDifficulty::FieldCount; ++Field)
	{
		Options->AddSlot().AutoHeight()
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return IsCustomDifficulty() ? EVisibility::Visible : EVisibility::Collapsed; })
			[
				Row(DifficultyFieldName(Field), [Draft, Base, Field]()
				{
					if (!Draft())
					{
						return FText::GetEmpty();
					}
					const double Value = Draft()->Difficulty.Field(Field);
					// O dinheiro mostra também quanto dá em dinheiro.
					if (Field == 5 && Base())
					{
						return FText::Format(LOCTEXT("VezesDinheiro", "{0} ({1})"), Times(Value), QuadraFormat::Money(FMath::RoundToInt64(Base()->General.StartMoney * Value), Base()->General.Currency));
					}
					return Times(Value);
				}, [this, Field](int32 Delta)
				{
					EditDraft([Field, Delta](FWorldOptions& O)
					{
						const double Step = Field == 5 ? 0.25 : 0.05;
						double& Value = O.Difficulty.Field(Field);
						Value = FMath::Clamp(FMath::RoundToDouble((Value + Delta * Step) / Step) * Step, FDifficulty::FieldMin(Field), FDifficulty::FieldMax(Field));
						O.Difficulty.Id = TEXT("personalizado");
					});
				})
			]
		];
	}
	Options->AddSlot().AutoHeight()[Row(LOCTEXT("Modo", "Modo"), [Draft]()
	{
		return Draft() && Draft()->Sandbox.bEnabled ? LOCTEXT("ModoSandboxNome", "Sandbox") : LOCTEXT("ModoCarreiraNome", "Carreira");
	}, [this](int32 Delta) { EditDraft([Delta](FWorldOptions& O) { O.Sandbox.bEnabled = Delta > 0; }); })];
	auto Switch = [&](const FText& Label, bool FSandboxOptions::* Member)
	{
		Options->AddSlot().AutoHeight()
		[
			SNew(SBox)
			.Visibility_Lambda([Draft]() { return Draft() && Draft()->Sandbox.bEnabled ? EVisibility::Visible : EVisibility::Collapsed; })
			[
				Row(Label, [Draft, Member]() { return Draft() ? YesNo(Draft()->Sandbox.*Member) : FText::GetEmpty(); },
					[this, Member](int32 Delta) { EditDraft([Member, Delta](FWorldOptions& O) { O.Sandbox.*Member = Delta > 0; }); })
			]
		];
	};
	Switch(LOCTEXT("SandboxDinheiro", "Dinheiro infinito"), &FSandboxOptions::bInfiniteMoney);
	Switch(LOCTEXT("SandboxLiberado", "Tudo liberado"), &FSandboxOptions::bAllUnlocked);
	Switch(LOCTEXT("SandboxTerrenos", "Todos os terrenos"), &FSandboxOptions::bAllPlots);
	Switch(LOCTEXT("SandboxSemFim", "Sem revolta nem fim de jogo"), &FSandboxOptions::bNoGameOver);
	Switch(LOCTEXT("SandboxClima", "Clima e hora na mão"), &FSandboxOptions::bWeatherControl);

	auto PreviewSide = [this]() { return FOptionalSize(FMath::Clamp<float>(FMath::Min(ViewSize.Y - 240.0, ViewSize.X * (ViewSize.X < 1200.0 ? 0.28 : 0.42)), 160.f, PreviewSize)); };
	// Prévia: o mapa da semente, com o terreno inicial marcado; clique escolhe outro.
	TSharedRef<SWidget> Preview = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).WidthOverride_Lambda(PreviewSide).HeightOverride_Lambda(PreviewSide)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()[SNew(SImage).Image(U.Solid()).ColorAndOpacity(FSlateColor(U.Border))]
				+ SOverlay::Slot()
				[
					SNew(SImage)
					.Image_Lambda([this]() -> const FSlateBrush* { return City.IsValid() && City->GetWorldPreview() ? City->GetWorldPreview()->GetBrush() : nullptr; })
					.OnMouseButtonDown_Lambda([this](const FGeometry& Geometry, const FPointerEvent& Event)
					{
						const FQuadraWorldPreview* P = City.IsValid() ? City->GetWorldPreview() : nullptr;
						if (!P || Event.GetEffectingButton() != EKeys::LeftMouseButton)
						{
							return FReply::Unhandled();
						}
						const FVector2D Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
						const FVector2D Size = Geometry.GetLocalSize();
						const int32 Plot = P->PlotAtUv(FVector2D(Local.X / FMath::Max(Size.X, 1.0), Local.Y / FMath::Max(Size.Y, 1.0)));
						if (Plot != INDEX_NONE)
						{
							EditDraft([Plot](FWorldOptions& O) { O.StartPlot = Plot; });
						}
						return FReply::Handled();
					})
				]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
				[
					SNew(SBox)
					.Visibility_Lambda([this]() { return City.IsValid() && City->GetWorldPreview() && City->GetWorldPreview()->IsBusy() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
					[
						U.Panel(U.TextBlock(LOCTEXT("GerandoPrevia", "Gerando o mapa..."), U.FontSize, true, FSlateColor(U.Text)))
					]
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S1, 0.f, 0.f)
		[
			U.TextBlock(TAttribute<FText>::CreateLambda([this, Draft]()
			{
				const FQuadraWorldPreview* P = City.IsValid() ? City->GetWorldPreview() : nullptr;
				const FWorldOptions* O = Draft();
				if (!P || !O)
				{
					return FText::GetEmpty();
				}
				const int32 Side = FMath::Max(1, P->GetSide());
				const int32 Plot = O->StartPlot >= 0 && O->StartPlot < Side * Side ? O->StartPlot : (Side / 2) * Side + Side / 2;
				return FText::Format(LOCTEXT("TerrenoInicial", "Terreno inicial: coluna {0}, linha {1}. Clique em outro terreno para começar nele."),
					Plot % Side + 1, Side - Plot / Side);
			}), U.FontSize, false, FSlateColor(U.Dim), MenuWrap)
		];

	// Com partida em andamento, começar joga a atual fora: pede o segundo clique.
	const TSharedRef<SWidget> Start = U.Button(TAttribute<FText>::CreateLambda([this]()
	{
		const bool bArmed = ArmedConfirm == TEXT("comecar") && FPlatformTime::Seconds() < ArmedUntil;
		return bArmed ? LOCTEXT("ComecarConfirma", "Começar? clique de novo") : LOCTEXT("Comecar", "Começar");
	}), [this]()
	{
		if (City.IsValid() && (!City->HasSessionStarted() || Confirm(TEXT("comecar"))))
		{
			City->StartWorldFromDraft();
		}
	}, nullptr, EQuadraButton::Primary, true, 180.f);
	return Wide(LOCTEXT("CidadeNova", "Cidade nova"), SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 40.f, 0.f)[List(Options)]
		+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).MaxDesiredWidth_Lambda(PreviewSide)[Preview]], nullptr, Start);
}

void SQuadraMenus::RefreshWorldBoxes()
{
	if (!City.IsValid() || !City->IsReady())
	{
		return;
	}
	const FWorldOptions& O = City->GetWorldDraft();
	// Quem está sendo editada não é reescrita (o cursor pularia no meio da digitação).
	const FString Seed = FString::FromInt(O.Seed);
	for (const TSharedPtr<SEditableTextBox>& Box : SeedBoxes)
	{
		if (Box.IsValid() && !Box->HasKeyboardFocus() && Box->GetText().ToString() != Seed)
		{
			Box->SetText(FText::AsCultureInvariant(Seed));
		}
	}
	for (const TSharedPtr<SEditableTextBox>& Box : CityNameBoxes)
	{
		if (Box.IsValid() && !Box->HasKeyboardFocus() && Box->GetText().ToString() != O.CityName)
		{
			Box->SetText(FText::AsCultureInvariant(O.CityName));
		}
	}
}

#undef LOCTEXT_NAMESPACE
