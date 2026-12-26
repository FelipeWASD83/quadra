#include "QuadraGraphics.h"
#include "QuadraPhotoMode.h"
#include "QuadraText.h"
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

#define LOCTEXT_NAMESPACE "Quadra.Graficos"

namespace
{
	constexpr int32 QualityLevelCount = 5;

	FText LevelName(int32 Level)
	{
		switch (FMath::Clamp(Level, 0, QualityLevelCount - 1))
		{
		case 0: return LOCTEXT("Baixa", "Baixa");
		case 1: return LOCTEXT("Media", "Média");
		case 2: return LOCTEXT("Alta", "Alta");
		case 3: return LOCTEXT("Epica", "Épica");
		default: return LOCTEXT("Cinematica", "Cinemática");
		}
	}

	FText OnOff(bool bOn, bool bFeminine)
	{
		if (bFeminine)
		{
			return bOn ? LOCTEXT("Ligada", "Ligada") : LOCTEXT("Desligada", "Desligada");
		}
		return bOn ? LOCTEXT("Ligado", "Ligado") : LOCTEXT("Desligado", "Desligado");
	}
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

	/** Para cvar que o DefaultEngine.ini grava (prioridade de projeto, acima da de configuração do jogo). */
	void SetProjectCVar(const TCHAR* Name, int32 Value)
	{
		if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			CVar->Set(Value, ECVF_SetByCode);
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

	FText ReasonOf(UDLSSSupport Support)
	{
		switch (Support)
		{
		case UDLSSSupport::Supported: return FText::GetEmpty();
		case UDLSSSupport::NotSupportedIncompatibleHardware: return LOCTEXT("PrecisaRTX", "precisa de placa NVIDIA RTX");
		case UDLSSSupport::NotSupportedDriverOutOfDate: return LOCTEXT("DriverVelho", "driver de vídeo desatualizado");
		case UDLSSSupport::NotSupportedOperatingSystemOutOfDate: return LOCTEXT("WindowsVelho", "Windows desatualizado");
		case UDLSSSupport::NotSupportedIncompatibleAPICaptureToolActive: return LOCTEXT("Captura", "desligado por ferramenta de captura (RenderDoc)");
		default: return LOCTEXT("NaoFunciona", "não funciona nesta máquina");
		}
	}

	FText ReasonOf(EStreamlineFeatureSupport Support, const FText& Hardware)
	{
		switch (Support)
		{
		case EStreamlineFeatureSupport::Supported: return FText::GetEmpty();
		case EStreamlineFeatureSupport::NotSupportedIncompatibleHardware: return Hardware;
		case EStreamlineFeatureSupport::NotSupportedDriverOutOfDate: return LOCTEXT("DriverVelho", "driver de vídeo desatualizado");
		case EStreamlineFeatureSupport::NotSupportedOperatingSystemOutOfDate: return LOCTEXT("WindowsVelho", "Windows desatualizado");
		case EStreamlineFeatureSupport::NotSupportedHardewareSchedulingDisabled: return LOCTEXT("Agendamento", "ligue o agendamento de GPU acelerado por hardware nas configurações de vídeo do Windows");
		case EStreamlineFeatureSupport::NotSupportedByRHI: return LOCTEXT("PrecisaDX12", "precisa de DirectX 12");
		case EStreamlineFeatureSupport::NotSupportedIncompatibleAPICaptureToolActive: return LOCTEXT("Captura", "desligado por ferramenta de captura (RenderDoc)");
		default: return LOCTEXT("NaoFunciona", "não funciona nesta máquina");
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

	bRayTracingSupported = AQuadraPhotoMode::IsSupported();
	const FText NoPlugins = LOCTEXT("SemPlugins", "plugins da NVIDIA não instalados (veja o README)");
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
	ReflexReason = ReasonOf(Reflex, LOCTEXT("PrecisaNVIDIA", "precisa de placa NVIDIA"));

	const EStreamlineFeatureSupport FrameGen = UStreamlineLibraryDLSSG::QueryDLSSGSupport();
	FrameGenReason = ReasonOf(FrameGen, LOCTEXT("PrecisaRTX40", "precisa de RTX série 40 ou 50"));
	if (FrameGen == EStreamlineFeatureSupport::Supported)
	{
		for (int32 Mode = 1; Mode < static_cast<int32>(EQuadraFrameGen::Count); ++Mode)
		{
			FrameGenSupported[Mode] = UStreamlineLibraryDLSSG::IsDLSSGModeSupported(ToStreamline(static_cast<EQuadraFrameGen>(Mode)));
		}
	}
	UE_LOG(LogQuadraGraphics, Log, TEXT("NVIDIA: DLSS %s, geração de quadros %s, Reflex %s"),
		bDLSSSupported ? TEXT("sim") : *DLSSReason.ToString(), FrameGenReason.IsEmpty() ? TEXT("sim") : *FrameGenReason.ToString(), bReflexSupported ? TEXT("sim") : *ReflexReason.ToString());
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
	// -QuadraLeve (fotos de teste na GPU integrada, fotografar.ps1): qualidade baixa e metade da resolução de render,
	// para não passar de metade da placa nem encher a memória do sistema, que a integrada usa como vídeo.
	const bool bLight = FParse::Param(FCommandLine::Get(), TEXT("QuadraLeve"));
	auto Level = [bLight](int32 Value) { return bLight ? FMath::Min(Value, 1) : Value; };
	User->SetShadowQuality(Level(Settings.Shadows));
	User->SetPostProcessingQuality(Level(Settings.PostProcess));
	User->SetTextureQuality(Level(Settings.Textures));
	User->SetVisualEffectQuality(Level(Settings.Effects));
	// O resto dos grupos acompanha a qualidade geral.
	User->SetViewDistanceQuality(Level(Settings.Quality));
	User->SetAntiAliasingQuality(Level(Settings.Quality));
	User->SetFoliageQuality(Level(Settings.Quality));
	User->SetShadingQuality(Level(Settings.Quality));
	User->SetGlobalIlluminationQuality(Level(Settings.Quality));
	User->SetReflectionQuality(Level(Settings.Quality));
	User->SetResolutionScaleValueEx(static_cast<float>(bLight ? FMath::Min(50.0, EffectivePercent()) : EffectivePercent()));
	User->SetVSyncEnabled(Settings.bVSync);
	// Fotos na GPU integrada (fotografar.ps1): o roteiro manda um teto de quadros para não passar de metade da placa.
	float TestLimit = 0.f;
	User->SetFrameRateLimit(FParse::Value(FCommandLine::Get(), TEXT("QuadraMaxFps="), TestLimit) && TestLimit > 0.f ? TestLimit : static_cast<float>(Settings.FrameLimit));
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
	SetCVar(TEXT("r.ScreenPercentage"), static_cast<float>(bLight ? FMath::Min(50.0, EffectivePercent()) : EffectivePercent()));
	// Prioridade de configuração do jogo: o grupo de pós-processamento da qualidade não religa por cima.
	SetCVar(TEXT("r.MotionBlurQuality"), Settings.bMotionBlur ? 4 : 0);
	// Ultra: o ray tracing só liga aqui (ou na foto); desligado, os reflexos voltam a ser de tela.
	const bool bUltra = Settings.bUltraReflections && bRayTracingSupported;
	// Light tests on the integrated GPU keep the plain light: it would take the whole card.
	const EQuadraIndirectLight Indirect = bLight ? EQuadraIndirectLight::Off
		: Settings.IndirectLight == EQuadraIndirectLight::Full && !bRayTracingSupported ? EQuadraIndirectLight::Screen : Settings.IndirectLight;
	const bool bRays = !bLight && UsesRayTracing();
	SetProjectCVar(TEXT("r.RayTracing.Enable"), bRays ? 1 : 0);
	SetProjectCVar(TEXT("r.Lumen.HardwareRayTracing"), bRays ? 1 : 0);
	SetProjectCVar(TEXT("r.DynamicGlobalIlluminationMethod"), Indirect == EQuadraIndirectLight::Full ? 1 : Indirect == EQuadraIndirectLight::Screen ? 2 : 0);
	SetProjectCVar(TEXT("r.ReflectionMethod"), bUltra ? 1 : 2);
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

FText FQuadraGraphics::GetLabel(EQuadraGraphicsOption Option) const
{
	switch (Option)
	{
	case EQuadraGraphicsOption::Window: return LOCTEXT("RotuloTela", "Tela");
	case EQuadraGraphicsOption::ScreenResolution: return LOCTEXT("RotuloResolucao", "Resolução da tela");
	case EQuadraGraphicsOption::Quality: return LOCTEXT("RotuloQualidade", "Qualidade geral");
	case EQuadraGraphicsOption::Shadows: return LOCTEXT("RotuloSombras", "Sombras");
	case EQuadraGraphicsOption::PostProcess: return LOCTEXT("RotuloPos", "Pós-processamento");
	case EQuadraGraphicsOption::Textures: return LOCTEXT("RotuloTexturas", "Texturas");
	case EQuadraGraphicsOption::Effects: return LOCTEXT("RotuloEfeitos", "Efeitos");
	case EQuadraGraphicsOption::MotionBlur: return LOCTEXT("RotuloDesfoque", "Desfoque de movimento");
	case EQuadraGraphicsOption::AntiAliasing: return LOCTEXT("RotuloUpscaler", "Suavização e upscaler");
	case EQuadraGraphicsOption::Scale: return LOCTEXT("RotuloEscala", "Escala de renderização");
	case EQuadraGraphicsOption::FrameGen: return LOCTEXT("RotuloGeracao", "Geração de quadros");
	case EQuadraGraphicsOption::Reflex: return LOCTEXT("RotuloReflex", "NVIDIA Reflex");
	case EQuadraGraphicsOption::UltraReflections: return LOCTEXT("RotuloReflexosUltra", "Reflexos com ray tracing (Ultra)");
	case EQuadraGraphicsOption::IndirectLight: return LOCTEXT("RotuloLuzIndireta", "Luz indireta");
	case EQuadraGraphicsOption::VSync: return LOCTEXT("RotuloVSync", "VSync");
	case EQuadraGraphicsOption::FrameLimit: return LOCTEXT("RotuloLimite", "Limite de fps");
	default: return FText::GetEmpty();
	}
}

FText FQuadraGraphics::GetValue(EQuadraGraphicsOption Option) const
{
	switch (Option)
	{
	case EQuadraGraphicsOption::Window:
		switch (Settings.Window)
		{
		case EQuadraWindowMode::Fullscreen: return LOCTEXT("TelaCheia", "Tela cheia");
		case EQuadraWindowMode::Windowed: return LOCTEXT("Janela", "Janela");
		default: return LOCTEXT("SemBorda", "Tela cheia sem borda");
		}
	case EQuadraGraphicsOption::ScreenResolution:
	{
		const UGameUserSettings* User = GEngine ? GEngine->GetGameUserSettings() : nullptr;
		const FIntPoint Desktop = User ? User->GetDesktopResolution() : FIntPoint::ZeroValue;
		const FIntPoint Target = TargetResolution(Desktop);
		const FText Size = FText::AsCultureInvariant(FString::Printf(TEXT("%d x %d"), Target.X, Target.Y));
		const bool bAuto = Settings.ScreenResolution == FIntPoint::ZeroValue || Settings.Window == EQuadraWindowMode::Borderless;
		return bAuto ? FText::Format(LOCTEXT("ResolucaoAuto", "Automática, {0}"), Size) : Size;
	}
	case EQuadraGraphicsOption::Quality: return LevelName(Settings.Quality);
	case EQuadraGraphicsOption::Shadows: return LevelName(Settings.Shadows);
	case EQuadraGraphicsOption::PostProcess: return LevelName(Settings.PostProcess);
	case EQuadraGraphicsOption::Textures: return LevelName(Settings.Textures);
	case EQuadraGraphicsOption::Effects: return LevelName(Settings.Effects);
	case EQuadraGraphicsOption::MotionBlur: return OnOff(Settings.bMotionBlur, false);
	case EQuadraGraphicsOption::AntiAliasing:
		switch (Settings.AntiAliasing)
		{
		case EQuadraAntiAliasing::Off: return OnOff(false, true);
		case EQuadraAntiAliasing::TSR: return LOCTEXT("TSR", "TSR");
		default: return EffectivePercent() >= 100.0 ? LOCTEXT("DLAA", "NVIDIA DLAA") : LOCTEXT("DLSS", "NVIDIA DLSS");
		}
	case EQuadraGraphicsOption::Scale:
	{
		if (!Config.Scales.IsValidIndex(Settings.Scale))
		{
			return FText::AsCultureInvariant(TEXT("-"));
		}
		const FQuadraScaleOption& Scale = Config.Scales[Settings.Scale];
		return FText::Format(LOCTEXT("EscalaValor", "{0} ({1}%)"), QuadraText::Name(TEXT("graficos"), Scale.Id, Scale.Name), FMath::RoundToInt32(EffectivePercent()));
	}
	case EQuadraGraphicsOption::FrameGen:
		switch (Settings.FrameGen)
		{
		case EQuadraFrameGen::Off: return OnOff(false, true);
		case EQuadraFrameGen::Dynamic: return LOCTEXT("Dinamica", "Dinâmica");
		default: return FText::AsCultureInvariant(FString::Printf(TEXT("%dx"), static_cast<int32>(Settings.FrameGen)));
		}
	case EQuadraGraphicsOption::Reflex:
		switch (Settings.Reflex)
		{
		case EQuadraReflex::Off: return OnOff(false, false);
		case EQuadraReflex::On: return OnOff(true, false);
		default: return LOCTEXT("ReflexTurbo", "Ligado + turbo");
		}
	case EQuadraGraphicsOption::UltraReflections: return OnOff(Settings.bUltraReflections, false);
	case EQuadraGraphicsOption::IndirectLight:
		switch (Settings.IndirectLight)
		{
		case EQuadraIndirectLight::Off: return OnOff(false, true);
		case EQuadraIndirectLight::Screen: return LOCTEXT("LuzTela", "Simples");
		default: return bRayTracingSupported ? LOCTEXT("LuzCompleta", "Completa, com ray tracing") : LOCTEXT("LuzTela", "Simples");
		}
	case EQuadraGraphicsOption::VSync: return OnOff(Settings.bVSync, false);
	case EQuadraGraphicsOption::FrameLimit:
		return Settings.FrameLimit > 0 ? FText::AsNumber(Settings.FrameLimit) : LOCTEXT("SemLimite", "Sem limite");
	default:
		return FText::GetEmpty();
	}
}

FText FQuadraGraphics::GetBlockedReason(EQuadraGraphicsOption Option) const
{
	switch (Option)
	{
	case EQuadraGraphicsOption::ScreenResolution:
		if (!ControlsWindow())
		{
			return LOCTEXT("JanelaFixa", "a janela do teste escondido é fixa");
		}
		return Settings.Window == EQuadraWindowMode::Borderless ? LOCTEXT("SemBordaUsaMonitor", "sem borda usa a do monitor; escolha Tela cheia ou Janela") : FText::GetEmpty();
	case EQuadraGraphicsOption::Scale:
		return Settings.AntiAliasing == EQuadraAntiAliasing::Off ? LOCTEXT("PrecisaTSR", "precisa de TSR ou DLSS") : FText::GetEmpty();
	case EQuadraGraphicsOption::FrameGen:
		return FrameGenReason;
	case EQuadraGraphicsOption::Reflex:
		// Com geração de quadros o Reflex não desliga (o Sanitize volta para ligado); aqui só a máquina bloqueia.
		return bReflexSupported ? FText::GetEmpty() : ReflexReason;
	case EQuadraGraphicsOption::UltraReflections:
		return bRayTracingSupported ? FText::GetEmpty() : LOCTEXT("SemRayTracing", "esta placa de vídeo não faz ray tracing");
	default:
		return FText::GetEmpty();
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
	case EQuadraGraphicsOption::UltraReflections:
		Settings.bUltraReflections = !Settings.bUltraReflections;
		break;
	case EQuadraGraphicsOption::IndirectLight:
		do
		{
			Settings.IndirectLight = Cycle(Settings.IndirectLight, Delta);
		} while (Settings.IndirectLight == EQuadraIndirectLight::Full && !bRayTracingSupported);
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
	FString Text = FString::Printf(TEXT("%s, escala %s, geração %s, Reflex %s, Ultra %s | qualidade %d (sombras %d), vsync %s, limite %d | r.ScreenPercentage %s, r.AntiAliasingMethod %s, r.RayTracing.Enable %s"),
		*GetValue(EQuadraGraphicsOption::AntiAliasing).ToString(), *GetValue(EQuadraGraphicsOption::Scale).ToString(), *GetValue(EQuadraGraphicsOption::FrameGen).ToString(),
		*GetValue(EQuadraGraphicsOption::Reflex).ToString(), Settings.bUltraReflections ? TEXT("sim") : TEXT("não"), Settings.Quality, Settings.Shadows, Settings.bVSync ? TEXT("sim") : TEXT("não"), Settings.FrameLimit,
		*CVarText(TEXT("r.ScreenPercentage")), *CVarText(TEXT("r.AntiAliasingMethod")), *CVarText(TEXT("r.RayTracing.Enable")));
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

#undef LOCTEXT_NAMESPACE
