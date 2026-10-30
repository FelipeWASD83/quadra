#include "Weather.h"
#include "DataReader.h"
#include "Serialization/Archive.h"

bool FWeatherConfig::Parse(const FString& Text, FWeatherConfig& Out, TArray<FString>& OutErrors)
{
	FDataReader R(TEXT("clima.json"), OutErrors);
	const int32 Before = OutErrors.Num();
	const TSharedPtr<FJsonObject> Root = R.ParseText(Text);
	if (!Root.IsValid())
	{
		return false;
	}
	FWeatherConfig C;
	R.OnlyFields(Root, TEXT(""), { TEXT("tempos"), TEXT("inicial"), TEXT("duracao_min_passos"), TEXT("duracao_max_passos"), TEXT("transicao_passos") });
	TArray<TSharedPtr<FJsonValue>> Items;
	if (R.Array(Root, TEXT(""), TEXT("tempos"), 1, 16, Items))
	{
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			const FString P = FDataReader::Index(TEXT("tempos"), i);
			const TSharedPtr<FJsonObject> Item = Items[i].IsValid() ? Items[i]->AsObject() : nullptr;
			if (!Item.IsValid())
			{
				R.Error(P, TEXT("esperado objeto"));
				continue;
			}
			R.OnlyFields(Item, P, { TEXT("id"), TEXT("chuva"), TEXT("neve"), TEXT("neblina"), TEXT("nuvens"), TEXT("raios_por_minuto"), TEXT("velocidade_transito"), TEXT("peso_por_mes") });
			FWeatherState S;
			R.String(Item, P, TEXT("id"), S.Id);
			R.Number(Item, P, TEXT("chuva"), 0.0, 1.0, S.Rain);
			R.Number(Item, P, TEXT("neve"), 0.0, 1.0, S.Snow);
			R.Number(Item, P, TEXT("neblina"), 0.0, 1.0, S.Fog);
			R.Number(Item, P, TEXT("nuvens"), 0.0, 1.0, S.Clouds);
			R.Number(Item, P, TEXT("raios_por_minuto"), 0.0, 120.0, S.Lightning);
			R.Number(Item, P, TEXT("velocidade_transito"), 0.1, 1.0, S.TrafficSpeed);
			TArray<TSharedPtr<FJsonValue>> Weights;
			if (R.Array(Item, P, TEXT("peso_por_mes"), 12, 12, Weights))
			{
				for (int32 m = 0; m < 12; ++m)
				{
					double W = 0.0;
					if (!Weights[m].IsValid() || !Weights[m]->TryGetNumber(W) || W < 0.0 || W > 100.0)
					{
						R.Error(FDataReader::Index(FDataReader::Join(P, TEXT("peso_por_mes")), m), TEXT("esperado número de 0 a 100"));
					}
					S.MonthWeight[m] = W;
				}
			}
			if (C.Find(S.Id) != INDEX_NONE)
			{
				R.Error(FDataReader::Join(P, TEXT("id")), FString::Printf(TEXT("\"%s\" repetido"), *S.Id));
			}
			C.States.Add(S);
		}
	}
	FString InitialId;
	if (R.String(Root, TEXT(""), TEXT("inicial"), InitialId))
	{
		C.Initial = C.Find(InitialId);
		if (C.Initial == INDEX_NONE)
		{
			R.Error(TEXT("inicial"), FString::Printf(TEXT("\"%s\" não está em tempos"), *InitialId));
			C.Initial = 0;
		}
	}
	R.Integer32(Root, TEXT(""), TEXT("duracao_min_passos"), 1, 10000000, C.MinSteps);
	R.Integer32(Root, TEXT(""), TEXT("duracao_max_passos"), 1, 10000000, C.MaxSteps);
	if (C.MaxSteps < C.MinSteps)
	{
		R.Error(TEXT("duracao_max_passos"), TEXT("menor que duracao_min_passos"));
	}
	R.Integer32(Root, TEXT(""), TEXT("transicao_passos"), 1, 100000, C.TransitionSteps);
	for (int32 m = 0; m < 12 && C.States.Num() > 0; ++m)
	{
		double Total = 0.0;
		for (const FWeatherState& S : C.States)
		{
			Total += S.MonthWeight[m];
		}
		if (Total <= 0.0)
		{
			R.Error(TEXT("tempos"), FString::Printf(TEXT("nenhum tempo com peso no mês %d"), m + 1));
		}
	}
	if (OutErrors.Num() != Before)
	{
		return false;
	}
	Out = MoveTemp(C);
	return true;
}

void FWeather::Reset(const FWeatherConfig& Config, int32 Seed)
{
	Random.Initialize(Seed ^ 0x7E47E2);
	Current = Previous = FMath::Clamp(Config.Initial, 0, FMath::Max(0, Config.States.Num() - 1));
	BlendStep = Config.TransitionSteps;
	StepsLeft = Config.MaxSteps;
}

void FWeather::Step(const FWeatherConfig& Config, int32 Month)
{
	BlendStep = FMath::Min(BlendStep + 1, Config.TransitionSteps);
	if (Config.States.Num() == 0 || --StepsLeft > 0)
	{
		return;
	}
	const int32 M = FMath::Clamp(Month, 1, 12) - 1;
	double Total = 0.0;
	for (const FWeatherState& S : Config.States)
	{
		Total += S.MonthWeight[M];
	}
	double Pick = Random.GetFraction() * Total;
	int32 Next = Config.States.Num() - 1;
	for (int32 i = 0; i < Config.States.Num(); ++i)
	{
		Pick -= Config.States[i].MonthWeight[M];
		if (Pick < 0.0)
		{
			Next = i;
			break;
		}
	}
	StepsLeft = Random.RandRange(Config.MinSteps, Config.MaxSteps);
	if (Next != Current)
	{
		Previous = Current;
		Current = Next;
		BlendStep = 0;
	}
}

bool FWeather::Force(const FWeatherConfig& Config, int32 State)
{
	if (!Config.States.IsValidIndex(State))
	{
		return false;
	}
	if (State != Current)
	{
		Previous = Current;
		Current = State;
		BlendStep = 0;
	}
	StepsLeft = Config.MaxSteps;
	return true;
}

double FWeather::GetBlend(const FWeatherConfig& Config) const
{
	return Config.TransitionSteps > 0 ? FMath::Clamp(BlendStep / double(Config.TransitionSteps), 0.0, 1.0) : 1.0;
}

FWeatherMix FWeather::GetMix(const FWeatherConfig& Config) const
{
	FWeatherMix Mix;
	if (!Config.States.IsValidIndex(Current) || !Config.States.IsValidIndex(Previous))
	{
		return Mix;
	}
	const FWeatherState& A = Config.States[Previous];
	const FWeatherState& B = Config.States[Current];
	// Suave nas pontas: a chuva engrossa e afina sem degrau.
	const double T = FMath::SmoothStep(0.0, 1.0, GetBlend(Config));
	Mix.Rain = FMath::Lerp(A.Rain, B.Rain, T);
	Mix.Snow = FMath::Lerp(A.Snow, B.Snow, T);
	Mix.Fog = FMath::Lerp(A.Fog, B.Fog, T);
	Mix.Clouds = FMath::Lerp(A.Clouds, B.Clouds, T);
	Mix.Lightning = FMath::Lerp(A.Lightning, B.Lightning, T);
	Mix.TrafficSpeed = FMath::Lerp(A.TrafficSpeed, B.TrafficSpeed, T);
	return Mix;
}

void FWeather::SerializeSave(FArchive& Ar)
{
	int32 Seed = Random.GetCurrentSeed();
	Ar << Current << Previous << BlendStep << StepsLeft << Seed;
	if (Ar.IsLoading())
	{
		Random.Initialize(Seed);
	}
}

void FWeather::WriteState(FArchive& Ar) const
{
	const_cast<FWeather*>(this)->SerializeSave(Ar);
}
