#include "CityData.h"
#include "DataReader.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	const TCHAR* GeneralFile = TEXT("geral.json");

	void ReadSpeeds(FDataReader& R, const TSharedPtr<FJsonObject>& Time, FGeneralConfig& Out)
	{
		TArray<TSharedPtr<FJsonValue>> Items;
		if (!R.Array(Time, TEXT("tempo"), TEXT("velocidades"), 2, 8, Items))
		{
			return;
		}
		const FString ListPath = TEXT("tempo.velocidades");
		bool bHasPause = false;
		bool bHasRunning = false;
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			const FString ItemPath = FDataReader::Index(ListPath, i);
			const TSharedPtr<FJsonObject> Item = Items[i].IsValid() ? Items[i]->AsObject() : nullptr;
			if (!Item.IsValid())
			{
				R.Error(ItemPath, TEXT("esperado objeto"));
				continue;
			}
			R.OnlyFields(Item, ItemPath, { TEXT("id"), TEXT("multiplicador") });
			FSpeedDef Speed;
			if (!R.String(Item, ItemPath, TEXT("id"), Speed.Id) || !R.Number(Item, ItemPath, TEXT("multiplicador"), 0.0, 64.0, Speed.Multiplier))
			{
				continue;
			}
			if (Out.Speeds.ContainsByPredicate([&Speed](const FSpeedDef& Other) { return Other.Id == Speed.Id; }))
			{
				R.Error(FDataReader::Join(ItemPath, TEXT("id")), FString::Printf(TEXT("id repetido \"%s\""), *Speed.Id));
				continue;
			}
			bHasPause |= Speed.Multiplier == 0.0;
			bHasRunning |= Speed.Multiplier > 0.0;
			Out.Speeds.Add(Speed);
		}
		if (!bHasPause || !bHasRunning)
		{
			R.Error(ListPath, TEXT("precisa de uma velocidade com multiplicador 0 (pausa) e de pelo menos uma acima de 0"));
		}
	}
}

bool FCityData::ParseGeneral(const FString& Text, FGeneralConfig& Out, TArray<FString>& OutErrors)
{
	FDataReader R(GeneralFile, OutErrors);
	const TSharedPtr<FJsonObject> Root = R.ParseText(Text);
	if (!Root.IsValid())
	{
		return false;
	}
	R.OnlyFields(Root, TEXT(""), { TEXT("mapa"), TEXT("tempo"), TEXT("partida") });

	FGeneralConfig Config;

	TSharedPtr<FJsonObject> Map;
	if (R.Object(Root, TEXT(""), TEXT("mapa"), Map))
	{
		R.OnlyFields(Map, TEXT("mapa"), { TEXT("tamanho_celula_m"), TEXT("celulas_por_lado") });
		R.Number(Map, TEXT("mapa"), TEXT("tamanho_celula_m"), 1.0, 64.0, Config.CellSizeM);
		R.Integer32(Map, TEXT("mapa"), TEXT("celulas_por_lado"), 10, 4000, Config.CellsPerSide);
	}

	TSharedPtr<FJsonObject> Time;
	if (R.Object(Root, TEXT(""), TEXT("tempo"), Time))
	{
		R.OnlyFields(Time, TEXT("tempo"), { TEXT("passo_s"), TEXT("passos_por_dia"), TEXT("max_passos_por_quadro"),
			TEXT("data_inicial"), TEXT("velocidades"), TEXT("velocidade_inicial") });
		R.Number(Time, TEXT("tempo"), TEXT("passo_s"), 0.005, 1.0, Config.StepSeconds);
		R.Integer32(Time, TEXT("tempo"), TEXT("passos_por_dia"), 1, 100000, Config.StepsPerDay);
		R.Integer32(Time, TEXT("tempo"), TEXT("max_passos_por_quadro"), 1, 1000, Config.MaxStepsPerFrame);

		TSharedPtr<FJsonObject> Date;
		if (R.Object(Time, TEXT("tempo"), TEXT("data_inicial"), Date))
		{
			const FString DatePath = TEXT("tempo.data_inicial");
			R.OnlyFields(Date, DatePath, { TEXT("ano"), TEXT("mes"), TEXT("dia") });
			int32 Year = 0, Month = 0, Day = 0;
			if (R.Integer32(Date, DatePath, TEXT("ano"), 1, 9000, Year)
				&& R.Integer32(Date, DatePath, TEXT("mes"), 1, 12, Month)
				&& R.Integer32(Date, DatePath, TEXT("dia"), 1, 31, Day))
			{
				if (Day > FDateTime::DaysInMonth(Year, Month))
				{
					R.Error(FDataReader::Join(DatePath, TEXT("dia")), FString::Printf(TEXT("o mês %d de %d não tem dia %d"), Month, Year, Day));
				}
				else
				{
					Config.StartDate = FDateTime(Year, Month, Day);
				}
			}
		}

		ReadSpeeds(R, Time, Config);

		FString InitialSpeed;
		if (R.String(Time, TEXT("tempo"), TEXT("velocidade_inicial"), InitialSpeed) && Config.Speeds.Num() > 0)
		{
			Config.InitialSpeedIndex = Config.Speeds.IndexOfByPredicate([&InitialSpeed](const FSpeedDef& Speed) { return Speed.Id == InitialSpeed; });
			if (Config.InitialSpeedIndex == INDEX_NONE)
			{
				R.Error(TEXT("tempo.velocidade_inicial"), FString::Printf(TEXT("\"%s\" não está em tempo.velocidades"), *InitialSpeed));
			}
		}
	}

	TSharedPtr<FJsonObject> Game;
	if (R.Object(Root, TEXT(""), TEXT("partida"), Game))
	{
		R.OnlyFields(Game, TEXT("partida"), { TEXT("dinheiro_inicial"), TEXT("moeda"), TEXT("semente") });
		R.Integer(Game, TEXT("partida"), TEXT("dinheiro_inicial"), -1000000000000LL, 1000000000000LL, Config.StartMoney);
		R.String(Game, TEXT("partida"), TEXT("moeda"), Config.Currency);
		R.Integer32(Game, TEXT("partida"), TEXT("semente"), 0, MAX_int32, Config.Seed);
	}

	if (R.ErrorCount() > 0)
	{
		return false;
	}
	Out = MoveTemp(Config);
	return true;
}

bool FCityData::LoadFromDirectory(const FString& Directory, FCityData& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	FCityData Loaded;

	FString GeneralText;
	if (!FFileHelper::LoadFileToString(GeneralText, *FPaths::Combine(Directory, GeneralFile)))
	{
		OutErrors.Add(FString::Printf(TEXT("%s: arquivo não encontrado em %s"), GeneralFile, *Directory));
	}
	else
	{
		ParseGeneral(GeneralText, Loaded.General, OutErrors);
	}

	if (OutErrors.Num() > ErrorsBefore)
	{
		return false;
	}
	Out = MoveTemp(Loaded);
	return true;
}
