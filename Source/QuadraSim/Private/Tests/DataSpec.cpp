#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DataReader.h"
#include "Misc/Paths.h"

BEGIN_DEFINE_SPEC(FQuadraDataSpec, "Quadra.Sim.Data", QUADRA_TEST_FLAGS)
	TArray<FString> Errors;

	bool Parse(const FString& Text)
	{
		Errors.Reset();
		FGeneralConfig Config;
		return FCityData::ParseGeneral(Text, Config, Errors);
	}

	void ExpectError(const FString& Text, const FString& Fragment)
	{
		TestFalse(TEXT("arquivo recusado"), Parse(Text));
		TestTrue(FString::Printf(TEXT("erro com \"%s\" (veio: %s)"), *Fragment, *FString::Join(Errors, TEXT(" | "))),
			QuadraTest::AnyErrorContains(Errors, Fragment));
	}

	static TSharedPtr<FJsonObject> Time(const TSharedPtr<FJsonObject>& Root)
	{
		return Root->GetObjectField(TEXT("tempo"));
	}

	static TSharedPtr<FJsonObject> Speed(const TSharedPtr<FJsonObject>& Root, int32 Index)
	{
		return Time(Root)->GetArrayField(TEXT("velocidades"))[Index]->AsObject();
	}
END_DEFINE_SPEC(FQuadraDataSpec)

void FQuadraDataSpec::Define()
{
	It(TEXT("os dados do jogo (Data/) carregam sem erro"), [this]()
	{
		FCityData Data;
		TArray<FString> LoadErrors;
		const bool bOk = FCityData::LoadFromDirectory(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")), Data, LoadErrors);
		TestTrue(FString::Printf(TEXT("Data/ carregou (%s)"), *FString::Join(LoadErrors, TEXT(" | "))), bOk);
		TestEqual(TEXT("sete velocidades (pausa a 50x)"), Data.General.Speeds.Num(), 7);
		TestTrue(TEXT("orçamento de tempo da simulação ligado"), Data.General.StepBudgetMs > 0.0);
	});

	It(TEXT("os dados de teste carregam com os valores do arquivo"), [this]()
	{
		const FCityData Data = QuadraTest::LoadFixture(*this);
		TestEqual(TEXT("passos por dia"), Data.General.StepsPerDay, 10);
		TestEqual(TEXT("dinheiro inicial"), Data.General.StartMoney, int64(1000));
		TestEqual(TEXT("data inicial"), Data.General.StartDate, FDateTime(2031, 1, 30));
		TestEqual(TEXT("velocidade inicial é 1x"), Data.General.Speeds[Data.General.InitialSpeedIndex].Id, FString(TEXT("1x")));
	});

	It(TEXT("campo faltando é recusado com o caminho"), [this]()
	{
		ExpectError(QuadraTest::MutateGeneral([](const TSharedPtr<FJsonObject>& Root) { Time(Root)->RemoveField(TEXT("passos_por_dia")); }),
			TEXT("tempo.passos_por_dia: campo obrigatório faltando"));
	});

	It(TEXT("número fora da faixa é recusado"), [this]()
	{
		ExpectError(QuadraTest::MutateGeneral([](const TSharedPtr<FJsonObject>& Root) { Time(Root)->SetNumberField(TEXT("passos_por_dia"), 0); }),
			TEXT("tempo.passos_por_dia: fora da faixa"));
	});

	It(TEXT("inteiro com fração é recusado"), [this]()
	{
		ExpectError(QuadraTest::MutateGeneral([](const TSharedPtr<FJsonObject>& Root) { Time(Root)->SetNumberField(TEXT("passos_por_dia"), 10.5); }),
			TEXT("esperado número inteiro"));
	});

	It(TEXT("tipo errado é recusado"), [this]()
	{
		ExpectError(QuadraTest::MutateGeneral([](const TSharedPtr<FJsonObject>& Root) { Time(Root)->SetStringField(TEXT("passo_s"), TEXT("rápido")); }),
			TEXT("tempo.passo_s: esperado número"));
	});

	It(TEXT("id repetido é recusado"), [this]()
	{
		ExpectError(QuadraTest::MutateGeneral([](const TSharedPtr<FJsonObject>& Root) { Speed(Root, 2)->SetStringField(TEXT("id"), TEXT("1x")); }),
			TEXT("tempo.velocidades[2].id: id repetido"));
	});

	It(TEXT("campo desconhecido é recusado"), [this]()
	{
		ExpectError(QuadraTest::MutateGeneral([](const TSharedPtr<FJsonObject>& Root) { Time(Root)->SetNumberField(TEXT("passos_por_diaa"), 10); }),
			TEXT("tempo.passos_por_diaa: campo desconhecido"));
	});

	It(TEXT("velocidade inicial que não existe é recusada"), [this]()
	{
		ExpectError(QuadraTest::MutateGeneral([](const TSharedPtr<FJsonObject>& Root) { Time(Root)->SetStringField(TEXT("velocidade_inicial"), TEXT("8x")); }),
			TEXT("tempo.velocidade_inicial"));
	});

	It(TEXT("sem velocidade de pausa é recusado"), [this]()
	{
		ExpectError(QuadraTest::MutateGeneral([](const TSharedPtr<FJsonObject>& Root) { Speed(Root, 0)->SetNumberField(TEXT("multiplicador"), 0.5); }),
			TEXT("pausa"));
	});

	It(TEXT("data que não existe é recusada"), [this]()
	{
		ExpectError(QuadraTest::MutateGeneral([](const TSharedPtr<FJsonObject>& Root)
		{
			const TSharedPtr<FJsonObject> Date = Time(Root)->GetObjectField(TEXT("data_inicial"));
			Date->SetNumberField(TEXT("mes"), 2);
			Date->SetNumberField(TEXT("dia"), 31);
		}), TEXT("tempo.data_inicial.dia"));
	});

	It(TEXT("cor inválida é recusada"), [this]()
	{
		// Cor só aparece nos JSON de apresentação, mas o leitor é o mesmo: testo direto nele.
		TArray<FString> ColorErrors;
		FDataReader Reader(TEXT("visual.json"), ColorErrors);
		const TSharedPtr<FJsonObject> Root = Reader.ParseText(TEXT("{\"cor\": \"#12345\"}"));
		FLinearColor Color;
		TestFalse(TEXT("cor curta recusada"), Reader.Color(Root, TEXT(""), TEXT("cor"), Color));
		TestTrue(TEXT("mensagem de cor"), QuadraTest::AnyErrorContains(ColorErrors, TEXT("visual.json: cor: esperado cor")));
	});

	It(TEXT("JSON quebrado é recusado"), [this]()
	{
		ExpectError(TEXT("{ \"mapa\": "), TEXT("JSON inválido"));
	});

	It(TEXT("erro não deixa dado pela metade"), [this]()
	{
		FGeneralConfig Config;
		Config.CellsPerSide = 1234;
		TArray<FString> ParseErrors;
		const FString Broken = QuadraTest::MutateGeneral([](const TSharedPtr<FJsonObject>& Root) { Time(Root)->SetNumberField(TEXT("passos_por_dia"), -5); });
		FCityData::ParseGeneral(Broken, Config, ParseErrors);
		TestEqual(TEXT("valor anterior intacto"), Config.CellsPerSide, 1234);
	});
}

#endif
