// Comandos de console de depuração (quadra.*). Cada marco acrescenta os do seu sistema.

#include "QuadraCitySubsystem.h"
#include "QuadraSimLog.h"
#include "RoadCommands.h"
#include "WardCommands.h"
#include "ZoneCommands.h"
#include "EconomyCommands.h"
#include "ServiceCommands.h"
#include "TrafficCommands.h"
#include "District.h"
#include "ClassCommands.h"
#include "TransitCommands.h"
#include "EducationCommands.h"
#include "BankCommands.h"
#include "CivicCommands.h"
#include "Condo.h"
#include "Unlocks.h"
#include "Education.h"
#include "LandCommands.h"
#include "QuadraWorldVisuals.h"
#include "QuadraTreeRenderer.h"
#include "EngineUtils.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace
{
	UQuadraCitySubsystem* CityOf(UWorld* World)
	{
		UQuadraCitySubsystem* City = World ? World->GetSubsystem<UQuadraCitySubsystem>() : nullptr;
		if (!City)
		{
			UE_LOG(LogCity, Warning, TEXT("quadra.*: nenhum jogo rodando neste mundo"));
		}
		else if (!City->IsReady())
		{
			UE_LOG(LogCity, Warning, TEXT("quadra.*: os dados têm erro; só quadra.RecarregarDados funciona"));
		}
		return City;
	}

	void Report(bool bOk, const FString& Message)
	{
		if (bOk)
		{
			UE_LOG(LogCity, Display, TEXT("%s"), *Message);
		}
		else
		{
			UE_LOG(LogCity, Warning, TEXT("%s"), *Message);
		}
	}

	void Money(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		int64 Amount = 0;
		if (!City || !City->IsReady() || Args.Num() != 1 || !LexTryParseString(Amount, *Args[0]))
		{
			Report(false, TEXT("uso: quadra.Dinheiro <valor> (negativo tira)"));
			return;
		}
		City->Enqueue(MakeUnique<FCmdAdjustMoney>(Amount));
		Report(true, FString::Printf(TEXT("quadra.Dinheiro: %lld na fila"), Amount));
	}

	void World(const TArray<FString>& Args, UWorld* InWorld)
	{
		UQuadraCitySubsystem* City = CityOf(InWorld);
		if (!City || !City->IsReady())
		{
			Report(false, TEXT("quadra.Mundo: sem partida"));
			return;
		}
		const FCityData& Data = City->GetSim().GetBaseData();
		FWorldOptions Options = FWorldOptions::Defaults(Data);
		Options.Seed = City->GetSim().GetOptions().Seed;
		for (const FString& Arg : Args)
		{
			const int32 Preset = Data.Difficulty.Find(Arg);
			int32 Seed = 0;
			if (Preset != INDEX_NONE)
			{
				Options.Difficulty = Data.Difficulty.Presets[Preset];
			}
			else if (Arg == TEXT("sandbox"))
			{
				Options.Sandbox.bEnabled = true;
			}
			else if (LexTryParseString(Seed, *Arg))
			{
				Options.Seed = Seed;
			}
			else
			{
				Report(false, TEXT("uso: quadra.Mundo [facil|normal|dificil] [sandbox] [semente]: começa um mundo novo"));
				return;
			}
		}
		City->NewWorld(Options);
		Report(true, FString::Printf(TEXT("quadra.Mundo: dificuldade %s%s, semente %d"), *Options.Difficulty.Id, Options.Sandbox.bEnabled ? TEXT(", sandbox") : TEXT(""), Options.Seed));
	}

	void Speed(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady() || Args.Num() != 1)
		{
			Report(false, TEXT("uso: quadra.Velocidade <id do geral.json, ex. pausa, 1x, 4x>"));
			return;
		}
		const int32 Index = City->GetSim().GetClock().FindSpeed(Args[0]);
		if (Index == INDEX_NONE)
		{
			Report(false, FString::Printf(TEXT("quadra.Velocidade: \"%s\" não existe"), *Args[0]));
			return;
		}
		City->SetSpeedIndex(Index);
	}

	void State(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady())
		{
			return;
		}
		const bool bToFile = Args.Num() > 0 && Args[0] == TEXT("arquivo");
		FString Path;
		const FString Json = City->DumpState(bToFile, Path);
		Report(true, FString::Printf(TEXT("quadra.Estado: %s"), *Json));
		if (bToFile)
		{
			Report(true, FString::Printf(TEXT("quadra.Estado: gravado em %s"), *Path));
		}
	}

	void Overlay(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City)
		{
			return;
		}
		// Com o nome de um mapa, pinta o chão (M6); com 0 ou 1 (ou nada), liga o painel de números (F3).
		if (Args.Num() > 0 && Args[0] != TEXT("0") && Args[0] != TEXT("1"))
		{
			for (int32 Map = 0; Map < QuadraMapCount; ++Map)
			{
				if (Args[0] == QuadraMapId(static_cast<EQuadraMap>(Map)))
				{
					City->SetMapMode(static_cast<EQuadraMap>(Map));
					Report(true, FString::Printf(TEXT("quadra.Overlay: mapa %s"), *QuadraMapName(static_cast<EQuadraMap>(Map)).ToString()));
					return;
				}
			}
			TArray<FString> Ids;
			for (int32 Map = 0; Map < QuadraMapCount; ++Map)
			{
				Ids.Add(QuadraMapId(static_cast<EQuadraMap>(Map)));
			}
			Report(false, FString::Printf(TEXT("quadra.Overlay: mapa \"%s\" não existe (%s; ou 0/1 para o painel F3)"), *Args[0], *FString::Join(Ids, TEXT(", "))));
			return;
		}
		const bool bVisible = Args.Num() > 0 ? Args[0] != TEXT("0") : !City->IsOverlayVisible();
		City->SetOverlayVisible(bVisible);
		Report(true, FString::Printf(TEXT("quadra.Overlay: %s"), bVisible ? TEXT("ligado") : TEXT("desligado")));
	}

	void Save(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City)
		{
			return;
		}
		FText Message;
		const bool bOk = City->SaveGame(Args.Num() > 0 ? Args[0] : FString(TEXT("rapido")), Message);
		Report(bOk, FString::Printf(TEXT("quadra.Salvar: %s"), *Message.ToString()));
	}

	void Load(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City)
		{
			return;
		}
		FText Message;
		const bool bOk = City->LoadGame(Args.Num() > 0 ? Args[0] : FString(TEXT("rapido")), Message);
		Report(bOk, FString::Printf(TEXT("quadra.Carregar: %s"), *Message.ToString()));
	}

	void Reload(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = World ? World->GetSubsystem<UQuadraCitySubsystem>() : nullptr;
		if (!City)
		{
			Report(false, TEXT("quadra.RecarregarDados: nenhum jogo rodando"));
			return;
		}
		FString Message;
		const bool bOk = City->ReloadData(Message);
		Report(bOk, FString::Printf(TEXT("quadra.RecarregarDados: %s"), *Message));
	}

	bool ParseNumbers(const TArray<FString>& Args, int32 First, int32 Count, TArray<double>& Out)
	{
		Out.Reset();
		for (int32 i = First; i < First + Count; ++i)
		{
			double Value = 0.0;
			if (!Args.IsValidIndex(i) || !LexTryParseString(Value, *Args[i]))
			{
				return false;
			}
			Out.Add(Value);
		}
		return true;
	}

	void Road(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		const TCHAR* Usage = TEXT("uso: quadra.Estrada x1 y1 x2 y2 [tipo] [cx cy] (metros; cx cy faz curva)");
		if (!City || !City->IsReady() || !ParseNumbers(Args, 0, 4, N))
		{
			Report(false, Usage);
			return;
		}
		FRoadRequest Request;
		Request.From = FVector2D(N[0], N[1]);
		Request.To = FVector2D(N[2], N[3]);
		Request.Type = City->GetSim().GetData().Roads.InitialTypeIndex;
		int32 Next = 4;
		if (Args.IsValidIndex(Next) && !FCString::IsNumeric(*Args[Next]))
		{
			Request.Type = City->GetSim().GetData().Roads.FindType(Args[Next]);
			if (Request.Type == INDEX_NONE)
			{
				Report(false, FString::Printf(TEXT("quadra.Estrada: tipo \"%s\" não existe no estradas.json"), *Args[Next]));
				return;
			}
			++Next;
		}
		TArray<double> Control;
		if (Args.IsValidIndex(Next))
		{
			if (!ParseNumbers(Args, Next, 2, Control))
			{
				Report(false, Usage);
				return;
			}
			Request.bCurved = true;
			Request.Control = FVector2D(Control[0], Control[1]);
		}
		const FRoadPlan Plan = FRoadPlanner::Plan(City->GetSim().GetRoads(), City->GetSim().GetData(), Request, &City->GetSim().GetTerrain());
		Report(Plan.bOk, Plan.bOk
			? FString::Printf(TEXT("quadra.Estrada: %.0f m, custo %lld, %d trecho(s); na fila"), Plan.Length, Plan.Cost, Plan.Waypoints.Num() - 1)
			: FString::Printf(TEXT("quadra.Estrada: recusada, %s"), *Plan.Reason.ToString()));
		if (Plan.bOk)
		{
			City->Enqueue(MakeUnique<FCmdBuildRoad>(Request));
		}
	}

	void Ward(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		if (!City || !City->IsReady() || !ParseNumbers(Args, 0, 4, N))
		{
			Report(false, TEXT("uso: quadra.Distrito x1 y1 x2 y2 [indice] (sem índice cria um distrito; com ele, soma a área)"));
			return;
		}
		const int32 Index = Args.Num() > 4 ? FCString::Atoi(*Args[4]) : INDEX_NONE;
		const FBox2D Area(FVector2D(FMath::Min(N[0], N[2]), FMath::Min(N[1], N[3])), FVector2D(FMath::Max(N[0], N[2]), FMath::Max(N[1], N[3])));
		City->Enqueue(MakeUnique<FCmdDrawWard>(Area, Index));
		Report(true, TEXT("quadra.Distrito: na fila"));
	}

	void WardTax(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady() || Args.Num() < 2)
		{
			Report(false, TEXT("uso: quadra.DistritoImposto indice pontos (de -5 a +5)"));
			return;
		}
		City->Enqueue(MakeUnique<FCmdSetWardTax>(FCString::Atoi(*Args[0]), FCString::Atoi(*Args[1])));
		Report(true, TEXT("quadra.DistritoImposto: na fila"));
	}

	void WardPolicy(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady() || Args.Num() < 3)
		{
			Report(false, TEXT("uso: quadra.DistritoPolitica indice id_da_politica 1|0"));
			return;
		}
		const int32 Policy = City->GetSim().GetData().Politics.FindPolicy(Args[1]);
		City->Enqueue(MakeUnique<FCmdSetWardPolicy>(FCString::Atoi(*Args[0]), Policy, Args[2] != TEXT("0")));
		Report(true, TEXT("quadra.DistritoPolitica: na fila"));
	}

	void ConvertRoad(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		if (!City || !City->IsReady() || Args.Num() < 3 || !ParseNumbers(Args, 0, 2, N))
		{
			Report(false, TEXT("uso: quadra.ConverterVia x y tipo (converte o trecho mais perto, até 20 m)"));
			return;
		}
		const FCitySimulation& Sim = City->GetSim();
		const int32 Type = Sim.GetData().Roads.FindType(Args[2]);
		const FRoadEdgeId Edge = Sim.GetRoads().FindNearestEdge(FVector2D(N[0], N[1]), 20.0);
		if (Type == INDEX_NONE || !Edge.IsSet())
		{
			Report(false, Type == INDEX_NONE ? TEXT("quadra.ConverterVia: tipo de via desconhecido") : TEXT("quadra.ConverterVia: nenhuma estrada perto desse ponto"));
			return;
		}
		City->Enqueue(MakeUnique<FCmdConvertRoad>(Edge, Type));
		Report(true, FString::Printf(TEXT("quadra.ConverterVia: trecho %d na fila"), Edge.Index));
	}

	void Demolish(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		if (!City || !City->IsReady() || !ParseNumbers(Args, 0, 2, N))
		{
			Report(false, TEXT("uso: quadra.Demolir x y (demole o prédio público no ponto ou o trecho mais perto, até 20 m)"));
			return;
		}
		const FCitySimulation& Sim = City->GetSim();
		const int32 Cell = Sim.GetZones().FindCellContaining(FVector2D(N[0], N[1]));
		const int32 Building = Cell == INDEX_NONE ? INDEX_NONE : Sim.GetZones().GetCell(Cell).Building;
		if (Building != INDEX_NONE && Sim.GetBuildings().Get(Building).IsPublic())
		{
			City->Enqueue(MakeUnique<FCmdDemolishPublicBuilding>(Building));
			Report(true, FString::Printf(TEXT("quadra.Demolir: prédio público %d na fila"), Building));
			return;
		}
		const FRoadEdgeId Edge = Sim.GetRoads().FindNearestEdge(FVector2D(N[0], N[1]), 20.0);
		if (!Edge.IsSet())
		{
			Report(false, TEXT("quadra.Demolir: nenhuma estrada perto desse ponto"));
			return;
		}
		City->Enqueue(MakeUnique<FCmdDemolishRoad>(Edge));
		Report(true, FString::Printf(TEXT("quadra.Demolir: trecho %d na fila"), Edge.Index));
	}

	void ValidateGraph(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady())
		{
			return;
		}
		const FCitySimulation& Sim = City->GetSim();
		const FRoadGraph& Roads = Sim.GetRoads();
		TArray<FString> Problems = Roads.Validate(Sim.GetData().Roads.Rules.MinLengthM);
		Problems.Append(Sim.GetZones().Validate(Roads, Sim.GetData()));
		Problems.Append(Sim.GetBuildings().Validate(Sim.GetZones()));
		for (const FString& Problem : Problems)
		{
			UE_LOG(LogRoads, Error, TEXT("quadra.ValidarGrafo: %s"), *Problem);
		}
		Report(Problems.Num() == 0, FString::Printf(TEXT("quadra.ValidarGrafo: %d nó(s), %d trecho(s), %.2f km, %d célula(s) de zona, %d prédio(s), %d problema(s)"),
			Roads.NumNodes(), Roads.NumEdges(), Roads.TotalLength() / 1000.0, Sim.GetZones().NumCells(), Sim.GetBuildings().Num(), Problems.Num()));
	}

	void DrawGraph(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City)
		{
			return;
		}
		const bool bDraw = Args.Num() > 0 ? Args[0] != TEXT("0") : !City->IsGraphDrawn();
		City->SetGraphDrawn(bDraw);
		Report(true, FString::Printf(TEXT("quadra.DesenharGrafo: %s"), bDraw ? TEXT("ligado") : TEXT("desligado")));
	}

	int32 ZoneFromArg(const UQuadraCitySubsystem& City, const FString& Arg, bool& bOk)
	{
		bOk = true;
		if (Arg == TEXT("apagar"))
		{
			return INDEX_NONE;
		}
		const int32 Zone = City.GetSim().GetData().Zones.FindType(Arg);
		bOk = Zone != INDEX_NONE;
		return Zone;
	}

	void Zone(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		const TCHAR* Usage = TEXT("uso: quadra.Zona <id do zonas.json ou apagar> x1 y1 x2 y2 (metros)");
		if (!City || !City->IsReady() || Args.Num() != 5 || !ParseNumbers(Args, 1, 4, N))
		{
			Report(false, Usage);
			return;
		}
		bool bOk = false;
		const int32 ZoneIndex = ZoneFromArg(*City, Args[0], bOk);
		if (!bOk)
		{
			Report(false, FString::Printf(TEXT("quadra.Zona: zona \"%s\" não existe"), *Args[0]));
			return;
		}
		const FBox2D Area(FVector2D(FMath::Min(N[0], N[2]), FMath::Min(N[1], N[3])), FVector2D(FMath::Max(N[0], N[2]), FMath::Max(N[1], N[3])));
		const int32 Changes = FCmdPaintZone::CountChanges(City->GetSim(), Area, ZoneIndex);
		Report(Changes > 0, FString::Printf(TEXT("quadra.Zona: %d célula(s) mudam"), Changes));
		if (Changes > 0)
		{
			City->Enqueue(MakeUnique<FCmdPaintZone>(Area, ZoneIndex));
		}
	}

	void Grow(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		int32 Count = 0;
		if (!City || !City->IsReady() || Args.Num() < 1 || !LexTryParseString(Count, *Args[0]) || Count <= 0)
		{
			Report(false, TEXT("uso: quadra.CrescerPredios <n> [zona] (até n prédios em cada zona, ou só na zona dada)"));
			return;
		}
		int32 ZoneIndex = INDEX_NONE;
		if (Args.Num() > 1)
		{
			bool bOk = false;
			ZoneIndex = ZoneFromArg(*City, Args[1], bOk);
			if (!bOk || ZoneIndex == INDEX_NONE)
			{
				Report(false, FString::Printf(TEXT("quadra.CrescerPredios: zona \"%s\" não existe"), *Args[1]));
				return;
			}
		}
		City->Enqueue(MakeUnique<FCmdGrowBuildings>(Count, ZoneIndex));
		Report(true, TEXT("quadra.CrescerPredios: na fila"));
	}

	void Residents(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		int32 Count = 0;
		if (!City || !City->IsReady() || Args.Num() != 1 || !LexTryParseString(Count, *Args[0]) || Count <= 0)
		{
			Report(false, TEXT("uso: quadra.Cidadaos <n> (põe até n moradores nas casas com vaga)"));
			return;
		}
		City->Enqueue(MakeUnique<FCmdAddResidents>(Count));
		Report(true, TEXT("quadra.Cidadaos: na fila"));
	}

	void AdvanceDays(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		int32 Days = 0;
		if (!City || !City->IsReady() || Args.Num() != 1 || !LexTryParseString(Days, *Args[0]) || Days <= 0)
		{
			Report(false, TEXT("uso: quadra.AvancarDias <n> (roda n dias de simulação agora)"));
			return;
		}
		City->Enqueue(MakeUnique<FCmdAdvanceDays>(Days));
		Report(true, TEXT("quadra.AvancarDias: na fila"));
	}

	void Tax(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		int32 Percent = 0;
		if (!City || !City->IsReady() || Args.Num() != 2 || !LexTryParseString(Percent, *Args[1]))
		{
			Report(false, TEXT("uso: quadra.Imposto <zona> <percentual>"));
			return;
		}
		const int32 Zone = City->GetSim().GetData().Zones.FindType(Args[0]);
		if (Zone == INDEX_NONE)
		{
			Report(false, FString::Printf(TEXT("quadra.Imposto: zona \"%s\" não existe"), *Args[0]));
			return;
		}
		City->Enqueue(MakeUnique<FCmdSetTax>(Zone, Percent));
		Report(true, TEXT("quadra.Imposto: na fila"));
	}

	void Funding(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady())
		{
			return;
		}
		if (Args.Num() == 0)
		{
			FString Text;
			for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
			{
				Text += FString::Printf(TEXT(" %s %d%%"), ServiceKindId(static_cast<EServiceKind>(Kind)), City->GetSim().GetEconomy().GetExtras().Funding[Kind]);
			}
			Report(true, TEXT("quadra.Verba:") + Text);
			return;
		}
		int32 Percent = 0;
		const int32 Kind = FindServiceKind(Args[0]);
		if (Args.Num() != 2 || Kind == INDEX_NONE || !LexTryParseString(Percent, *Args[1]))
		{
			Report(false, TEXT("uso: quadra.Verba [servico percentual] (sem nada lista; servico: energia, agua, policia...)"));
			return;
		}
		City->Enqueue(MakeUnique<FCmdSetFunding>(static_cast<EServiceKind>(Kind), Percent));
		Report(true, TEXT("quadra.Verba: na fila"));
	}

	void Fire(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		if (!City || !City->IsReady() || Args.Num() != 2 || !ParseNumbers(Args, 0, 2, N))
		{
			Report(false, TEXT("uso: quadra.Fogo x y (põe fogo no prédio de zona da célula; depuração do ciclo 7)"));
			return;
		}
		FCitySimulation& Sim = City->GetSim();
		const int32 Cell = Sim.GetZones().FindCellContaining(FVector2D(N[0], N[1]));
		const int32 Building = Cell == INDEX_NONE ? INDEX_NONE : Sim.GetZones().GetCell(Cell).Building;
		if (Building == INDEX_NONE || Sim.GetBuildings().Get(Building).IsPublic())
		{
			Report(false, TEXT("quadra.Fogo: nenhum prédio de zona aí"));
			return;
		}
		Sim.GetBuildingsMutable().SetFireDays(Building, 1);
		Report(true, FString::Printf(TEXT("quadra.Fogo: prédio %d pegando fogo"), Building));
	}

	void PlaceService(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		if (!City || !City->IsReady() || Args.Num() != 3 || !ParseNumbers(Args, 1, 2, N))
		{
			Report(false, TEXT("uso: quadra.Servico <id do utilidades.json ou servicos.json> x y (metros, numa célula ao lado da estrada)"));
			return;
		}
		const int32 Type = City->GetSim().GetData().Services.FindType(Args[0]);
		if (Type == INDEX_NONE)
		{
			Report(false, FString::Printf(TEXT("quadra.Servico: prédio \"%s\" não existe"), *Args[0]));
			return;
		}
		const FVector2D At(N[0], N[1]);
		const FCommandResult Check = City->GetSim().Preview(FCmdPlacePublicBuilding(At, Type));
		Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.Servico: custa %lld; na fila"), Check.Cost) : FString::Printf(TEXT("quadra.Servico: recusado, %s"), *Check.Reason.ToString()));
		if (Check.bOk)
		{
			City->Enqueue(MakeUnique<FCmdPlacePublicBuilding>(At, Type));
		}
	}

	void Coverage(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady())
		{
			Report(false, TEXT("uso: quadra.Cobertura [servico] (energia, agua, policia, bombeiro, saude, lixo)"));
			return;
		}
		int32 Only = INDEX_NONE;
		if (Args.Num() > 0)
		{
			Only = FindServiceKind(Args[0]);
			if (Only == INDEX_NONE)
			{
				Report(false, FString::Printf(TEXT("quadra.Cobertura: serviço \"%s\" não existe (energia, agua, policia, bombeiro, saude, lixo)"), *Args[0]));
				return;
			}
		}
		const FCityServices& Services = City->GetSim().GetServices();
		for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
		{
			if (Only != INDEX_NONE && Kind != Only)
			{
				continue;
			}
			const FServiceTotals& T = Services.GetTotals(static_cast<EServiceKind>(Kind));
			const TCHAR* Unit = IsUtility(static_cast<EServiceKind>(Kind)) ? TEXT("pontos") : TEXT("prédios");
			Report(true, FString::Printf(TEXT("quadra.Cobertura %s: %d prédio(s) público(s), %.0f de %.0f %s usados, pedido %.0f; %d atendido(s), %d sem"),
				ServiceKindId(static_cast<EServiceKind>(Kind)), T.Providers, T.Used, T.Capacity, Unit, T.Demand, T.Served, T.Unserved));
		}
		Report(true, FString::Printf(TEXT("quadra.Cobertura: %d rede(s) de estrada, %d prédio(s) abandonado(s)"), Services.NumComponents(), Services.GetAbandoned()));
	}

	void Graphics(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady())
		{
			return;
		}
		static const TCHAR* Ids[QuadraGraphicsOptionCount] = { TEXT("janela"), TEXT("resolucao_tela"), TEXT("qualidade"), TEXT("sombras"), TEXT("pos_processamento"),
			TEXT("texturas"), TEXT("efeitos"), TEXT("desfoque_movimento"), TEXT("suavizacao"), TEXT("escala"), TEXT("geracao_de_quadros"), TEXT("reflex"), TEXT("vsync"), TEXT("limite_fps") };
		if (Args.Num() >= 1)
		{
			int32 Option = INDEX_NONE;
			for (int32 i = 0; i < QuadraGraphicsOptionCount; ++i)
			{
				Option = Args[0] == Ids[i] ? i : Option;
			}
			const int32 Delta = Args.Num() > 1 && Args[1] == TEXT("-") ? -1 : 1;
			if (Option == INDEX_NONE)
			{
				TArray<FString> Names;
				for (const TCHAR* Id : Ids)
				{
					Names.Add(Id);
				}
				Report(false, FString::Printf(TEXT("uso: quadra.Graficos [opção] [+|-]; opções: %s"), *FString::Join(Names, TEXT(", "))));
				return;
			}
			const FString Blocked = City->GetGraphics().GetBlockedReason(static_cast<EQuadraGraphicsOption>(Option)).ToString();
			if (!Blocked.IsEmpty())
			{
				Report(false, FString::Printf(TEXT("quadra.Graficos: %s não muda: %s"), Ids[Option], *Blocked));
				return;
			}
			City->GetGraphics().Step(static_cast<EQuadraGraphicsOption>(Option), Delta);
		}
		Report(true, FString::Printf(TEXT("quadra.Graficos: %s"), *City->GetGraphics().Describe()));
	}

	void Vehicles(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		int32 Count = 0;
		if (!City || !City->IsReady() || Args.Num() != 1 || !LexTryParseString(Count, *Args[0]) || Count <= 0)
		{
			Report(false, TEXT("uso: quadra.Veiculos <n> (põe n viagens de teste entre pontos sorteados da malha)"));
			return;
		}
		City->Enqueue(MakeUnique<FCmdSpawnVehicles>(Count));
		Report(true, TEXT("quadra.Veiculos: na fila"));
	}

	void Pedestrians(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		const int32 Count = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 0;
		if (!City || !City->IsReady() || Count <= 0)
		{
			Report(false, TEXT("uso: quadra.Pedestres <n> (põe n grupos andando entre pontos perto uns dos outros)"));
			return;
		}
		City->Enqueue(MakeUnique<FCmdSpawnPedestrians>(Count));
		Report(true, FString::Printf(TEXT("quadra.Pedestres: na fila (andando agora: %d, chegaram %lld, atravessaram %lld)"),
			City->GetSim().GetPedestrians().Num(), City->GetSim().GetPedestrians().GetStats().Arrived, City->GetSim().GetPedestrians().GetStats().Crossings));
	}

	/** Trecho perto de x y (até 20 m) e a posição nele. */
	FRoadEdgeId EdgeNear(const UQuadraCitySubsystem& City, const TArray<double>& N, double& OutAlong)
	{
		return City.GetSim().GetRoads().FindNearestEdge(FVector2D(N[0], N[1]), 20.0, &OutAlong);
	}

	void Oneway(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		if (!City || !City->IsReady() || !ParseNumbers(Args, 0, 2, N))
		{
			Report(false, TEXT("uso: quadra.Sentido x y (inverte a mão única do trecho perto do ponto)"));
			return;
		}
		double Along = 0.0;
		const FRoadEdgeId Edge = EdgeNear(*City, N, Along);
		const FCommandResult Check = Edge.IsSet() ? City->GetSim().Preview(FCmdFlipOneway(Edge)) : FCommandResult::Fail(FText::AsCultureInvariant(TEXT("nenhum trecho perto")));
		if (Check.bOk)
		{
			City->Enqueue(MakeUnique<FCmdFlipOneway>(Edge));
		}
		Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.Sentido: trecho %d na fila"), Edge.Index) : FString::Printf(TEXT("quadra.Sentido: %s"), *Check.Reason.ToString()));
	}

	void Control(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		const int32 Control = Args.Num() > 2 ? FindNodeControl(Args[2]) : INDEX_NONE;
		if (!City || !City->IsReady() || !ParseNumbers(Args, 0, 2, N) || Control == INDEX_NONE)
		{
			Report(false, TEXT("uso: quadra.Controle x y <auto|nenhum|sinal|pare|preferencia|rotatoria_p|rotatoria_m|rotatoria_g>"));
			return;
		}
		const FRoadNodeId Node = City->GetSim().GetRoads().FindNearestNode(FVector2D(N[0], N[1]), 20.0);
		const FCommandResult Check = Node.IsSet() ? City->GetSim().Preview(FCmdSetNodeControl(Node, static_cast<ENodeControl>(Control))) : FCommandResult::Fail(FText::AsCultureInvariant(TEXT("nenhum cruzamento perto")));
		if (Check.bOk)
		{
			City->Enqueue(MakeUnique<FCmdSetNodeControl>(Node, static_cast<ENodeControl>(Control)));
		}
		Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.Controle: cruzamento %d, custa %lld; na fila"), Node.Index, Check.Cost) : FString::Printf(TEXT("quadra.Controle: %s"), *Check.Reason.ToString()));
	}

	void SignalTiming(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		if (!City || !City->IsReady() || !ParseNumbers(Args, 0, 4, N))
		{
			Report(false, TEXT("uso: quadra.Sinal x y ciclo_s divisao (ciclo 0 e divisão 0 voltam ao automático; divisão = parte do verde da primeira fase, 0,25 a 0,75)"));
			return;
		}
		const FRoadNodeId Node = City->GetSim().GetRoads().FindNearestNode(FVector2D(N[0], N[1]), 20.0);
		const FCmdSetSignalTiming Command(Node, static_cast<float>(N[2]), static_cast<float>(N[3]));
		const FCommandResult Check = Node.IsSet() ? City->GetSim().Preview(Command) : FCommandResult::Fail(FText::AsCultureInvariant(TEXT("nenhum cruzamento perto")));
		if (Check.bOk)
		{
			City->Enqueue(MakeUnique<FCmdSetSignalTiming>(Node, static_cast<float>(N[2]), static_cast<float>(N[3])));
		}
		Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.Sinal: cruzamento %d, custa %lld; na fila"), Node.Index, Check.Cost) : FString::Printf(TEXT("quadra.Sinal: %s"), *Check.Reason.ToString()));
	}

	void Crossing(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		if (!City || !City->IsReady() || !ParseNumbers(Args, 0, 2, N))
		{
			Report(false, TEXT("uso: quadra.Faixa x y (põe ou tira a faixa de pedestres no ponto; perto do cruzamento vai no braço)"));
			return;
		}
		double Along = 0.0;
		const FRoadEdgeId Edge = EdgeNear(*City, N, Along);
		const FCommandResult Check = Edge.IsSet() ? City->GetSim().Preview(FCmdToggleCrossing(Edge, Along)) : FCommandResult::Fail(FText::AsCultureInvariant(TEXT("nenhum trecho perto")));
		if (Check.bOk)
		{
			City->Enqueue(MakeUnique<FCmdToggleCrossing>(Edge, Along));
		}
		Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.Faixa: trecho %d a %.0f m; na fila"), Edge.Index, Along) : FString::Printf(TEXT("quadra.Faixa: %s"), *Check.Reason.ToString()));
	}

	void Lanes(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		if (!City || !City->IsReady() || !ParseNumbers(Args, 0, 2, N))
		{
			Report(false, TEXT("uso: quadra.Faixas x y (o trecho perto: sentido, faixas, faixas de pedestres; e o cruzamento perto: controle e braços)"));
			return;
		}
		const FCitySimulation& Sim = City->GetSim();
		const FRoadGraph& Roads = Sim.GetRoads();
		double Along = 0.0;
		const FRoadEdgeId Edge = EdgeNear(*City, N, Along);
		if (Edge.IsSet())
		{
			const FRoadEdge& E = Roads.GetEdge(Edge);
			const FRoadType& Type = Sim.GetData().Roads.Types[E.Type];
			const TCHAR* Way = E.Oneway == ERoadOneway::Both ? TEXT("mão dupla") : (E.Oneway == ERoadOneway::AtoB ? TEXT("só de A para B") : TEXT("só de B para A"));
			Report(true, FString::Printf(TEXT("quadra.Faixas: trecho %d (%s), %s, %d faixa(s) por sentido%s, %.0f m; faixa de pedestres: A %s, B %s, meio %d"),
				Edge.Index, *Type.Id, Way, E.Oneway == ERoadOneway::Both ? Type.LanesPerDirection : Type.LanesPerDirection, Type.MedianM > 0.0 ? TEXT(", com canteiro") : TEXT(""),
				E.Length, E.bCrossA ? TEXT("sim") : TEXT("não"), E.bCrossB ? TEXT("sim") : TEXT("não"), E.MidCrossings.Num()));
		}
		const FRoadNodeId Node = Roads.FindNearestNode(FVector2D(N[0], N[1]), 30.0);
		if (Node.IsSet())
		{
			const FRoadNode& Nd = Roads.GetNode(Node);
			TArray<FString> Arms;
			for (const FRoadEdgeId Arm : Nd.Edges)
			{
				Arms.Add(FString::Printf(TEXT("%d(%s, fase %d, %s)"), Arm.Index, *Sim.GetData().Roads.Types[Roads.GetEdge(Arm).Type].Id, FTrafficSystem::SignalPhaseOf(Roads, Node, Arm),
					Sim.GetTraffic().IsArmGreen(Roads, Sim.GetData(), Node, Arm) ? TEXT("verde") : TEXT("fechado")));
			}
			Report(true, FString::Printf(TEXT("quadra.Faixas: cruzamento %d, controle %s (valendo %s), braços: %s"), Node.Index, NodeControlId(Nd.Control),
				NodeControlId(FTrafficSystem::EffectiveControl(Roads, Sim.GetData(), Node)), *FString::Join(Arms, TEXT(", "))));
		}
		if (!Edge.IsSet() && !Node.IsSet())
		{
			Report(false, TEXT("quadra.Faixas: nada perto desse ponto"));
		}
	}

	void BuildingClass(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		const int32 Class = Args.Num() > 2 ? FindCitizenClass(Args[2]) : INDEX_NONE;
		if (!City || !City->IsReady() || !ParseNumbers(Args, 0, 2, N) || Class == INDEX_NONE)
		{
			Report(false, TEXT("uso: quadra.Classe x y <baixa|media|alta> (troca a classe do prédio de moradia no ponto; sem classe, mostra a nota do lugar)"));
			if (City && City->IsReady() && Args.Num() >= 2 && ParseNumbers(Args, 0, 2, N))
			{
				const FCitySimulation& Sim = City->GetSim();
				const FVector2D Point(N[0], N[1]);
				FString Line;
				for (int32 c = 0; c < CitizenClassCount; ++c)
				{
					Line += FString::Printf(TEXT(" %s: nota %.2f, demanda %.2f;"), CitizenClassId(c), Sim.GetLandValue().ClassScore(c, Point, Sim.GetData()), Sim.GetEconomy().GetClassDemand(c));
				}
				Report(true, FString::Printf(TEXT("quadra.Classe em (%.0f, %.0f):%s ruído %.2f"), N[0], N[1], *Line, Sim.GetLandValue().NoiseAt(Point)));
			}
			return;
		}
		const int32 Building = FindZoneBuildingAt(City->GetSim(), FVector2D(N[0], N[1]));
		const FCommandResult Check = City->GetSim().Preview(FCmdSetBuildingClass(Building, Class));
		if (Check.bOk)
		{
			City->Enqueue(MakeUnique<FCmdSetBuildingClass>(Building, Class));
		}
		Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.Classe: prédio %d vira %s; na fila"), Building, CitizenClassId(Class)) : FString::Printf(TEXT("quadra.Classe: %s"), *Check.Reason.ToString()));
	}

	void Commerce(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		if (City && City->IsReady() && Args.Num() == 1)
		{
			// Um tipo: quantos há, quem é cliente e o que ele pede.
			const FCityData& Data = City->GetSim().GetData();
			const int32 Type = Data.Buildings.Types.IndexOfByPredicate([&Args](const FBuildingType& T) { return T.Id == Args[0]; });
			if (Type == INDEX_NONE)
			{
				Report(false, FString::Printf(TEXT("quadra.Comercio: o tipo \"%s\" não existe no predios.json"), *Args[0]));
				return;
			}
			const FBuildingType& T = Data.Buildings.Types[Type];
			int32 Count = 0;
			City->GetSim().GetBuildings().ForEach([&](int32, const FBuilding& B) { Count += !B.IsPublic() && B.Type == Type ? 1 : 0; });
			FString Clients;
			for (int32 c = 0; c < CitizenClassCount; ++c)
			{
				Clients += (T.ClientMask & (1u << c)) ? FString::Printf(TEXT(" %s"), CitizenClassId(c)) : FString();
			}
			Report(true, FString::Printf(TEXT("quadra.Comercio %s: %d na cidade; nível %d, %d vagas, clientes:%s%s%s; trânsito x%.1f"), *T.Id, Count, T.Level, T.Jobs, *Clients,
				T.bNeedsAvenue ? TEXT("; pede avenida") : TEXT(""), T.bNeedsCar ? TEXT("; cliente de carro") : TEXT(""), T.TrafficFactor));
			return;
		}
		if (!City || !City->IsReady() || !ParseNumbers(Args, 0, 2, N))
		{
			Report(false, TEXT("uso: quadra.Comercio x y (o peso de cada tipo de comércio na célula de zona mais perto do ponto) ou quadra.Comercio tipo"));
			return;
		}
		FCitySimulation& Sim = City->GetSim();
		const FZoneGrid& Zones = Sim.GetZones();
		const int32 Cell = Zones.FindCellAt(FVector2D(N[0], N[1]), Zones.GetCellSize() * 0.75);
		if (Cell == INDEX_NONE)
		{
			Report(false, TEXT("quadra.Comercio: nenhuma célula de zona perto desse ponto"));
			return;
		}
		const FGrowRules Rules = Sim.MakeGrowRules();
		const FCityData& Data = Sim.GetData();
		TArray<TPair<int32, double>> Weights;
		double Total = 0.0;
		for (int32 t = 0; t < Data.Buildings.Types.Num(); ++t)
		{
			const FBuildingType& Type = Data.Buildings.Types[t];
			if (Data.Zones.Types.IsValidIndex(Type.Zone) && Data.Zones.Types[Type.Zone].Role == EZoneRole::Commerce)
			{
				const double W = Rules.TypeWeight ? Rules.TypeWeight(t, Zones.GetCell(Cell)) : 1.0;
				Weights.Add(TPair<int32, double>(t, W));
				Total += W;
			}
		}
		FString Line;
		for (const TPair<int32, double>& W : Weights)
		{
			const FBuildingType& Type = Data.Buildings.Types[W.Key];
			Line += FString::Printf(TEXT(" %s (n%d): %.1f%s;"), *Type.Id, Type.Level, W.Value, Total > 0.0 ? *FString::Printf(TEXT(" = %.0f%%"), 100.0 * W.Value / Total) : TEXT(""));
		}
		Report(true, FString::Printf(TEXT("quadra.Comercio na célula %d (o nível conta à parte; o peso escolhe entre os tipos do mesmo nível):%s"), Cell, *Line));
	}

	void Reach(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady())
		{
			return;
		}
		const FCitySimulation& Sim = City->GetSim();
		const FCityServices& Services = Sim.GetServices();
		TArray<double> N;
		if (Args.Num() == 1 && Args[0].IsNumeric())
		{
			N = { 0.0, 0.0 };
		}
		else if (!ParseNumbers(Args, 0, 2, N))
		{
			const FGarbageDay& G = Services.GetGarbage();
			Report(true, FString::Printf(TEXT("quadra.Alcance (sem ponto, o lixo de ontem): coletado %.0f, reciclado %.0f, no aterro %.0f, levado para fora %.0f; aterros com %.0f de %.0f. Uso: quadra.Alcance x y para o prédio público perto."),
				G.Collected, G.Recycled, G.Landfilled, G.Exported, G.LandfillStored, G.LandfillCapacity));
			return;
		}
		const FVector2D Point(N[0], N[1]);
		int32 Best = INDEX_NONE;
		double BestDist = FMath::Square(60.0);
		if (Args.Num() == 1 && Args[0].IsNumeric())
		{
			// Um número só: o índice do prédio (o mesmo que o F3 e o log mostram).
			const int32 Index = FCString::Atoi(*Args[0]);
			Best = Sim.GetBuildings().IsAlive(Index) && Sim.GetBuildings().Get(Index).IsPublic() ? Index : INDEX_NONE;
			BestDist = -1.0;
		}
		Sim.GetBuildings().ForEach([&](int32 Id, const FBuilding& B)
		{
			const double D = FVector2D::DistSquared(B.Center, Point);
			if (B.IsPublic() && D < BestDist)
			{
				Best = Id;
				BestDist = D;
			}
		});
		if (Best == INDEX_NONE)
		{
			Report(false, TEXT("quadra.Alcance: nenhum prédio público a até 60 m desse ponto (ou com esse índice)"));
			return;
		}
		const FBuilding& B = Sim.GetBuildings().Get(Best);
		const FPublicBuildingType& Type = Sim.GetData().Services.Types[B.PublicType];
		const TPair<int32, int32> R = Services.GetReach(Best);
		Report(true, FString::Printf(TEXT("quadra.Alcance: %s (prédio %d, %s): alcança %d prédio(s) pela rede até %.0f m, atende %d de capacidade %.0f%s"),
			*Type.Id, Best, ServiceKindId(Type.Service), R.Key, Type.RadiusM, R.Value, Type.Capacity,
			Type.Storage > 0.0 ? *FString::Printf(TEXT("; guarda %.0f de %.0f"), B.Stored, Type.Storage) : TEXT("")));
	}

	void BusStop(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		if (!City || !City->IsReady() || !ParseNumbers(Args, 0, 2, N))
		{
			Report(false, TEXT("uso: quadra.Ponto x y (põe um ponto de ônibus na calçada perto; num ponto que já existe, tira)"));
			return;
		}
		const FVector2D At(N[0], N[1]);
		const int32 Existing = City->GetSim().GetTransit().FindStopNear(At, 8.0);
		if (Existing != INDEX_NONE)
		{
			City->Enqueue(MakeUnique<FCmdRemoveBusStop>(Existing));
			Report(true, FString::Printf(TEXT("quadra.Ponto: tira o ponto %d; na fila"), Existing));
			return;
		}
		const FCommandResult Check = City->GetSim().Preview(FCmdPlaceBusStop(At));
		if (Check.bOk)
		{
			City->Enqueue(MakeUnique<FCmdPlaceBusStop>(At));
		}
		Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.Ponto: ponto em (%.0f, %.0f), custa %lld; na fila"), N[0], N[1], Check.Cost) : FString::Printf(TEXT("quadra.Ponto: %s"), *Check.Reason.ToString()));
	}

	void BusLine(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		// Pares x y dos pontos e, se sobrar um número, quantos ônibus.
		const int32 Count = Args.Num();
		if (!City || !City->IsReady() || Count < 4 || !ParseNumbers(Args, 0, Count, N))
		{
			Report(false, TEXT("uso: quadra.Linha x1 y1 x2 y2 [x3 y3 ...] [onibus] (pontos já postos, na ordem; padrão 2 ônibus)"));
			return;
		}
		const FTransitSystem& Transit = City->GetSim().GetTransit();
		TArray<int32> Stops;
		for (int32 i = 0; i + 1 < Count; i += 2)
		{
			const int32 Stop = Transit.FindStopNear(FVector2D(N[i], N[i + 1]), 20.0);
			if (Stop == INDEX_NONE)
			{
				Report(false, FString::Printf(TEXT("quadra.Linha: nenhum ponto perto de (%.0f, %.0f)"), N[i], N[i + 1]));
				return;
			}
			Stops.Add(Stop);
		}
		const int32 Buses = Count % 2 == 1 ? FMath::RoundToInt32(N.Last()) : 2;
		const FCommandResult Check = City->GetSim().Preview(FCmdCreateBusLine(Stops, Buses));
		if (Check.bOk)
		{
			City->Enqueue(MakeUnique<FCmdCreateBusLine>(Stops, Buses));
		}
		Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.Linha: %d pontos, %d ônibus, custa %lld; na fila"), Stops.Num(), Buses, Check.Cost) : FString::Printf(TEXT("quadra.Linha: %s"), *Check.Reason.ToString()));
	}

	void LineBuses(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		if (!City || !City->IsReady() || !ParseNumbers(Args, 0, 2, N))
		{
			Report(false, TEXT("uso: quadra.Onibus linha n (o número da linha é o do quadra.Linhas; n de 1 ao máximo; 0 apaga a linha)"));
			return;
		}
		const int32 Line = FMath::RoundToInt32(N[0]);
		const int32 Buses = FMath::RoundToInt32(N[1]);
		TUniquePtr<FCityCommand> Command = Buses <= 0 ? TUniquePtr<FCityCommand>(MakeUnique<FCmdRemoveBusLine>(Line)) : TUniquePtr<FCityCommand>(MakeUnique<FCmdSetLineBuses>(Line, Buses));
		const FCommandResult Check = City->GetSim().Preview(*Command);
		if (Check.bOk)
		{
			City->Enqueue(MoveTemp(Command));
		}
		Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.Onibus: linha %d %s; na fila"), Line, Buses <= 0 ? TEXT("apagada") : *FString::Printf(TEXT("com %d ônibus"), Buses))
			: FString::Printf(TEXT("quadra.Onibus: %s"), *Check.Reason.ToString()));
	}

	void BusLines(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady())
		{
			return;
		}
		const FCitySimulation& Sim = City->GetSim();
		const FTransitSystem& Transit = Sim.GetTransit();
		const FTransitStats& S = Transit.GetStats();
		FString Text = FString::Printf(TEXT("quadra.Linhas: %s; %d ponto(s), %d linha(s), %d ônibus. Viagens: a pé %lld, carro %lld, ônibus %lld, sem modo chegaram %lld e perderam %lld; embarques %lld, chegadas %lld, desistências %lld; tarifa total %.0f"),
			Sim.GetData().Traffic.Bus.bEnabled ? TEXT("ônibus ligado") : TEXT("ônibus desligado nos dados"), Transit.CountStops(), Transit.CountLines(), Transit.TotalBuses(),
			S.Walked, S.ByCar, S.ByBus, S.NoModeReached, S.NoModeLost, S.Boarded, S.Arrived, S.GaveUp, S.FareTotal);
		for (int32 L = 0; L < Transit.NumLineSlots(); ++L)
		{
			if (!Transit.IsLineAlive(L))
			{
				continue;
			}
			const FBusLine& Line = Transit.GetLine(L);
			Text += FString::Printf(TEXT("\n  linha %d: %d pontos, %d de %d ônibus, garagem %d, volta %.0f s, um a cada %.0f s, %.1f passageiros/dia, lotação %.0f%%, esperando %.0f, deixados no último dia %.0f"),
				L, Line.Stops.Num(), Transit.CountBuses(L), Line.WantedBuses, Line.Depot, Transit.LoopSeconds(L, Sim.GetData()), Transit.HeadwaySeconds(L, Sim.GetData()),
				Line.PeopleAvgDay, Line.LoadDay * 100.0, Transit.WaitingAt(L), Line.LeftBehindDay);
		}
		Report(true, Text);
	}

	void Toll(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady())
		{
			return;
		}
		const FCitySimulation& Sim = City->GetSim();
		TArray<double> N;
		if (Args.Num() == 0)
		{
			const FTrafficSystem& Traffic = Sim.GetTraffic();
			FString Text = FString::Printf(TEXT("quadra.Pedagio: %s; %d cabine(s), %.0f por dia, %.0f desde o começo"),
				Sim.GetData().Traffic.Toll.bEnabled ? TEXT("pedágio ligado") : TEXT("pedágio desligado nos dados"), Traffic.GetBooths().Num(), Traffic.GetTollPerDay(), Traffic.GetTollTotal());
			for (const TPair<int32, FTrafficSystem::FTollBooth>& B : Traffic.GetBooths())
			{
				Text += FString::Printf(TEXT("\n  trecho %d em (%.0f, %.0f): %lld passagem(ns)"), B.Key, B.Value.Point.X, B.Value.Point.Y, B.Value.Passages);
			}
			Report(true, Text);
			return;
		}
		if (!ParseNumbers(Args, 0, 2, N))
		{
			Report(false, TEXT("uso: quadra.Pedagio [x y] (sem nada lista; com x y põe a cabine no trecho perto, ou tira se já tem)"));
			return;
		}
		const FVector2D At(N[0], N[1]);
		const FCommandResult Check = Sim.Preview(FCmdToggleToll(At));
		if (Check.bOk)
		{
			City->Enqueue(MakeUnique<FCmdToggleToll>(At));
		}
		Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.Pedagio: cabine em (%.0f, %.0f) %s, custa %lld; na fila"), N[0], N[1], Check.Cost > 0 ? TEXT("posta") : TEXT("tirada"), Check.Cost)
			: FString::Printf(TEXT("quadra.Pedagio: %s"), *Check.Reason.ToString()));
	}

	void Loan(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady())
		{
			return;
		}
		const FCitySimulation& Sim = City->GetSim();
		const FEconomyConfig& E = Sim.GetData().Economy;
		if (Args.Num() == 0)
		{
			FString Text = FString::Printf(TEXT("quadra.Emprestimo: banco %s; %d de %d ativo(s)"),
				Sim.IsUnlocked(EUnlockKind::Feature, static_cast<int32>(EUnlockFeature::Loans)) ? TEXT("aberto") : TEXT("fechado"), Sim.GetEconomy().GetLoans().Num(), E.MaxLoans);
			for (int32 i = 0; i < E.LoanOptions.Num(); ++i)
			{
				const FEconomyConfig::FLoanOption& O = E.LoanOptions[i];
				Text += FString::Printf(TEXT("\n  oferta %d: %lld em %d meses a %.2f%%/mês, parcela %lld"), i, O.Amount, O.Months, O.MonthlyRate * 100.0, FEconomy::LoanPaymentOf(O.Amount, O.MonthlyRate, O.Months));
			}
			const TArray<FLoan>& Loans = Sim.GetEconomy().GetLoans();
			for (int32 i = 0; i < Loans.Num(); ++i)
			{
				Text += FString::Printf(TEXT("\n  empréstimo %d: falta %.0f, parcela %lld, %d mês(es)"), i, Loans[i].Remaining, Loans[i].Payment, Loans[i].MonthsLeft);
			}
			Report(true, Text);
			return;
		}
		const bool bRepay = Args[0] == TEXT("quitar");
		TArray<double> N;
		if (!ParseNumbers(Args, bRepay ? 1 : 0, 1, N))
		{
			Report(false, TEXT("uso: quadra.Emprestimo [oferta | quitar n] (sem nada lista as ofertas e os ativos)"));
			return;
		}
		const int32 Index = FMath::RoundToInt32(N[0]);
		TUniquePtr<FCityCommand> Command = bRepay ? TUniquePtr<FCityCommand>(MakeUnique<FCmdRepayLoan>(Index)) : TUniquePtr<FCityCommand>(MakeUnique<FCmdTakeLoan>(Index));
		const FCommandResult Check = Sim.Preview(*Command);
		if (Check.bOk)
		{
			City->Enqueue(MoveTemp(Command));
		}
		Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.Emprestimo: %s %d; na fila"), bRepay ? TEXT("quita o empréstimo") : TEXT("pega a oferta"), Index)
			: FString::Printf(TEXT("quadra.Emprestimo: %s"), *Check.Reason.ToString()));
	}

	void Condo(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady())
		{
			return;
		}
		const FCitySimulation& Sim = City->GetSim();
		const FCondominiums& Condos = Sim.GetCondos();
		if (Args.Num() == 0)
		{
			FString Text = FString::Printf(TEXT("quadra.Condominio: %s; %d condomínio(s), imposto %d%% da mensalidade, %lld no mês"),
				Sim.GetData().Economy.bCondos ? TEXT("ligado") : TEXT("desligado nos dados"), Condos.Count(), Sim.GetEconomy().GetExtras().CondoTax, Sim.GetEconomy().GetProjection().CondoTaxIncome);
			for (int32 i = 0; i < Condos.NumSlots(); ++i)
			{
				if (Condos.IsAlive(i))
				{
					const FCondo& C = Condos.Get(i);
					Text += FString::Printf(TEXT("\n  %d: (%.0f, %.0f) a (%.0f, %.0f), mensalidade %.0f, %s"), i, C.Box.Min.X, C.Box.Min.Y, C.Box.Max.X, C.Box.Max.Y, C.Fee,
						Condos.IsFunded(i, Sim.GetData()) ? TEXT("segurança e coleta próprias") : TEXT("mensalidade baixa demais"));
				}
			}
			Report(true, Text);
			return;
		}
		TArray<double> N;
		TUniquePtr<FCityCommand> Command;
		if (Args[0] == TEXT("tirar") && ParseNumbers(Args, 1, 1, N))
		{
			Command = MakeUnique<FCmdRemoveCondo>(FMath::RoundToInt32(N[0]));
		}
		else if (Args[0] == TEXT("mensalidade") && ParseNumbers(Args, 1, 2, N))
		{
			Command = MakeUnique<FCmdSetCondoFee>(FMath::RoundToInt32(N[0]), N[1]);
		}
		else if (ParseNumbers(Args, 0, 4, N))
		{
			Command = MakeUnique<FCmdCreateCondo>(FBox2D(FVector2D(FMath::Min(N[0], N[2]), FMath::Min(N[1], N[3])), FVector2D(FMath::Max(N[0], N[2]), FMath::Max(N[1], N[3]))));
		}
		else
		{
			Report(false, TEXT("uso: quadra.Condominio [x1 y1 x2 y2 | mensalidade n valor | tirar n] (sem nada lista)"));
			return;
		}
		const FCommandResult Check = Sim.Preview(*Command);
		if (Check.bOk)
		{
			City->Enqueue(MoveTemp(Command));
		}
		Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.Condominio: custa %lld; na fila"), Check.Cost) : FString::Printf(TEXT("quadra.Condominio: %s"), *Check.Reason.ToString()));
	}

	void EducationCmd(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady())
		{
			return;
		}
		FCitySimulation& Sim = City->GetSim();
		TArray<double> N;
		if (Args.Num() == 0)
		{
			const FEducationStats& S = Sim.GetEducation().GetStats();
			FString Text = FString::Printf(TEXT("quadra.Educacao: %s; adultos por nível %.0f/%.0f/%.0f/%.0f/%.0f; nasceram %.0f, morreram %.0f, foram embora %.0f; cemitério %.0f de %.0f%s; privadas abertas %d"),
				Sim.GetData().Education.bEnabled ? TEXT("ligada") : TEXT("desligada nos dados"), S.Adults[0], S.Adults[1], S.Adults[2], S.Adults[3], S.Adults[4],
				S.Born, S.Died, S.Emigrated, S.Buried, S.Graves, S.bCemeteryFull ? TEXT(" (sem lugar)") : TEXT(""), S.PrivateSchoolsOpened);
			for (int32 s = 0; s < SchoolStageCount; ++s)
			{
				Text += FString::Printf(TEXT("\n  etapa %d: querem %.1f, estudam %.1f (%.1f em privada), vagas %.0f + %.0f privadas, seguem %.0f%%, formados %.1f"),
					s + 1, S.Wanting[s], S.Enrolled[s], S.EnrolledPrivate[s], S.Seats[s], S.PrivateSeats[s], S.Chance[s] * 100.0, S.Graduated[s]);
			}
			Report(true, Text);
			return;
		}
		if (!ParseNumbers(Args, 0, 2, N))
		{
			Report(false, TEXT("uso: quadra.Educacao (resumo) | quadra.Educacao x y (a casa no ponto) | quadra.Educacao x y faixa nivel n (faixa 0 a 5, nivel 0 a 4)"));
			return;
		}
		const int32 Building = FindZoneBuildingAt(Sim, FVector2D(N[0], N[1]));
		if (Args.Num() >= 5 && ParseNumbers(Args, 0, 5, N))
		{
			const FCommandResult Check = Sim.Preview(FCmdSetCohort(Building, FMath::RoundToInt32(N[2]), FMath::RoundToInt32(N[3]), N[4]));
			if (Check.bOk)
			{
				City->Enqueue(MakeUnique<FCmdSetCohort>(Building, FMath::RoundToInt32(N[2]), FMath::RoundToInt32(N[3]), N[4]));
			}
			Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.Educacao: prédio %d; na fila"), Building) : FString::Printf(TEXT("quadra.Educacao: %s"), *Check.Reason.ToString()));
			return;
		}
		const FCohort* C = Sim.GetEducation().Find(Building);
		if (!C)
		{
			Report(false, TEXT("quadra.Educacao: nenhuma casa com gente nesse ponto"));
			return;
		}
		FString Text = FString::Printf(TEXT("quadra.Educacao: prédio %d, %.1f pessoas (faixa: sem/fund/médio/sup/pós)"), Building, C->Total());
		for (int32 b = 0; b < AgeBandCount; ++b)
		{
			Text += FString::Printf(TEXT("\n  %s: %.1f / %.1f / %.1f / %.1f / %.1f"), AgeBandId(b), C->N[b][0], C->N[b][1], C->N[b][2], C->N[b][3], C->N[b][4]);
		}
		Report(true, Text);
	}

	void PrivateSchool(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		if (!City || !City->IsReady() || !ParseNumbers(Args, 0, 2, N))
		{
			Report(false, TEXT("uso: quadra.EscolaPrivada x y [etapa 1 a 4] (abre uma perto) | quadra.EscolaPrivada x y desapropriar (a privada perto)"));
			return;
		}
		FCitySimulation& Sim = City->GetSim();
		if (Args.Num() >= 3 && Args[2] == TEXT("desapropriar"))
		{
			int32 Best = INDEX_NONE;
			double BestDist = FMath::Square(80.0);
			Sim.GetBuildings().ForEach([&](int32 Index, const FBuilding& B)
			{
				const double D = FVector2D::DistSquared(B.Center, FVector2D(N[0], N[1]));
				if (B.IsPublic() && Sim.GetData().Services.Types[B.PublicType].bPrivateSchool && D < BestDist)
				{
					Best = Index;
					BestDist = D;
				}
			});
			const FCommandResult Check = Sim.Preview(FCmdExpropriateSchool(Best));
			if (Check.bOk)
			{
				City->Enqueue(MakeUnique<FCmdExpropriateSchool>(Best));
			}
			Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.EscolaPrivada: desapropriar %d custa %lld; na fila"), Best, Check.Cost) : FString::Printf(TEXT("quadra.EscolaPrivada: %s"), *Check.Reason.ToString()));
			return;
		}
		const int32 Stage = Args.Num() >= 3 ? FCString::Atoi(*Args[2]) : 1;
		const FCommandResult Check = Sim.Preview(FCmdOpenPrivateSchool(FVector2D(N[0], N[1]), Stage));
		if (Check.bOk)
		{
			City->Enqueue(MakeUnique<FCmdOpenPrivateSchool>(FVector2D(N[0], N[1]), Stage));
		}
		Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.EscolaPrivada: etapa %d perto de (%.0f, %.0f); na fila"), Stage, N[0], N[1]) : FString::Printf(TEXT("quadra.EscolaPrivada: %s"), *Check.Reason.ToString()));
	}

	void SchoolYears(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		if (!City || !City->IsReady() || !ParseNumbers(Args, 0, 1, N))
		{
			Report(false, TEXT("uso: quadra.AnosDeMatricula n (passa n anos de vida só na educação: nascer, envelhecer, estudar, formar)"));
			return;
		}
		const FCommandResult Check = City->GetSim().Preview(FCmdAdvanceSchoolYears(FMath::RoundToInt32(N[0])));
		if (Check.bOk)
		{
			City->Enqueue(MakeUnique<FCmdAdvanceSchoolYears>(FMath::RoundToInt32(N[0])));
		}
		Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.AnosDeMatricula: %d ano(s); na fila"), FMath::RoundToInt32(N[0])) : FString::Printf(TEXT("quadra.AnosDeMatricula: %s"), *Check.Reason.ToString()));
	}

	void LevelUp(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		if (!City || !City->IsReady() || !ParseNumbers(Args, 0, 2, N))
		{
			Report(false, TEXT("uso: quadra.SubirNivel x y (sobe agora o prédio de zona no ponto, se houver lote)"));
			return;
		}
		const int32 Building = FindZoneBuildingAt(City->GetSim(), FVector2D(N[0], N[1]));
		const FCommandResult Check = City->GetSim().Preview(FCmdLevelUpBuilding(Building));
		if (Check.bOk)
		{
			City->Enqueue(MakeUnique<FCmdLevelUpBuilding>(Building));
		}
		Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.SubirNivel: prédio %d; na fila"), Building) : FString::Printf(TEXT("quadra.SubirNivel: %s"), *Check.Reason.ToString()));
	}

	void PlaceBuilding(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		const int32 Type = City && City->IsReady() && Args.Num() > 2 ? City->GetSim().GetData().Buildings.Types.IndexOfByPredicate([&Args](const FBuildingType& T) { return T.Id == Args[2]; }) : INDEX_NONE;
		if (!City || !City->IsReady() || !ParseNumbers(Args, 0, 2, N) || Type == INDEX_NONE)
		{
			Report(false, TEXT("uso: quadra.Predio x y tipo (um id do predios.json, na célula de frente da zona dele)"));
			return;
		}
		const FCommandResult Check = City->GetSim().Preview(FCmdPlaceZoneBuilding(FVector2D(N[0], N[1]), Type));
		if (Check.bOk)
		{
			City->Enqueue(MakeUnique<FCmdPlaceZoneBuilding>(FVector2D(N[0], N[1]), Type));
		}
		Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.Predio: %s em (%.0f, %.0f); na fila"), *Args[2], N[0], N[1]) : FString::Printf(TEXT("quadra.Predio: %s"), *Check.Reason.ToString()));
	}

	void Unlock(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady() || Args.Num() < 1)
		{
			Report(false, TEXT("uso: quadra.Liberar tipo:id (zona:escritorio, estrada:avenida, predio:aeroporto, politica:propaganda)"));
			return;
		}
		const FCommandResult Check = City->GetSim().Preview(FCmdForceUnlock(Args[0]));
		if (Check.bOk)
		{
			City->Enqueue(MakeUnique<FCmdForceUnlock>(Args[0]));
		}
		Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.Liberar: %s; na fila"), *Args[0]) : FString::Printf(TEXT("quadra.Liberar: %s"), *Check.Reason.ToString()));
	}

	void District(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		const int32 Layout = Args.Num() > 4 ? FindDistrictLayout(Args[4]) : static_cast<int32>(EDistrictLayout::Grid);
		if (!City || !City->IsReady() || !ParseNumbers(Args, 0, 4, N) || Layout == INDEX_NONE)
		{
			Report(false, TEXT("uso: quadra.Bairro x1 y1 x2 y2 [grade|quarteiroes_longos|radial|organico|sem_saida] [quarteirao_m] [zonear 0/1]; quadra.Bairro desfazer"));
			return;
		}
		const FCityData& Data = City->GetSim().GetData();
		FDistrictRequest Request;
		Request.Center = FVector2D((N[0] + N[2]) * 0.5, (N[1] + N[3]) * 0.5);
		Request.HalfSize = FVector2D(FMath::Abs(N[2] - N[0]) * 0.5, FMath::Abs(N[3] - N[1]) * 0.5);
		Request.Layout = static_cast<EDistrictLayout>(Layout);
		Request.BlockM = Args.Num() > 5 ? FCString::Atod(*Args[5]) : 80.0;
		Request.bZone = Args.Num() > 6 && Args[6] == TEXT("1");
		Request.MainType = FMath::Max(0, Data.Roads.FindType(TEXT("avenida")));
		Request.LocalType = FMath::Max(0, Data.Roads.FindType(TEXT("rua")));
		const FCommandResult Check = City->GetSim().Preview(FCmdBuildDistrict(Request));
		if (Check.bOk)
		{
			City->Enqueue(MakeUnique<FCmdBuildDistrict>(Request));
		}
		Report(Check.bOk, Check.bOk ? FString::Printf(TEXT("quadra.Bairro: %s, custa %lld; na fila"), DistrictLayoutId(Request.Layout), Check.Cost) : FString::Printf(TEXT("quadra.Bairro: %s"), *Check.Reason.ToString()));
	}

	void UndoDistrict(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady())
		{
			return;
		}
		const FCommandResult Check = City->GetSim().Preview(FCmdUndoDistrict());
		if (Check.bOk)
		{
			City->Enqueue(MakeUnique<FCmdUndoDistrict>());
		}
		Report(Check.bOk, Check.bOk ? TEXT("quadra.DesfazerBairro: na fila") : *FString::Printf(TEXT("quadra.DesfazerBairro: %s"), *Check.Reason.ToString()));
	}

	void Route(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		TArray<double> N;
		if (!City || !City->IsReady() || !ParseNumbers(Args, 0, 4, N))
		{
			Report(false, TEXT("uso: quadra.Rota x1 y1 x2 y2 (metros; desenha a rota por 10 s)"));
			return;
		}
		FCitySimulation& Sim = City->GetSim();
		const double Reach = 20.0;
		double FromAlong = 0.0;
		double ToAlong = 0.0;
		const FRoadEdgeId From = Sim.GetRoads().FindNearestEdge(FVector2D(N[0], N[1]), Reach, &FromAlong);
		const FRoadEdgeId To = Sim.GetRoads().FindNearestEdge(FVector2D(N[2], N[3]), Reach, &ToAlong);
		if (!From.IsSet() || !To.IsSet())
		{
			Report(false, TEXT("quadra.Rota: algum dos pontos não está a até 20 m de uma estrada"));
			return;
		}
		const FTrafficRoute Found = Sim.GetTrafficMutable().FindRoute(Sim.GetRoads(), Sim.GetData(), From, FromAlong, To, ToAlong);
		if (!Found.bOk)
		{
			Report(false, TEXT("quadra.Rota: sem caminho pela estrada"));
			return;
		}
		Report(true, FString::Printf(TEXT("quadra.Rota: %d trecho(s), %.0f m, %.1f s com o trânsito de agora (%.1f s com a rua livre)"),
			Found.Steps.Num(), Found.LengthM, Found.Seconds, Found.FreeSeconds));
		const double Z = 2.0 * QuadraUnitsPerMeter;
		for (const FDirectedEdge& Step : Found.Steps)
		{
			const TArray<FVector2D>& Points = Sim.GetRoads().GetEdge(Step.Edge).Points;
			for (int32 i = 1; i < Points.Num(); ++i)
			{
				DrawDebugLine(World, FVector(Points[i - 1] * QuadraUnitsPerMeter, Z), FVector(Points[i] * QuadraUnitsPerMeter, Z), FColor::Magenta, false, 10.f, 0, 60.f);
			}
		}
	}

	void Plots(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady())
		{
			return;
		}
		const FLandPlots& Plots = City->GetSim().GetPlots();
		if (Args.Num() == 1 && Args[0] == TEXT("todos"))
		{
			City->Enqueue(MakeUnique<FCmdGrantPlots>(INDEX_NONE));
			Report(true, TEXT("quadra.Terreno: todos na fila"));
			return;
		}
		int32 X = 0, Y = 0;
		if (Args.Num() == 2 && LexTryParseString(X, *Args[0]) && LexTryParseString(Y, *Args[1]) && X >= 1 && Y >= 1 && X <= Plots.GetSide() && Y <= Plots.GetSide())
		{
			City->Enqueue(MakeUnique<FCmdGrantPlots>(Plots.IndexOf(X - 1, Y - 1)));
			Report(true, FString::Printf(TEXT("quadra.Terreno: %d-%d na fila"), X, Y));
			return;
		}
		if (Args.Num() > 0)
		{
			Report(false, FString::Printf(TEXT("uso: quadra.Terreno [x y | todos] (x e y de 1 a %d; dá o terreno de graça)"), Plots.GetSide()));
			return;
		}
		Report(true, FString::Printf(TEXT("quadra.Terreno: %d de %d terrenos seus, o marco deixa %d, o próximo custa %lld"), Plots.NumOwned(), Plots.Num(),
			City->GetSim().GetPlotsAllowed(), Plots.NextPrice(City->GetSim().GetData().Plots)));
	}

	void Politics(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady())
		{
			return;
		}
		FPolitics& P = City->GetSim().GetPoliticsMutable();
		double Value = 0.0;
		if (Args.Num() == 2 && LexTryParseString(Value, *Args[1]) && (Args[0] == TEXT("aprovacao") || Args[0] == TEXT("agitacao")))
		{
			Value = FMath::Clamp(Value, 0.0, 1.0);
			if (Args[0] == TEXT("aprovacao"))
			{
				P.SetStateForTests(Value, P.GetUnrest());
			}
			else
			{
				P.SetStateForTests(P.GetApproval(), Value);
			}
			Report(true, FString::Printf(TEXT("quadra.Politica: %s em %.2f"), *Args[0], Value));
			return;
		}
		if (Args.Num() > 0)
		{
			Report(false, TEXT("uso: quadra.Politica [aprovacao 0..1 | agitacao 0..1]"));
			return;
		}
		const FPoliticsConfig& C = City->GetSim().GetData().Politics;
		Report(true, FString::Printf(TEXT("quadra.Politica: %s, felicidade %.0f%%, aprovação %.0f%% (indo para %.0f%%), agitação %.0f%% (degrau %d), golpe %.0f%%, exército nível %d (força %.0f%%)"),
			C.Governments.IsValidIndex(P.GetGovernment()) ? *C.Governments[P.GetGovernment()].Id : TEXT("?"), P.GetHappiness() * 100.0, P.GetApproval() * 100.0,
			P.GetApprovalTarget() * 100.0, P.GetUnrest() * 100.0, P.GetStage(), P.GetCoupRisk() * 100.0, P.GetArmyLevel(), P.GetArmyStrength() * 100.0));
	}

	void Hour(const TArray<FString>& Args, UWorld* World)
	{
		AQuadraWorldVisuals* Visuals = nullptr;
		for (TActorIterator<AQuadraWorldVisuals> It(World); It; ++It)
		{
			Visuals = *It;
			break;
		}
		if (!Visuals)
		{
			return;
		}
		if (Args.Num() == 0)
		{
			Visuals->SetHourOverride(TOptional<double>());
			Report(true, TEXT("quadra.Hora: a luz volta a seguir o relógio"));
			return;
		}
		double Hour = 0.0;
		if (!LexTryParseString(Hour, *Args[0]) || Hour < 0.0 || Hour >= 24.0)
		{
			Report(false, TEXT("uso: quadra.Hora [0..24) (sem número a luz volta a seguir o relógio)"));
			return;
		}
		Visuals->SetHourOverride(Hour);
		Report(true, FString::Printf(TEXT("quadra.Hora: luz parada às %.1f h"), Hour));
	}

	void Trees(const TArray<FString>& Args, UWorld* World)
	{
		for (TActorIterator<AQuadraTreeRenderer> It(World); It; ++It)
		{
			if (Args.Num() > 0)
			{
				It->SetActorHiddenInGame(Args[0] == TEXT("0"));
			}
			Report(true, FString::Printf(TEXT("quadra.Arvores: %d árvores em %d malhas, %d pedaços na fila, %s"), It->GetTreeCount(), It->GetMeshCount(),
				It->GetPendingChunks(), It->IsHidden() ? TEXT("escondidas") : TEXT("visíveis")));
		}
	}

	void Weather(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady())
		{
			return;
		}
		FCitySimulation& Sim = City->GetSim();
		const FWeatherConfig& Config = Sim.GetData().Weather;
		if (Args.Num() > 0)
		{
			const int32 State = Config.Find(Args[0]);
			if (!Sim.ForceWeather(State))
			{
				TArray<FString> Ids;
				for (const FWeatherState& S : Config.States)
				{
					Ids.Add(S.Id);
				}
				Report(false, FString::Printf(TEXT("uso: quadra.Clima [%s]"), *FString::Join(Ids, TEXT("|"))));
				return;
			}
		}
		const FWeatherMix Mix = Sim.GetWeatherMix();
		const FWeather& W = Sim.GetWeather();
		Report(true, FString::Printf(TEXT("quadra.Clima: %s (vindo de %s, %.0f%%), faltam %d passo(s); chuva %.2f, neve %.2f, neblina %.2f, nuvens %.2f, trânsito x%.2f"),
			*Config.States[W.GetCurrent()].Id, *Config.States[W.GetPrevious()].Id, W.GetBlend(Config) * 100.0, W.GetStepsLeft(),
			Mix.Rain, Mix.Snow, Mix.Fog, Mix.Clouds, Mix.TrafficSpeed));
	}

	void Population(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady())
		{
			return;
		}
		if (Args.Num() > 0)
		{
			int64 Count = 0;
			if (!LexTryParseString(Count, *Args[0]) || Count <= 0)
			{
				Report(false, TEXT("uso: quadra.Populacao [n] (sem n mostra os marcos; com n conta como se a cidade já tivesse n habitantes)"));
				return;
			}
			City->Enqueue(MakeUnique<FCmdReachPopulation>(Count));
			Report(true, TEXT("quadra.Populacao: na fila"));
			return;
		}
		const FCitySimulation& Sim = City->GetSim();
		const TArray<FMilestone>& Milestones = Sim.GetData().Progression.Milestones;
		for (int32 i = 0; i < Milestones.Num(); ++i)
		{
			Report(true, FString::Printf(TEXT("quadra.Populacao: %s %s com %lld habitantes, libera %s"), i <= Sim.GetProgression().GetReached() ? TEXT("[x]") : TEXT("[ ]"),
				*Milestones[i].Name, Milestones[i].Population, *FProgression::DescribeUnlocks(Sim.GetData(), i).ToString()));
		}
		Report(true, FString::Printf(TEXT("quadra.Populacao: agora %lld, a maior já alcançada %lld"), Sim.GetPopulation(), Sim.GetProgression().GetBestPopulation()));
	}

	FAutoConsoleCommandWithWorldAndArgs CmdMoney(TEXT("quadra.Dinheiro"),
		TEXT("quadra.Dinheiro <valor>: põe (ou tira, se negativo) dinheiro do caixa, pela fila de comandos."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Money));
	FAutoConsoleCommandWithWorldAndArgs CmdWorld(TEXT("quadra.Mundo"),
		TEXT("quadra.Mundo [facil|normal|dificil] [sandbox] [semente]: começa um mundo novo com a dificuldade e o modo."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&World));
	FAutoConsoleCommandWithWorldAndArgs CmdSpeed(TEXT("quadra.Velocidade"),
		TEXT("quadra.Velocidade <id>: muda a velocidade do tempo (ids do geral.json: pausa, 1x, 2x, 4x)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Speed));
	FAutoConsoleCommandWithWorldAndArgs CmdState(TEXT("quadra.Estado"),
		TEXT("quadra.Estado [arquivo]: imprime o estado da simulação; com 'arquivo' grava JSON em Saved/QuadraDebug."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&State));
	FAutoConsoleCommandWithWorldAndArgs CmdOverlay(TEXT("quadra.Overlay"),
		TEXT("quadra.Overlay [0|1|mapa]: 0 ou 1 liga o painel de números (F3); com um mapa (valor, poluicao, policia, bombeiro, saude, lixo, energia, agua, felicidade, aprovacao, terrenos, fertilidade, madeira, minerio, petroleo, agua_subterranea, trafego, nenhum) pinta o chão."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Overlay));
	FAutoConsoleCommandWithWorldAndArgs CmdSave(TEXT("quadra.Salvar"),
		TEXT("quadra.Salvar [nome]: salva a partida em Saved/SaveGames/<nome>.quadra (padrão: rapido)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Save));
	FAutoConsoleCommandWithWorldAndArgs CmdLoad(TEXT("quadra.Carregar"),
		TEXT("quadra.Carregar [nome]: carrega Saved/SaveGames/<nome>.quadra (padrão: rapido)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Load));
	FAutoConsoleCommandWithWorldAndArgs CmdRoad(TEXT("quadra.Estrada"),
		TEXT("quadra.Estrada x1 y1 x2 y2 [tipo] [cx cy]: constrói uma estrada (metros; com cx cy vira curva), pelas mesmas regras da ferramenta."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Road));
	FAutoConsoleCommandWithWorldAndArgs CmdWard(TEXT("quadra.Distrito"),
		TEXT("quadra.Distrito x1 y1 x2 y2 [indice]: cria um distrito com a área (ou soma a área ao distrito do índice)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Ward));
	FAutoConsoleCommandWithWorldAndArgs CmdWardTax(TEXT("quadra.DistritoImposto"),
		TEXT("quadra.DistritoImposto indice pontos: ajuste do imposto no distrito, de -5 a +5 pontos sobre o da zona."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&WardTax));
	FAutoConsoleCommandWithWorldAndArgs CmdWardPolicy(TEXT("quadra.DistritoPolitica"),
		TEXT("quadra.DistritoPolitica indice id 1|0: liga ou desliga a política só no distrito (as marcadas com distrito no politica.json)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&WardPolicy));
	FAutoConsoleCommandWithWorldAndArgs CmdConvertRoad(TEXT("quadra.ConverterVia"),
		TEXT("quadra.ConverterVia x y tipo: converte o trecho de estrada mais perto para o tipo (rua, avenida...), pelas regras da ferramenta."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ConvertRoad));
	FAutoConsoleCommandWithWorldAndArgs CmdDemolish(TEXT("quadra.Demolir"),
		TEXT("quadra.Demolir x y: demole o prédio público no ponto ou, se não houver, o trecho de estrada mais perto."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Demolish));
	FAutoConsoleCommandWithWorldAndArgs CmdValidate(TEXT("quadra.ValidarGrafo"),
		TEXT("quadra.ValidarGrafo: confere as invariantes do grafo de estradas e lista o que estiver errado."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ValidateGraph));
	FAutoConsoleCommandWithWorldAndArgs CmdDrawGraph(TEXT("quadra.DesenharGrafo"),
		TEXT("quadra.DesenharGrafo [0|1]: desenha o grafo cru (linhas amarelas; nós vermelho = ponta, branco = 2, ciano = cruzamento)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&DrawGraph));
	FAutoConsoleCommandWithWorldAndArgs CmdZone(TEXT("quadra.Zona"),
		TEXT("quadra.Zona <zona|apagar> x1 y1 x2 y2: pinta (ou apaga) as células de zona com o centro no retângulo."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Zone));
	FAutoConsoleCommandWithWorldAndArgs CmdGrow(TEXT("quadra.CrescerPredios"),
		TEXT("quadra.CrescerPredios <n> [zona]: força o crescimento de até n prédios de nível 1 em cada zona (ou só na zona dada)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Grow));
	FAutoConsoleCommandWithWorldAndArgs CmdResidents(TEXT("quadra.Cidadaos"),
		TEXT("quadra.Cidadaos <n>: põe até n moradores de uma vez nas casas com vaga (população agregada)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Residents));
	FAutoConsoleCommandWithWorldAndArgs CmdAdvanceDays(TEXT("quadra.AvancarDias"),
		TEXT("quadra.AvancarDias <n>: roda n dias de simulação agora (mudança, crescimento, orçamento)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&AdvanceDays));
	FAutoConsoleCommandWithWorldAndArgs CmdFire(TEXT("quadra.Fogo"),
		TEXT("quadra.Fogo x y: põe fogo no prédio de zona da célula (ciclo 7; sem bombeiro ele queima até o chão)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Fire));
	FAutoConsoleCommandWithWorldAndArgs CmdFunding(TEXT("quadra.Verba"),
		TEXT("quadra.Verba [servico percentual]: lista a verba de cada serviço ou muda uma (ciclo 5; limites no economia.json)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Funding));
	FAutoConsoleCommandWithWorldAndArgs CmdTax(TEXT("quadra.Imposto"),
		TEXT("quadra.Imposto <zona> <percentual>: muda o imposto da zona (limites no economia.json)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Tax));
	FAutoConsoleCommandWithWorldAndArgs CmdService(TEXT("quadra.Servico"),
		TEXT("quadra.Servico <id> x y: constrói um prédio público (usina, estacao_agua, delegacia...) com a frente na estrada, pelas regras da ferramenta."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&PlaceService));
	FAutoConsoleCommandWithWorldAndArgs CmdCoverage(TEXT("quadra.Cobertura"),
		TEXT("quadra.Cobertura [servico]: capacidade, uso e prédios atendidos de cada serviço (energia, agua, policia, bombeiro, saude, lixo)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Coverage));
	FAutoConsoleCommandWithWorldAndArgs CmdGraphics(TEXT("quadra.Graficos"),
		TEXT("quadra.Graficos [opção] [+|-]: mostra as opções de gráficos aplicadas; com opção, passa para o próximo (ou anterior) valor, como o painel F10."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Graphics));
	FAutoConsoleCommandWithWorldAndArgs CmdVehicles(TEXT("quadra.Veiculos"),
		TEXT("quadra.Veiculos <n>: põe n viagens de teste entre pontos sorteados da malha (não contam para a economia)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Vehicles));
	FAutoConsoleCommandWithWorldAndArgs CmdPedestrians(TEXT("quadra.Pedestres"),
		TEXT("quadra.Pedestres <n>: põe n grupos de pedestres andando entre pontos perto uns dos outros (M13)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Pedestrians));
	FAutoConsoleCommandWithWorldAndArgs CmdOneway(TEXT("quadra.Sentido"),
		TEXT("quadra.Sentido x y: inverte a mão única do trecho perto do ponto (M13)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Oneway));
	FAutoConsoleCommandWithWorldAndArgs CmdControl(TEXT("quadra.Controle"),
		TEXT("quadra.Controle x y <auto|nenhum|sinal|pare|preferencia|rotatoria_p|rotatoria_m|rotatoria_g>: troca o controle do cruzamento perto (M13)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Control));
	FAutoConsoleCommandWithWorldAndArgs CmdSignalTiming(TEXT("quadra.Sinal"),
		TEXT("quadra.Sinal x y ciclo_s divisao: fixa o tempo do sinal perto; 0 e 0 voltam ao automático pelo fluxo (M13)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SignalTiming));
	FAutoConsoleCommandWithWorldAndArgs CmdCrossing(TEXT("quadra.Faixa"),
		TEXT("quadra.Faixa x y: põe ou tira a faixa de pedestres no ponto (M13)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Crossing));
	FAutoConsoleCommandWithWorldAndArgs CmdLanes(TEXT("quadra.Faixas"),
		TEXT("quadra.Faixas x y: lista o trecho perto (sentido, faixas, faixas de pedestres) e o cruzamento perto (controle, braços, fase, sinal) (M13)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Lanes));
	FAutoConsoleCommandWithWorldAndArgs CmdDistrict(TEXT("quadra.Bairro"),
		TEXT("quadra.Bairro x1 y1 x2 y2 [molde] [quarteirao_m] [zonear 0/1]: constrói um bairro inteiro (M13)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&District));
	FAutoConsoleCommandWithWorldAndArgs CmdBuildingClass(TEXT("quadra.Classe"),
		TEXT("quadra.Classe x y [baixa|media|alta]: troca a classe do prédio de moradia no ponto; sem classe, mostra a nota de cada classe ali (M14)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&BuildingClass));
	FAutoConsoleCommandWithWorldAndArgs CmdLevelUp(TEXT("quadra.SubirNivel"),
		TEXT("quadra.SubirNivel x y: sobe agora o prédio de zona no ponto, reconstruindo maior se precisar (M14)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&LevelUp));
	FAutoConsoleCommandWithWorldAndArgs CmdPlaceBuilding(TEXT("quadra.Predio"),
		TEXT("quadra.Predio x y tipo: põe um prédio de zona do tipo escolhido no ponto (para ver os estilos, M14)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&PlaceBuilding));
	FAutoConsoleCommandWithWorldAndArgs CmdEducation(TEXT("quadra.Educacao"),
		TEXT("quadra.Educacao [x y [faixa nivel n]]: resumo da educação; a coorte da casa no ponto; ou põe n pessoas da faixa e do nível nela (M17)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&EducationCmd));
	FAutoConsoleCommandWithWorldAndArgs CmdPrivateSchool(TEXT("quadra.EscolaPrivada"),
		TEXT("quadra.EscolaPrivada x y [etapa | desapropriar]: abre uma escola privada perto do ponto, ou desapropria a privada perto (M17)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&PrivateSchool));
	FAutoConsoleCommandWithWorldAndArgs CmdSchoolYears(TEXT("quadra.AnosDeMatricula"),
		TEXT("quadra.AnosDeMatricula n: passa n anos de vida só na educação (M17)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SchoolYears));
	FAutoConsoleCommandWithWorldAndArgs CmdBusStop(TEXT("quadra.Ponto"),
		TEXT("quadra.Ponto x y: põe um ponto de ônibus na calçada perto (num ponto que já existe, tira) (M16)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&BusStop));
	FAutoConsoleCommandWithWorldAndArgs CmdBusLine(TEXT("quadra.Linha"),
		TEXT("quadra.Linha x1 y1 x2 y2 [...] [onibus]: cria a linha pelos pontos perto de cada par, na ordem (M16)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&BusLine));
	FAutoConsoleCommandWithWorldAndArgs CmdLineBuses(TEXT("quadra.Onibus"),
		TEXT("quadra.Onibus linha n: muda quantos ônibus a linha tem; 0 apaga (M16)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&LineBuses));
	FAutoConsoleCommandWithWorldAndArgs CmdBusLines(TEXT("quadra.Linhas"),
		TEXT("quadra.Linhas: pontos, linhas, ônibus e como as viagens foram (a pé, carro, ônibus, sem modo) (M16)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&BusLines));
	FAutoConsoleCommandWithWorldAndArgs CmdCommerce(TEXT("quadra.Comercio"),
		TEXT("quadra.Comercio x y | tipo: o peso de cada tipo de comércio na célula de zona perto do ponto (clientes, avenida, concorrência), ou o resumo de um tipo (M15)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Commerce));
	FAutoConsoleCommandWithWorldAndArgs CmdReach(TEXT("quadra.Alcance"),
		TEXT("quadra.Alcance [x y | prédio]: quantos prédios o prédio público perto (ou de índice dado) alcança pela rede e atende; sem nada, o caminho do lixo (M15)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Reach));
	FAutoConsoleCommandWithWorldAndArgs CmdUnlock(TEXT("quadra.Liberar"),
		TEXT("quadra.Liberar tipo:id: libera um item à mão, sem marco, prédio nem governo (M14)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Unlock));
	FAutoConsoleCommandWithWorldAndArgs CmdUndoDistrict(TEXT("quadra.DesfazerBairro"),
		TEXT("quadra.DesfazerBairro: desfaz o último bairro, se nada foi construído nele (M13)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&UndoDistrict));
	FAutoConsoleCommandWithWorldAndArgs CmdRoute(TEXT("quadra.Rota"),
		TEXT("quadra.Rota x1 y1 x2 y2: calcula a rota pelo A* com o trânsito de agora, imprime e desenha por 10 s."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Route));
	FAutoConsoleCommandWithWorldAndArgs CmdPlots(TEXT("quadra.Terreno"),
		TEXT("quadra.Terreno [x y | todos]: sem nada mostra os terrenos; com x y (de 1 ao lado) ou todos, dá de graça, sem marco nem vizinhança."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Plots));
	FAutoConsoleCommandWithWorldAndArgs CmdPolitics(TEXT("quadra.Politica"),
		TEXT("quadra.Politica [aprovacao 0..1 | agitacao 0..1]: mostra governo, felicidade, aprovação, agitação e golpe; com valor, força a aprovação ou a agitação (para ver os avisos)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Politics));
	FAutoConsoleCommandWithWorldAndArgs CmdPopulation(TEXT("quadra.Populacao"),
		TEXT("quadra.Populacao [n]: mostra os marcos; com n, conta como se a cidade já tivesse chegado a n habitantes (libera os marcos até ali)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Population));
	FAutoConsoleCommandWithWorldAndArgs CmdHour(TEXT("quadra.Hora"),
		TEXT("quadra.Hora [h]: para a luz na hora h (0 a 24, só o visual; a simulação segue); sem h, volta a seguir o relógio."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Hour));
	FAutoConsoleCommandWithWorldAndArgs CmdTrees(TEXT("quadra.Arvores"),
		TEXT("quadra.Arvores [0|1]: conta as árvores; com 0 esconde e com 1 mostra (para medir o custo delas)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Trees));
	FAutoConsoleCommandWithWorldAndArgs CmdWeather(TEXT("quadra.Clima"),
		TEXT("quadra.Clima [tempo]: mostra o tempo de agora; com um tempo do clima.json (chuva, neve...), troca já, com a mistura de sempre."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Weather));
	FAutoConsoleCommandWithWorldAndArgs CmdToll(TEXT("quadra.Pedagio"),
		TEXT("quadra.Pedagio [x y]: lista as cabines e a receita; com x y põe a cabine no trecho perto, ou tira (M18)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Toll));
	FAutoConsoleCommandWithWorldAndArgs CmdLoan(TEXT("quadra.Emprestimo"),
		TEXT("quadra.Emprestimo [oferta | quitar n]: ofertas do banco e empréstimos ativos; pega uma oferta ou quita um (M18)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Loan));
	FAutoConsoleCommandWithWorldAndArgs CmdCondo(TEXT("quadra.Condominio"),
		TEXT("quadra.Condominio [x1 y1 x2 y2 | mensalidade n valor | tirar n]: lista os condomínios, cria um, muda a mensalidade ou tira (M18)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Condo));
	FAutoConsoleCommandWithWorldAndArgs CmdReload(TEXT("quadra.RecarregarDados"),
		TEXT("quadra.RecarregarDados: relê os JSON de Data/ sem fechar o jogo; com erro, nada muda."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Reload));
}
