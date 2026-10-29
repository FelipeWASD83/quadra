#include "CitySave.h"
#include "CitySimulation.h"
#include "QuadraSimLog.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace QuadraSave
{
	namespace
	{
		constexpr uint32 TagClock = Tag('C', 'L', 'C', 'K');
		constexpr uint32 TagEconomy = Tag('E', 'C', 'O', 'N');
		constexpr uint32 TagRandom = Tag('R', 'A', 'N', 'D');
		constexpr int32 MaxVersionLength = 64;

		/** Estado lido do arquivo; só vai para a simulação quando tudo foi lido sem erro. */
		struct FStaged
		{
			bool bClock = false;
			int64 StepIndex = 0;
			int64 DayIndex = 0;
			int32 StepInDay = 0;
			int32 SpeedIndex = 0;

			bool bEconomy = false;
			int64 Money = 0;

			bool bRandom = false;
			int32 Seed = 0;
		};

		void WriteSection(FArchive& Ar, uint32 SectionTag, int32 Version, const TArray<uint8>& Payload)
		{
			uint32 T = SectionTag;
			int32 V = Version;
			int64 Size = Payload.Num();
			Ar << T << V << Size;
			Ar.Serialize(const_cast<uint8*>(Payload.GetData()), Payload.Num());
		}

		void WriteSections(const FCitySimulation& Sim, FArchive& Ar)
		{
			{
				TArray<uint8> Payload;
				FMemoryWriter W(Payload);
				const FCityClock& Clock = Sim.GetClock();
				int64 Step = Clock.GetStepIndex();
				int64 Day = Clock.GetDayIndex();
				int32 InDay = Clock.GetStepInDay();
				int32 Speed = Clock.GetSpeedIndex();
				W << Step << Day << InDay << Speed;
				WriteSection(Ar, TagClock, 1, Payload);
			}
			{
				TArray<uint8> Payload;
				FMemoryWriter W(Payload);
				int64 Money = Sim.GetMoney();
				W << Money;
				WriteSection(Ar, TagEconomy, 1, Payload);
			}
			{
				TArray<uint8> Payload;
				FMemoryWriter W(Payload);
				int32 Seed = Sim.GetRandomSeed();
				W << Seed;
				WriteSection(Ar, TagRandom, 1, Payload);
			}
		}

		void WriteShortString(FArchive& Ar, const FString& Text)
		{
			FTCHARToUTF8 Utf8(*Text.Left(MaxVersionLength));
			int32 Length = Utf8.Length();
			Ar << Length;
			Ar.Serialize(const_cast<ANSICHAR*>(Utf8.Get()), Length);
		}

		bool ReadShortString(FArchive& Ar, FString& Out)
		{
			int32 Length = 0;
			Ar << Length;
			if (Ar.IsError() || Length < 0 || Length > MaxVersionLength * 4)
			{
				return false;
			}
			TArray<ANSICHAR> Buffer;
			Buffer.SetNumZeroed(Length + 1);
			Ar.Serialize(Buffer.GetData(), Length);
			if (Ar.IsError())
			{
				return false;
			}
			Out = FString(UTF8_TO_TCHAR(Buffer.GetData()));
			return true;
		}

		bool ReadHeaderFrom(FArchive& Ar, FHeader& Out, FString& OutError)
		{
			uint32 ReadMagic = 0;
			Ar << ReadMagic;
			if (Ar.IsError() || ReadMagic != Magic)
			{
				OutError = TEXT("não é um save do Quadra (assinatura errada)");
				return false;
			}
			Ar << Out.FormatVersion;
			if (Ar.IsError() || Out.FormatVersion < 1)
			{
				OutError = TEXT("cabeçalho corrompido");
				return false;
			}
			if (Out.FormatVersion > FormatVersion)
			{
				OutError = FString::Printf(TEXT("save de formato %d, mais novo que o deste jogo (%d)"), Out.FormatVersion, FormatVersion);
				return false;
			}
			if (!ReadShortString(Ar, Out.GameVersion))
			{
				OutError = TEXT("cabeçalho corrompido (versão do jogo)");
				return false;
			}
			return true;
		}

		bool ReadSection(uint32 SectionTag, int32 Version, FArchive& Ar, FStaged& Staged, FString& OutError)
		{
			if (SectionTag == TagClock)
			{
				if (Version != 1) { OutError = FString::Printf(TEXT("relógio em versão %d desconhecida"), Version); return false; }
				Ar << Staged.StepIndex << Staged.DayIndex << Staged.StepInDay << Staged.SpeedIndex;
				Staged.bClock = !Ar.IsError();
			}
			else if (SectionTag == TagEconomy)
			{
				if (Version != 1) { OutError = FString::Printf(TEXT("economia em versão %d desconhecida"), Version); return false; }
				Ar << Staged.Money;
				Staged.bEconomy = !Ar.IsError();
			}
			else if (SectionTag == TagRandom)
			{
				if (Version != 1) { OutError = FString::Printf(TEXT("sorteio em versão %d desconhecida"), Version); return false; }
				Ar << Staged.Seed;
				Staged.bRandom = !Ar.IsError();
			}
			if (Ar.IsError())
			{
				OutError = TEXT("seção cortada no meio");
				return false;
			}
			return true;
		}
	}

	void Write(const FCitySimulation& Sim, const FString& GameVersion, TArray<uint8>& Out)
	{
		Out.Reset();
		FMemoryWriter Ar(Out);
		uint32 M = Magic;
		int32 V = FormatVersion;
		Ar << M << V;
		WriteShortString(Ar, GameVersion);
		WriteSections(Sim, Ar);
	}

	bool ReadHeader(const TArray<uint8>& Bytes, FHeader& OutHeader, FString& OutError)
	{
		FMemoryReader Ar(Bytes);
		return ReadHeaderFrom(Ar, OutHeader, OutError);
	}

	bool Read(FCitySimulation& Sim, const TArray<uint8>& Bytes, FString& OutError)
	{
		FMemoryReader Ar(Bytes);
		FHeader Header;
		if (!ReadHeaderFrom(Ar, Header, OutError))
		{
			return false;
		}

		FStaged Staged;
		while (Ar.Tell() < Ar.TotalSize())
		{
			uint32 SectionTag = 0;
			int32 Version = 0;
			int64 Size = 0;
			Ar << SectionTag << Version << Size;
			const int64 Start = Ar.Tell();
			if (Ar.IsError() || Size < 0 || Start + Size > Ar.TotalSize())
			{
				OutError = TEXT("seção com tamanho inválido (arquivo cortado?)");
				return false;
			}

			FMemoryReaderView Section(MakeArrayView(Bytes.GetData() + Start, static_cast<int32>(Size)));
			if (!ReadSection(SectionTag, Version, Section, Staged, OutError))
			{
				return false;
			}
			if (Section.Tell() != Size && (SectionTag == TagClock || SectionTag == TagEconomy || SectionTag == TagRandom))
			{
				OutError = TEXT("seção com sobra de dados");
				return false;
			}
			Ar.Seek(Start + Size);
		}

		if (!Staged.bClock || !Staged.bEconomy || !Staged.bRandom)
		{
			OutError = TEXT("faltam seções obrigatórias (relógio, economia ou sorteio)");
			return false;
		}

		Sim.GetClock().RestoreProgress(Staged.StepIndex, Staged.DayIndex, Staged.StepInDay, Staged.SpeedIndex);
		Sim.RestoreEconomy(Staged.Money);
		Sim.RestoreRandom(Staged.Seed);
		UE_LOG(LogCitySave, Log, TEXT("Save lido (formato %d, jogo %s): dia %lld, dinheiro %lld"),
			Header.FormatVersion, *Header.GameVersion, Staged.DayIndex, Staged.Money);
		return true;
	}

	bool SaveToFile(const FCitySimulation& Sim, const FString& GameVersion, const FString& Path, FString& OutError)
	{
		TArray<uint8> Bytes;
		Write(Sim, GameVersion, Bytes);
		// Grava ao lado e troca no fim, para um travamento no meio não estragar o save anterior.
		const FString Temporary = Path + TEXT(".tmp");
		if (!FFileHelper::SaveArrayToFile(Bytes, *Temporary))
		{
			OutError = FString::Printf(TEXT("não consegui gravar %s"), *Temporary);
			return false;
		}
		if (!IFileManager::Get().Move(*Path, *Temporary, true, true))
		{
			OutError = FString::Printf(TEXT("não consegui trocar %s"), *Path);
			return false;
		}
		UE_LOG(LogCitySave, Log, TEXT("Salvo em %s (%d bytes)"), *Path, Bytes.Num());
		return true;
	}

	bool LoadFromFile(FCitySimulation& Sim, const FString& Path, FString& OutError)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *Path))
		{
			OutError = FString::Printf(TEXT("save não encontrado: %s"), *Path);
			return false;
		}
		return Read(Sim, Bytes, OutError);
	}

	uint32 HashState(const FCitySimulation& Sim)
	{
		TArray<uint8> Bytes;
		FMemoryWriter Ar(Bytes);
		WriteSections(Sim, Ar);
		return FCrc::MemCrc32(Bytes.GetData(), Bytes.Num());
	}
}
