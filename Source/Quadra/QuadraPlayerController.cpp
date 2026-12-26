#include "QuadraPlayerController.h"
#include "QuadraHUD.h"
#include "QuadraNavigator.h"
#include "QuadraPhotoMode.h"
#include "SQuadraHud.h"
#include "QuadraCameraPawn.h"
#include "QuadraCitySubsystem.h"
#include "QuadraRoadRenderer.h"
#include "QuadraWorldVisuals.h"
#include "QuadraZoneRenderer.h"
#include "QuadraSimLog.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "UnrealClient.h"

AQuadraPlayerController::AQuadraPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = false;
	bEnableMouseOverEvents = false;

	// Ações criadas em código, não como asset: as teclas de cada uma vêm do controles.json.
	Mapping = CreateDefaultSubobject<UInputMappingContext>(TEXT("Mapeamento"));
	for (int32 i = 0; i < QuadraActionCount; ++i)
	{
		const FString Name = FString::Printf(TEXT("Acao_%s"), QuadraActionId(static_cast<EQuadraAction>(i)));
		UInputAction* Action = CreateDefaultSubobject<UInputAction>(FName(*Name));
		Action->ValueType = EInputActionValueType::Boolean;
		Actions.Add(Action);
	}

	// No construtor e não no BeginPlay: o HUD pode montar a barra antes do BeginPlay do controle.
	for (int32 i = 0; i < QuadraToolCount; ++i)
	{
		Tools.Add(MakeQuadraTool(static_cast<EQuadraTool>(i)));
	}
}

void AQuadraPlayerController::BeginPlay()
{
	Super::BeginPlay();

	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockInFullscreen);
	Mode.SetHideCursorDuringCapture(false);
	SetInputMode(Mode);

	if (UQuadraCitySubsystem* CitySubsystem = City())
	{
		ReloadHandle = CitySubsystem->OnDataReloaded.AddUObject(this, &AQuadraPlayerController::ApplyConfig, false);
		SettingsHandle = CitySubsystem->OnSettingsChanged.AddUObject(this, &AQuadraPlayerController::ApplyConfig, false);
	}
	ApplyConfig(true);

	if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Input->AddMappingContext(Mapping, 0);
	}
}

void AQuadraPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UQuadraCitySubsystem* CitySubsystem = City())
	{
		CitySubsystem->OnDataReloaded.Remove(ReloadHandle);
		CitySubsystem->OnSettingsChanged.Remove(SettingsHandle);
	}
	Super::EndPlay(Reason);
}

void AQuadraPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input)
	{
		UE_LOG(LogCity, Error, TEXT("InputComponent não é Enhanced Input; confira o DefaultInput.ini."));
		return;
	}
	auto Bind = [this, Input](EQuadraAction Action, void (AQuadraPlayerController::*Handler)())
	{
		Input->BindAction(Actions[static_cast<int32>(Action)], ETriggerEvent::Started, this, Handler);
	};
	Bind(EQuadraAction::Confirm, &AQuadraPlayerController::OnConfirmPressed);
	Input->BindAction(Actions[static_cast<int32>(EQuadraAction::Confirm)], ETriggerEvent::Completed, this, &AQuadraPlayerController::OnConfirmReleased);
	Bind(EQuadraAction::NextType, &AQuadraPlayerController::OnNextType);
	Bind(EQuadraAction::ToggleCurve, &AQuadraPlayerController::OnToggleCurve);
	Bind(EQuadraAction::Cancel, &AQuadraPlayerController::OnCancel);
	Bind(EQuadraAction::ZoomIn, &AQuadraPlayerController::OnZoomIn);
	Bind(EQuadraAction::ZoomOut, &AQuadraPlayerController::OnZoomOut);
	for (int32 Slot = 0; Slot < QuadraBarSlotCount; ++Slot)
	{
		Input->BindActionValueLambda(Actions[static_cast<int32>(QuadraBarAction(Slot))], ETriggerEvent::Started,
			[this, Slot](const FInputActionValue&) { OnBarSlot(Slot); });
	}
	Bind(EQuadraAction::TogglePause, &AQuadraPlayerController::OnTogglePause);
	Bind(EQuadraAction::SpeedUp, &AQuadraPlayerController::OnSpeedUp);
	Bind(EQuadraAction::SpeedDown, &AQuadraPlayerController::OnSpeedDown);
	Bind(EQuadraAction::ToggleOverlay, &AQuadraPlayerController::OnToggleOverlay);
	Bind(EQuadraAction::ToggleBudget, &AQuadraPlayerController::OnToggleBudget);
	Bind(EQuadraAction::ToggleGraphics, &AQuadraPlayerController::OnToggleGraphics);
	Bind(EQuadraAction::PhotoUltra, &AQuadraPlayerController::OnPhotoUltra);
	Bind(EQuadraAction::NextMap, &AQuadraPlayerController::OnNextMap);
	Bind(EQuadraAction::Menu, &AQuadraPlayerController::OnMenu);
}

void AQuadraPlayerController::ApplyConfig(bool bResetView)
{
	RebuildKeyMappings();

	const UQuadraCitySubsystem* CitySubsystem = City();
	if (!CitySubsystem || !CitySubsystem->IsReady())
	{
		return;
	}
	const FGeneralConfig& General = CitySubsystem->GetSim().GetData().General;
	SeenWorldSerial = CitySubsystem->GetWorldSerial();
	if (AQuadraCameraPawn* CamPawn = CameraPawn())
	{
		// Começa no terreno inicial do mundo (12.0; o do meio por padrão).
		CamPawn->ApplyConfig(CitySubsystem->GetCameraConfig(), General.MapSizeM() * 0.5, bResetView, CitySubsystem->GetSim().GetHomeCenter());
		ConfiguredPawn = CamPawn;
	}
	if (Visuals)
	{
		// A parte da noite escolhida na criação (12.0) vira o nascer e o pôr do sol, em volta da uma da tarde.
		FQuadraVisualConfig Visual = CitySubsystem->GetPresentation().Visual;
		const double Night = CitySubsystem->GetSim().GetOptions().NightShare;
		if (Night > 0.0 && Night < 1.0)
		{
			Visual.SunriseHour = 13.0 - 12.0 * (1.0 - Night);
			Visual.SunsetHour = 13.0 + 12.0 * (1.0 - Night);
		}
		Visuals->ApplyConfig(Visual, General.CellSizeM, General.CellsPerSide);
	}
}

void AQuadraPlayerController::RebuildKeyMappings()
{
	const UQuadraCitySubsystem* CitySubsystem = City();
	if (!CitySubsystem || !Mapping)
	{
		return;
	}
	Mapping->UnmapAll();
	const FQuadraInputConfig InputConfig = CitySubsystem->GetInputConfig();
	for (int32 i = 0; i < QuadraActionCount; ++i)
	{
		for (const FKey& Key : InputConfig.Keys[i])
		{
			Mapping->MapKey(Actions[i], Key);
		}
		if (const FKey Pad = QuadraPadKey(static_cast<EQuadraAction>(i)); Pad.IsValid())
		{
			Mapping->MapKey(Actions[i], Pad);
		}
	}
	if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Input->RequestRebuildControlMappings();
	}
}

void AQuadraPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (!Visuals)
	{
		for (TActorIterator<AQuadraWorldVisuals> It(GetWorld()); It; ++It)
		{
			Visuals = *It;
			ApplyConfig(false);
			break;
		}
	}
	if (!RoadRenderer)
	{
		for (TActorIterator<AQuadraRoadRenderer> It(GetWorld()); It; ++It)
		{
			RoadRenderer = *It;
			break;
		}
	}
	if (!ZoneRenderer)
	{
		for (TActorIterator<AQuadraZoneRenderer> It(GetWorld()); It; ++It)
		{
			ZoneRenderer = *It;
			break;
		}
	}
	if (CameraPawn() && ConfiguredPawn.Get() != CameraPawn())
	{
		ApplyConfig(true);
	}
	// Mundo novo ou save carregado: câmera no terreno inicial, chão e céu do tamanho e da noite do mundo.
	if (const UQuadraCitySubsystem* CitySubsystem = City(); CitySubsystem && CitySubsystem->IsReady() && CitySubsystem->GetWorldSerial() != SeenWorldSerial)
	{
		ApplyConfig(true);
	}

	OnMenuChanged();
	UpdateCamera(DeltaTime);
	UpdateCursor();
	UpdateTool();
}

bool AQuadraPlayerController::IsBlockedByMenu() const
{
	const UQuadraCitySubsystem* CitySubsystem = City();
	return CitySubsystem && CitySubsystem->IsMenuOpen();
}

void AQuadraPlayerController::OnMenuChanged()
{
	const bool bOpen = IsBlockedByMenu();
	if (bOpen && !bWasMenuOpen && Tools.Num() == QuadraToolCount)
	{
		// Nada fica pela metade atrás do menu (estrada sendo puxada, pintura de zona).
		Tools[static_cast<int32>(ActiveTool)]->OnCancel();
	}
	bWasMenuOpen = bOpen;
}

bool AQuadraPlayerController::IsDown(EQuadraAction Action) const
{
	const UEnhancedPlayerInput* Input = Cast<UEnhancedPlayerInput>(PlayerInput);
	return Input && Input->GetActionValue(Actions[static_cast<int32>(Action)]).Get<bool>();
}

void AQuadraPlayerController::UpdateCamera(float DeltaTime)
{
	AQuadraCameraPawn* CamPawn = CameraPawn();
	const UQuadraCitySubsystem* CitySubsystem = City();
	if (!CamPawn || !CitySubsystem || !CitySubsystem->IsReady())
	{
		return;
	}
	if (IsBlockedByMenu())
	{
		bHasLastMouse = false;
		return;
	}
	const FQuadraCameraConfig Config = CitySubsystem->GetCameraConfig();

	FVector2D Direction = FVector2D::ZeroVector;
	Direction.X += IsDown(EQuadraAction::MoveForward) ? 1.0 : 0.0;
	Direction.X -= IsDown(EQuadraAction::MoveBack) ? 1.0 : 0.0;
	Direction.Y += IsDown(EQuadraAction::MoveRight) ? 1.0 : 0.0;
	Direction.Y -= IsDown(EQuadraAction::MoveLeft) ? 1.0 : 0.0;

	float MouseX = 0.f, MouseY = 0.f;
	const bool bHasMouse = GetMousePosition(MouseX, MouseY);
	const FViewport* Viewport = GetLocalPlayer() && GetLocalPlayer()->ViewportClient ? GetLocalPlayer()->ViewportClient->Viewport : nullptr;
	if (IsUsingPad())
	{
		UpdatePadCamera(*CamPawn, Config, Direction, DeltaTime);
	}
	if (bHasMouse && !IsUsingPad() && bEdgeScrollAllowed && Config.bEdgeScroll && Viewport && Viewport->HasFocus())
	{
		int32 Width = 0, Height = 0;
		GetViewportSize(Width, Height);
		const float Edge = static_cast<float>(Config.EdgePixels);
		Direction.Y -= MouseX <= Edge ? 1.0 : 0.0;
		Direction.Y += MouseX >= Width - 1 - Edge ? 1.0 : 0.0;
		Direction.X += MouseY <= Edge ? 1.0 : 0.0;
		Direction.X -= MouseY >= Height - 1 - Edge ? 1.0 : 0.0;
	}
	CamPawn->Pan(Direction, DeltaTime);

	double Turn = 0.0;
	Turn -= IsDown(EQuadraAction::RotateLeft) ? 1.0 : 0.0;
	Turn += IsDown(EQuadraAction::RotateRight) ? 1.0 : 0.0;
	CamPawn->Rotate(Turn * Config.RotateDegPerSecond * DeltaTime);

	double Tilt = 0.0;
	Tilt += IsDown(EQuadraAction::TiltUp) ? 1.0 : 0.0;
	Tilt -= IsDown(EQuadraAction::TiltDown) ? 1.0 : 0.0;
	if (Tilt != 0.0)
	{
		CamPawn->Tilt(Tilt * Config.PitchDegPerSecond * DeltaTime);
	}

	// Botão do meio: na horizontal gira, na vertical inclina (arrastar para cima olha mais de cima).
	if (bHasMouse && bHasLastMouse && IsDown(EQuadraAction::MouseRotate))
	{
		CamPawn->Rotate((MouseX - LastMouse.X) * Config.RotateDegPerPixel);
		CamPawn->Tilt((LastMouse.Y - MouseY) * Config.PitchDegPerPixel);
	}
	bHasLastMouse = bHasMouse;
	LastMouse = FVector2D(MouseX, MouseY);
}

bool AQuadraPlayerController::IsUsingPad() const
{
	const TSharedPtr<FQuadraNavigator> N = Navigator.Pin();
	return N.IsValid() && N->IsUsingPad();
}

void AQuadraPlayerController::UpdatePadCamera(AQuadraCameraPawn& CamPawn, const FQuadraCameraConfig& Config, FVector2D& Direction, float DeltaTime)
{
	constexpr double DeadZone = 0.2;
	constexpr double ZoomStepsPerSecond = 9.0;
	auto Axis = [this](const FKey& Key)
	{
		const double Value = GetInputAnalogKeyState(Key);
		return FMath::Abs(Value) < DeadZone ? 0.0 : FMath::Sign(Value) * (FMath::Abs(Value) - DeadZone) / (1.0 - DeadZone);
	};
	Direction += FVector2D(Axis(EKeys::Gamepad_LeftY), Axis(EKeys::Gamepad_LeftX));
	CamPawn.Rotate(Axis(EKeys::Gamepad_RightX) * Config.RotateDegPerSecond * DeltaTime);
	CamPawn.Tilt(Axis(EKeys::Gamepad_RightY) * Config.PitchDegPerSecond * DeltaTime);
	PadZoom += (Axis(EKeys::Gamepad_RightTriggerAxis) - Axis(EKeys::Gamepad_LeftTriggerAxis)) * ZoomStepsPerSecond * DeltaTime;
	if (const int32 Steps = FMath::TruncToInt32(PadZoom); Steps != 0)
	{
		CamPawn.Zoom(Steps);
		PadZoom -= Steps;
	}
}

void AQuadraPlayerController::UpdateCursor()
{
	Cursor = FQuadraCursor();
	const UQuadraCitySubsystem* CitySubsystem = City();
	if (CitySubsystem && CitySubsystem->IsReady() && !IsBlockedByMenu())
	{
		FVector Origin, Direction;
		bool bHit = false;
		if (TestCursorM.IsSet())
		{
			Cursor.WorldM = TestCursorM.GetValue();
			bHit = true;
		}
		else if (IsUsingPad() ? [&]()
			{
				int32 Width = 0, Height = 0;
				GetViewportSize(Width, Height);
				return DeprojectScreenPositionToWorld(Width * 0.5f, Height * 0.5f, Origin, Direction);
			}() : DeprojectMousePositionToWorld(Origin, Direction))
		{
			// Raio contra o relevo da simulação, em conta, sem colisão física.
			FVector Hit;
			if (CitySubsystem->TraceGround(Origin, Direction, Hit))
			{
				Cursor.WorldM = FVector2D(Hit.X, Hit.Y) / QuadraUnitsPerMeter;
				bHit = true;
			}
		}
		if (bHit)
		{
			const FGeneralConfig& General = CitySubsystem->GetSim().GetData().General;
			const double Half = General.MapSizeM() * 0.5;
			Cursor.bOnGround = true;
			Cursor.Cell = FIntPoint(FMath::FloorToInt32((Cursor.WorldM.X + Half) / General.CellSizeM),
				FMath::FloorToInt32((Cursor.WorldM.Y + Half) / General.CellSizeM));
			Cursor.bInsideMap = Cursor.Cell.X >= 0 && Cursor.Cell.Y >= 0 && Cursor.Cell.X < General.CellsPerSide && Cursor.Cell.Y < General.CellsPerSide;
			Cursor.CellCenterM = FVector2D((Cursor.Cell.X + 0.5) * General.CellSizeM - Half, (Cursor.Cell.Y + 0.5) * General.CellSizeM - Half);
		}
	}
	if (Visuals)
	{
		const bool bCellCursor = Tools.Num() == QuadraToolCount && Tools[static_cast<int32>(ActiveTool)]->UsesCellCursor();
		double Low = 0.0, High = 0.0;
		if (CitySubsystem && Cursor.bInsideMap)
		{
			const FTerrain& Terrain = CitySubsystem->GetSim().GetTerrain();
			Low = Terrain.CellMinHeight(Cursor.Cell.X, Cursor.Cell.Y);
			High = FMath::Max(Terrain.CellMaxHeight(Cursor.Cell.X, Cursor.Cell.Y), Terrain.SurfaceAt(Cursor.CellCenterM));
		}
		Visuals->ShowCursor(bCellCursor && Cursor.bOnGround && Cursor.bInsideMap, Cursor.CellCenterM, Low, High, ActiveTool);
	}
}

void AQuadraPlayerController::UpdateTool()
{
	UQuadraCitySubsystem* CitySubsystem = City();
	if (!CitySubsystem || !CitySubsystem->IsReady() || Tools.Num() != QuadraToolCount)
	{
		return;
	}
	if (IsBlockedByMenu())
	{
		if (RoadRenderer)
		{
			RoadRenderer->SetPreview(FQuadraToolPreview());
		}
		return;
	}
	FQuadraTool& Tool = *Tools[static_cast<int32>(ActiveTool)];
	Tool.Tick(Cursor, *CitySubsystem);
	if (RoadRenderer)
	{
		FQuadraToolPreview Preview;
		Tool.GetPreview(Preview);
		RoadRenderer->SetPreview(Preview);
	}
	if (ZoneRenderer)
	{
		ZoneRenderer->SetShowUnzoned(ActiveTool == EQuadraTool::Zone || ActiveTool == EQuadraTool::Service);
	}
	if (Visuals)
	{
		Visuals->SetBuildView(ActiveTool != EQuadraTool::Select);
	}
}

void AQuadraPlayerController::SetActiveTool(EQuadraTool Tool)
{
	if (Tool == ActiveTool || Tools.Num() != QuadraToolCount)
	{
		return;
	}
	Tools[static_cast<int32>(ActiveTool)]->OnCancel();
	// Comprar terreno mostra o mapa dos terrenos; sair dela volta o chão normal.
	if (UQuadraCitySubsystem* CitySubsystem = City())
	{
		if (Tool == EQuadraTool::Land)
		{
			CitySubsystem->SetMapMode(EQuadraMap::Plots);
		}
		else if (ActiveTool == EQuadraTool::Land && CitySubsystem->GetMapMode() == EQuadraMap::Plots)
		{
			CitySubsystem->SetMapMode(EQuadraMap::None);
		}
	}
	ActiveTool = Tool;
	UE_LOG(LogCity, Log, TEXT("Ferramenta: %s"), *Tools[static_cast<int32>(Tool)]->GetName().ToString());
}

FText AQuadraPlayerController::GetToolStatus() const
{
	return Tools.Num() == QuadraToolCount ? Tools[static_cast<int32>(ActiveTool)]->GetStatus(Cursor) : FText::GetEmpty();
}

void AQuadraPlayerController::ChooseMenuItem(const FQuadraMenuItem& Item)
{
	UQuadraCitySubsystem* CitySubsystem = City();
	if (!CitySubsystem || !CitySubsystem->IsReady() || Tools.Num() != QuadraToolCount || IsBlockedByMenu())
	{
		return;
	}
	FQuadraTool& Tool = *Tools[static_cast<int32>(Item.Tool)];
	if (!Item.Toggle.IsEmpty())
	{
		// A curva (e o converter) só faz sentido com a estrada na mão: ligar o modo também pega a estrada.
		const bool bWasActive = ActiveTool == Item.Tool;
		SetActiveTool(Item.Tool);
		Tool.SetToggle(Item.Toggle, bWasActive ? !Tool.IsToggleOn(Item.Toggle) : true);
		return;
	}
	Tool.SelectType(Item.Type, CitySubsystem->GetSim());
	SetActiveTool(Item.Tool);
	const TArray<FQuadraMenuCategory>& Categories = CitySubsystem->GetPresentation().Menus.Categories;
	for (const FQuadraMenuCategory& Category : Categories)
	{
		const int32 Index = Category.Items.IndexOfByPredicate([&Item](const FQuadraMenuItem& Other) { return Other.Id == Item.Id && Other.Tool == Item.Tool && Other.Type == Item.Type; });
		if (Index != INDEX_NONE)
		{
			LastMenuItem.Add(Category.Id, Index);
			break;
		}
	}
}

bool AQuadraPlayerController::IsMenuItemLocked(const FQuadraMenuItem& Item) const
{
	const UQuadraCitySubsystem* CitySubsystem = City();
	if (!CitySubsystem || !CitySubsystem->IsReady() || Item.Type.IsEmpty())
	{
		return false;
	}
	const FCitySimulation& Sim = CitySubsystem->GetSim();
	if (Item.Tool == EQuadraTool::Road)
	{
		const int32 Type = Sim.GetData().Roads.FindType(Item.Type);
		return Type != INDEX_NONE && !Sim.IsUnlocked(EUnlockKind::Road, Type);
	}
	if (Item.Tool == EQuadraTool::Service)
	{
		const int32 Type = Sim.GetData().Services.FindType(Item.Type);
		return Type != INDEX_NONE && !Sim.IsUnlocked(EUnlockKind::Public, Type);
	}
	if (Item.Tool == EQuadraTool::Zone)
	{
		const int32 Type = Sim.GetData().Zones.FindType(Item.Type);
		return Type != INDEX_NONE && !Sim.IsUnlocked(EUnlockKind::Zone, Type);
	}
	return false;
}

void AQuadraPlayerController::ChooseBarSlot(int32 Slot)
{
	UQuadraCitySubsystem* CitySubsystem = City();
	if (!CitySubsystem || !CitySubsystem->IsReady() || Slot < 0)
	{
		return;
	}
	if (Slot < QuadraBarFixedSlots)
	{
		SetActiveTool(Slot == 0 ? EQuadraTool::Select : EQuadraTool::Demolish);
		BarRequestCategory = INDEX_NONE;
		++BarRequestSerial;
		return;
	}
	const TArray<FQuadraMenuCategory>& Categories = CitySubsystem->GetPresentation().Menus.Categories;
	const int32 CategoryIndex = Slot - QuadraBarFixedSlots;
	if (!Categories.IsValidIndex(CategoryIndex))
	{
		return;
	}
	const FQuadraMenuCategory& Category = Categories[CategoryIndex];
	auto Usable = [this, &Category](int32 i) { return Category.Items.IsValidIndex(i) && Category.Items[i].Toggle.IsEmpty() && !IsMenuItemLocked(Category.Items[i]); };
	int32 Pick = INDEX_NONE;
	if (const int32* Last = LastMenuItem.Find(Category.Id); Last && Usable(*Last))
	{
		Pick = *Last;
	}
	for (int32 i = 0; i < Category.Items.Num() && Pick == INDEX_NONE; ++i)
	{
		Pick = Usable(i) ? i : INDEX_NONE;
	}
	if (Pick != INDEX_NONE)
	{
		ChooseMenuItem(Category.Items[Pick]);
	}
	else
	{
		// Nada liberado nesta categoria ainda: o submenu abre para mostrar o marco que libera.
		CitySubsystem->PlaySound(EQuadraSound::Refused);
	}
	BarRequestCategory = CategoryIndex;
	++BarRequestSerial;
}

int32 AQuadraPlayerController::GetSelectedBuilding() const
{
	const int32 Select = static_cast<int32>(EQuadraTool::Select);
	return ActiveTool == EQuadraTool::Select && Tools.IsValidIndex(Select) ? Tools[Select]->GetSelectedBuilding() : INDEX_NONE;
}

FRoadEdgeId AQuadraPlayerController::GetSelectedRoad() const
{
	const int32 Select = static_cast<int32>(EQuadraTool::Select);
	return ActiveTool == EQuadraTool::Select && Tools.IsValidIndex(Select) ? Tools[Select]->GetSelectedRoad() : FRoadEdgeId();
}

void AQuadraPlayerController::ClearSelection()
{
	const int32 Select = static_cast<int32>(EQuadraTool::Select);
	if (Tools.IsValidIndex(Select))
	{
		Tools[Select]->ClearSelection();
	}
}

bool AQuadraPlayerController::IsMenuItemActive(const FQuadraMenuItem& Item) const
{
	const UQuadraCitySubsystem* CitySubsystem = City();
	if (!CitySubsystem || !CitySubsystem->IsReady() || Tools.Num() != QuadraToolCount || ActiveTool != Item.Tool)
	{
		return false;
	}
	const FQuadraTool& Tool = *Tools[static_cast<int32>(Item.Tool)];
	return Item.Toggle.IsEmpty() ? Tool.GetTypeId(CitySubsystem->GetSim()) == Item.Type : Tool.IsToggleOn(Item.Toggle);
}

UQuadraCitySubsystem* AQuadraPlayerController::City() const
{
	return GetWorld() ? GetWorld()->GetSubsystem<UQuadraCitySubsystem>() : nullptr;
}

AQuadraCameraPawn* AQuadraPlayerController::CameraPawn() const
{
	return Cast<AQuadraCameraPawn>(GetPawn());
}

void AQuadraPlayerController::OnConfirmPressed()
{
	if (IsBlockedByMenu())
	{
		return;
	}
	UE_LOG(LogCity, Verbose, TEXT("Confirmar apertado (ferramenta %d)"), static_cast<int32>(ActiveTool));
	UQuadraCitySubsystem* CitySubsystem = City();
	if (CitySubsystem && CitySubsystem->IsReady() && Tools.Num() == QuadraToolCount)
	{
		// Atualiza a ferramenta antes, para o clique valer para o que está na tela agora.
		Tools[static_cast<int32>(ActiveTool)]->Tick(Cursor, *CitySubsystem);
		Tools[static_cast<int32>(ActiveTool)]->OnPress(Cursor, *CitySubsystem);
	}
}

void AQuadraPlayerController::OnConfirmReleased()
{
	if (IsBlockedByMenu())
	{
		return;
	}
	UQuadraCitySubsystem* CitySubsystem = City();
	if (CitySubsystem && CitySubsystem->IsReady() && Tools.Num() == QuadraToolCount)
	{
		Tools[static_cast<int32>(ActiveTool)]->Tick(Cursor, *CitySubsystem);
		Tools[static_cast<int32>(ActiveTool)]->OnRelease(Cursor, *CitySubsystem);
	}
}

void AQuadraPlayerController::OnCancel()
{
	if (IsBlockedByMenu())
	{
		return;
	}
	// Primeiro cancela o que a ferramenta tem pela metade; sem nada pela metade, volta para Selecionar.
	if (Tools.Num() == QuadraToolCount && Tools[static_cast<int32>(ActiveTool)]->OnCancel())
	{
		return;
	}
	SetActiveTool(EQuadraTool::Select);
}

void AQuadraPlayerController::OnMenu()
{
	UQuadraCitySubsystem* CitySubsystem = City();
	if (!CitySubsystem || !CitySubsystem->IsReady())
	{
		return;
	}
	if (CitySubsystem->IsMenuOpen())
	{
		CitySubsystem->BackFromMenu();
		return;
	}
	// Esc é cancelar antes de ser menu: estrada pela metade, depois a ferramenta, depois o painel aberto.
	if (Tools.Num() == QuadraToolCount && Tools[static_cast<int32>(ActiveTool)]->OnCancel())
	{
		return;
	}
	if (ActiveTool != EQuadraTool::Select)
	{
		SetActiveTool(EQuadraTool::Select);
		return;
	}
	const AQuadraHUD* HudActor = Cast<AQuadraHUD>(GetHUD());
	if (const TSharedPtr<SQuadraHud> HudWidget = HudActor ? HudActor->GetHudWidget() : nullptr; HudWidget.IsValid() && HudWidget->CloseTop())
	{
		return;
	}
	CitySubsystem->OpenMenu(EQuadraMenu::Pause);
}

void AQuadraPlayerController::OnNextType()
{
	if (IsBlockedByMenu())
	{
		return;
	}
	if (Tools.Num() == QuadraToolCount)
	{
		Tools[static_cast<int32>(ActiveTool)]->OnToolKey(EQuadraAction::NextType);
	}
}

void AQuadraPlayerController::OnToggleCurve()
{
	if (IsBlockedByMenu())
	{
		return;
	}
	if (Tools.Num() == QuadraToolCount)
	{
		Tools[static_cast<int32>(ActiveTool)]->OnToolKey(EQuadraAction::ToggleCurve);
	}
}

void AQuadraPlayerController::OnZoomIn()
{
	if (IsBlockedByMenu())
	{
		return;
	}
	if (AQuadraCameraPawn* CamPawn = CameraPawn())
	{
		CamPawn->Zoom(1);
	}
}

void AQuadraPlayerController::OnZoomOut()
{
	if (IsBlockedByMenu())
	{
		return;
	}
	if (AQuadraCameraPawn* CamPawn = CameraPawn())
	{
		CamPawn->Zoom(-1);
	}
}

void AQuadraPlayerController::OnTogglePause()
{
	if (IsBlockedByMenu())
	{
		return;
	}
	if (UQuadraCitySubsystem* CitySubsystem = City())
	{
		CitySubsystem->TogglePause();
	}
}

void AQuadraPlayerController::OnSpeedUp()
{
	if (IsBlockedByMenu())
	{
		return;
	}
	if (UQuadraCitySubsystem* CitySubsystem = City())
	{
		CitySubsystem->ChangeSpeed(1);
	}
}

void AQuadraPlayerController::OnSpeedDown()
{
	if (IsBlockedByMenu())
	{
		return;
	}
	if (UQuadraCitySubsystem* CitySubsystem = City())
	{
		CitySubsystem->ChangeSpeed(-1);
	}
}

void AQuadraPlayerController::OnToggleOverlay()
{
	if (IsBlockedByMenu())
	{
		return;
	}
	if (UQuadraCitySubsystem* CitySubsystem = City())
	{
		CitySubsystem->SetOverlayVisible(!CitySubsystem->IsOverlayVisible());
	}
}

void AQuadraPlayerController::OnToggleBudget()
{
	if (IsBlockedByMenu())
	{
		return;
	}
	if (UQuadraCitySubsystem* CitySubsystem = City())
	{
		CitySubsystem->SetBudgetVisible(!CitySubsystem->IsBudgetVisible());
	}
}

void AQuadraPlayerController::OnToggleGraphics()
{
	if (IsBlockedByMenu())
	{
		return;
	}
	if (UQuadraCitySubsystem* CitySubsystem = City())
	{
		CitySubsystem->SetGraphicsPanelVisible(!CitySubsystem->IsGraphicsPanelVisible());
	}
}

void AQuadraPlayerController::OnPhotoUltra()
{
	if (!IsBlockedByMenu())
	{
		TakeUltraPhoto();
	}
}

void AQuadraPlayerController::TakeUltraPhoto()
{
	for (TActorIterator<AQuadraPhotoMode> It(GetWorld()); It; ++It)
	{
		It->Start();
	}
}

void AQuadraPlayerController::OnNextMap()
{
	if (IsBlockedByMenu())
	{
		return;
	}
	if (UQuadraCitySubsystem* CitySubsystem = City())
	{
		CitySubsystem->CycleMapMode();
	}
}
