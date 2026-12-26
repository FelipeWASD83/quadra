#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BuildingShape.h"

BEGIN_DEFINE_SPEC(FQuadraBuildingShapeSpec, "Quadra.Sim.Shapes", QUADRA_TEST_FLAGS)
	/** Os tamanhos de verdade de cada estilo (predios.json, já sem a folga de 0,8 m de cada lado). */
	struct FSample
	{
		const TCHAR* Style;
		double W, D, H;
	};
	TArray<FSample> Samples() const
	{
		return {
			{ TEXT("casa"), 6.4, 14.4, 6.0 }, { TEXT("casa"), 14.4, 14.4, 9.0 }, { TEXT("predio"), 14.4, 22.4, 26.0 },
			{ TEXT("predio"), 6.4, 14.4, 18.0 }, { TEXT("torre"), 14.4, 22.4, 52.0 }, { TEXT("torre"), 14.4, 14.4, 34.0 },
			{ TEXT("loja"), 6.4, 14.4, 5.0 }, { TEXT("loja"), 6.4, 14.4, 9.0 }, { TEXT("mercado"), 22.4, 22.4, 11.0 },
			{ TEXT("escritorio"), 6.4, 14.4, 16.0 }, { TEXT("shopping"), 22.4, 22.4, 24.0 }, { TEXT("galpao"), 14.4, 14.4, 7.0 },
			{ TEXT("galpao"), 22.4, 30.4, 10.0 }, { TEXT("fabrica"), 14.4, 14.4, 11.0 }, { TEXT("fabrica"), 22.4, 30.4, 20.0 },
			{ TEXT("fazenda"), 22.4, 30.4, 5.0 }, { TEXT("madeireira"), 14.4, 22.4, 8.0 }, { TEXT("mina"), 14.4, 14.4, 12.0 },
			{ TEXT("poco"), 6.4, 14.4, 10.0 }, { TEXT("publico"), 14.4, 14.4, 10.0 }, { TEXT("caixa"), 6.4, 6.4, 6.0 }
		};
	}
	static FShapeInput Input(const FSample& Sample, uint32 Seed)
	{
		FShapeInput In;
		In.Style = Sample.Style;
		In.WidthM = Sample.W;
		In.DepthM = Sample.D;
		In.HeightM = Sample.H;
		In.Seed = Seed;
		return In;
	}
END_DEFINE_SPEC(FQuadraBuildingShapeSpec)

void FQuadraBuildingShapeSpec::Define()
{
	It(TEXT("a mesma semente dá o mesmo prédio (hash das peças)"), [this]()
	{
		for (const FSample& Sample : Samples())
		{
			TArray<FShapePiece> A, B;
			FBuildingGrammar::Generate(Input(Sample, 1234), A);
			FBuildingGrammar::Generate(Input(Sample, 1234), B);
			TestEqual(FString::Printf(TEXT("%s: hash"), Sample.Style), FBuildingGrammar::Hash(A), FBuildingGrammar::Hash(B));
		}
	});

	It(TEXT("sementes diferentes não repetem o prédio"), [this]()
	{
		for (const FSample& Sample : Samples())
		{
			if (FString(Sample.Style) == TEXT("caixa"))
			{
				continue;
			}
			TSet<uint32> Hashes;
			for (uint32 Seed = 0; Seed < 60; ++Seed)
			{
				TArray<FShapePiece> Pieces;
				FBuildingGrammar::Generate(Input(Sample, Seed * 7919u + 13u), Pieces);
				Hashes.Add(FBuildingGrammar::Hash(Pieces));
			}
			TestTrue(FString::Printf(TEXT("%s %.0fx%.0f: %d formas diferentes em 60"), Sample.Style, Sample.W, Sample.D, Hashes.Num()), Hashes.Num() == 60);
		}
	});

	It(TEXT("o prédio de cada semente continua o mesmo de uma versão para a outra"), [this]()
	{
		// Without the yard, the shapes are the ones of 12.15. A new draw in the building changes the cities already saved.
		uint32 All = 0;
		for (const FSample& Sample : Samples())
		{
			for (uint32 Seed = 0; Seed < 20; ++Seed)
			{
				FShapeInput In = Input(Sample, Seed * 104729u + 7u);
				In.bYard = false;
				TArray<FShapePiece> Pieces;
				FBuildingGrammar::Generate(In, Pieces);
				All = All * 16777619u ^ FBuildingGrammar::Hash(Pieces);
			}
		}
		constexpr uint32 Since1215 = 1441477856u;
		TestTrue(FString::Printf(TEXT("hash de todos os estilos: %u, esperado %u"), All, Since1215), All == Since1215);
	});

	It(TEXT("as peças ficam no terreno do prédio e o corpo não passa da altura do tipo"), [this]()
	{
		// O beiral e o letreiro podem passar um pouco; chaminé, antena e torre da mina sobem além da altura.
		constexpr double Slack = 0.6;
		for (const FSample& Sample : Samples())
		{
			int32 Outside = 0, TooTall = 0, Underground = 0, Bodies = 0, Pieces = 0;
			for (uint32 Seed = 0; Seed < 40; ++Seed)
			{
				TArray<FShapePiece> Out;
				FBuildingGrammar::Generate(Input(Sample, Seed * 104729u + 7u), Out);
				Pieces += Out.Num();
				for (const FShapePiece& P : Out)
				{
					FVector Corners[8];
					P.GetCorners(Corners);
					for (const FVector& C : Corners)
					{
						if (FMath::Abs(C.X) > Sample.W * 0.5 + Slack || FMath::Abs(C.Y) > Sample.D * 0.5 + Slack)
						{
							++Outside;
							AddInfo(FString::Printf(TEXT("%s seed %u: kind %d, color %d, size %s at %s, yaw %.0f"), Sample.Style, Seed, static_cast<int32>(P.Kind), static_cast<int32>(P.Color),
								*P.Size.ToString(), *P.Center.ToString(), P.Rotation.Yaw));
							break;
						}
					}
					Underground += P.Bottom() < -0.01 ? 1 : 0;
					if (P.Kind == EShapeKind::Body)
					{
						++Bodies;
						TooTall += P.Top() > Sample.H + 0.01 ? 1 : 0;
					}
					else
					{
						TooTall += P.Top() > Sample.H * 2.2 + 3.0 ? 1 : 0;
					}
				}
			}
			const FString Name = FString::Printf(TEXT("%s %.0fx%.0fx%.0f"), Sample.Style, Sample.W, Sample.D, Sample.H);
			TestEqual(Name + TEXT(": peças fora do terreno"), Outside, 0);
			TestEqual(Name + TEXT(": peças altas demais"), TooTall, 0);
			TestEqual(Name + TEXT(": peças abaixo do chão"), Underground, 0);
			TestTrue(Name + TEXT(": tem corpo"), Bodies >= 40);
			TestTrue(Name + FString::Printf(TEXT(": %d peças em 40 prédios"), Pieces), Pieces >= 40 * (FString(Sample.Style) == TEXT("caixa") ? 1 : 3));
		}
	});

	It(TEXT("todo o papel de parede tem um tom só no mesmo prédio"), [this]()
	{
		TArray<FShapePiece> Out;
		FBuildingGrammar::Generate(Input({ TEXT("torre"), 14.4, 22.4, 52.0 }, 99), Out);
		TSet<float> WallShades;
		for (const FShapePiece& P : Out)
		{
			if (P.Color == EShapeColor::Wall)
			{
				WallShades.Add(P.Shade);
			}
		}
		TestTrue(TEXT("um tom de parede"), WallShades.Num() <= 1);
	});

	It(TEXT("estilo desconhecido vira caixa e a lista de estilos é conhecida"), [this]()
	{
		TArray<FShapePiece> Out;
		FShapeInput In;
		In.Style = TEXT("castelo");
		In.WidthM = 10.0;
		In.DepthM = 12.0;
		In.HeightM = 7.0;
		FBuildingGrammar::Generate(In, Out);
		TestEqual(TEXT("uma peça"), Out.Num(), 1);
		TestEqual(TEXT("do tamanho do prédio"), Out[0].Size, FVector(10.0, 12.0, 7.0));
		TestFalse(TEXT("castelo não é estilo"), FBuildingGrammar::IsStyle(TEXT("castelo")));
		TestTrue(TEXT("torre é estilo"), FBuildingGrammar::IsStyle(TEXT("torre")));
	});

	It(TEXT("a semente do prédio depende do lugar e do tipo, e só deles"), [this]()
	{
		const uint32 A = FBuildingGrammar::SeedFor(FVector2D(100.004, -36.0), 3);
		TestEqual(TEXT("mesmo lugar no centímetro"), FBuildingGrammar::SeedFor(FVector2D(100.0, -36.0), 3), A);
		TestNotEqual(TEXT("outro tipo"), FBuildingGrammar::SeedFor(FVector2D(100.0, -36.0), 4), A);
		TestNotEqual(TEXT("outro lugar"), FBuildingGrammar::SeedFor(FVector2D(108.0, -36.0), 3), A);
	});
}

#endif
