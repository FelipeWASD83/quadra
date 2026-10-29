#include "QuadraGraphics.h"
#include "DataReader.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

#if QUADRA_COM_NVIDIA
#include "DLSSLibrary.h"
#include "StreamlineLibrary.h"
#include "StreamlineLibraryDLSSG.h"
#include "StreamlineLibraryReflex.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogQuadraGraphics, Log, All);

namespace
{
	const TCHAR* LevelNames[] = { TEXT("Baixa"), TEXT("Média"), TEXT("Alta"), TEXT("Épica"), TEXT("Cinemática") };
	constexpr int32 QualityLevelCount = UE_ARRAY_COUNT(LevelNames);
	/** A janela, quando não é tela cheia, ocupa esta fração da tela. */
	constexpr float WindowedShare = 0.75f;

	template <typename TEnum>
	TEnum Cycle(TEnum Value, int32 Delta)
	{
		const int32 Count = static_cast<int32>(TEnum::Count);
		return static_cast<TEnum>(((static_cast<int32>(Value) + Delta) % Count + Count) % Count);
	}

	void SetCVar(const TCHAR* Name, int32 Value)
	{
		if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			CVar->Set(Value, ECVF_SetByGameSetting);
		}
	}

	void SetCVar(const TCHAR* Name, float Value)
	{
		if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			CVar->Set(Value, ECVF_SetByGameSetting);
		}
	}

	FString CVarText(const TCHAR* Name)
	{
		const IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(Name);
		return CVar ? CVar->GetString() : FString(TEXT("-"));
	}

#if QUADRA_COM_NVIDIA
	EStreamlineDLSSGMode ToStreamline(EQuadraFrameGen Mode)
	{
		switch (Mode)
		{
		case EQuadraFrameGen::Dynamic: return EStreamlineDLSSGMode::OnDynamic;
		case EQuadraFrameGen::X2: return EStreamlineDLSSGMode::On2X;
		case EQuadraFrameGen::X3: return EStreamlineDLSSGMode::On3X;
		case EQuadraFrameGen::X4: return EStreamlineDLSSGMode::On4X;
		case EQuadraFrameGen::X5: return EStreamlineDLSSGMode::On5X;
		case EQuadraFrameGen::X6: return EStreamlineDLSSGMode::On6X;
		default: return EStreamlineDLSSGMode::Off;
		}
	}

	FString ReasonOf(UDLSSSupport Support)
	{
		switch (Support)
		{
		case UDLSSSupport::Supported: return FString();
		case UDLSSSupport::NotSupportedIncompatibleHardware: return TEXT("precisa de placa NVIDIA RTX");
		case UDLSSSupport::NotSupportedDriverOutOfDate: return TEXT("driver de vídeo desatualizado");
		case UDLSSSupport::NotSupportedOperatingSystemOutOfDate: return TEXT("Windows desatualizado");
		case UDLSSSupport::NotSupportedIncompatibleAPICaptureToolActive: return TEXT("desligado por ferramenta de captura (RenderDoc)");
		default: return TEXT("não funciona nesta máquina");
		}
	}

	FString ReasonOf(EStreamlineFeatureSupport Support, const TCHAR* Hardware)
	{
		switch (Support)
		{
		case EStreamlineFeatureSupport::Supported: return FString();
		case EStreamlineFeatureSupport::NotSupportedIncompatibleHardware: return Hardware;
		case EStreamlineFeatureSupport::NotSupportedDriverOutOfDate: return TEXT("driver de vídeo desatualizado");
		case EStreamlineFeatureSupport::NotSupportedOperatingSystemOutOfDate: return TEXT("Windows desatualizado");
		case EStreamlineFeatureSupport::NotSupportedHardewareSchedulingDisabled: return TEXT("ligue o agendamento de GPU acelerado por hardware nas configurações de vídeo do Windows");
		case EStreamlineFeatureSupport::NotSupportedByRHI: return TEXT("precisa de DirectX 12");
		case EStreamlineFeatureSupport::NotSupportedIncompatibleAPICaptureToolActive: return TEXT("desligado por ferramenta de captura (RenderDoc)");
		default: return TEXT("não funciona nesta máquina");
		}
	}
#endif
}

FString FQuadraGraphics::SavePath()
{
	return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("QuadraGraficos.json")));
}

bool FQuadraGraphics::ControlsWindow() const
{
	return bPersist && !FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen"));
}

FIntPoint FQuadraGraphics::TargetResolution(const FIntPoint& Desktop) const
{
	const FIntPoint Chosen = Settings.ScreenResolution;
	const bool bValid = Chosen.X > 0 && Chosen.Y > 0 && Chosen.X <= Desktop.X && Chosen.Y <= Desktop.Y;
	switch (Settings.Window)
	{
	case EQuadraWindowMode::Fullscreen:
		return bValid ? Chosen : Desktop;
	case EQuadraWindowMode::Windowed:
		return bValid ? Chosen : FIntPoint(FMath::RoundToInt32(Desktop.X * WindowedShare), FMath::RoundToInt32(Desktop.Y * WindowedShare));
	default:
		return Desktop;
	}
}

void FQuadraGraphics::QuerySupport()
{
	Resolutions.Reset();
	TArray<FIntPoint> Found;
	if (UKismetSystemLibrary::GetSupportedFullscreenResolutions(Found))
	{
		for (const FIntPoint& Res : Found)
		{
			Resolutions.AddUnique(Res);
		}
	}
	if (const UGameUserSettings* User = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		Resolutions.AddUnique(User->GetDesktopResolution());
	}
	Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });

	const FString NoPlugins = TEXT("plugins da NVIDIA não instalados (veja o README)");
	bDLSSSupported = false;
	bReflexSupported = false;
	FMemory::Memzero(FrameGenSupported);
	FrameGenSupported[static_cast<int32>(EQuadraFrameGen::Off)] = true;
	DLSSReason = NoPlugins;
	FrameGenReason = NoPlugins;
	ReflexReason = NoPlugins;
#if QUADRA_COM_NVIDIA
	const UDLSSSupport DLSS = UDLSSLibrary::QueryDLSSSupport();
	bDLSSSupported = DLSS == UDLSSSupport::Supported;
	DLSSReason = ReasonOf(DLSS);

	const EStreamlineFeatureSupport Reflex = UStreamlineLibraryReflex::QueryReflexSupport();
	bReflexSupported = Reflex == EStreamlineFeatureSupport::Supported;
	ReflexReason = ReasonOf(Reflex, TEXT("precisa de placa NVIDIA"));

	const EStreamlineFeatureSupport FrameGen = UStreamlineLibraryDLSSG::QueryDLSSGSupport();
	FrameGenReason = ReasonOf(FrameGen, TEXT("precisa de RTX série 40 ou 50"));
	if (FrameGen == EStreamlineFeatureSupport::Supported)
	{
		for (int32 Mode = 1; Mode < static_cast<int32>(EQuadraFrameGen::Count); ++Mode)
		{
			FrameGenSupported[Mode] = UStreamlineLibraryDLSSG::IsDLSSGModeSupported(ToStreamline(static_cast<EQuadraFrameGen>(Mode)));
		}
	}
	UE_LOG(LogQuadraGraphics, Log, TEXT("NVIDIA: DLSS %s, geração de quadros %s, Reflex %s"),
		bDLSSSupported ? TEXT("sim") : *DLSSReason, FrameGenReason.IsEmpty() ? TEXT("sim") : *FrameGenReason, bReflexSupported ? TEXT("sim") : *ReflexReason);
#else
	UE_LOG(LogQuadraGraphics, Log, TEXT("Compilado sem os plugins da NVIDIA: só TSR"));
#endif
}

void FQuadraGraphics::Init(const FQuadraGraphicsConfig& InConfig, bool bInPersist)
{
	Config = InConfig;
	bPersist = bInPersist;
	Settings = Config.Defaults;
	QuerySupport();
	if (bPersist && FPaths::FileExists(SavePath()))
	{
		// Arquivo salvo com erro (editado à mão, versão velha) cai para o padrão sem travar o jogo.
		TArray<FString> Errors;
		FDataReader R(TEXT("QuadraGraficos.json"), Errors);
		const TSharedPtr<FJsonObject> Root = R.ParseFile(SavePath());
		FQuadraGraphicsSettings Loaded = Config.Defaults;
		if (Root.IsValid())
		{
			Config.ReadSettings(R, Root, FString(), Loaded, false);
		}
		if (Errors.Num() == 0 && Root.IsValid())
		{
			Settings = Loaded;
		}
		else
		{
			UE_LOG(LogQuadraGraphics, Warning, TEXT("Gráficos salvos com erro, usando o padrão: %s"), *FString::Join(Errors, TEXT(" | ")));
		}
	}
	Sanitize();
	Apply();
}

void FQuadraGraphics::SetConfig(const FQuadraGraphicsConfig& InConfig)
{
	const FString ScaleId = Config.Scales.IsValidIndex(Settings.Scale) ? Config.Scales[Settings.Scale].Id : FString();
	Config = InConfig;
	const int32 Found = Config.Scales.IndexOfByPredicate([&ScaleId](const FQuadraScaleOption& Scale) { return Scale.Id == ScaleId; });
	Settings.Scale = Found != INDEX_NONE ? Found : Config.Defaults.Scale;
	if (!Config.FrameLimits.Contains(Settings.FrameLimit))
	{
		Settings.FrameLimit = Config.Defaults.FrameLimit;
	}
	Sanitize();
	Apply();
}

void FQuadraGraphics::Sanitize()
{
	// O padrão do JSON pede DLSS; em máquina sem ele, TSR. A escolha gravada não muda, só o que vale agora.
	if (Settings.AntiAliasing == EQuadraAntiAliasing::DLSS && !IsDLSSAvailable())
	{
		Settings.AntiAliasing = EQuadraAntiAliasing::TSR;
	}
	if (!IsFrameGenModeAvailable(Settings.FrameGen))
	{
		Settings.FrameGen = EQuadraFrameGen::Off;
	}
	if (!IsReflexAvailable())
	{
		Settings.Reflex = EQuadraReflex::Off;
	}
	else if (Settings.FrameGen != EQuadraFrameGen::Off && Settings.Reflex == EQuadraReflex::Off)
	{
		Settings.Reflex = EQuadraReflex::On;
	}
	Settings.Scale = FMath::Clamp(Settings.Scale, 0, FMath::Max(0, Config.Scales.Num() - 1));
}

bool FQuadraGraphics::IsDLSSAvailable() const
{
	return bDLSSSupported;
}

bool FQuadraGraphics::IsFrameGenModeAvailable(EQuadraFrameGen Mode) const
{
	return FrameGenSupported[static_cast<int32>(Mode)];
}

bool FQuadraGraphics::IsReflexAvailable() const
{
	return bReflexSupported;
}

double FQuadraGraphics::EffectivePercent() const
{
	if (Settings.AntiAliasing == EQuadraAntiAliasing::Off || !Config.Scales.IsValidIndex(Settings.Scale))
	{
		return 100.0;
	}
	return Config.Scales[Settings.Scale].Percent;
}

void FQuadraGraphics::Apply()
{
	UGameUserSettings* User = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (!User)
	{
		return;
	}
	User->SetShadowQuality(Settings.Shadows);
	User->SetPostProcessingQuality(Settings.PostProcess);
	User->SetTextureQuality(Settings.Textures);
	User->SetVisualEffectQuality(Settings.Effects);
	// O resto dos grupos acompanha a qualidade geral.
	User->SetViewDistanceQuality(Settings.Quality);
	User->SetAntiAliasingQuality(Settings.Quality);
	User->SetFoliageQuality(Settings.Quality);
	User->SetShadingQuality(Settings.Quality);
	User->SetGlobalIlluminationQuality(Settings.Quality);
	User->SetReflectionQuality(Settings.Quality);
	User->SetResolutionScaleValueEx(static_cast<float>(EffectivePercent()));
	User->SetVSyncEnabled(Settings.bVSync);
	User->SetFrameRateLimit(static_cast<float>(Settings.FrameLimit));
	// Nos roteiros escondidos a janela e a resolução são do -RenderOffscreen e do -ForceRes;
	// aplicar a resolução guardada da Unreal por cima muda o tamanho da foto.
	if (ControlsWindow())
	{
		static const EWindowMode::Type Modes[] = { EWindowMode::WindowedFullscreen, EWindowMode::Fullscreen, EWindowMode::Windowed };
		User->SetFullscreenMode(Modes[static_cast<int32>(Settings.Window)]);
		User->SetScreenResolution(TargetResolution(User->GetDesktopResolution()));
		User->ApplyResolutionSettings(false);
	}
	User->ApplyNonResolutionSettings();
	if (bPersist)
	{
		User->SaveSettings();
	}

	SetCVar(TEXT("r.AntiAliasingMethod"), Settings.AntiAliasing == EQuadraAntiAliasing::Off ? 0 : 4);
	SetCVar(TEXT("r.ScreenPercentage"), static_cast<float>(EffectivePercent()));
	// Prioridade de configuração do jogo: o grupo de pós-processamento da qualidade não religa por cima.
	SetCVar(TEXT("r.MotionBlurQuality"), Settings.bMotionBlur ? 4 : 0);
#if QUADRA_COM_NVIDIA
	if (bDLSSSupported)
	{
		UDLSSLibrary::EnableDLSS(Settings.AntiAliasing == EQuadraAntiAliasing::DLSS);
	}
	if (bReflexSupported)
	{
		static const EStreamlineReflexMode ReflexModes[] = { EStreamlineReflexMode::Off, EStreamlineReflexMode::Enabled, EStreamlineReflexMode::Boost };
		UStreamlineLibraryReflex::SetReflexMode(ReflexModes[static_cast<int32>(Settings.Reflex)]);
	}
	if (FrameGenReason.IsEmpty())
	{
		UStreamlineLibraryDLSSG::SetDLSSGMode(ToStreamline(Settings.FrameGen));
	}
#endif
	UE_LOG(LogQuadraGraphics, Log, TEXT("Gráficos: %s"), *Describe());
}

FString FQuadraGraphics::GetLabel(EQuadraGraphicsOption Option) const
{
	static const TCHAR* Labels[QuadraGraphicsOptionCount] = {
		TEXT("Tela"), TEXT("Resolução da tela"), TEXT("Qualidade geral"), TEXT("Sombras"), TEXT("Pós-processamento"), TEXT("Texturas"), TEXT("Efeitos"),
		TEXT("Desfoque de movimento"), TEXT("Suavização"), TEXT("Escala de renderização"), TEXT("Geração de quadros"), TEXT("NVIDIA Reflex"), TEXT("VSync"), TEXT("Limite de fps")
	};
	return Labels[static_cast<int32>(Option)];
}

FString FQuadraGraphics::GetValue(EQuadraGraphicsOption Option) const
{
	auto Level = [](int32 Value) { return FString(LevelNames[FMath::Clamp(Value, 0, QualityLevelCount - 1)]); };
	switch (Option)
	{
	case EQuadraGraphicsOption::Window:
	{
		static const TCHAR* Names[] = { TEXT("Tela cheia sem borda"), TEXT("Tela cheia"), TEXT("Janela") };
		return Names[static_cast<int32>(Settings.Window)];
	}
	case EQuadraGraphicsOption::ScreenResolution:
	{
		const UGameUserSettings* User = GEngine ? GEngine->GetGameUserSettings() : nullptr;
		const FIntPoint Desktop = User ? User->GetDesktopResolution() : FIntPoint::ZeroValue;
		const FIntPoint Target = TargetResolution(Desktop);
		const bool bAuto = Settings.ScreenResolution == FIntPoint::ZeroValue || Settings.Window == EQuadraWindowMode::Borderless;
		return FString::Printf(TEXT("%s%d x %d"), bAuto ? TEXT("Automática, ") : TEXT(""), Target.X, Target.Y);
	}
	case EQuadraGraphicsOption::Quality: return Level(Settings.Quality);
	case EQuadraGraphicsOption::Shadows: return Level(Settings.Shadows);
	case EQuadraGraphicsOption::PostProcess: return Level(Settings.PostProcess);
	case EQuadraGraphicsOption::Textures: return Level(Settings.Textures);
	case EQuadraGraphicsOption::Effects: return Level(Settings.Effects);
	case EQuadraGraphicsOption::MotionBlur: return Settings.bMotionBlur ? TEXT("Ligado") : TEXT("Desligado");
	case EQuadraGraphicsOption::AntiAliasing:
	{
		static const TCHAR* Names[] = { TEXT("Desligada"), TEXT("TSR"), TEXT("NVIDIA DLSS") };
		const bool bNative = EffectivePercent() >= 100.0;
		return Settings.AntiAliasing == EQuadraAntiAliasing::DLSS && bNative ? FString(TEXT("NVIDIA DLAA")) : FString(Names[static_cast<int32>(Settings.AntiAliasing)]);
	}
	case EQuadraGraphicsOption::Scale:
		return Config.Scales.IsValidIndex(Settings.Scale)
			? FString::Printf(TEXT("%s (%.0f%%)"), *Config.Scales[Settings.Scale].Name, EffectivePercent())
			: FString(TEXT("-"));
	case EQuadraGraphicsOption::FrameGen:
	{
		static const TCHAR* Names[] = { TEXT("Desligada"), TEXT("Dinâmica"), TEXT("2x"), TEXT("3x"), TEXT("4x"), TEXT("5x"), TEXT("6x") };
		return Names[static_cast<int32>(Settings.FrameGen)];
	}
	case EQuadraGraphicsOption::Reflex:
	{
		static const TCHAR* Names[] = { TEXT("Desligado"), TEXT("Ligado"), TEXT("Ligado + turbo") };
		return Names[static_cast<int32>(Settings.Reflex)];
	}
	case EQuadraGraphicsOption::VSync: return Settings.bVSync ? TEXT("Ligado") : TEXT("Desligado");
	case EQuadraGraphicsOption::FrameLimit: return Settings.FrameLimit > 0 ? FString::Printf(TEXT("%d"), Settings.FrameLimit) : FString(TEXT("Sem limite"));
	default: return FString();
	}
}

FString FQuadraGraphics::GetBlockedReason(EQuadraGraphicsOption Option) const
{
	switch (Option)
	{
	case EQuadraGraphicsOption::ScreenResolution:
		if (!ControlsWindow())
		{
			return TEXT("a janela do teste escondido é fixa");
		}
		return Settings.Window == EQuadraWindowMode::Borderless ? FString(TEXT("sem borda usa a do monitor; escolha Tela cheia ou Janela")) : FString();
	case EQuadraGraphicsOption::Scale:
		return Settings.AntiAliasing == EQuadraAntiAliasing::Off ? FString(TEXT("precisa de TSR ou DLSS")) : FString();
	case EQuadraGraphicsOption::FrameGen:
		return FrameGenReason;
	case EQuadraGraphicsOption::Reflex:
		// Com geração de quadros o Reflex não desliga (o Sanitize volta para ligado); aqui só a máquina bloqueia.
		return bReflexSupported ? FString() : ReflexReason;
	default:
		return FString();
	}
}

void FQuadraGraphics::Step(EQuadraGraphicsOption Option, int32 Delta)
{
	if (!GetBlockedReason(Option).IsEmpty())
	{
		return;
	}
	auto StepLevel = [Delta](int32& Value) { Value = FMath::Clamp(Value + Delta, 0, QualityLevelCount - 1); };
	switch (Option)
	{
	case EQuadraGraphicsOption::Window:
		Settings.Window = Cycle(Settings.Window, Delta);
		break;
	case EQuadraGraphicsOption::ScreenResolution:
	{
		// "Automática" é a posição 0; depois as do monitor, da menor para a maior.
		const UGameUserSettings* User = GEngine ? GEngine->GetGameUserSettings() : nullptr;
		const FIntPoint Desktop = User ? User->GetDesktopResolution() : FIntPoint(1920, 1080);
		TArray<FIntPoint> Choices = { FIntPoint::ZeroValue };
		for (const FIntPoint& Res : Resolutions)
		{
			if (Res.X <= Desktop.X && Res.Y <= Desktop.Y)
			{
				Choices.Add(Res);
			}
		}
		const int32 Index = FMath::Max(0, Choices.IndexOfByKey(Settings.ScreenResolution));
		Settings.ScreenResolution = Choices[((Index + Delta) % Choices.Num() + Choices.Num()) % Choices.Num()];
		break;
	}
	case EQuadraGraphicsOption::Quality:
		StepLevel(Settings.Quality);
		// A qualidade geral leva os grupos junto; depois cada um se ajusta sozinho.
		Settings.Shadows = Settings.PostProcess = Settings.Textures = Settings.Effects = Settings.Quality;
		break;
	case EQuadraGraphicsOption::Shadows: StepLevel(Settings.Shadows); break;
	case EQuadraGraphicsOption::PostProcess: StepLevel(Settings.PostProcess); break;
	case EQuadraGraphicsOption::Textures: StepLevel(Settings.Textures); break;
	case EQuadraGraphicsOption::Effects: StepLevel(Settings.Effects); break;
	case EQuadraGraphicsOption::MotionBlur: Settings.bMotionBlur = !Settings.bMotionBlur; break;
	case EQuadraGraphicsOption::AntiAliasing:
		do
		{
			Settings.AntiAliasing = Cycle(Settings.AntiAliasing, Delta);
		} while (Settings.AntiAliasing == EQuadraAntiAliasing::DLSS && !IsDLSSAvailable());
		break;
	case EQuadraGraphicsOption::Scale:
		Settings.Scale = Config.Scales.Num() > 0 ? ((Settings.Scale + Delta) % Config.Scales.Num() + Config.Scales.Num()) % Config.Scales.Num() : 0;
		break;
	case EQuadraGraphicsOption::FrameGen:
		do
		{
			Settings.FrameGen = Cycle(Settings.FrameGen, Delta);
		} while (!IsFrameGenModeAvailable(Settings.FrameGen));
		break;
	case EQuadraGraphicsOption::Reflex:
		Settings.Reflex = Cycle(Settings.Reflex, Delta);
		break;
	case EQuadraGraphicsOption::VSync:
		Settings.bVSync = !Settings.bVSync;
		break;
	case EQuadraGraphicsOption::FrameLimit:
	{
		const int32 Count = Config.FrameLimits.Num();
		const int32 Index = Config.FrameLimits.IndexOfByKey(Settings.FrameLimit);
		Settings.FrameLimit = Count > 0 ? Config.FrameLimits[((Index + Delta) % Count + Count) % Count] : 0;
		break;
	}
	default:
		break;
	}
	Sanitize();
	Apply();
	Save();
}

void FQuadraGraphics::ResetToDefaults()
{
	Settings = Config.Defaults;
	Sanitize();
	Apply();
	Save();
}

void FQuadraGraphics::Save() const
{
	if (!bPersist)
	{
		return;
	}
	FString Text;
	FJsonSerializer::Serialize(Config.WriteSettings(Settings), TJsonWriterFactory<>::Create(&Text));
	if (!FFileHelper::SaveStringToFile(Text, *SavePath(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogQuadraGraphics, Warning, TEXT("Não consegui gravar %s"), *SavePath());
	}
}

FString FQuadraGraphics::Describe() const
{
	FString Text = FString::Printf(TEXT("%s, escala %s, geração %s, Reflex %s | qualidade %d (sombras %d), vsync %s, limite %d | r.ScreenPercentage %s, r.AntiAliasingMethod %s"),
		*GetValue(EQuadraGraphicsOption::AntiAliasing), *GetValue(EQuadraGraphicsOption::Scale), *GetValue(EQuadraGraphicsOption::FrameGen),
		*GetValue(EQuadraGraphicsOption::Reflex), Settings.Quality, Settings.Shadows, Settings.bVSync ? TEXT("sim") : TEXT("não"), Settings.FrameLimit,
		*CVarText(TEXT("r.ScreenPercentage")), *CVarText(TEXT("r.AntiAliasingMethod")));
#if QUADRA_COM_NVIDIA
	Text += FString::Printf(TEXT(", r.NGX.DLSS.Enable %s, r.Streamline.DLSSG.Enable %s"), *CVarText(TEXT("r.NGX.DLSS.Enable")), *CVarText(TEXT("r.Streamline.DLSSG.Enable")));
	if (Settings.FrameGen != EQuadraFrameGen::Off)
	{
		float Hz = 0.f;
		int32 Presented = 0;
		UStreamlineLibraryDLSSG::GetDLSSGFrameTiming(Hz, Presented);
		Text += FString::Printf(TEXT(", quadros mostrados %.0f/s (%d por quadro)"), Hz, Presented);
	}
#endif
	return Text;
}
