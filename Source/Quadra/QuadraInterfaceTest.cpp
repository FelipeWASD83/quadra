// Scene "interface" of the test runner: every screen photographed with the layout beside it (for ui_check.py of the
// ui-de-jogo skill), and every button reached by mouse, keyboard and controller. Results in Saved/QuadraTeste.
//   -QuadraTelas=hud-clara,menu-principal   only these screens
//   -QuadraInterface=2.0                    interface size of the options
//   -QuadraSemNavegar                       photos only
#include "QuadraTestRunner.h"
#include "QuadraCameraPawn.h"
#include "QuadraCitySubsystem.h"
#include "QuadraHUD.h"
#include "QuadraNavigator.h"
#include "QuadraPlayerController.h"
#include "QuadraUi.h"
#include "SQuadraHud.h"
#include "SQuadraMenus.h"
#include "SQuadraPiece.h"
#include "Dom/JsonObject.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/HittestGrid.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

namespace QuadraInterfaceTest
{
	struct FScreen
	{
		const TCHAR* Name;
		TFunction<void()> Open;
		/** Over the city the keys only reach the buttons after Tab; the main menu has nothing behind it to go back to. */
		bool bHasBack = true;
	};

	struct FHand
	{
		const TCHAR* Name;
		TSet<FString> Screens;
		TArray<FString> Problems;
	};

	/** What is written on a button, to name it in a problem. */
	FString TextOf(const TSharedRef<SWidget>& Widget)
	{
		if (Widget->GetType() == FName(TEXT("STextBlock")))
		{
			return StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString();
		}
		FChildren* Kids = Widget->GetChildren();
		for (int32 i = 0; Kids && i < Kids->Num(); ++i)
		{
			const FString Found = TextOf(Kids->GetChildAt(i));
			if (!Found.IsEmpty())
			{
				return Found.Replace(TEXT("\n"), TEXT(" "));
			}
		}
		return FString();
	}

	TSharedPtr<SScrollBox> ScrollOf(const TSharedRef<SWidget>& Widget)
	{
		for (TSharedPtr<SWidget> Parent = Widget->GetParentWidget(); Parent.IsValid(); Parent = Parent->GetParentWidget())
		{
			if (Parent->GetType() == FName(TEXT("SScrollBox")))
			{
				return StaticCastSharedPtr<SScrollBox>(Parent);
			}
		}
		return nullptr;
	}

	void SendKey(const FKey& Key)
	{
		FSlateApplication& App = FSlateApplication::Get();
		const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
		App.ProcessKeyDownEvent(Event);
		App.ProcessKeyUpEvent(Event);
	}

	/** What the mouse finds at the middle of the button; empty when it is the button itself. */
	FString CoveredBy(const TSharedRef<SButton>& Button)
	{
		FSlateApplication& App = FSlateApplication::Get();
		const TSharedPtr<SWindow> Window = App.FindWidgetWindow(Button);
		if (!Window.IsValid())
		{
			return TEXT("no window");
		}
		const FVector2D Point = Button->GetPaintSpaceGeometry().GetAbsolutePositionAtCoordinates(FVector2D(0.5, 0.5));
		const FWidgetPath Path(Window->GetHittestGrid().GetBubblePath(Point, 0.f, false, 0));
		return !Path.IsValid() ? FString(TEXT("nothing")) : Path.ContainsWidget(&Button.Get()) ? FString() : Path.GetLastWidget()->GetTypeAsString();
	}

	struct FExport
	{
		TArray<TSharedPtr<FJsonValue>> Items;
		FVector2D Origin = FVector2D::ZeroVector;
		FSlateRect Clip;

		void Walk(const TSharedRef<SWidget>& Widget, const FString& Parent, bool bInButton, bool bDisabled, bool bUrgent, FSlateRect InClip)
		{
			if (!Widget->GetVisibility().IsVisible())
			{
				return;
			}
			const FName Type = Widget->GetType();
			const FSlateRect Rect = Widget->GetPaintSpaceGeometry().GetLayoutBoundingRect();
			bUrgent |= Widget->GetTag() == FName(TEXT("urgente"));
			bDisabled |= !Widget->IsEnabled();
			FString Id = Parent;
			const TCHAR* Kind = nullptr;
			FString Written;
			FLinearColor Color(0.f, 0.f, 0.f, 0.f);
			if (Type == FName(TEXT("SButton")))
			{
				Kind = TEXT("button");
				bInButton = true;
			}
			else if (Type == FName(TEXT("SQuadraPiece")) && !bInButton)
			{
				Kind = TEXT("panel");
			}
			else if (Type == FName(TEXT("STextBlock")))
			{
				const TSharedRef<STextBlock> Text = StaticCastSharedRef<STextBlock>(Widget);
				Written = Text->GetText().ToString();
				Kind = Written.TrimStartAndEnd().IsEmpty() ? nullptr : TEXT("text");
				Color = Text->GetColorAndOpacity().GetSpecifiedColor();
			}
			else if (Type == FName(TEXT("SImage")) && bInButton)
			{
				const FVector2D Size(Rect.Right - Rect.Left, Rect.Bottom - Rect.Top);
				if (Size.X > 12.0 && Size.X < 120.0 && FMath::IsNearlyEqual(Size.X, Size.Y, 2.0))
				{
					Kind = TEXT("icon");
				}
			}
			const bool bInside = Rect.Left >= InClip.Left - 2.f && Rect.Top >= InClip.Top - 2.f && Rect.Right <= InClip.Right + 2.f && Rect.Bottom <= InClip.Bottom + 2.f;
			if (Kind && bInside && Rect.Right - Rect.Left > 1.f && Rect.Bottom - Rect.Top > 1.f)
			{
				const TSharedRef<FJsonObject> Item = MakeShared<FJsonObject>();
				Id = FString::Printf(TEXT("%s%d"), Kind, Items.Num());
				Item->SetStringField(TEXT("id"), Id);
				Item->SetStringField(TEXT("kind"), Kind);
				TArray<TSharedPtr<FJsonValue>> Box;
				for (const double V : { Rect.Left - Origin.X, Rect.Top - Origin.Y, static_cast<double>(Rect.Right - Rect.Left), static_cast<double>(Rect.Bottom - Rect.Top) })
				{
					Box.Add(MakeShared<FJsonValueNumber>(FMath::RoundToInt(V)));
				}
				Item->SetArrayField(TEXT("rect"), Box);
				if (!Parent.IsEmpty())
				{
					Item->SetStringField(TEXT("parent"), Parent);
				}
				if (!Written.IsEmpty())
				{
					Item->SetStringField(TEXT("text"), Written);
				}
				if (Color.A > 0.f)
				{
					const FColor C = Color.ToFColorSRGB();
					Item->SetStringField(TEXT("color"), FString::Printf(TEXT("#%02x%02x%02x"), C.R, C.G, C.B));
				}
				if (Type == FName(TEXT("SButton")))
				{
					Item->SetBoolField(TEXT("interactive"), true);
				}
				if (bDisabled || (Color.A > 0.f && Color.A < 0.7f))
				{
					Item->SetStringField(TEXT("state"), TEXT("disabled"));
				}
				if (bUrgent)
				{
					Item->SetBoolField(TEXT("urgent"), true);
				}
				Items.Add(MakeShared<FJsonValueObject>(Item));
			}
			if (Type == FName(TEXT("SScrollBox")))
			{
				InClip = FSlateRect(FMath::Max(InClip.Left, Rect.Left), FMath::Max(InClip.Top, Rect.Top), FMath::Min(InClip.Right, Rect.Right), FMath::Min(InClip.Bottom, Rect.Bottom));
			}
			if (Type == FName(TEXT("SWidgetSwitcher")))
			{
				if (const TSharedPtr<SWidget> Active = StaticCastSharedRef<SWidgetSwitcher>(Widget)->GetActiveWidget())
				{
					Walk(Active.ToSharedRef(), Id, bInButton, bDisabled, bUrgent, InClip);
				}
				return;
			}
			FChildren* Kids = Widget->GetChildren();
			for (int32 i = 0; Kids && i < Kids->Num(); ++i)
			{
				Walk(Kids->GetChildAt(i), Id, bInButton, bDisabled, bUrgent, InClip);
			}
		}
	};

	FString Folder()
	{
		return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("QuadraTeste")));
	}

	void Save(const TSharedRef<FJsonObject>& Object, const FString& File)
	{
		FString Out;
		FJsonSerializer::Serialize(Object, TJsonWriterFactory<>::Create(&Out));
		FFileHelper::SaveStringToFile(Out, *FPaths::Combine(Folder(), File), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}

	void SaveLayout(const TArray<TSharedPtr<SWidget>>& Roots, const FString& Name)
	{
		FExport Export;
		const FIntPoint Size = GEngine->GameViewport->Viewport->GetSizeXY();
		Export.Clip = FSlateRect(0.f, 0.f, Size.X, Size.Y);
		for (const TSharedPtr<SWidget>& Root : Roots)
		{
			if (Root.IsValid())
			{
				Export.Walk(Root.ToSharedRef(), FString(), false, false, false, Export.Clip);
			}
		}
		const TSharedRef<FJsonObject> Layout = MakeShared<FJsonObject>();
		Layout->SetArrayField(TEXT("size"), { MakeShared<FJsonValueNumber>(Size.X), MakeShared<FJsonValueNumber>(Size.Y) });
		Layout->SetStringField(TEXT("screen"), Name);
		Layout->SetArrayField(TEXT("items"), Export.Items);
		Save(Layout, Name + TEXT(".layout.json"));
	}

	/** Every piece in every state, side by side. */
	TSharedRef<SWidget> PieceSheet(const TSharedRef<FQuadraUi>& Ui)
	{
		const FQuadraUi& U = *Ui;
		struct FState { const TCHAR* Name; TOptional<EQuadraPieceState> Show; bool bActive; bool bLocked; bool bEnabled; };
		const FState States[] = {
			{ TEXT("normal"), {}, false, false, true }, { TEXT("mouse em cima"), EQuadraPieceState::Hover, false, false, true },
			{ TEXT("em foco"), EQuadraPieceState::Focus, false, false, true }, { TEXT("apertado"), EQuadraPieceState::Pressed, false, false, true },
			{ TEXT("escolhido"), {}, true, false, true }, { TEXT("bloqueado, com motivo"), {}, false, true, true }, { TEXT("desligado"), {}, false, false, false } };
		const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
		auto Literal = [](const TCHAR* S) { return FText::AsCultureInvariant(S); };
		auto Row = [&](const TCHAR* Name, TFunction<TSharedRef<SWidget>(const FState&)> Make)
		{
			const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(190.f)[U.TextBlock(Literal(Name), U.FontSize, true, FSlateColor(U.Text))]];
			for (const FState& S : States)
			{
				Ui->SheetState = S.Show;
				Line->AddSlot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(300.f).HAlign(HAlign_Left)[Make(S)]];
			}
			Ui->SheetState.Reset();
			Rows->AddSlot().AutoHeight().Padding(0.f, 11.f)[Line];
		};
		Row(TEXT("Estado"), [&](const FState& S) { return U.TextBlock(Literal(S.Name), U.FontSize, false, FSlateColor(U.Dim)); });
		auto Piece = [&U, Literal](const FState& S, EQuadraButton Kind, const TCHAR* Label, float Size)
		{
			const TFunction<bool()> Active = [bOn = S.bActive]() { return bOn; };
			const TFunction<bool()> Locked = [bOn = S.bLocked]() { return bOn; };
			FQuadraPieceButton Args;
			Args.IsActive = Active;
			Args.IsLocked = Locked;
			Args.Enabled = S.bEnabled;
			Args.Kind = Kind;
			Args.Content = U.TextBlock(Literal(Label), Size, Kind == EQuadraButton::Primary, U.PieceInk(Active, Locked, Kind, S.bEnabled));
			return U.PieceButton(MoveTemp(Args));
		};
		Row(TEXT("Principal"), [&](const FState& S) { return Piece(S, EQuadraButton::Primary, TEXT("Continuar"), U.BigSize); });
		Row(TEXT("Comum"), [&](const FState& S) { return Piece(S, EQuadraButton::Normal, TEXT("Carregar"), U.FontSize); });
		Row(TEXT("Discreto"), [&](const FState& S) { return Piece(S, EQuadraButton::Quiet, TEXT("Detalhes"), U.FontSize); });
		Row(TEXT("Ladrilho"), [&](const FState& S)
		{
			const TFunction<bool()> Active = [bOn = S.bActive]() { return bOn; };
			const TFunction<bool()> Locked = [bOn = S.bLocked]() { return bOn; };
			return SNew(SBox).IsEnabled(S.bEnabled)[U.IconButton(TEXT("hospital"), Literal(TEXT("Hospital")), Literal(S.bLocked ? TEXT("5.000 moradores") : TEXT("$ 40.000")), nullptr, Active, Locked, 181.f)];
		});
		Row(TEXT("Mais e menos"), [&](const FState& S) { return U.Stepper([Literal]() { return Literal(TEXT("80%")); }, [](int32) {}, S.bEnabled && !S.bLocked, 70.f); });
		Row(TEXT("Barra"), [&](const FState& S) { return SNew(SBox).WidthOverride(200.f)[U.Bar([&S, Share = S.bEnabled ? 0.62 : 0.0]() { return Share; }, FSlateColor(U.Text))]; });
		Rows->AddSlot().AutoHeight().Padding(0.f, 16.f)[U.TextBlock(Literal(TEXT("Lista vazia: \"Nenhum save ainda.\"   Carregando: o contorno da prévia com \"Gerando o mapa\".   Erro: a frase em vermelho, com o que fazer.")), U.FontSize, false, FSlateColor(U.Dim))];
		Rows->AddSlot().AutoHeight()[U.TextBlock(Literal(TEXT("Não carregou Vila Nova: o arquivo está incompleto. Escolha outro save.")), U.FontSize, true, FSlateColor(U.Error))];
		return SNew(SOverlay)
			+ SOverlay::Slot()[SNew(SImage).Image(U.Solid()).ColorAndOpacity(U.PaperDark)]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[U.Panel(Rows, FMargin(32.f, 20.f))];
	}
}

/** Everything the scene remembers between frames. */
struct FQuadraInterfaceRun
{
	TArray<QuadraInterfaceTest::FScreen> Screens;
	QuadraInterfaceTest::FHand Mouse{ TEXT("mouse") }, Keyboard{ TEXT("teclado") }, Pad{ TEXT("controle") };
	int32 Screen = 0;
	int32 Step = 0;
	double Since = 0.0;
	TArray<TWeakPtr<SButton>> Queue;
	TSet<TWeakPtr<SButton>> Seen, Every;
	int32 Next = 0;
	TWeakPtr<SButton> Kept;
	FVector2D KeptAt = FVector2D::ZeroVector;
	bool bWithPad = false;
	TSharedPtr<FQuadraUi> SheetUi;
	TSharedPtr<SWidget> Sheet;
};

void AQuadraTestRunner::TickInterface()
{
	using namespace QuadraInterfaceTest;
	AQuadraPlayerController* PC = Controller();
	UQuadraCitySubsystem* C = City();
	AQuadraCameraPawn* Pawn = Camera();
	const AQuadraHUD* HudActor = PC ? Cast<AQuadraHUD>(PC->GetHUD()) : nullptr;
	if (!C || !C->IsReady() || !Pawn || !HudActor || !HudActor->GetHudWidget().IsValid() || !HudActor->GetMenusWidget().IsValid() || Phase >= 99)
	{
		return;
	}
	const TSharedPtr<SQuadraHud> Hud = HudActor->GetHudWidget();
	const TSharedPtr<SQuadraMenus> Menus = HudActor->GetMenusWidget();
	const TSharedPtr<FQuadraNavigator> Navigator = HudActor->GetNavigator();
	if (!Interface.IsValid())
	{
		if (Clock < 1.0)
		{
			return;
		}
		Interface = MakeShared<FQuadraInterfaceRun>();
		if (!LoadRobotCity(*C))
		{
			Quit();
			Phase = 99;
			return;
		}
		FQuadraUserSettings Settings = C->GetUserSettings();
		FParse::Value(FCommandLine::Get(), TEXT("QuadraInterface="), Settings.InterfaceSize);
		C->SetUserSettings(Settings);
		C->SetSpeedIndex(C->GetSim().GetClock().FindSpeed(TEXT("1x")));
		Console(TEXT("t.MaxFPS 30"));
		const FVector2D Home = C->GetSim().GetHomeCenter();
		auto City3D = [this, Pawn, Home](const TCHAR* Hour, const FVector2D& Offset, double Yaw, double Distance, double Pitch)
		{
			Console(*FString::Printf(TEXT("quadra.Hora %s"), Hour));
			Console(TEXT("quadra.Clima limpo"));
			Pawn->SetView(Home + Offset, Yaw, Distance);
			Pawn->SetPitch(Pitch);
		};
		auto Budget = [C, HudActor](EQuadraBudgetTab Tab) { return [C, HudActor, Tab]() { C->CloseMenu(); C->SetBudgetVisible(true); HudActor->GetHudWidget()->SetBudgetTab(Tab); }; };
		auto Menu = [C](EQuadraMenu M) { return [C, M]() { C->SetBudgetVisible(false); C->CloseMenu(); C->OpenMenu(EQuadraMenu::Pause); if (M != EQuadraMenu::Pause) { C->OpenMenu(M); } }; };
		auto Settings2 = [C, Menu](EQuadraSettingsTab Tab) { return [C, Open = Menu(EQuadraMenu::Settings), Tab]() { Open(); C->SetSettingsTab(static_cast<int32>(Tab)); }; };
		TArray<FScreen>& S = Interface->Screens;
		S.Add({ TEXT("hud-clara"), [=]() { City3D(TEXT("11.0"), FVector2D(160.0, 120.0), 130.0, 520.0, 40.0); PC->ChooseBarSlot(5); } });
		S.Add({ TEXT("hud-escura"), [=]() { City3D(TEXT("23.5"), FVector2D(40.0, -40.0), 215.0, 260.0, 32.0); PC->SetActiveTool(EQuadraTool::Select); HudActor->GetHudWidget()->SetOpenCategory(INDEX_NONE); } });
		S.Add({ TEXT("hud-cheia"), [=]() { City3D(TEXT("11.0"), FVector2D(0.0, 0.0), 35.0, 900.0, 50.0); C->SetMapMode(EQuadraMap::Traffic); PC->ChooseBarSlot(2); } });
		S.Add({ TEXT("mapas"), [=]() { C->SetMapMode(EQuadraMap::None); HudActor->GetHudWidget()->SetOpenCategory(INDEX_NONE); HudActor->GetHudWidget()->SetMapPickerOpen(true); } });
		S.Add({ TEXT("orcamento-impostos"), Budget(EQuadraBudgetTab::Taxes) });
		S.Add({ TEXT("orcamento-verbas"), Budget(EQuadraBudgetTab::Funding) });
		S.Add({ TEXT("orcamento-politicas"), Budget(EQuadraBudgetTab::Policies) });
		S.Add({ TEXT("orcamento-banco"), Budget(EQuadraBudgetTab::Bank) });
		S.Add({ TEXT("menu-principal"), Menu(EQuadraMenu::Main), false });
		S.Add({ TEXT("pausa"), Menu(EQuadraMenu::Pause) });
		static const TCHAR* TabNames[] = { TEXT("config-graficos"), TEXT("config-audio"), TEXT("config-idioma"), TEXT("config-camera"), TEXT("config-teclas"), TEXT("config-jogo") };
		static_assert(UE_ARRAY_COUNT(TabNames) == static_cast<int32>(EQuadraSettingsTab::Count));
		for (int32 i = 0; i < UE_ARRAY_COUNT(TabNames); ++i)
		{
			S.Add({ TabNames[i], Settings2(static_cast<EQuadraSettingsTab>(i)) });
		}
		S.Add({ TEXT("carregar"), Menu(EQuadraMenu::Load) });
		S.Add({ TEXT("salvar"), Menu(EQuadraMenu::Save) });
		S.Add({ TEXT("cidade-nova"), [C]() { C->SetBudgetVisible(false); C->CloseMenu(); C->OpenMenu(EQuadraMenu::Main); C->OpenWorldCreation(); } });
		S.Add({ TEXT("fim-de-jogo"), Menu(EQuadraMenu::GameOver), false });
		S.Add({ TEXT("pecas"), [this, C]()
		{
			C->CloseMenu();
			Interface->SheetUi = FQuadraUi::Create(C);
			Interface->Sheet = SNew(SBox).Visibility(EVisibility::HitTestInvisible)[PieceSheet(Interface->SheetUi.ToSharedRef())];
			GetWorld()->GetGameViewport()->AddViewportWidgetContent(Interface->Sheet.ToSharedRef(), 100);
		}, false });
		FString Only;
		TArray<FString> Wanted;
		if (FParse::Value(FCommandLine::Get(), TEXT("QuadraTelas="), Only, false) && Only.ParseIntoArray(Wanted, TEXT(",")) > 0)
		{
			S.RemoveAll([&Wanted](const FScreen& Screen) { return !Wanted.Contains(Screen.Name); });
		}
		Interface->Since = Clock;
		return;
	}

	FQuadraInterfaceRun& Run = *Interface;
	const double Waited = Clock - Run.Since;
	if (!Run.Screens.IsValidIndex(Run.Screen))
	{
		const TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
		for (const FHand* Hand : { &Run.Mouse, &Run.Keyboard, &Run.Pad })
		{
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetNumberField(TEXT("telas"), Hand->Screens.Num());
			TArray<TSharedPtr<FJsonValue>> Problems;
			for (const FString& P : Hand->Problems)
			{
				Problems.Add(MakeShared<FJsonValueString>(P));
			}
			Entry->SetArrayField(TEXT("problemas"), Problems);
			Result->SetObjectField(Hand->Name, Entry);
			Check(Problems.Num() == 0, FString::Printf(TEXT("%s chega em tudo em %d telas (%d problema(s))%s%s"), Hand->Name, Hand->Screens.Num(), Problems.Num(),
				Problems.Num() ? TEXT(": ") : TEXT(""), *FString::Join(Hand->Problems, TEXT(" | "))));
		}
		if (Run.Mouse.Screens.Num() > 0)
		{
			Save(Result, TEXT("navegacao.json"));
		}
		Phase = 99;
		Quit();
		return;
	}
	const FScreen& Screen = Run.Screens[Run.Screen];
	const FString Name = Screen.Name;
	const bool bCity = Name.StartsWith(TEXT("hud-"));
	auto Go = [this, &Run](int32 Step) { Run.Step = Step; Run.Since = Clock; };
	auto NextScreen = [&Run, Go]() { ++Run.Screen; Go(0); };
	switch (Run.Step)
	{
	case 0:
		if (Waited > (Run.Screen == 0 ? 6.0 : 0.35))
		{
			Navigator->ClearFocus();
			Screen.Open();
			Go(1);
		}
		break;
	case 1:
		// The city needs a few seconds to settle light and streaming; a screen of the interface, a few frames.
		if (Waited > (bCity ? 4.0 : Name == TEXT("cidade-nova") ? 2.5 : 0.8))
		{
			TArray<FString> Cut;
			FindOverflow(Hud, Cut);
			FindOverflow(Menus, Cut);
			Check(Cut.Num() == 0, FString::Printf(TEXT("%s: nenhum texto cortado%s%s"), *Name, Cut.Num() ? TEXT(": ") : TEXT(""), *FString::Join(Cut, TEXT(" | "))));
			SaveLayout(Run.Sheet.IsValid() ? TArray<TSharedPtr<SWidget>>{ Run.Sheet } : C->IsMenuOpen() ? TArray<TSharedPtr<SWidget>>{ Menus } : TArray<TSharedPtr<SWidget>>{ Hud }, Name);
			Photo(Name);
			Go(2);
		}
		break;
	case 2:
		if (Waited < 0.3)
		{
			break;
		}
		if (Run.Sheet.IsValid() || FParse::Param(FCommandLine::Get(), TEXT("QuadraSemNavegar")))
		{
			NextScreen();
			break;
		}
		Run.Queue.Reset();
		Run.Seen.Reset();
		Run.Every.Reset();
		Run.Next = 0;
		// The walk starts where the player starts: Tab over the city, the first arrow on a screen.
		SendKey(EKeys::Tab);
		if (const TSharedPtr<SButton> First = Navigator->GetFocused())
		{
			Run.Queue.Add(First);
			Run.Seen.Add(First);
			Navigator->FocusOn(First);
			Go(3);
		}
		else
		{
			Run.Keyboard.Problems.Add(Name + TEXT(": Tab não achou nenhum botão"));
			NextScreen();
		}
		break;
	case 3:
	{
		const TSharedPtr<SButton> Now = Run.Queue[Run.Next].Pin();
		if (Now.IsValid())
		{
			for (const TSharedRef<SButton>& B : Navigator->Reachable())
			{
				Run.Every.Add(B);
			}
			const FString Cover = CoveredBy(Now.ToSharedRef());
			if (!Cover.IsEmpty())
			{
				Run.Mouse.Problems.Add(FString::Printf(TEXT("%s: \"%s\" coberto por %s"), *Name, *TextOf(Now.ToSharedRef()), *Cover));
			}
			// The same four moves with the arrows and with the D-pad have to land on the same button.
			static const TPair<FKey, FKey> Keys[] = { { EKeys::Up, EKeys::Gamepad_DPad_Up }, { EKeys::Down, EKeys::Gamepad_DPad_Down }, { EKeys::Left, EKeys::Gamepad_DPad_Left }, { EKeys::Right, EKeys::Gamepad_DPad_Right } };
			for (const TPair<FKey, FKey>& Pair : Keys)
			{
				Navigator->FocusOn(Now);
				SendKey(Pair.Key);
				const TSharedPtr<SButton> ByKey = Navigator->GetFocused();
				Navigator->FocusOn(Now);
				SendKey(Pair.Value);
				if (Navigator->GetFocused() != ByKey)
				{
					Run.Pad.Problems.Add(FString::Printf(TEXT("%s: %s leva a outro botão que a seta"), *Name, *Pair.Value.ToString()));
				}
				if (ByKey.IsValid() && !Run.Seen.Contains(ByKey))
				{
					Run.Seen.Add(ByKey);
					Run.Queue.Add(ByKey);
				}
			}
		}
		if (++Run.Next < Run.Queue.Num())
		{
			// Scrolls to it now; the walk goes on from there on the next frame.
			Navigator->FocusOn(Run.Queue[Run.Next].Pin());
			break;
		}
		for (const TWeakPtr<SButton>& B : Run.Every)
		{
			const TSharedPtr<SButton> Pinned = B.Pin();
			if (Pinned.IsValid() && !Run.Seen.Contains(B))
			{
				const FString Problem = FString::Printf(TEXT("%s: não chega em \"%s\""), *Name, *TextOf(Pinned.ToSharedRef()));
				Run.Keyboard.Problems.Add(Problem);
				Run.Pad.Problems.Add(Problem);
			}
		}
		UE_LOG(LogTemp, Display, TEXT("QUADRA: %s: %d botões percorridos"), *Name, Run.Queue.Num());
		for (FHand* Hand : { &Run.Mouse, &Run.Keyboard, &Run.Pad })
		{
			Hand->Screens.Add(Name);
		}
		Run.bWithPad = false;
		Go(Screen.bHasBack ? 4 : 7);
		break;
	}
	case 4:
	{
		// Out and in again, once with each hand: the focus has to come back to the button it was on.
		// The list of saves may have been made again since the walk: only a living button serves.
		const TArray<TSharedRef<SButton>> Living = Navigator->Reachable();
		if (Living.IsEmpty())
		{
			(Run.bWithPad ? Run.Pad : Run.Keyboard).Problems.Add(Name + TEXT(": nenhum botão ao alcance"));
			Go(7);
			break;
		}
		Run.Kept = Living[Living.Num() / 2];
		Run.KeptAt = FVector2D(Run.Kept.Pin()->GetCachedGeometry().GetLayoutBoundingRect().GetCenter());
		Navigator->FocusOn(Run.Kept.Pin());
		SendKey(Run.bWithPad ? EKeys::Gamepad_FaceButton_Right : EKeys::Escape);
		Go(5);
		break;
	}
	case 5:
		if (Waited > 0.15)
		{
			FHand& Hand = Run.bWithPad ? Run.Pad : Run.Keyboard;
			const TSharedPtr<SButton> Kept = Run.Kept.Pin();
			const bool bLeft = bCity ? !Navigator->IsFocusVisible() : !Kept.IsValid() || !Navigator->Reachable().Contains(Kept.ToSharedRef());
			if (!bLeft)
			{
				Hand.Problems.Add(Name + TEXT(": voltar não sai da tela"));
			}
			if (!bCity)
			{
				Screen.Open();
			}
			Go(6);
		}
		break;
	case 6:
		if (Waited > 0.3)
		{
			if (!Navigator->IsFocusVisible())
			{
				SendKey(EKeys::Tab);
			}
			else
			{
				Navigator->FocusDefault();
			}
			// The list of saves is made again when it opens: what counts is being on the same place.
			const TSharedPtr<SButton> Back = Navigator->GetFocused();
			if (!Back.IsValid() || (Back != Run.Kept.Pin() && FVector2D::Distance(FVector2D(Back->GetCachedGeometry().GetLayoutBoundingRect().GetCenter()), Run.KeptAt) > 30.0))
			{
				(Run.bWithPad ? Run.Pad : Run.Keyboard).Problems.Add(Name + TEXT(": o foco não voltou para onde estava"));
			}
			if (Run.bWithPad)
			{
				Go(7);
			}
			else
			{
				Run.bWithPad = true;
				Go(4);
			}
		}
		break;
	default:
		Hud->SetMapPickerOpen(false);
		NextScreen();
		break;
	}
}
