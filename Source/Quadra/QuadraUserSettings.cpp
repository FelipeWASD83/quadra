#include "QuadraUserSettings.h"
#include "DataReader.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

DEFINE_LOG_CATEGORY_STATIC(LogQuadraSettings, Log, All);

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
			R.OnlyFields(Volume, TEXT("volume"), { TEXT("geral"), TEXT("efeitos"), TEXT("ambiente"), TEXT("interface") });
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
		TSharedPtr<FJsonObject> Camera;
		if ((bRequired || Root->HasField(TEXT("camera"))) && R.Object(Root, TEXT(""), TEXT("camera"), Camera))
		{
			R.OnlyFields(Camera, TEXT("camera"), { TEXT("pan"), TEXT("rotacao"), TEXT("zoom") });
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
		}
	}
}

const TCHAR* FQuadraUserSettings::VolumeId(EQuadraVolume Group)
{
	static const TCHAR* Ids[QuadraVolumeCount] = { TEXT("geral"), TEXT("efeitos"), TEXT("ambiente"), TEXT("interface") };
	return Ids[static_cast<int32>(Group)];
}

const TCHAR* FQuadraUserSettings::VolumeName(EQuadraVolume Group)
{
	static const TCHAR* Names[QuadraVolumeCount] = { TEXT("Volume geral"), TEXT("Efeitos da cidade"), TEXT("Ambiente"), TEXT("Interface") };
	return Names[static_cast<int32>(Group)];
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
	R.OnlyFields(Root, TEXT(""), { TEXT("volume"), TEXT("camera") });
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
	R.OnlyFields(Root, TEXT(""), { TEXT("volume"), TEXT("camera"), TEXT("teclas") });
	FQuadraUserSettings Loaded = *this;
	ReadCommon(R, Root, Loaded, false);
	TSharedPtr<FJsonObject> Keys;
	if (Root->HasField(TEXT("teclas")) && R.Object(Root, TEXT(""), TEXT("teclas"), Keys))
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Keys->Values)
		{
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
	Root->SetObjectField(TEXT("camera"), Camera);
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
