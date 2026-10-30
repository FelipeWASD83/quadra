#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TreeShape.h"

BEGIN_DEFINE_SPEC(FQuadraTreeShapeSpec, "Quadra.Sim.Trees", QUADRA_TEST_FLAGS)
	TArray<FTreeSpecies> AllSpecies() const
	{
		FTreeSpecies Branching;
		Branching.Id = TEXT("galhos");
		FTreeSpecies Conifer;
		Conifer.Id = TEXT("conifera");
		Conifer.Form = ETreeForm::Conifer;
		Conifer.HeightM = 16.0;
		FTreeSpecies Palm;
		Palm.Id = TEXT("palmeira");
		Palm.Form = ETreeForm::Palm;
		Palm.LeafSizeM = 4.0;
		return { Branching, Conifer, Palm };
	}
END_DEFINE_SPEC(FQuadraTreeShapeSpec)

void FQuadraTreeShapeSpec::Define()
{
	It(TEXT("a mesma espécie com a mesma semente dá a mesma árvore (hash)"), [this]()
	{
		for (const FTreeSpecies& Species : AllSpecies())
		{
			FTreeModel A, B;
			FTreeGenerator::Generate(Species, 77, A);
			FTreeGenerator::Generate(Species, 77, B);
			TestEqual(Species.Id + TEXT(": hash"), FTreeGenerator::Hash(A), FTreeGenerator::Hash(B));
		}
	});

	It(TEXT("sementes diferentes dão árvores diferentes"), [this]()
	{
		for (const FTreeSpecies& Species : AllSpecies())
		{
			TSet<uint32> Hashes;
			for (uint32 Seed = 0; Seed < 30; ++Seed)
			{
				FTreeModel Model;
				FTreeGenerator::Generate(Species, Seed * 7919u + 1u, Model);
				Hashes.Add(FTreeGenerator::Hash(Model));
			}
			TestEqual(Species.Id + TEXT(": formas diferentes em 30"), Hashes.Num(), 30);
		}
	});

	It(TEXT("a árvore tem tronco no chão, folhas, e a altura perto da pedida"), [this]()
	{
		for (const FTreeSpecies& Species : AllSpecies())
		{
			for (uint32 Seed = 0; Seed < 20; ++Seed)
			{
				FTreeModel Model;
				FTreeGenerator::Generate(Species, Seed, Model);
				const FString Name = FString::Printf(TEXT("%s semente %u"), *Species.Id, Seed);
				TestTrue(Name + TEXT(": tem galho"), Model.Branches.Num() > 0);
				TestTrue(Name + TEXT(": tem folha"), Model.Leaves.Num() >= 5);
				TestTrue(Name + TEXT(": tronco sai do chão"), Model.Branches.Num() > 0 && Model.Branches[0].Start.Z == 0.0 && Model.Branches[0].Depth == 0);
				TestTrue(Name + FString::Printf(TEXT(": altura %.1f m (pedida %.1f)"), Model.HeightM, Species.HeightM),
					Model.HeightM > Species.HeightM * 0.5 && Model.HeightM < Species.HeightM * 1.8);
				TestTrue(Name + TEXT(": copa com caixa"), Model.Crown.IsValid != 0);
				bool bBelow = false;
				for (const FTreeBranch& Branch : Model.Branches)
				{
					bBelow |= Branch.Start.Z < -0.01 || Branch.End.Z < -0.01;
				}
				TestFalse(Name + TEXT(": nenhum galho abaixo do chão"), bBelow);
			}
		}
	});

	It(TEXT("as formas do visual.json são conhecidas"), [this]()
	{
		ETreeForm Form;
		TestTrue(TEXT("galhos"), FTreeGenerator::ParseForm(TEXT("galhos"), Form) && Form == ETreeForm::Branching);
		TestTrue(TEXT("conifera"), FTreeGenerator::ParseForm(TEXT("conifera"), Form) && Form == ETreeForm::Conifer);
		TestTrue(TEXT("palmeira"), FTreeGenerator::ParseForm(TEXT("palmeira"), Form) && Form == ETreeForm::Palm);
		TestFalse(TEXT("baoba não"), FTreeGenerator::ParseForm(TEXT("baoba"), Form));
	});
}

#endif
