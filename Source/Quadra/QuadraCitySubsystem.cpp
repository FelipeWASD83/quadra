#include "QuadraCitySubsystem.h"
#include "CitySave.h"
#include "QuadraSimLog.h"
#include "QuadraTestRunner.h"
#include "GeneralProjectSettings.h"
#include "HAL/FileManager.h"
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
	const bool bPresentationOk = FQuadraPresentationConfig::LoadFromDirectory(DataDirectory(), Presentation, DataErrors);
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

	const double Start = FPlatformTime::Seconds();
	StepsLastFrame = Sim->Advance(DeltaTime);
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

bool UQuadraCitySubsystem::SaveGame(const FString& Slot, FString& OutMessage)
{
	if (!Sim.IsValid())
	{
		OutMessage = TEXT("não há partida rodando");
		return false;
	}
	if (!IsValidSlot(Slot))
	{
		OutMessage = FString::Printf(TEXT("nome de save inválido \"%s\" (use letras, números, - e _)"), *Slot);
		return false;
	}
	IFileManager::Get().MakeDirectory(*SaveDirectory(), true);
	FString Error;
	if (!QuadraSave::SaveToFile(*Sim, GameVersion(), SlotPath(Slot), Error))
	{
		OutMessage = Error;
		return false;
	}
	OutMessage = FString::Printf(TEXT("salvo em %s"), *SlotPath(Slot));
	return true;
}

bool UQuadraCitySubsystem::LoadGame(const FString& Slot, FString& OutMessage)
{
	if (!Sim.IsValid())
	{
		OutMessage = TEXT("não há partida rodando");
		return false;
	}
	if (!IsValidSlot(Slot))
	{
		OutMessage = FString::Printf(TEXT("nome de save inválido \"%s\""), *Slot);
		return false;
	}
	FString Error;
	if (!QuadraSave::LoadFromFile(*Sim, SlotPath(Slot), Error))
	{
		OutMessage = Error;
		return false;
	}
	OutMessage = FString::Printf(TEXT("carregado de %s"), *SlotPath(Slot));
	return true;
}

bool UQuadraCitySubsystem::ReloadData(FString& OutMessage)
{
	TArray<FString> Errors;
	FCityData Data;
	FQuadraPresentationConfig NewPresentation;
	const bool bSimOk = FCityData::LoadFromDirectory(DataDirectory(), Data, Errors);
	const bool bPresentationOk = FQuadraPresentationConfig::LoadFromDirectory(DataDirectory(), NewPresentation, Errors);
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
	DataErrors.Reset();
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
