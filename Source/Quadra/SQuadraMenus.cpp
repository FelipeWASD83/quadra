#include "SQuadraMenus.h"
#include "QuadraFormat.h"
#include "QuadraUi.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr float MenuButtonWidth = 280.f;
	constexpr float SettingsWidth = 680.f;
	constexpr float ListHeight = 380.f;
	constexpr float MessageSeconds = 6.0;
	constexpr float ConfirmSeconds = 4.0;
	constexpr float VolumeStep = 0.05f;
	constexpr float CameraStep = 0.25f;
	constexpr float CameraMin = 0.25f;
	constexpr float CameraMax = 3.f;

	int32 MenuIndex(EQuadraMenu Menu)
	{
		switch (Menu)
		{
		case EQuadraMenu::Main: return 0;
		case EQuadraMenu::Pause: return 1;
		case EQuadraMenu::Settings: return 2;
		case EQuadraMenu::Load: return 3;
		case EQuadraMenu::Save: return 4;
		default: return 1;
		}
	}

	const TCHAR* TabName(EQuadraSettingsTab Tab)
	{
		static const TCHAR* Names[] = { TEXT("Gráficos"), TEXT("Áudio"), TEXT("Câmera"), TEXT("Teclas") };
		return Names[static_cast<int32>(Tab)];
	}

	/** Nome da tecla para o jogador: a Unreal dá em inglês. */
	FString KeyName(const FKey& Key)
	{
		static const TMap<FName, const TCHAR*> Names = {
			{ EKeys::Up.GetFName(), TEXT("Seta para cima") }, { EKeys::Down.GetFName(), TEXT("Seta para baixo") },
			{ EKeys::Left.GetFName(), TEXT("Seta para a esquerda") }, { EKeys::Right.GetFName(), TEXT("Seta para a direita") },
			{ EKeys::MouseScrollUp.GetFName(), TEXT("Rodinha para cima") }, { EKeys::MouseScrollDown.GetFName(), TEXT("Rodinha para baixo") },
			{ EKeys::LeftMouseButton.GetFName(), TEXT("Botão esquerdo") }, { EKeys::RightMouseButton.GetFName(), TEXT("Botão direito") },
			{ EKeys::MiddleMouseButton.GetFName(), TEXT("Botão do meio") }, { EKeys::SpaceBar.GetFName(), TEXT("Espaço") },
			{ EKeys::Escape.GetFName(), TEXT("Esc") }, { EKeys::Hyphen.GetFName(), TEXT("-") }, { EKeys::Equals.GetFName(), TEXT("=") },
			{ EKeys::Add.GetFName(), TEXT("+ do teclado numérico") }, { EKeys::Subtract.GetFName(), TEXT("- do teclado numérico") },
			{ EKeys::Enter.GetFName(), TEXT("Enter") }, { EKeys::Tab.GetFName(), TEXT("Tab") },
			{ EKeys::LeftShift.GetFName(), TEXT("Shift esquerdo") }, { EKeys::LeftControl.GetFName(), TEXT("Ctrl esquerdo") },
		};
		const TCHAR* const* Found = Names.Find(Key.GetFName());
		return Found ? FString(*Found) : Key.GetDisplayName().ToString();
	}

	/** Nome sugerido para um save novo: cidade-AAAA-MM-DD da data do jogo. */
	FString SuggestedSlot(const UQuadraCitySubsystem& City)
	{
		return City.IsReady() ? FString::Printf(TEXT("cidade-%s"), *City.GetSim().GetClock().GetDate().ToString(TEXT("%Y-%m-%d"))) : FString(TEXT("cidade"));
	}
}

void SQuadraMenus::Construct(const FArguments& InArgs)
{
	City = InArgs._City;
	Ui = InArgs._Ui;
	const FQuadraUi& U = *Ui;

	ChildSlot
	[
		SNew(SOverlay)
		.Visibility_Lambda([this]() { return City.IsValid() && City->IsReady() && City->IsMenuOpen() ? EVisibility::Visible : EVisibility::Collapsed; })
		// Véu sobre a cidade: segura o clique para nada passar para o mapa.
		+ SOverlay::Slot()
		[
			SNew(SImage).Image(U.Solid()).ColorAndOpacity(FSlateColor(U.Veil))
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
		]
	];
}

void SQuadraMenus::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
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
		SaveName->SetText(FText::FromString(SuggestedSlot(*City)));
	}
	// Teclado volta para o jogo ao fechar e ao trocar de tela (a caixa de nome segurava o foco).
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
	LastMenu = Now;
}

// ---------------------------------------------------------------- telas

TSharedRef<SWidget> SQuadraMenus::MenuButton(const FString& Label, TFunction<void()> OnClick, bool bPrimary, const FString& ConfirmId)
{
	TAttribute<FText> Text = FText::FromString(Label);
	if (!ConfirmId.IsEmpty())
	{
		Text = TAttribute<FText>::CreateLambda([this, Label, ConfirmId]()
		{
			const bool bArmed = ArmedConfirm == ConfirmId && FPlatformTime::Seconds() < ArmedUntil;
			return FText::FromString(bArmed ? FString::Printf(TEXT("%s? clique de novo"), *Label) : Label);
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
		.Text_Lambda([this]() { return FText::FromString(Message); })
		.Font(Ui->Font(false, Ui->SmallSize))
		.ColorAndOpacity_Lambda([this]() { return FSlateColor(bMessageOk ? Ui->Success : Ui->Error); })
		.WrapTextAt(SettingsWidth - FQuadraUi::S6)
	];
}

TSharedRef<SWidget> SQuadraMenus::MakeMain()
{
	const FQuadraUi& U = *Ui;
	return SNew(SBox).HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(FMargin(FQuadraUi::S6 * 3.f, FQuadraUi::S6))
	[
		U.Panel(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[U.Caption(TEXT("Planejamento urbano · prancha 01"))]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Text(FText::FromString(TEXT("Quadra"))).Font(U.Font(true, U.TitleSize * 2)).ColorAndOpacity(FSlateColor(U.Text))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S4)
			[
				U.Caption(FString::Printf(TEXT("versão %s"), *UQuadraCitySubsystem::GameVersion()))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S3)[U.Rule()]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox)
				.Visibility_Lambda([this]() { return City.IsValid() && City->HasSessionStarted() ? EVisibility::Visible : EVisibility::Collapsed; })
				[
					MenuButton(TEXT("Continuar"), [this]() { if (City.IsValid()) { City->CloseMenu(); } }, true)
				]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				// Com partida em andamento, cidade nova joga a atual fora: pede o segundo clique.
				SNew(SWidgetSwitcher)
				.WidgetIndex_Lambda([this]() { return City.IsValid() && City->HasSessionStarted() ? 1 : 0; })
				+ SWidgetSwitcher::Slot()[MenuButton(TEXT("Cidade nova"), [this]() { if (City.IsValid()) { City->StartNewFromMenu(); } }, true)]
				+ SWidgetSwitcher::Slot()[MenuButton(TEXT("Cidade nova"), [this]() { if (City.IsValid()) { City->StartNewFromMenu(); } }, false, TEXT("nova"))]
			]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(TEXT("Carregar"), [this]() { if (City.IsValid()) { City->OpenMenu(EQuadraMenu::Load); } }, false)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(TEXT("Configurações"), [this]() { if (City.IsValid()) { City->OpenMenu(EQuadraMenu::Settings); } }, false)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(TEXT("Sair"), [this]() { Quit(); }, false)]
			+ SVerticalBox::Slot().AutoHeight()[MessageLine()],
			FMargin(FQuadraUi::S6, FQuadraUi::S5))
	];
}

TSharedRef<SWidget> SQuadraMenus::MakePause()
{
	const FQuadraUi& U = *Ui;
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		U.Panel(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[U.Caption(TEXT("O tempo está parado"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S3)[U.Title(TEXT("Pausa"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S3)[U.Rule()]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(TEXT("Continuar"), [this]() { if (City.IsValid()) { City->CloseMenu(); } }, true)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(TEXT("Salvar"), [this]() { if (City.IsValid()) { City->OpenMenu(EQuadraMenu::Save); } }, false)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(TEXT("Carregar"), [this]() { if (City.IsValid()) { City->OpenMenu(EQuadraMenu::Load); } }, false)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(TEXT("Configurações"), [this]() { if (City.IsValid()) { City->OpenMenu(EQuadraMenu::Settings); } }, false)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(TEXT("Menu principal"), [this]() { if (City.IsValid()) { City->OpenMenu(EQuadraMenu::Main); } }, false)]
			+ SVerticalBox::Slot().AutoHeight()[MenuButton(TEXT("Sair do jogo"), [this]() { Quit(); }, false, TEXT("sair"))]
			+ SVerticalBox::Slot().AutoHeight()[MessageLine()],
			FMargin(FQuadraUi::S6, FQuadraUi::S5))
	];
}

TSharedRef<SWidget> SQuadraMenus::Footer(TFunction<void()> OnReset)
{
	const FQuadraUi& U = *Ui;
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	if (OnReset)
	{
		Row->AddSlot().AutoWidth()[U.Button(FText::FromString(TEXT("Restaurar o padrão desta aba")), OnReset, nullptr, EQuadraButton::Quiet)];
	}
	Row->AddSlot().FillWidth(1.f);
	Row->AddSlot().AutoWidth()[U.Button(FText::FromString(TEXT("Voltar  Esc")), [this]() { if (City.IsValid()) { City->BackFromMenu(); } }, nullptr, EQuadraButton::Normal, true, 120.f)];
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
			U.Button(FText::FromString(TabName(ThisTab)), [this, ThisTab]() { CancelCapture(); Tab = ThisTab; },
				[this, ThisTab]() { return Tab == ThisTab; }, EQuadraButton::Normal, true, 110.f)
		];
	}
	auto Reset = [this]()
	{
		if (!City.IsValid() || !City->IsReady())
		{
			return;
		}
		const FQuadraUserSettings& Defaults = City->GetUserDefaults();
		switch (Tab)
		{
		case EQuadraSettingsTab::Graphics:
			City->GetGraphics().ResetToDefaults();
			break;
		case EQuadraSettingsTab::Audio:
			ChangeSettings([&Defaults](FQuadraUserSettings& S) { FMemory::Memcpy(S.Volume, Defaults.Volume, sizeof(S.Volume)); });
			break;
		case EQuadraSettingsTab::Camera:
			ChangeSettings([&Defaults](FQuadraUserSettings& S) { S.PanSpeed = Defaults.PanSpeed; S.RotateSpeed = Defaults.RotateSpeed; S.ZoomSpeed = Defaults.ZoomSpeed; });
			break;
		case EQuadraSettingsTab::Keys:
			ChangeSettings([](FQuadraUserSettings& S) { S.KeyOverrides.Reset(); });
			break;
		default:
			break;
		}
		ShowMessage(FString::Printf(TEXT("%s: padrão restaurado"), TabName(Tab)), true);
	};
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		SNew(SBox).WidthOverride(SettingsWidth)
		[
			U.Panel(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[U.Caption(TEXT("Gravado ao mudar"))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S3)[U.Title(TEXT("Configurações"))]
				+ SVerticalBox::Slot().AutoHeight()[Tabs]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S3)[U.Rule()]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox).MinDesiredHeight(ListHeight)
					[
						SNew(SWidgetSwitcher)
						.WidgetIndex_Lambda([this]() { return static_cast<int32>(Tab); })
						+ SWidgetSwitcher::Slot()[City.IsValid() && City->IsReady() ? U.GraphicsRows(210.f, 250.f) : SNullWidget::NullWidget]
						+ SWidgetSwitcher::Slot()[MakeAudioTab()]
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
				[this, i]() { return City.IsValid() ? FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(City->GetUserSettings().Volume[i] * 100.f)) : FString(); },
				[this, i](int32 Delta) { ChangeSettings([i, Delta](FQuadraUserSettings& S) { S.Volume[i] = FMath::Clamp(FMath::RoundToFloat((S.Volume[i] + Delta * VolumeStep) / VolumeStep) * VolumeStep, 0.f, 1.f); }); },
				nullptr, 210.f, 120.f)
		];
	}
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S4, 0.f, 0.f)
	[
		U.TextBlock(FText::FromString(TEXT("Cada grupo é multiplicado pelo volume geral. Interface: cliques e recusas; efeitos: construir, demolir e marcos.")),
			U.SmallSize, false, FSlateColor(U.Dim), SettingsWidth - FQuadraUi::S6 * 2.f)
	];
	return Rows;
}

TSharedRef<SWidget> SQuadraMenus::MakeCameraTab()
{
	const FQuadraUi& U = *Ui;
	struct FField { const TCHAR* Name; float FQuadraUserSettings::* Member; };
	static const FField Fields[] = {
		{ TEXT("Velocidade de movimento"), &FQuadraUserSettings::PanSpeed },
		{ TEXT("Velocidade de giro"), &FQuadraUserSettings::RotateSpeed },
		{ TEXT("Passo do zoom"), &FQuadraUserSettings::ZoomSpeed },
	};
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	for (int32 i = 0; i < UE_ARRAY_COUNT(Fields); ++i)
	{
		const FField Field = Fields[i];
		Rows->AddSlot().AutoHeight().Padding(0.f, i > 0 ? FQuadraUi::S2 : 0.f, 0.f, 0.f)
		[
			U.StepperRow(Field.Name,
				[this, Field]() { return City.IsValid() ? FString::Printf(TEXT("%.2fx"), City->GetUserSettings().*Field.Member).Replace(TEXT("."), TEXT(",")) : FString(); },
				[this, Field](int32 Delta) { ChangeSettings([Field, Delta](FQuadraUserSettings& S) { S.*Field.Member = FMath::Clamp(S.*Field.Member + Delta * CameraStep, CameraMin, CameraMax); }); },
				nullptr, 210.f, 120.f)
		];
	}
	Rows->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S4, 0.f, 0.f)
	[
		U.TextBlock(FText::FromString(TEXT("1x é a velocidade do camera.json. Vale para teclado, borda da tela e mouse.")),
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
				U.TextBlock(FText::FromString(QuadraActionName(Action)), U.SmallSize, false, FSlateColor(U.Text))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S2, 0.f)
			[
				SNew(SBox).WidthOverride(220.f)
				[
					SNew(STextBlock)
					.Text_Lambda([this, Action]() { return FText::FromString(Capturing == Action ? FString(TEXT("aperte uma tecla (Esc cancela)")) : KeysText(Action)); })
					.Font(U.Mono(U.LabelSize + 1))
					.ColorAndOpacity_Lambda([this, Action]() { return FSlateColor(Capturing == Action ? Ui->Action : Ui->Dim); })
				]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				U.Button(FText::FromString(TEXT("Trocar")), [this, Action]() { StartCapture(Action); },
					[this, Action]() { return Capturing == Action; }, EQuadraButton::Normal, true, 88.f)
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
				+ SVerticalBox::Slot().AutoHeight()[U.Caption(TEXT("Saved/SaveGames"))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S3)[U.Title(TEXT("Carregar cidade"))]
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
				+ SVerticalBox::Slot().AutoHeight()[U.Caption(TEXT("Letras, números, - e _"))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, FQuadraUi::S3)[U.Title(TEXT("Salvar cidade"))]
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
							return FText::FromString(bExists ? TEXT("Substituir") : TEXT("Salvar"));
						}), [this]() { DoSave(); }, nullptr, EQuadraButton::Primary, true, 120.f)
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FQuadraUi::S4, 0.f, FQuadraUi::S2)[U.Caption(TEXT("Saves que já existem (clique para usar o nome)"))]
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
	if (!City.IsValid() || !LoadList.IsValid() || !SaveList.IsValid())
	{
		return;
	}
	const FQuadraUi& U = *Ui;
	LoadList->ClearChildren();
	SaveList->ClearChildren();
	const TArray<FQuadraSaveInfo> Saves = City->ListSaves();
	SaveRows = Saves.Num();
	const FString& Currency = City->GetSim().GetData().General.Currency;
	// O arquivo guarda a hora em UTC; a lista mostra a hora daqui.
	const FTimespan ToLocal = FDateTime::Now() - FDateTime::UtcNow();
	if (Saves.Num() == 0)
	{
		const FText Empty = FText::FromString(TEXT("Nenhum save ainda. Salve pela pausa (Esc, depois Salvar)."));
		LoadList->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S2)[U.TextBlock(Empty, U.SmallSize, false, FSlateColor(U.Dim))];
		SaveList->AddSlot().AutoHeight().Padding(0.f, FQuadraUi::S2)[U.TextBlock(FText::FromString(TEXT("Nenhum ainda.")), U.SmallSize, false, FSlateColor(U.Dim))];
		return;
	}
	for (int32 i = 0; i < Saves.Num(); ++i)
	{
		const FQuadraSaveInfo& Info = Saves[i];
		const FString Details = Info.bReadable
			? FString::Printf(TEXT("%s · %s · v%s · salvo %s"), *Info.CityDate, *QuadraFormat::Money(Info.Money, Currency), *Info.GameVersion,
				*(Info.Modified + ToLocal).ToString(TEXT("%d/%m %H:%M")))
			: FString(TEXT("arquivo não abre (cortado ou de outro jogo)"));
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
				+ SVerticalBox::Slot().AutoHeight()[U.TextBlock(FText::FromString(Slot), U.FontSize, true, FSlateColor(U.Text))]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(FText::FromString(Details)).Font(U.Mono(U.LabelSize)).ColorAndOpacity(FSlateColor(Info.bReadable ? U.Label : U.Error)).AutoWrapText(true)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FQuadraUi::S2, 0.f)
			[
				U.Button(TAttribute<FText>::CreateLambda([this, Slot]()
				{
					const bool bArmed = ArmedConfirm == TEXT("apagar:") + Slot && FPlatformTime::Seconds() < ArmedUntil;
					return FText::FromString(bArmed ? TEXT("Apagar mesmo?") : TEXT("Apagar"));
				}), [this, Slot]()
				{
					if (!Confirm(TEXT("apagar:") + Slot) || !City.IsValid())
					{
						return;
					}
					FString Result;
					const bool bOk = City->DeleteSave(Slot, Result);
					ShowMessage(Result, bOk);
					RefreshSaves();
				}, nullptr, EQuadraButton::Quiet)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				U.Button(FText::FromString(TEXT("Carregar")), [this, Slot]()
				{
					FString Result;
					if (City.IsValid() && !City->LoadFromMenu(Slot, Result))
					{
						ShowMessage(FString::Printf(TEXT("Não carregou %s: %s"), *Slot, *Result), false);
					}
				}, nullptr, EQuadraButton::Normal, Info.bReadable, 110.f)
			]
		];
		SaveList->AddSlot().AutoHeight().Padding(0.f, 0.f, FQuadraUi::S3, FQuadraUi::S1)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				U.Button(FText::FromString(Slot), [this, Slot]() { if (SaveName.IsValid()) { SaveName->SetText(FText::FromString(Slot)); } }, nullptr, EQuadraButton::Quiet)
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(FQuadraUi::S2, 0.f, 0.f, 0.f)
			[
				SNew(STextBlock).Text(FText::FromString(Details)).Font(U.Mono(U.LabelSize)).ColorAndOpacity(FSlateColor(U.Label)).AutoWrapText(true)
			]
		];
	}
}

// ---------------------------------------------------------------- ações

void SQuadraMenus::ShowMessage(const FString& Text, bool bOk)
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
	FString Result;
	const bool bOk = City->SaveFromMenu(Slot, Result);
	ShowMessage(bOk ? FString::Printf(TEXT("Salvo como %s"), *Slot) : FString::Printf(TEXT("Não salvou: %s"), *Result), bOk);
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

FString SQuadraMenus::KeysText(EQuadraAction Action) const
{
	if (!City.IsValid() || !City->IsReady())
	{
		return FString();
	}
	TArray<FString> Names;
	for (const FKey& Key : City->GetInputConfig().Keys[static_cast<int32>(Action)])
	{
		Names.Add(KeyName(Key));
	}
	return FString::Join(Names, TEXT(", "));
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
	TArray<FString> Others;
	const FQuadraInputConfig Input = City->GetInputConfig();
	for (int32 i = 0; i < QuadraActionCount; ++i)
	{
		if (i != static_cast<int32>(Action) && Input.Keys[i].Contains(Key))
		{
			Others.Add(QuadraActionName(static_cast<EQuadraAction>(i)));
		}
	}
	ShowMessage(Others.Num() > 0
		? FString::Printf(TEXT("%s agora é %s, que também faz: %s"), QuadraActionName(Action), *KeyName(Key), *FString::Join(Others, TEXT(", ")))
		: FString::Printf(TEXT("%s agora é %s"), QuadraActionName(Action), *KeyName(Key)), Others.Num() == 0);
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
