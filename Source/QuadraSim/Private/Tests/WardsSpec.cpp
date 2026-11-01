#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySave.h"
#include "CitySimulation.h"
#include "EconomyCommands.h"
#include "RoadCommands.h"
#include "WardCommands.h"
#include "ZoneCommands.h"

/** Distritos (ciclo 16): imposto e políticas só dentro da área desenhada. */
BEGIN_DEFINE_SPEC(FQuadraWardsSpec, "Quadra.Sim.Distritos", QUADRA_TEST_FLAGS)
	FCityData Data;
	int32 Health = INDEX_NONE;

	/** Rua, utilidades e um bairro de casas cheio. */
	void Build(FCitySimulation& City)
	{
		City.StartNew(Data);
		City.AddMoney(1000000);
		FRoadRequest Request;
		Request.From = FVector2D(-200, 0);
		Request.To = FVector2D(200, 0);
		City.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		QuadraTest::PlaceUtilities(City, FVector2D(-180, -6), FVector2D(-120, -6));
		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-140, 1), FVector2D(200, 40)), Data.Zones.FindType(TEXT("residencial"))));
		City.Enqueue(MakeUnique<FCmdGrowBuildings>(100, Data.Zones.FindType(TEXT("residencial"))));
		City.ApplyPendingCommands();
		// Os moradores no lote seguinte: a economia só recalcula no fim do lote.
		City.Enqueue(MakeUnique<FCmdAddResidents>(100000));
		City.ApplyPendingCommands();
		City.RefreshServices();
	}

	void Run(FCitySimulation& City, TUniquePtr<FCityCommand> Command)
	{
		const FCommandResult Check = City.Preview(*Command);
		TestTrue(FString::Printf(TEXT("%s (%s)"), *Command->Describe(), *Check.Reason.ToString()), Check.bOk);
		City.Enqueue(MoveTemp(Command));
		City.ApplyPendingCommands();
		City.RefreshServices();
	}
END_DEFINE_SPEC(FQuadraWardsSpec)

void FQuadraWardsSpec::Define()
{
	BeforeEach([this]()
	{
		Data = QuadraTest::LoadFixture(*this);
		// Os dados de teste não marcam política de distrito: a saúde gratuita passa a valer em distrito.
		Health = Data.Politics.FindPolicy(TEXT("saude_gratuita"));
		if (Data.Politics.Policies.IsValidIndex(Health))
		{
			Data.Politics.Policies[Health].bWard = true;
		}
	});

	It(TEXT("o imposto do distrito soma na receita só de quem está dentro"), [this]()
	{
		FCitySimulation City;
		Build(City);
		const int64 Before = City.GetEconomy().GetProjection().Income();
		Run(City, MakeUnique<FCmdDrawWard>(FBox2D(FVector2D(0, 0), FVector2D(200, 60))));
		TestEqual(TEXT("um distrito"), City.GetWards().Count(), 1);
		TestEqual(TEXT("distrito sem ajuste não muda nada"), City.GetEconomy().GetProjection().Income(), Before);
		Run(City, MakeUnique<FCmdSetWardTax>(0, 5));
		const int64 Raised = City.GetEconomy().GetProjection().Income();
		TestTrue(FString::Printf(TEXT("com +5 pontos no distrito a receita sobe (%lld -> %lld)"), Before, Raised), Raised > Before);
		// A cidade inteira com +5 renderia mais: o distrito pega só metade da rua.
		FCitySimulation Whole;
		Build(Whole);
		Run(Whole, MakeUnique<FCmdDrawWard>(FBox2D(FVector2D(-200, 0), FVector2D(200, 60))));
		Run(Whole, MakeUnique<FCmdSetWardTax>(0, 5));
		TestTrue(TEXT("o distrito da rua inteira rende mais que o de meia rua"), Whole.GetEconomy().GetProjection().Income() > Raised);
	});

	It(TEXT("a política do distrito deixa quem está dentro mais feliz e custa pela parte da população"), [this]()
	{
		if (!TestTrue(TEXT("a saúde gratuita existe nos dados de teste"), Data.Politics.Policies.IsValidIndex(Health)))
		{
			return;
		}
		FCitySimulation Plain, Local;
		Build(Plain);
		Build(Local);
		Run(Local, MakeUnique<FCmdDrawWard>(FBox2D(FVector2D(0, 0), FVector2D(200, 60))));
		Run(Local, MakeUnique<FCmdSetWardPolicy>(0, Health, true));
		const int64 Cost = Local.GetEconomy().GetProjection().PolicyCost - Plain.GetEconomy().GetProjection().PolicyCost;
		const int64 Full = Data.Politics.Policies[Health].CostPerMonth;
		TestTrue(FString::Printf(TEXT("custa uma parte do preço cheio (%lld de %lld)"), Cost, Full), Cost > 0 && Cost < Full);
		TestTrue(TEXT("e nunca menos que o mínimo"), Cost >= FMath::RoundToInt64(Full * FCityWards::MinCostShare) - 1);
		for (int32 i = 0; i < 2 * Data.General.StepsPerDay; ++i)
		{
			Plain.Step();
			Local.Step();
		}
		TestTrue(FString::Printf(TEXT("a felicidade da cidade sobe com a política no distrito (%.4f -> %.4f)"), Plain.GetPolitics().GetHappiness(), Local.GetPolitics().GetHappiness()),
			Local.GetPolitics().GetHappiness() > Plain.GetPolitics().GetHappiness());
	});

	It(TEXT("recusa área pequena, ajuste fora da faixa e política que é só da cidade"), [this]()
	{
		FCitySimulation City;
		Build(City);
		TestFalse(TEXT("área de 10 m"), City.Preview(FCmdDrawWard(FBox2D(FVector2D(0, 0), FVector2D(10, 10)))).bOk);
		Run(City, MakeUnique<FCmdDrawWard>(FBox2D(FVector2D(0, 0), FVector2D(200, 60))));
		TestFalse(TEXT("+6 pontos"), City.Preview(FCmdSetWardTax(0, 6)).bOk);
		const int32 Press = Data.Politics.FindPolicy(TEXT("imprensa_livre"));
		TestFalse(TEXT("imprensa livre é da cidade inteira"), City.Preview(FCmdSetWardPolicy(0, Press, true)).bOk);
		TestFalse(TEXT("distrito que não existe"), City.Preview(FCmdSetWardTax(5, 1)).bOk);
		// Teto: o painel mostra todos; passado dele, só somando área a um que existe.
		for (int32 i = City.GetWards().Count(); i < FCityWards::MaxWards; ++i)
		{
			Run(City, MakeUnique<FCmdDrawWard>(FBox2D(FVector2D(-200 + i * 10, 100), FVector2D(-150 + i * 10, 150))));
		}
		TestFalse(TEXT("distrito além do teto"), City.Preview(FCmdDrawWard(FBox2D(FVector2D(0, 200), FVector2D(50, 250)))).bOk);
		TestTrue(TEXT("mas somar área a um que existe ainda dá"), City.Preview(FCmdDrawWard(FBox2D(FVector2D(0, 200), FVector2D(50, 250)), 0)).bOk);
	});

	It(TEXT("o save guarda os distritos, e tirar um volta tudo ao normal"), [this]()
	{
		FCitySimulation City;
		Build(City);
		const int64 Before = City.GetEconomy().GetProjection().Income();
		Run(City, MakeUnique<FCmdDrawWard>(FBox2D(FVector2D(0, 0), FVector2D(200, 60))));
		Run(City, MakeUnique<FCmdDrawWard>(FBox2D(FVector2D(-140, 0), FVector2D(-60, 60)), 0));
		Run(City, MakeUnique<FCmdSetWardTax>(0, -3));
		TArray<uint8> Bytes;
		QuadraSave::Write(City, TEXT("12.11.0"), Bytes);
		FCitySimulation Loaded;
		Loaded.StartNew(Data);
		FText Error;
		TestTrue(FString::Printf(TEXT("leu (%s)"), *Error.ToString()), QuadraSave::Read(Loaded, Bytes, Error));
		TestEqual(TEXT("o distrito voltou com as duas áreas"), Loaded.GetWards().IsAlive(0) ? Loaded.GetWards().Get(0).Areas.Num() : 0, 2);
		TestEqual(TEXT("e o ajuste"), Loaded.GetWards().IsAlive(0) ? Loaded.GetWards().Get(0).TaxDelta : 0, -3);
		TestEqual(TEXT("mesmo estado"), QuadraSave::HashState(Loaded), QuadraSave::HashState(City));
		Run(City, MakeUnique<FCmdRemoveWard>(0));
		TestEqual(TEXT("sem o distrito, a receita volta"), City.GetEconomy().GetProjection().Income(), Before);
	});
}

#endif
