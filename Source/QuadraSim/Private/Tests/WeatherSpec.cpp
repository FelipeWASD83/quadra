#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Weather.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

BEGIN_DEFINE_SPEC(FQuadraWeatherSpec, "Quadra.Sim.Weather", QUADRA_TEST_FLAGS)
	FWeatherConfig Config;

	FWeatherConfig MakeConfig() const
	{
		FWeatherConfig C;
		FWeatherState Clear;
		Clear.Id = TEXT("limpo");
		FWeatherState Rain;
		Rain.Id = TEXT("chuva");
		Rain.Rain = 1.0;
		Rain.TrafficSpeed = 0.8;
		FWeatherState Snow;
		Snow.Id = TEXT("neve");
		Snow.Snow = 1.0;
		Snow.TrafficSpeed = 0.7;
		for (int32 m = 0; m < 12; ++m)
		{
			// Neve só em julho (mês 7).
			Snow.MonthWeight[m] = m == 6 ? 5.0 : 0.0;
		}
		C.States = { Clear, Rain, Snow };
		C.MinSteps = 10;
		C.MaxSteps = 30;
		C.TransitionSteps = 100;
		return C;
	}
END_DEFINE_SPEC(FQuadraWeatherSpec)

void FQuadraWeatherSpec::Define()
{
	BeforeEach([this]() { Config = MakeConfig(); });

	It(TEXT("a mesma semente dá a mesma sequência de tempos"), [this]()
	{
		FWeather A, B;
		A.Reset(Config, 42);
		B.Reset(Config, 42);
		FString SeqA, SeqB;
		for (int32 Step = 0; Step < 4000; ++Step)
		{
			A.Step(Config, 1 + (Step / 300) % 12);
			B.Step(Config, 1 + (Step / 300) % 12);
			if (Step % 20 == 0)
			{
				SeqA += FString::FromInt(A.GetCurrent());
				SeqB += FString::FromInt(B.GetCurrent());
			}
		}
		TestEqual(TEXT("sequência"), SeqA, SeqB);
		TestTrue(TEXT("o tempo muda ao longo dos dias"), SeqA.Contains(TEXT("1")) && SeqA.Contains(TEXT("0")));
	});

	It(TEXT("o peso do mês manda: neve só cai no mês que tem peso"), [this]()
	{
		FWeather W;
		W.Reset(Config, 7);
		int32 SnowOutside = 0, SnowInJuly = 0;
		int32 Before = W.GetCurrent();
		for (int32 Step = 0; Step < 60000; ++Step)
		{
			const int32 Month = 1 + (Step / 500) % 12;
			W.Step(Config, Month);
			// Conta quando a neve começa: o sorteio é do mês daquele dia.
			if (W.GetCurrent() == 2 && Before != 2)
			{
				(Month == 7 ? SnowInJuly : SnowOutside)++;
			}
			Before = W.GetCurrent();
		}
		TestTrue(FString::Printf(TEXT("neve começando em julho (%d vezes)"), SnowInJuly), SnowInJuly > 0);
		TestEqual(TEXT("neve começando fora de julho"), SnowOutside, 0);
	});

	It(TEXT("a troca é suave: a chuva chega aos poucos em transicao_passos"), [this]()
	{
		// Tempo longo: aqui só a mistura interessa, sem sorteio de outro tempo no meio.
		Config.MinSteps = Config.MaxSteps = 100000;
		FWeather W;
		W.Reset(Config, 1);
		TestEqual(TEXT("começa limpo"), W.GetMix(Config).Rain, 0.0);
		TestTrue(TEXT("força a chuva"), W.Force(Config, 1));
		TestEqual(TEXT("logo depois ainda seco"), W.GetMix(Config).Rain, 0.0);
		for (int32 i = 0; i < 50; ++i)
		{
			W.Step(Config, 1);
		}
		const double Half = W.GetMix(Config).Rain;
		TestTrue(FString::Printf(TEXT("no meio, meia chuva (%.2f)"), Half), Half > 0.3 && Half < 0.7);
		for (int32 i = 0; i < 60; ++i)
		{
			W.Step(Config, 1);
		}
		TestEqual(TEXT("no fim, chuva cheia"), W.GetMix(Config).Rain, 1.0);
		TestEqual(TEXT("e o trânsito mais devagar"), W.GetMix(Config).TrafficSpeed, 0.8, 1e-9);
		TestFalse(TEXT("tempo que não existe é recusado"), W.Force(Config, 9));
	});

	It(TEXT("o save guarda o tempo e o sorteio dele"), [this]()
	{
		FWeather W;
		W.Reset(Config, 3);
		W.Force(Config, 1);
		for (int32 i = 0; i < 37; ++i)
		{
			W.Step(Config, 3);
		}
		TArray<uint8> Bytes;
		FMemoryWriter Writer(Bytes);
		W.SerializeSave(Writer);
		FWeather Loaded;
		FMemoryReader Reader(Bytes);
		Loaded.SerializeSave(Reader);
		TestEqual(TEXT("mesma mistura"), Loaded.GetMix(Config).Rain, W.GetMix(Config).Rain);
		FString A, B;
		for (int32 Step = 0; Step < 400; ++Step)
		{
			W.Step(Config, 3);
			Loaded.Step(Config, 3);
			A += FString::FromInt(W.GetCurrent());
			B += FString::FromInt(Loaded.GetCurrent());
		}
		TestEqual(TEXT("mesmos dias seguintes"), A, B);
	});

	It(TEXT("o clima.json é conferido"), [this]()
	{
		FWeatherConfig Out;
		TArray<FString> Errors;
		TestFalse(TEXT("inicial que não existe"), FWeatherConfig::Parse(TEXT("{\"tempos\":[{\"id\":\"limpo\",\"chuva\":0,\"neve\":0,\"neblina\":0,\"nuvens\":0,\"raios_por_minuto\":0,\"velocidade_transito\":1,\"peso_por_mes\":[1,1,1,1,1,1,1,1,1,1,1,1]}],\"inicial\":\"sol\",\"duracao_min_passos\":10,\"duracao_max_passos\":20,\"transicao_passos\":10}"), Out, Errors));
		TestTrue(TEXT("aponta o inicial"), QuadraTest::AnyErrorContains(Errors, TEXT("inicial")));
		Errors.Reset();
		TestFalse(TEXT("mês sem nenhum peso"), FWeatherConfig::Parse(TEXT("{\"tempos\":[{\"id\":\"limpo\",\"chuva\":0,\"neve\":0,\"neblina\":0,\"nuvens\":0,\"raios_por_minuto\":0,\"velocidade_transito\":1,\"peso_por_mes\":[1,1,1,1,1,0,1,1,1,1,1,1]}],\"inicial\":\"limpo\",\"duracao_min_passos\":10,\"duracao_max_passos\":20,\"transicao_passos\":10}"), Out, Errors));
		TestTrue(TEXT("aponta o mês"), QuadraTest::AnyErrorContains(Errors, TEXT("mês 6")));
	});
}

#endif
