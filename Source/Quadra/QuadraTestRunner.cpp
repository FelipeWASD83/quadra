#include "QuadraTestRunner.h"
#include "QuadraWorldPreview.h"
#include "Transit.h"
#include "Education.h"
#include "QuadraTransitRenderer.h"
#include "QuadraCivicRenderer.h"
#include "Condo.h"
#include "Unlocks.h"
#include "QuadraCameraPawn.h"
#include "QuadraCitySubsystem.h"
#include "QuadraPlayerController.h"
#include "QuadraRoadRenderer.h"
#include "QuadraZoneRenderer.h"
#include "QuadraTools.h"
#include "QuadraTrafficRenderer.h"
#include "QuadraMapRenderer.h"
#include "QuadraAudio.h"
#include "QuadraHUD.h"
#include "SQuadraHud.h"
#include "QuadraFormat.h"
#include "SQuadraMenus.h"
#include "QuadraUserSettings.h"
#include "Widgets/Text/STextBlock.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWindow.h"
#include "Input/HittestGrid.h"
#include "Internationalization/Culture.h"
#include "QuadraTerrainRenderer.h"
#include "QuadraWorldVisuals.h"
#include "HAL/FileManager.h"
#include "QuadraPhotoMode.h"
#include "UObject/UObjectIterator.h"
#include "Components/SkeletalMeshComponent.h"
#include "QuadraPedestrianRenderer.h"
#include "QuadraTreeRenderer.h"
#include "RoadCommands.h"
#include "LandCommands.h"
#include "RoadPlanner.h"
#include "RoadProfile.h"
#include "ServiceCommands.h"
#include "EngineUtils.h"
#include "QuadraSimLog.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RHI.h"
#include "RenderCore.h"
#include "UnrealClient.h"

namespace
{
	FString OutputDirectory()
	{
		return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("QuadraTeste")));
	}

	float Median(TArray<float> Values)
	{
		if (Values.Num() == 0)
		{
			return 0.f;
		}
		Values.Sort();
		return Values[Values.Num() / 2];
	}
}

AQuadraTestRunner::AQuadraTestRunner()
{
	PrimaryActorTick.bCanEverTick = true;
	FParse::Value(FCommandLine::Get(), TEXT("QuadraTeste="), Scene);
}

bool AQuadraTestRunner::IsRequested()
{
	FString Requested;
	return FParse::Value(FCommandLine::Get(), TEXT("QuadraTeste="), Requested) && !Requested.IsEmpty();
}

void AQuadraTestRunner::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;
	PhaseAtTickStart = Phase;
	if (AQuadraPlayerController* PC = Controller())
	{
		PC->SetEdgeScrollAllowed(false);
	}
	// Dados com erro deixam a partida parada e o roteiro esperando para sempre: falha e sai.
	if (Phase == 0 && Clock > 20.0)
	{
		const UQuadraCitySubsystem* CitySubsystem = City();
		if (!CitySubsystem || !CitySubsystem->IsReady())
		{
			Check(false, TEXT("a simulação não ficou pronta em 20 s (dados com erro? veja o LogCity)"));
			Quit();
			Phase = 999;
			return;
		}
	}

	if (Scene == TEXT("hud"))
	{
		TickHud();
	}
	else if (Scene == TEXT("camera"))
	{
		TickCamera();
	}
	else if (Scene == TEXT("fps"))
	{
		TickFps(DeltaSeconds);
	}
	else if (Scene == TEXT("estradas"))
	{
		TickRoads();
	}
	else if (Scene == TEXT("zonas"))
	{
		TickZones();
	}
	else if (Scene == TEXT("economia"))
	{
		TickEconomy();
	}
	else if (Scene == TEXT("servicos"))
	{
		TickServices();
	}
	else if (Scene == TEXT("trafego"))
	{
		TickTraffic();
	}
	else if (Scene == TEXT("progressao"))
	{
		TickProgression();
	}
	else if (Scene == TEXT("menus"))
	{
		TickMenus();
	}
	else if (Scene == TEXT("idiomas"))
	{
		TickLanguages();
	}
	else if (Scene == TEXT("terreno"))
	{
		TickTerrain();
	}
	else if (Scene == TEXT("politica"))
	{
		TickPolitics();
	}
	else if (Scene == TEXT("noite"))
	{
		TickNight();
	}
	else if (Scene == TEXT("arvores"))
	{
		TickTrees();
	}
	else if (Scene == TEXT("gente"))
	{
		TickPeople();
	}
	else if (Scene == TEXT("clima"))
	{
		TickWeather();
	}
	else if (Scene == TEXT("ultra"))
	{
		TickUltra();
	}
	else if (Scene == TEXT("arte"))
	{
		TickArt();
	}
	else if (Scene == TEXT("clique"))
	{
		TickClicks();
	}
	else if (Scene == TEXT("estradas2"))
	{
		TickRoads2();
	}
	else if (Scene == TEXT("classes"))
	{
		TickClasses();
	}
	else if (Scene == TEXT("servicos2"))
	{
		TickServices2();
	}
	else if (Scene == TEXT("onibus"))
	{
		TickBuses();
	}
	else if (Scene == TEXT("educacao"))
	{
		TickEducation();
	}
	else if (Scene == TEXT("governo"))
	{
		TickGovernment();
	}
	else if (Scene == TEXT("mundo"))
	{
		TickWorld();
	}
	else if (Scene == TEXT("criacao"))
	{
		TickCreation();
	}
	else if (Scene == TEXT("robo"))
	{
		TickRobot();
	}
	else if (Scene == TEXT("fpsrobo"))
	{
		TickRobotFps(DeltaSeconds);
	}
	else if (Scene == TEXT("historico"))
	{
		TickHistory();
	}
	else if (Phase == 0)
	{
		Check(false, FString::Printf(TEXT("cena de teste \"%s\" não existe (hud, camera, fps, estradas, zonas, economia, servicos, trafego, progressao, menus, idiomas, terreno, politica, noite, arvores, gente, clima, ultra, arte, clique, estradas2, classes, servicos2, onibus, educacao, governo, mundo, criacao, robo, fpsrobo)"), *Scene));
		Quit();
		Phase = 1;
	}
}

void AQuadraTestRunner::TickHud()
{
	UQuadraCitySubsystem* CitySubsystem = City();
	if (!CitySubsystem || !CitySubsystem->IsReady())
	{
		if (Phase == 0 && Clock > 3.0)
		{
			Check(false, TEXT("a simulação não ficou pronta (dados com erro?)"));
			Quit();
			Phase = 99;
		}
		return;
	}
	FCitySimulation& Sim = CitySubsystem->GetSim();

	if (At(0, 1.0))
	{
		if (AQuadraPlayerController* PC = Controller())
		{
			PC->SetActiveTool(EQuadraTool::Road);
		}
		++Phase;
	}
	if (At(1, 2.5))
	{
		Photo(TEXT("hud"));
		CitySubsystem->SetOverlayVisible(true);
		CitySubsystem->SetSpeedIndex(Sim.GetClock().FindSpeed(TEXT("4x")));
		++Phase;
	}
	if (At(2, 5.0))
	{
		Photo(TEXT("overlay-4x"));
		Check(Sim.GetClock().GetDayIndex() > 0, FString::Printf(TEXT("o tempo andou em 4x (dia %lld, passo %lld)"), Sim.GetClock().GetDayIndex(), Sim.GetClock().GetStepIndex()));
		FText Message;
		const bool bSaved = CitySubsystem->SaveGame(TEXT("_roteiro-hud"), Message);
		Check(bSaved, FString::Printf(TEXT("salvar (%s)"), *Message.ToString()));
		SavedMoney = Sim.GetMoney();
		MoneyBeforeCommand = Sim.GetMoney();
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("quadra.Dinheiro 12345"), *GLog, GetWorld());
		++Phase;
	}
	if (At(3, 5.3))
	{
		Check(Sim.GetMoney() == MoneyBeforeCommand + 12345, FString::Printf(TEXT("quadra.Dinheiro pela fila (%lld -> %lld)"), MoneyBeforeCommand, Sim.GetMoney()));
		FText Message;
		const bool bLoaded = CitySubsystem->LoadGame(TEXT("_roteiro-hud"), Message);
		Check(bLoaded && Sim.GetMoney() == SavedMoney, FString::Printf(TEXT("carregar volta o dinheiro (%s, %lld)"), *Message.ToString(), Sim.GetMoney()));
		// O save do roteiro não fica na lista do jogador.
		CitySubsystem->DeleteSave(TEXT("_roteiro-hud"), Message);
		FString Path;
		CitySubsystem->DumpState(true, Path);
		Check(FPaths::FileExists(Path), FString::Printf(TEXT("quadra.Estado arquivo gravou %s"), *Path));
		CitySubsystem->SetGraphicsPanelVisible(true);
		++Phase;
	}
	if (At(4, 6.0))
	{
		Photo(TEXT("graficos"));
		FQuadraGraphics& Graphics = CitySubsystem->GetGraphics();
		const FString Before = Graphics.Describe();
		Check(!Before.IsEmpty(), FString::Printf(TEXT("gráficos aplicados: %s"), *Before));
		// Geração de quadros só muda onde a placa aceita; onde não aceita, o painel diz por quê e nada muda.
		const FString FrameGenBlocked = Graphics.GetBlockedReason(EQuadraGraphicsOption::FrameGen).ToString();
		const EQuadraFrameGen FrameGenBefore = Graphics.GetSettings().FrameGen;
		Graphics.Step(EQuadraGraphicsOption::FrameGen, 1);
		Check(FrameGenBlocked.IsEmpty() || Graphics.GetSettings().FrameGen == FrameGenBefore,
			FString::Printf(TEXT("geração de quadros: %s"), FrameGenBlocked.IsEmpty() ? *Graphics.GetValue(EQuadraGraphicsOption::FrameGen).ToString() : *FrameGenBlocked));
		Graphics.Step(EQuadraGraphicsOption::FrameGen, -1);
		++Phase;
	}
	if (At(5, 6.3))
	{
		// Troca a suavização até cair no TSR e confere que o motor recebeu.
		FQuadraGraphics& Graphics = CitySubsystem->GetGraphics();
		const EQuadraAntiAliasing Start = Graphics.GetSettings().AntiAliasing;
		for (int32 i = 0; i < 3 && Graphics.GetSettings().AntiAliasing != EQuadraAntiAliasing::TSR; ++i)
		{
			Graphics.Step(EQuadraGraphicsOption::AntiAliasing, 1);
		}
		const IConsoleVariable* Method = IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod"));
		const IConsoleVariable* DLSS = IConsoleManager::Get().FindConsoleVariable(TEXT("r.NGX.DLSS.Enable"));
		Check(Method && Method->GetInt() == 4 && (!DLSS || DLSS->GetInt() == 0), FString::Printf(TEXT("TSR ligado e DLSS desligado: %s"), *Graphics.Describe()));
		while (Graphics.GetSettings().AntiAliasing != Start)
		{
			Graphics.Step(EQuadraGraphicsOption::AntiAliasing, 1);
		}
		++Phase;
	}
	if (At(6, 6.8))
	{
		// Teclas 1 a 8 na ordem da barra: 1 Selecionar, 2 Demolir, 3 Estradas, 4 Zoneamento...
		const FQuadraInputConfig Input = CitySubsystem->GetInputConfig();
		const FKey Expected[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero };
		bool bKeysInOrder = true;
		for (int32 Slot = 0; Slot < QuadraBarSlotCount; ++Slot)
		{
			const TArray<FKey>& Keys = Input.Keys[static_cast<int32>(QuadraBarAction(Slot))];
			bKeysInOrder &= Keys.Num() > 0 && Keys[0] == Expected[Slot];
		}
		Check(bKeysInOrder, TEXT("teclas 1 a 0 nas posições da barra"));
		CitySubsystem->SetGraphicsPanelVisible(false);
		CitySubsystem->SetOverlayVisible(false);
		if (AQuadraPlayerController* PC = Controller())
		{
			PC->ChooseBarSlot(5);
		}
		++Phase;
	}
	if (At(7, 7.2))
	{
		const AQuadraHUD* HudActor = Controller() ? Cast<AQuadraHUD>(Controller()->GetHUD()) : nullptr;
		const TSharedPtr<SQuadraHud> Widget = HudActor ? HudActor->GetHudWidget() : nullptr;
		AQuadraPlayerController* PC = Controller();
		Check(PC && PC->GetActiveTool() == EQuadraTool::Zone && Widget.IsValid() && Widget->GetOpenCategory() == 3,
			FString::Printf(TEXT("botão 6 da barra pega o zoneamento e abre o submenu dele (ferramenta %d, submenu %d)"),
				PC ? static_cast<int32>(PC->GetActiveTool()) : -1, Widget.IsValid() ? Widget->GetOpenCategory() : -2));
		if (PC)
		{
			PC->ChooseBarSlot(1);
		}
		Check(PC && PC->GetActiveTool() == EQuadraTool::Demolish, TEXT("botão 2 da barra é o Demolir"));
		if (Widget.IsValid())
		{
			Widget->SetMapPickerOpen(true);
		}
		CitySubsystem->SetMapMode(EQuadraMap::LandValue);
		++Phase;
	}
	if (At(8, 7.8))
	{
		Photo(TEXT("hud-mapas"));
		++Phase;
	}
	if (At(9, 8.0))
	{
		// Ciclo 11: o submenu do zoneamento aberto, com as zonas de densidade (o monitor em pé é o mais estreito).
		const AQuadraHUD* HudActor = Controller() ? Cast<AQuadraHUD>(Controller()->GetHUD()) : nullptr;
		if (const TSharedPtr<SQuadraHud> Widget = HudActor ? HudActor->GetHudWidget() : nullptr)
		{
			Widget->SetMapPickerOpen(false);
		}
		CitySubsystem->SetMapMode(EQuadraMap::None);
		if (AQuadraPlayerController* PC = Controller())
		{
			PC->ChooseBarSlot(5);
		}
		++Phase;
	}
	if (At(10, 8.6))
	{
		Photo(TEXT("hud-zonas"));
		++Phase;
	}
	if (At(11, 8.8))
	{
		Quit();
		++Phase;
	}
}

void AQuadraTestRunner::TickMenus()
{
	AQuadraCameraPawn* Pawn = Camera();
	AQuadraPlayerController* PC = Controller();
	UQuadraCitySubsystem* C = City();
	const AQuadraHUD* Hud = PC ? Cast<AQuadraHUD>(PC->GetHUD()) : nullptr;
	if (!Pawn || !PC || !C || !C->IsReady() || !Hud || !Hud->GetMenusWidget().IsValid())
	{
		if (Phase == 0 && Clock > 3.0)
		{
			Check(false, TEXT("a cidade, o HUD ou os menus não ficaram prontos"));
			Quit();
			Phase = 99;
		}
		return;
	}
	const TSharedPtr<SQuadraMenus> Menus = Hud->GetMenusWidget();
	const TSharedPtr<SQuadraHud> HudWidget = Hud->GetHudWidget();
	const AQuadraAudio* Audio = C->GetAudio();
	FCityClock& SimClock = C->GetSim().GetClock();
	// Saves do roteiro: nome com _ na frente para não confundir com os do jogador, e apagados no fim.
	static const TCHAR* SlotA = TEXT("_roteiro-a");
	static const TCHAR* SlotB = TEXT("_roteiro-b");

	if (At(0, 1.0))
	{
		Check(!C->IsMenuOpen(), TEXT("roteiro de teste começa sem menu"));
		Console(TEXT("quadra.Dinheiro 1000000"));
		Console(TEXT("quadra.Estrada -200 0 200 0"));
		Console(TEXT("quadra.Estrada 0 -160 0 160"));
		// Repetida: a simulação recusa (o console só confere o formato) e toca o som de recusa.
		FRoadRequest Repeated;
		Repeated.From = FVector2D(-200.0, 0.0);
		Repeated.To = FVector2D(200.0, 0.0);
		C->Enqueue(MakeUnique<FCmdBuildRoad>(Repeated));
		Pawn->SetView(FVector2D(0.0, 0.0), 40.0, 520.0);
		++Phase;
	}
	if (At(1, 1.8))
	{
		Check(Audio && Audio->GetPlayCount(EQuadraSound::Build) > 0, FString::Printf(TEXT("som de construir tocou (%d)"), Audio ? Audio->GetPlayCount(EQuadraSound::Build) : -1));
		Check(Audio && Audio->GetPlayCount(EQuadraSound::Refused) > 0, FString::Printf(TEXT("som de recusa tocou (%d)"), Audio ? Audio->GetPlayCount(EQuadraSound::Refused) : -1));
		Check(HudWidget.IsValid() && HudWidget->GetRulerMeters() > 0.0, FString::Printf(TEXT("régua de escala: %.0f m"), HudWidget.IsValid() ? HudWidget->GetRulerMeters() : -1.0));
		Photo(TEXT("hud-prancheta"));
		++Phase;
	}
	// A foto pega o quadro seguinte: cada troca de tela fica numa fase própria, depois da foto anterior.
	if (At(2, 2.2))
	{
		FText Message;
		Check(C->SaveGame(SlotA, Message) && C->SaveGame(SlotB, Message), FString::Printf(TEXT("dois saves para a lista (%s)"), *Message.ToString()));
		RunningSpeedBefore = SimClock.GetSpeedIndex();
		PC->SetActiveTool(EQuadraTool::Road);
		C->OpenMenu(EQuadraMenu::Main);
		++Phase;
	}
	if (At(3, 2.6))
	{
		Photo(TEXT("menu-principal"));
		Check(SimClock.IsPaused(), TEXT("menu aberto para o tempo"));
		++Phase;
	}
	if (At(4, 3.0)) { C->OpenMenu(EQuadraMenu::Pause); ++Phase; }
	if (At(5, 3.4)) { Photo(TEXT("menu-pausa")); ++Phase; }
	if (At(6, 3.8)) { C->OpenMenu(EQuadraMenu::Settings); Menus->SetTab(EQuadraSettingsTab::Video); ++Phase; }
	if (At(7, 4.2)) { Photo(TEXT("config-graficos")); ++Phase; }
	if (At(8, 4.6)) { Menus->SetTab(EQuadraSettingsTab::Audio); ++Phase; }
	if (At(9, 5.0)) { Photo(TEXT("config-audio")); ++Phase; }
	if (At(10, 5.4))
	{
		Menus->SetTab(EQuadraSettingsTab::Camera);
		const double BasePan = C->GetPresentation().Camera.PanSpeedPerDistance;
		FQuadraUserSettings Settings = C->GetUserSettings();
		Settings.PanSpeed = 2.f;
		C->SetUserSettings(Settings);
		Check(FMath::IsNearlyEqual(C->GetCameraConfig().PanSpeedPerDistance, BasePan * 2.0), TEXT("velocidade da câmera 2x chega na câmera"));
		++Phase;
	}
	if (At(11, 5.8)) { Photo(TEXT("config-camera")); ++Phase; }
	if (At(12, 6.2))
	{
		Menus->SetTab(EQuadraSettingsTab::Controls);
		Menus->SimulateRebind(EQuadraAction::NextMap, EKeys::N);
		const TArray<FKey>& Keys = C->GetInputConfig().Keys[static_cast<int32>(EQuadraAction::NextMap)];
		Check(Keys.Num() == 1 && Keys[0] == EKeys::N, TEXT("trocar a tecla do mapa para N"));
		++Phase;
	}
	if (At(13, 6.6)) { Photo(TEXT("config-teclas")); ++Phase; }
	// Ciclo 13: a aba Jogo, com o salvamento automático.
	if (At(14, 6.8)) { Menus->SetTab(EQuadraSettingsTab::Game); ++Phase; }
	if (At(15, 7.0)) { Photo(TEXT("config-jogo")); ++Phase; }
	if (At(16, 7.0))
	{
		C->ResetUserSettings();
		const TArray<FKey>& Keys = C->GetInputConfig().Keys[static_cast<int32>(EQuadraAction::NextMap)];
		Check(Keys.Num() == 1 && Keys[0] == EKeys::M, TEXT("restaurar volta a tecla do mapa para M"));
		Check(FMath::IsNearlyEqual(C->GetUserSettings().PanSpeed, C->GetUserDefaults().PanSpeed), TEXT("restaurar volta a velocidade da câmera"));
		C->BackFromMenu();
		Check(C->GetMenu() == EQuadraMenu::Pause, TEXT("voltar das configurações cai na pausa"));
		C->OpenMenu(EQuadraMenu::Load);
		++Phase;
	}
	if (At(17, 7.4))
	{
		Photo(TEXT("menu-carregar"));
		Check(Menus->GetSaveRows() >= 2, FString::Printf(TEXT("a lista de saves mostra os do roteiro (%d linhas)"), Menus->GetSaveRows()));
		++Phase;
	}
	if (At(18, 7.8)) { C->BackFromMenu(); C->OpenMenu(EQuadraMenu::Save); ++Phase; }
	if (At(19, 8.2))
	{
		Photo(TEXT("menu-salvar"));
		++Phase;
	}
	if (At(20, 8.6))
	{
		FText Message;
		Check(C->SaveFromMenu(SlotA, Message), FString::Printf(TEXT("salvar pelo menu (%s)"), *Message.ToString()));
		Check(SimClock.IsPaused(), TEXT("salvar pelo menu não solta a pausa"));
		Check(C->LoadFromMenu(SlotA, Message), FString::Printf(TEXT("carregar pelo menu (%s)"), *Message.ToString()));
		++Phase;
	}
	if (At(21, 9.0))
	{
		Check(!C->IsMenuOpen(), TEXT("carregar fecha o menu"));
		Check(SimClock.GetSpeedIndex() == RunningSpeedBefore, FString::Printf(TEXT("a partida volta na velocidade de antes do menu (%d, esperado %d)"), SimClock.GetSpeedIndex(), RunningSpeedBefore));
		FText Message;
		const bool bDeleted = C->DeleteSave(SlotA, Message) && C->DeleteSave(SlotB, Message);
		Check(bDeleted && !C->ListSaves().ContainsByPredicate([](const FQuadraSaveInfo& Info) { return Info.Slot.StartsWith(TEXT("_roteiro")); }),
			FString::Printf(TEXT("saves do roteiro apagados (%s)"), *Message.ToString()));
		++Phase;
	}
	if (At(22, 9.4)) { Quit(); ++Phase; }
}

void AQuadraTestRunner::FindOverflow(const TSharedPtr<SWidget>& Root, TArray<FString>& Out) const
{
	if (!Root.IsValid() || !Root->GetVisibility().IsVisible())
	{
		return;
	}
	if (Root->GetType() == FName(TEXT("STextBlock")))
	{
		const STextBlock& Text = static_cast<const STextBlock&>(*Root);
		const FVector2D Allotted = Root->GetTickSpaceGeometry().GetLocalSize();
		const FVector2D Desired = Root->GetDesiredSize();
		// Folga de 1,5 unidade para arredondamento; texto vazio ou fora de layout (tamanho zero) não conta.
		if (Allotted.X > 1.0 && Desired.X > Allotted.X + 1.5)
		{
			Out.Add(FString::Printf(TEXT("\"%s\" (%.0f > %.0f)"), *Text.GetText().ToString().Left(40), Desired.X, Allotted.X));
		}
	}
	if (FChildren* Kids = Root->GetChildren())
	{
		for (int32 i = 0; i < Kids->Num(); ++i)
		{
			FindOverflow(Kids->GetChildAt(i), Out);
		}
	}
}

namespace
{
	TSharedPtr<SWidget> FindVisibleText(const TSharedPtr<SWidget>& Root, const FString& Label)
	{
		if (!Root.IsValid() || !Root->GetVisibility().IsVisible())
		{
			return nullptr;
		}
		// Tamanho zero: está numa aba ou tela que nunca foi desenhada (o seletor guarda as outras telas).
		if (Root->GetType() == FName(TEXT("STextBlock")) && static_cast<const STextBlock&>(*Root).GetText().ToString().Equals(Label, ESearchCase::CaseSensitive)
			&& Root->GetPaintSpaceGeometry().GetLocalSize().X > 0.0)
		{
			return Root;
		}
		if (FChildren* Kids = Root->GetChildren())
		{
			for (int32 i = 0; i < Kids->Num(); ++i)
			{
				if (TSharedPtr<SWidget> Found = FindVisibleText(Kids->GetChildAt(i), Label))
				{
					return Found;
				}
			}
		}
		return nullptr;
	}
}

FString AQuadraTestRunner::ClickText(const FString& Label, const TCHAR* BarKey)
{
	AQuadraPlayerController* PC = Controller();
	const AQuadraHUD* HudActor = PC ? Cast<AQuadraHUD>(PC->GetHUD()) : nullptr;
	if (!HudActor || !FSlateApplication::IsInitialized())
	{
		return FString();
	}
	TSharedPtr<SWidget> Target = FindVisibleText(HudActor->GetHudWidget(), Label);
	if (!Target.IsValid())
	{
		Target = FindVisibleText(HudActor->GetMenusWidget(), Label);
	}
	if (!Target.IsValid() && BarKey && HudActor->GetHudWidget().IsValid())
	{
		Target = FindVisibleText(HudActor->GetHudWidget()->GetBuildBar(), BarKey);
	}
	if (!Target.IsValid())
	{
		return FString();
	}
	FSlateApplication& App = FSlateApplication::Get();
	const TSharedPtr<SWindow> Window = App.FindWidgetWindow(Target.ToSharedRef());
	if (!Window.IsValid())
	{
		return TEXT("(sem janela)");
	}
	const FVector2D Point = Target->GetPaintSpaceGeometry().GetAbsolutePositionAtCoordinates(FVector2D(0.5, 0.5));
	const FWidgetPath Path(Window->GetHittestGrid().GetBubblePath(Point, 0.f, false, 0));
	const FString Top = Path.IsValid() ? Path.GetLastWidget()->GetTypeAsString() + TEXT(" ") + Path.GetLastWidget()->GetReadableLocation() : TEXT("(nada)");
	const TSet<FKey> Pressed = { EKeys::LeftMouseButton };
	App.SetCursorPos(Point);
	// O botão só clica com o mouse em cima: antes do clique vai o movimento, como o mouse de verdade faz.
	App.RoutePointerMoveEvent(Path, FPointerEvent(0, Point, Point + FVector2D(1.0, 1.0), TSet<FKey>(), EKeys::Invalid, 0.f, FModifierKeysState()), false);
	App.RoutePointerDownEvent(Path, FPointerEvent(0, Point, Point, Pressed, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
	App.RoutePointerUpEvent(Path, FPointerEvent(0, Point, Point, TSet<FKey>(), EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
	return Top;
}

void AQuadraTestRunner::TickClicks()
{
	AQuadraPlayerController* PC = Controller();
	UQuadraCitySubsystem* C = City();
	const AQuadraHUD* HudActor = PC ? Cast<AQuadraHUD>(PC->GetHUD()) : nullptr;
	const TSharedPtr<SQuadraHud> Widget = HudActor ? HudActor->GetHudWidget() : nullptr;
	if (!PC || !C || !C->IsReady() || !Widget.IsValid())
	{
		return;
	}
	auto Click = [this](const TCHAR* Label)
	{
		// No monitor em pé a barra fica só com ícones: o botão se acha pelo selo da tecla.
		static const TMap<FString, const TCHAR*> BarKeys = { { TEXT("Selecionar"), TEXT("1") }, { TEXT("Demolir"), TEXT("2") }, { TEXT("Estradas"), TEXT("3") },
			{ TEXT("Zoneamento"), TEXT("6") } };
		const TCHAR* const* Key = BarKeys.Find(Label);
		const FString Top = ClickText(Label, Key ? *Key : nullptr);
		UE_LOG(LogCity, Display, TEXT("QUADRA: clique em \"%s\": por cima estava %s"), Label, Top.IsEmpty() ? TEXT("(texto não achado)") : *Top);
	};
	if (At(0, 1.0)) { Click(TEXT("Zoneamento")); ++Phase; }
	if (At(1, 1.4))
	{
		Check(Widget->GetOpenCategory() == 3, FString::Printf(TEXT("clicar em Zoneamento abre o submenu (aberto: %d)"), Widget->GetOpenCategory()));
		Check(PC->GetActiveTool() == EQuadraTool::Zone, FString::Printf(TEXT("clicar em Zoneamento já pega a zona, como a tecla 6 (ferramenta %d)"), static_cast<int32>(PC->GetActiveTool())));
		Check(Widget->GetBarButtonWidth() > 0.f, FString::Printf(TEXT("barra numa fileira: botão de %.0f, %s"), Widget->GetBarButtonWidth(), Widget->IsBarIconsOnly() ? TEXT("só ícone") : TEXT("com rótulo")));
		Click(TEXT("Industrial"));
		++Phase;
	}
	if (At(2, 1.6))
	{
		// O último item usado da categoria volta quando ela abre de novo, pelo clique ou pela tecla.
		Click(TEXT("Selecionar"));
		++Phase;
	}
	if (At(3, 1.8))
	{
		Click(TEXT("Zoneamento"));
		++Phase;
	}
	if (At(4, 2.0))
	{
		const bool bIndustrial = PC->GetActiveTool() == EQuadraTool::Zone && C->IsReady()
			&& PC->GetTool(EQuadraTool::Zone).GetTypeId(C->GetSim()) == TEXT("industrial");
		Check(bIndustrial, TEXT("reabrir Zoneamento pelo clique volta no último item usado (industrial)"));
		Click(TEXT("Zoneamento"));
		++Phase;
	}
	if (At(5, 2.2))
	{
		Check(Widget->GetOpenCategory() == INDEX_NONE && PC->GetActiveTool() == EQuadraTool::Zone, TEXT("clicar na categoria aberta fecha o submenu sem trocar a ferramenta"));
		PC->ChooseBarSlot(5);
		++Phase;
	}
	if (At(6, 2.4))
	{
		Check(Widget->GetOpenCategory() == 3, TEXT("a tecla 6 abre o mesmo submenu"));
		Click(TEXT("Residencial"));
		++Phase;
	}
	if (At(7, 2.6))
	{
		Check(PC->GetActiveTool() == EQuadraTool::Zone, FString::Printf(TEXT("clicar em Residencial pega a zona (ferramenta %d)"), static_cast<int32>(PC->GetActiveTool())));
		Click(TEXT("Mapas"));
		++Phase;
	}
	if (At(8, 3.0))
	{
		Check(Widget->IsMapPickerOpen(), TEXT("clicar em Mapas abre a lista"));
		Click(TEXT("Poluição"));
		++Phase;
	}
	if (At(9, 3.4))
	{
		Check(C->GetMapMode() == EQuadraMap::Pollution, TEXT("clicar em Poluição pinta o mapa"));
		Click(TEXT("Info"));
		++Phase;
	}
	if (At(10, 3.8))
	{
		Check(C->IsOverlayVisible(), TEXT("clicar em Info abre o painel"));
		Click(TEXT("pausa"));
		++Phase;
	}
	if (At(11, 4.2))
	{
		Check(C->GetSim().GetClock().IsPaused(), TEXT("clicar em pausa pausa"));
		Click(TEXT("Orçamento"));
		++Phase;
	}
	if (At(12, 4.6))
	{
		Check(C->IsBudgetVisible(), TEXT("clicar em Orçamento abre a janela"));
		Photo(TEXT("clique"));
		Click(TEXT("Selecionar"));
		++Phase;
	}
	if (At(13, 5.0))
	{
		Check(PC->GetActiveTool() == EQuadraTool::Select, TEXT("clicar em Selecionar volta para selecionar"));
		Click(TEXT("Menu"));
		++Phase;
	}
	if (At(14, 5.4))
	{
		Check(C->GetMenu() == EQuadraMenu::Pause, TEXT("clicar em Menu abre a pausa"));
		Click(TEXT("Continuar"));
		++Phase;
	}
	if (At(15, 5.8))
	{
		Check(!C->IsMenuOpen(), TEXT("clicar em Continuar fecha a pausa e o HUD volta a receber clique"));
		Click(TEXT("Estradas"));
		++Phase;
	}
	if (At(16, 6.2))
	{
		Check(Widget->GetOpenCategory() == 0, FString::Printf(TEXT("depois da pausa, clicar em Estradas abre o submenu (aberto: %d)"), Widget->GetOpenCategory()));
		Quit();
		++Phase;
	}
}

void AQuadraTestRunner::TickClasses()
{
	UQuadraCitySubsystem* CitySubsystem = City();
	AQuadraCameraPawn* Pawn = Camera();
	if (!CitySubsystem || !CitySubsystem->IsReady() || !Pawn)
	{
		return;
	}
	FCitySimulation& Sim = CitySubsystem->GetSim();
	const FCityData& Data = Sim.GetData();
	auto Look = [Pawn](double X, double Y, double Yaw, double Distance, double Pitch)
	{
		Pawn->SetView(FVector2D(X, Y), Yaw, Distance);
		Pawn->SetPitch(Pitch);
	};
	const int32 Office = Data.Zones.FindType(TEXT("escritorio"));
	if (At(0, 1.0))
	{
		Check(Office != INDEX_NONE && !Sim.IsUnlocked(EUnlockKind::Zone, Office), TEXT("escritório começa bloqueado"));
		Sim.AddMoney(100000000);
		Sim.ReachPopulation(TNumericLimits<int32>::Max());
		Check(Sim.IsUnlocked(EUnlockKind::Zone, Office), TEXT("o marco Cidade libera o escritório"));
		CitySubsystem->Enqueue(MakeUnique<FCmdGrantPlots>(INDEX_NONE));
		Console(TEXT("quadra.Estrada -400 0 400 0 avenida"));
		Console(TEXT("quadra.Estrada -400 160 400 160"));
		Console(TEXT("quadra.Estrada -400 -160 400 -160"));
		for (const int32 X : { -400, -240, -80, 80, 240, 400 })
		{
			Console(*FString::Printf(TEXT("quadra.Estrada %d -160 %d 160"), X, X));
		}
		// A rua da vitrine, longe do resto.
		Console(TEXT("quadra.Estrada -224 480 224 480"));
		++Phase;
	}
	if (At(1, 1.3))
	{
		// Quatro usinas e quatro estações, longe uma da outra: com uma só, os 40 dias abandonavam a cidade inteira.
		Console(TEXT("quadra.Servico usina -360 -154"));
		Console(TEXT("quadra.Servico estacao_agua -296 -154"));
		Console(TEXT("quadra.Servico usina 296 -154"));
		Console(TEXT("quadra.Servico estacao_agua 360 -154"));
		Console(TEXT("quadra.Servico usina -56 -154"));
		Console(TEXT("quadra.Servico estacao_agua 40 -154"));
		Console(TEXT("quadra.Servico usina -200 -154"));
		Console(TEXT("quadra.Servico estacao_agua 200 -154"));
		Console(TEXT("quadra.Servico delegacia -200 166"));
		Console(TEXT("quadra.Servico bombeiros -150 166"));
		Console(TEXT("quadra.Servico posto_saude -100 166"));
		Console(TEXT("quadra.Servico coleta_lixo -40 166"));
		Console(TEXT("quadra.Zona industrial -400 -220 400 -161"));
		Console(TEXT("quadra.Zona comercial -400 -159 400 -0.1"));
		Console(TEXT("quadra.Zona residencial -400 0.1 80 159"));
		Console(TEXT("quadra.Zona escritorio 80 0.1 400 159"));
		Console(TEXT("quadra.Zona residencial -400 161 400 220"));
		++Phase;
	}
	if (At(2, 1.6)) { Console(TEXT("quadra.CrescerPredios 3000")); ++Phase; }
	if (At(3, 2.0))
	{
		Console(TEXT("quadra.Cidadaos 100000"));
		Console(TEXT("quadra.Veiculos 300"));
		++Phase;
	}
	// Moradores, abandonados e sem energia ou água: para ver o que os 40 dias fizeram.
	auto Census = [&Sim, &Data](const TCHAR* When)
	{
		int32 Abandoned = 0, NoPower = 0, NoWater = 0, Houses = 0;
		Sim.GetBuildings().ForEach([&](int32, const FBuilding& B)
		{
			if (!B.IsPublic())
			{
				Abandoned += B.bAbandoned ? 1 : 0;
				NoPower += B.bPower ? 0 : 1;
				NoWater += B.bWater ? 0 : 1;
				Houses += Data.Buildings.Types[B.Type].Households > 0 ? 1 : 0;
			}
		});
		const FMigrationDay& M = Sim.GetEconomy().GetMigration();
		UE_LOG(LogCity, Display, TEXT("QUADRA: %s: %lld moradores em %d casas; %d abandonados, %d sem energia, %d sem água; saíram %d (desalojados sem casa %d)"), When,
			Sim.GetEconomy().GetStats().Residents, Houses, Abandoned, NoPower, NoWater, M.Left, M.Displaced);
	};
	if (At(4, 2.4)) { Census(TEXT("antes dos 40 dias")); Console(TEXT("quadra.AvancarDias 40")); ++Phase; }
	if (At(5, 4.0))
	{
		Census(TEXT("depois dos 40 dias"));
		// A vitrine: um de cada prédio novo do M14, da esquerda para a direita, com uma célula de folga entre eles.
		Console(TEXT("quadra.Zona residencial -224 480.1 224 540"));
		Console(TEXT("quadra.Zona escritorio -224 420 224 479.9"));
		++Phase;
	}
	if (At(6, 4.3))
	{
		const TCHAR* North[] = { TEXT("cabana"), TEXT("casa_popular"), TEXT("habitacao_popular"), TEXT("conjunto_habitacional"), TEXT("conjunto_grande"),
			TEXT("casa_alto_padrao"), TEXT("casa_piscina"), TEXT("mansao"), TEXT("mansao_grande"), TEXT("mansao_terreno"), TEXT("torre_residencial"), TEXT("arranha_ceu") };
		const TCHAR* South[] = { TEXT("sala_comercial"), TEXT("predio_escritorios"), TEXT("predio_escritorios_alto"), TEXT("torre_corporativa"), TEXT("torre_corporativa_alta") };
		auto Row = [this, &Data](const TCHAR* const* Ids, int32 Count, double Y)
		{
			double X = -216.0;
			for (int32 i = 0; i < Count; ++i)
			{
				const int32 Type = Data.Buildings.Types.IndexOfByPredicate([Id = Ids[i]](const FBuildingType& T) { return T.Id == Id; });
				if (Type == INDEX_NONE)
				{
					continue;
				}
				Console(*FString::Printf(TEXT("quadra.Predio %.0f %.0f %s"), X + 4.0, Y, Ids[i]));
				X += (Data.Buildings.Types[Type].WidthCells + 1) * 8.0;
			}
		};
		Row(North, UE_ARRAY_COUNT(North), 486.0);
		Row(South, UE_ARRAY_COUNT(South), 474.0);
		CitySubsystem->SetSpeedIndex(Sim.GetClock().FindSpeed(TEXT("1x")));
		++Phase;
	}
	struct FShot { const TCHAR* Name; double X, Y, Yaw, Distance, Pitch; EQuadraMap Map; };
	static const FShot Shots[] = {
		{ TEXT("c-cidade"), 0.0, 0.0, 20.0, 520.0, 50.0, EQuadraMap::None },
		{ TEXT("c-mapa-classe"), 0.0, 0.0, 0.0, 560.0, 80.0, EQuadraMap::CitizenClass },
		{ TEXT("c-mapa-nivel"), 0.0, 0.0, 0.0, 560.0, 80.0, EQuadraMap::BuildingLevel },
		{ TEXT("c-mapa-ruido"), 0.0, 0.0, 0.0, 560.0, 80.0, EQuadraMap::Noise },
		{ TEXT("c-mapa-crime"), 0.0, 0.0, 0.0, 560.0, 80.0, EQuadraMap::Crime },
		{ TEXT("c-vitrine-baixa"), -150.0, 470.0, 75.0, 160.0, 36.0, EQuadraMap::None },
		{ TEXT("c-vitrine-alta"), 50.0, 470.0, 75.0, 200.0, 34.0, EQuadraMap::None },
		{ TEXT("c-vitrine-escritorios"), -120.0, 490.0, 255.0, 190.0, 30.0, EQuadraMap::None },
	};
	for (int32 Shot = 0; Shot < UE_ARRAY_COUNT(Shots); ++Shot)
	{
		const FShot& S = Shots[Shot];
		const int32 LookPhase = 7 + Shot * 2;
		if (At(LookPhase, 5.0 + Shot * 1.5))
		{
			CitySubsystem->SetMapMode(S.Map);
			Look(S.X, S.Y, S.Yaw, S.Distance, S.Pitch);
			++Phase;
		}
		if (At(LookPhase + 1, 5.9 + Shot * 1.5)) { Photo(S.Name); ++Phase; }
	}
	const int32 CheckPhase = 7 + UE_ARRAY_COUNT(Shots) * 2;
	if (At(CheckPhase, 5.0 + UE_ARRAY_COUNT(Shots) * 1.5 + 0.5))
	{
		CitySubsystem->SetMapMode(EQuadraMap::None);
		const FCityStats& S = Sim.GetEconomy().GetStats();
		int32 Classes = 0;
		for (int32 Class = 0; Class < CitizenClassCount; ++Class)
		{
			Classes += S.ResidentsByClass[Class] > 0 ? 1 : 0;
		}
		Check(Classes >= 2, FString::Printf(TEXT("classes: baixa %lld, média %lld, alta %lld; empregados %lld/%lld/%lld; vagas de escritório %lld; com carro %lld"),
			S.ResidentsByClass[0], S.ResidentsByClass[1], S.ResidentsByClass[2], S.EmployedByClass[0], S.EmployedByClass[1], S.EmployedByClass[2], S.JobsByRole[3], S.CarOwners));
		TArray<int32> Levels;
		Levels.Init(0, 6);
		int32 Gallery = 0;
		Sim.GetBuildings().ForEach([&](int32, const FBuilding& B)
		{
			if (!B.IsPublic())
			{
				++Levels[FMath::Clamp(Data.Buildings.Types[B.Type].Level, 0, 5)];
				Gallery += B.Center.Y > 400.0 ? 1 : 0;
			}
		});
		Check(Gallery >= 15, FString::Printf(TEXT("vitrine com %d prédios (12 de moradia e 5 de escritório)"), Gallery));
		Check(S.JobsByRole[3] > 0, TEXT("o escritório cresceu e dá emprego"));
		UE_LOG(LogCity, Display, TEXT("QUADRA: prédios por nível: 1 %d, 2 %d, 3 %d, 4 %d, 5 %d; subiram %lld, desceram %lld"), Levels[1], Levels[2], Levels[3], Levels[4], Levels[5],
			Sim.GetLandValue().GetLevelUps(), Sim.GetLandValue().GetLevelDowns());
		Check(Sim.GetLandValue().NoiseAt(FVector2D(0.0, -200.0)) > 0.0, TEXT("ruído perto da indústria"));
		++Phase;
	}
	if (At(CheckPhase + 1, 5.0 + UE_ARRAY_COUNT(Shots) * 1.5 + 0.8)) { Quit(); ++Phase; }
}

void AQuadraTestRunner::TickEducation()
{
	UQuadraCitySubsystem* CitySubsystem = City();
	AQuadraCameraPawn* Pawn = Camera();
	if (!CitySubsystem || !CitySubsystem->IsReady() || !Pawn)
	{
		return;
	}
	FCitySimulation& Sim = CitySubsystem->GetSim();
	const FCityData& Data = Sim.GetData();
	auto Look = [Pawn](double X, double Y, double Yaw, double Distance, double Pitch)
	{
		Pawn->SetView(FVector2D(X, Y), Yaw, Distance);
		Pawn->SetPitch(Pitch);
	};
	if (At(0, 1.0))
	{
		Check(Data.Education.bEnabled, TEXT("os dados de verdade ligam a educação"));
		Sim.AddMoney(100000000);
		Sim.ReachPopulation(TNumericLimits<int32>::Max());
		CitySubsystem->Enqueue(MakeUnique<FCmdGrantPlots>(INDEX_NONE));
		Console(TEXT("quadra.Estrada -400 0 400 0 avenida"));
		Console(TEXT("quadra.Estrada -400 160 400 160"));
		Console(TEXT("quadra.Estrada -400 -160 400 -160"));
		for (const int32 X : { -400, -240, -80, 80, 240, 400 })
		{
			Console(*FString::Printf(TEXT("quadra.Estrada %d -160 %d 160"), X, X));
		}
		// A rua da vitrine das escolas, longe do resto.
		Console(TEXT("quadra.Estrada -400 480 400 480"));
		Console(TEXT("quadra.Liberar predio:faculdade"));
		Console(TEXT("quadra.Liberar predio:universidade"));
		++Phase;
	}
	if (At(1, 1.3))
	{
		Console(TEXT("quadra.Servico usina -360 -154"));
		Console(TEXT("quadra.Servico estacao_agua -296 -154"));
		Console(TEXT("quadra.Servico usina 296 -154"));
		Console(TEXT("quadra.Servico estacao_agua 360 -154"));
		Console(TEXT("quadra.Servico usina -56 -154"));
		Console(TEXT("quadra.Servico estacao_agua 40 -154"));
		Console(TEXT("quadra.Servico tratamento_esgoto -200 -154"));
		Console(TEXT("quadra.Servico tratamento_esgoto 200 -154"));
		// Escolas da cidade: uma de cada etapa e o cemitério, na rua de cima.
		Console(TEXT("quadra.Servico escola_fundamental -330 166"));
		Console(TEXT("quadra.Servico escola_fundamental 150 166"));
		Console(TEXT("quadra.Servico escola_media -180 166"));
		Console(TEXT("quadra.Servico faculdade 0 166"));
		Console(TEXT("quadra.Servico cemiterio 280 166"));
		Console(TEXT("quadra.Zona industrial -400 -220 400 -161"));
		Console(TEXT("quadra.Zona comercial -400 -159 400 -0.1"));
		Console(TEXT("quadra.Zona residencial -400 0.1 80 159"));
		Console(TEXT("quadra.Zona escritorio 80 0.1 400 159"));
		Console(TEXT("quadra.Zona residencial -400 161 400 220"));
		++Phase;
	}
	if (At(2, 1.6)) { Console(TEXT("quadra.CrescerPredios 3000")); ++Phase; }
	if (At(3, 2.0)) { Console(TEXT("quadra.Cidadaos 100000")); Console(TEXT("quadra.Veiculos 150")); ++Phase; }
	if (At(4, 2.4)) { Console(TEXT("quadra.AvancarDias 10")); ++Phase; }
	if (At(5, 3.6)) { Console(TEXT("quadra.AnosDeMatricula 8")); ++Phase; }
	if (At(6, 4.6))
	{
		// Uma escola privada à mão perto do bairro de classe média (a de verdade nasce pela demanda, a cada dez dias).
		Console(TEXT("quadra.EscolaPrivada -100 100 1"));
		// A vitrine: um de cada prédio novo do M17, da esquerda para a direita, ao sul da rua.
		const TCHAR* Ids[] = { TEXT("escola_fundamental"), TEXT("escola_media"), TEXT("faculdade"), TEXT("universidade"), TEXT("cemiterio") };
		double X = -392.0;
		for (const TCHAR* Id : Ids)
		{
			const int32 Type = Data.Services.FindType(Id);
			if (Type != INDEX_NONE)
			{
				Console(*FString::Printf(TEXT("quadra.Servico %s %.0f 474"), Id, X + 4.0));
				X += (Data.Services.Types[Type].WidthCells + 1) * 8.0;
			}
		}
		Console(TEXT("quadra.Zona comercial 40 480.1 400 540"));
		CitySubsystem->SetSpeedIndex(Sim.GetClock().FindSpeed(TEXT("1x")));
		++Phase;
	}
	if (At(7, 4.9)) { Console(TEXT("quadra.EscolaPrivada 120 500 2")); ++Phase; }
	struct FShot { const TCHAR* Name; double X, Y, Yaw, Distance, Pitch; EQuadraMap Map; bool bPanel; };
	static const FShot Shots[] = {
		{ TEXT("e-cidade"), 0.0, 0.0, 20.0, 520.0, 50.0, EQuadraMap::None, false },
		{ TEXT("e-mapa-educacao"), 0.0, 0.0, 0.0, 560.0, 80.0, EQuadraMap::Education, false },
		{ TEXT("e-mapa-fundamental"), 0.0, 0.0, 0.0, 560.0, 80.0, EQuadraMap::SchoolPrimary, false },
		{ TEXT("e-mapa-superior"), 0.0, 0.0, 0.0, 560.0, 80.0, EQuadraMap::SchoolHigher, false },
		{ TEXT("e-mapa-vagas"), 0.0, 0.0, 0.0, 560.0, 80.0, EQuadraMap::OpenJobs, false },
		{ TEXT("e-vitrine-escolas"), -300.0, 462.0, 255.0, 170.0, 30.0, EQuadraMap::None, false },
		{ TEXT("e-vitrine-universidade"), -170.0, 455.0, 255.0, 150.0, 32.0, EQuadraMap::None, false },
		{ TEXT("e-painel"), 0.0, 0.0, 20.0, 520.0, 50.0, EQuadraMap::None, true },
	};
	for (int32 Shot = 0; Shot < UE_ARRAY_COUNT(Shots); ++Shot)
	{
		const FShot& S = Shots[Shot];
		const int32 LookPhase = 8 + Shot * 2;
		if (At(LookPhase, 5.5 + Shot * 1.5))
		{
			CitySubsystem->SetMapMode(S.Map);
			Look(S.X, S.Y, S.Yaw, S.Distance, S.Pitch);
			if (AQuadraPlayerController* PC = Controller())
			{
				if (S.bPanel)
				{
					// O painel de educação aparece com o menu Educação aberto (o item da escola fundamental escolhido).
					for (const FQuadraMenuCategory& Category : CitySubsystem->GetPresentation().Menus.Categories)
					{
						if (Category.Id == TEXT("educacao") && Category.Items.Num() > 0)
						{
							PC->ChooseMenuItem(Category.Items[0]);
						}
					}
				}
				else
				{
					PC->SetActiveTool(EQuadraTool::Select);
				}
			}
			++Phase;
		}
		if (At(LookPhase + 1, 6.4 + Shot * 1.5)) { Photo(S.Name); ++Phase; }
	}
	const int32 CheckPhase = 8 + UE_ARRAY_COUNT(Shots) * 2;
	if (At(CheckPhase, 5.5 + UE_ARRAY_COUNT(Shots) * 1.5 + 0.5))
	{
		CitySubsystem->SetMapMode(EQuadraMap::None);
		if (AQuadraPlayerController* PC = Controller())
		{
			PC->SetActiveTool(EQuadraTool::Select);
		}
		const FEducationStats& S = Sim.GetEducation().GetStats();
		Check(S.Adults[0] + S.Adults[1] + S.Adults[2] + S.Adults[3] + S.Adults[4] > 100.0, FString::Printf(TEXT("adultos por nível: %.0f/%.0f/%.0f/%.0f/%.0f"), S.Adults[0], S.Adults[1], S.Adults[2], S.Adults[3], S.Adults[4]));
		Check(S.Enrolled[0] > 0.0 && S.Enrolled[1] > 0.0 && S.Enrolled[2] > 0.0, FString::Printf(TEXT("estudando por etapa: %.0f/%.0f/%.0f/%.0f"), S.Enrolled[0], S.Enrolled[1], S.Enrolled[2], S.Enrolled[3]));
		Check(S.Graduated[0] > 0.0 && S.Graduated[1] > 0.0, FString::Printf(TEXT("formados por etapa: %.0f/%.0f/%.0f/%.0f"), S.Graduated[0], S.Graduated[1], S.Graduated[2], S.Graduated[3]));
		Check(S.PrivateSchoolsOpened >= 1, FString::Printf(TEXT("%d escola(s) privada(s)"), S.PrivateSchoolsOpened));
		Check(S.Graves > 0.0, FString::Printf(TEXT("cemitério: %.0f de %.0f"), S.Buried, S.Graves));
		Check(Sim.GetEducation().Validate(Sim.GetBuildings()).Num() == 0, TEXT("as coortes somam os moradores"));
		const FCityStats& C = Sim.GetEconomy().GetStats();
		UE_LOG(LogCity, Display, TEXT("QUADRA: vagas abertas por nível %lld/%lld/%lld/%lld/%lld; nível médio de quem trabalha %.2f"),
			C.FreeJobsByLevel[0], C.FreeJobsByLevel[1], C.FreeJobsByLevel[2], C.FreeJobsByLevel[3], C.FreeJobsByLevel[4], C.MeanEmployedEducation);
		Console(TEXT("quadra.Educacao"));
		++Phase;
	}
	if (At(CheckPhase + 1, 5.5 + UE_ARRAY_COUNT(Shots) * 1.5 + 0.8)) { Quit(); ++Phase; }
}

void AQuadraTestRunner::TickCreation()
{
	UQuadraCitySubsystem* CitySubsystem = City();
	AQuadraCameraPawn* Pawn = Camera();
	if (!CitySubsystem || !CitySubsystem->IsReady() || !Pawn)
	{
		return;
	}
	const FQuadraWorldPreview* Preview = CitySubsystem->GetWorldPreview();
	// Tempo de cada fase (o At conta desde o começo da cena).
	if (Phase != CreationPhase)
	{
		CreationPhase = Phase;
		CreationPhaseStart = Clock;
	}
	auto After = [this](int32 Index, double Seconds) { return Phase == Index && PhaseAtTickStart == Index && Clock - CreationPhaseStart >= Seconds; };
	auto PhaseSeconds = [this]() { return Clock - CreationPhaseStart; };
	// Espera a prévia (gerada em segundo plano) antes da foto, até 30 s.
	auto PreviewReady = [&]() { return Preview && !Preview->IsBusy() && Preview->GetBrush(); };
	if (After(0, 1.0))
	{
		CitySubsystem->OpenWorldCreation();
		FWorldOptions& Draft = CitySubsystem->GetWorldDraft();
		Draft.CityName = TEXT("Vila Prévia");
		Draft.Seed = 777;
		Draft.Relief = EReliefKind::River;
		Draft.StartPlot = 11;
		++Phase;
	}
	if (Phase == 1 && (PreviewReady() || PhaseSeconds() > 30.0))
	{
		Check(PreviewReady(), FString::Printf(TEXT("prévia pronta em %.0f ms"), Preview ? Preview->GetLastMs() : -1.0));
		Check(Preview && Preview->GetSide() == CitySubsystem->GetSim().GetBaseData().Plots.Side, TEXT("prévia na grade do mapa padrão"));
		++Phase;
	}
	if (After(2, 0.3)) { Photo(TEXT("c-criacao")); ++Phase; }
	if (After(3, 0.3))
	{
		// Em alemão (os textos mais compridos), com as linhas do Personalizado e do sandbox abertas.
		CitySubsystem->SetLanguageForTest(TEXT("de"));
		CitySubsystem->GetWorldDraft().Difficulty.Id = TEXT("personalizado");
		CitySubsystem->GetWorldDraft().Difficulty.StartMoney = 1.5;
		CitySubsystem->GetWorldDraft().Sandbox.bEnabled = true;
		++Phase;
	}
	if (After(4, 0.5)) { Photo(TEXT("c-criacao-de")); ++Phase; }
	if (After(5, 0.3))
	{
		CitySubsystem->SetLanguageForTest(TEXT("pt-BR"));
		// Mapa pequeno, planície, com o terreno inicial no canto de baixo à esquerda (o primeiro da grade); carreira e Normal de novo.
		FWorldOptions& Draft = CitySubsystem->GetWorldDraft();
		Draft.Difficulty = CitySubsystem->GetSim().GetBaseData().Difficulty.DefaultPreset();
		Draft.Sandbox.bEnabled = false;
		Draft.PlotsPerSide = 3;
		Draft.Relief = EReliefKind::Plains;
		Draft.StartPlot = 0;
		++Phase;
	}
	if (Phase == 6 && (PreviewReady() && Preview->GetSide() == 3 || PhaseSeconds() > 30.0))
	{
		Check(PreviewReady() && Preview->GetSide() == 3, TEXT("prévia do mapa pequeno: 3 x 3"));
		++Phase;
	}
	if (After(7, 0.3)) { Photo(TEXT("c-criacao-pequeno")); ++Phase; }
	if (After(8, 0.3))
	{
		CitySubsystem->StartWorldFromDraft();
		++Phase;
	}
	if (After(9, 2.0))
	{
		const FCitySimulation& Sim = CitySubsystem->GetSim();
		const FLandPlots& Plots = Sim.GetPlots();
		Check(!CitySubsystem->IsMenuOpen(), TEXT("o Começar fechou o menu"));
		Check(Sim.GetOptions().CityName == TEXT("Vila Prévia") && Sim.GetOptions().Seed == 777, TEXT("nome e semente do rascunho"));
		Check(Plots.GetSide() == 3 && Plots.NumOwned() == 1 && Plots.IsOwned(0), FString::Printf(TEXT("mapa 3 x 3 com o terreno do canto: %d x %d, %d seu(s)"), Plots.GetSide(), Plots.GetSide(), Plots.NumOwned()));
		Check(Sim.GetTerrain().GetPointsPerSide() == Sim.GetData().General.CellsPerSide + 1 && Sim.GetData().General.CellsPerSide == 600,
			FString::Printf(TEXT("relevo do tamanho do mapa: %d células por lado"), Sim.GetData().General.CellsPerSide));
		const FVector2D Home = Sim.GetHomeCenter();
		Check(Home.Equals(Plots.Center(0), 1.0), FString::Printf(TEXT("o inicial é o do canto: (%.0f, %.0f)"), Home.X, Home.Y));
		Check(Sim.GetTrade().HasConnection() && Plots.PlotAt(Sim.GetTrade().GetConnectionInner()) == 0,
			TEXT("a rodovia de fora chega no terreno inicial"));
		Check(FVector2D::Distance(Pawn->GetPivotM(), Home) < 50.0, FString::Printf(TEXT("a câmera começa nele: (%.0f, %.0f)"), Pawn->GetPivotM().X, Pawn->GetPivotM().Y));
		Pawn->SetView(Home, 30.0, 900.0);
		Pawn->SetPitch(55.0);
		++Phase;
	}
	if (After(10, 1.5)) { Photo(TEXT("c-cidade")); ++Phase; }
	if (After(11, 0.5)) { Quit(); ++Phase; }
}

void AQuadraTestRunner::TickWorld()
{
	UQuadraCitySubsystem* CitySubsystem = City();
	AQuadraCameraPawn* Pawn = Camera();
	if (!CitySubsystem || !CitySubsystem->IsReady() || !Pawn)
	{
		return;
	}
	FCitySimulation& Sim = CitySubsystem->GetSim();
	if (At(0, 1.0))
	{
		// Dificuldade e sandbox (11.3): mundo novo pelo console, como a tela de criação faz.
		Console(TEXT("quadra.Mundo dificil sandbox 4242"));
		++Phase;
	}
	if (At(1, 1.4))
	{
		const FWorldOptions& O = Sim.GetOptions();
		Check(O.Sandbox.bEnabled && O.Difficulty.Id == TEXT("dificil") && O.Seed == 4242, TEXT("mundo novo difícil, sandbox, semente 4242"));
		Check(Sim.GetMoney() == FCitySimulation::SandboxMoney, FString::Printf(TEXT("caixa do sandbox: %lld"), Sim.GetMoney()));
		Check(Sim.GetPlots().NumOwned() == Sim.GetPlots().Num(), FString::Printf(TEXT("todos os terrenos: %d de %d"), Sim.GetPlots().NumOwned(), Sim.GetPlots().Num()));
		Check(Sim.IsUnlocked(EUnlockKind::Road, Sim.GetData().Roads.FindType(TEXT("avenida_larga"))), TEXT("avenida larga liberada"));
		Check(Sim.GetData().Roads.Types[0].CostPerM > Sim.GetBaseData().Roads.Types[0].CostPerM, TEXT("a obra custa mais no difícil"));
		Console(TEXT("quadra.Estrada -160 0 160 0 avenida_larga"));
		Console(TEXT("quadra.Estrada 0 -160 0 160"));
		++Phase;
	}
	if (At(2, 1.8))
	{
		// A usina e a água na rua de cima (a avenida larga é larga demais para os 6 m de sempre).
		Console(TEXT("quadra.Servico usina 6 -120"));
		Console(TEXT("quadra.Servico estacao_agua 6 -64"));
		Console(TEXT("quadra.Zona residencial -160 -160 -8 160"));
		Console(TEXT("quadra.CrescerPredios 120"));
		CitySubsystem->SetSpeedIndex(Sim.GetClock().FindSpeed(TEXT("10x")));
		Sim.SandboxWeather(Sim.GetData().Weather.Find(TEXT("neve")));
		Sim.SandboxHourOffset(Sim.GetOptions().Sandbox.HourOffset + 6.0);
		CitySubsystem->SetSandboxPanelVisible(true);
		Pawn->SetView(FVector2D(0.0, 60.0), 30.0, 320.0);
		Pawn->SetPitch(45.0);
		++Phase;
	}
	if (At(3, 6.0))
	{
		Check(Sim.GetBuildings().Num() > 20, FString::Printf(TEXT("cresceram casas: %d prédios"), Sim.GetBuildings().Num()));
		Check(Sim.GetWeatherMix().Snow > 0.3, FString::Printf(TEXT("nevando: %.2f"), Sim.GetWeatherMix().Snow));
		Check(Sim.GetMoney() == FCitySimulation::SandboxMoney, FString::Printf(TEXT("a obra não tirou dinheiro: %lld"), Sim.GetMoney()));
		Photo(TEXT("m-sandbox"));
		++Phase;
	}
	if (At(4, 6.3))
	{
		CitySubsystem->SetSandboxPanelVisible(false);
		CitySubsystem->OpenMenu(EQuadraMenu::Pause);
		++Phase;
	}
	if (At(5, 6.8))
	{
		Photo(TEXT("m-pausa"));
		++Phase;
	}
	if (At(6, 7.2))
	{
		CitySubsystem->CloseMenu();
		Quit();
		++Phase;
	}
}

void AQuadraTestRunner::TickGovernment()
{
	UQuadraCitySubsystem* CitySubsystem = City();
	AQuadraCameraPawn* Pawn = Camera();
	AQuadraHUD* Hud = GetWorld()->GetFirstPlayerController() ? Cast<AQuadraHUD>(GetWorld()->GetFirstPlayerController()->GetHUD()) : nullptr;
	if (!CitySubsystem || !CitySubsystem->IsReady() || !Pawn || !Hud || !Hud->GetHudWidget().IsValid())
	{
		return;
	}
	FCitySimulation& Sim = CitySubsystem->GetSim();
	const FCityData& Data = Sim.GetData();
	auto Look = [Pawn](double X, double Y, double Yaw, double Distance, double Pitch)
	{
		Pawn->SetView(FVector2D(X, Y), Yaw, Distance);
		Pawn->SetPitch(Pitch);
	};
	if (At(0, 1.0))
	{
		Check(Data.Traffic.Toll.bEnabled && Data.Economy.bCondos && Data.Economy.LoanOptions.Num() > 0, TEXT("os dados de verdade ligam pedágio, condomínio e banco"));
		Check(!Sim.IsUnlocked(EUnlockKind::Feature, static_cast<int32>(EUnlockFeature::Government)), TEXT("sem prefeitura, o governo está travado"));
		Sim.AddMoney(100000000);
		Sim.ReachPopulation(TNumericLimits<int32>::Max());
		CitySubsystem->Enqueue(MakeUnique<FCmdGrantPlots>(INDEX_NONE));
		Console(TEXT("quadra.Estrada -400 0 400 0 avenida"));
		Console(TEXT("quadra.Estrada -400 160 400 160"));
		Console(TEXT("quadra.Estrada -400 -160 400 -160"));
		for (const int32 X : { -400, -240, -80, 80, 240, 400 })
		{
			Console(*FString::Printf(TEXT("quadra.Estrada %d -160 %d 160"), X, X));
		}
		// A rua da vitrine dos prédios do governo, longe do resto.
		Console(TEXT("quadra.Estrada -400 480 400 480"));
		Console(TEXT("quadra.Estrada 0 160 0 480"));
		// O quartel pede a prefeitura funcionando e o tribunal pede uma delegacia; a vitrine não espera por eles.
		Console(TEXT("quadra.Liberar predio:quartel"));
		Console(TEXT("quadra.Liberar predio:tribunal"));
		++Phase;
	}
	if (At(1, 1.3))
	{
		Console(TEXT("quadra.Servico usina -360 -154"));
		Console(TEXT("quadra.Servico estacao_agua -296 -154"));
		Console(TEXT("quadra.Servico usina 296 -154"));
		Console(TEXT("quadra.Servico estacao_agua 360 -154"));
		Console(TEXT("quadra.Servico tratamento_esgoto 200 -154"));
		// A prefeitura e o banco da cidade, na rua de cima: são eles que liberam governo, políticas, impostos e empréstimo.
		Console(TEXT("quadra.Servico prefeitura 120 166"));
		Console(TEXT("quadra.Servico banco 200 166"));
		Console(TEXT("quadra.Zona industrial -400 -220 400 -161"));
		Console(TEXT("quadra.Zona comercial -400 -159 400 -0.1"));
		Console(TEXT("quadra.Zona residencial -400 0.1 80 159"));
		Console(TEXT("quadra.Zona escritorio 80 0.1 400 159"));
		// O condomínio no quarteirão de casas da esquerda, cortado pela rua do x = -240 (as duas portarias).
		Console(TEXT("quadra.Condominio -392 10 -88 150"));
		// Pedágio no meio da avenida e numa rua de cima.
		Console(TEXT("quadra.Pedagio 0 0"));
		// A segunda na única ligação até a rua da vitrine: ali não tem desvio, e quem vai para lá paga.
		Console(TEXT("quadra.Pedagio 0 320"));
		++Phase;
	}
	if (At(2, 1.6)) { Console(TEXT("quadra.CrescerPredios 3000")); ++Phase; }
	if (At(3, 2.0)) { Console(TEXT("quadra.Cidadaos 100000")); Console(TEXT("quadra.Veiculos 200")); ++Phase; }
	if (At(4, 2.4))
	{
		Console(TEXT("quadra.AvancarDias 3"));
		++Phase;
	}
	if (At(5, 2.8))
	{
		Check(Sim.IsUnlocked(EUnlockKind::Feature, static_cast<int32>(EUnlockFeature::Government)), TEXT("a prefeitura liberou o governo"));
		Check(Sim.IsUnlocked(EUnlockKind::Feature, static_cast<int32>(EUnlockFeature::Loans)), TEXT("o banco liberou o empréstimo"));
		Console(TEXT("quadra.Emprestimo 1"));
		// A vitrine: um de cada prédio novo do M18, da esquerda para a direita, ao sul da rua.
		const TCHAR* Ids[] = { TEXT("prefeitura"), TEXT("banco"), TEXT("quartel"), TEXT("tribunal") };
		double X = -392.0;
		for (const TCHAR* Id : Ids)
		{
			const int32 Type = Data.Services.FindType(Id);
			if (Type != INDEX_NONE)
			{
				Console(*FString::Printf(TEXT("quadra.Servico %s %.0f 474"), Id, X + 4.0));
				X += (Data.Services.Types[Type].WidthCells + 1) * 8.0;
			}
		}
		Console(TEXT("quadra.Zona comercial -40 480.1 400 540"));
		CitySubsystem->SetSpeedIndex(Sim.GetClock().FindSpeed(TEXT("4x")));
		++Phase;
	}
	struct FShot { const TCHAR* Name; double X, Y, Yaw, Distance, Pitch; int32 Panel; };
	// Panel: 0 nenhum, 1 aba Banco, 2 resumo do orçamento, 3 lista dos condomínios.
	static const FShot Shots[] = {
		{ TEXT("g-cidade"), 0.0, 0.0, 20.0, 520.0, 50.0, 0 },
		{ TEXT("g-pedagio"), 0.0, 0.0, 30.0, 55.0, 22.0, 0 },
		{ TEXT("g-pedagio-rua"), 0.0, 320.0, 120.0, 50.0, 25.0, 0 },
		{ TEXT("g-condominio"), -240.0, 80.0, 20.0, 260.0, 55.0, 0 },
		{ TEXT("g-portaria"), -240.0, 156.0, 270.0, 38.0, 16.0, 0 },
		{ TEXT("g-vitrine"), -300.0, 462.0, 255.0, 170.0, 30.0, 0 },
		{ TEXT("g-vitrine-quartel"), -230.0, 458.0, 250.0, 130.0, 32.0, 0 },
		{ TEXT("g-banco"), 0.0, 0.0, 20.0, 520.0, 50.0, 1 },
		{ TEXT("g-orcamento"), 0.0, 0.0, 20.0, 520.0, 50.0, 2 },
		{ TEXT("g-condominios"), -240.0, 80.0, 20.0, 300.0, 55.0, 3 },
	};
	for (int32 Shot = 0; Shot < UE_ARRAY_COUNT(Shots); ++Shot)
	{
		const FShot& S = Shots[Shot];
		const int32 LookPhase = 6 + Shot * 2;
		if (At(LookPhase, 4.0 + Shot * 1.5))
		{
			Look(S.X, S.Y, S.Yaw, S.Distance, S.Pitch);
			CitySubsystem->SetBudgetVisible(S.Panel == 1 || S.Panel == 2);
			Hud->GetHudWidget()->SetBudgetTab(S.Panel == 1 ? EQuadraBudgetTab::Bank : EQuadraBudgetTab::Summary);
			if (AQuadraPlayerController* PC = Controller())
			{
				PC->SetActiveTool(EQuadraTool::Select);
				if (S.Panel == 3)
				{
					for (const FQuadraMenuCategory& Category : CitySubsystem->GetPresentation().Menus.Categories)
					{
						for (const FQuadraMenuItem& Item : Category.Items)
						{
							if (Item.Tool == EQuadraTool::Condo)
							{
								PC->ChooseMenuItem(Item);
							}
						}
					}
				}
			}
			++Phase;
		}
		if (At(LookPhase + 1, 4.9 + Shot * 1.5)) { Photo(S.Name); ++Phase; }
	}
	const int32 CheckPhase = 6 + UE_ARRAY_COUNT(Shots) * 2;
	if (At(CheckPhase, 4.0 + UE_ARRAY_COUNT(Shots) * 1.5 + 0.5))
	{
		CitySubsystem->SetBudgetVisible(false);
		if (AQuadraPlayerController* PC = Controller())
		{
			PC->SetActiveTool(EQuadraTool::Select);
		}
		const FTrafficSystem& Traffic = Sim.GetTraffic();
		Check(Traffic.GetBooths().Num() == 2, FString::Printf(TEXT("%d cabine(s) de pedágio"), Traffic.GetBooths().Num()));
		Check(Traffic.GetTollTotal() > 0.0, FString::Printf(TEXT("o pedágio arrecadou %.0f"), Traffic.GetTollTotal()));
		Check(Sim.GetEconomy().GetLoans().Num() == 1, FString::Printf(TEXT("%d empréstimo(s) ativo(s)"), Sim.GetEconomy().GetLoans().Num()));
		const FCondominiums& Condos = Sim.GetCondos();
		Check(Condos.Count() == 1 && Condos.IsFunded(0, Data), TEXT("um condomínio com a mensalidade pagando a segurança"));
		int32 Inside = 0, LowInside = 0;
		Sim.GetBuildings().ForEach([&](int32, const FBuilding& B)
		{
			if (!B.IsPublic() && Data.Buildings.Types.IsValidIndex(B.Type) && Data.Buildings.Types[B.Type].Households > 0 && Condos.Find(B.Center) != INDEX_NONE)
			{
				++Inside;
				if (B.Class == 0)
				{
					++LowInside;
					UE_LOG(LogCity, Display, TEXT("QUADRA: casa de classe baixa no condomínio em (%.1f, %.1f), tipo %s"), B.Center.X, B.Center.Y, *Data.Buildings.Types[B.Type].Id);
				}
			}
		});
		Check(Inside > 0 && LowInside == 0, FString::Printf(TEXT("%d casa(s) no condomínio, %d de classe baixa"), Inside, LowInside));
		int32 Drawn = 0, Gates = 0, Walls = 0;
		for (TActorIterator<AQuadraCivicRenderer> It(GetWorld()); It; ++It)
		{
			Drawn = It->GetDrawnBooths();
			Gates = It->GetDrawnGates();
			Walls = It->GetDrawnWalls();
		}
		Check(Drawn == 2 && Gates >= 2 && Walls > 100, FString::Printf(TEXT("desenho: %d cabine(s), %d portaria(s), %d pedaço(s) de muro"), Drawn, Gates, Walls));
		Console(TEXT("quadra.Pedagio"));
		Console(TEXT("quadra.Emprestimo"));
		Console(TEXT("quadra.Condominio"));
		++Phase;
	}
	if (At(CheckPhase + 1, 4.0 + UE_ARRAY_COUNT(Shots) * 1.5 + 0.8)) { Quit(); ++Phase; }
}

void AQuadraTestRunner::TickBuses()
{
	UQuadraCitySubsystem* CitySubsystem = City();
	AQuadraCameraPawn* Pawn = Camera();
	if (!CitySubsystem || !CitySubsystem->IsReady() || !Pawn)
	{
		return;
	}
	FCitySimulation& Sim = CitySubsystem->GetSim();
	auto Look = [Pawn](double X, double Y, double Yaw, double Distance, double Pitch)
	{
		Pawn->SetView(FVector2D(X, Y), Yaw, Distance);
		Pawn->SetPitch(Pitch);
	};
	if (At(0, 1.0))
	{
		Check(Sim.GetData().Traffic.Bus.bEnabled, TEXT("os dados de verdade ligam o ônibus"));
		Sim.AddMoney(100000000);
		Sim.ReachPopulation(TNumericLimits<int32>::Max());
		CitySubsystem->Enqueue(MakeUnique<FCmdGrantPlots>(INDEX_NONE));
		Console(TEXT("quadra.Estrada -400 0 400 0 avenida"));
		Console(TEXT("quadra.Estrada -400 160 400 160"));
		Console(TEXT("quadra.Estrada -400 -160 400 -160"));
		for (const int32 X : { -400, -240, -80, 80, 240, 400 })
		{
			Console(*FString::Printf(TEXT("quadra.Estrada %d -160 %d 160"), X, X));
		}
		++Phase;
	}
	if (At(1, 1.3))
	{
		Console(TEXT("quadra.Servico usina -360 -154"));
		Console(TEXT("quadra.Servico estacao_agua -296 -154"));
		Console(TEXT("quadra.Servico usina 296 -154"));
		Console(TEXT("quadra.Servico estacao_agua 360 -154"));
		Console(TEXT("quadra.Servico usina -56 -154"));
		Console(TEXT("quadra.Servico estacao_agua 40 -154"));
		Console(TEXT("quadra.Servico tratamento_esgoto -200 -154"));
		Console(TEXT("quadra.Servico tratamento_esgoto 200 -154"));
		Console(TEXT("quadra.Servico garagem_onibus -136 -166"));
		Console(TEXT("quadra.Zona industrial -400 -220 400 -161"));
		Console(TEXT("quadra.Zona comercial -400 -159 400 -0.1"));
		Console(TEXT("quadra.Zona residencial -400 0.1 400 159"));
		Console(TEXT("quadra.Zona residencial -400 161 400 220"));
		++Phase;
	}
	if (At(2, 1.6)) { Console(TEXT("quadra.CrescerPredios 3000")); ++Phase; }
	if (At(3, 2.0))
	{
		Console(TEXT("quadra.Cidadaos 100000"));
		Console(TEXT("quadra.Veiculos 150"));
		// Pontos: cinco na avenida, três na rua de cima e três na da indústria.
		for (const int32 X : { -320, -160, 0, 160, 320 })
		{
			Console(*FString::Printf(TEXT("quadra.Ponto %d 6"), X));
		}
		for (const int32 X : { -320, 0, 320 })
		{
			Console(*FString::Printf(TEXT("quadra.Ponto %d 166"), X));
			Console(*FString::Printf(TEXT("quadra.Ponto %d -166"), X));
		}
		++Phase;
	}
	if (At(4, 2.3))
	{
		Console(TEXT("quadra.Linha -320 6 -160 6 0 6 160 6 320 6 4"));
		Console(TEXT("quadra.Linha -320 166 320 166 320 -166 -320 -166 3"));
		++Phase;
	}
	if (At(5, 2.6)) { Console(TEXT("quadra.AvancarDias 25")); ++Phase; }
	if (At(6, 4.2))
	{
		// Em 10x: em 1x, as fotos duram poucos segundos de cidade, e a conta de viagens de ônibus ficava no acaso.
		CitySubsystem->SetSpeedIndex(Sim.GetClock().FindSpeed(TEXT("10x")));
		++Phase;
	}
	struct FShot { const TCHAR* Name; double X, Y, Yaw, Distance, Pitch; EQuadraMap Map; bool bPanel; };
	static const FShot Shots[] = {
		{ TEXT("o-cidade"), 0.0, 0.0, 20.0, 520.0, 50.0, EQuadraMap::None, false },
		{ TEXT("o-mapa-onibus"), 0.0, 0.0, 0.0, 560.0, 80.0, EQuadraMap::Transit, false },
		{ TEXT("o-ponto"), -150.0, 8.0, 75.0, 32.0, 24.0, EQuadraMap::None, false },
		{ TEXT("o-avenida"), 80.0, 0.0, 250.0, 120.0, 30.0, EQuadraMap::None, false },
		{ TEXT("o-garagem"), -136.0, -180.0, 80.0, 70.0, 32.0, EQuadraMap::None, false },
		{ TEXT("o-painel-linhas"), 0.0, 0.0, 20.0, 520.0, 50.0, EQuadraMap::None, true },
	};
	for (int32 Shot = 0; Shot < UE_ARRAY_COUNT(Shots); ++Shot)
	{
		const FShot& S = Shots[Shot];
		const int32 LookPhase = 7 + Shot * 2;
		if (At(LookPhase, 5.0 + Shot * 1.5))
		{
			CitySubsystem->SetMapMode(S.Map);
			Look(S.X, S.Y, S.Yaw, S.Distance, S.Pitch);
			if (AQuadraPlayerController* PC = Controller())
			{
				PC->SetActiveTool(S.bPanel ? EQuadraTool::BusLine : EQuadraTool::Select);
			}
			++Phase;
		}
		if (At(LookPhase + 1, 5.9 + Shot * 1.5)) { Photo(S.Name); ++Phase; }
	}
	const int32 CheckPhase = 7 + UE_ARRAY_COUNT(Shots) * 2;
	if (At(CheckPhase, 5.0 + UE_ARRAY_COUNT(Shots) * 1.5 + 0.5))
	{
		CitySubsystem->SetMapMode(EQuadraMap::None);
		if (AQuadraPlayerController* PC = Controller())
		{
			PC->SetActiveTool(EQuadraTool::Select);
		}
		const FTransitSystem& Transit = Sim.GetTransit();
		const FTransitStats& S = Transit.GetStats();
		Check(Transit.CountStops() == 11, FString::Printf(TEXT("%d pontos (11)"), Transit.CountStops()));
		Check(Transit.CountLines() == 2, FString::Printf(TEXT("%d linhas (2)"), Transit.CountLines()));
		Check(Transit.TotalBuses() == 7, FString::Printf(TEXT("%d ônibus (7)"), Transit.TotalBuses()));
		Check(S.ByBus > 0 && S.Boarded > 0, FString::Printf(TEXT("viagens: a pé %lld, carro %lld, ônibus %lld, sem modo %lld/%lld; embarques %lld, chegadas %lld, desistências %lld"),
			S.Walked, S.ByCar, S.ByBus, S.NoModeReached, S.NoModeLost, S.Boarded, S.Arrived, S.GaveUp));
		Check(Transit.Validate(Sim.GetRoads()).Num() == 0, TEXT("o transporte está são"));
		for (TActorIterator<AQuadraTransitRenderer> It(GetWorld()); It; ++It)
		{
			Check(It->GetDrawnStops() == Transit.CountStops(), FString::Printf(TEXT("o desenho tem %d de %d pontos"), It->GetDrawnStops(), Transit.CountStops()));
		}
		Console(TEXT("quadra.Linhas"));
		++Phase;
	}
	if (At(CheckPhase + 1, 5.0 + UE_ARRAY_COUNT(Shots) * 1.5 + 0.8)) { Quit(); ++Phase; }
}

void AQuadraTestRunner::TickServices2()
{
	UQuadraCitySubsystem* CitySubsystem = City();
	AQuadraCameraPawn* Pawn = Camera();
	if (!CitySubsystem || !CitySubsystem->IsReady() || !Pawn)
	{
		return;
	}
	FCitySimulation& Sim = CitySubsystem->GetSim();
	const FCityData& Data = Sim.GetData();
	auto Look = [Pawn](double X, double Y, double Yaw, double Distance, double Pitch)
	{
		Pawn->SetView(FVector2D(X, Y), Yaw, Distance);
		Pawn->SetPitch(Pitch);
	};
	if (At(0, 1.0))
	{
		Sim.AddMoney(100000000);
		Sim.ReachPopulation(TNumericLimits<int32>::Max());
		CitySubsystem->Enqueue(MakeUnique<FCmdGrantPlots>(INDEX_NONE));
		// Desde o M18 a cadeia pede um tribunal; a vitrine não espera por ele.
		Console(TEXT("quadra.Liberar predio:cadeia"));
		Console(TEXT("quadra.Estrada -400 0 400 0 avenida"));
		Console(TEXT("quadra.Estrada -400 160 400 160"));
		Console(TEXT("quadra.Estrada -400 -160 400 -160"));
		for (const int32 X : { -400, -240, -80, 80, 240, 400 })
		{
			Console(*FString::Printf(TEXT("quadra.Estrada %d -160 %d 160"), X, X));
		}
		// A avenida da vitrine, longe do resto: prédios públicos ao sul, comércio ao norte.
		Console(TEXT("quadra.Estrada -400 480 400 480 avenida"));
		++Phase;
	}
	if (At(1, 1.3))
	{
		Console(TEXT("quadra.Servico usina -360 -154"));
		Console(TEXT("quadra.Servico estacao_agua -296 -154"));
		Console(TEXT("quadra.Servico usina 296 -154"));
		Console(TEXT("quadra.Servico estacao_agua 360 -154"));
		Console(TEXT("quadra.Servico usina -56 -154"));
		Console(TEXT("quadra.Servico estacao_agua 40 -154"));
		Console(TEXT("quadra.Servico usina -200 -154"));
		Console(TEXT("quadra.Servico estacao_agua 200 -154"));
		Console(TEXT("quadra.Servico tratamento_esgoto -136 -154"));
		Console(TEXT("quadra.Servico tratamento_esgoto 120 -154"));
		Console(TEXT("quadra.Servico aterro -320 -166"));
		Console(TEXT("quadra.Servico reciclagem -200 -166"));
		Console(TEXT("quadra.Servico delegacia -200 166"));
		Console(TEXT("quadra.Servico bombeiros -150 166"));
		Console(TEXT("quadra.Servico posto_saude -100 166"));
		Console(TEXT("quadra.Servico coleta_lixo -40 166"));
		Console(TEXT("quadra.Servico parque 40 166"));
		Console(TEXT("quadra.Servico correios 120 166"));
		Console(TEXT("quadra.Servico praca 200 166"));
		Console(TEXT("quadra.Servico biblioteca 280 166"));
		Console(TEXT("quadra.Zona industrial -400 -220 400 -161"));
		Console(TEXT("quadra.Zona comercial -400 -159 400 -0.1"));
		Console(TEXT("quadra.Zona residencial -400 0.1 400 159"));
		Console(TEXT("quadra.Zona residencial -400 161 400 220"));
		++Phase;
	}
	if (At(2, 1.6)) { Console(TEXT("quadra.CrescerPredios 3000")); ++Phase; }
	if (At(3, 2.0))
	{
		Console(TEXT("quadra.Cidadaos 100000"));
		Console(TEXT("quadra.Veiculos 300"));
		++Phase;
	}
	if (At(4, 2.4)) { Console(TEXT("quadra.AvancarDias 30")); ++Phase; }
	if (At(5, 4.0))
	{
		Console(TEXT("quadra.Zona comercial -400 480.1 400 540"));
		++Phase;
	}
	if (At(6, 4.3))
	{
		// Um de cada prédio público novo (e a usina a gás), da esquerda para a direita, com uma célula de folga.
		const TCHAR* Public[] = { TEXT("usina"), TEXT("usina_carvao"), TEXT("usina_solar"), TEXT("usina_eolica"), TEXT("tratamento_esgoto"), TEXT("hospital"),
			TEXT("cadeia"), TEXT("aterro"), TEXT("reciclagem"), TEXT("parque"), TEXT("praca"), TEXT("correios"), TEXT("biblioteca") };
		double X = -392.0;
		for (const TCHAR* Id : Public)
		{
			const int32 Type = Data.Services.FindType(Id);
			if (Type != INDEX_NONE)
			{
				Console(*FString::Printf(TEXT("quadra.Servico %s %.0f 464"), Id, X + 4.0));
				X += (Data.Services.Types[Type].WidthCells + 1) * 8.0;
			}
		}
		const TCHAR* Shops[] = { TEXT("mercadinho"), TEXT("farmacia"), TEXT("restaurante"), TEXT("loja"), TEXT("academia"), TEXT("posto_gasolina"),
			TEXT("mercado"), TEXT("supermercado"), TEXT("centro_comercial"), TEXT("shopping") };
		X = -392.0;
		for (const TCHAR* Id : Shops)
		{
			const int32 Type = Data.Buildings.Types.IndexOfByPredicate([Id](const FBuildingType& T) { return T.Id == Id; });
			if (Type != INDEX_NONE)
			{
				Console(*FString::Printf(TEXT("quadra.Predio %.0f 486 %s"), X + 4.0, Id));
				X += (Data.Buildings.Types[Type].WidthCells + 1) * 8.0;
			}
		}
		CitySubsystem->SetSpeedIndex(Sim.GetClock().FindSpeed(TEXT("1x")));
		++Phase;
	}
	struct FShot { const TCHAR* Name; double X, Y, Yaw, Distance, Pitch; EQuadraMap Map; };
	static const FShot Shots[] = {
		{ TEXT("s-cidade"), 0.0, 0.0, 20.0, 520.0, 50.0, EQuadraMap::None },
		{ TEXT("s-mapa-esgoto"), 0.0, 0.0, 0.0, 560.0, 80.0, EQuadraMap::Sewage },
		{ TEXT("s-mapa-lazer"), 0.0, 0.0, 0.0, 560.0, 80.0, EQuadraMap::Leisure },
		{ TEXT("s-mapa-poluicao"), 0.0, 0.0, 0.0, 560.0, 80.0, EQuadraMap::Pollution },
		{ TEXT("s-vitrine-usinas"), -310.0, 462.0, 255.0, 170.0, 30.0, EQuadraMap::None },
		{ TEXT("s-vitrine-servicos"), -110.0, 462.0, 255.0, 190.0, 30.0, EQuadraMap::None },
		{ TEXT("s-vitrine-comercio"), -300.0, 494.0, 75.0, 170.0, 34.0, EQuadraMap::None },
		{ TEXT("s-vitrine-shopping"), -130.0, 494.0, 75.0, 200.0, 34.0, EQuadraMap::None },
	};
	for (int32 Shot = 0; Shot < UE_ARRAY_COUNT(Shots); ++Shot)
	{
		const FShot& S = Shots[Shot];
		const int32 LookPhase = 7 + Shot * 2;
		if (At(LookPhase, 5.0 + Shot * 1.5))
		{
			CitySubsystem->SetMapMode(S.Map);
			Look(S.X, S.Y, S.Yaw, S.Distance, S.Pitch);
			++Phase;
		}
		if (At(LookPhase + 1, 5.9 + Shot * 1.5)) { Photo(S.Name); ++Phase; }
	}
	const int32 CheckPhase = 7 + UE_ARRAY_COUNT(Shots) * 2;
	if (At(CheckPhase, 5.0 + UE_ARRAY_COUNT(Shots) * 1.5 + 0.5))
	{
		CitySubsystem->SetMapMode(EQuadraMap::None);
		const FGarbageDay& G = Sim.GetServices().GetGarbage();
		Check(G.Collected > 0.0 && G.LandfillStored > 0.0, FString::Printf(TEXT("lixo: coletado %.0f, reciclado %.0f, no aterro %.0f (guardado %.0f), para fora %.0f"),
			G.Collected, G.Recycled, G.Landfilled, G.LandfillStored, G.Exported));
		int32 Sewage = 0, Zoned = 0, PublicShowcase = 0, ShopShowcase = 0;
		TSet<int32> ShopTypes;
		Sim.GetBuildings().ForEach([&](int32, const FBuilding& B)
		{
			if (B.IsPublic())
			{
				PublicShowcase += B.Center.Y > 400.0 ? 1 : 0;
				return;
			}
			if (B.Center.Y > 400.0)
			{
				++ShopShowcase;
				return;
			}
			++Zoned;
			Sewage += B.bSewage ? 1 : 0;
			if (Data.Zones.Types.IsValidIndex(B.Zone) && Data.Zones.Types[B.Zone].Role == EZoneRole::Commerce)
			{
				ShopTypes.Add(B.Type);
			}
		});
		Check(Sewage > Zoned / 2, FString::Printf(TEXT("esgoto em %d de %d prédios"), Sewage, Zoned));
		Check(ShopTypes.Num() >= 4, FString::Printf(TEXT("%d tipos de comércio nasceram sozinhos"), ShopTypes.Num()));
		Check(PublicShowcase >= 13, FString::Printf(TEXT("vitrine com %d prédios públicos (13)"), PublicShowcase));
		Check(ShopShowcase >= 10, FString::Printf(TEXT("vitrine com %d prédios de comércio (10)"), ShopShowcase));
		Check(Sim.GetServices().GetTotals(EServiceKind::Leisure).Served > 0, TEXT("o parque e a praça atendem alguém"));
		Console(TEXT("quadra.Comercio 0 -14"));
		Console(TEXT("quadra.Comercio shopping"));
		Console(TEXT("quadra.Alcance"));
		Console(TEXT("quadra.Alcance -200 166"));
		++Phase;
	}
	if (At(CheckPhase + 1, 5.0 + UE_ARRAY_COUNT(Shots) * 1.5 + 0.8)) { Quit(); ++Phase; }
}

void AQuadraTestRunner::TickRoads2()
{
	UQuadraCitySubsystem* CitySubsystem = City();
	AQuadraCameraPawn* Pawn = Camera();
	if (!CitySubsystem || !CitySubsystem->IsReady() || !Pawn)
	{
		return;
	}
	FCitySimulation& Sim = CitySubsystem->GetSim();
	auto Look = [Pawn](double X, double Y, double Yaw, double Distance, double Pitch)
	{
		Pawn->SetView(FVector2D(X, Y), Yaw, Distance);
		Pawn->SetPitch(Pitch);
	};
	if (At(0, 1.0))
	{
		Sim.AddMoney(100000000);
		Sim.ReachPopulation(TNumericLimits<int32>::Max());
		CitySubsystem->Enqueue(MakeUnique<FCmdGrantPlots>(INDEX_NONE));
		Console(TEXT("quadra.Estrada -300 0 300 0 avenida"));
		Console(TEXT("quadra.Estrada 0 -300 0 300 avenida"));
		Console(TEXT("quadra.Estrada -300 160 300 160 avenida_larga"));
		Console(TEXT("quadra.Estrada -300 -160 300 -160 rua_mao_unica"));
		Console(TEXT("quadra.Estrada 160 -300 160 300"));
		Console(TEXT("quadra.Estrada -160 -300 -160 300 calcadao"));
		Console(TEXT("quadra.Estrada -300 -440 300 -440 expressa"));
		++Phase;
	}
	if (At(1, 1.3))
	{
		// A rampa liga a ponta da avenida no meio da rodovia; uma rua direto ali seria recusada.
		Console(TEXT("quadra.Estrada 0 -300 0 -440 rampa"));
		Console(TEXT("quadra.Controle 160 160 rotatoria_m"));
		for (const TCHAR* Arm : { TEXT("quadra.Faixa 10 0"), TEXT("quadra.Faixa -10 0"), TEXT("quadra.Faixa 0 10"), TEXT("quadra.Faixa 0 -10"), TEXT("quadra.Faixa 80 -160") })
		{
			Console(Arm);
		}
		Console(TEXT("quadra.Servico usina -260 28"));
		Console(TEXT("quadra.Servico estacao_agua -230 28"));
		Console(TEXT("quadra.Servico delegacia 60 28"));
		Console(TEXT("quadra.Servico posto_saude 100 -28"));
		Console(TEXT("quadra.Servico coleta_lixo -60 -28"));
		++Phase;
	}
	if (At(2, 1.6))
	{
		Console(TEXT("quadra.Zona residencial -300 -300 300 300"));
		Console(TEXT("quadra.Zona comercial -300 130 300 200"));
		Console(TEXT("quadra.Bairro 360 -300 760 300 organico 80 1"));
		++Phase;
	}
	if (At(3, 2.0))
	{
		Console(TEXT("quadra.CrescerPredios 3000"));
		CitySubsystem->SetSpeedIndex(Sim.GetClock().FindSpeed(TEXT("1x")));
		++Phase;
	}
	if (At(4, 2.4))
	{
		// A economia só recalcula no fim do lote: os moradores vão no quadro seguinte ao dos prédios.
		Console(TEXT("quadra.Cidadaos 100000"));
		Console(TEXT("quadra.Veiculos 300"));
		Console(TEXT("quadra.Pedestres 400"));
		// A 10x até as fotos, para os prédios de serviço terem mandado viatura (a taxa é por segundo de jogo).
		CitySubsystem->SetSpeedIndex(Sim.GetClock().FindSpeed(TEXT("10x")));
		++Phase;
	}
	// A foto pega o quadro seguinte: a câmera muda numa fase e a foto sai na outra.
	struct FShot { const TCHAR* Name; double X, Y, Yaw, Distance, Pitch; };
	static const FShot Shots[] = {
		{ TEXT("e2-sinal"), 0.0, 0.0, 45.0, 75.0, 68.0 },
		{ TEXT("e2-rotatoria"), 160.0, 160.0, 30.0, 110.0, 85.0 },
		{ TEXT("e2-faixa-mao-unica"), 80.0, -160.0, 100.0, 50.0, 62.0 },
		{ TEXT("e2-calcadao"), -160.0, 80.0, 0.0, 70.0, 82.0 },
		{ TEXT("e2-rampa"), 0.0, -400.0, 200.0, 120.0, 45.0 },
		{ TEXT("e2-bairro"), 560.0, 0.0, 30.0, 520.0, 55.0 },
	};
	for (int32 Shot = 0; Shot < UE_ARRAY_COUNT(Shots); ++Shot)
	{
		const FShot& S = Shots[Shot];
		const int32 LookPhase = 5 + Shot * 2;
		if (At(LookPhase, 12.0 + Shot * 1.5))
		{
			CitySubsystem->SetSpeedIndex(Sim.GetClock().FindSpeed(TEXT("1x")));
			Look(S.X, S.Y, S.Yaw, S.Distance, S.Pitch);
			++Phase;
		}
		if (At(LookPhase + 1, 12.8 + Shot * 1.5)) { Photo(S.Name); ++Phase; }
	}
	if (At(17, 21.0))
	{
		const FRoadGraph& Roads = Sim.GetRoads();
		const TArray<FString> Problems = Roads.Validate(Sim.GetData().Roads.Rules.MinLengthM);
		Check(Problems.Num() == 0, FString::Printf(TEXT("grafo são (%s)"), *FString::Join(Problems, TEXT(" | "))));
		int32 Oneway = 0, Crossings = 0;
		Roads.ForEachEdge([&](FRoadEdgeId, const FRoadEdge& E)
		{
			Oneway += E.Oneway != ERoadOneway::Both ? 1 : 0;
			Crossings += (E.bCrossA ? 1 : 0) + (E.bCrossB ? 1 : 0) + E.MidCrossings.Num();
		});
		Check(Oneway > 0 && Crossings >= 5, FString::Printf(TEXT("mão única (%d trechos) e faixas de pedestres (%d)"), Oneway, Crossings));
		const FRoadNodeId Center = Roads.FindNearestNode(FVector2D(0.0, 0.0), 8.0);
		Check(Center.IsSet() && FTrafficSystem::EffectiveControl(Roads, Sim.GetData(), Center) == ENodeControl::Signal, TEXT("avenida com avenida ganhou sinal"));
		const FRoadNodeId Round = Roads.FindNearestNode(FVector2D(160.0, 160.0), 8.0);
		Check(Round.IsSet() && Roads.GetNode(Round).Control == ENodeControl::RoundaboutM, TEXT("rotatória posta"));
		Check(Roads.FindNearestEdge(FVector2D(0.0, -380.0), 4.0).IsSet(), TEXT("rampa ligou a avenida na rodovia"));
		Check(Roads.FindNearestEdge(FVector2D(560.0, 0.0), 120.0).IsSet() && Sim.GetLastDistrict().bValid, TEXT("bairro orgânico construído"));
		const FPedestrianStats& Walk = Sim.GetPedestrians().GetStats();
		Check(Walk.Spawned > 0 && Walk.Crossings > 0, FString::Printf(TEXT("pedestres: %lld saíram, %lld atravessaram, %lld chegaram, %d andando"), Walk.Spawned, Walk.Crossings, Walk.Arrived, Walk.Agents));
		int32 Service = 0;
		for (int32 Slot = 0; Slot < Sim.GetTraffic().GetSlotCount(); ++Slot)
		{
			Service += Sim.GetTraffic().IsAlive(Slot) && Sim.GetTraffic().GetView(Slot).Class == EVehicleClass::Service ? 1 : 0;
		}
		UE_LOG(LogCity, Display, TEXT("QUADRA: veículos de serviço na rua agora: %d de %d"), Service, Sim.GetTraffic().Num());
		++Phase;
	}
	// Painel do sinal (M19): o controle de cruzamento clicado no sinal do centro, o painel embaixo do menu Trânsito.
	if (At(18, 21.3))
	{
		if (AQuadraPlayerController* PC = Controller())
		{
			for (const FQuadraMenuCategory& Category : CitySubsystem->GetPresentation().Menus.Categories)
			{
				for (const FQuadraMenuItem& Item : Category.Items)
				{
					if (Item.Tool == EQuadraTool::Control && Item.Type == TEXT("sinal"))
					{
						PC->ChooseMenuItem(Item);
					}
				}
			}
			if (FRoadNodeId* Selected = PC->GetToolMutable(EQuadraTool::Control).SelectedNode())
			{
				*Selected = Sim.GetRoads().FindNearestNode(FVector2D(0.0, 0.0), 8.0);
			}
		}
		// Ciclo de 70 s com 60% do verde para a primeira fase, como o botão faria.
		const FRoadNodeId Center = Sim.GetRoads().FindNearestNode(FVector2D(0.0, 0.0), 8.0);
		CitySubsystem->Enqueue(MakeUnique<FCmdSetSignalTiming>(Center, 70.f, 0.6f));
		Look(0.0, 0.0, 45.0, 75.0, 68.0);
		++Phase;
	}
	if (At(19, 22.1)) { Photo(TEXT("e2-painel-sinal")); ++Phase; }
	if (At(20, 22.3))
	{
		const FRoadNodeId Center = Sim.GetRoads().FindNearestNode(FVector2D(0.0, 0.0), 8.0);
		double Cycle = 0.0, Green0 = 0.0;
		Sim.GetTraffic().GetSignalTiming(Sim.GetRoads(), Sim.GetData(), Center, Cycle, Green0);
		Check(FMath::IsNearlyEqual(Cycle, 70.0, 0.01) && FMath::IsNearlyEqual(Green0, 42.0, 0.01), FString::Printf(TEXT("sinal ajustado: ciclo %.0f s, verde da primeira fase %.0f s"), Cycle, Green0));
		if (AQuadraPlayerController* PC = Controller())
		{
			PC->SetActiveTool(EQuadraTool::Select);
		}
		++Phase;
	}
	if (At(21, 22.6)) { Quit(); ++Phase; }
}

void AQuadraTestRunner::TickLanguages()
{
	AQuadraPlayerController* PC = Controller();
	UQuadraCitySubsystem* C = City();
	const AQuadraHUD* Hud = PC ? Cast<AQuadraHUD>(PC->GetHUD()) : nullptr;
	if (!PC || !C || !C->IsReady() || !Hud)
	{
		return;
	}
	const TArray<FString>& Cultures = FQuadraUserSettings::Languages();
	// Uma etapa por vez, com meio segundo entre elas: trocar o idioma refaz o HUD e a foto pega o quadro seguinte.
	if (Clock < LanguageStepAt)
	{
		return;
	}
	LanguageStepAt = Clock + 0.5;
	if (LanguageIndex == 0 && LanguageStep == 0)
	{
		// Cidade com o que aparece nos textos longos: zona pintada, prédio, orçamento com números.
		Console(TEXT("quadra.Dinheiro 1000000"));
		Console(TEXT("quadra.Estrada -200 0 200 0"));
		Console(TEXT("quadra.Zona residencial -200 0 200 40"));
		Console(TEXT("quadra.CrescerPredios 20"));
		if (AQuadraCameraPawn* Pawn = Camera())
		{
			Pawn->SetView(FVector2D(0.0, 0.0), 40.0, 420.0);
		}
	}
	if (LanguageIndex >= Cultures.Num())
	{
		Check(OverflowTotal == 0, FString::Printf(TEXT("nenhum texto cortado nos %d idiomas (%d achado(s))"), Cultures.Num(), OverflowTotal));
		C->SetLanguageForTest(TEXT("pt-BR"));
		Quit();
		LanguageIndex = 1000;
		return;
	}
	const FString Culture = Cultures[LanguageIndex];
	auto Overflow = [this, Hud, &Culture](const TCHAR* Where)
	{
		TArray<FString> Found;
		FindOverflow(Hud->GetHudWidget(), Found);
		FindOverflow(Hud->GetMenusWidget(), Found);
		OverflowTotal += Found.Num();
		Check(Found.Num() == 0, FString::Printf(TEXT("%s, %s: nenhum texto cortado%s%s"), *Culture, Where, Found.Num() ? TEXT(": ") : TEXT(""), *FString::Join(Found, TEXT(" | "))));
	};
	switch (LanguageStep)
	{
	case 0:
		C->SetLanguageForTest(Culture);
		C->CloseMenu();
		C->SetBudgetVisible(true);
		break;
	case 1:
		// O HUD foi refeito com o idioma novo: abre o submenu de zoneamento e a aba de impostos.
		if (Hud->GetHudWidget().IsValid())
		{
			Hud->GetHudWidget()->SetOpenCategory(1);
			Hud->GetHudWidget()->SetBudgetTab(EQuadraBudgetTab::Taxes);
		}
		break;
	case 2:
		Check(FInternationalization::Get().GetCurrentCulture()->GetName() == Culture, FString::Printf(TEXT("idioma ativo é %s"), *Culture));
		{
			// Prova de que o .locres do idioma carregou: um texto do HUD sai traduzido.
			static const TMap<FString, FString> Funds = {
				{ TEXT("pt-BR"), TEXT("Caixa") }, { TEXT("en"), TEXT("Funds") }, { TEXT("es"), TEXT("Caja") }, { TEXT("fr"), TEXT("Trésorerie") },
				{ TEXT("de"), TEXT("Kasse") }, { TEXT("it"), TEXT("Cassa") }, { TEXT("ja"), TEXT("資金") }, { TEXT("ko"), TEXT("자금") },
				{ TEXT("zh-Hans"), TEXT("资金") }, { TEXT("ru"), TEXT("Казна") } };
			const FString Shown = NSLOCTEXT("Quadra.Hud", "Caixa", "Caixa").ToString();
			const FString* Expected = Funds.Find(Culture);
			Check(Expected && Shown == *Expected, FString::Printf(TEXT("%s: \"Caixa\" sai traduzido (%s)"), *Culture, *Shown));
		}
		Photo(FString::Printf(TEXT("idioma-%s-hud"), *Culture));
		break;
	case 3:
		Overflow(TEXT("HUD"));
		C->SetBudgetVisible(false);
		C->OpenMenu(EQuadraMenu::Pause);
		C->OpenMenu(EQuadraMenu::Settings);
		C->SetSettingsTab(static_cast<int32>(EQuadraSettingsTab::Controls));
		break;
	case 4:
		Photo(FString::Printf(TEXT("idioma-%s-controles"), *Culture));
		break;
	case 5:
		Overflow(TEXT("controles"));
		C->SetSettingsTab(static_cast<int32>(EQuadraSettingsTab::Video));
		break;
	case 6:
		Photo(FString::Printf(TEXT("idioma-%s-video"), *Culture));
		break;
	case 7:
		Overflow(TEXT("vídeo"));
		C->SetSettingsTab(static_cast<int32>(EQuadraSettingsTab::Language));
		break;
	case 8:
		Overflow(TEXT("idioma"));
		C->BackFromMenu();
		break;
	case 9:
		Photo(FString::Printf(TEXT("idioma-%s-pausa"), *Culture));
		break;
	default:
		Overflow(TEXT("pausa"));
		LanguageStep = -1;
		++LanguageIndex;
		break;
	}
	++LanguageStep;
}

void AQuadraTestRunner::TickCamera()
{
	AQuadraCameraPawn* Pawn = Camera();
	if (!Pawn)
	{
		return;
	}
	const UQuadraCitySubsystem* CitySubsystem = City();
	const double Half = CitySubsystem && CitySubsystem->IsReady() ? CitySubsystem->GetSim().GetData().General.MapSizeM() * 0.5 : 4000.0;

	AQuadraPlayerController* PC = Controller();
	if (At(0, 1.0))
	{
		// Perto, com o cursor de zona numa célula ao lado do centro: confere cursor, cor da ferramenta e material sólido.
		Pawn->SetView(FVector2D::ZeroVector, 30.0, 1.0);
		if (PC)
		{
			PC->SetActiveTool(EQuadraTool::Zone);
			PC->SetTestCursor(FVector2D(12.0, 4.0));
		}
		++Phase;
	}
	if (At(1, 2.0)) { Photo(TEXT("perto")); ++Phase; }
	if (At(2, 2.2))
	{
		if (PC)
		{
			PC->SetTestCursor(TOptional<FVector2D>());
		}
		Pawn->SetView(FVector2D::ZeroVector, 120.0, 1e6);
		++Phase;
	}
	if (At(3, 3.2)) { Photo(TEXT("longe")); ++Phase; }
	if (At(4, 3.4)) { Pawn->SetView(FVector2D(Half, Half), 45.0, 900.0); ++Phase; }
	if (At(5, 4.4))
	{
		Photo(TEXT("borda"));
		Check(FMath::IsNearlyEqual(Pawn->GetPivotM().X, Half), TEXT("pivô preso na borda do mapa"));
		// Inclinação própria: a mais deitada, bem perto do chão, ainda fica acima da folga.
		Pawn->SetView(FVector2D::ZeroVector, 45.0, 1.0);
		Pawn->SetPitch(0.0);
		++Phase;
	}
	if (At(6, 5.4))
	{
		Photo(TEXT("inclinada"));
		const FQuadraCameraConfig& Config = City()->GetPresentation().Camera;
		Check(FMath::IsNearlyEqual(Pawn->GetPitchDeg(), Config.PitchMinDeg), FString::Printf(TEXT("inclinação presa na mínima (%.1f°)"), Pawn->GetPitchDeg()));
		Check(Pawn->GetClearanceM() >= Config.GroundClearanceM - 0.01, FString::Printf(TEXT("câmera acima do chão mais a folga (%.2f m, folga %.1f)"), Pawn->GetClearanceM(), Config.GroundClearanceM));
		Pawn->SetPitch(90.0);
		Check(FMath::IsNearlyEqual(Pawn->GetPitchDeg(), Config.PitchMaxDeg), FString::Printf(TEXT("inclinação presa na máxima (%.1f°)"), Pawn->GetPitchDeg()));
		const double Before = Pawn->GetPitchDeg();
		Pawn->SetView(FVector2D::ZeroVector, 45.0, 2000.0);
		Check(FMath::IsNearlyEqual(Pawn->GetPitchDeg(), Before), TEXT("zoom não mexe na inclinação"));
		++Phase;
	}
	if (At(7, 6.0)) { Quit(); ++Phase; }
}

AQuadraWorldVisuals* AQuadraTestRunner::Visuals() const
{
	for (TActorIterator<AQuadraWorldVisuals> It(GetWorld()); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void AQuadraTestRunner::TickNight()
{
	AQuadraCameraPawn* Pawn = Camera();
	UQuadraCitySubsystem* CitySubsystem = City();
	AQuadraWorldVisuals* World = Visuals();
	if (!Pawn || !CitySubsystem || !CitySubsystem->IsReady() || !World)
	{
		return;
	}
	if (At(0, 1.0))
	{
		Console(TEXT("quadra.Dinheiro 10000000"));
		Console(TEXT("quadra.Populacao 100000"));
		Console(TEXT("quadra.Estrada -240 -160 240 -160"));
		Console(TEXT("quadra.Estrada -240 0 240 0"));
		Console(TEXT("quadra.Estrada -240 160 240 160"));
		Console(TEXT("quadra.Estrada -160 -240 -160 240"));
		Console(TEXT("quadra.Estrada 0 -240 0 240 avenida"));
		Console(TEXT("quadra.Estrada 160 -240 160 240"));
		World->SetHourOverride(10.0);
		Pawn->SetView(FVector2D(0.0, 0.0), 35.0, 420.0);
		++Phase;
	}
	if (At(1, 1.3))
	{
		// O serviço no lote seguinte ao da rua: as células de frente só existem depois que a rua entrou.
		Console(TEXT("quadra.Servico usina -200 -154"));
		Console(TEXT("quadra.Servico estacao_agua -200 -166"));
		Console(TEXT("quadra.Zona residencial -250 -250 0 250"));
		Console(TEXT("quadra.Zona comercial 0 -250 250 0"));
		Console(TEXT("quadra.Zona industrial 0 0 250 250"));
		Console(TEXT("quadra.CrescerPredios 600"));
		++Phase;
	}
	if (At(2, 1.6))
	{
		Console(TEXT("quadra.Cidadaos 100000"));
		Console(TEXT("quadra.Veiculos 300"));
		++Phase;
	}
	// A luz em tempo real (céu, nuvens, Lumen) leva uns segundos para assentar em cada hora.
	if (At(3, 4.5)) { Photo(TEXT("manha")); ++Phase; }
	if (At(4, 4.6)) { World->SetHourOverride(17.4); ++Phase; }
	if (At(5, 8.0)) { Photo(TEXT("por-do-sol")); ++Phase; }
	if (At(6, 8.1)) { World->SetHourOverride(22.0); ++Phase; }
	if (At(7, 11.5))
	{
		Photo(TEXT("noite"));
		Check(World->GetNight() > 0.99, FString::Printf(TEXT("é noite às 22h (%.2f)"), World->GetNight()));
		++Phase;
	}
	if (At(8, 11.6)) { Pawn->SetView(FVector2D(-160.0, -70.0), 90.0, 70.0); Pawn->SetPitch(22.0); ++Phase; }
	if (At(9, 14.5)) { Photo(TEXT("noite-perto")); ++Phase; }
	if (At(10, 14.8)) { Quit(); ++Phase; }
}

void AQuadraTestRunner::TickUltra()
{
	AQuadraCameraPawn* Pawn = Camera();
	UQuadraCitySubsystem* CitySubsystem = City();
	AQuadraWorldVisuals* World = Visuals();
	AQuadraPhotoMode* PhotoMode = nullptr;
	for (TActorIterator<AQuadraPhotoMode> It(GetWorld()); It; ++It)
	{
		PhotoMode = *It;
	}
	if (!Pawn || !CitySubsystem || !CitySubsystem->IsReady() || !World || !PhotoMode)
	{
		return;
	}
	if (At(0, 1.0))
	{
		Console(TEXT("quadra.Dinheiro 10000000"));
		Console(TEXT("quadra.Populacao 100000"));
		Console(TEXT("quadra.Estrada -160 -80 160 -80"));
		Console(TEXT("quadra.Estrada -160 0 160 0 avenida"));
		Console(TEXT("quadra.Estrada -160 80 160 80"));
		Console(TEXT("quadra.Estrada -80 -160 -80 160"));
		Console(TEXT("quadra.Estrada 80 -160 80 160"));
		World->SetHourOverride(17.2);
		++Phase;
	}
	if (At(1, 1.3))
	{
		Console(TEXT("quadra.Servico usina -120 -74"));
		Console(TEXT("quadra.Servico estacao_agua -120 -86"));
		Console(TEXT("quadra.Zona residencial -170 -170 0 170"));
		Console(TEXT("quadra.Zona comercial 0 -170 170 170"));
		Console(TEXT("quadra.CrescerPredios 400"));
		++Phase;
	}
	if (At(2, 1.6))
	{
		Console(TEXT("quadra.Cidadaos 100000"));
		Console(TEXT("quadra.Veiculos 300"));
		Console(TEXT("quadra.Clima chuva"));
		CitySubsystem->SetSpeedIndex(CitySubsystem->GetSim().GetClock().FindSpeed(TEXT("4x")));
		Pawn->SetView(FVector2D(-40.0, 0.0), 0.0, 40.0);
		Pawn->SetPitch(14.0);
		++Phase;
	}
	if (At(3, 8.0)) { Photo(TEXT("ultra-desligado")); ++Phase; }
	if (At(4, 8.2))
	{
		FQuadraGraphics& Graphics = CitySubsystem->GetGraphics();
		Check(Graphics.GetBlockedReason(EQuadraGraphicsOption::UltraReflections).IsEmpty(), TEXT("a placa faz ray tracing (opção Ultra livre)"));
		if (!Graphics.GetSettings().bUltraReflections)
		{
			Graphics.Step(EQuadraGraphicsOption::UltraReflections, 1);
		}
		++Phase;
	}
	if (At(5, 12.0))
	{
		const IConsoleVariable* RayTracing = IConsoleManager::Get().FindConsoleVariable(TEXT("r.RayTracing.Enable"));
		const IConsoleVariable* Reflections = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ReflectionMethod"));
		Check(RayTracing && RayTracing->GetInt() == 1 && Reflections && Reflections->GetInt() == 1,
			FString::Printf(TEXT("Ultra ligado: r.RayTracing.Enable %d, r.ReflectionMethod %d"), RayTracing ? RayTracing->GetInt() : -1, Reflections ? Reflections->GetInt() : -1));
		Photo(TEXT("ultra-ligado"));
		++Phase;
	}
	if (At(6, 12.2))
	{
		CitySubsystem->GetGraphics().Step(EQuadraGraphicsOption::UltraReflections, 1);
		Check(PhotoMode->Start(), TEXT("a foto em path tracing começou"));
		PhotoStarted = Clock;
		++Phase;
	}
	if (Phase == 7 && PhotoMode->IsBusy() && !bProgressShot && Clock > PhotoStarted + 6.0)
	{
		// No meio da soma, com o contador do path tracer na tela (r.PathTracing.ProgressDisplay).
		Photo(TEXT("ultra-progresso"));
		bProgressShot = true;
	}
	if (Phase == 7 && !PhotoMode->IsBusy() && PhotoMode->GetPhotoCount() > 0)
	{
		Check(IFileManager::Get().FileExists(*PhotoMode->GetLastPhoto()) || FPaths::FileExists(PhotoMode->GetLastPhoto()), FString::Printf(TEXT("foto em path tracing gravada: %s"), *PhotoMode->GetLastPhoto()));
		const IConsoleVariable* RayTracing = IConsoleManager::Get().FindConsoleVariable(TEXT("r.RayTracing.Enable"));
		Check(RayTracing && RayTracing->GetInt() == 0 && !CitySubsystem->GetSim().GetClock().IsPaused(), TEXT("depois da foto o ray tracing desliga e a cidade volta a andar"));
		PhotoDone = Clock;
		++Phase;
	}
	if (Phase == 8 && Clock > PhotoDone + 1.0)
	{
		// A foto é copiada para a pasta do roteiro, para conferir junto com as outras.
		IFileManager::Get().Copy(*FPaths::Combine(OutputDirectory(), TEXT("ultra-path-tracing.png")), *PhotoMode->GetLastPhoto());
		IFileManager::Get().Delete(*PhotoMode->GetLastPhoto());
		++Phase;
	}
	if (Phase == 9) { Quit(); ++Phase; }
	if (Phase == 7 && Clock > 120.0)
	{
		Check(false, TEXT("a foto em path tracing não terminou em dois minutos"));
		Quit();
		Phase = 99;
	}
}

void AQuadraTestRunner::TickWeather()
{
	AQuadraCameraPawn* Pawn = Camera();
	UQuadraCitySubsystem* CitySubsystem = City();
	AQuadraWorldVisuals* World = Visuals();
	AQuadraAudio* Audio = nullptr;
	for (TActorIterator<AQuadraAudio> It(GetWorld()); It; ++It)
	{
		Audio = *It;
	}
	if (!Pawn || !CitySubsystem || !CitySubsystem->IsReady() || !World || !Audio)
	{
		return;
	}
	if (At(0, 1.0))
	{
		Console(TEXT("quadra.Dinheiro 10000000"));
		Console(TEXT("quadra.Populacao 100000"));
		Console(TEXT("quadra.Estrada -160 -80 160 -80"));
		Console(TEXT("quadra.Estrada -160 0 160 0 avenida"));
		Console(TEXT("quadra.Estrada -160 80 160 80"));
		Console(TEXT("quadra.Estrada -80 -160 -80 160"));
		Console(TEXT("quadra.Estrada 80 -160 80 160"));
		World->SetHourOverride(11.0);
		++Phase;
	}
	if (At(1, 1.3))
	{
		Console(TEXT("quadra.Servico usina -120 -74"));
		Console(TEXT("quadra.Servico estacao_agua -120 -86"));
		Console(TEXT("quadra.Zona residencial -170 -170 0 170"));
		Console(TEXT("quadra.Zona comercial 0 -170 170 170"));
		Console(TEXT("quadra.CrescerPredios 400"));
		++Phase;
	}
	if (At(2, 1.6))
	{
		Check(Audio->GetPlaylist() == TEXT("dia"), FString::Printf(TEXT("música de dia com o tempo limpo: %s (%s)"), *Audio->GetPlaylist(), *Audio->GetTrack()));
		Console(TEXT("quadra.Cidadaos 100000"));
		Console(TEXT("quadra.Veiculos 300"));
		Console(TEXT("quadra.Clima chuva"));
		CitySubsystem->SetSpeedIndex(CitySubsystem->GetSim().GetClock().FindSpeed(TEXT("4x")));
		Pawn->SetView(FVector2D(-20.0, 0.0), 30.0, 70.0);
		Pawn->SetPitch(30.0);
		++Phase;
	}
	if (At(3, 9.0))
	{
		Check(World->GetWetness() > 0.4, FString::Printf(TEXT("a chuva molhou o chão: %.2f"), World->GetWetness()));
		Check(Audio->GetPlaylist() == TEXT("chuva") && Audio->GetLayerLevel(EQuadraAmbience::Rain) > 0.4f,
			FString::Printf(TEXT("som de chuva %.2f e música de chuva: %s (%s); cidade %.2f"), Audio->GetLayerLevel(EQuadraAmbience::Rain), *Audio->GetPlaylist(), *Audio->GetTrack(),
				Audio->GetLayerLevel(EQuadraAmbience::City)));
		Photo(TEXT("clima-chuva"));
		++Phase;
	}
	if (At(4, 9.2))
	{
		Console(TEXT("quadra.Clima tempestade"));
		World->SetHourOverride(21.0);
		LightningBefore = World->GetLightningCount();
		++Phase;
	}
	// O raio é sorteado (uns 6 por minuto com a tempestade inteira): espera o primeiro, com prazo, e confere o trovão
	// 3,5 s depois (o atraso dele é de até 3 s). As fases seguintes andam junto com essa espera.
	if (Phase == 5 && LightningAt == 0.0 && (World->GetLightningCount() > LightningBefore || Clock > 40.0))
	{
		LightningAt = Clock;
	}
	if (Phase == 5 && LightningAt > 0.0 && Clock > LightningAt + 3.5)
	{
		StormShift = Clock - 16.0;
		Check(World->GetLightningCount() > LightningBefore, FString::Printf(TEXT("a tempestade deu raio: %d"), World->GetLightningCount() - LightningBefore));
		// O trovão vem até uns segundos depois do clarão: conta o que já tocou e o que está marcado.
		Check(Audio->GetThunderCount() + Audio->GetPendingThunders() > 0 && Audio->GetPlaylist() == TEXT("tempestade"), FString::Printf(TEXT("trovão depois do raio: %d tocados, %d a caminho; música %s; noite %.2f"),
			Audio->GetThunderCount(), Audio->GetPendingThunders(), *Audio->GetPlaylist(), Audio->GetLayerLevel(EQuadraAmbience::Night)));
		Photo(TEXT("clima-tempestade"));
		++Phase;
	}
	if (At(6, 16.2 + StormShift)) { Console(TEXT("quadra.Clima neblina")); World->SetHourOverride(8.0); Pawn->SetView(FVector2D(0.0, 0.0), 30.0, 260.0); Pawn->SetPitch(35.0); ++Phase; }
	if (At(7, 22.0 + StormShift)) { Photo(TEXT("clima-neblina")); ++Phase; }
	if (At(8, 22.2 + StormShift)) { Console(TEXT("quadra.Clima neve")); World->SetHourOverride(13.0); Pawn->SetView(FVector2D(-20.0, 0.0), 30.0, 90.0); Pawn->SetPitch(32.0); ++Phase; }
	if (At(9, 40.0 + StormShift))
	{
		Check(World->GetSnowCover() > 0.6, FString::Printf(TEXT("a neve cobriu: %.2f"), World->GetSnowCover()));
		Check(Audio->GetPlaylist() == TEXT("neve") && Audio->GetLayerLevel(EQuadraAmbience::Wind) > 0.4f,
			FString::Printf(TEXT("vento %.2f e música de neve: %s"), Audio->GetLayerLevel(EQuadraAmbience::Wind), *Audio->GetPlaylist()));
		Check(CitySubsystem->GetSim().GetWeatherMix().TrafficSpeed < 0.8, FString::Printf(TEXT("o trânsito anda mais devagar na neve: x%.2f"), CitySubsystem->GetSim().GetWeatherMix().TrafficSpeed));
		Photo(TEXT("clima-neve"));
		++Phase;
	}
	if (At(10, 40.3 + StormShift)) { Quit(); ++Phase; }
}

void AQuadraTestRunner::TickPeople()
{
	AQuadraCameraPawn* Pawn = Camera();
	UQuadraCitySubsystem* CitySubsystem = City();
	AQuadraWorldVisuals* World = Visuals();
	AQuadraTrafficRenderer* Cars = nullptr;
	for (TActorIterator<AQuadraTrafficRenderer> It(GetWorld()); It; ++It)
	{
		Cars = *It;
	}
	AQuadraPedestrianRenderer* People = nullptr;
	for (TActorIterator<AQuadraPedestrianRenderer> It(GetWorld()); It; ++It)
	{
		People = *It;
	}
	if (!Pawn || !CitySubsystem || !CitySubsystem->IsReady() || !World || !Cars || !People)
	{
		return;
	}
	if (At(0, 1.0))
	{
		Console(TEXT("quadra.Dinheiro 10000000"));
		Console(TEXT("quadra.Populacao 100000"));
		Console(TEXT("quadra.Estrada -160 -80 160 -80"));
		Console(TEXT("quadra.Estrada -160 0 160 0 avenida"));
		Console(TEXT("quadra.Estrada -160 80 160 80"));
		Console(TEXT("quadra.Estrada -80 -160 -80 160"));
		Console(TEXT("quadra.Estrada 80 -160 80 160"));
		World->SetHourOverride(11.0);
		++Phase;
	}
	if (At(1, 1.3))
	{
		Console(TEXT("quadra.Servico usina -120 -74"));
		Console(TEXT("quadra.Servico estacao_agua -120 -86"));
		Console(TEXT("quadra.Zona residencial -170 -170 0 170"));
		Console(TEXT("quadra.Zona comercial 0 -170 170 170"));
		Console(TEXT("quadra.CrescerPredios 400"));
		++Phase;
	}
	if (At(2, 1.6))
	{
		Console(TEXT("quadra.Cidadaos 100000"));
		Console(TEXT("quadra.Veiculos 400"));
		// Desde o M13 quem anda na calçada é o pedestre da simulação: as viagens a pé demoram a juntar, então solta um lote.
		Console(TEXT("quadra.Pedestres 400"));
		Pawn->SetView(FVector2D(-20.0, 0.0), 35.0, 38.0);
		Pawn->SetPitch(28.0);
		++Phase;
	}
	if (At(3, 6.0))
	{
		Photo(TEXT("gente-dia"));
		const TArray<int32> Kinds = Cars->CountByKind();
		FString Mix;
		for (int32 i = 0; i < Kinds.Num(); ++i)
		{
			Mix += FString::Printf(TEXT("%s%d"), i ? TEXT("/") : TEXT(""), Kinds[i]);
		}
		// Desde o M16 o carro comum não sorteia a forma de ônibus: ônibus na rua é só o de linha.
		Check(Kinds.Num() >= 3 && Kinds[0] > 0 && Kinds[1] > 0 && Kinds[2] > 0, FString::Printf(TEXT("veículos de todos os tipos (carro/moto/caminhão): %s, %d malhas"), *Mix, Cars->GetMeshCount()));
		Check(People->GetActiveCount() > 50, FString::Printf(TEXT("pedestres andando: %d em %d aparências, %.2f ms"), People->GetActiveCount(), People->GetMeshCount(), People->GetLastUpdateMs()));
		int32 Skeletal = 0;
		for (TObjectIterator<USkeletalMeshComponent> It; It; ++It)
		{
			Skeletal += It->GetWorld() == GetWorld() ? 1 : 0;
		}
		Check(Skeletal == 0, FString::Printf(TEXT("nenhum agente com esqueleto: %d componentes de skeletal mesh no mundo"), Skeletal));
		++Phase;
	}
	if (At(4, 6.2)) { Pawn->SetView(FVector2D(-40.0, 0.0), 0.0, 16.0); Pawn->SetPitch(10.0); ++Phase; }
	if (At(5, 8.0)) { Photo(TEXT("gente-perto")); ++Phase; }
	if (At(6, 8.2)) { World->SetHourOverride(21.5); Pawn->SetView(FVector2D(-20.0, 0.0), 35.0, 45.0); Pawn->SetPitch(25.0); ++Phase; }
	if (At(7, 11.5)) { Photo(TEXT("gente-noite")); ++Phase; }
	if (At(8, 11.8)) { Quit(); ++Phase; }
}

void AQuadraTestRunner::TickTrees()
{
	AQuadraCameraPawn* Pawn = Camera();
	UQuadraCitySubsystem* CitySubsystem = City();
	AQuadraTreeRenderer* Trees = nullptr;
	for (TActorIterator<AQuadraTreeRenderer> It(GetWorld()); It; ++It)
	{
		Trees = *It;
	}
	if (!Pawn || !CitySubsystem || !CitySubsystem->IsReady() || !Trees)
	{
		return;
	}
	if (At(0, 1.0))
	{
		Console(TEXT("quadra.Dinheiro 10000000"));
		Console(TEXT("quadra.Terreno todos"));
		Pawn->SetView(FVector2D(0.0, 0.0), 30.0, 1800.0);
		++Phase;
	}
	if (At(1, 8.0))
	{
		Check(Trees->GetPendingChunks() == 0 && Trees->GetTreeCount() > 2000, FString::Printf(TEXT("árvores plantadas: %d em %d malhas, %d pedaços faltando"),
			Trees->GetTreeCount(), Trees->GetMeshCount(), Trees->GetPendingChunks()));
		Photo(TEXT("arvores-longe"));
		// O ponto de mais madeira perto do centro, em terra seca: lá tem floresta.
		const FTerrain& Terrain = CitySubsystem->GetSim().GetTerrain();
		double Best = -1.0;
		for (double X = -1600.0; X <= 1600.0; X += 32.0)
		{
			for (double Y = -1600.0; Y <= 1600.0; Y += 32.0)
			{
				const FVector2D P(X, Y);
				const double Wood = Terrain.ResourceAt(EResource::Wood, P) - P.Size() / 20000.0;
				if (Wood > Best && !Terrain.IsWaterAt(P) && Terrain.SlopeDegAt(P) < 20.0)
				{
					Best = Wood;
					TreeSpot = P;
				}
			}
		}
		++Phase;
	}
	if (At(2, 8.2)) { Pawn->SetView(TreeSpot, 30.0, 140.0); Pawn->SetPitch(35.0); ++Phase; }
	if (At(3, 11.0)) { Photo(TEXT("arvores-perto")); ++Phase; }
	if (At(4, 11.2)) { Pawn->SetView(TreeSpot, 75.0, 45.0); Pawn->SetPitch(12.0); ++Phase; }
	if (At(5, 14.0))
	{
		Photo(TEXT("arvores-chao"));
		TreesBeforeRoad = Trees->GetTreeCount();
		const FVector2D A = TreeSpot - FVector2D(160.0, 0.0), B = TreeSpot + FVector2D(160.0, 0.0);
		Console(*FString::Printf(TEXT("quadra.Estrada %.0f %.0f %.0f %.0f"), FMath::GridSnap(A.X, 8.0), FMath::GridSnap(A.Y, 8.0), FMath::GridSnap(B.X, 8.0), FMath::GridSnap(B.Y, 8.0)));
		Pawn->SetView(TreeSpot, 30.0, 140.0);
		Pawn->SetPitch(35.0);
		++Phase;
	}
	if (At(6, 17.0))
	{
		Check(Trees->GetTreeCount() < TreesBeforeRoad, FString::Printf(TEXT("a estrada derrubou árvores: %d antes, %d depois"), TreesBeforeRoad, Trees->GetTreeCount()));
		Photo(TEXT("arvores-estrada"));
		++Phase;
	}
	if (At(7, 17.3)) { Quit(); ++Phase; }
}

void AQuadraTestRunner::TickPolitics()
{
	AQuadraCameraPawn* Pawn = Camera();
	UQuadraCitySubsystem* CitySubsystem = City();
	AQuadraHUD* Hud = GetWorld()->GetFirstPlayerController() ? Cast<AQuadraHUD>(GetWorld()->GetFirstPlayerController()->GetHUD()) : nullptr;
	if (!Pawn || !CitySubsystem || !CitySubsystem->IsReady() || !Hud || !Hud->GetHudWidget().IsValid())
	{
		return;
	}
	const FCitySimulation& Sim = CitySubsystem->GetSim();
	if (At(0, 1.0))
	{
		Console(TEXT("quadra.Dinheiro 1000000"));
		// Três ruas de casas: a agitação só anda a partir de mil moradores (politica.json).
		Console(TEXT("quadra.Estrada -240 0 240 0"));
		Console(TEXT("quadra.Estrada -240 96 240 96"));
		Console(TEXT("quadra.Estrada -240 -96 240 -96"));
		Console(TEXT("quadra.Estrada -240 -96 -240 96"));
		Pawn->SetView(FVector2D(0.0, 0.0), 35.0, 400.0);
		++Phase;
	}
	if (At(1, 1.4))
	{
		// Usina e água no quadro seguinte ao das ruas: o comando confere contra a cidade de agora.
		Console(TEXT("quadra.Servico usina -200 6"));
		Console(TEXT("quadra.Servico estacao_agua -200 -6"));
		// A zona no lote seguinte ao da rua: as faixas de célula só existem depois que a rua entrou.
		Console(TEXT("quadra.Zona residencial -250 -140 250 140"));
		Console(TEXT("quadra.CrescerPredios 600"));
		CitySubsystem->SetBudgetVisible(true);
		Hud->GetHudWidget()->SetBudgetTab(EQuadraBudgetTab::Taxes);
		++Phase;
	}
	if (At(2, 2.2)) { Photo(TEXT("orcamento-impostos")); ++Phase; }
	if (At(3, 2.3))
	{
		Console(TEXT("quadra.Cidadaos 100000"));
		Hud->GetHudWidget()->SetBudgetTab(EQuadraBudgetTab::Policies);
		++Phase;
	}
	if (At(4, 3.1)) { Photo(TEXT("orcamento-politicas")); ++Phase; }
	if (At(5, 3.15))
	{
		// Ciclo 5: a aba das verbas, com a da polícia fora do normal.
		Console(TEXT("quadra.Verba policia 70"));
		Hud->GetHudWidget()->SetBudgetTab(EQuadraBudgetTab::Funding);
		++Phase;
	}
	if (At(6, 3.3))
	{
		Photo(TEXT("orcamento-verbas"));
		Check(Sim.GetEconomy().GetExtras().Funding[static_cast<int32>(EServiceKind::Police)] == 70, TEXT("verba da polícia em 70%"));
		++Phase;
	}
	if (At(7, 3.4))
	{
		// Agitação perto do protesto e aprovação no chão: o aviso aparece no HUD.
		CitySubsystem->SetBudgetVisible(false);
		Console(TEXT("quadra.Politica aprovacao 0.02"));
		Console(TEXT("quadra.Politica agitacao 0.5"));
		Console(TEXT("quadra.AvancarDias 1"));
		++Phase;
	}
	if (At(8, 4.1))
	{
		Photo(TEXT("aviso-protesto"));
		Check(Sim.GetPolitics().GetStage() >= 1, FString::Printf(TEXT("protesto com a agitação em %.0f%%"), Sim.GetPolitics().GetUnrest() * 100.0));
		++Phase;
	}
	if (At(9, 4.2))
	{
		Console(TEXT("quadra.Politica agitacao 0.999"));
		Console(TEXT("quadra.AvancarDias 2"));
		++Phase;
	}
	if (At(10, 4.7))
	{
		Check(Sim.IsGameOver(), TEXT("a revolta acabou o jogo"));
		Check(CitySubsystem->GetMenu() == EQuadraMenu::GameOver, TEXT("a tela de fim de jogo abriu"));
		++Phase;
	}
	if (At(11, 5.5)) { Photo(TEXT("fim-de-jogo")); ++Phase; }
	if (At(12, 5.9)) { Quit(); ++Phase; }
}

bool AQuadraTestRunner::FindBridgeSite(FVector2D& OutFrom, FVector2D& OutTo) const
{
	const UQuadraCitySubsystem* CitySubsystem = City();
	const FCitySimulation& Sim = CitySubsystem->GetSim();
	const FTerrain& Terrain = Sim.GetTerrain();
	const int32 Cells = Terrain.GetCellsPerSide();
	// Células de rio da mais perto do centro para a mais longe; em cada uma, oito direções e três comprimentos.
	TArray<FIntPoint> Rivers;
	for (int32 Y = 0; Y < Cells; ++Y)
	{
		for (int32 X = 0; X < Cells; ++X)
		{
			if (Terrain.GetWaterKinds()[Y * Cells + X] == static_cast<uint8>(EWaterKind::River))
			{
				Rivers.Add(FIntPoint(X, Y));
			}
		}
	}
	Rivers.Sort([&Terrain](const FIntPoint& L, const FIntPoint& R) { return Terrain.CellCenter(L.X, L.Y).SizeSquared() < Terrain.CellCenter(R.X, R.Y).SizeSquared(); });
	for (int32 i = 0; i < Rivers.Num() && i < 4000; i += 40)
	{
		const FVector2D Center = Terrain.CellCenter(Rivers[i].X, Rivers[i].Y);
		for (const double Reach : { 64.0, 96.0, 128.0 })
		{
			for (int32 Angle = 0; Angle < 180; Angle += 22)
			{
				const FVector2D Dir(FMath::Cos(FMath::DegreesToRadians(Angle)), FMath::Sin(FMath::DegreesToRadians(Angle)));
				FRoadRequest Request;
				Request.From = Center - Dir * Reach;
				Request.To = Center + Dir * Reach;
				const FRoadPlan Plan = FRoadPlanner::Plan(Sim.GetRoads(), Sim.GetData(), Request, &Terrain);
				if (Plan.bOk && Plan.BridgeLengthM > 0.0)
				{
					OutFrom = Request.From;
					OutTo = Request.To;
					return true;
				}
			}
		}
	}
	return false;
}

void AQuadraTestRunner::TickTerrain()
{
	AQuadraCameraPawn* Pawn = Camera();
	AQuadraPlayerController* PC = Controller();
	UQuadraCitySubsystem* CitySubsystem = City();
	if (!Pawn || !PC || !CitySubsystem || !CitySubsystem->IsReady())
	{
		return;
	}
	const FCitySimulation& Sim = CitySubsystem->GetSim();
	const FTerrain& Terrain = Sim.GetTerrain();
	const FVector2D BridgeMid = (BridgeFrom + BridgeTo) * 0.5;

	if (At(0, 1.0))
	{
		Check(!Terrain.IsFlat(), TEXT("o mapa do jogo tem relevo"));
		// Bairro no planalto do meio, como o primeiro de quem joga.
		Console(TEXT("quadra.Dinheiro 10000000"));
		Console(TEXT("quadra.Estrada -240 -160 240 -160"));
		Console(TEXT("quadra.Estrada -240 0 240 0"));
		Console(TEXT("quadra.Estrada -240 160 240 160"));
		Console(TEXT("quadra.Estrada -160 -240 -160 240"));
		Console(TEXT("quadra.Estrada 0 -240 0 240"));
		Console(TEXT("quadra.Estrada 160 -240 160 240"));
		// O rio fica fora do terreno do meio (M8): todos os terrenos antes da ponte.
		CitySubsystem->Enqueue(MakeUnique<FCmdGrantPlots>(INDEX_NONE));
		bBridgeFound = FindBridgeSite(BridgeFrom, BridgeTo);
		Check(bBridgeFound, TEXT("achou um rio para atravessar com ponte"));
		if (bBridgeFound)
		{
			FRoadRequest Request;
			Request.From = BridgeFrom;
			Request.To = BridgeTo;
			CitySubsystem->Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		}
		// O ponto mais alto até 2 km do centro: a câmera rasante tem de parar acima dele.
		double Best = TNumericLimits<double>::Lowest();
		for (double Y = -2000.0; Y <= 2000.0; Y += 32.0)
		{
			for (double X = -2000.0; X <= 2000.0; X += 32.0)
			{
				const double H = Terrain.HeightAt(FVector2D(X, Y));
				if (H > Best)
				{
					Best = H;
					HillM = FVector2D(X, Y);
				}
			}
		}
		Pawn->SetView(FVector2D(0.0, 0.0), 35.0, 520.0);
		++Phase;
	}
	if (At(1, 1.3))
	{
		Console(TEXT("quadra.Zona residencial -250 -250 0 250"));
		Console(TEXT("quadra.Zona comercial 0 -250 250 0"));
		Console(TEXT("quadra.Zona industrial 0 0 250 250"));
		Console(TEXT("quadra.CrescerPredios 400"));
		++Phase;
	}
	if (At(2, 2.4))
	{
		CheckGraph(TEXT("bairro no planalto e ponte"));
		Check(Sim.GetBuildings().Num() > 20, FString::Printf(TEXT("prédios no planalto (%d)"), Sim.GetBuildings().Num()));
		const FRoadGraph& Roads = Sim.GetRoads();
		double Along = 0.0;
		const FRoadEdgeId Edge = bBridgeFound ? Roads.FindNearestEdge(BridgeMid, 20.0, &Along) : FRoadEdgeId();
		const FRoadProfile* Profile = Edge.IsSet() ? CitySubsystem->GetRoadProfile(Edge) : nullptr;
		Check(Profile && Profile->BridgeLengthM > 0.0, FString::Printf(TEXT("a estrada sobre o rio é ponte (%.0f m)"), Profile ? Profile->BridgeLengthM : 0.0));
		int32 Chunks = 0, Triangles = 0;
		for (TActorIterator<AQuadraTerrainRenderer> It(GetWorld()); It; ++It)
		{
			Chunks = It->GetChunkCount();
			Triangles = It->GetTriangleCount();
		}
		Check(Chunks > 0 && Triangles > 0, FString::Printf(TEXT("relevo desenhado (%d pedaços, %d triângulos)"), Chunks, Triangles));
		++Phase;
	}
	if (At(3, 2.6)) { Photo(TEXT("planalto")); ++Phase; }
	if (At(4, 2.8))
	{
		const FVector2D Along = (BridgeTo - BridgeFrom).GetSafeNormal();
		Pawn->SetView(BridgeMid, FMath::RadiansToDegrees(FMath::Atan2(Along.Y, Along.X)) + 70.0, 220.0);
		Pawn->SetPitch(28.0);
		++Phase;
	}
	if (At(5, 3.8)) { Photo(TEXT("ponte")); ++Phase; }
	if (At(6, 4.0)) { Pawn->SetView(FVector2D(0.0, 0.0), 30.0, 6000.0); Pawn->SetPitch(50.0); ++Phase; }
	if (At(7, 5.0)) { Photo(TEXT("relevo-longe")); ++Phase; }
	// Foto numa fase, troca de tela na seguinte: a foto pega o quadro de depois.
	if (At(8, 5.2)) { CitySubsystem->SetMapMode(EQuadraMap::Fertility); ++Phase; }
	if (At(9, 6.0)) { Photo(TEXT("aptidao-fertilidade")); ++Phase; }
	if (At(10, 6.2)) { CitySubsystem->SetMapMode(EQuadraMap::Plots); ++Phase; }
	if (At(11, 7.0)) { Photo(TEXT("mapa-terrenos")); ++Phase; }
	if (At(12, 7.2))
	{
		CitySubsystem->SetMapMode(EQuadraMap::None);
		Pawn->SetView(HillM, 45.0, 60.0);
		Pawn->SetPitch(0.0);
		++Phase;
	}
	if (At(13, 8.2))
	{
		Photo(TEXT("morro"));
		const FQuadraCameraConfig& Config = CitySubsystem->GetPresentation().Camera;
		Check(Pawn->GetClearanceM() >= Config.GroundClearanceM - 0.01, FString::Printf(TEXT("câmera rasante acima do morro (%.2f m, folga %.1f)"), Pawn->GetClearanceM(), Config.GroundClearanceM));
		++Phase;
	}
	if (At(14, 8.4))
	{
		Pawn->SetView(BridgeMid + (BridgeTo - BridgeFrom).GetSafeNormal() * 30.0, 10.0, 90.0);
		Pawn->SetPitch(35.0);
		++Phase;
	}
	if (At(15, 9.4)) { Photo(TEXT("margem")); ++Phase; }
	if (At(16, 9.8)) { Quit(); ++Phase; }
}

void AQuadraTestRunner::ConnectToHighway(double GridHalfM) const
{
	UQuadraCitySubsystem* CitySubsystem = City();
	if (!CitySubsystem || !CitySubsystem->IsReady() || !CitySubsystem->GetSim().GetTrade().HasConnection())
	{
		return;
	}
	const FVector2D Inner = CitySubsystem->GetSim().GetTrade().GetConnectionInner();
	FRoadRequest Request;
	Request.From = FVector2D(FMath::Clamp(Inner.X, -GridHalfM, GridHalfM), FMath::Clamp(Inner.Y, -GridHalfM, GridHalfM));
	Request.To = Inner;
	CitySubsystem->Enqueue(MakeUnique<FCmdBuildRoad>(Request));
}

void AQuadraTestRunner::Console(const TCHAR* Command) const
{
	IConsoleManager::Get().ProcessUserConsoleInput(Command, *GLog, GetWorld());
}

void AQuadraTestRunner::CheckGraph(const TCHAR* When) const
{
	const UQuadraCitySubsystem* CitySubsystem = City();
	if (!CitySubsystem || !CitySubsystem->IsReady())
	{
		return;
	}
	const FCitySimulation& Sim = CitySubsystem->GetSim();
	const FRoadGraph& Roads = Sim.GetRoads();
	TArray<FString> Problems = Roads.Validate(Sim.GetData().Roads.Rules.MinLengthM);
	Problems.Append(Sim.GetZones().Validate(Roads, Sim.GetData()));
	Problems.Append(Sim.GetBuildings().Validate(Sim.GetZones()));
	Check(Problems.Num() == 0, FString::Printf(TEXT("grafo, zonas e prédios sãos %s: %d nós, %d trechos, %.2f km, %d células, %d prédios, caixa %lld%s%s"), When,
		Roads.NumNodes(), Roads.NumEdges(), Roads.TotalLength() / 1000.0, Sim.GetZones().NumCells(), Sim.GetBuildings().Num(), Sim.GetMoney(),
		Problems.Num() ? TEXT(" | ") : TEXT(""), *FString::Join(Problems, TEXT(" | "))));
}

void AQuadraTestRunner::TickRoads()
{
	AQuadraCameraPawn* Pawn = Camera();
	AQuadraPlayerController* PC = Controller();
	UQuadraCitySubsystem* CitySubsystem = City();
	if (!Pawn || !PC || !CitySubsystem || !CitySubsystem->IsReady())
	{
		return;
	}
	const FVector2D NetworkView(40.0, 20.0);

	if (At(0, 1.0))
	{
		Console(TEXT("quadra.Dinheiro 10000000"));
		// A avenida é do marco Cidade (M6): libera os marcos antes.
		Console(TEXT("quadra.Populacao 100000"));
		Console(TEXT("quadra.Estrada -240 0 240 0 avenida"));
		Console(TEXT("quadra.Estrada 0 -240 0 240"));
		Console(TEXT("quadra.Estrada -240 -120 240 -120"));
		Console(TEXT("quadra.Estrada 120 -240 120 240"));
		Console(TEXT("quadra.Estrada -120 0 -120 160"));
		Console(TEXT("quadra.Estrada -240 160 240 160 rua 0 280"));
		Pawn->SetView(NetworkView, 35.0, 520.0);
		++Phase;
	}
	if (At(1, 1.6))
	{
		CheckGraph(TEXT("depois de montar a rede"));
		const UQuadraCitySubsystem& C = *CitySubsystem;
		// Contado à mão: avenida em 4, verticais em 4 cada, horizontal de baixo em 3, T em 1, curva em 3.
		// Só os trechos do jogador: a rodovia de fora (M8) também está no grafo.
		int32 PlayerEdges = 0;
		C.GetSim().GetRoads().ForEachEdge([&](FRoadEdgeId, const FRoadEdge& Edge)
		{
			PlayerEdges += C.GetSim().GetData().Roads.Types[Edge.Type].bPlayerBuildable ? 1 : 0;
		});
		Check(PlayerEdges == 19, FString::Printf(TEXT("a rede tem os cruzamentos esperados (%d trechos, esperado 19)"), PlayerEdges));
		if (const AQuadraRoadRenderer* Renderer = RoadRenderer())
		{
			Check(Renderer->GetChunkCount() > 0, FString::Printf(TEXT("malha em %d pedaço(s), pior pedaço %.2f ms"), Renderer->GetChunkCount(), Renderer->GetWorstChunkMs()));
		}
		++Phase;
	}
	if (At(2, 2.5)) { Photo(TEXT("estradas")); ++Phase; }
	if (At(3, 2.6)) { Pawn->SetView(NetworkView, 35.0, 1400.0); ++Phase; }
	if (At(4, 3.5)) { Photo(TEXT("estradas-longe")); ++Phase; }
	if (At(5, 3.6)) { Pawn->SetView(FVector2D(0.0, 0.0), 20.0, 70.0); ++Phase; }
	if (At(6, 4.5)) { Photo(TEXT("cruzamento")); ++Phase; }
	if (At(7, 4.6))
	{
		Console(TEXT("quadra.Demolir 0 -60"));
		Pawn->SetView(NetworkView, 35.0, 520.0);
		++Phase;
	}
	if (At(8, 5.0)) { CheckGraph(TEXT("depois de demolir")); ++Phase; }
	if (At(9, 5.6)) { Photo(TEXT("demolido")); ++Phase; }
	if (At(10, 5.7))
	{
		// Prévia da ferramenta de verdade: aperta, arrasta e fotografa antes de soltar.
		PC->SetActiveTool(EQuadraTool::Road);
		PC->SetTestCursor(FVector2D(-200.0, -200.0));
		++Phase;
	}
	if (At(11, 5.8))
	{
		PC->SimulateConfirm(true);
		PC->SetTestCursor(FVector2D(-200.0, 120.0));
		++Phase;
	}
	if (At(12, 6.4))
	{
		Photo(TEXT("previa-ok"));
		Check(PC->GetToolStatus().ToString().Contains(TEXT(" m, ")), FString::Printf(TEXT("status com comprimento e custo: %s"), *PC->GetToolStatus().ToString()));
		++Phase;
	}
	if (At(13, 6.5)) { PC->SetTestCursor(FVector2D(-196.0, -192.0)); ++Phase; }
	if (At(14, 7.1))
	{
		Photo(TEXT("previa-recusada"));
		Check(PC->GetToolStatus().ToString().Contains(TEXT("não dá")), FString::Printf(TEXT("status recusado: %s"), *PC->GetToolStatus().ToString()));
		++Phase;
	}
	if (At(15, 7.2))
	{
		PC->SetTestCursor(FVector2D(-200.0, 120.0));
		++Phase;
	}
	if (At(16, 7.4))
	{
		const int32 Before = CitySubsystem->GetSim().GetRoads().NumEdges();
		PC->SimulateConfirm(false);
		BuiltEdgesBefore = Before;
		++Phase;
	}
	if (At(17, 7.8))
	{
		Check(CitySubsystem->GetSim().GetRoads().NumEdges() > BuiltEdgesBefore,
			FString::Printf(TEXT("soltar o botão construiu a estrada da ferramenta (%d -> %d trechos)"), BuiltEdgesBefore, CitySubsystem->GetSim().GetRoads().NumEdges()));
		CheckGraph(TEXT("depois da ferramenta"));
		PC->SetActiveTool(EQuadraTool::Demolish);
		PC->SetTestCursor(FVector2D(60.0, 2.0));
		++Phase;
	}
	if (At(18, 8.4))
	{
		Photo(TEXT("demolir-destaque"));
		Check(PC->GetToolStatus().ToString().Contains(TEXT("volta")), FString::Printf(TEXT("status de demolir: %s"), *PC->GetToolStatus().ToString()));
		++Phase;
	}
	if (At(19, 9.0)) { Quit(); ++Phase; }
}

void AQuadraTestRunner::TickZones()
{
	AQuadraCameraPawn* Pawn = Camera();
	AQuadraPlayerController* PC = Controller();
	UQuadraCitySubsystem* CitySubsystem = City();
	if (!Pawn || !PC || !CitySubsystem || !CitySubsystem->IsReady())
	{
		return;
	}
	const FCitySimulation& Sim = CitySubsystem->GetSim();

	if (At(0, 1.0))
	{
		Console(TEXT("quadra.Dinheiro 10000000"));
		// A avenida do meio só libera no marco Cidade.
		Console(TEXT("quadra.Populacao 100000"));
		Console(TEXT("quadra.Estrada -240 -160 240 -160"));
		Console(TEXT("quadra.Estrada -240 0 240 0"));
		Console(TEXT("quadra.Estrada -240 160 240 160"));
		Console(TEXT("quadra.Estrada -160 -240 -160 240"));
		Console(TEXT("quadra.Estrada 0 -240 0 240 avenida"));
		Console(TEXT("quadra.Estrada 160 -240 160 240"));
		Pawn->SetView(FVector2D(0.0, 0.0), 35.0, 520.0);
		++Phase;
	}
	if (At(1, 1.3))
	{
		Console(TEXT("quadra.Zona residencial -250 -250 0 250"));
		Console(TEXT("quadra.Zona comercial 0 -250 250 0"));
		Console(TEXT("quadra.Zona industrial 0 0 250 250"));
		Console(TEXT("quadra.CrescerPredios 400"));
		++Phase;
	}
	if (At(2, 1.8))
	{
		CheckGraph(TEXT("depois de zonear e crescer"));
		Check(Sim.GetBuildings().CountInZone(0) > 0 && Sim.GetBuildings().CountInZone(1) > 0 && Sim.GetBuildings().CountInZone(2) > 0,
			FString::Printf(TEXT("prédios nas três zonas (%d, %d, %d)"), Sim.GetBuildings().CountInZone(0), Sim.GetBuildings().CountInZone(1), Sim.GetBuildings().CountInZone(2)));
		BuildingsBefore = Sim.GetBuildings().Num();
		++Phase;
	}
	if (At(3, 2.6)) { Photo(TEXT("zonas")); ++Phase; }
	if (At(4, 2.7)) { Pawn->SetView(FVector2D(-80.0, -80.0), 30.0, 110.0); ++Phase; }
	if (At(5, 3.6)) { Photo(TEXT("zonas-perto")); ++Phase; }
	if (At(6, 3.7)) { Pawn->SetView(FVector2D(0.0, 0.0), 35.0, 1300.0); ++Phase; }
	if (At(7, 4.6)) { Photo(TEXT("zonas-longe")); ++Phase; }
	if (At(8, 4.7))
	{
		Console(TEXT("quadra.Demolir -80 0"));
		Pawn->SetView(FVector2D(0.0, 0.0), 35.0, 520.0);
		++Phase;
	}
	if (At(9, 5.2))
	{
		CheckGraph(TEXT("depois de demolir"));
		Check(Sim.GetBuildings().Num() < BuildingsBefore, FString::Printf(TEXT("demolir levou os prédios da rua (%d -> %d)"), BuildingsBefore, Sim.GetBuildings().Num()));
		++Phase;
	}
	if (At(10, 5.8)) { Photo(TEXT("zonas-demolido")); ++Phase; }
	if (At(11, 5.9))
	{
		PC->SetActiveTool(EQuadraTool::Zone);
		PC->SetTestCursor(FVector2D(60.0, -220.0));
		++Phase;
	}
	if (At(12, 6.0))
	{
		PC->SimulateConfirm(true);
		PC->SetTestCursor(FVector2D(150.0, -30.0));
		++Phase;
	}
	if (At(13, 6.7))
	{
		Photo(TEXT("zona-previa"));
		Check(PC->GetToolStatus().ToString().Contains(TEXT("célula(s)")), FString::Printf(TEXT("status da pintura: %s"), *PC->GetToolStatus().ToString()));
		ZonedBefore = Sim.GetZones().CountZoned(0);
		++Phase;
	}
	if (At(14, 6.8)) { PC->SimulateConfirm(false); ++Phase; }
	if (At(15, 7.2))
	{
		Check(Sim.GetZones().CountZoned(0) > ZonedBefore, FString::Printf(TEXT("soltar pintou residencial (%d -> %d células)"), ZonedBefore, Sim.GetZones().CountZoned(0)));
		CheckGraph(TEXT("depois da ferramenta de zona"));
		++Phase;
	}
	// Ciclo 12: a rua de y = 0 entre x = 0 e 160 vira avenida no lugar; os prédios dos lados recuam junto.
	if (At(16, 7.5))
	{
		PC->SetActiveTool(EQuadraTool::Select);
		Pawn->SetView(FVector2D(80.0, 0.0), 30.0, 220.0);
		// Parada: com o tempo andando, a subida de nível reconstrói prédio e a contagem não diz nada da conversão.
		City()->SetSpeedIndex(Sim.GetClock().FindSpeed(TEXT("pausa")));
		++Phase;
	}
	if (At(17, 8.3))
	{
		Photo(TEXT("via-antes"));
		ConvertBuildings = Sim.GetBuildings().Num();
		++Phase;
	}
	if (At(18, 8.5))
	{
		Console(TEXT("quadra.ConverterVia 80 0 avenida"));
		++Phase;
	}
	if (At(19, 9.3))
	{
		Photo(TEXT("via-convertida"));
		const FRoadEdgeId Edge = Sim.GetRoads().FindNearestEdge(FVector2D(80.0, 0.0), 5.0);
		Check(Edge.IsSet() && Sim.GetRoads().GetEdge(Edge).Type == Sim.GetData().Roads.FindType(TEXT("avenida")), TEXT("a rua virou avenida no lugar"));
		// Só a esquina perde: a faixa da avenida, mais larga, passa a disputar as células do cruzamento com a transversal.
		Check(ConvertBuildings - Sim.GetBuildings().Num() <= 4, FString::Printf(TEXT("a conversão tirou só prédios de esquina (%d -> %d)"), ConvertBuildings, Sim.GetBuildings().Num()));
		CheckGraph(TEXT("depois de converter a via"));
		++Phase;
	}
	// Ciclo 14: clicar num prédio com Selecionar abre o painel dele.
	if (At(20, 9.5))
	{
		PC->SetActiveTool(EQuadraTool::Select);
		int32 House = INDEX_NONE;
		Sim.GetBuildings().ForEach([&House](int32 Index, const FBuilding& B) { House = House == INDEX_NONE && !B.IsPublic() && FVector2D::Distance(B.Center, FVector2D(80.0, 20.0)) < 40.0 ? Index : House; });
		if (House != INDEX_NONE)
		{
			PC->SetTestCursor(Sim.GetBuildings().Get(House).Center);
		}
		++Phase;
	}
	if (At(21, 9.7)) { PC->SimulateConfirm(true); ++Phase; }
	if (At(22, 9.8))
	{
		PC->SimulateConfirm(false);
		Check(PC->GetSelectedBuilding() != INDEX_NONE, TEXT("clicar no prédio abre o painel dele"));
		++Phase;
	}
	if (At(23, 10.3)) { Photo(TEXT("predio-painel")); ++Phase; }
	// Ciclo 17: clicar no trecho (a avenida convertida) abre o painel dele.
	if (At(24, 10.5)) { PC->SetTestCursor(FVector2D(80.0, 0.0)); ++Phase; }
	if (At(25, 10.7)) { PC->SimulateConfirm(true); ++Phase; }
	if (At(26, 10.8))
	{
		PC->SimulateConfirm(false);
		Check(PC->GetSelectedRoad().IsSet(), TEXT("clicar no trecho abre o painel dele"));
		++Phase;
	}
	if (At(27, 11.3)) { Photo(TEXT("trecho-painel")); ++Phase; }
	if (At(28, 11.5)) { Quit(); ++Phase; }
}

void AQuadraTestRunner::TickEconomy()
{
	AQuadraCameraPawn* Pawn = Camera();
	UQuadraCitySubsystem* CitySubsystem = City();
	if (!Pawn || !CitySubsystem || !CitySubsystem->IsReady())
	{
		return;
	}
	const FCitySimulation& Sim = CitySubsystem->GetSim();
	const FEconomy& Economy = Sim.GetEconomy();

	if (At(0, 1.0))
	{
		Console(TEXT("quadra.Dinheiro 170000"));
		Console(TEXT("quadra.Estrada -240 -160 240 -160"));
		Console(TEXT("quadra.Estrada -240 0 240 0"));
		Console(TEXT("quadra.Estrada -240 160 240 160"));
		Console(TEXT("quadra.Estrada -160 -240 -160 240"));
		// A avenida é do marco Cidade (M6): no começo da partida, rua.
		Console(TEXT("quadra.Estrada 0 -240 0 240"));
		Console(TEXT("quadra.Estrada 160 -240 160 240"));
		// Desde o M10 só vem gente pela rodovia de fora: o bairro liga nela.
		ConnectToHighway(240.0);
		Pawn->SetView(FVector2D(0.0, 0.0), 35.0, 520.0);
		++Phase;
	}
	if (At(1, 1.3))
	{
		// Desde o M4 nada cresce sem energia e água na rede.
		Console(TEXT("quadra.Servico usina -200 6"));
		Console(TEXT("quadra.Servico estacao_agua -200 -6"));
		Console(TEXT("quadra.Servico usina 200 166"));
		Console(TEXT("quadra.Servico estacao_agua 200 -166"));
		Console(TEXT("quadra.Zona residencial -250 -250 0 250"));
		Console(TEXT("quadra.Zona comercial 0 -250 250 0"));
		Console(TEXT("quadra.Zona industrial 0 0 250 250"));
		++Phase;
	}
	if (At(2, 1.5))
	{
		Console(TEXT("quadra.AvancarDias 90"));
		++Phase;
	}
	if (At(3, 2.0))
	{
		const FCityStats& S = Economy.GetStats();
		Check(S.Residents > 0 && S.Employed > 0, FString::Printf(TEXT("a cidade cresceu sozinha em 90 dias: %lld moradores, %lld empregados de %lld vagas, %d prédios (R %d, C %d, I %d)"),
			S.Residents, S.Employed, S.Jobs, Sim.GetBuildings().Num(), Sim.GetBuildings().CountInZone(0), Sim.GetBuildings().CountInZone(1), Sim.GetBuildings().CountInZone(2)));
		Check(Economy.GetLastMonth().Month > 0 && Economy.GetLastMonth().Income() > 0, FString::Printf(TEXT("o mês fechou com receita (%lld) e despesa (%lld)"),
			Economy.GetLastMonth().Income(), Economy.GetLastMonth().Expenses()));
		CheckGraph(TEXT("depois de 90 dias"));
		CitySubsystem->SetBudgetVisible(true);
		DemandBefore = Economy.GetDemand(0);
		++Phase;
	}
	if (At(4, 2.6)) { Photo(TEXT("economia")); ++Phase; }
	if (At(5, 2.7)) { Console(TEXT("quadra.Imposto residencial 25")); ++Phase; }
	if (At(6, 3.0))
	{
		Check(Economy.GetTax(0) == 25 && Economy.GetDemand(0) < DemandBefore,
			FString::Printf(TEXT("imposto residencial em 25%% derrubou a demanda R (%.2f -> %.2f)"), DemandBefore, Economy.GetDemand(0)));
		++Phase;
	}
	if (At(7, 3.5)) { Photo(TEXT("economia-imposto")); ++Phase; }
	if (At(8, 3.6))
	{
		Console(TEXT("quadra.Dinheiro -100000000"));
		Console(TEXT("quadra.AvancarDias 150"));
		++Phase;
	}
	if (At(9, 4.0))
	{
		Check(Economy.IsBankrupt(), FString::Printf(TEXT("a cidade faliu depois de %d meses no vermelho"), Economy.GetMonthsInRed()));
		++Phase;
	}
	if (At(10, 4.6)) { Photo(TEXT("falencia")); ++Phase; }
	if (At(11, 5.0)) { Quit(); ++Phase; }
}

void AQuadraTestRunner::TickServices()
{
	AQuadraCameraPawn* Pawn = Camera();
	AQuadraPlayerController* PC = Controller();
	UQuadraCitySubsystem* CitySubsystem = City();
	if (!Pawn || !PC || !CitySubsystem || !CitySubsystem->IsReady())
	{
		return;
	}
	const FCitySimulation& Sim = CitySubsystem->GetSim();
	const FCityServices& Services = Sim.GetServices();
	auto CountZoned = [&Sim](TFunctionRef<bool(const FBuilding&)> Pred)
	{
		int32 Count = 0;
		Sim.GetBuildings().ForEach([&](int32, const FBuilding& B) { Count += !B.IsPublic() && Pred(B) ? 1 : 0; });
		return Count;
	};

	if (At(0, 1.0))
	{
		Console(TEXT("quadra.Dinheiro 10000000"));
		// Desde o M6 delegacia, bombeiros, posto e coleta (e a avenida) são de marco: libera tudo antes.
		Console(TEXT("quadra.Populacao 100000"));
		Console(TEXT("quadra.Estrada -240 -160 240 -160"));
		Console(TEXT("quadra.Estrada -240 0 240 0"));
		Console(TEXT("quadra.Estrada -240 160 240 160"));
		Console(TEXT("quadra.Estrada -160 -240 -160 240"));
		Console(TEXT("quadra.Estrada 0 -240 0 240 avenida"));
		Console(TEXT("quadra.Estrada 160 -240 160 240"));
		// Uma ilha de estrada sem ligação com a usina, e uma ponta sem zona para a prévia da ferramenta.
		Console(TEXT("quadra.Estrada 320 -200 320 200"));
		Console(TEXT("quadra.Estrada -240 -160 -330 -160"));
		// A rodovia de fora (M8) é estrada também: ligada no bairro, a rede fica uma só quando a ilha ligar.
		ConnectToHighway(240.0);
		Pawn->SetView(FVector2D(40.0, 0.0), 35.0, 620.0);
		++Phase;
	}
	if (At(1, 1.3))
	{
		Console(TEXT("quadra.Servico usina -200 6"));
		Console(TEXT("quadra.Servico estacao_agua -200 -6"));
		Console(TEXT("quadra.Servico delegacia 80 -6"));
		Console(TEXT("quadra.Servico bombeiros 80 166"));
		Console(TEXT("quadra.Servico posto_saude -80 166"));
		Console(TEXT("quadra.Servico coleta_lixo -80 -166"));
		++Phase;
	}
	if (At(2, 1.5))
	{
		Console(TEXT("quadra.Zona residencial -250 -250 0 250"));
		Console(TEXT("quadra.Zona comercial 0 -250 250 0"));
		Console(TEXT("quadra.Zona industrial 0 0 250 250"));
		Console(TEXT("quadra.Zona residencial 300 -210 340 210"));
		Console(TEXT("quadra.CrescerPredios 400"));
		++Phase;
	}
	if (At(3, 1.9))
	{
		CheckGraph(TEXT("depois dos serviços"));
		int32 Providers = 0;
		for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
		{
			Providers += Services.GetTotals(static_cast<EServiceKind>(Kind)).Providers;
		}
		Check(Providers == 6, FString::Printf(TEXT("seis prédios públicos de pé (%d)"), Providers));
		IslandBuildings = CountZoned([](const FBuilding& B) { return B.Center.X > 280.0; });
		const int32 IslandDark = CountZoned([](const FBuilding& B) { return B.Center.X > 280.0 && !B.bPower && !B.bWater; });
		Check(IslandBuildings > 0 && IslandDark == IslandBuildings, FString::Printf(TEXT("ilha sem energia nem água (%d de %d)"), IslandDark, IslandBuildings));
		const FServiceTotals& Power = Services.GetTotals(EServiceKind::Power);
		Check(Power.Served > 0 && Power.Used <= Power.Capacity, FString::Printf(TEXT("usina atende %d prédio(s), %.0f de %.0f"), Power.Served, Power.Used, Power.Capacity));
		const FServiceTotals& Police = Services.GetTotals(EServiceKind::Police);
		Check(Police.Served > 0 && Police.Served <= Police.Capacity, FString::Printf(TEXT("delegacia cobre %d prédio(s)"), Police.Served));
		Console(TEXT("quadra.Cobertura"));
		++Phase;
	}
	if (At(4, 2.6)) { Photo(TEXT("servicos")); ++Phase; }
	if (At(5, 2.7)) { Pawn->SetView(FVector2D(300.0, -60.0), 30.0, 170.0); ++Phase; }
	if (At(6, 3.6)) { Photo(TEXT("servicos-ilha")); ++Phase; }
	if (At(7, 3.7))
	{
		// Dez dias sem nada: a ilha abandona inteira.
		Console(TEXT("quadra.AvancarDias 10"));
		++Phase;
	}
	if (At(8, 4.1))
	{
		const int32 Abandoned = CountZoned([](const FBuilding& B) { return B.Center.X > 280.0 && B.bAbandoned; });
		Check(Abandoned == IslandBuildings, FString::Printf(TEXT("a ilha abandonou no prazo (%d de %d)"), Abandoned, IslandBuildings));
		++Phase;
	}
	if (At(9, 4.7)) { Photo(TEXT("servicos-abandono")); ++Phase; }
	if (At(10, 4.8))
	{
		Pawn->SetView(FVector2D(-260.0, -160.0), 35.0, 420.0);
		PC->SetActiveTool(EQuadraTool::Service);
		// Pelo id: desde o M15 a lista de prédios públicos tem usinas novas antes da delegacia.
		PC->GetToolMutable(EQuadraTool::Service).SelectType(TEXT("delegacia"), CitySubsystem->GetSim());
		PC->SetTestCursor(FVector2D(-290.0, -166.0));
		++Phase;
	}
	if (At(11, 5.6))
	{
		Photo(TEXT("servico-previa"));
		Check(PC->GetToolStatus().ToString().Contains(TEXT("raio")) && PC->GetToolStatus().ToString().Contains(TEXT("clique para construir")),
			FString::Printf(TEXT("prévia da delegacia: %s"), *PC->GetToolStatus().ToString()));
		++Phase;
	}
	if (At(12, 5.7))
	{
		// Liga a ilha na rede: a energia e a água chegam (os abandonados não voltam).
		Console(TEXT("quadra.Estrada 240 0 320 0"));
		++Phase;
	}
	if (At(13, 6.0))
	{
		Check(Services.NumComponents() == 1, FString::Printf(TEXT("ilha ligada, uma rede só (%d)"), Services.NumComponents()));
		CheckGraph(TEXT("depois de ligar a ilha"));
		++Phase;
	}
	if (At(14, 6.3)) { Quit(); ++Phase; }
}

void AQuadraTestRunner::TickTraffic()
{
	AQuadraCameraPawn* Pawn = Camera();
	UQuadraCitySubsystem* CitySubsystem = City();
	if (!Pawn || !CitySubsystem || !CitySubsystem->IsReady())
	{
		return;
	}
	FCitySimulation& Sim = CitySubsystem->GetSim();
	const FTrafficSystem& Traffic = Sim.GetTraffic();
	auto CheckTraffic = [&](const TCHAR* When)
	{
		const TArray<FString> Problems = Traffic.Validate(Sim.GetRoads(), Sim.GetData());
		Check(Problems.Num() == 0, FString::Printf(TEXT("tráfego são %s: %d veículos%s%s"), When, Traffic.Num(),
			Problems.Num() ? TEXT(" | ") : TEXT(""), *FString::Join(Problems, TEXT(" | "))));
	};

	if (At(0, 1.0))
	{
		Console(TEXT("quadra.Dinheiro 10000000"));
		// A avenida do meio é do marco Cidade (M6): libera os marcos antes.
		Console(TEXT("quadra.Populacao 100000"));
		for (int32 i = -2; i <= 2; ++i)
		{
			const TCHAR* Type = i == 0 ? TEXT(" avenida") : TEXT("");
			Console(*FString::Printf(TEXT("quadra.Estrada -160 %d 160 %d%s"), i * 80, i * 80, Type));
			Console(*FString::Printf(TEXT("quadra.Estrada %d -160 %d 160%s"), i * 80, i * 80, Type));
		}
		Pawn->SetView(FVector2D(0.0, 0.0), 35.0, 520.0);
		++Phase;
	}
	if (At(1, 1.3))
	{
		// Na beira da primeira rua feita (y = -160): rua feita depois das transversais fica sem
		// frente no meio do quarteirão, porque as células fundas delas chegaram antes.
		Console(TEXT("quadra.Servico usina -40 -154"));
		Console(TEXT("quadra.Servico estacao_agua -40 -166"));
		Console(TEXT("quadra.Servico usina 120 86"));
		Console(TEXT("quadra.Servico estacao_agua 120 74"));
		++Phase;
	}
	if (At(2, 1.5))
	{
		Console(TEXT("quadra.Zona residencial -170 -170 0 170"));
		Console(TEXT("quadra.Zona comercial 0 -170 170 0"));
		Console(TEXT("quadra.Zona industrial 0 0 170 170"));
		Console(TEXT("quadra.CrescerPredios 400"));
		Console(TEXT("quadra.Veiculos 400"));
		CitySubsystem->SetSpeedIndex(Sim.GetClock().FindSpeed(TEXT("1x")));
		CitySubsystem->SetOverlayVisible(true);
		++Phase;
	}
	if (At(3, 2.0))
	{
		// No lote seguinte ao crescimento: a economia só vê as casas novas no fim do lote.
		Console(TEXT("quadra.Cidadaos 100000"));
		VehiclesBefore = Traffic.Num();
		Check(VehiclesBefore > 200, FString::Printf(TEXT("veículos na rua: %d"), VehiclesBefore));
		CheckTraffic(TEXT("logo depois de soltar"));
		++Phase;
	}
	if (At(4, 6.0))
	{
		const FTrafficStats& Stats = Traffic.GetStats();
		Check(Stats.Arrived > 0 && Stats.NodePasses > 0 && Stats.MeanSpeedKmh > 0.0,
			FString::Printf(TEXT("andando: %lld chegaram, %lld passagens em cruzamento, %.0f km/h de média, %lld viagens da população"),
				Stats.Arrived, Stats.NodePasses, Stats.MeanSpeedKmh, Stats.Spawned - VehiclesBefore));
		CheckTraffic(TEXT("andando"));
		Photo(TEXT("trafego"));
		++Phase;
	}
	if (At(5, 6.1)) { Pawn->SetView(FVector2D(10.0, 10.0), 40.0, 80.0); ++Phase; }
	if (At(6, 7.0)) { Photo(TEXT("trafego-perto")); ++Phase; }
	if (At(7, 7.1))
	{
		Pawn->SetView(FVector2D(0.0, 0.0), 35.0, 520.0);
		Console(TEXT("quadra.Rota -150 -160 150 160"));
		const FTrafficRoute Route = Sim.GetTrafficMutable().FindRoute(Sim.GetRoads(), Sim.GetData(),
			Sim.GetRoads().FindNearestEdge(FVector2D(-150, -160), 5.0), 10.0, Sim.GetRoads().FindNearestEdge(FVector2D(150, 160), 5.0), 70.0);
		Check(Route.bOk && Route.LengthM > 500.0, FString::Printf(TEXT("rota de canto a canto: %d trechos, %.0f m, %.1f s (livre %.1f s)"),
			Route.Steps.Num(), Route.LengthM, Route.Seconds, Route.FreeSeconds));
		++Phase;
	}
	if (At(8, 8.0)) { Photo(TEXT("trafego-rota")); ++Phase; }
	if (At(9, 8.1))
	{
		// Demole a avenida do meio com carros em cima.
		Console(TEXT("quadra.Demolir 0 40"));
		Console(TEXT("quadra.Demolir 40 0"));
		++Phase;
	}
	if (At(10, 8.6))
	{
		CheckTraffic(TEXT("depois de demolir a avenida"));
		const FTrafficStats& Stats = Traffic.GetStats();
		Check(Stats.Rerouted > 0, FString::Printf(TEXT("refizeram a rota %lld, tirados pela obra %lld, ainda na rua %d"), Stats.Rerouted, Stats.Removed, Traffic.Num()));
		++Phase;
	}
	if (At(11, 9.5)) { Photo(TEXT("trafego-obra")); ++Phase; }
	if (At(12, 9.8)) { Quit(); ++Phase; }
}

bool AQuadraTestRunner::PlacePublicNear(const TCHAR* Id, const FVector2D& Target) const
{
	UQuadraCitySubsystem* CitySubsystem = City();
	if (!CitySubsystem || !CitySubsystem->IsReady())
	{
		return false;
	}
	FCitySimulation& Sim = CitySubsystem->GetSim();
	const int32 Type = Sim.GetData().Services.FindType(Id);
	for (int32 Tries = 0; Tries < 60; ++Tries)
	{
		const FVector2D At = Target + FVector2D((Tries % 10 - 5) * 8.0, (Tries / 10 % 2 == 0 ? 1.0 : -1.0) * (6.0 + (Tries / 20) * 6.0));
		if (Sim.Preview(FCmdPlacePublicBuilding(At, Type)).bOk)
		{
			CitySubsystem->Enqueue(MakeUnique<FCmdPlacePublicBuilding>(At, Type));
			return true;
		}
	}
	return false;
}

void AQuadraTestRunner::TickProgression()
{
	AQuadraCameraPawn* Pawn = Camera();
	UQuadraCitySubsystem* CitySubsystem = City();
	AQuadraMapRenderer* Maps = nullptr;
	for (TActorIterator<AQuadraMapRenderer> It(GetWorld()); It; ++It)
	{
		Maps = *It;
	}
	if (!Pawn || !CitySubsystem || !CitySubsystem->IsReady() || !Maps)
	{
		return;
	}
	FCitySimulation& Sim = CitySubsystem->GetSim();
	const FCityData& Data = Sim.GetData();
	auto CountAtLevel = [&Sim, &Data](int32 Level)
	{
		int32 Count = 0;
		Sim.GetBuildings().ForEach([&](int32, const FBuilding& B) { Count += !B.IsPublic() && Data.Buildings.Types[B.Type].Level == Level ? 1 : 0; });
		return Count;
	};

	if (At(0, 1.0))
	{
		Console(TEXT("quadra.Dinheiro 10000000"));
		for (int32 i = -2; i <= 2; ++i)
		{
			Console(*FString::Printf(TEXT("quadra.Estrada -160 %d 160 %d"), i * 80, i * 80));
			Console(*FString::Printf(TEXT("quadra.Estrada %d -160 %d 160"), i * 80, i * 80));
		}
		Pawn->SetView(FVector2D(0.0, 0.0), 40.0, 560.0);
		++Phase;
	}
	if (At(1, 1.3))
	{
		FRoadRequest Avenue;
		Avenue.From = FVector2D(-320, -240);
		Avenue.To = FVector2D(320, -240);
		Avenue.Type = Data.Roads.FindType(TEXT("avenida"));
		const FCommandResult Road = Sim.Preview(FCmdBuildRoad(Avenue));
		Check(!Road.bOk && Road.Reason.ToString().Contains(TEXT("marco")), FString::Printf(TEXT("avenida bloqueada no começo: %s"), *Road.Reason.ToString()));
		const FCommandResult Police = Sim.Preview(FCmdPlacePublicBuilding(FVector2D(-40, -154), Data.Services.FindType(TEXT("delegacia"))));
		Check(!Police.bOk && Police.Reason.ToString().Contains(TEXT("marco")), FString::Printf(TEXT("delegacia bloqueada no começo: %s"), *Police.Reason.ToString()));
		Check(PlacePublicNear(TEXT("usina"), FVector2D(-40, -160)) && PlacePublicNear(TEXT("estacao_agua"), FVector2D(40, -160)), TEXT("usina e estação na primeira rua"));
		++Phase;
	}
	if (At(2, 1.5))
	{
		// O último marco (M8 em diante) é a Capital.
		Console(TEXT("quadra.Populacao 60000"));
		++Phase;
	}
	if (At(3, 1.7))
	{
		Check(Sim.GetProgression().GetNext(Data) == INDEX_NONE, FString::Printf(TEXT("todos os marcos alcançados (%d)"), Sim.GetProgression().GetReached()));
		Photo(TEXT("marco"));
		// Serviços na primeira rua, a mais antiga (rua feita depois fica sem frente no meio do quarteirão).
		// Dois por quadro: a procura de lugar livre só enxerga o que já foi aplicado.
		Check(PlacePublicNear(TEXT("delegacia"), FVector2D(-120, -160)) && PlacePublicNear(TEXT("bombeiros"), FVector2D(120, -160)), TEXT("delegacia e bombeiros postos"));
		++Phase;
	}
	if (At(4, 1.8))
	{
		Check(PlacePublicNear(TEXT("posto_saude"), FVector2D(-120, -160)) && PlacePublicNear(TEXT("coleta_lixo"), FVector2D(120, -160)), TEXT("posto de saúde e coleta de lixo postos"));
		++Phase;
	}
	if (At(5, 2.0))
	{
		Console(TEXT("quadra.Zona residencial -170 -170 0 170"));
		Console(TEXT("quadra.Zona comercial 0 -170 170 0"));
		Console(TEXT("quadra.Zona industrial 0 0 170 170"));
		Console(TEXT("quadra.CrescerPredios 400"));
		++Phase;
	}
	if (At(6, 2.2))
	{
		Console(TEXT("quadra.Cidadaos 100000"));
		Console(TEXT("quadra.Veiculos 300"));
		++Phase;
	}
	if (At(7, 2.4))
	{
		// Desde a 11.2 o prédio fica 40 dias em cada nível antes de subir (valor_terreno.json).
		Console(*FString::Printf(TEXT("quadra.AvancarDias %d"), Sim.GetData().LandValue.DaysToLevelUp + 5));
		++Phase;
	}
	if (At(8, 3.4))
	{
		const FLandValueGrid& Land = Sim.GetLandValue();
		Check(Land.GetLevelUps() > 0 && CountAtLevel(2) + CountAtLevel(3) > 0,
			FString::Printf(TEXT("prédios subiram de nível: %lld subidas, nível 1 %d, nível 2 %d, nível 3 %d"), Land.GetLevelUps(), CountAtLevel(1), CountAtLevel(2), CountAtLevel(3)));
		Check(Land.GetMaxPollution() > 0.0, FString::Printf(TEXT("a indústria poluiu (máximo %.2f)"), Land.GetMaxPollution()));
		Pawn->SetView(FVector2D(0.0, 0.0), 70.0, 640.0);
		CitySubsystem->SetMapMode(EQuadraMap::LandValue);
		MapRebuildsBefore = Maps->GetRebuilds();
		++Phase;
	}
	if (At(9, 4.2))
	{
		Check(Maps->GetRebuilds() > MapRebuildsBefore, FString::Printf(TEXT("mapa de valor desenhado (%d x %d)"), Maps->GetSize(), Maps->GetSize()));
		Photo(TEXT("mapa-valor"));
		++Phase;
	}
	if (At(10, 4.3)) { CitySubsystem->SetMapMode(EQuadraMap::Pollution); ++Phase; }
	if (At(11, 5.0)) { Photo(TEXT("mapa-poluicao")); ++Phase; }
	if (At(12, 5.1)) { CitySubsystem->SetMapMode(EQuadraMap::Police); ++Phase; }
	if (At(13, 5.8)) { Photo(TEXT("mapa-policia")); ++Phase; }
	if (At(14, 5.9))
	{
		CitySubsystem->SetMapMode(EQuadraMap::Traffic);
		Pawn->SetView(FVector2D(0.0, 0.0), 45.0, 520.0);
		++Phase;
	}
	if (At(15, 8.5)) { Photo(TEXT("mapa-trafego")); ++Phase; }
	if (At(16, 8.6))
	{
		CitySubsystem->SetMapMode(EQuadraMap::None);
		Pawn->SetView(FVector2D(-60.0, -80.0), 35.0, 200.0);
		++Phase;
	}
	if (At(17, 9.4))
	{
		CheckGraph(TEXT("depois dos níveis"));
		Photo(TEXT("niveis"));
		++Phase;
	}
	if (At(18, 9.7)) { Quit(); ++Phase; }
}

namespace
{
	/**
	 * Usinas e estações espalhadas pela grade de 80 m: sem elas (desde o M4) tudo abandona. Cada uma vai no
	 * primeiro lugar livre perto do alvo: rua feita depois das transversais fica sem frente no meio do
	 * quarteirão, e a avenida é mais larga que a rua.
	 */
	int32 PlaceUtilityGrid(UQuadraCitySubsystem& City, int32 RowMin, int32 RowMax, int32 ColumnMin, int32 ColumnMax)
	{
		FCitySimulation& Sim = City.GetSim();
		const int32 Plant = Sim.GetData().Services.FindType(TEXT("usina"));
		const int32 Water = Sim.GetData().Services.FindType(TEXT("estacao_agua"));
		int32 Placed = 0;
		TSet<int32> Used;
		auto PlaceNear = [&](int32 Type, const FVector2D& Target)
		{
			for (int32 Tries = 0; Tries < 60; ++Tries)
			{
				const FVector2D At = Target + FVector2D((Tries % 10 - 5) * 8.0, (Tries / 10 % 2 == 0 ? 1.0 : -1.0) * (6.0 + (Tries / 20) * 6.0));
				FText Reason;
				const TArray<int32> Cells = FCmdPlacePublicBuilding::FootprintAt(Sim, At, Type, Reason);
				if (Cells.Num() > 0 && !Cells.ContainsByPredicate([&Used](int32 Cell) { return Used.Contains(Cell); }))
				{
					Used.Append(Cells);
					City.Enqueue(MakeUnique<FCmdPlacePublicBuilding>(At, Type));
					++Placed;
					return;
				}
			}
		};
		for (int32 Row = RowMin; Row <= RowMax; Row += 4)
		{
			for (int32 Column = ColumnMin; Column <= ColumnMax; Column += 3)
			{
				PlaceNear(Plant, FVector2D(Column * 80.0 + 40.0, Row * 80.0));
				PlaceNear(Water, FVector2D(Column * 80.0 + 40.0, (Row + 1) * 80.0));
			}
		}
		return Placed;
	}
}

void AQuadraTestRunner::TickArt()
{
	UQuadraCitySubsystem* CitySubsystem = City();
	AQuadraCameraPawn* Pawn = Camera();
	AQuadraWorldVisuals* World = Visuals();
	AQuadraPhotoMode* PhotoMode = nullptr;
	for (TActorIterator<AQuadraPhotoMode> It(GetWorld()); It; ++It)
	{
		PhotoMode = *It;
	}
	if (!CitySubsystem || !CitySubsystem->IsReady() || !Pawn || !World || !PhotoMode)
	{
		return;
	}
	FCitySimulation& Sim = CitySubsystem->GetSim();
	if (At(0, 1.0))
	{
		// Um bairro de 9 x 9 quarteirões com avenidas a cada 240 m: casas e prédios, e a indústria num canto. Sem comércio: sem demanda
		// ele não cresce, e o lote vazio aparece pintado na foto.
		Sim.AddMoney(100000000);
		Sim.ReachPopulation(TNumericLimits<int32>::Max());
		CitySubsystem->Enqueue(MakeUnique<FCmdGrantPlots>(INDEX_NONE));
		const int32 Avenue = FMath::Max(0, Sim.GetData().Roads.FindType(TEXT("avenida")));
		for (int32 Axis = 0; Axis < 2; ++Axis)
		{
			for (int32 i = -5; i <= 5; ++i)
			{
				FRoadRequest Request;
				Request.From = Axis == 0 ? FVector2D(-400.0, i * 80.0) : FVector2D(i * 80.0, -400.0);
				Request.To = Axis == 0 ? FVector2D(400.0, i * 80.0) : FVector2D(i * 80.0, 400.0);
				Request.Type = i % 3 == 0 ? Avenue : 0;
				CitySubsystem->Enqueue(MakeUnique<FCmdBuildRoad>(Request));
			}
		}
		Console(TEXT("quadra.Clima limpo"));
		World->SetHourOverride(17.5);
		++Phase;
	}
	if (At(1, 1.4))
	{
		PlaceUtilityGrid(*CitySubsystem, -4, 4, -5, 4);
		Console(TEXT("quadra.Zona residencial -400 -400 400 400"));
		Console(TEXT("quadra.Zona industrial 250 250 400 400"));
		Console(TEXT("quadra.CrescerPredios 4000"));
		++Phase;
	}
	if (At(2, 2.0))
	{
		Console(TEXT("quadra.Cidadaos 100000"));
		Console(TEXT("quadra.Veiculos 700"));
		Console(TEXT("quadra.CrescerPredios 4000"));
		CitySubsystem->SetSpeedIndex(Sim.GetClock().FindSpeed(TEXT("1x")));
		++Phase;
	}
	if (At(3, 2.2))
	{
		// De um canto do bairro, olhando para o centro com o sol de lado: as torres fazem sombra comprida nas casas.
		Pawn->SetView(FVector2D(-40.0, 30.0), 215.0, 270.0);
		Pawn->SetPitch(26.0);
		Console(TEXT("quadra.CrescerPredios 4000"));
		++Phase;
	}
	if (At(4, 12.0))
	{
		Check(Sim.GetBuildings().Num() > 300, FString::Printf(TEXT("bairro da arte: %d prédios"), Sim.GetBuildings().Num()));
		Photo(TEXT("arte-previa"));
		++Phase;
	}
	if (At(5, 12.3))
	{
		Check(PhotoMode->Start(), TEXT("a foto da arte começou"));
		ArtPhotoStarted = Clock;
		++Phase;
	}
	if (Phase == 6 && !PhotoMode->IsBusy() && PhotoMode->GetPhotoCount() > 0)
	{
		const FIntPoint Size = GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport ? GEngine->GameViewport->Viewport->GetSizeXY() : FIntPoint(16, 9);
		const FString Name = Size.Y > Size.X ? TEXT("menu-alta.png") : TEXT("menu-larga.png");
		const FString Target = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Quadra/Arte"), Name);
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Target), true);
		const bool bCopied = IFileManager::Get().Copy(*Target, *PhotoMode->GetLastPhoto()) == COPY_OK;
		IFileManager::Get().Copy(*FPaths::Combine(OutputDirectory(), TEXT("arte.png")), *PhotoMode->GetLastPhoto());
		IFileManager::Get().Delete(*PhotoMode->GetLastPhoto());
		Check(bCopied, FString::Printf(TEXT("arte do menu gravada em %s"), *Target));
		++Phase;
	}
	if (Phase == 7) { Quit(); ++Phase; }
	if (Phase == 6 && Clock > ArtPhotoStarted + 180.0)
	{
		Check(false, TEXT("a foto da arte não terminou em três minutos"));
		Quit();
		Phase = 99;
	}
}

void AQuadraTestRunner::TickFps(float DeltaSeconds)
{
	if (Phase == 0 && GEngine)
	{
		// Sem trava de quadro, para medir o que a máquina aguenta de verdade.
		GEngine->bSmoothFrameRate = false;
		GEngine->SetMaxFPS(0.f);
		GEngine->Exec(GetWorld(), TEXT("r.VSync 0"));
		GEngine->Exec(GetWorld(), TEXT("t.MaxFPS 0"));
		if (UQuadraCitySubsystem* CitySubsystem = City(); CitySubsystem && CitySubsystem->IsReady())
		{
			CitySubsystem->SetOverlayVisible(true);
			// -QuadraVelocidade=50x mede outra velocidade (o orçamento de tempo da simulação segura o fps nas altas).
			FString SpeedId = TEXT("4x");
			FParse::Value(FCommandLine::Get(), TEXT("QuadraVelocidade="), SpeedId);
			CitySubsystem->SetSpeedIndex(FMath::Max(0, CitySubsystem->GetSim().GetClock().FindSpeed(SpeedId)));
			// Grade de 21 x 21 ruas a cada 80 m: 441 cruzamentos para a medição ter estrada na tela.
			// As avenidas são do último marco (M6): libera tudo antes.
			CitySubsystem->GetSim().AddMoney(100000000);
			CitySubsystem->GetSim().ReachPopulation(TNumericLimits<int32>::Max());
			// A grade passa da divisa do terreno do meio (M8): todos os terrenos antes.
			CitySubsystem->Enqueue(MakeUnique<FCmdGrantPlots>(INDEX_NONE));
			// Desde o M13 a rodovia de fora (de (0, 520) para o norte) só aceita ligação por rampa no meio: a coluna
			// do meio para na ponta dela, e as linhas do norte param dos dois lados, sem cruzar.
			const double HighwayStartY = 520.0;
			auto Build = [CitySubsystem](const FVector2D& From, const FVector2D& To, int32 i)
			{
				FRoadRequest Request;
				Request.From = From;
				Request.To = To;
				Request.Type = (i % 5 == 0) ? CitySubsystem->GetSim().GetData().Roads.FindType(TEXT("avenida")) : 0;
				Request.Type = FMath::Max(0, Request.Type);
				CitySubsystem->Enqueue(MakeUnique<FCmdBuildRoad>(Request));
			};
			for (int32 i = -10; i <= 10; ++i)
			{
				const double Y = i * 80.0;
				if (Y > HighwayStartY)
				{
					Build(FVector2D(-800.0, Y), FVector2D(-24.0, Y), i);
					Build(FVector2D(24.0, Y), FVector2D(800.0, Y), i);
				}
				else
				{
					Build(FVector2D(-800.0, Y), FVector2D(800.0, Y), i);
				}
				Build(FVector2D(i * 80.0, -800.0), FVector2D(i * 80.0, i == 0 ? HighwayStartY : 800.0), i);
			}
		}
		++Phase;
	}
	if (At(1, 2.0))
	{
		const UQuadraCitySubsystem* CitySubsystem = City();
		const AQuadraRoadRenderer* Renderer = RoadRenderer();
		if (CitySubsystem && Renderer)
		{
			const FRoadGraph& Roads = CitySubsystem->GetSim().GetRoads();
			// A rodovia de fora (M8) passa por uma das linhas da grade e leva alguns nós dela.
			Check(Roads.NumNodes() >= 400, FString::Printf(TEXT("grade montada: %d nós, %d trechos, %d pedaços de malha, pior pedaço %.2f ms"),
				Roads.NumNodes(), Roads.NumEdges(), Renderer->GetChunkCount(), Renderer->GetWorstChunkMs()));
		}
		++Phase;
	}
	if (At(2, 2.2))
	{
		// Usinas e estações espalhadas pela grade: sem elas (desde o M4) tudo abandona no meio da medição.
		// Cada uma vai no primeiro lugar livre perto do alvo: rua feita depois das transversais fica
		// sem frente no meio do quarteirão, e a avenida é mais larga que a rua.
		if (UQuadraCitySubsystem* CitySubsystem = City(); CitySubsystem && CitySubsystem->IsReady())
		{
			const int32 Placed = PlaceUtilityGrid(*CitySubsystem, -8, 8, -9, 8);
			Check(Placed >= 50, FString::Printf(TEXT("usinas e estações na grade: %d"), Placed));
		}
		Console(TEXT("quadra.Zona residencial -800 -800 0 800"));
		Console(TEXT("quadra.Zona comercial 0 -800 800 0"));
		Console(TEXT("quadra.Zona industrial 0 0 800 800"));
		Console(TEXT("quadra.CrescerPredios 5000"));
		++Phase;
	}
	if (At(3, 3.2))
	{
		const UQuadraCitySubsystem* CitySubsystem = City();
		const AQuadraZoneRenderer* Zones = ZoneRenderer();
		if (CitySubsystem && Zones)
		{
			Check(CitySubsystem->GetSim().GetBuildings().Num() > 2000, FString::Printf(TEXT("grade zoneada: %d células, %d prédios, %d instâncias de prédio, pior pedaço %.2f ms"),
				CitySubsystem->GetSim().GetZones().NumCells(), CitySubsystem->GetSim().GetBuildings().Num(), Zones->GetBuildingInstances(), Zones->GetWorstChunkMs()));
		}
		// A meta do M5: 2.000 veículos na tela durante a medição. Desde o M13 a medição é a do plano novo:
		// cidade grande com trânsito, pedestres, chuva e noite, tudo junto.
		Console(TEXT("quadra.Veiculos 2000"));
		Console(TEXT("quadra.Cidadaos 100000"));
		// -QuadraFpsSem=pedestres,chuva,noite tira um deles, para saber quanto cada um custa.
		FString Without;
		FParse::Value(FCommandLine::Get(), TEXT("QuadraFpsSem="), Without);
		if (!Without.Contains(TEXT("pedestres")))
		{
			Console(TEXT("quadra.Pedestres 3000"));
		}
		if (!Without.Contains(TEXT("chuva")))
		{
			Console(TEXT("quadra.Clima chuva"));
		}
		if (!Without.Contains(TEXT("noite")))
		{
			// Noite fechada: duas horas depois do pôr do sol do visual.json (desde a 11.2 ele é às 21; na hora dele o sol
			// ainda está no horizonte e a cena mediria o crepúsculo).
			const UQuadraCitySubsystem* Sub = City();
			const double Night = FMath::Fmod((Sub ? Sub->GetPresentation().Visual.SunsetHour : 21.0) + 2.0, 24.0);
			Console(*FString::Printf(TEXT("quadra.Hora %.1f"), Night));
		}
		++Phase;
	}

	// Câmera passeando sobre a grade: gira, anda em círculo e muda o zoom, como alguém jogando.
	if (AQuadraCameraPawn* Pawn = Camera())
	{
		const double Angle = Clock * 0.25;
		const double Distance = FMath::Exp(FMath::Lerp(FMath::Loge(150.0), FMath::Loge(2500.0), 0.5 + 0.5 * FMath::Sin(Clock * 0.6)));
		Pawn->SetView(FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * 600.0, Clock * 20.0, Distance);
	}

	// -QuadraPerfilGPU: um ProfileGPU no meio da medição, para saber em que passe o tempo da placa vai.
	if (Clock > 12.0 && Clock - DeltaSeconds <= 12.0 && FParse::Param(FCommandLine::Get(), TEXT("QuadraPerfilGPU")))
	{
		Console(TEXT("ProfileGPU"));
	}
	if (Clock > 4.0 && Clock <= 19.0)
	{
		RecordFrame(DeltaSeconds);
	}
	if (At(4, 19.0))
	{
		Photo(TEXT("fps"));
		if (UQuadraCitySubsystem* CitySubsystem = City(); CitySubsystem && CitySubsystem->IsReady())
		{
			const FCityClock& SimClock = CitySubsystem->GetSim().GetClock();
			const double Real = CitySubsystem->GetStepsPerSecond() * SimClock.GetStepSeconds();
			const AQuadraHUD* HudActor = Controller() ? Cast<AQuadraHUD>(Controller()->GetHUD()) : nullptr;
			const TSharedPtr<SQuadraHud> Widget = HudActor ? HudActor->GetHudWidget() : nullptr;
			const bool bBehind = QuadraFormat::IsSpeedBehind(SimClock.GetMultiplier(), Real);
			Check(Widget.IsValid() && Widget->IsShowingRealSpeed() == bBehind,
				FString::Printf(TEXT("velocidade no HUD honesta: pedida %.0fx, de verdade %.1fx, mostra a real: %s"), SimClock.GetMultiplier(), Real,
					Widget.IsValid() && Widget->IsShowingRealSpeed() ? TEXT("sim") : TEXT("não")));
		}
		WriteFpsReport(TEXT("fps.txt"));
		++Phase;
	}
	if (At(5, 20.0))
	{
		Quit();
		++Phase;
	}
}

void AQuadraTestRunner::RecordFrame(float DeltaSeconds)
{
	FrameSeconds.Add(DeltaSeconds);
	GameThreadMs.Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
	RenderThreadMs.Add(FPlatformTime::ToMilliseconds(GRenderThreadTime));
	GpuMs.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0)));
	if (const UQuadraCitySubsystem* CitySubsystem = City(); CitySubsystem && CitySubsystem->IsReady())
	{
		TrafficMs.Add(static_cast<float>(CitySubsystem->GetSim().GetTraffic().GetStats().LastStepMs));
	}
}

void AQuadraTestRunner::WriteFpsReport(const FString& FileName)
{
	TArray<float> Sorted = FrameSeconds;
	Sorted.Sort();
	// Média = quadros / tempo. No modo escondido os quadros alternam curto e longo, e a mediana engana.
	double TotalSeconds = 0.0;
	for (const float Frame : FrameSeconds)
	{
		TotalSeconds += Frame;
	}
	const double MeanFps = TotalSeconds > 0.0 ? FrameSeconds.Num() / TotalSeconds : 0.0;
	const float Worst1 = Sorted.Num() ? Sorted[FMath::Min(Sorted.Num() - 1, static_cast<int32>(Sorted.Num() * 0.99f))] : 0.f;
	const FIntPoint Size = GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport ? GEngine->GameViewport->Viewport->GetSizeXY() : FIntPoint::ZeroValue;
	const IConsoleVariable* ScreenPercentage = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
	const UQuadraCitySubsystem* CitySubsystem = City();
	const FString Report = FString::Printf(
		TEXT("resolucao=%dx%d quadros=%d fps_media=%.1f ms_pior1=%.1f ms_jogo=%.2f ms_render=%.2f ms_gpu=%.2f ms_simulacao=%.3f tela=%.0f%% veiculos=%d ms_passo_trafego=%.3f velocidade=%s passos_por_s=%.0f populacao=%lld predios=%d\n"),
		Size.X, Size.Y, Sorted.Num(), MeanFps, Worst1 * 1000.f,
		Median(GameThreadMs), Median(RenderThreadMs), Median(GpuMs), CitySubsystem ? CitySubsystem->GetSimMsPerFrame() : 0.0,
		ScreenPercentage ? ScreenPercentage->GetFloat() : 0.f,
		CitySubsystem ? CitySubsystem->GetSim().GetTraffic().Num() : 0, Median(TrafficMs),
		CitySubsystem ? *CitySubsystem->GetSim().GetClock().GetSpeed(CitySubsystem->GetSim().GetClock().GetSpeedIndex()).Id : TEXT("-"),
		CitySubsystem ? CitySubsystem->GetStepsPerSecond() : 0.0,
		CitySubsystem ? CitySubsystem->GetSim().GetPopulation() : 0, CitySubsystem ? CitySubsystem->GetSim().GetBuildings().Num() : 0);
	FFileHelper::SaveStringToFile(Report, *FPaths::Combine(OutputDirectory(), FileName));
	UE_LOG(LogCity, Display, TEXT("QUADRA: %s"), *Report.TrimEnd());
}

bool AQuadraTestRunner::LoadRobotCity(UQuadraCitySubsystem& CitySubsystem)
{
	FString Scenario = TEXT("grande-sandbox");
	FParse::Value(FCommandLine::Get(), TEXT("QuadraRoboCenario="), Scenario);
	const FString From = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("QuadraRobo"), TEXT("atual"), Scenario + TEXT(".quadra"));
	const FString To = FPaths::Combine(UQuadraCitySubsystem::SaveDirectory(), TEXT("_roteiro-robo.quadra"));
	IFileManager::Get().MakeDirectory(*UQuadraCitySubsystem::SaveDirectory(), true);
	if (IFileManager::Get().Copy(*To, *From) != COPY_OK)
	{
		Check(false, FString::Printf(TEXT("save do robô em %s (rode Ferramentas\\robo.ps1 antes)"), *From));
		return false;
	}
	FText Message;
	const bool bLoaded = CitySubsystem.LoadGame(TEXT("_roteiro-robo"), Message);
	CitySubsystem.DeleteSave(TEXT("_roteiro-robo"), Message);
	Check(bLoaded, FString::Printf(TEXT("cidade do robô (%s) carregada: %lld moradores, %d prédios"), *Scenario, CitySubsystem.GetSim().GetPopulation(),
		CitySubsystem.GetSim().GetBuildings().Num()));
	return bLoaded;
}

void AQuadraTestRunner::TickHistory()
{
	UQuadraCitySubsystem* CitySubsystem = City();
	AQuadraPlayerController* PC = Controller();
	const AQuadraHUD* Hud = PC ? Cast<AQuadraHUD>(PC->GetHUD()) : nullptr;
	if (!CitySubsystem || !CitySubsystem->IsReady() || !Hud || !Hud->GetHudWidget().IsValid())
	{
		return;
	}
	if (At(0, 1.0))
	{
		if (!LoadRobotCity(*CitySubsystem))
		{
			Quit();
			Phase = 999;
			return;
		}
		CitySubsystem->SetSpeedIndex(CitySubsystem->GetSim().GetClock().FindSpeed(TEXT("pausa")));
		++Phase;
		return;
	}
	if (At(1, 1.5))
	{
		Check(CitySubsystem->GetSim().GetHistory().GetSamples().Num() > 0,
			FString::Printf(TEXT("a cidade do robô tem histórico (%d meses)"), CitySubsystem->GetSim().GetHistory().GetSamples().Num()));
		CitySubsystem->SetBudgetVisible(true);
		Hud->GetHudWidget()->SetBudgetTab(EQuadraBudgetTab::History);
		++Phase;
	}
	if (At(2, 2.3)) { Photo(TEXT("historico")); ++Phase; }
	// Ciclo 16: um distrito em volta da casa, com saúde gratuita e +2 de imposto, e o painel do Governo aberto.
	if (At(3, 2.6))
	{
		CitySubsystem->SetBudgetVisible(false);
		const FVector2D Home = CitySubsystem->GetSim().GetHomeCenter();
		Console(*FString::Printf(TEXT("quadra.Distrito %.0f %.0f %.0f %.0f"), Home.X - 300.0, Home.Y - 300.0, Home.X + 300.0, Home.Y + 300.0));
		++Phase;
	}
	if (At(4, 2.8))
	{
		Console(TEXT("quadra.DistritoImposto 0 2"));
		Console(TEXT("quadra.DistritoPolitica 0 saude_gratuita 1"));
		const TArray<FQuadraMenuCategory>& Categories = CitySubsystem->GetPresentation().Menus.Categories;
		const int32 Governo = Categories.IndexOfByPredicate([](const FQuadraMenuCategory& C) { return C.Id == TEXT("governo"); });
		if (Categories.IsValidIndex(Governo))
		{
			const int32 Item = Categories[Governo].Items.IndexOfByPredicate([](const FQuadraMenuItem& I) { return I.Id == TEXT("distrito"); });
			if (Categories[Governo].Items.IsValidIndex(Item))
			{
				PC->ChooseMenuItem(Categories[Governo].Items[Item]);
			}
			Hud->GetHudWidget()->SetOpenCategory(Governo);
		}
		++Phase;
	}
	if (At(5, 3.4))
	{
		const FCityWards& Wards = CitySubsystem->GetSim().GetWards();
		Check(Wards.Count() == 1 && Wards.Get(0).TaxDelta == 2, FString::Printf(TEXT("um distrito com +2 de imposto (%d)"), Wards.Count()));
		Photo(TEXT("distritos"));
		++Phase;
	}
	if (At(6, 3.7)) { Quit(); ++Phase; }
}

void AQuadraTestRunner::TickRobot()
{
	UQuadraCitySubsystem* CitySubsystem = City();
	AQuadraCameraPawn* Pawn = Camera();
	if (!CitySubsystem || !CitySubsystem->IsReady() || !Pawn)
	{
		return;
	}
	if (Phase != RobotPhase)
	{
		RobotPhase = Phase;
		RobotPhaseStart = Clock;
	}
	auto After = [this](int32 Index, double Seconds) { return Phase == Index && PhaseAtTickStart == Index && Clock - RobotPhaseStart >= Seconds; };
	const FVector2D Home = CitySubsystem->GetSim().GetHomeCenter();
	// Posições fixas: a cidade inteira, um bairro de lado e uma rua de perto (as mesmas em todo ciclo, para comparar).
	struct FView { FVector2D Offset; double Yaw; double Distance; double Pitch; const TCHAR* Name; };
	static const FView Views[] = {
		{ FVector2D(0.0, 0.0), 35.0, 1900.0, 55.0, TEXT("geral") },
		{ FVector2D(160.0, 120.0), 130.0, 520.0, 40.0, TEXT("bairro") },
		{ FVector2D(40.0, -40.0), 215.0, 160.0, 28.0, TEXT("rua") },
	};
	constexpr int32 ViewCount = UE_ARRAY_COUNT(Views);
	// Três luzes (dia limpo, noite e dia de chuva), o mapa de crime de dia (ciclo 6), o fogo (ciclo 7) e o mapa de
	// doença (ciclo 8); em cada uma, as três câmeras.
	static const TCHAR* Looks[] = { TEXT("dia"), TEXT("noite"), TEXT("chuva"), TEXT("crime"), TEXT("fogo"), TEXT("doenca") };
	constexpr int32 LookCount = UE_ARRAY_COUNT(Looks);
	if (After(0, 1.0))
	{
		if (!LoadRobotCity(*CitySubsystem))
		{
			Quit();
			Phase = 999;
			return;
		}
		CitySubsystem->SetSpeedIndex(CitySubsystem->GetSim().GetClock().FindSpeed(TEXT("1x")));
		++Phase;
		return;
	}
	// Cada luz: uma fase para acertar hora e clima, e duas por câmera (posiciona; fotografa no quadro de depois).
	const int32 PerLook = 1 + ViewCount * 2;
	for (int32 Look = 0; Look < LookCount; ++Look)
	{
		const int32 Base = 1 + Look * PerLook;
		if (After(Base, Look == 0 ? 8.0 : 1.0))
		{
			const double Sunset = CitySubsystem->GetPresentation().Visual.SunsetHour;
			Console(*FString::Printf(TEXT("quadra.Hora %.1f"), Look == 1 ? FMath::Fmod(Sunset + 2.0, 24.0) : 11.0));
			Console(Look == 2 ? TEXT("quadra.Clima chuva") : TEXT("quadra.Clima limpo"));
			CitySubsystem->SetMapMode(Look == 3 ? EQuadraMap::Crime : Look == 5 ? EQuadraMap::Disease : EQuadraMap::None);
			if (Look == 4)
			{
				// Ciclo 7: fogo nos seis prédios de zona mais perto da câmera da rua, para ver o prédio queimando.
				const FVector2D Focus = Home + Views[2].Offset;
				TArray<TPair<double, int32>> Near;
				CitySubsystem->GetSim().GetBuildings().ForEach([&](int32 Index, const FBuilding& B)
				{
					if (!B.IsPublic())
					{
						Near.Add({ FVector2D::DistSquared(B.Center, Focus), Index });
					}
				});
				Near.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
				for (int32 i = 0; i < FMath::Min(6, Near.Num()); ++i)
				{
					CitySubsystem->GetSim().GetBuildingsMutable().SetFireDays(Near[i].Value, 2);
				}
			}
			// A troca de tempo leva 400 passos (20 s em 1x): em 10x, com 10 s de espera, a chuva chega antes da primeira foto
			// (na GPU integrada a foto roda a 8 quadros por segundo e o passo por quadro tem teto).
			// O fogo fica parado na foto: em 1x o bombeiro apaga no dia seguinte (3 s).
			CitySubsystem->SetSpeedIndex(CitySubsystem->GetSim().GetClock().FindSpeed(Look == 2 ? TEXT("10x") : Look == 4 ? TEXT("pausa") : TEXT("1x")));
			++Phase;
			return;
		}
		for (int32 View = 0; View < ViewCount; ++View)
		{
			const int32 Place = Base + 1 + View * 2;
			if (After(Place, View == 0 ? (Look == 2 ? 10.0 : 3.0) : 0.5))
			{
				if (View == 0 && Look == 2)
				{
					// De volta a 1x e à hora da foto (os 3 s em 10x andaram uns minutos de luz).
					CitySubsystem->SetSpeedIndex(CitySubsystem->GetSim().GetClock().FindSpeed(TEXT("1x")));
					Console(TEXT("quadra.Hora 11.0"));
				}
				const FView& V = Views[View];
				Pawn->SetView(Home + V.Offset, V.Yaw, V.Distance);
				Pawn->SetPitch(V.Pitch);
				++Phase;
				return;
			}
			if (After(Place + 1, 2.5))
			{
				Photo(FString::Printf(TEXT("r-%s-%s"), Looks[Look], Views[View].Name));
				++Phase;
				return;
			}
		}
	}
	if (After(1 + LookCount * PerLook, 1.5))
	{
		Quit();
		++Phase;
	}
}

void AQuadraTestRunner::TickRobotFps(float DeltaSeconds)
{
	UQuadraCitySubsystem* CitySubsystem = City();
	AQuadraCameraPawn* Pawn = Camera();
	if (!CitySubsystem || !CitySubsystem->IsReady() || !Pawn)
	{
		return;
	}
	if (Phase != RobotPhase)
	{
		RobotPhase = Phase;
		RobotPhaseStart = Clock;
	}
	auto After = [this](int32 Index, double Seconds) { return Phase == Index && PhaseAtTickStart == Index && Clock - RobotPhaseStart >= Seconds; };
	if (After(0, 1.0))
	{
		if (GEngine)
		{
			GEngine->bSmoothFrameRate = false;
			GEngine->SetMaxFPS(0.f);
			GEngine->Exec(GetWorld(), TEXT("r.VSync 0"));
			GEngine->Exec(GetWorld(), TEXT("t.MaxFPS 0"));
		}
		if (!LoadRobotCity(*CitySubsystem))
		{
			Quit();
			Phase = 999;
			return;
		}
		CitySubsystem->SetOverlayVisible(true);
		CitySubsystem->SetSpeedIndex(CitySubsystem->GetSim().GetClock().FindSpeed(TEXT("4x")));
		Console(TEXT("quadra.Clima chuva"));
		Console(*FString::Printf(TEXT("quadra.Hora %.1f"), FMath::Fmod(CitySubsystem->GetPresentation().Visual.SunsetHour + 2.0, 24.0)));
		++Phase;
		return;
	}
	const double PhaseClock = Clock - RobotPhaseStart;
	if (Phase == 1)
	{
		// A câmera passeia sobre a cidade como na cena fps: gira, anda em círculo e muda o zoom.
		const FVector2D Home = CitySubsystem->GetSim().GetHomeCenter();
		const double Angle = PhaseClock * 0.25;
		const double Distance = FMath::Exp(FMath::Lerp(FMath::Loge(150.0), FMath::Loge(2500.0), 0.5 + 0.5 * FMath::Sin(PhaseClock * 0.6)));
		Pawn->SetView(Home + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * 500.0, PhaseClock * 20.0, Distance);
		// Seis segundos para o mundo montar (pedaços de malha, árvores, carros), quinze de medição.
		if (PhaseClock > 6.0 && PhaseClock <= 21.0)
		{
			RecordFrame(DeltaSeconds);
		}
	}
	if (After(1, 21.0))
	{
		Photo(TEXT("fpsrobo"));
		WriteFpsReport(TEXT("fpsrobo.txt"));
		++Phase;
		return;
	}
	if (After(2, 1.5))
	{
		Quit();
		++Phase;
	}
}

void AQuadraTestRunner::Photo(const FString& Name) const
{
	const FString Path = FPaths::Combine(OutputDirectory(), Name + TEXT(".png"));
	// -NoHud leaves the Slate interface out of the shot (clean photos for cover art).
	FScreenshotRequest::RequestScreenshot(Path, !FParse::Param(FCommandLine::Get(), TEXT("NoHud")), false);
	UE_LOG(LogCity, Display, TEXT("QUADRA: foto %s"), *Path);
}

void AQuadraTestRunner::Check(bool bOk, const FString& What) const
{
	if (bOk)
	{
		UE_LOG(LogCity, Display, TEXT("QUADRA: ok %s"), *What);
	}
	else
	{
		UE_LOG(LogCity, Error, TEXT("QUADRA: FALHA %s"), *What);
	}
}

void AQuadraTestRunner::Quit()
{
	UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false);
}

UQuadraCitySubsystem* AQuadraTestRunner::City() const
{
	return GetWorld()->GetSubsystem<UQuadraCitySubsystem>();
}

AQuadraPlayerController* AQuadraTestRunner::Controller() const
{
	return Cast<AQuadraPlayerController>(GetWorld()->GetFirstPlayerController());
}

AQuadraRoadRenderer* AQuadraTestRunner::RoadRenderer() const
{
	for (TActorIterator<AQuadraRoadRenderer> It(GetWorld()); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

AQuadraZoneRenderer* AQuadraTestRunner::ZoneRenderer() const
{
	for (TActorIterator<AQuadraZoneRenderer> It(GetWorld()); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

AQuadraCameraPawn* AQuadraTestRunner::Camera() const
{
	const AQuadraPlayerController* PC = Controller();
	return PC ? Cast<AQuadraCameraPawn>(PC->GetPawn()) : nullptr;
}
