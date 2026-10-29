#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CityCommands.h"
#include "CitySave.h"
#include "CitySimulation.h"
#include "RoadCommands.h"
#include "RoadGraph.h"
#include "RoadPlanner.h"
#include "RoadProfile.h"
#include "Terrain.h"
#include "Traffic.h"
#include "ZoneCommands.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

/**
 * Relevo (M7): o gerador com os dados de verdade e as regras de estrada e de
 * zona sobre relevos montados por função, onde o resultado é previsível.
 */
BEGIN_DEFINE_SPEC(FQuadraTerrainSpec, "Quadra.Sim.Terrain", QUADRA_TEST_FLAGS)
	FCityData Data;
	FCityData GameData;
	FTerrain Terrain;
	FRoadGraph Graph;

	bool LoadGameData()
	{
		if (GameData.General.CellsPerSide > 0 && GameData.Roads.Types.Num() > 0)
		{
			return true;
		}
		TArray<FString> Errors;
		if (!FCityData::LoadFromDirectory(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")), GameData, Errors))
		{
			AddError(FString::Join(Errors, TEXT(" | ")));
			return false;
		}
		return true;
	}

	FRoadPlan Plan(const FVector2D& From, const FVector2D& To)
	{
		FRoadRequest Request;
		Request.From = From;
		Request.To = To;
		return FRoadPlanner::Plan(Graph, Data, Request, &Terrain);
	}

	void ExpectRefused(const FRoadPlan& Result, const FString& Fragment)
	{
		TestFalse(TEXT("estrada recusada"), Result.bOk);
		TestTrue(FString::Printf(TEXT("motivo fala de \"%s\" (veio: %s)"), *Fragment, *Result.Reason.ToString()), Result.Reason.ToString().Contains(Fragment));
	}

	/** Imagem do mapa para quem desenvolve: altura em cinza, rio em azul, lago em azul-escuro. */
	void Dump(const FTerrain& T, const FString& Name)
	{
		const int32 N = T.GetCellsPerSide();
		const double Low = T.GetMinHeight();
		const double Span = FMath::Max(T.GetMaxHeight() - Low, 1.0);
		FString Header = FString::Printf(TEXT("P6\n%d %d\n255\n"), N, N);
		TArray<uint8> Bytes;
		Bytes.Append(reinterpret_cast<const uint8*>(TCHAR_TO_ANSI(*Header)), Header.Len());
		for (int32 Y = N - 1; Y >= 0; --Y)
		{
			for (int32 X = 0; X < N; ++X)
			{
				const uint8 Kind = T.GetWaterKinds()[Y * N + X];
				const double H = (T.CellMinHeight(X, Y) - Low) / Span;
				const double Shade = FMath::Clamp(1.0 - T.CellSlopeDeg(X, Y) / 60.0, 0.3, 1.0);
				const uint8 G = static_cast<uint8>(FMath::Clamp(H * 255.0 * Shade, 0.0, 255.0));
				if (Kind == static_cast<uint8>(EWaterKind::River))
				{
					Bytes.Append({ 40, 110, 230 });
				}
				else if (Kind == static_cast<uint8>(EWaterKind::Lake))
				{
					Bytes.Append({ 20, 60, 160 });
				}
				else
				{
					Bytes.Append({ G, G, G });
				}
			}
		}
		const FString Path = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("QuadraTeste"), Name + TEXT(".ppm"));
		FFileHelper::SaveArrayToFile(Bytes, *Path);
		AddInfo(FString::Printf(TEXT("mapa em %s"), *Path));
	}
END_DEFINE_SPEC(FQuadraTerrainSpec)

void FQuadraTerrainSpec::Define()
{
	BeforeEach([this]()
	{
		Data = QuadraTest::LoadFixture(*this);
		Graph = FRoadGraph();
		Terrain = FTerrain();
	});

	Describe(TEXT("gerador"), [this]()
	{
		It(TEXT("mesma semente, mesmo mapa; outra semente, outro mapa"), [this]()
		{
			if (!LoadGameData())
			{
				return;
			}
			FTerrain A, B, C;
			A.Generate(GameData.Terrain, GameData.General, 7);
			B.Generate(GameData.Terrain, GameData.General, 7);
			C.Generate(GameData.Terrain, GameData.General, 8);
			TestEqual(TEXT("mesma semente"), A.Hash(), B.Hash());
			TestNotEqual(TEXT("outra semente"), A.Hash(), C.Hash());
		});

		It(TEXT("o mapa do jogo tem relevo, rio, e o planalto do começo seco e suave"), [this]()
		{
			if (!LoadGameData())
			{
				return;
			}
			const double DryRadius = GameData.Terrain.RiverMinDistanceM;
			for (const int32 Seed : { 42, 1, 2, 3, 1234567 })
			{
				FTerrain T;
				T.Generate(GameData.Terrain, GameData.General, Seed);
				if (Seed == 42)
				{
					Dump(T, TEXT("terreno-42"));
				}
				const FString Tag = FString::Printf(TEXT("semente %d"), Seed);
				TestTrue(Tag + TEXT(": desnível de mais de 80 m"), T.GetMaxHeight() - T.GetMinHeight() > 80.0);
				TestTrue(Tag + TEXT(": tem água"), T.CountWaterCells(EWaterKind::River) + T.CountWaterCells(EWaterKind::Lake) > 0);
				int32 WetNearCenter = 0, Near = 0, Gentle = 0;
				const int32 N = T.GetCellsPerSide();
				for (int32 Y = 0; Y < N; ++Y)
				{
					for (int32 X = 0; X < N; ++X)
					{
						const double D = T.CellCenter(X, Y).Size();
						if (D < DryRadius - 32.0 && T.IsCellWater(X, Y))
						{
							++WetNearCenter;
						}
						if (D < 400.0)
						{
							++Near;
							Gentle += T.CellSlopeDeg(X, Y) <= GameData.Zones.MaxSlopeDeg ? 1 : 0;
						}
					}
				}
				TestEqual(Tag + TEXT(": nada de água no planalto"), WetNearCenter, 0);
				TestTrue(FString::Printf(TEXT("%s: 95%% do centro dá para construir (%d de %d)"), *Tag, Gentle, Near), Gentle >= Near * 0.95);
				AddInfo(FString::Printf(TEXT("%s: altura %.0f a %.0f m, rio %d células, lago %d"), *Tag, T.GetMinHeight(), T.GetMaxHeight(),
					T.CountWaterCells(EWaterKind::River), T.CountWaterCells(EWaterKind::Lake)));
			}
		});

		It(TEXT("o rio desce: a água de cada célula de rio escoa para uma vizinha mais baixa ou igual, até a borda"), [this]()
		{
			if (!LoadGameData())
			{
				return;
			}
			FTerrain T;
			T.Generate(GameData.Terrain, GameData.General, 42);
			const int32 N = T.GetCellsPerSide();
			int32 Stuck = 0, Rivers = 0;
			for (int32 Y = 0; Y < N; ++Y)
			{
				for (int32 X = 0; X < N; ++X)
				{
					if (T.GetWaterKinds()[Y * N + X] != static_cast<uint8>(EWaterKind::River))
					{
						continue;
					}
					++Rivers;
					const float Level = T.GetWaterLevels()[Y * N + X];
					bool bLower = X == 0 || Y == 0 || X == N - 1 || Y == N - 1;
					for (int32 Oy = -1; Oy <= 1 && !bLower; ++Oy)
					{
						for (int32 Ox = -1; Ox <= 1 && !bLower; ++Ox)
						{
							const int32 Nx = X + Ox, Ny = Y + Oy;
							if ((Ox || Oy) && Nx >= 0 && Ny >= 0 && Nx < N && Ny < N && T.IsCellWater(Nx, Ny) && T.GetWaterLevels()[Ny * N + Nx] <= Level + 0.01f)
							{
								bLower = true;
							}
						}
					}
					Stuck += bLower ? 0 : 1;
				}
			}
			TestTrue(TEXT("tem rio"), Rivers > 0);
			TestTrue(FString::Printf(TEXT("quase nenhuma célula de rio sem saída (%d de %d)"), Stuck, Rivers), Stuck <= Rivers / 100);
		});

		It(TEXT("o save guarda o relevo: carregar com outra semente dá o mesmo mapa"), [this]()
		{
			if (!LoadGameData())
			{
				return;
			}
			FCitySimulation Played;
			Played.StartNewWithSeed(GameData, 99);
			TArray<uint8> Bytes;
			QuadraSave::Write(Played, TEXT("2.0.0"), Bytes);
			FCitySimulation Fresh;
			Fresh.StartNewWithSeed(GameData, 5);
			TestNotEqual(TEXT("começam diferentes"), Fresh.GetTerrain().Hash(), Played.GetTerrain().Hash());
			FText Error;
			TestTrue(FString::Printf(TEXT("leu (%s)"), *Error.ToString()), QuadraSave::Read(Fresh, Bytes, Error));
			TestEqual(TEXT("mesmo relevo"), Fresh.GetTerrain().Hash(), Played.GetTerrain().Hash());
			TestEqual(TEXT("mesmo estado"), QuadraSave::HashState(Fresh), QuadraSave::HashState(Played));
			TestEqual(TEXT("mesma umidade"), Fresh.GetTerrain().GetMoisture(), Played.GetTerrain().GetMoisture());
			TestEqual(TEXT("mesma fertilidade"), Fresh.GetTerrain().ResourceAt(EResource::Fertility, FVector2D(300, -200)),
				Played.GetTerrain().ResourceAt(EResource::Fertility, FVector2D(300, -200)));
		});

		It(TEXT("o raio acha o chão do morro e a água do rio"), [this]()
		{
			FTerrain T;
			T.BuildFromFunctions(Data.General, [](const FVector2D& P) { return P.X > 0.0 ? 0.3 * P.X : (P.X < -40.0 ? -3.0 : 0.0); },
				[](const FVector2D& P) { return P.X < -40.0 ? -1.0 : -1e9; });
			FVector Hit;
			TestTrue(TEXT("de cima, no plano"), T.Raycast(FVector(-20, 0, 500), FVector(0, 0, -1), 2000.0, Hit));
			TestEqual(TEXT("chão do plano"), Hit.Z, 0.0, 0.02);
			TestTrue(TEXT("de lado, no morro"), T.Raycast(FVector(0, 0, 30), FVector(1, 0, 0), 2000.0, Hit));
			TestEqual(TEXT("bate onde 0,3 x = 30"), Hit.X, 100.0, 0.1);
			TestTrue(TEXT("na água"), T.Raycast(FVector(-100, 0, 50), FVector(0, 0, -1), 2000.0, Hit));
			TestEqual(TEXT("para na superfície da água"), Hit.Z, -1.0, 0.02);
			TestFalse(TEXT("olhando para o céu"), T.Raycast(FVector(-20, 0, 500), FVector(0, 0, 1), 2000.0, Hit));
		});

		It(TEXT("os dados de teste são planos e secos"), [this]()
		{
			FTerrain T;
			T.Generate(Data.Terrain, Data.General, 42);
			TestTrue(TEXT("plano"), T.IsFlat());
			TestEqual(TEXT("altura"), T.HeightAt(FVector2D(123, -45)), 0.0);
			TestFalse(TEXT("seco"), T.IsWaterAt(FVector2D(0, 0)));
		});
	});

	Describe(TEXT("estradas"), [this]()
	{
		It(TEXT("rampa forte morro acima é recusada; pela curva de nível passa"), [this]()
		{
			Terrain.BuildFromFunctions(Data.General, [](const FVector2D& P) { return 0.3 * P.X; }, [](const FVector2D&) { return -1e9; });
			ExpectRefused(Plan(FVector2D(-96, 0), FVector2D(96, 0)), TEXT("íngreme"));
			const FRoadPlan Along = Plan(FVector2D(40, -96), FVector2D(40, 96));
			TestTrue(FString::Printf(TEXT("na curva de nível (%s)"), *Along.Reason.ToString()), Along.bOk);
			TestEqual(TEXT("sem ponte"), Along.BridgeLengthM, 0.0);
		});

		It(TEXT("rampa suave passa sem ponte e com o custo do plano"), [this]()
		{
			const FRoadPlan Flat = Plan(FVector2D(-96, 0), FVector2D(96, 0));
			Terrain.BuildFromFunctions(Data.General, [](const FVector2D& P) { return 0.05 * P.X; }, [](const FVector2D&) { return -1e9; });
			const FRoadPlan Ramp = Plan(FVector2D(-96, 0), FVector2D(96, 0));
			TestTrue(FString::Printf(TEXT("passou (%s)"), *Ramp.Reason.ToString()), Ramp.bOk);
			TestEqual(TEXT("sem ponte"), Ramp.BridgeLengthM, 0.0);
			TestEqual(TEXT("mesmo custo"), Ramp.Cost, Flat.Cost);
			const FRoadProfile Profile = FRoadProfile::Build(Ramp.Points, Terrain, Data.Roads.Rules, Data.Roads.Types[0]);
			TestEqual(TEXT("começa no platô do nó"), Profile.DeckAt(0.0), FRoadProfile::NodeHeight(Terrain, FVector2D(-96, 0), Data.Roads.Rules), 0.01);
			TestEqual(TEXT("termina no platô do nó"), Profile.DeckAt(Profile.Length), FRoadProfile::NodeHeight(Terrain, FVector2D(96, 0), Data.Roads.Rules), 0.01);
			double Under = 0.0;
			for (const FRoadProfileSample& S : Profile.Samples)
			{
				Under = FMath::Max(Under, S.GroundMax - S.Deck);
			}
			TestTrue(FString::Printf(TEXT("o chão não passa por cima do asfalto (%.2f m)"), Under), Under <= 0.01);
		});

		It(TEXT("atravessar o rio faz ponte, que custa mais; ponta na água é recusada"), [this]()
		{
			const FRoadPlan Flat = Plan(FVector2D(-160, 0), FVector2D(160, 0));
			Terrain.BuildFromFunctions(Data.General, [](const FVector2D& P) { return FMath::Abs(P.X) < 24.0 ? -2.0 : 0.0; },
				[](const FVector2D& P) { return FMath::Abs(P.X) < 24.0 ? -0.5 : -1e9; });
			TestTrue(TEXT("o meio é água"), Terrain.IsWaterAt(FVector2D(0, 50)));
			const FRoadPlan Cross = Plan(FVector2D(-160, 0), FVector2D(160, 0));
			TestTrue(FString::Printf(TEXT("passou (%s)"), *Cross.Reason.ToString()), Cross.bOk);
			TestTrue(FString::Printf(TEXT("tem ponte sobre os 48 m de água (%.0f m)"), Cross.BridgeLengthM), Cross.BridgeLengthM >= 40.0);
			TestTrue(FString::Printf(TEXT("a ponte custa mais (%lld contra %lld)"), Cross.Cost, Flat.Cost), Cross.Cost > Flat.Cost);
			const FRoadProfile Profile = FRoadProfile::Build(Cross.Points, Terrain, Data.Roads.Rules, Data.Roads.Types[0]);
			TestTrue(TEXT("o tabuleiro passa acima da água com folga"), Profile.DeckAt(Profile.Length * 0.5) >= -0.5 + Data.Roads.Rules.BridgeWaterClearanceM - 0.01);
			TestTrue(TEXT("é ponte no meio"), Profile.IsBridgeAt(Profile.Length * 0.5));
			TestFalse(TEXT("não é ponte na ponta"), Profile.IsBridgeAt(1.0));
			ExpectRefused(Plan(FVector2D(0, -96), FVector2D(0, 96)), TEXT("água"));
		});

		It(TEXT("vale fundo demais e ponte longa demais são recusados"), [this]()
		{
			Terrain.BuildFromFunctions(Data.General, [](const FVector2D& P) { return FMath::Abs(P.X) < 120.0 ? -100.0 : 0.0; }, [](const FVector2D&) { return -1e9; });
			const FRoadPlan Valley = Plan(FVector2D(-200, 0), FVector2D(200, 0));
			ExpectRefused(Valley, TEXT("vale"));
			Data.Roads.Rules.BridgeMaxLengthM = 30.0;
			Terrain.BuildFromFunctions(Data.General, [](const FVector2D& P) { return FMath::Abs(P.X) < 24.0 ? -2.0 : 0.0; },
				[](const FVector2D& P) { return FMath::Abs(P.X) < 24.0 ? -0.5 : -1e9; });
			ExpectRefused(Plan(FVector2D(-160, 0), FVector2D(160, 0)), TEXT("ponte longa"));
		});
	});

	Describe(TEXT("rotas"), [this]()
	{
		It(TEXT("o carro atravessa o rio pela ponte e não atravessa sem ela"), [this]()
		{
			FTerrain T;
			T.BuildFromFunctions(Data.General, [](const FVector2D& P) { return FMath::Abs(P.X) < 24.0 ? -2.0 : 0.0; },
				[](const FVector2D& P) { return FMath::Abs(P.X) < 24.0 ? -0.5 : -1e9; });
			FCitySimulation City;
			City.StartNew(Data);
			City.ReplaceTerrainForTests(MoveTemp(T));
			City.Enqueue(MakeUnique<FCmdAdjustMoney>(1000000));
			City.ApplyPendingCommands();
			auto Road = [&City, this](const FVector2D& From, const FVector2D& To)
			{
				FRoadRequest Request;
				Request.From = From;
				Request.To = To;
				TUniquePtr<FCmdBuildRoad> Command = MakeUnique<FCmdBuildRoad>(Request);
				const FCommandResult Check = Command->Validate(City);
				TestTrue(FString::Printf(TEXT("estrada de %.0f a %.0f (%s)"), From.X, To.X, *Check.Reason.ToString()), Check.bOk);
				City.Enqueue(MoveTemp(Command));
				City.ApplyPendingCommands();
			};
			auto Route = [&City]() -> bool
			{
				const FRoadGraph& Roads = City.GetRoads();
				const double Reach = City.GetData().Roads.MaxWidthM();
				double FromAlong = 0.0, ToAlong = 0.0;
				const FRoadEdgeId From = Roads.FindNearestEdge(FVector2D(-120, 0), Reach, &FromAlong);
				const FRoadEdgeId To = Roads.FindNearestEdge(FVector2D(120, 0), Reach, &ToAlong);
				return From.IsSet() && To.IsSet() && City.GetTrafficMutable().FindRoute(Roads, City.GetData(), From, FromAlong, To, ToAlong).bOk;
			};
			Road(FVector2D(-160, 0), FVector2D(-80, 0));
			Road(FVector2D(80, 0), FVector2D(160, 0));
			TestFalse(TEXT("sem ponte, nada de rota"), Route());
			Road(FVector2D(-80, 0), FVector2D(80, 0));
			TestTrue(TEXT("com a ponte, a rota passa"), Route());
		});
	});

	Describe(TEXT("zonas"), [this]()
	{
		It(TEXT("célula íngreme ou na água não nasce"), [this]()
		{
			FTerrain T;
			// Plano até x = 0, depois 30% de rampa; água para x < -20.
			T.BuildFromFunctions(Data.General, [](const FVector2D& P) { return P.X > 0.0 ? 0.3 * P.X : (P.X < -20.0 ? -2.0 : 0.0); },
				[](const FVector2D& P) { return P.X < -20.0 ? -0.5 : -1e9; });
			FCitySimulation City;
			City.StartNew(Data);
			City.ReplaceTerrainForTests(MoveTemp(T));
			City.Enqueue(MakeUnique<FCmdAdjustMoney>(100000));
			FRoadRequest Request;
			Request.From = FVector2D(0, -96);
			Request.To = FVector2D(0, 96);
			TUniquePtr<FCmdBuildRoad> Road = MakeUnique<FCmdBuildRoad>(Request);
			const FCommandResult Check = Road->Validate(City);
			TestTrue(FString::Printf(TEXT("a estrada passa (%s)"), *Check.Reason.ToString()), Check.bOk);
			City.Enqueue(MoveTemp(Road));
			City.ApplyPendingCommands();
			TestEqual(TEXT("a estrada saiu"), City.GetRoads().NumEdges(), 1);
			int32 OnSlope = 0, OnWater = 0, Fine = 0;
			City.GetZones().ForEachCell([&](int32, const FZoneCell& Cell)
			{
				OnSlope += Cell.Center.X > 0.0 ? 1 : 0;
				OnWater += Cell.Center.X < -20.0 ? 1 : 0;
				Fine += Cell.Center.X < 0.0 && Cell.Center.X > -20.0 ? 1 : 0;
			});
			TestEqual(TEXT("nada na rampa"), OnSlope, 0);
			TestEqual(TEXT("nada na água"), OnWater, 0);
			TestTrue(FString::Printf(TEXT("o lado plano e seco ganhou células (%d)"), Fine), Fine > 0);
			const TArray<FString> Problems = City.GetZones().Validate(City.GetRoads(), City.GetData());
			TestTrue(FString::Printf(TEXT("faixas sãs (%s)"), *FString::Join(Problems, TEXT(" | "))), Problems.Num() == 0);
		});
	});
}

#endif
