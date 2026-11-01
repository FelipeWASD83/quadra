#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ClassCommands.h"
#include "EconomyCommands.h"
#include "CitySimulation.h"
#include "RoadCommands.h"
#include "ZoneCommands.h"
#include "Misc/Paths.h"

/**
 * Densidade (ciclo 11): zona que usa os prédios de outra, só numa faixa de nível. Os dados de teste não têm; cada
 * teste acrescenta as zonas no próprio FCityData.
 */
BEGIN_DEFINE_SPEC(FQuadraDensitySpec, "Quadra.Sim.Densidade", QUADRA_TEST_FLAGS)
	FCityData Data;
	int32 High = INDEX_NONE;
	int32 Low = INDEX_NONE;

	/** Rua em y = 0 com a faixa de cima pintada da zona e crescida. */
	void Grow(FCitySimulation& City, int32 Zone)
	{
		FRoadRequest Request;
		Request.From = FVector2D(-96, 0);
		Request.To = FVector2D(96, 0);
		City.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-100, 1), FVector2D(100, 40)), Zone));
		City.Enqueue(MakeUnique<FCmdGrowBuildings>(40, Zone));
		City.ApplyPendingCommands();
		City.RefreshServices();
	}
END_DEFINE_SPEC(FQuadraDensitySpec)

void FQuadraDensitySpec::Define()
{
	BeforeEach([this]()
	{
		Data = QuadraTest::LoadFixture(*this);
		const int32 Housing = Data.Zones.FindType(TEXT("residencial"));
		FZoneType Dense;
		Dense.Id = TEXT("residencial_alto");
		Dense.Name = TEXT("Residencial alto");
		Dense.Role = EZoneRole::Housing;
		Dense.BuildingZone = Housing;
		Dense.MinLevel = 2;
		FZoneType Sparse = Dense;
		Sparse.Id = TEXT("residencial_baixo");
		Sparse.Name = TEXT("Residencial baixo");
		Sparse.MinLevel = 1;
		Sparse.MaxLevel = 1;
		High = Data.Zones.Types.Add(Dense);
		Low = Data.Zones.Types.Add(Sparse);
		Data.Buildings.LinkZones(Data.Zones);
	});

	It(TEXT("a zona alta nasce no nível mínimo dela, com os prédios da origem"), [this]()
	{
		FCitySimulation City;
		City.StartNew(Data);
		City.AddMoney(1000000);
		Grow(City, High);
		int32 Count = 0, Wrong = 0;
		City.GetBuildings().ForEach([&](int32, const FBuilding& B)
		{
			if (B.IsPublic())
			{
				return;
			}
			++Count;
			const FBuildingType& T = Data.Buildings.Types[B.Type];
			Wrong += B.Zone != High || T.Zone != Data.Zones.FindType(TEXT("residencial")) || T.Level < 2 ? 1 : 0;
		});
		TestTrue(FString::Printf(TEXT("cresceu (%d prédios)"), Count), Count > 0);
		TestEqual(TEXT("todos na zona alta, com tipo da residencial, do nível 2 para cima"), Wrong, 0);
	});

	It(TEXT("a zona baixa não passa do nível máximo dela"), [this]()
	{
		FCitySimulation City;
		City.StartNew(Data);
		City.AddMoney(1000000);
		Grow(City, Low);
		int32 First = INDEX_NONE, AboveOne = 0;
		City.GetBuildings().ForEach([&](int32 Index, const FBuilding& B)
		{
			if (!B.IsPublic())
			{
				First = First == INDEX_NONE ? Index : First;
				AboveOne += Data.Buildings.Types[B.Type].Level > 1 ? 1 : 0;
			}
		});
		if (!TestTrue(TEXT("cresceu"), First != INDEX_NONE))
		{
			return;
		}
		TestEqual(TEXT("nenhum acima do nível 1"), AboveOne, 0);
		TestFalse(TEXT("subir de nível é recusado"), FCmdLevelUpBuilding(First).Validate(City).bOk);
		TestEqual(TEXT("e a próxima faixa não existe para ela"), Data.Buildings.MaxLevelOf(Low, Data.Buildings.Types[City.GetBuildings().Get(First).Type].Class), 1);
	});

	It(TEXT("a zona de densidade usa o imposto da origem (P5)"), [this]()
	{
		FCitySimulation City;
		City.StartNew(Data);
		const int32 Housing = Data.Zones.FindType(TEXT("residencial"));
		City.Enqueue(MakeUnique<FCmdSetTax>(Housing, 15));
		City.ApplyPendingCommands();
		TestEqual(TEXT("mudar a residencial muda a alta"), City.GetEconomy().GetTax(High), 15);
		TestEqual(TEXT("e a baixa"), City.GetEconomy().GetTax(Low), 15);
		City.Enqueue(MakeUnique<FCmdSetTax>(High, 12));
		City.ApplyPendingCommands();
		TestEqual(TEXT("mudar a alta muda a origem"), City.GetEconomy().GetTax(Housing), 12);
	});

	It(TEXT("os dados do jogo têm as zonas de densidade ligadas na origem"), [this]()
	{
		FCityData Game;
		TArray<FString> Errors;
		if (!TestTrue(TEXT("carrega Data/"), FCityData::LoadFromDirectory(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")), Game, Errors)))
		{
			AddError(FString::Join(Errors, TEXT(" | ")));
			return;
		}
		const int32 Housing = Game.Zones.FindType(TEXT("residencial"));
		const int32 Commerce = Game.Zones.FindType(TEXT("comercial"));
		const int32 HighHousing = Game.Zones.FindType(TEXT("residencial_alto"));
		const int32 LowCommerce = Game.Zones.FindType(TEXT("comercial_baixo"));
		if (!TestTrue(TEXT("as zonas existem"), HighHousing != INDEX_NONE && LowCommerce != INDEX_NONE))
		{
			return;
		}
		TestEqual(TEXT("residencial alto usa os prédios da residencial"), Game.Buildings.TypesZone(HighHousing), Housing);
		TestEqual(TEXT("e nasce no nível 3"), Game.Buildings.MinLevelOf(HighHousing), 3);
		TestEqual(TEXT("comercial baixo usa os da comercial"), Game.Buildings.TypesZone(LowCommerce), Commerce);
		TestEqual(TEXT("e para no nível 2"), Game.Buildings.MaxLevelIn(LowCommerce), 2);
		TestTrue(TEXT("as zonas de antes ficam no começo da lista (o save guarda o índice)"), HighHousing > Game.Zones.FindType(TEXT("escritorio")));
	});
}

#endif
