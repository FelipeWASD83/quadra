#pragma once

#include "CoreMinimal.h"
#include "CityData.h"

class FCitySimulation;
class FCityCommand;

/**
 * Jogador-robô (ferramenta do ciclo de melhoria, docs/CICLOS.md). Cria um mundo, constrói a cidade como um jogador
 * atento faria (anéis de quarteirões em volta do terreno inicial, zonas pela demanda, energia, água e esgoto com
 * folga, serviços onde falta cobertura, escolas pelas vagas, imposto pelo caixa, compra de terreno quando o anel
 * passa da divisa) e grava as métricas de cada mês. Só usa comandos, como o jogador; não mexe no estado direto.
 */
struct QUADRASIM_API FRobotScenario
{
	FString Id;
	/** Id da dificuldade no dificuldade.json (facil, normal, dificil). */
	FString Difficulty = TEXT("normal");
	bool bSandbox = false;
	int32 Years = 3;
	/** Até quantos anéis de quarteirões a cidade cresce (cada anel soma um quarteirão de cada lado). */
	int32 MaxRing = 4;
	int32 Seed = 42;

	/** Os cenários do ciclo, na ordem em que rodam. */
	static TArray<FRobotScenario> All();
};

/** O que sai de uma partida do robô (também vai no resumo .json). */
struct QUADRASIM_API FRobotResult
{
	FString Scenario;
	int32 Days = 0;
	int64 Population = 0;
	int64 PeakPopulation = 0;
	/** Dia em que a população passou de 1000, 5000, 10000 e 30000 (-1 = não passou). */
	int32 DayAt[4] = { -1, -1, -1, -1 };
	/** O maior trecho, em dias, em que a população não cresceu 2% (estagnação). */
	int32 LongestStallDays = 0;
	int32 StallStartDay = 0;
	int64 Money = 0;
	double Happiness = 0.0;
	double Approval = 0.0;
	double Unemployment = 0.0;
	int64 FreeJobs = 0;
	int32 Buildings = 0;
	int32 Abandoned = 0;
	int32 Ring = 0;
	int32 PlotsOwned = 0;
	int32 Milestone = 0;
	double MeanTripSeconds = 0.0;
	/** Tempo de viagem dividido pelo tempo com a rua livre (1 = sem congestionamento). */
	double Congestion = 1.0;
	double CommuteEfficiency = 1.0;
	/** Cobertura média (fração dos prédios de zona) de cada serviço de alcance, no fim. */
	TMap<FString, double> Coverage;
	int32 Warnings = 0;
	int32 Errors = 0;
	TArray<FString> FirstProblems;
	/** Tempo de simulação: média e pior milissegundos por dia (parede), no último ano. */
	double MsPerDay = 0.0;
	double WorstMsPerDay = 0.0;
	int32 CommandsOk = 0;
	int32 CommandsRejected = 0;
	bool bGameOver = false;
	FString Notes;
};

class QUADRASIM_API FQuadraRobot
{
public:
	explicit FQuadraRobot(FCitySimulation& InSim);

	/** A primeira grade, a ligação com a rodovia, energia, água e as zonas. */
	void Begin();
	/** Uma decisão por dia (chamar depois de cada dia simulado). */
	void Think();

	int32 GetRing() const { return Ring; }
	int32 GetMaxRing() const { return MaxRing; }
	void SetMaxRing(int32 Value) { MaxRing = Value; }
	int32 GetCommandsOk() const { return CommandsOk; }
	int32 GetCommandsRejected() const { return CommandsRejected; }
	const FString& GetNotes() const { return Notes; }
	/** Prédio público que o robô quis pôr e não coube em lugar nenhum: o dia e o motivo mais comum (o primeiro de cada tipo). */
	const TMap<FString, FString>& GetPlaceFailures() const { return PlaceFailures; }

	/**
	 * Uma partida inteira: cria o mundo do cenário a partir dos dados, joga os anos, grava em OutDir o CSV mensal
	 * (<id>.csv), o resumo (<id>.json) e o save do fim (<id>.quadra).
	 */
	static FRobotResult Play(const FCityData& BaseData, const FRobotScenario& Scenario, const FString& OutDir, const FString& GameVersion);

	/** O cabeçalho e uma linha do CSV mensal. */
	static FString CsvHeader();
	static FString CsvLine(const FCitySimulation& Sim, int32 Day, int32 RingNow, double MsPerDay, double TripSeconds, double Congestion, int32 Warnings,
		int32 BurnedThisMonth = 0);

private:
	bool Run(TUniquePtr<FCityCommand> Command);
	void BuildRing(int32 NewRing);
	void BuildPending();
	void ZoneReady();
	int32 PickZone(const FVector2D& BlockCenter);
	bool BuyPlotsFor(int32 NewRing);
	void KeepUtilities();
	void KeepServices();
	void KeepSchools();
	void KeepCivic();
	void KeepTaxes();
	/** Agitação subindo: liga a política que mais dá aprovação; desliga quando a cidade acalma com folga. */
	void KeepCalm();
	/** Põe um prédio público do tipo no melhor lugar; Score diz quanto vale cada ponto candidato (menor que 0 = não serve). */
	/** bEssential (energia, água, esgoto, aterro com lixo indo para fora): basta ter o dinheiro do prédio. */
	bool Place(int32 Type, TFunctionRef<double(const FVector2D&)> Score, bool bEssential = false);
	bool PlaceById(const TCHAR* Id, TFunctionRef<double(const FVector2D&)> Score, bool bEssential = false);
	bool CanAfford(int32 Type) const;
	TArray<FVector2D> Candidates() const;
	bool IsOwnedSegment(const FVector2D& A, const FVector2D& B) const;
	FVector2D Grid(int32 X, int32 Y) const { return Home + FVector2D(X * Block, Y * Block); }

	FCitySimulation& Sim;
	FVector2D Home = FVector2D::ZeroVector;
	double Block = 80.0;
	int32 Ring = 0;
	int32 MaxRing = 4;
	int32 RoadType = 0;
	int32 Day = 0;
	int32 LastExpandDay = -1000;
	int32 LastTaxMonth = -1;
	TMap<int32, int32> LastPlacedDay;
	TSet<FString> CivicDone;
	/** Juntando dinheiro para o quartel (a cidade chegou perto da população do golpe): não expande. */
	bool bSavingForBarracks = false;
	/** Juntando dinheiro para usina ou estação de água (a rede chegou a 90% e o caixa não paga): não gasta com mais nada. */
	bool bSavingForUtility = false;
	TMap<FString, FString> PlaceFailures;
	/** Pedaços de rua (de um quarteirão, em coordenadas da grade) na fila, os já tentados e os quarteirões com zona. */
	TArray<FIntVector4> Pending;
	TSet<FIntVector4> Built;
	TSet<FIntPoint> Painted;
	FString Notes;
	int32 CommandsOk = 0;
	int32 CommandsRejected = 0;
	/** Sorteio próprio (o da simulação é estado dela): a zona de cada quarteirão. */
	FRandomStream Rng{ 1234 };
};
