#include "QuadraCitySubsystem.h"
#include "QuadraWorldPreview.h"
#include "CitySave.h"
#include "QuadraSimLog.h"
#include "QuadraTestRunner.h"
#include "QuadraAudio.h"
#include "QuadraFormat.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"

#define LOCTEXT_NAMESPACE "Quadra.Partida"
#include "GeneralProjectSettings.h"
#include "HAL/FileManager.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	bool IsValidSlot(const FString& Slot)
	{
		if (Slot.IsEmpty() || Slot.Len() > 40)
		{
			return false;
		}
		for (const TCHAR C : Slot)
		{
			if (!FChar::IsAlnum(C) && C != TEXT('-') && C != TEXT('_'))
			{
				return false;
			}
		}
		return true;
	}

	/** Roteiros de foto e testes de automação usam o padrão dos JSON, não gravam nada e não abrem menu. */
	bool UsesPlayerSettings()
	{
		return !AQuadraTestRunner::IsRequested() && !FApp::IsUnattended();
	}

	FString SlotPath(const FString& Slot)
	{
		return FPaths::Combine(UQuadraCitySubsystem::SaveDirectory(), Slot + TEXT(".quadra"));
	}
}

bool UQuadraCitySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UQuadraCitySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	FCityData Data;
	const bool bSimOk = FCityData::LoadFromDirectory(DataDirectory(), Data, DataErrors);
	const bool bPresentationOk = FQuadraPresentationConfig::LoadFromDirectory(DataDirectory(), Presentation, DataErrors)
		&& FQuadraUserSettings::LoadDefaults(DataDirectory(), UserDefaults, DataErrors);
	if (bSimOk && bPresentationOk)
	{
		CrossCheck(Data, Presentation, DataErrors);
	}
	if (DataErrors.Num() > 0)
	{
		for (const FString& Error : DataErrors)
		{
			UE_LOG(LogCity, Error, TEXT("%s"), *Error);
		}
		UE_LOG(LogCity, Error, TEXT("Dados inválidos em %s: a partida não começa até corrigir e rodar quadra.RecarregarDados."), *DataDirectory());
		return;
	}

	Sim = MakeUnique<FCitySimulation>();
	Sim->StartNew(Data);
	// Os roteiros de teste usam o padrão do graficos.json e não gravam a escolha de ninguém.
	Graphics.Init(Presentation.Graphics, !AQuadraTestRunner::IsRequested());
	bGraphicsReady = true;
	UserSettings = UserDefaults;
	if (UsesPlayerSettings())
	{
		UserSettings.LoadSaved();
		// O jogo abre no menu principal; os roteiros de teste vão direto para a cidade.
		OpenMenu(EQuadraMenu::Main);
	}
	ApplyLanguage();
}

void UQuadraCitySubsystem::ApplyLanguage()
{
	// Roteiro e teste automático rodam no idioma base, a não ser que o roteiro troque (cena idiomas).
	const FString Culture = UsesPlayerSettings() ? FQuadraUserSettings::ResolveLanguage(UserSettings.Language) : FString(TEXT("pt-BR"));
	SetLanguageForTest(Culture);
}

void UQuadraCitySubsystem::SetLanguageForTest(const FString& Culture)
{
	if (Culture == AppliedCulture && FInternationalization::Get().GetCurrentCulture()->GetName() == Culture)
	{
		return;
	}
	if (!FInternationalization::Get().SetCurrentCulture(Culture))
	{
		UE_LOG(LogCity, Warning, TEXT("Idioma %s não existe nesta instalação"), *Culture);
		return;
	}
	AppliedCulture = Culture;
	UE_LOG(LogCity, Log, TEXT("Idioma: %s"), *Culture);
	OnLanguageChanged.Broadcast();
}

void UQuadraCitySubsystem::SetUserSettings(const FQuadraUserSettings& Settings)
{
	const bool bLanguageChanged = Settings.Language != UserSettings.Language;
	UserSettings = Settings;
	ApplyMapColors();
	if (UsesPlayerSettings())
	{
		UserSettings.Save();
	}
	OnSettingsChanged.Broadcast();
	if (bLanguageChanged)
	{
		ApplyLanguage();
	}
}

void UQuadraCitySubsystem::ApplyMapColors()
{
	// Only the ramps that go from bad to good through red and green; the others are one colour getting stronger.
	FQuadraRamp* const Ramps[] = { &Presentation.Visual.ValueRamp, &Presentation.Visual.UtilityRamp, &Presentation.Visual.TrafficRamp };
	if (NormalRamps.Num() == 0)
	{
		for (const FQuadraRamp* Ramp : Ramps)
		{
			NormalRamps.Add(*Ramp);
		}
	}
	const FLinearColor Bad(FColor(0xD5, 0x5E, 0x00)), Good(FColor(0x00, 0x72, 0xB2)), Middle(FColor(0xF0, 0xE8, 0xD0));
	for (int32 i = 0; i < UE_ARRAY_COUNT(Ramps); ++i)
	{
		*Ramps[i] = NormalRamps[i];
		if (UserSettings.bColorBlind)
		{
			const bool bHighIsBad = i == 2;
			Ramps[i]->Low = (bHighIsBad ? Good : Bad).CopyWithNewOpacity(NormalRamps[i].Low.A);
			Ramps[i]->Mid = Middle.CopyWithNewOpacity(NormalRamps[i].Mid.A);
			Ramps[i]->High = (bHighIsBad ? Bad : Good).CopyWithNewOpacity(NormalRamps[i].High.A);
		}
	}
}

void UQuadraCitySubsystem::ResetUserSettings()
{
	SetUserSettings(UserDefaults);
}

FQuadraCameraConfig UQuadraCitySubsystem::GetCameraConfig() const
{
	return UserSettings.ApplyCamera(Presentation.Camera);
}

FQuadraInputConfig UQuadraCitySubsystem::GetInputConfig() const
{
	return UserSettings.ApplyInput(Presentation.Input);
}

void UQuadraCitySubsystem::OpenMenu(EQuadraMenu NewMenu)
{
	if (NewMenu == EQuadraMenu::None)
	{
		CloseMenu();
		return;
	}
	if (Menu == EQuadraMenu::None && Sim.IsValid())
	{
		SpeedBeforeMenu = Sim->GetClock().GetSpeedIndex();
		SetSpeedIndex(Sim->GetClock().FindPauseSpeed());
	}
	// Telas de segundo nível lembram de onde vieram.
	if (NewMenu == EQuadraMenu::Settings || NewMenu == EQuadraMenu::Load || NewMenu == EQuadraMenu::Save)
	{
		if (Menu == EQuadraMenu::Main || Menu == EQuadraMenu::Pause)
		{
			MenuReturn = Menu;
		}
	}
	Menu = NewMenu;
}

void UQuadraCitySubsystem::StartNewFromMenu()
{
	NewGame();
	bSessionStarted = true;
	CloseMenu();
}

bool UQuadraCitySubsystem::LoadFromMenu(const FString& Slot, FText& OutMessage)
{
	if (!LoadGame(Slot, OutMessage))
	{
		return false;
	}
	bSessionStarted = true;
	CloseMenu();
	return true;
}

bool UQuadraCitySubsystem::SaveFromMenu(const FString& Slot, FText& OutMessage)
{
	if (!Sim.IsValid())
	{
		OutMessage = LOCTEXT("SemPartida", "não há partida rodando");
		return false;
	}
	FCityClock& Clock = Sim->GetClock();
	const int32 MenuSpeed = Clock.GetSpeedIndex();
	if (SpeedBeforeMenu != INDEX_NONE)
	{
		Clock.SetSpeedIndex(SpeedBeforeMenu);
	}
	const bool bSaved = SaveGame(Slot, OutMessage);
	Clock.SetSpeedIndex(MenuSpeed);
	return bSaved;
}

void UQuadraCitySubsystem::CloseMenu()
{
	if (Menu != EQuadraMenu::None && Sim.IsValid() && SpeedBeforeMenu != INDEX_NONE)
	{
		SetSpeedIndex(SpeedBeforeMenu);
	}
	if (Menu == EQuadraMenu::Main)
	{
		bSessionStarted = true;
	}
	Menu = EQuadraMenu::None;
	MenuReturn = EQuadraMenu::None;
	SpeedBeforeMenu = INDEX_NONE;
}

void UQuadraCitySubsystem::BackFromMenu()
{
	if (Menu == EQuadraMenu::Settings || Menu == EQuadraMenu::Load || Menu == EQuadraMenu::Save)
	{
		Menu = MenuReturn != EQuadraMenu::None ? MenuReturn : EQuadraMenu::Pause;
		return;
	}
	if (Menu == EQuadraMenu::GameOver)
	{
		return;
	}
	// Da criação do mundo volta para onde veio (o menu principal ou a tela de fim de jogo).
	if (Menu == EQuadraMenu::NewWorld)
	{
		Menu = Sim.IsValid() && Sim->IsGameOver() ? EQuadraMenu::GameOver : EQuadraMenu::Main;
		return;
	}
	if (Menu == EQuadraMenu::Pause)
	{
		CloseMenu();
	}
}

void UQuadraCitySubsystem::NewGame()
{
	if (!Sim.IsValid())
	{
		return;
	}
	const FCityData Data = Sim->GetBaseData();
	// Cada cidade nova do menu tem um mapa novo; os roteiros de teste usam a semente fixa do geral.json.
	Sim->StartNewWithSeed(Data, FMath::Rand());
	++WorldSerial;
	// Partida nova começa na velocidade inicial do geral.json, não na de antes do menu.
	SpeedBeforeMenu = Sim->GetClock().GetSpeedIndex();
	UE_LOG(LogCity, Log, TEXT("Partida nova pelo menu"));
}

void UQuadraCitySubsystem::OpenWorldCreation()
{
	if (!Sim.IsValid())
	{
		return;
	}
	WorldDraft = FWorldOptions::Defaults(Sim->GetBaseData());
	WorldDraft.Seed = FMath::RandRange(1, 99999999);
	if (!WorldPreview.IsValid())
	{
		WorldPreview = MakeShared<FQuadraWorldPreview>();
	}
	OpenMenu(EQuadraMenu::NewWorld);
}

void UQuadraCitySubsystem::StartWorldFromDraft()
{
	NewWorld(WorldDraft);
	bSessionStarted = true;
	CloseMenu();
}

void UQuadraCitySubsystem::NewWorld(const FWorldOptions& Options)
{
	if (!Sim.IsValid())
	{
		return;
	}
	const FCityData Data = Sim->GetBaseData();
	Sim->StartNewWorld(Data, Options);
	++WorldSerial;
	SpeedBeforeMenu = Sim->GetClock().GetSpeedIndex();
	UE_LOG(LogCity, Log, TEXT("Mundo novo: %s, semente %d, dificuldade %s%s"), *Options.CityName, Options.Seed, *Options.Difficulty.Id,
		Options.Sandbox.bEnabled ? TEXT(", sandbox") : TEXT(""));
}

TArray<FQuadraSaveInfo> UQuadraCitySubsystem::ListSaves() const
{
	TArray<FQuadraSaveInfo> Out;
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *FPaths::Combine(SaveDirectory(), TEXT("*.quadra")), true, false);
	for (const FString& File : Files)
	{
		FQuadraSaveInfo Info;
		Info.Slot = FPaths::GetBaseFilename(File);
		const FString Path = SlotPath(Info.Slot);
		Info.Modified = IFileManager::Get().GetTimeStamp(*Path);
		TArray<uint8> Bytes;
		QuadraSave::FSummary Summary;
		FText Error;
		Info.bReadable = FFileHelper::LoadFileToArray(Bytes, *Path) && QuadraSave::ReadSummary(Bytes, Summary, Error);
		if (Info.bReadable && Sim.IsValid())
		{
			Info.GameVersion = Summary.Header.GameVersion;
			Info.Money = Summary.Money;
			Info.CityDate = QuadraFormat::ShortDate(Sim->GetData().General.StartDate + FTimespan::FromDays(static_cast<double>(Summary.DayIndex)));
		}
		Out.Add(Info);
	}
	// O mais recente em cima.
	Out.Sort([](const FQuadraSaveInfo& A, const FQuadraSaveInfo& B) { return A.Modified > B.Modified; });
	return Out;
}

bool UQuadraCitySubsystem::DeleteSave(const FString& Slot, FText& OutMessage)
{
	if (!IsValidSlot(Slot))
	{
		OutMessage = FText::Format(LOCTEXT("NomeInvalidoCurto", "nome de save inválido \"{0}\""), FText::AsCultureInvariant(Slot));
		return false;
	}
	if (!IFileManager::Get().Delete(*SlotPath(Slot)))
	{
		OutMessage = FText::Format(LOCTEXT("NaoApagou", "não consegui apagar {0}"), FText::AsCultureInvariant(Slot));
		return false;
	}
	OutMessage = FText::Format(LOCTEXT("Apagado", "{0} apagado"), FText::AsCultureInvariant(Slot));
	return true;
}

void UQuadraCitySubsystem::RegisterAudio(AQuadraAudio* InAudio)
{
	Audio = InAudio;
}

AQuadraAudio* UQuadraCitySubsystem::GetAudio() const
{
	return Audio.Get();
}

void UQuadraCitySubsystem::PlaySound(EQuadraSound Sound) const
{
	if (Audio.IsValid())
	{
		Audio->Play(Sound);
	}
}

void UQuadraCitySubsystem::Deinitialize()
{
	Sim.Reset();
	Super::Deinitialize();
}

TStatId UQuadraCitySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UQuadraCitySubsystem, STATGROUP_Tickables);
}

void UQuadraCitySubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!Sim.IsValid())
	{
		return;
	}
	// Prévia da criação do mundo: pede de novo a cada quadro (só gera quando o rascunho muda o mapa).
	if (WorldPreview.IsValid() && Menu == EQuadraMenu::NewWorld)
	{
		WorldPreview->Request(Sim->GetBaseData(), WorldDraft);
	}
	if (WorldPreview.IsValid())
	{
		WorldPreview->Tick();
	}

	const double Start = FPlatformTime::Seconds();
	StepsLastFrame = Sim->Advance(DeltaTime);
	// Salvamento automático: só com o tempo andando, fora de menu e nunca em roteiro ou teste.
	if (UsesPlayerSettings() && UserSettings.AutosaveMinutes > 0 && StepsLastFrame > 0 && !IsMenuOpen() && !Sim->IsGameOver())
	{
		AutosaveSeconds += DeltaTime;
		if (AutosaveSeconds >= UserSettings.AutosaveMinutes * 60.0)
		{
			AutosaveSeconds = 0.0;
			Autosave();
		}
	}
	// O governo caiu: o tempo para e a tela de fim de jogo abre (carregar e configurações voltam para ela).
	if (Sim->IsGameOver() && Menu != EQuadraMenu::GameOver && Menu != EQuadraMenu::Load && Menu != EQuadraMenu::Settings && Menu != EQuadraMenu::Main)
	{
		OpenMenu(EQuadraMenu::GameOver);
	}
	if (Sim->GetClock().IsLagging())
	{
		LastLagSeconds = FPlatformTime::Seconds();
	}
	const double Ms = (FPlatformTime::Seconds() - Start) * 1000.0;
	SimMsSmoothed = FMath::Lerp(SimMsSmoothed, Ms, 0.1);

	RateWindowSeconds += DeltaTime;
	RateWindowSteps += StepsLastFrame;
	if (RateWindowSeconds >= 1.0)
	{
		StepsPerSecond = RateWindowSteps / RateWindowSeconds;
		RateWindowSeconds = 0.0;
		RateWindowSteps = 0;
	}
}

double UQuadraCitySubsystem::GetTargetStepsPerSecond() const
{
	if (!Sim.IsValid() || Sim->GetClock().GetStepSeconds() <= 0.0)
	{
		return 0.0;
	}
	return Sim->GetClock().GetMultiplier() / Sim->GetClock().GetStepSeconds();
}

void UQuadraCitySubsystem::Enqueue(TUniquePtr<FCityCommand> Command)
{
	if (Sim.IsValid())
	{
		Sim->Enqueue(MoveTemp(Command));
	}
}

void UQuadraCitySubsystem::SetSpeedIndex(int32 Index)
{
	if (!Sim.IsValid())
	{
		return;
	}
	FCityClock& Clock = Sim->GetClock();
	Clock.SetSpeedIndex(Index);
	UE_LOG(LogCity, Log, TEXT("Velocidade: %s"), *Clock.GetSpeed(Clock.GetSpeedIndex()).Id);
}

void UQuadraCitySubsystem::TogglePause()
{
	if (!Sim.IsValid())
	{
		return;
	}
	FCityClock& Clock = Sim->GetClock();
	if (Clock.IsPaused())
	{
		// Volta para a velocidade de antes da pausa; se ela sumiu numa recarga, para a inicial.
		const bool bLastValid = LastRunningSpeed >= 0 && LastRunningSpeed < Clock.GetSpeedCount() && Clock.GetSpeed(LastRunningSpeed).Multiplier > 0.0;
		SetSpeedIndex(bLastValid ? LastRunningSpeed : Sim->GetData().General.InitialSpeedIndex);
	}
	else
	{
		LastRunningSpeed = Clock.GetSpeedIndex();
		SetSpeedIndex(Clock.FindPauseSpeed());
	}
}

void UQuadraCitySubsystem::ChangeSpeed(int32 Delta)
{
	if (!Sim.IsValid())
	{
		return;
	}
	const FCityClock& Clock = Sim->GetClock();
	SetSpeedIndex(FMath::Clamp(Clock.GetSpeedIndex() + Delta, 0, Clock.GetSpeedCount() - 1));
}

void UQuadraCitySubsystem::Autosave()
{
	TArray<FDateTime> Stamps;
	for (int32 i = 1; i <= UserSettings.AutosaveSlots; ++i)
	{
		const FString Path = SlotPath(FQuadraUserSettings::AutosaveSlot(i));
		Stamps.Add(FPaths::FileExists(Path) ? IFileManager::Get().GetTimeStamp(*Path) : FDateTime::MinValue());
	}
	const FString Slot = FQuadraUserSettings::AutosaveSlot(FQuadraUserSettings::PickAutosave(Stamps) + 1);
	FText Message;
	if (SaveGame(Slot, Message))
	{
		LastAutosaveTime = FPlatformTime::Seconds();
		UE_LOG(LogCity, Display, TEXT("Salvamento automático em %s"), *Slot);
	}
	else
	{
		UE_LOG(LogCity, Warning, TEXT("Salvamento automático falhou: %s"), *Message.ToString());
	}
}

bool UQuadraCitySubsystem::SaveGame(const FString& Slot, FText& OutMessage)
{
	if (!Sim.IsValid())
	{
		OutMessage = LOCTEXT("SemPartida", "não há partida rodando");
		return false;
	}
	if (!IsValidSlot(Slot))
	{
		OutMessage = FText::Format(LOCTEXT("NomeInvalido", "nome de save inválido \"{0}\" (use letras, números, - e _)"), FText::AsCultureInvariant(Slot));
		return false;
	}
	IFileManager::Get().MakeDirectory(*SaveDirectory(), true);
	// P1: o dia sem fase pendente antes de gravar (no máximo dois passos, 0,1 s de jogo).
	Sim->SettleDay();
	FText Error;
	if (!QuadraSave::SaveToFile(*Sim, GameVersion(), SlotPath(Slot), Error))
	{
		OutMessage = Error;
		return false;
	}
	OutMessage = FText::Format(LOCTEXT("SalvoEm", "salvo em {0}"), FText::AsCultureInvariant(SlotPath(Slot)));
	return true;
}

bool UQuadraCitySubsystem::LoadGame(const FString& Slot, FText& OutMessage)
{
	if (!Sim.IsValid())
	{
		OutMessage = LOCTEXT("SemPartida", "não há partida rodando");
		return false;
	}
	if (!IsValidSlot(Slot))
	{
		OutMessage = FText::Format(LOCTEXT("NomeInvalidoCurto", "nome de save inválido \"{0}\""), FText::AsCultureInvariant(Slot));
		return false;
	}
	FText Error;
	if (!QuadraSave::LoadFromFile(*Sim, SlotPath(Slot), Error))
	{
		OutMessage = Error;
		return false;
	}
	OutMessage = FText::Format(LOCTEXT("CarregadoDe", "carregado de {0}"), FText::AsCultureInvariant(SlotPath(Slot)));
	++WorldSerial;
	return true;
}

bool UQuadraCitySubsystem::ReloadData(FString& OutMessage)
{
	TArray<FString> Errors;
	FCityData Data;
	FQuadraPresentationConfig NewPresentation;
	const bool bSimOk = FCityData::LoadFromDirectory(DataDirectory(), Data, Errors);
	FQuadraUserSettings NewDefaults;
	const bool bPresentationOk = FQuadraPresentationConfig::LoadFromDirectory(DataDirectory(), NewPresentation, Errors)
		&& FQuadraUserSettings::LoadDefaults(DataDirectory(), NewDefaults, Errors);
	if (bSimOk && bPresentationOk)
	{
		CrossCheck(Data, NewPresentation, Errors);
	}
	if (Errors.Num() > 0)
	{
		for (const FString& Error : Errors)
		{
			UE_LOG(LogCity, Error, TEXT("%s"), *Error);
		}
		OutMessage = FString::Printf(TEXT("%d erro(s) nos dados; nada mudou"), Errors.Num());
		if (!Sim.IsValid())
		{
			DataErrors = Errors;
		}
		return false;
	}

	Presentation = MoveTemp(NewPresentation);
	NormalRamps.Reset();
	DataErrors.Reset();
	// O que o jogador gravou continua valendo por cima do padrão novo.
	UserDefaults = NewDefaults;
	UserSettings = UserDefaults;
	if (UsesPlayerSettings())
	{
		UserSettings.LoadSaved();
	}
	if (bGraphicsReady)
	{
		Graphics.SetConfig(Presentation.Graphics);
	}
	else
	{
		Graphics.Init(Presentation.Graphics, !AQuadraTestRunner::IsRequested());
		bGraphicsReady = true;
	}
	if (Sim.IsValid())
	{
		Sim->ReplaceData(Data);
		OutMessage = TEXT("dados recarregados, partida mantida");
	}
	else
	{
		Sim = MakeUnique<FCitySimulation>();
		Sim->StartNew(Data);
		OutMessage = TEXT("dados carregados, partida nova");
	}
	OnDataReloaded.Broadcast();
	return true;
}

FString UQuadraCitySubsystem::DumpState(bool bToFile, FString& OutPath) const
{
	FString Text;
	if (!Sim.IsValid())
	{
		return TEXT("{}");
	}
	FJsonSerializer::Serialize(Sim->DumpState(), TJsonWriterFactory<>::Create(&Text));
	if (bToFile)
	{
		OutPath = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("QuadraDebug"),
			FString::Printf(TEXT("estado-passo-%lld.json"), Sim->GetClock().GetStepIndex())));
		FFileHelper::SaveStringToFile(Text, *OutPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}
	return Text;
}

void UQuadraCitySubsystem::CrossCheck(const FCityData& Data, const FQuadraPresentationConfig& InPresentation, TArray<FString>& OutErrors)
{
	for (const FQuadraMenuCategory& Category : InPresentation.Menus.Categories)
	{
		for (const FQuadraMenuItem& Item : Category.Items)
		{
			if (Item.Type.IsEmpty())
			{
				continue;
			}
			const bool bFound = Item.Tool == EQuadraTool::Road ? Data.Roads.FindType(Item.Type) != INDEX_NONE
				: Item.Tool == EQuadraTool::Zone ? (Item.Type == TEXT("apagar") || Data.Zones.FindType(Item.Type) != INDEX_NONE)
				: Item.Tool == EQuadraTool::Land ? Item.Type == TEXT("comprar")
				: Item.Tool == EQuadraTool::Control ? FindNodeControl(Item.Type) != INDEX_NONE
				: Item.Tool == EQuadraTool::District ? FindDistrictLayout(Item.Type) != INDEX_NONE
				: Data.Services.FindType(Item.Type) != INDEX_NONE;
			if (!bFound)
			{
				OutErrors.Add(FString::Printf(TEXT("menus.json: %s.%s: o tipo \"%s\" não existe nos dados da ferramenta %s"),
					*Category.Id, *Item.Id, *Item.Type, QuadraToolId(Item.Tool)));
			}
		}
	}
	for (const FRoadType& Type : Data.Roads.Types)
	{
		if (!InPresentation.Visual.RoadColors.Contains(Type.Id))
		{
			OutErrors.Add(FString::Printf(TEXT("visual.json: estradas.tipos: falta a cor do tipo \"%s\" do estradas.json"), *Type.Id));
		}
	}
	for (const TPair<FString, FLinearColor>& Pair : InPresentation.Visual.RoadColors)
	{
		if (Data.Roads.FindType(Pair.Key) == INDEX_NONE)
		{
			OutErrors.Add(FString::Printf(TEXT("visual.json: estradas.tipos.%s: esse tipo não existe no estradas.json"), *Pair.Key));
		}
	}
	for (const FZoneType& Type : Data.Zones.Types)
	{
		if (!InPresentation.Visual.ZoneCellColors.Contains(Type.Id))
		{
			OutErrors.Add(FString::Printf(TEXT("visual.json: zonas.tipos: faltam as cores da zona \"%s\" do zonas.json"), *Type.Id));
		}
	}
	for (const TPair<FString, FLinearColor>& Pair : InPresentation.Visual.ZoneCellColors)
	{
		if (Data.Zones.FindType(Pair.Key) == INDEX_NONE)
		{
			OutErrors.Add(FString::Printf(TEXT("visual.json: zonas.tipos.%s: essa zona não existe no zonas.json"), *Pair.Key));
		}
	}
	for (const FPublicBuildingType& Type : Data.Services.Types)
	{
		if (!InPresentation.Visual.ServiceColors.Contains(Type.Id))
		{
			OutErrors.Add(FString::Printf(TEXT("visual.json: servicos.tipos: falta a cor do prédio \"%s\" do utilidades.json ou do servicos.json"), *Type.Id));
		}
	}
	for (const TPair<FString, FLinearColor>& Pair : InPresentation.Visual.ServiceColors)
	{
		if (Data.Services.FindType(Pair.Key) == INDEX_NONE)
		{
			OutErrors.Add(FString::Printf(TEXT("visual.json: servicos.tipos.%s: esse prédio não existe no utilidades.json nem no servicos.json"), *Pair.Key));
		}
	}
	for (const FBuildingType& Type : Data.Buildings.Types)
	{
		if (!InPresentation.Visual.BuildingStyles.Contains(Type.Id))
		{
			OutErrors.Add(FString::Printf(TEXT("visual.json: formas.estilos: falta o estilo do prédio \"%s\" do predios.json"), *Type.Id));
		}
	}
	for (const FBuildingType& Type : Data.Buildings.Types)
	{
		if (!InPresentation.Assets.Buildings.Contains(Type.Id))
		{
			OutErrors.Add(FString::Printf(TEXT("assets.json: predios: falta a vaga do prédio \"%s\" do predios.json"), *Type.Id));
		}
	}
	for (const TPair<FString, FQuadraAssetSlot>& Pair : InPresentation.Assets.Buildings)
	{
		if (!Data.Buildings.Types.ContainsByPredicate([&Pair](const FBuildingType& Type) { return Type.Id == Pair.Key; }))
		{
			OutErrors.Add(FString::Printf(TEXT("assets.json: predios.%s: esse prédio não existe no predios.json"), *Pair.Key));
		}
	}
	for (const TPair<FString, FString>& Pair : InPresentation.Visual.BuildingStyles)
	{
		if (!Data.Buildings.Types.ContainsByPredicate([&Pair](const FBuildingType& Type) { return Type.Id == Pair.Key; }))
		{
			OutErrors.Add(FString::Printf(TEXT("visual.json: formas.estilos.%s: esse prédio não existe no predios.json"), *Pair.Key));
		}
	}
	for (const TPair<FString, TArray<FLinearColor>>& Pair : InPresentation.Visual.WallPalettes)
	{
		if (Data.Zones.FindType(Pair.Key) == INDEX_NONE)
		{
			OutErrors.Add(FString::Printf(TEXT("visual.json: formas.paredes.%s: essa zona não existe no zonas.json"), *Pair.Key));
		}
	}
}

FString UQuadraCitySubsystem::DataDirectory()
{
	return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")));
}

FString UQuadraCitySubsystem::SaveDirectory()
{
	return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames")));
}

FString UQuadraCitySubsystem::GameVersion()
{
	return GetDefault<UGeneralProjectSettings>()->ProjectVersion;
}

double UQuadraCitySubsystem::GroundM(const FVector2D& PointM) const
{
	return Sim ? Sim->GetTerrain().SurfaceAt(PointM) : 0.0;
}

bool UQuadraCitySubsystem::TraceGround(const FVector& OriginUU, const FVector& DirectionUU, FVector& OutHitUU) const
{
	// Mais longe que isto o raio passa por cima da borda do mapa e não acha nada útil.
	constexpr double MaxTraceM = 40000.0;
	const FTerrain* Terrain = Sim ? &Sim->GetTerrain() : nullptr;
	if (!Terrain || !Terrain->IsReady() || Terrain->IsFlat())
	{
		if (DirectionUU.Z > -KINDA_SMALL_NUMBER)
		{
			return false;
		}
		OutHitUU = OriginUU + DirectionUU * (-OriginUU.Z / DirectionUU.Z);
		return true;
	}
	FVector HitM;
	if (!Terrain->Raycast(OriginUU / QuadraUnitsPerMeter, DirectionUU, MaxTraceM, HitM))
	{
		return false;
	}
	OutHitUU = HitM * QuadraUnitsPerMeter;
	return true;
}

const FRoadProfile* UQuadraCitySubsystem::GetRoadProfile(FRoadEdgeId EdgeId) const
{
	if (!Sim)
	{
		return nullptr;
	}
	const FRoadGraph& Roads = Sim->GetRoads();
	const FTerrain& Terrain = Sim->GetTerrain();
	if (Roads.GetVersion() != ProfileRoadVersion || Terrain.GetVersion() != ProfileTerrainVersion)
	{
		ProfileCache.Reset();
		ProfileRoadVersion = Roads.GetVersion();
		ProfileTerrainVersion = Terrain.GetVersion();
	}
	if (const FRoadProfile* Found = ProfileCache.Find(EdgeId))
	{
		return Found;
	}
	if (!Roads.IsAlive(EdgeId))
	{
		return nullptr;
	}
	const FRoadEdge& Edge = Roads.GetEdge(EdgeId);
	const FRoadsConfig& Config = Sim->GetData().Roads;
	if (!Config.Types.IsValidIndex(Edge.Type))
	{
		return nullptr;
	}
	return &ProfileCache.Add(EdgeId, FRoadProfile::Build(Edge.Points, Terrain, Config.Rules, Config.Types[Edge.Type]));
}

#undef LOCTEXT_NAMESPACE
