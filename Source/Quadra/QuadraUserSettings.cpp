#include "QuadraUserSettings.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "DataReader.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

DEFINE_LOG_CATEGORY_STATIC(LogQuadraSettings, Log, All);

#define LOCTEXT_NAMESPACE "Quadra.Configuracoes"

namespace
{
	constexpr double MinMultiplier = 0.25;
	constexpr double MaxMultiplier = 3.0;

	/** Volumes e câmera, iguais no JSON de dados e no arquivo salvo. bRequired: o de dados precisa de tudo. */
	void ReadCommon(FDataReader& R, const TSharedPtr<FJsonObject>& Root, FQuadraUserSettings& Out, bool bRequired)
	{
		TSharedPtr<FJsonObject> Volume;
		if ((bRequired || Root->HasField(TEXT("volume"))) && R.Object(Root, TEXT(""), TEXT("volume"), Volume))
		{
			R.OnlyFields(Volume, TEXT("volume"), { TEXT("geral"), TEXT("musica"), TEXT("efeitos"), TEXT("ambiente"), TEXT("interface") });
			for (int32 i = 0; i < QuadraVolumeCount; ++i)
			{
				const TCHAR* Id = FQuadraUserSettings::VolumeId(static_cast<EQuadraVolume>(i));
				if (bRequired || Volume->HasField(Id))
				{
					double Value = Out.Volume[i];
					if (R.Number(Volume, TEXT("volume"), Id, 0.0, 1.0, Value))
					{
						Out.Volume[i] = static_cast<float>(Value);
					}
				}
			}
		}
		TSharedPtr<FJsonObject> Autosave;
		if ((bRequired || Root->HasField(TEXT("salvamento"))) && R.Object(Root, TEXT(""), TEXT("salvamento"), Autosave))
		{
			R.OnlyFields(Autosave, TEXT("salvamento"), { TEXT("minutos"), TEXT("quantos") });
			if (bRequired || Autosave->HasField(TEXT("minutos")))
			{
				R.Integer32(Autosave, TEXT("salvamento"), TEXT("minutos"), 0, 120, Out.AutosaveMinutes);
			}
			if (bRequired || Autosave->HasField(TEXT("quantos")))
			{
				R.Integer32(Autosave, TEXT("salvamento"), TEXT("quantos"), 1, 10, Out.AutosaveSlots);
			}
		}
		TSharedPtr<FJsonObject> Camera;
		if ((bRequired || Root->HasField(TEXT("camera"))) && R.Object(Root, TEXT(""), TEXT("camera"), Camera))
		{
			R.OnlyFields(Camera, TEXT("camera"), { TEXT("pan"), TEXT("rotacao"), TEXT("zoom"), TEXT("inverter_inclinacao") });
			const TPair<const TCHAR*, float*> Fields[] = { { TEXT("pan"), &Out.PanSpeed }, { TEXT("rotacao"), &Out.RotateSpeed }, { TEXT("zoom"), &Out.ZoomSpeed } };
			for (const TPair<const TCHAR*, float*>& Field : Fields)
			{
				if (bRequired || Camera->HasField(Field.Key))
				{
					double Value = *Field.Value;
					if (R.Number(Camera, TEXT("camera"), Field.Key, MinMultiplier, MaxMultiplier, Value))
					{
						*Field.Value = static_cast<float>(Value);
					}
				}
			}
			if (bRequired || Camera->HasField(TEXT("inverter_inclinacao")))
			{
				R.Bool(Camera, TEXT("camera"), TEXT("inverter_inclinacao"), Out.bInvertTilt);
			}
		}
		TSharedPtr<FJsonObject> Screen;
		if ((bRequired || Root->HasField(TEXT("tela"))) && R.Object(Root, TEXT(""), TEXT("tela"), Screen))
		{
			R.OnlyFields(Screen, TEXT("tela"), { TEXT("tamanho"), TEXT("hud"), TEXT("daltonico") });
			if (bRequired || Screen->HasField(TEXT("tamanho")))
			{
				double Size = Out.InterfaceSize;
				if (R.Number(Screen, TEXT("tela"), TEXT("tamanho"), FQuadraUserSettings::MinInterfaceSize, FQuadraUserSettings::MaxInterfaceSize, Size))
				{
					Out.InterfaceSize = static_cast<float>(Size);
				}
			}
			if (bRequired || Screen->HasField(TEXT("daltonico")))
			{
				R.Bool(Screen, TEXT("tela"), TEXT("daltonico"), Out.bColorBlind);
			}
			FString Mode;
			if ((bRequired || Screen->HasField(TEXT("hud"))) && R.String(Screen, TEXT("tela"), TEXT("hud"), Mode))
			{
				bool bFound = false;
				for (int32 i = 0; i < static_cast<int32>(EQuadraHudMode::Count); ++i)
				{
					if (Mode == FQuadraUserSettings::HudModeId(static_cast<EQuadraHudMode>(i)))
					{
						Out.HudMode = static_cast<EQuadraHudMode>(i);
						bFound = true;
					}
				}
				if (!bFound)
				{
					R.Error(TEXT("tela.hud"), FString::Printf(TEXT("\"%s\" não é completa, minima nem nenhuma"), *Mode));
				}
			}
		}
	}
}

int32 FQuadraUserSettings::PickAutosave(const TArray<FDateTime>& Stamps)
{
	int32 Oldest = 0;
	for (int32 i = 0; i < Stamps.Num(); ++i)
	{
		if (Stamps[i] == FDateTime::MinValue())
		{
			return i;
		}
		Oldest = Stamps[i] < Stamps[Oldest] ? i : Oldest;
	}
	return Oldest;
}

const TCHAR* FQuadraUserSettings::HudModeId(EQuadraHudMode Mode)
{
	return Mode == EQuadraHudMode::Full ? TEXT("completa") : Mode == EQuadraHudMode::Minimal ? TEXT("minima") : TEXT("nenhuma");
}

const TCHAR* FQuadraUserSettings::VolumeId(EQuadraVolume Group)
{
	static const TCHAR* Ids[QuadraVolumeCount] = { TEXT("geral"), TEXT("musica"), TEXT("efeitos"), TEXT("ambiente"), TEXT("interface") };
	return Ids[static_cast<int32>(Group)];
}

FText FQuadraUserSettings::VolumeName(EQuadraVolume Group)
{
	switch (Group)
	{
	case EQuadraVolume::Master: return LOCTEXT("VolumeGeral", "Volume geral");
	case EQuadraVolume::Music: return LOCTEXT("VolumeMusica", "Música");
	case EQuadraVolume::Effects: return LOCTEXT("VolumeEfeitos", "Efeitos da cidade");
	case EQuadraVolume::Ambience: return LOCTEXT("VolumeAmbiente", "Ambiente");
	default: return LOCTEXT("VolumeInterface", "Interface");
	}
}

const TArray<FString>& FQuadraUserSettings::Languages()
{
	static const TArray<FString> List = { TEXT("pt-BR"), TEXT("en"), TEXT("es"), TEXT("fr"), TEXT("de"), TEXT("it"), TEXT("ja"), TEXT("ko"), TEXT("zh-Hans"), TEXT("ru") };
	return List;
}

FText FQuadraUserSettings::LanguageNativeName(const FString& Culture)
{
	static const TMap<FString, FString> Names = {
		{ TEXT("pt-BR"), TEXT("Português (Brasil)") }, { TEXT("en"), TEXT("English") }, { TEXT("es"), TEXT("Español") },
		{ TEXT("fr"), TEXT("Français") }, { TEXT("de"), TEXT("Deutsch") }, { TEXT("it"), TEXT("Italiano") },
		{ TEXT("ja"), TEXT("日本語") }, { TEXT("ko"), TEXT("한국어") }, { TEXT("zh-Hans"), TEXT("简体中文") }, { TEXT("ru"), TEXT("Русский") },
	};
	const FString* Found = Names.Find(Culture);
	return FText::AsCultureInvariant(Found ? *Found : Culture);
}

FString FQuadraUserSettings::ResolveLanguage(const FString& Chosen)
{
	if (!Chosen.IsEmpty())
	{
		return Chosen;
	}
	// "Do Windows": a cultura do sistema, ou a primeira do jogo com o mesmo idioma (pt-PT vira pt-BR, zh-CN vira zh-Hans).
	const FString System = FInternationalization::Get().GetDefaultCulture()->GetName();
	if (Languages().Contains(System))
	{
		return System;
	}
	const FString Prefix = System.Left(2);
	for (const FString& Culture : Languages())
	{
		if (Culture.Left(2) == Prefix)
		{
			return Culture;
		}
	}
	return TEXT("en");
}

FString FQuadraUserSettings::SavePath()
{
	return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("QuadraConfiguracoes.json")));
}

bool FQuadraUserSettings::LoadDefaults(const FString& DataDirectory, FQuadraUserSettings& Out, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	FDataReader R(TEXT("configuracoes.json"), OutErrors);
	const TSharedPtr<FJsonObject> Root = R.ParseFile(FPaths::Combine(DataDirectory, TEXT("configuracoes.json")));
	if (!Root.IsValid())
	{
		return false;
	}
	R.OnlyFields(Root, TEXT(""), { TEXT("volume"), TEXT("camera"), TEXT("tela"), TEXT("salvamento") });
	FQuadraUserSettings Loaded;
	ReadCommon(R, Root, Loaded, true);
	if (OutErrors.Num() > Before)
	{
		return false;
	}
	Out = Loaded;
	return true;
}

void FQuadraUserSettings::LoadSaved()
{
	if (!FPaths::FileExists(SavePath()))
	{
		return;
	}
	TArray<FString> Errors;
	FDataReader R(TEXT("QuadraConfiguracoes.json"), Errors);
	const TSharedPtr<FJsonObject> Root = R.ParseFile(SavePath());
	if (!Root.IsValid())
	{
		UE_LOG(LogQuadraSettings, Warning, TEXT("Configurações salvas ilegíveis, usando o padrão: %s"), *FString::Join(Errors, TEXT(" | ")));
		return;
	}
	R.OnlyFields(Root, TEXT(""), { TEXT("volume"), TEXT("camera"), TEXT("teclas"), TEXT("idioma"), TEXT("tela"), TEXT("salvamento") });
	FQuadraUserSettings Loaded = *this;
	ReadCommon(R, Root, Loaded, false);
	if (Root->HasField(TEXT("idioma")))
	{
		FString Culture;
		if (R.String(Root, TEXT(""), TEXT("idioma"), Culture) && (Culture.IsEmpty() || Languages().Contains(Culture)))
		{
			Loaded.Language = Culture;
		}
		else
		{
			R.Error(TEXT("idioma"), FString::Printf(TEXT("\"%s\" não é um dos idiomas do jogo"), *Culture));
		}
	}
	TSharedPtr<FJsonObject> Keys;
	if (Root->HasField(TEXT("teclas")) && R.Object(Root, TEXT(""), TEXT("teclas"), Keys))
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Keys->Values)
		{
			// Tecla trocada numa ação que saiu do jogo: some calada, o resto das configurações continua valendo.
			if (QuadraIsRetiredActionId(Pair.Key))
			{
				continue;
			}
			bool bKnown = false;
			for (int32 i = 0; i < QuadraActionCount; ++i)
			{
				bKnown |= Pair.Key == QuadraActionId(static_cast<EQuadraAction>(i));
			}
			TArray<FString> Names;
			if (!bKnown || !R.StringList(Keys, TEXT("teclas"), *Pair.Key, 1, Names))
			{
				R.Error(FDataReader::Join(TEXT("teclas"), *Pair.Key), TEXT("ação desconhecida ou sem tecla"));
				continue;
			}
			TArray<FKey> Parsed;
			for (const FString& Name : Names)
			{
				const FKey Key{ FName(*Name) };
				if (Key.IsValid())
				{
					Parsed.Add(Key);
				}
			}
			if (Parsed.Num() > 0)
			{
				Loaded.KeyOverrides.Add(Pair.Key, Parsed);
			}
		}
	}
	if (Errors.Num() > 0)
	{
		UE_LOG(LogQuadraSettings, Warning, TEXT("Configurações salvas com erro, usando o padrão: %s"), *FString::Join(Errors, TEXT(" | ")));
		return;
	}
	*this = Loaded;
}

void FQuadraUserSettings::Save() const
{
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	TSharedRef<FJsonObject> Volumes = MakeShared<FJsonObject>();
	for (int32 i = 0; i < QuadraVolumeCount; ++i)
	{
		Volumes->SetNumberField(VolumeId(static_cast<EQuadraVolume>(i)), FMath::RoundToDouble(Volume[i] * 100.0) / 100.0);
	}
	Root->SetObjectField(TEXT("volume"), Volumes);
	TSharedRef<FJsonObject> Camera = MakeShared<FJsonObject>();
	Camera->SetNumberField(TEXT("pan"), PanSpeed);
	Camera->SetNumberField(TEXT("rotacao"), RotateSpeed);
	Camera->SetNumberField(TEXT("zoom"), ZoomSpeed);
	Camera->SetBoolField(TEXT("inverter_inclinacao"), bInvertTilt);
	Root->SetObjectField(TEXT("camera"), Camera);
	TSharedRef<FJsonObject> Screen = MakeShared<FJsonObject>();
	Screen->SetNumberField(TEXT("tamanho"), FMath::RoundToDouble(InterfaceSize * 100.0) / 100.0);
	Screen->SetStringField(TEXT("hud"), HudModeId(HudMode));
	Screen->SetBoolField(TEXT("daltonico"), bColorBlind);
	Root->SetObjectField(TEXT("tela"), Screen);
	TSharedRef<FJsonObject> Keys = MakeShared<FJsonObject>();
	for (const TPair<FString, TArray<FKey>>& Pair : KeyOverrides)
	{
		TArray<TSharedPtr<FJsonValue>> Names;
		for (const FKey& Key : Pair.Value)
		{
			Names.Add(MakeShared<FJsonValueString>(Key.GetFName().ToString()));
		}
		Keys->SetArrayField(Pair.Key, Names);
	}
	Root->SetObjectField(TEXT("teclas"), Keys);
	Root->SetStringField(TEXT("idioma"), Language);
	TSharedRef<FJsonObject> Autosave = MakeShared<FJsonObject>();
	Autosave->SetNumberField(TEXT("minutos"), AutosaveMinutes);
	Root->SetObjectField(TEXT("salvamento"), Autosave);
	FString Text;
	FJsonSerializer::Serialize(Root, TJsonWriterFactory<>::Create(&Text));
	if (!FFileHelper::SaveStringToFile(Text, *SavePath(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogQuadraSettings, Warning, TEXT("Não consegui gravar %s"), *SavePath());
	}
}

FQuadraCameraConfig FQuadraUserSettings::ApplyCamera(const FQuadraCameraConfig& Base) const
{
	FQuadraCameraConfig Out = Base;
	Out.PanSpeedPerDistance *= PanSpeed;
	Out.RotateDegPerSecond *= RotateSpeed;
	Out.RotateDegPerPixel *= RotateSpeed;
	Out.PitchDegPerSecond *= RotateSpeed;
	Out.PitchDegPerPixel *= RotateSpeed;
	// The keys and the mouse go through the same two numbers, so turning them around inverts both.
	Out.PitchDegPerSecond *= bInvertTilt ? -1.0 : 1.0;
	Out.PitchDegPerPixel *= bInvertTilt ? -1.0 : 1.0;
	Out.ZoomStep = FMath::Clamp(Out.ZoomStep * ZoomSpeed, 0.01, 0.9);
	return Out;
}

FQuadraInputConfig FQuadraUserSettings::ApplyInput(const FQuadraInputConfig& Base) const
{
	FQuadraInputConfig Out = Base;
	for (int32 i = 0; i < QuadraActionCount; ++i)
	{
		if (const TArray<FKey>* Keys = KeyOverrides.Find(QuadraActionId(static_cast<EQuadraAction>(i))))
		{
			Out.Keys[i] = *Keys;
		}
	}
	return Out;
}

#undef LOCTEXT_NAMESPACE
