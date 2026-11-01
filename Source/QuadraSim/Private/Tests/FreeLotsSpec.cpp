#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySimulation.h"
#include "RoadCommands.h"
#include "ZoneCommands.h"

/**
 * Lote livre (ciclo 10): conta só a frente onde cabe um prédio de nível 1 que nasceria ali. A indústria comum tem
 * 2 células de largura no mínimo; a sobra de uma coluna só servia ao poço de petróleo e contava como livre.
 */
BEGIN_DEFINE_SPEC(FQuadraFreeLotsSpec, "Quadra.Sim.LotesLivres", QUADRA_TEST_FLAGS)
END_DEFINE_SPEC(FQuadraFreeLotsSpec)

void FQuadraFreeLotsSpec::Define()
{
	It(TEXT("faixa industrial de uma coluna não tem lote livre; de duas, tem"), [this]()
	{
		const FCityData Data = QuadraTest::LoadFixture(*this);
		const int32 Industry = Data.Zones.FindType(TEXT("industrial"));
		int32 Narrowest = TNumericLimits<int32>::Max();
		for (const FBuildingType& Type : Data.Buildings.Types)
		{
			if (Type.Zone == Industry && Type.Level == 1 && Type.Resource == INDEX_NONE)
			{
				Narrowest = FMath::Min(Narrowest, Type.WidthCells);
			}
		}
		if (!TestEqual(TEXT("a indústria comum dos dados de teste tem 2 células de largura no mínimo"), Narrowest, 2))
		{
			return;
		}
		FCitySimulation City;
		City.StartNew(Data);
		City.AddMoney(1000000);
		FRoadRequest Request;
		Request.From = FVector2D(-96, 0);
		Request.To = FVector2D(96, 0);
		City.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		City.ApplyPendingCommands();
		const double Cell = Data.General.CellSizeM;
		// Uma coluna: o centro da célula entre 0 e 8 m.
		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(1, 1), FVector2D(Cell - 1, 40)), Industry));
		City.ApplyPendingCommands();
		City.RefreshServices();
		TestEqual(TEXT("uma coluna só: nenhum lote livre"), City.GetFreeLots(Industry), 0);

		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(Cell + 1, 1), FVector2D(2 * Cell - 1, 40)), Industry));
		City.ApplyPendingCommands();
		City.RefreshServices();
		TestEqual(TEXT("duas colunas: a primeira é lote livre (a segunda não tem vizinha à direita)"), City.GetFreeLots(Industry), 1);
	});
}

#endif
