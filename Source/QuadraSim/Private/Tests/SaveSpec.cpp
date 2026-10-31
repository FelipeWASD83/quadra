#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySave.h"
#include "CitySimulation.h"
#include "Condo.h"
#include "CivicCommands.h"
#include "BankCommands.h"
#include "EconomyCommands.h"
#include "RoadCommands.h"
#include "ServiceCommands.h"
#include "TrafficCommands.h"
#include "ZoneCommands.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

BEGIN_DEFINE_SPEC(FQuadraSaveSpec, "Quadra.Sim.Save", QUADRA_TEST_FLAGS)
	FCityData Data;
	TUniquePtr<FCitySimulation> Played;
	TUniquePtr<FCitySimulation> Fresh;
	TArray<uint8> Bytes;

	void ExpectRefused(const FString& Fragment)
	{
		const uint32 Before = Fresh->ComputeStateHash();
		FText Error;
		TestFalse(TEXT("save recusado"), QuadraSave::Read(*Fresh, Bytes, Error));
		TestTrue(FString::Printf(TEXT("erro fala de \"%s\" (veio: %s)"), *Fragment, *Error.ToString()), Error.ToString().Contains(Fragment));
		TestEqual(TEXT("partida intacta"), Fresh->ComputeStateHash(), Before);
	}
END_DEFINE_SPEC(FQuadraSaveSpec)

void FQuadraSaveSpec::Define()
{
	BeforeEach([this]()
	{
		Data = QuadraTest::LoadFixture(*this);
		Played = MakeUnique<FCitySimulation>();
		Played->StartNew(Data);
		for (int32 i = 0; i < 37; ++i)
		{
			Played->Step();
		}
		Played->Enqueue(MakeUnique<FCmdAdjustMoney>(-321));
		Played->ApplyPendingCommands();
		Played->GetRandom().GetUnsignedInt();
		Played->GetClock().SetSpeedIndex(Played->GetClock().FindSpeed(TEXT("2x")));
		QuadraSave::Write(*Played, TEXT("1.2.3"), Bytes);

		Fresh = MakeUnique<FCitySimulation>();
		Fresh->StartNew(Data);
	});

	AfterEach([this]()
	{
		Played.Reset();
		Fresh.Reset();
	});

	It(TEXT("ida e volta dá o mesmo estado"), [this]()
	{
		FText Error;
		TestTrue(FString::Printf(TEXT("leu o save (%s)"), *Error.ToString()), QuadraSave::Read(*Fresh, Bytes, Error));
		TestEqual(TEXT("hash do que o save guarda"), QuadraSave::HashState(*Fresh), QuadraSave::HashState(*Played));
		TestEqual(TEXT("dinheiro"), Fresh->GetMoney(), int64(679));
		TestEqual(TEXT("passo"), Fresh->GetClock().GetStepIndex(), int64(37));
		TestEqual(TEXT("dia"), Fresh->GetClock().GetDayIndex(), int64(3));
		TestEqual(TEXT("velocidade"), Fresh->GetClock().GetSpeed(Fresh->GetClock().GetSpeedIndex()).Id, FString(TEXT("2x")));
	});

	It(TEXT("o cabeçalho guarda a versão do jogo"), [this]()
	{
		QuadraSave::FHeader Header;
		FText Error;
		TestTrue(TEXT("cabeçalho lido"), QuadraSave::ReadHeader(Bytes, Header, Error));
		TestEqual(TEXT("versão do jogo"), Header.GameVersion, FString(TEXT("1.2.3")));
		TestEqual(TEXT("versão do formato"), Header.FormatVersion, QuadraSave::FormatVersion);
	});

	It(TEXT("o resumo da lista de saves lê dia e dinheiro sem carregar a cidade"), [this]()
	{
		QuadraSave::FSummary Summary;
		FText Error;
		TestTrue(FString::Printf(TEXT("resumo lido (%s)"), *Error.ToString()), QuadraSave::ReadSummary(Bytes, Summary, Error));
		TestEqual(TEXT("dia"), Summary.DayIndex, Played->GetClock().GetDayIndex());
		TestEqual(TEXT("dinheiro"), Summary.Money, Played->GetMoney());
		TestEqual(TEXT("versão do jogo"), Summary.Header.GameVersion, FString(TEXT("1.2.3")));
		TArray<uint8> Cut = Bytes;
		Cut.SetNum(Cut.Num() - 3);
		TestFalse(TEXT("arquivo cortado não tem resumo"), QuadraSave::ReadSummary(Cut, Summary, Error));
	});

	It(TEXT("assinatura errada é recusada"), [this]()
	{
		Bytes[0] ^= 0xFF;
		ExpectRefused(TEXT("assinatura"));
	});

	It(TEXT("formato mais novo é recusado"), [this]()
	{
		const int32 Newer = QuadraSave::FormatVersion + 1;
		FMemory::Memcpy(Bytes.GetData() + 4, &Newer, sizeof(Newer));
		ExpectRefused(TEXT("mais novo"));
	});

	It(TEXT("arquivo cortado é recusado"), [this]()
	{
		Bytes.SetNum(Bytes.Num() - 3);
		ExpectRefused(TEXT("tamanho inválido"));
	});

	It(TEXT("save só com cabeçalho é recusado"), [this]()
	{
		// Cabeçalho = assinatura + formato + tamanho e texto da versão ("1.2.3").
		Bytes.SetNum(4 + 4 + 4 + 5);
		ExpectRefused(TEXT("faltam seções"));
	});

	It(TEXT("seção desconhecida é pulada"), [this]()
	{
		FMemoryWriter Writer(Bytes);
		Writer.Seek(Bytes.Num());
		uint32 Tag = QuadraSave::Tag('Z', 'Z', 'Z', 'Z');
		int32 Version = 7;
		int64 Size = 4;
		int32 Payload = 12345;
		Writer << Tag << Version << Size << Payload;

		FText Error;
		TestTrue(FString::Printf(TEXT("leu com seção extra (%s)"), *Error.ToString()), QuadraSave::Read(*Fresh, Bytes, Error));
		TestEqual(TEXT("hash do que o save guarda"), QuadraSave::HashState(*Fresh), QuadraSave::HashState(*Played));
	});

	It(TEXT("cidade grande gerada por roteiro: ida e volta, e depois segue igual"), [this]()
	{
		// Roteiro: grade de 9 x 9 ruas, energia e água, quatro serviços, três zonas, gente,
		// carros e 30 dias rodando (poluição, níveis, trânsito, orçamento, marcos).
		FCitySimulation& City = *Played;
		// M19: com pedágio, condomínio e banco ligados (os dados de teste não têm), para o save levar os três.
		FCityData Civic = Data;
		Civic.Traffic.Toll.bEnabled = true;
		Civic.Economy.bCondos = true;
		Civic.Economy.LoanOptions = { { 100000, 24, 0.01 } };
		City.StartNew(Civic);
		Fresh->StartNew(Civic);
		City.AddMoney(1000000000);
		auto Run = [&City](TUniquePtr<FCityCommand> Command) { City.Enqueue(MoveTemp(Command)); City.ApplyPendingCommands(); };
		for (int32 Axis = 0; Axis < 2; ++Axis)
		{
			for (int32 i = -4; i <= 4; ++i)
			{
				FRoadRequest Request;
				Request.From = Axis == 0 ? FVector2D(-320, i * 80) : FVector2D(i * 80, -320);
				Request.To = Axis == 0 ? FVector2D(320, i * 80) : FVector2D(i * 80, 320);
				Request.Type = i == 0 ? Data.Roads.FindType(TEXT("avenida")) : 0;
				Run(MakeUnique<FCmdBuildRoad>(Request));
			}
		}
		// A primeira rua feita (y = -320) é a que tem frente livre no meio dos quarteirões.
		const TCHAR* Public[] = { TEXT("usina"), TEXT("estacao_agua"), TEXT("usina"), TEXT("estacao_agua"), TEXT("delegacia"), TEXT("bombeiros"), TEXT("posto_saude"), TEXT("coleta_lixo") };
		int32 Placed = 0;
		for (int32 i = 0; i < UE_ARRAY_COUNT(Public); ++i)
		{
			const int32 Type = Data.Services.FindType(Public[i]);
			for (int32 Try = 0; Try < 40; ++Try)
			{
				const FVector2D At(-300 + i * 80 + (Try % 8) * 8, (Try < 20 ? -326.0 : -314.0));
				if (City.Preview(FCmdPlacePublicBuilding(At, Type)).bOk)
				{
					Run(MakeUnique<FCmdPlacePublicBuilding>(At, Type));
					++Placed;
					break;
				}
			}
		}
		TestEqual(TEXT("prédios públicos postos"), Placed, static_cast<int32>(UE_ARRAY_COUNT(Public)));
		Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(-330, -330), FVector2D(0, 330)), 0));
		Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(0, -330), FVector2D(330, 0)), 1));
		Run(MakeUnique<FCmdPaintZone>(FBox2D(FVector2D(0, 0), FVector2D(330, 330)), 2));
		// Condomínio no quarteirão de casas, cabines numa rua e na avenida, um empréstimo.
		Run(MakeUnique<FCmdCreateCondo>(FBox2D(FVector2D(-240, -240), FVector2D(-160, -160))));
		Run(MakeUnique<FCmdToggleToll>(FVector2D(-200, 0)));
		Run(MakeUnique<FCmdToggleToll>(FVector2D(40, -80)));
		Run(MakeUnique<FCmdTakeLoan>(0));
		TestEqual(TEXT("um condomínio"), City.GetCondos().Count(), 1);
		TestEqual(TEXT("duas cabines"), City.GetTraffic().GetBooths().Num(), 2);
		TestEqual(TEXT("um empréstimo"), City.GetEconomy().GetLoans().Num(), 1);
		Run(MakeUnique<FCmdGrowBuildings>(2000, INDEX_NONE));
		Run(MakeUnique<FCmdAddResidents>(1000000));
		Run(MakeUnique<FCmdSpawnVehicles>(600));
		for (int32 i = 0; i < 30 * Data.General.StepsPerDay; ++i)
		{
			City.Step();
		}
		TestTrue(FString::Printf(TEXT("cidade grande (%d prédios, %d carros, %lld moradores)"), City.GetBuildings().Num(), City.GetTraffic().Num(), City.GetPopulation()),
			City.GetBuildings().Num() > 300 && City.GetTraffic().Num() > 100 && City.GetPopulation() > 1000);
		TestTrue(TEXT("houve prédio subindo de nível"), City.GetLandValue().GetLevelUps() > 0);

		TArray<uint8> Saved;
		QuadraSave::Write(City, TEXT("1.7.0"), Saved);
		FText Error;
		TestTrue(FString::Printf(TEXT("leu (%s)"), *Error.ToString()), QuadraSave::Read(*Fresh, Saved, Error));
		TestEqual(TEXT("mesmo estado salvável"), QuadraSave::HashState(*Fresh), QuadraSave::HashState(City));
		TestEqual(TEXT("mesmo estado inteiro"), Fresh->ComputeStateHash(), City.ComputeStateHash());
		TArray<uint8> Again;
		QuadraSave::Write(*Fresh, TEXT("1.7.0"), Again);
		TestTrue(TEXT("gravar de novo dá os mesmos bytes"), Again == Saved);
		if (Again != Saved)
		{
			// Diz qual seção mudou, para achar o campo que não volta igual.
			auto Sections = [](const TArray<uint8>& In)
			{
				TMap<uint32, TArray<uint8>> Out;
				FMemoryReader Ar(In);
				uint32 Magic = 0;
				int32 Format = 0;
				int32 Length = 0;
				Ar << Magic << Format << Length;
				Ar.Seek(Ar.Tell() + Length);
				while (Ar.Tell() < Ar.TotalSize())
				{
					uint32 Tag = 0;
					int32 Version = 0;
					int64 Size = 0;
					Ar << Tag << Version << Size;
					TArray<uint8>& Payload = Out.Add(Tag);
					Payload.SetNumUninitialized(Size);
					Ar.Serialize(Payload.GetData(), Size);
				}
				return Out;
			};
			const TMap<uint32, TArray<uint8>> A = Sections(Saved);
			const TMap<uint32, TArray<uint8>> B = Sections(Again);
			for (const TPair<uint32, TArray<uint8>>& Pair : A)
			{
				const TArray<uint8>* Other = B.Find(Pair.Key);
				if (!Other || *Other != Pair.Value)
				{
					int32 First = 0;
					while (Other && First < FMath::Min(Other->Num(), Pair.Value.Num()) && (*Other)[First] == Pair.Value[First])
					{
						++First;
					}
					const ANSICHAR Name[5] = { static_cast<ANSICHAR>(Pair.Key & 0xFF), static_cast<ANSICHAR>((Pair.Key >> 8) & 0xFF), static_cast<ANSICHAR>((Pair.Key >> 16) & 0xFF), static_cast<ANSICHAR>(Pair.Key >> 24), 0 };
					AddError(FString::Printf(TEXT("seção %hs difere: %d bytes contra %d, primeiro byte diferente em %d"), Name, Pair.Value.Num(), Other ? Other->Num() : -1, First));
				}
			}
		}

		// A cidade lida continua exatamente como a original: dias, crescimento, trânsito, sorteios.
		for (int32 i = 0; i < 10 * Data.General.StepsPerDay; ++i)
		{
			City.Step();
			Fresh->Step();
		}
		TestEqual(TEXT("dez dias depois, o mesmo estado"), Fresh->ComputeStateHash(), City.ComputeStateHash());
		TArray<FString> Problems = Fresh->GetRoads().Validate(Data.Roads.Rules.MinLengthM);
		Problems.Append(Fresh->GetZones().Validate(Fresh->GetRoads(), Data));
		Problems.Append(Fresh->GetBuildings().Validate(Fresh->GetZones()));
		Problems.Append(Fresh->GetTraffic().Validate(Fresh->GetRoads(), Data));
		TestTrue(FString::Printf(TEXT("tudo são na cidade lida (%s)"), *FString::Join(Problems, TEXT(" | "))), Problems.Num() == 0);
	});

	It(TEXT("save do formato 1 (até o M6) abre com a data e o dinheiro e a cidade vazia"), [this]()
	{
		TArray<uint8> Old;
		QuadraSave::WriteFormat1(*Played, TEXT("1.6.0"), Old);
		// A partida que vai ler tem cidade: o save antigo não sabia dela, então ela some.
		FRoadRequest Request;
		Request.From = FVector2D(-160, 0);
		Request.To = FVector2D(160, 0);
		Fresh->AddMoney(1000000);
		Fresh->Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		Fresh->ApplyPendingCommands();
		Fresh->Enqueue(MakeUnique<FCmdSetTax>(0, 20));
		Fresh->ApplyPendingCommands();
		TestEqual(TEXT("tinha estrada"), Fresh->GetRoads().NumEdges(), 1);
		FText Error;
		TestTrue(FString::Printf(TEXT("leu o formato 1 (%s)"), *Error.ToString()), QuadraSave::Read(*Fresh, Old, Error));
		TestEqual(TEXT("dinheiro do save"), Fresh->GetMoney(), Played->GetMoney());
		TestEqual(TEXT("dia do save"), Fresh->GetClock().GetDayIndex(), Played->GetClock().GetDayIndex());
		TestEqual(TEXT("cidade vazia"), Fresh->GetRoads().NumEdges(), 0);
		TestEqual(TEXT("imposto padrão"), Fresh->GetEconomy().GetTax(0), Data.Economy.DefaultTax);
	});

	It(TEXT("save de outro mapa é recusado"), [this]()
	{
		FCityData Bigger = Data;
		Bigger.General.CellsPerSide *= 2;
		FCitySimulation Other;
		Other.StartNew(Bigger);
		TArray<uint8> Wrong;
		QuadraSave::Write(Other, TEXT("1.7.0"), Wrong);
		Bytes = Wrong;
		ExpectRefused(TEXT("outro tamanho"));
	});

	It(TEXT("grava e lê de arquivo"), [this]()
	{
		const FString Path = FPaths::Combine(FPaths::AutomationTransientDir(), TEXT("quadra-teste.quadra"));
		FText Error;
		TestTrue(FString::Printf(TEXT("gravou (%s)"), *Error.ToString()), QuadraSave::SaveToFile(*Played, TEXT("1.2.3"), Path, Error));
		TestTrue(FString::Printf(TEXT("leu (%s)"), *Error.ToString()), QuadraSave::LoadFromFile(*Fresh, Path, Error));
		TestEqual(TEXT("hash do que o save guarda"), QuadraSave::HashState(*Fresh), QuadraSave::HashState(*Played));
		IFileManager::Get().Delete(*Path);
	});
}

#endif
