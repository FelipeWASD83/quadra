#include "CitySave.h"
#include "CitySimulation.h"
#include "QuadraSimLog.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

#define LOCTEXT_NAMESPACE "Quadra.Save"

namespace QuadraSave
{
	namespace
	{
		constexpr uint32 TagClock = Tag('C', 'L', 'C', 'K');
		constexpr uint32 TagEconomy = Tag('E', 'C', 'O', 'N');
		constexpr uint32 TagRandom = Tag('R', 'A', 'N', 'D');
		constexpr uint32 TagRoads = Tag('R', 'O', 'A', 'D');
		constexpr uint32 TagZones = Tag('Z', 'O', 'N', 'E');
		constexpr uint32 TagBuildings = Tag('B', 'L', 'D', 'G');
		constexpr uint32 TagTraffic = Tag('T', 'R', 'A', 'F');
		constexpr uint32 TagLand = Tag('L', 'A', 'N', 'D');
		constexpr uint32 TagProgress = Tag('P', 'R', 'O', 'G');
		constexpr uint32 TagTerrain = Tag('T', 'E', 'R', 'R');
		constexpr uint32 TagPlots = Tag('P', 'L', 'O', 'T');
		constexpr uint32 TagTrade = Tag('T', 'R', 'A', 'D');
		constexpr uint32 TagPolitics = Tag('P', 'O', 'L', 'I');
		constexpr uint32 TagWeather = Tag('C', 'L', 'I', 'M');
		constexpr uint32 TagRoadExtras = Tag('R', 'D', 'X', '1');
		constexpr uint32 TagPedestrians = Tag('P', 'E', 'D', 'S');
		constexpr uint32 TagUnlocks = Tag('U', 'N', 'L', 'K');
		constexpr uint32 TagTransit = Tag('O', 'N', 'B', 'S');
		constexpr uint32 TagEducation = Tag('E', 'D', 'U', 'C');
		constexpr uint32 TagCondos = Tag('C', 'O', 'N', 'D');
		/** Ciclo 15: um ponto por mês fechado, para os gráficos. */
		constexpr uint32 TagHistory = Tag('H', 'I', 'S', 'T');
		/** Ciclo 16: distritos (áreas, imposto e políticas locais). */
		constexpr uint32 TagWards = Tag('D', 'I', 'S', 'T');
		/** P1: a fase do dia pendente e o que passa de uma fase para a outra. */
		constexpr uint32 TagDayPhase = Tag('D', 'A', 'Y', 'P');
		/** Opções do mundo (11.3): nome, semente, mapa, relevo, recursos, clima, dificuldade e sandbox. */
		constexpr uint32 TagWorld = Tag('M', 'U', 'N', 'D');
		/**
		 * Ids dos prédios públicos na ordem dos índices gravados nos prédios (ciclo 7). O prédio guarda o tipo
		 * público pelo índice; com tipo novo no meio da lista (o gerador e o poço entraram nas utilidades, antes dos
		 * serviços), o índice antigo apontaria para outro prédio. Na carga, cada índice passa pelo id.
		 */
		constexpr uint32 TagPublicTypes = Tag('P', 'T', 'Y', 'P');
		/**
		 * Tipos públicos que nasceram junto com a tabela (12.3): um save sem ela foi gravado sem eles, então a ordem dele
		 * é a de hoje tirando estes. Tipo novo daqui para frente não precisa entrar aqui (o save já leva a tabela).
		 */
		const TCHAR* PublicIdsSinceTable[] = { TEXT("gerador"), TEXT("poco") };
		constexpr int32 WorldVersion = 1;
		/** Relevo: 2 (M8) com as regiões dos terrenos. Prédios: 2 (M8) com os dias sem recurso. */
		constexpr int32 TerrainVersion = 2;
		constexpr int32 BuildingsVersion = 6;
		constexpr int32 LandVersion = 3;
		constexpr int32 MaxVersionLength = 64;
		/** Economia: 1 = só o dinheiro (até o M6); 2 = dinheiro e o estado da economia; 3 (M8) com o comércio; 4 (M9) com impostos novos e política. */
		constexpr int32 EconomyVersion = 10;
		constexpr int32 TradeVersion = 2;
		/** Trânsito: 2 (M13) com a classe do veículo. */
		constexpr int32 TrafficVersion = 4;

		void WriteSection(FArchive& Ar, uint32 SectionTag, int32 Version, const TArray<uint8>& Payload)
		{
			uint32 T = SectionTag;
			int32 V = Version;
			int64 Size = Payload.Num();
			Ar << T << V << Size;
			Ar.Serialize(const_cast<uint8*>(Payload.GetData()), Payload.Num());
		}

		/** Grava uma seção; Fill escreve o conteúdo dela. */
		template <typename TFill>
		void Section(FArchive& Ar, uint32 SectionTag, int32 Version, TFill&& Fill)
		{
			TArray<uint8> Payload;
			FMemoryWriter W(Payload);
			Fill(W);
			WriteSection(Ar, SectionTag, Version, Payload);
		}

		void WriteBasics(const FCitySimulation& Sim, FArchive& Ar, int32 MoneyVersion)
		{
			Section(Ar, TagClock, 1, [&Sim](FArchive& W)
			{
				const FCityClock& Clock = Sim.GetClock();
				int64 Step = Clock.GetStepIndex();
				int64 Day = Clock.GetDayIndex();
				int32 InDay = Clock.GetStepInDay();
				int32 Speed = Clock.GetSpeedIndex();
				W << Step << Day << InDay << Speed;
			});
			Section(Ar, TagEconomy, MoneyVersion, [&Sim, MoneyVersion](FArchive& W)
			{
				int64 Money = Sim.GetMoney();
				W << Money;
				if (MoneyVersion >= 2)
				{
					const_cast<FEconomy&>(Sim.GetEconomy()).SerializeSave(W, MoneyVersion);
				}
			});
			Section(Ar, TagRandom, 1, [&Sim](FArchive& W)
			{
				int32 Seed = Sim.GetRandomSeed();
				W << Seed;
			});
		}

		void WriteSections(const FCitySimulation& Sim, FArchive& Ar)
		{
			// Gravar não muda nada; o const_cast é porque a mesma rotina grava e lê.
			WriteBasics(Sim, Ar, EconomyVersion);
			Section(Ar, TagRoads, 1, [&Sim](FArchive& W) { const_cast<FRoadGraph&>(Sim.GetRoads()).SerializeSave(W); });
			// M13: sentido, faixas de pedestres e controles numa seção própria, logo depois do grafo (save antigo não tem: fica o padrão).
			Section(Ar, TagRoadExtras, 1, [&Sim](FArchive& W) { const_cast<FRoadGraph&>(Sim.GetRoads()).SerializeExtras(W); });
			Section(Ar, TagZones, 1, [&Sim](FArchive& W) { const_cast<FZoneGrid&>(Sim.GetZones()).SerializeSave(W); });
			Section(Ar, TagBuildings, BuildingsVersion, [&Sim](FArchive& W) { const_cast<FBuildingSet&>(Sim.GetBuildings()).SerializeSave(W, BuildingsVersion); });
			Section(Ar, TagTraffic, TrafficVersion, [&Sim](FArchive& W) { const_cast<FTrafficSystem&>(Sim.GetTraffic()).SerializeSave(W, TrafficVersion); });
			Section(Ar, TagLand, LandVersion, [&Sim](FArchive& W) { const_cast<FLandValueGrid&>(Sim.GetLandValue()).SerializeSave(W, LandVersion); });
			Section(Ar, TagProgress, 1, [&Sim](FArchive& W) { const_cast<FProgression&>(Sim.GetProgression()).SerializeSave(W); });
			Section(Ar, TagTerrain, TerrainVersion, [&Sim](FArchive& W) { const_cast<FTerrain&>(Sim.GetTerrain()).SerializeSave(W, TerrainVersion); });
			Section(Ar, TagPlots, 1, [&Sim](FArchive& W) { const_cast<FLandPlots&>(Sim.GetPlots()).SerializeSave(W); });
			Section(Ar, TagTrade, TradeVersion, [&Sim](FArchive& W) { const_cast<FTrade&>(Sim.GetTrade()).SerializeSave(W, TradeVersion); });
			Section(Ar, TagPolitics, 1, [&Sim](FArchive& W) { const_cast<FPolitics&>(Sim.GetPolitics()).SerializeSave(W); });
			Section(Ar, TagWeather, 1, [&Sim](FArchive& W) { const_cast<FWeather&>(Sim.GetWeather()).SerializeSave(W); });
			Section(Ar, TagPedestrians, 1, [&Sim](FArchive& W) { const_cast<FPedestrianSystem&>(Sim.GetPedestrians()).SerializeSave(W); });
			Section(Ar, TagUnlocks, 2, [&Sim](FArchive& W) { const_cast<FUnlocks&>(Sim.GetUnlocks()).SerializeSave(W, 2); });
			Section(Ar, TagTransit, 1, [&Sim](FArchive& W) { const_cast<FTransitSystem&>(Sim.GetTransit()).SerializeSave(W); });
			Section(Ar, TagEducation, 1, [&Sim](FArchive& W) { const_cast<FEducationSystem&>(Sim.GetEducation()).SerializeSave(W); });
			Section(Ar, TagCondos, 1, [&Sim](FArchive& W) { const_cast<FCondominiums&>(Sim.GetCondos()).SerializeSave(W); });
			Section(Ar, TagHistory, 1, [&Sim](FArchive& W) { const_cast<FCityHistory&>(Sim.GetHistory()).SerializeSave(W); });
			Section(Ar, TagWards, 1, [&Sim](FArchive& W) { const_cast<FCityWards&>(Sim.GetWards()).SerializeSave(W); });
			Section(Ar, TagDayPhase, 1, [&Sim](FArchive& W) { Sim.WriteDayPhase(W); });
			Section(Ar, TagWorld, WorldVersion, [&Sim](FArchive& W) { const_cast<FWorldOptions&>(Sim.GetOptions()).Serialize(W, WorldVersion); });
			Section(Ar, TagPublicTypes, 1, [&Sim](FArchive& W)
			{
				TArray<FString> Ids;
				for (const FPublicBuildingType& Type : Sim.GetBaseData().Services.Types)
				{
					Ids.Add(Type.Id);
				}
				W << Ids;
			});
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

		void WriteHeader(FArchive& Ar, int32 Format, const FString& GameVersion)
		{
			uint32 M = Magic;
			int32 V = Format;
			Ar << M << V;
			WriteShortString(Ar, GameVersion);
		}

		bool ReadHeaderFrom(FArchive& Ar, FHeader& Out, FText& OutError)
		{
			uint32 ReadMagic = 0;
			Ar << ReadMagic;
			if (Ar.IsError() || ReadMagic != Magic)
			{
				OutError = LOCTEXT("AssinaturaErrada", "não é um save do Quadra (assinatura errada)");
				return false;
			}
			Ar << Out.FormatVersion;
			if (Ar.IsError() || Out.FormatVersion < 1)
			{
				OutError = LOCTEXT("CabecalhoCorrompido", "cabeçalho corrompido");
				return false;
			}
			if (Out.FormatVersion > FormatVersion)
			{
				OutError = FText::Format(LOCTEXT("FormatoNovo", "save de formato {0}, mais novo que o deste jogo ({1})"), Out.FormatVersion, FormatVersion);
				return false;
			}
			if (!ReadShortString(Ar, Out.GameVersion))
			{
				OutError = LOCTEXT("CabecalhoVersao", "cabeçalho corrompido (versão do jogo)");
				return false;
			}
			return true;
		}

		/** O que já apareceu no arquivo, para conferir no fim. */
		struct FSeen
		{
			bool bClock = false;
			bool bEconomy = false;
			bool bRandom = false;
			int32 CitySections = 0;
		};

		bool ReadSection(uint32 SectionTag, int32 Version, FArchive& Ar, FLoadedCity& City, FSeen& Seen, bool& bKnown, FText& OutError)
		{
			auto Expect = [&](int32 Max, const TCHAR* Name)
			{
				if (Version < 1 || Version > Max)
				{
					OutError = FText::Format(LOCTEXT("VersaoSecao", "seção {0} em versão {1} desconhecida"), FText::AsCultureInvariant(Name), Version);
					return false;
				}
				return true;
			};
			bKnown = true;
			if (SectionTag == TagClock)
			{
				if (!Expect(1, TEXT("relógio"))) { return false; }
				Ar << City.StepIndex << City.DayIndex << City.StepInDay << City.SpeedIndex;
				Seen.bClock = true;
			}
			else if (SectionTag == TagEconomy)
			{
				if (!Expect(EconomyVersion, TEXT("economia"))) { return false; }
				Ar << City.Money;
				// Versão 1 (até o M6) só tinha o dinheiro: impostos e contas começam do padrão.
				if (Version >= 2)
				{
					City.Economy.SerializeSave(Ar, Version);
					City.bEconomy = true;
				}
				Seen.bEconomy = true;
			}
			else if (SectionTag == TagRandom)
			{
				if (!Expect(1, TEXT("sorteio"))) { return false; }
				Ar << City.Seed;
				Seen.bRandom = true;
			}
			else if (SectionTag == TagRoads)
			{
				if (!Expect(1, TEXT("estradas"))) { return false; }
				City.Roads.SerializeSave(Ar);
				++Seen.CitySections;
			}
			else if (SectionTag == TagRoadExtras)
			{
				if (!Expect(1, TEXT("estradas (M13)"))) { return false; }
				City.Roads.SerializeExtras(Ar);
			}
			else if (SectionTag == TagZones)
			{
				if (!Expect(1, TEXT("zonas"))) { return false; }
				City.Zones.SerializeSave(Ar);
				++Seen.CitySections;
			}
			else if (SectionTag == TagBuildings)
			{
				if (!Expect(BuildingsVersion, TEXT("prédios"))) { return false; }
				City.Buildings.SerializeSave(Ar, Version);
				++Seen.CitySections;
			}
			else if (SectionTag == TagTraffic)
			{
				if (!Expect(TrafficVersion, TEXT("trânsito"))) { return false; }
				City.Traffic.SerializeSave(Ar, Version);
			}
			else if (SectionTag == TagLand)
			{
				if (!Expect(LandVersion, TEXT("terreno"))) { return false; }
				City.LandValue.SerializeSave(Ar, Version);
			}
			else if (SectionTag == TagProgress)
			{
				if (!Expect(1, TEXT("marcos"))) { return false; }
				City.Progression.SerializeSave(Ar);
			}
			else if (SectionTag == TagTerrain)
			{
				if (!Expect(TerrainVersion, TEXT("relevo"))) { return false; }
				City.Terrain.SerializeSave(Ar, Version);
				City.bTerrain = !Ar.IsError();
			}
			else if (SectionTag == TagPlots)
			{
				if (!Expect(1, TEXT("terrenos"))) { return false; }
				City.Plots.SerializeSave(Ar);
				City.bPlots = !Ar.IsError();
			}
			else if (SectionTag == TagTrade)
			{
				if (!Expect(TradeVersion, TEXT("comércio"))) { return false; }
				City.Trade.SerializeSave(Ar, Version);
				City.bTrade = !Ar.IsError();
			}
			else if (SectionTag == TagPolitics)
			{
				if (!Expect(1, TEXT("política"))) { return false; }
				City.Politics.SerializeSave(Ar);
				City.bPolitics = !Ar.IsError();
			}
			else if (SectionTag == TagPedestrians)
			{
				if (!Expect(1, TEXT("pedestres"))) { return false; }
				City.Pedestrians.SerializeSave(Ar);
				City.bPedestrians = !Ar.IsError();
			}
			else if (SectionTag == TagPublicTypes)
			{
				if (!Expect(1, TEXT("tipos públicos"))) { return false; }
				Ar << City.PublicTypeIds;
				City.bPublicTypes = !Ar.IsError();
			}
			else if (SectionTag == TagCondos)
			{
				if (!Expect(1, TEXT("condomínios"))) { return false; }
				City.Condos.SerializeSave(Ar);
				City.bCondos = !Ar.IsError();
			}
			else if (SectionTag == TagDayPhase)
			{
				if (!Expect(1, TEXT("fase do dia"))) { return false; }
				Ar << City.DayPhase << City.PendingBuildingsBefore;
				for (int32& Displaced : City.PendingDisplaced)
				{
					Ar << Displaced;
				}
			}
			else if (SectionTag == TagWards)
			{
				if (!Expect(1, TEXT("distritos"))) { return false; }
				City.Wards.SerializeSave(Ar);
				City.bWards = !Ar.IsError();
			}
			else if (SectionTag == TagHistory)
			{
				if (!Expect(1, TEXT("histórico"))) { return false; }
				City.History.SerializeSave(Ar);
				City.bHistory = !Ar.IsError();
			}
			else if (SectionTag == TagEducation)
			{
				if (!Expect(1, TEXT("educação"))) { return false; }
				City.Education.SerializeSave(Ar);
				City.bEducation = !Ar.IsError();
			}
			else if (SectionTag == TagTransit)
			{
				if (!Expect(1, TEXT("ônibus"))) { return false; }
				City.Transit.SerializeSave(Ar);
				City.bTransit = !Ar.IsError();
			}
			else if (SectionTag == TagUnlocks)
			{
				if (!Expect(2, TEXT("desbloqueios"))) { return false; }
				City.Unlocks.SerializeSave(Ar, Version);
				City.bUnlocks = !Ar.IsError();
			}
			else if (SectionTag == TagWorld)
			{
				if (!Expect(WorldVersion, TEXT("mundo"))) { return false; }
				City.World.Serialize(Ar, Version);
				City.bWorld = !Ar.IsError();
			}
			else if (SectionTag == TagWeather)
			{
				if (!Expect(1, TEXT("tempo"))) { return false; }
				City.Weather.SerializeSave(Ar);
				City.bWeather = !Ar.IsError();
			}
			else
			{
				bKnown = false;
			}
			if (Ar.IsError())
			{
				OutError = LOCTEXT("SecaoCortada", "seção cortada no meio");
				return false;
			}
			return true;
		}

		/** O save aponta para tipos pelo índice dos JSON de agora: confere que todos existem. */
		bool CheckAgainstData(const FLoadedCity& City, const FCityData& Data, FText& OutError)
		{
			bool bOk = true;
			City.Roads.ForEachEdge([&](FRoadEdgeId, const FRoadEdge& Edge)
			{
				bOk &= Data.Roads.Types.IsValidIndex(Edge.Type);
			});
			City.Buildings.ForEach([&](int32, const FBuilding& B)
			{
				bOk &= B.IsPublic() ? Data.Services.Types.IsValidIndex(B.PublicType) : (Data.Buildings.Types.IsValidIndex(B.Type) && Data.Zones.Types.IsValidIndex(B.Zone));
			});
			City.Zones.ForEachCell([&](int32, const FZoneCell& Cell)
			{
				bOk &= Cell.Zone == INDEX_NONE || Data.Zones.Types.IsValidIndex(Cell.Zone);
			});
			if (!bOk)
			{
				OutError = LOCTEXT("TiposSumiram", "o save usa tipos de estrada, zona ou prédio que os dados de agora não têm");
				return false;
			}
			const int32 GridSize = FMath::Max(1, FMath::CeilToInt32(Data.General.MapSizeM() / Data.LandValue.GridM));
			if (City.LandValue.GetSize() != GridSize)
			{
				OutError = LOCTEXT("OutroMapa", "o save é de um mapa de outro tamanho");
				return false;
			}
			if (City.bTerrain && City.Terrain.GetPointsPerSide() != Data.General.CellsPerSide + 1)
			{
				OutError = LOCTEXT("OutroMapa", "o save é de um mapa de outro tamanho");
				return false;
			}
			if (City.bEconomy && City.Economy.GetTaxes().Num() != Data.Zones.Types.Num())
			{
				OutError = LOCTEXT("OutrasZonas", "o save tem outro número de zonas");
				return false;
			}
			return true;
		}
	}

	void Write(const FCitySimulation& Sim, const FString& GameVersion, TArray<uint8>& Out)
	{
		Out.Reset();
		FMemoryWriter Ar(Out);
		WriteHeader(Ar, FormatVersion, GameVersion);
		WriteSections(Sim, Ar);
	}

	void WriteFormat1(const FCitySimulation& Sim, const FString& GameVersion, TArray<uint8>& Out)
	{
		Out.Reset();
		FMemoryWriter Ar(Out);
		WriteHeader(Ar, 1, GameVersion);
		WriteBasics(Sim, Ar, 1);
	}

	bool ReadHeader(const TArray<uint8>& Bytes, FHeader& OutHeader, FText& OutError)
	{
		FMemoryReader Ar(Bytes);
		return ReadHeaderFrom(Ar, OutHeader, OutError);
	}

	bool ReadSummary(const TArray<uint8>& Bytes, FSummary& Out, FText& OutError)
	{
		FMemoryReader Ar(Bytes);
		if (!ReadHeaderFrom(Ar, Out.Header, OutError))
		{
			return false;
		}
		while (Ar.Tell() < Ar.TotalSize())
		{
			uint32 SectionTag = 0;
			int32 Version = 0;
			int64 Size = 0;
			Ar << SectionTag << Version << Size;
			const int64 Start = Ar.Tell();
			if (Ar.IsError() || Size < 0 || Start + Size > Ar.TotalSize())
			{
				OutError = LOCTEXT("ArquivoCortado", "arquivo cortado");
				return false;
			}
			if (SectionTag == TagClock)
			{
				int64 Step = 0;
				Ar << Step << Out.DayIndex;
			}
			else if (SectionTag == TagEconomy)
			{
				Ar << Out.Money;
			}
			Ar.Seek(Start + Size);
		}
		return !Ar.IsError();
	}

	bool Read(FCitySimulation& Sim, const TArray<uint8>& Bytes, FText& OutError)
	{
		FMemoryReader Ar(Bytes);
		FHeader Header;
		if (!ReadHeaderFrom(Ar, Header, OutError))
		{
			return false;
		}

		// Tudo vai para uma cidade à parte; a partida só muda no fim, se nada falhou.
		TUniquePtr<FLoadedCity> City = MakeUnique<FLoadedCity>();
		Sim.PrepareEmpty(*City);
		FSeen Seen;
		while (Ar.Tell() < Ar.TotalSize())
		{
			uint32 SectionTag = 0;
			int32 Version = 0;
			int64 Size = 0;
			Ar << SectionTag << Version << Size;
			const int64 Start = Ar.Tell();
			if (Ar.IsError() || Size < 0 || Start + Size > Ar.TotalSize())
			{
				OutError = LOCTEXT("TamanhoInvalido", "seção com tamanho inválido (arquivo cortado?)");
				return false;
			}

			FMemoryReaderView Section(MakeArrayView(Bytes.GetData() + Start, static_cast<int32>(Size)));
			bool bKnown = false;
			if (!ReadSection(SectionTag, Version, Section, *City, Seen, bKnown, OutError))
			{
				return false;
			}
			if (bKnown && Section.Tell() != Size)
			{
				OutError = LOCTEXT("SobraDados", "seção com sobra de dados");
				return false;
			}
			Ar.Seek(Start + Size);
		}

		if (!Seen.bClock || !Seen.bEconomy || !Seen.bRandom)
		{
			OutError = LOCTEXT("FaltamSecoes", "faltam seções obrigatórias (relógio, economia ou sorteio)");
			return false;
		}
		if (Seen.CitySections != 0 && Seen.CitySections != 3)
		{
			OutError = LOCTEXT("Juntos", "estradas, zonas e prédios precisam vir juntos");
			return false;
		}
		// Tipo público pelo id (ciclo 7): o índice gravado vira o índice de hoje do mesmo prédio.
		{
			TArray<FString> Ids = City->PublicTypeIds;
			if (!City->bPublicTypes)
			{
				Ids.Reset();
				for (const FPublicBuildingType& Type : Sim.GetBaseData().Services.Types)
				{
					bool bNew = false;
					for (const TCHAR* Since : PublicIdsSinceTable)
					{
						bNew |= Type.Id == Since;
					}
					if (!bNew)
					{
						Ids.Add(Type.Id);
					}
				}
			}
			TArray<int32> Map;
			for (const FString& Id : Ids)
			{
				Map.Add(Sim.GetBaseData().Services.FindType(Id));
			}
			City->Buildings.RemapPublicTypes(Map);
		}
		// O tamanho do mapa e o resto das opções do mundo vêm do save: confere contra os dados com elas.
		FCityData Effective = Sim.GetBaseData();
		if (City->bWorld)
		{
			City->World.ApplyTo(Effective);
		}
		if (!CheckAgainstData(*City, Effective, OutError))
		{
			return false;
		}

		Sim.RestoreLoaded(*City);
		UE_LOG(LogCitySave, Log, TEXT("Save lido (formato %d, jogo %s): dia %lld, dinheiro %lld, %d trecho(s), %d prédio(s), %d veículo(s)%s"),
			Header.FormatVersion, *Header.GameVersion, Sim.GetClock().GetDayIndex(), Sim.GetMoney(), Sim.GetRoads().NumEdges(), Sim.GetBuildings().Num(),
			Sim.GetTraffic().Num(), Header.FormatVersion < 2 ? TEXT(" (formato antigo: só data e dinheiro, cidade vazia)") : TEXT(""));
		return true;
	}

	bool SaveToFile(const FCitySimulation& Sim, const FString& GameVersion, const FString& Path, FText& OutError)
	{
		TArray<uint8> Bytes;
		Write(Sim, GameVersion, Bytes);
		// Grava ao lado e troca no fim, para um travamento no meio não estragar o save anterior.
		const FString Temporary = Path + TEXT(".tmp");
		if (!FFileHelper::SaveArrayToFile(Bytes, *Temporary))
		{
			OutError = FText::Format(LOCTEXT("NaoGravou", "não consegui gravar {0}"), FText::AsCultureInvariant(Temporary));
			return false;
		}
		if (!IFileManager::Get().Move(*Path, *Temporary, true, true))
		{
			OutError = FText::Format(LOCTEXT("NaoTrocou", "não consegui trocar {0}"), FText::AsCultureInvariant(Path));
			return false;
		}
		UE_LOG(LogCitySave, Log, TEXT("Salvo em %s (%d bytes)"), *Path, Bytes.Num());
		return true;
	}

	bool LoadFromFile(FCitySimulation& Sim, const FString& Path, FText& OutError)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *Path))
		{
			OutError = FText::Format(LOCTEXT("NaoEncontrado", "save não encontrado: {0}"), FText::AsCultureInvariant(Path));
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

#undef LOCTEXT_NAMESPACE
