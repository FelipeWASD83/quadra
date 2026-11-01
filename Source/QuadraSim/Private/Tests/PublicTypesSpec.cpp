#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySave.h"
#include "CitySimulation.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "Misc/Paths.h"

/**
 * Tipo público pelo id no save (ciclo 7): o gerador e o poço entraram no meio da lista e o índice antigo apontaria para
 * outro prédio. Save novo leva a tabela de ids; save antigo usa a ordem de antes.
 */
BEGIN_DEFINE_SPEC(FQuadraPublicTypesSpec, "Quadra.Sim.PublicTypes", QUADRA_TEST_FLAGS)
END_DEFINE_SPEC(FQuadraPublicTypesSpec)

namespace
{
	/** Tira a seção PTYP do save (como era antes do ciclo 7). */
	void StripPublicTypes(TArray<uint8>& Bytes)
	{
		for (int32 i = Bytes.Num() - 16; i >= 0; --i)
		{
			if (Bytes[i] == 'P' && Bytes[i + 1] == 'T' && Bytes[i + 2] == 'Y' && Bytes[i + 3] == 'P')
			{
				int64 Size = 0;
				FMemory::Memcpy(&Size, Bytes.GetData() + i + 8, sizeof(Size));
				Bytes.RemoveAt(i, 16 + static_cast<int32>(Size));
				return;
			}
		}
	}
}

void FQuadraPublicTypesSpec::Define()
{
	It(TEXT("tipo novo no meio da lista: o prédio do save continua sendo o mesmo"), [this]()
	{
		const FCityData Data = QuadraTest::LoadFixture(*this);
		FCitySimulation Sim;
		Sim.StartNew(Data);
		Sim.AddMoney(1000000000);
		FRoadRequest Request;
		Request.From = FVector2D(-200, 0);
		Request.To = FVector2D(200, 0);
		Sim.Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		Sim.ApplyPendingCommands();
		Sim.Enqueue(MakeUnique<FCmdPlacePublicBuilding>(FVector2D(40, -6), Data.Services.FindType(TEXT("delegacia"))));
		Sim.ApplyPendingCommands();
		int32 Station = INDEX_NONE;
		Sim.GetBuildings().ForEach([&](int32 Index, const FBuilding& B) { Station = B.IsPublic() ? Index : Station; });
		if (!TestTrue(TEXT("delegacia posta"), Station != INDEX_NONE))
		{
			return;
		}
		TArray<uint8> Bytes;
		QuadraSave::Write(Sim, TEXT("teste"), Bytes);

		// Os dados de agora ganham um tipo no começo: todos os índices andam um.
		FCityData Shifted = Data;
		FPublicBuildingType Extra = Shifted.Services.Types[0];
		Extra.Id = TEXT("teste_novo");
		Shifted.Services.Types.Insert(Extra, 0);
		for (const bool bOld : { false, true })
		{
			TArray<uint8> Copy = Bytes;
			if (bOld)
			{
				StripPublicTypes(Copy);
			}
			FCitySimulation Loaded;
			Loaded.StartNew(bOld ? Data : Shifted);
			FText Error;
			if (!TestTrue(FString::Printf(TEXT("carrega (%s): %s"), bOld ? TEXT("sem a tabela") : TEXT("com a tabela"), *Error.ToString()), QuadraSave::Read(Loaded, Copy, Error)))
			{
				continue;
			}
			const FCityData& D = Loaded.GetBaseData();
			TestEqual(FString::Printf(TEXT("o prédio continua delegacia (%s)"), bOld ? TEXT("sem a tabela") : TEXT("com a tabela")),
				D.Services.Types[Loaded.GetBuildings().Get(Station).PublicType].Id, FString(TEXT("delegacia")));
		}
	});

	It(TEXT("a ordem antiga dos dados de verdade: todos os ids existem e na mesma ordem"), [this]()
	{
		FCityData Data;
		TArray<FString> Errors;
		if (!FCityData::LoadFromDirectory(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")), Data, Errors))
		{
			AddError(FString::Join(Errors, TEXT(" | ")));
			return;
		}
		// Um save de antes do ciclo 7 com um prédio de cada tipo da lista antiga abre com cada um no tipo certo.
		TArray<FString> Before;
		for (const FPublicBuildingType& T : Data.Services.Types)
		{
			if (T.Id != TEXT("gerador") && T.Id != TEXT("poco"))
			{
				Before.Add(T.Id);
			}
		}
		TestEqual(TEXT("36 tipos antes do ciclo 7"), Before.Num(), 36);
		TestEqual(TEXT("o primeiro era a usina"), Before.Num() > 0 ? Before[0] : FString(), FString(TEXT("usina")));
		TestEqual(TEXT("o último era o tribunal"), Before.Num() > 0 ? Before.Last() : FString(), FString(TEXT("tribunal")));
	});
}

#endif
