#include "QuadraTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CitySave.h"
#include "CitySimulation.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryWriter.h"

BEGIN_DEFINE_SPEC(FQuadraSaveSpec, "Quadra.Sim.Save", QUADRA_TEST_FLAGS)
	FCityData Data;
	TUniquePtr<FCitySimulation> Played;
	TUniquePtr<FCitySimulation> Fresh;
	TArray<uint8> Bytes;

	void ExpectRefused(const FString& Fragment)
	{
		const uint32 Before = Fresh->ComputeStateHash();
		FString Error;
		TestFalse(TEXT("save recusado"), QuadraSave::Read(*Fresh, Bytes, Error));
		TestTrue(FString::Printf(TEXT("erro fala de \"%s\" (veio: %s)"), *Fragment, *Error), Error.Contains(Fragment));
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
		FString Error;
		TestTrue(FString::Printf(TEXT("leu o save (%s)"), *Error), QuadraSave::Read(*Fresh, Bytes, Error));
		TestEqual(TEXT("hash do que o save guarda"), QuadraSave::HashState(*Fresh), QuadraSave::HashState(*Played));
		TestEqual(TEXT("dinheiro"), Fresh->GetMoney(), int64(679));
		TestEqual(TEXT("passo"), Fresh->GetClock().GetStepIndex(), int64(37));
		TestEqual(TEXT("dia"), Fresh->GetClock().GetDayIndex(), int64(3));
		TestEqual(TEXT("velocidade"), Fresh->GetClock().GetSpeed(Fresh->GetClock().GetSpeedIndex()).Id, FString(TEXT("2x")));
	});

	It(TEXT("o cabeçalho guarda a versão do jogo"), [this]()
	{
		QuadraSave::FHeader Header;
		FString Error;
		TestTrue(TEXT("cabeçalho lido"), QuadraSave::ReadHeader(Bytes, Header, Error));
		TestEqual(TEXT("versão do jogo"), Header.GameVersion, FString(TEXT("1.2.3")));
		TestEqual(TEXT("versão do formato"), Header.FormatVersion, QuadraSave::FormatVersion);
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

		FString Error;
		TestTrue(FString::Printf(TEXT("leu com seção extra (%s)"), *Error), QuadraSave::Read(*Fresh, Bytes, Error));
		TestEqual(TEXT("hash do que o save guarda"), QuadraSave::HashState(*Fresh), QuadraSave::HashState(*Played));
	});

	It(TEXT("grava e lê de arquivo"), [this]()
	{
		const FString Path = FPaths::Combine(FPaths::AutomationTransientDir(), TEXT("quadra-teste.quadra"));
		FString Error;
		TestTrue(FString::Printf(TEXT("gravou (%s)"), *Error), QuadraSave::SaveToFile(*Played, TEXT("1.2.3"), Path, Error));
		TestTrue(FString::Printf(TEXT("leu (%s)"), *Error), QuadraSave::LoadFromFile(*Fresh, Path, Error));
		TestEqual(TEXT("hash do que o save guarda"), QuadraSave::HashState(*Fresh), QuadraSave::HashState(*Played));
		IFileManager::Get().Delete(*Path);
	});
}

#endif
