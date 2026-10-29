#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySave.h"
#include "CitySimulation.h"
#include "LandCommands.h"
#include "RoadCommands.h"
#include "Trade.h"
#include "ZoneCommands.h"
#include "Misc/Paths.h"

/**
 * Terrenos, recursos e comércio (M8). Os dados de teste têm um terreno só e o
 * comércio desligado; cada teste liga o que precisa.
 */
BEGIN_DEFINE_SPEC(FQuadraTradeSpec, "Quadra.Sim.Trade", QUADRA_TEST_FLAGS)
	FCityData Data;

	void Road(FCitySimulation& City, const FVector2D& From, const FVector2D& To)
	{
		FRoadRequest Request;
		Request.From = From;
		Request.To = To;
		TUniquePtr<FCmdBuildRoad> Command = MakeUnique<FCmdBuildRoad>(Request);
		const FCommandResult Check = Command->Validate(City);
		TestTrue(FString::Printf(TEXT("estrada de (%.0f, %.0f) a (%.0f, %.0f) (%s)"), From.X, From.Y, To.X, To.Y, *Check.Reason.ToString()), Check.bOk);
		City.Enqueue(MoveTemp(Command));
		City.ApplyPendingCommands();
	}

	/** Só a extrativa do recurso pedido fica nos dados (INDEX_NONE: nenhuma). */
	void KeepOnlyExtractor(FCityData& InData, int32 Resource)
	{
		InData.Buildings.Types.RemoveAll([Resource](const FBuildingType& Type) { return Type.Resource != INDEX_NONE && Type.Resource != Resource; });
	}

	/** Rua em y = 0, energia e água embaixo dela e a faixa de cima pintada de indústria e crescida. */
	void BuildIndustry(FCitySimulation& City, double Y = 0.0, int32 Count = 40)
	{
		Road(City, FVector2D(-96, Y), FVector2D(96, Y));
		if (Y == 0.0)
		{
			QuadraTest::PlaceUtilities(City, FVector2D(-80, -6), FVector2D(-40, -6));
		}
		else
		{
			// Liga na primeira rua: energia e água correm pela rede de estradas.
			Road(City, FVector2D(96, 0), FVector2D(96, Y));
		}
		const int32 Industry = City.GetData().Zones.FindType(TEXT("industrial"));
		City.Enqueue(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-100, Y + 1), FVector2D(100, Y + 40)), Industry));
		City.Enqueue(MakeUnique<FCmdGrowBuildings>(Count, Industry));
		City.ApplyPendingCommands();
		City.RefreshServices();
	}

	int32 CountExtractors(const FCitySimulation& City, int32 Resource) const
	{
		int32 Count = 0;
		City.GetBuildings().ForEach([&](int32, const FBuilding& B)
		{
			Count += !B.IsPublic() && City.GetData().Buildings.Types[B.Type].Resource == Resource ? 1 : 0;
		});
		return Count;
	}
END_DEFINE_SPEC(FQuadraTradeSpec)

void FQuadraTradeSpec::Define()
{
	BeforeEach([this]()
	{
		Data = QuadraTest::LoadFixture(*this);
	});

	Describe(TEXT("terrenos"), [this]()
	{
		It(TEXT("compra respeita vizinhança, marco e preço que cresce"), [this]()
		{
			Data.Plots.Side = 5;
			FCitySimulation City;
			City.StartNew(Data);
			const FLandPlots& Plots = City.GetPlots();
			TestEqual(TEXT("começa só com o do meio"), Plots.NumOwned(), 1);
			TestTrue(TEXT("o do meio é seu"), Plots.IsOwned(Plots.CenterPlot()));
			const int32 Right = Plots.IndexOf(3, 2);
			const int32 FarRight = Plots.IndexOf(4, 2);
			const int32 Corner = Plots.IndexOf(0, 0);
			TestFalse(TEXT("canto não encosta"), FCmdBuyPlot(Corner).Validate(City).bOk);
			const FCommandResult Locked = FCmdBuyPlot(Right).Validate(City);
			TestFalse(TEXT("o marco ainda não deixa"), Locked.bOk);
			TestTrue(FString::Printf(TEXT("motivo fala do marco (%s)"), *Locked.Reason.ToString()), Locked.Reason.ToString().Contains(TEXT("marco")));

			Data.Progression.Milestones[0].Plots = 3;
			City.ReplaceData(Data);
			const int64 Before = City.GetMoney();
			City.Enqueue(MakeUnique<FCmdAdjustMoney>(100000));
			City.Enqueue(MakeUnique<FCmdBuyPlot>(Right));
			City.ApplyPendingCommands();
			TestTrue(TEXT("comprou o vizinho"), City.GetPlots().IsOwned(Right));
			TestEqual(TEXT("pagou o preço base"), City.GetMoney(), Before + 100000 - Data.Plots.BasePrice);
			TestEqual(TEXT("o próximo custa mais"), City.GetPlots().NextPrice(Data.Plots), FMath::RoundToInt64(Data.Plots.BasePrice * Data.Plots.PriceGrowth));
			City.Enqueue(MakeUnique<FCmdBuyPlot>(FarRight));
			City.ApplyPendingCommands();
			TestTrue(TEXT("o vizinho do novo também dá"), City.GetPlots().IsOwned(FarRight));
			TestFalse(TEXT("três terrenos: o marco não deixa o quarto"), FCmdBuyPlot(Plots.IndexOf(2, 1)).Validate(City).bOk);
			TestFalse(TEXT("comprar de novo é recusado"), FCmdBuyPlot(Right).Validate(City).bOk);
		});

		It(TEXT("estrada e zona só dentro do que é seu, e a zona cresce para o terreno comprado"), [this]()
		{
			Data.Plots.Side = 5;
			FCitySimulation City;
			City.StartNew(Data);
			City.Enqueue(MakeUnique<FCmdAdjustMoney>(100000));
			City.ApplyPendingCommands();
			// Terreno do meio: de -80 a 80 nos dois eixos (mapa de 800 m em 5 x 5).
			FRoadRequest Outside;
			Outside.From = FVector2D(-40, 0);
			Outside.To = FVector2D(160, 0);
			const FCommandResult Refused = FCmdBuildRoad(Outside).Validate(City);
			TestFalse(TEXT("estrada saindo do terreno é recusada"), Refused.bOk);
			TestTrue(FString::Printf(TEXT("motivo fala dos terrenos (%s)"), *Refused.Reason.ToString()), Refused.Reason.ToString().Contains(TEXT("terrenos")));
			Road(City, FVector2D(-72, 64), FVector2D(72, 64));
			auto CountAbove = [&City](double Y)
			{
				int32 Count = 0;
				City.GetZones().ForEachCell([&](int32, const FZoneCell& Cell) { Count += Cell.Center.Y > Y ? 1 : 0; });
				return Count;
			};
			TestTrue(TEXT("tem célula dentro"), City.GetZones().NumCells() > 0);
			TestEqual(TEXT("nenhuma célula passa da divisa"), CountAbove(80.0), 0);
			City.Enqueue(MakeUnique<FCmdGrantPlots>(City.GetPlots().IndexOf(2, 3)));
			City.ApplyPendingCommands();
			TestTrue(FString::Printf(TEXT("com o terreno de cima, as faixas passam da divisa (%d)"), CountAbove(80.0)), CountAbove(80.0) > 0);
			const TArray<FString> Problems = City.GetZones().Validate(City.GetRoads(), City.GetData());
			TestTrue(FString::Printf(TEXT("faixas sãs (%s)"), *FString::Join(Problems, TEXT(" | "))), Problems.Num() == 0);
		});
	});

	Describe(TEXT("recursos"), [this]()
	{
		It(TEXT("o minério acaba no prazo da conta e a mina é abandonada"), [this]()
		{
			Data.Trade.bEnabled = true;
			Data.Trade.MinResource = 0.001;
			Data.Trade.StockPerCell[static_cast<int32>(EResource::Ore)] = 400.0;
			Data.Trade.DaysToAbandonDepleted = 5;
			KeepOnlyExtractor(Data, static_cast<int32>(EResource::Ore));
			FCitySimulation City;
			City.StartNew(Data);
			City.Enqueue(MakeUnique<FCmdAdjustMoney>(1000000));
			City.ApplyPendingCommands();
			BuildIndustry(City);
			const int32 Ore = static_cast<int32>(EResource::Ore);
			TestTrue(FString::Printf(TEXT("nasceram minas (%d)"), CountExtractors(City, Ore)), CountExtractors(City, Ore) > 0);

			// Uma mina com energia e água, e quantas minas ligadas tiram da mesma célula de recurso.
			const FTerrain& Terrain = City.GetTerrain();
			const double Grid = Terrain.GetResourceGridM();
			const double Half = City.GetData().General.MapSizeM() * 0.5;
			auto CellOf = [Grid, Half](const FVector2D& P) { return FIntPoint(FMath::FloorToInt32((P.X + Half) / Grid), FMath::FloorToInt32((P.Y + Half) / Grid)); };
			int32 Mine = INDEX_NONE;
			City.GetBuildings().ForEach([&](int32 Index, const FBuilding& B)
			{
				if (Mine == INDEX_NONE && !B.IsPublic() && B.bPower && B.bWater && City.GetData().Buildings.Types[B.Type].Resource == Ore)
				{
					Mine = Index;
				}
			});
			if (!TestTrue(TEXT("uma mina ligada"), Mine != INDEX_NONE))
			{
				return;
			}
			const FVector2D Center = City.GetBuildings().Get(Mine).Center;
			int32 Sharing = 0;
			City.GetBuildings().ForEach([&](int32, const FBuilding& B)
			{
				Sharing += !B.IsPublic() && B.bPower && B.bWater && City.GetData().Buildings.Types[B.Type].Resource == Ore && CellOf(B.Center) == CellOf(Center) ? 1 : 0;
			});
			const double PerDay = Sharing * City.GetData().Buildings.Types[City.GetBuildings().Get(Mine).Type].ProductionPerDay;
			const double Stock = City.GetTrade().StockAt(EResource::Ore, Center);
			TestTrue(FString::Printf(TEXT("a célula tem estoque (%.1f)"), Stock), Stock > 0.0);
			const int32 Expected = FMath::CeilToInt32(Stock / PerDay);

			// O comércio de verdade da cidade, com todo mundo empregado (FilledShare 1).
			FTrade& Trade = const_cast<FTrade&>(City.GetTrade());
			int32 Days = 0;
			while (City.GetTrade().StockAt(EResource::Ore, Center) > 0.0 && Days < 10000)
			{
				Trade.DailyUpdate(City.GetBuildingsMutable(), City.GetZones(), City.GetRoads(), City.GetData(), 1.0);
				++Days;
			}
			TestEqual(FString::Printf(TEXT("acabou em estoque / produção = %.0f / %.0f dias"), Stock, PerDay), Days, Expected);
			for (int32 i = 0; i < City.GetData().Trade.DaysToAbandonDepleted; ++i)
			{
				Trade.DailyUpdate(City.GetBuildingsMutable(), City.GetZones(), City.GetRoads(), City.GetData(), 1.0);
			}
			TestTrue(TEXT("a mina sem minério foi abandonada"), City.GetBuildings().Get(Mine).bAbandoned);
			TestEqual(TEXT("onde acabou, o minério disponível é zero"), City.GetTrade().Available(EResource::Ore, Center), 0.0);
		});

		It(TEXT("a madeira volta devagar"), [this]()
		{
			Data.Trade.bEnabled = true;
			Data.Trade.MinResource = 0.001;
			KeepOnlyExtractor(Data, static_cast<int32>(EResource::Wood));
			FCitySimulation City;
			City.StartNew(Data);
			City.Enqueue(MakeUnique<FCmdAdjustMoney>(1000000));
			City.ApplyPendingCommands();
			BuildIndustry(City);
			int32 Mill = INDEX_NONE;
			City.GetBuildings().ForEach([&](int32 Index, const FBuilding& B)
			{
				if (Mill == INDEX_NONE && !B.IsPublic() && City.GetData().Buildings.Types[B.Type].Resource == static_cast<int32>(EResource::Wood))
				{
					Mill = Index;
				}
			});
			if (!TestTrue(TEXT("nasceu madeireira"), Mill != INDEX_NONE))
			{
				return;
			}
			const FVector2D Center = City.GetBuildings().Get(Mill).Center;
			FTrade& Trade = const_cast<FTrade&>(City.GetTrade());
			const double Full = Trade.StockAt(EResource::Wood, Center);
			for (int32 i = 0; i < 20; ++i)
			{
				Trade.DailyUpdate(City.GetBuildingsMutable(), City.GetZones(), City.GetRoads(), City.GetData(), 1.0);
			}
			const double Cut = Trade.StockAt(EResource::Wood, Center);
			TestTrue(FString::Printf(TEXT("cortar baixa o estoque (%.0f para %.0f)"), Full, Cut), Cut < Full);
			// Sem ninguém trabalhando (FilledShare 0), só a volta.
			for (int32 i = 0; i < 20; ++i)
			{
				Trade.DailyUpdate(City.GetBuildingsMutable(), City.GetZones(), City.GetRoads(), City.GetData(), 0.0);
			}
			TestTrue(FString::Printf(TEXT("parado, volta (%.0f para %.0f)"), Cut, Trade.StockAt(EResource::Wood, Center)), Trade.StockAt(EResource::Wood, Center) > Cut);
		});
	});

	Describe(TEXT("comércio"), [this]()
	{
		It(TEXT("produção local derruba a importação"), [this]()
		{
			Data.Trade.bEnabled = true;
			Data.Trade.MinResource = 0.001;
			Data.Trade.CapacityPerDay = 1e9;
			FCityData Generic = Data;
			KeepOnlyExtractor(Generic, INDEX_NONE);
			FCitySimulation City;
			City.StartNew(Generic);
			City.Enqueue(MakeUnique<FCmdAdjustMoney>(1000000));
			City.ApplyPendingCommands();
			BuildIndustry(City);
			FTrade& Trade = const_cast<FTrade&>(City.GetTrade());
			Trade.SetConnection(FVector2D(96, 0), FVector2D(96, 0));
			Trade.DailyUpdate(City.GetBuildingsMutable(), City.GetZones(), City.GetRoads(), City.GetData(), 1.0);
			const FTradeFigures Before = Trade.GetFigures();
			TestTrue(TEXT("a rodovia chega na indústria"), Before.bConnected);
			TestTrue(TEXT("a indústria pede insumo"), FTradeFigures::Sum(Before.Demand) > 0.0);
			TestEqual(TEXT("sem produção, tudo é importado"), FTradeFigures::Sum(Before.Imported), FTradeFigures::Sum(Before.Demand), 0.01);
			TestEqual(TEXT("e o insumo chega inteiro"), Before.Satisfaction, 1.0, 0.0001);

			// Outra rua de indústria, agora com minas.
			FCityData WithMines = Data;
			KeepOnlyExtractor(WithMines, static_cast<int32>(EResource::Ore));
			City.ReplaceData(WithMines);
			BuildIndustry(City, 48.0);
			Trade.DailyUpdate(City.GetBuildingsMutable(), City.GetZones(), City.GetRoads(), City.GetData(), 1.0);
			const FTradeFigures& After = Trade.GetFigures();
			TestTrue(FString::Printf(TEXT("as minas produzem (%.0f)"), FTradeFigures::Sum(After.Produced)), FTradeFigures::Sum(After.Produced) > 0.0);
			TestTrue(FString::Printf(TEXT("importa menos (%.0f contra %.0f)"), FTradeFigures::Sum(After.Imported), FTradeFigures::Sum(Before.Imported)),
				FTradeFigures::Sum(After.Imported) < FTradeFigures::Sum(Before.Imported) - 0.01);
			const int32 Ore = static_cast<int32>(EResource::Ore);
			TestEqual(TEXT("o minério importado é o que faltou depois do local"), After.Imported[Ore], After.Demand[Ore] - After.Local[Ore], 0.01);
		});

		It(TEXT("a exportação para na capacidade da rodovia, e sem rodovia nada sai"), [this]()
		{
			Data.Trade.bEnabled = true;
			Data.Trade.MinResource = 0.001;
			KeepOnlyExtractor(Data, static_cast<int32>(EResource::Ore));
			FCitySimulation City;
			City.StartNew(Data);
			City.Enqueue(MakeUnique<FCmdAdjustMoney>(1000000));
			City.ApplyPendingCommands();
			BuildIndustry(City);
			FTrade& Trade = const_cast<FTrade&>(City.GetTrade());
			Trade.DailyUpdate(City.GetBuildingsMutable(), City.GetZones(), City.GetRoads(), City.GetData(), 1.0);
			const int32 Oil = static_cast<int32>(EResource::Ore);
			const double Made = Trade.GetFigures().Produced[Oil];
			TestTrue(FString::Printf(TEXT("as minas produzem (%.0f)"), Made), Made > 0.0);
			TestEqual(TEXT("sem rodovia, nada sai"), Trade.GetFigures().Exported[Oil], 0.0);
			TestEqual(TEXT("e tudo fica parado"), Trade.GetFigures().Stuck[Oil], Made, 0.01);

			FCityData Narrow = City.GetData();
			Narrow.Trade.CapacityPerDay = Made * 0.5;
			City.ReplaceData(Narrow);
			Trade.SetConnection(FVector2D(96, 0), FVector2D(96, 0));
			Trade.DailyUpdate(City.GetBuildingsMutable(), City.GetZones(), City.GetRoads(), City.GetData(), 1.0);
			const FTradeFigures& F = Trade.GetFigures();
			TestEqual(TEXT("exporta só a capacidade"), F.Exported[Oil], F.Produced[Oil] * 0.5, 0.5);
			TestEqual(TEXT("o resto fica parado"), F.Stuck[Oil], F.Produced[Oil] - F.Exported[Oil], 0.01);
			TestEqual(TEXT("a receita é a parte da cidade no valor exportado"), F.ExportIncomePerDay, F.Exported[Oil] * Narrow.Trade.Price[Oil] * Narrow.Trade.ExportShare, 0.01);
			const FMonthReport Month = FEconomy::ComputeMonth(City.GetEconomy().GetStats(), City.GetRoads(), City.GetBuildings(), City.GetData(), City.GetEconomy().GetTaxes(), 1.0, 1.0, &F);
			TestEqual(TEXT("o mês leva a exportação"), Month.ExportIncome, FMath::RoundToInt64(F.ExportIncomePerDay * 30.0));
			TestTrue(TEXT("e ela entra na receita"), Month.Income() >= Month.ExportIncome);
		});

		It(TEXT("o save guarda terrenos, estoques e comércio"), [this]()
		{
			Data.Plots.Side = 5;
			Data.Trade.bEnabled = true;
			Data.Trade.MinResource = 0.001;
			KeepOnlyExtractor(Data, static_cast<int32>(EResource::Ore));
			FCitySimulation Played;
			Played.StartNew(Data);
			Played.Enqueue(MakeUnique<FCmdAdjustMoney>(1000000));
			// A rua vai de -96 a 96: passa pelos terrenos dos lados do meio.
			Played.Enqueue(MakeUnique<FCmdGrantPlots>(Played.GetPlots().IndexOf(1, 2)));
			Played.Enqueue(MakeUnique<FCmdGrantPlots>(Played.GetPlots().IndexOf(3, 2)));
			Played.Enqueue(MakeUnique<FCmdGrantPlots>(Played.GetPlots().IndexOf(2, 1)));
			Played.ApplyPendingCommands();
			BuildIndustry(Played);
			for (int32 i = 0; i < 3 * Data.General.StepsPerDay; ++i)
			{
				Played.Step();
			}
			TArray<uint8> Bytes;
			QuadraSave::Write(Played, TEXT("2.1.0"), Bytes);
			FCitySimulation Fresh;
			Fresh.StartNew(Data);
			FText Error;
			TestTrue(FString::Printf(TEXT("leu (%s)"), *Error.ToString()), QuadraSave::Read(Fresh, Bytes, Error));
			TestEqual(TEXT("mesmos terrenos"), Fresh.GetPlots().Hash(), Played.GetPlots().Hash());
			TestEqual(TEXT("quatro terrenos"), Fresh.GetPlots().NumOwned(), 4);
			TestEqual(TEXT("mesmos estoques"), Fresh.GetTrade().Hash(), Played.GetTrade().Hash());
			TestEqual(TEXT("mesmo estado"), QuadraSave::HashState(Fresh), QuadraSave::HashState(Played));
			TestEqual(TEXT("mesmo comércio do dia"), FTradeFigures::Sum(Fresh.GetEconomy().GetTrade().Produced), FTradeFigures::Sum(Played.GetEconomy().GetTrade().Produced));
			for (int32 i = 0; i < 5 * Data.General.StepsPerDay; ++i)
			{
				Played.Step();
				Fresh.Step();
			}
			TestEqual(TEXT("e segue igual"), Fresh.ComputeStateHash(), Played.ComputeStateHash());
		});
	});

	Describe(TEXT("mapa do jogo"), [this]()
	{
		It(TEXT("a rodovia sai do terreno do meio até a borda, e todo terreno tem lugar para um vilarejo"), [this]()
		{
			FCityData Game;
			TArray<FString> Errors;
			if (!FCityData::LoadFromDirectory(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")), Game, Errors))
			{
				AddError(FString::Join(Errors, TEXT(" | ")));
				return;
			}
			FCitySimulation City;
			City.StartNew(Game);
			const FTrade& Trade = City.GetTrade();
			TestTrue(TEXT("tem rodovia"), Trade.HasConnection());
			const FLandPlots& Plots = City.GetPlots();
			TestEqual(TEXT("a ponta de dentro fica no terreno do meio"), Plots.PlotAt(Trade.GetConnectionInner()), Plots.CenterPlot());
			const double Half = Game.General.MapSizeM() * 0.5;
			const FVector2D Outer = Trade.GetConnectionOuter();
			TestTrue(FString::Printf(TEXT("a ponta de fora encosta na borda (%.0f, %.0f)"), Outer.X, Outer.Y), FMath::Max(FMath::Abs(Outer.X), FMath::Abs(Outer.Y)) > Half - 20.0);
			TestTrue(TEXT("a rodovia está no grafo"), City.GetRoads().FindNearestEdge(Outer, 20.0).IsSet());
			int32 HighwayCells = 0;
			City.GetZones().ForEachCell([&](int32, const FZoneCell& Cell)
			{
				HighwayCells += City.GetRoads().IsAlive(Cell.Edge) && !Game.Roads.Types[City.GetRoads().GetEdge(Cell.Edge).Type].bZoneable ? 1 : 0;
			});
			TestEqual(TEXT("rodovia não tem lote"), HighwayCells, 0);

			const FTerrain& Terrain = City.GetTerrain();
			for (int32 Plot = 0; Plot < Plots.Num(); ++Plot)
			{
				if (Plot == Plots.CenterPlot())
				{
					continue;
				}
				const FVector2D Center = Plots.Center(Plot);
				int32 Near = 0, Good = 0;
				// O miolo do vilarejo, onde o relevo é quase todo tirado (a outra metade do raio é a transição).
				const double Core = Game.Plots.VillageRadiusM * 0.45;
				for (double Y = -Core; Y <= Core; Y += 8.0)
				{
					for (double X = -Core; X <= Core; X += 8.0)
					{
						const FVector2D P = Center + FVector2D(X, Y);
						if (FVector2D(X, Y).Size() > Core)
						{
							continue;
						}
						++Near;
						Good += !Terrain.IsWaterAt(P) && Terrain.SlopeDegAt(P) <= Game.Zones.MaxSlopeDeg ? 1 : 0;
					}
				}
				TestTrue(FString::Printf(TEXT("vilarejo do terreno %d: %d de %d pontos construíveis"), Plot, Good, Near), Good >= Near * 0.9);
			}
		});
	});
}

#endif
