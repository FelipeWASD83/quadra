#pragma once

#include "CoreMinimal.h"
#include "CityData.h"
#include "Terrain.h"
#include "LandPlots.h"
#include "Trade.h"
#include "Politics.h"
#include "CityClock.h"
#include "CityCommands.h"
#include "RoadGraph.h"
#include "ZoneGrid.h"
#include "BuildingSet.h"
#include "Economy.h"
#include "Services.h"
#include "Transit.h"
#include "Education.h"
#include "Condo.h"
#include "Traffic.h"
#include "Pedestrians.h"
#include "District.h"
#include "LandValue.h"
#include "History.h"
#include "Wards.h"
#include "Progression.h"
#include "Unlocks.h"
#include "Math/RandomStream.h"

class FJsonObject;

/** O que um save devolve; o load só troca a partida quando o arquivo inteiro foi lido sem erro. */
struct FLoadedCity
{
	int64 StepIndex = 0;
	int64 DayIndex = 0;
	int32 StepInDay = 0;
	int32 SpeedIndex = 0;
	int64 Money = 0;
	int32 Seed = 0;
	/** false: save do formato 1 (só tinha o dinheiro); a economia começa do padrão. */
	bool bEconomy = false;
	FEconomy Economy;
	FRoadGraph Roads;
	FZoneGrid Zones;
	FBuildingSet Buildings;
	/** Ciclo 7: os ids dos tipos públicos na ordem dos índices do save (vazio em save antigo). */
	TArray<FString> PublicTypeIds;
	bool bPublicTypes = false;
	FTrafficSystem Traffic;
	/** Falso em save de antes do M16: sem pontos nem linhas. */
	bool bTransit = false;
	FTransitSystem Transit;
	/** Falso em save de antes do M17: a idade e a educação de cada casa saem da chegada no primeiro dia. */
	bool bEducation = false;
	FEducationSystem Education;
	/** Falso em save de antes do M18: sem condomínio. */
	bool bCondos = false;
	FCondominiums Condos;
	/** Falso em save de antes do ciclo 15: o histórico começa vazio. */
	bool bHistory = false;
	FCityHistory History;
	/** Falso em save de antes do ciclo 16: sem distritos. */
	bool bWards = false;
	FCityWards Wards;
	/** P1: fase do dia pendente (save de antes: nenhuma). */
	int32 DayPhase = 0;
	int32 PendingDisplaced[CitizenClassCount] = { 0, 0, 0 };
	int32 PendingBuildingsBefore = 0;
	/** Falso em save de antes do M13: ninguém andando a pé. */
	bool bPedestrians = false;
	FPedestrianSystem Pedestrians;
	FLandValueGrid LandValue;
	/** Falso em save de antes do M7: o relevo sai da semente. */
	bool bTerrain = false;
	int32 TerrainVersion = 1;
	FTerrain Terrain;
	/** Falsos em save de antes do M8: todos os terrenos ficam do jogador e o comércio começa do zero. */
	bool bPlots = false;
	FLandPlots Plots;
	bool bTrade = false;
	FTrade Trade;
	/** Falso em save de antes do M9: a política começa do padrão. */
	bool bPolitics = false;
	FPolitics Politics;
	/** Falso em save de antes do M11: o tempo começa do inicial. */
	bool bWeather = false;
	FWeather Weather;
	FProgression Progression;
	/** Falso em save de antes do M14: nada travado por prédio nem liberado à mão. */
	bool bUnlocks = false;
	FUnlocks Unlocks;
	/** Falso em save de antes da 11.3: Normal e carreira. */
	bool bWorld = false;
	FWorldOptions World;
};

struct FCommandLogEntry
{
	int64 Step = 0;
	bool bOk = true;
	FString Text;
};

/**
 * O estado inteiro da cidade, em C++ puro. Não sabe que existe mundo, actor
 * ou tela: a apresentação lê daqui e manda comandos para cá.
 */
class QUADRASIM_API FCitySimulation
{
public:
	FCitySimulation() = default;
	FCitySimulation(const FCitySimulation&) = delete;
	FCitySimulation& operator=(const FCitySimulation&) = delete;

	/** Começa uma partida nova com estes dados. */
	void StartNew(const FCityData& InData);
	/** Partida nova com outra semente (o menu sorteia; mesma semente, mesmo mapa). */
	void StartNewWithSeed(const FCityData& InData, int32 Seed);
	/** Mundo novo com as opções da criação (11.3): dificuldade, sandbox, clima, mapa, relevo. */
	void StartNewWorld(const FCityData& InData, const FWorldOptions& InOptions);
	/** Troca os dados sem perder o estado da partida (quadra.RecarregarDados); as opções do mundo continuam. */
	void ReplaceData(const FCityData& InData);
	const FWorldOptions& GetOptions() const { return Options; }
	/** Os dados como os JSON dizem, sem as opções do mundo (partida nova e recarga partem daqui). */
	const FCityData& GetBaseData() const { return BaseData; }
	/** Sandbox com clima (11.3): força um tempo e soma horas à luz. Fora do sandbox, recusa. */
	bool SandboxWeather(int32 State);
	bool SandboxHourOffset(double Hours);
	/** O caixa do sandbox de dinheiro infinito: grande e parado. */
	static constexpr int64 SandboxMoney = 999999999999LL;

	/** Aplica os comandos pendentes e roda os passos que couberem no tempo real. Devolve quantos passos rodou. */
	int32 Advance(double RealSeconds);
	/** Testes: o mesmo Advance com um relógio de mentira, para conferir o orçamento de tempo sem depender da máquina. */
	int32 AdvanceWithTimer(double RealSeconds, TFunctionRef<double()> NowSeconds);
	/** Um passo fixo. Público para os testes rodarem sem relógio de verdade. */
	void Step();

	void Enqueue(TUniquePtr<FCityCommand> Command);
	void ApplyPendingCommands();
	/** O que aconteceria se o comando fosse aplicado agora, sem aplicar. */
	FCommandResult Preview(const FCityCommand& Command) const;

	const FCityData& GetData() const { return Data; }
	const FCityClock& GetClock() const { return Clock; }
	FCityClock& GetClock() { return Clock; }

	const FRoadGraph& GetRoads() const { return Roads; }
	/** Só comandos mexem aqui. */
	FRoadGraph& GetRoadsMutable() { return Roads; }

	const FZoneGrid& GetZones() const { return Zones; }
	FZoneGrid& GetZonesMutable() { return Zones; }
	const FBuildingSet& GetBuildings() const { return Buildings; }
	FBuildingSet& GetBuildingsMutable() { return Buildings; }

	int64 GetMoney() const { return Money; }
	void AddMoney(int64 Amount);
	/** Refaz os números da economia agora (empréstimo pego ou quitado aparece na projeção do mês na hora). */
	void RefreshEconomy() { Economy.Refresh(Buildings, Roads, Data); }
	/** O último bairro construído (M13), para o desfazer; não vai no save. */
	struct FDistrictRecord
	{
		TArray<FDistrictPiece> Pieces;
		int64 Paid = 0;
		bool bValid = false;
	};
	const FDistrictRecord& GetLastDistrict() const { return LastDistrict; }
	void SetLastDistrict(FDistrictRecord&& Record) { LastDistrict = MoveTemp(Record); }
	int64 GetPopulation() const { return Economy.GetStats().Residents; }
	const FEconomy& GetEconomy() const { return Economy; }
	FEconomy& GetEconomyMutable() { return Economy; }
	const FCityServices& GetServices() const { return Services; }
	const FTrafficSystem& GetTraffic() const { return Traffic; }
	const FTransitSystem& GetTransit() const { return Transit; }
	/** Os comandos de ônibus (M16) mexem no transporte e no trânsito juntos. */
	FTransitSystem& GetTransitMutable() { return Transit; }
	const FEducationSystem& GetEducation() const { return Education; }
	/** Comandos de educação (M17): mexem na coorte, nos prédios e nas zonas juntos. */
	FEducationSystem& GetEducationMutable() { return Education; }
	const FCondominiums& GetCondos() const { return Condos; }
	/** Ciclo 15: um ponto por mês fechado, para os gráficos. */
	const FCityHistory& GetHistory() const { return History; }
	/** Ciclo 16: distritos com imposto e políticas locais. */
	const FCityWards& GetWards() const { return Wards; }
	FCityWards& GetWardsMutable() { return Wards; }
	/** Comandos de condomínio (M18): os serviços refazem a cobertura depois. */
	FCondominiums& GetCondosMutable() { return Condos; }
	/** O imposto da zona de moradia agora (a decisão de estudar usa). */
	int32 GetHousingTax() const;
	/** Comandos, console e testes (rota e veículos de teste). */
	FTrafficSystem& GetTrafficMutable() { return Traffic; }
	const FPedestrianSystem& GetPedestrians() const { return Pedestrians; }
	FPedestrianSystem& GetPedestriansMutable() { return Pedestrians; }
	const FLandValueGrid& GetLandValue() const { return LandValue; }
	/**
	 * Ciclo 14: o que falta para o prédio subir de nível, com a mesma conta do FLandValueGrid::RefreshValues
	 * (valor, serviços, energia e água, procura da classe, correio no escritório, marco e faixa da densidade).
	 */
	struct FLevelReport
	{
		bool bValid = false;
		int32 Level = 0;
		/** Não há nível acima para a zona, a classe e o recurso (ou a faixa da zona de densidade acaba aqui). */
		bool bTop = false;
		/** O marco da cidade deixa o próximo nível? MilestoneLevel é o mais alto que ele deixa. */
		bool bMilestone = true;
		int32 MilestoneLevel = 0;
		double Value = 0.0;
		double ValueNeeded = 0.0;
		int32 Services = 0;
		int32 ServicesNeeded = 0;
		bool bPower = true;
		bool bWater = true;
		bool bDemand = true;
		bool bPost = true;
		int32 DaysReady = 0;
		int32 DaysNeeded = 0;
		bool Ready() const { return bValid && !bTop && bMilestone && Value >= ValueNeeded && Services >= ServicesNeeded && bPower && bWater && bDemand && bPost; }
	};
	FLevelReport DescribeLevel(int32 Building) const;
	const FTerrain& GetTerrain() const { return Terrain; }
	const FLandPlots& GetPlots() const { return Plots; }
	/** Centro do terreno inicial (12.0): onde a câmera começa e de onde sai a rodovia de fora. */
	FVector2D GetHomeCenter() const { return Plots.Num() > 1 ? Plots.Center(Plots.GetHomePlot()) : FVector2D::ZeroVector; }
	const FTrade& GetTrade() const { return Trade; }
	const FPolitics& GetPolitics() const { return Politics; }
	/** Tempo (M11): chuva, neve, neblina; a apresentação desenha, o trânsito sente. */
	const FWeather& GetWeather() const { return Weather; }
	FWeatherMix GetWeatherMix() const { return Weather.GetMix(Data.Weather); }
	bool ForceWeather(int32 State) { return Weather.Force(Data.Weather, State); }
	FPolitics& GetPoliticsMutable() { return Politics; }
	/** Revolta ou golpe (M9): a partida acabou. */
	bool IsGameOver() const { return !Options.Sandbox.NoGameOver() && Politics.GetGameOver() != EGameOver::None; }
	/** Depois de mudar governo, política, exército ou imposto: refaz efeitos, felicidade e a projeção do mês. */
	void RefreshPolitics();
	/** Quantos terrenos o marco atual deixa ter. */
	int32 GetPlotsAllowed() const { return Options.Sandbox.AllPlots() ? Plots.Num() : Data.Progression.PlotsAllowed(Progression.GetReached()); }
	/** Compra (ou o console dá) um terreno: as faixas de zona crescem para dentro dele. Não confere nada: quem confere é o comando. */
	void GrantPlot(int32 Plot);
	/** Testes: troca o relevo de uma partida recém-começada (antes de qualquer estrada). */
	void ReplaceTerrainForTests(FTerrain InTerrain) { Terrain = MoveTemp(InTerrain); Zones.SetTerrain(&Terrain); Trade.Reset(Data, Terrain); Trade.SetSources(&Terrain, &LandValue); }
	const FProgression& GetProgression() const { return Progression; }
	/** Ciclo 7: o fogo do último dia (não vai no save: sai do estado dos prédios). */
	struct FFireDay
	{
		int32 Burning = 0;
		int32 Started = 0;
		int32 PutOut = 0;
		int32 BurnedDown = 0;
	};
	const FFireDay& GetFireDay() const { return FireDay; }
	/** Quanto cada parte do último dia levou (ms de parede; não entra no estado nem no save): o robô mede onde pesa. */
	struct FDayProfile
	{
		enum ESection : int32 { Pedestrians, Traffic, Transit, Services, LandValue, Trade, Politics, Economy, Education, ServicesAgain, Rest, Count };
		double Ms[Count] = {};
		static const TCHAR* Name(int32 Section);
	};
	const FDayProfile& GetDayProfile() const { return LastDayProfile; }
	/** quadra.Populacao: conta como se a cidade já tivesse chegado a Population habitantes. */
	TArray<int32> ReachPopulation(int64 Population);
	/**
	 * Regras de nascer do dia (M14): a classe sai da demanda dela e da nota do lugar (sorteio da simulação),
	 * o nível de nascer do marco alcançado e o valor do terreno.
	 */
	FGrowRules MakeGrowRules();
	/** Desbloqueio unificado (M14): marco, população, prédio funcionando e governo. */
	bool IsUnlocked(EUnlockKind Kind, int32 Index) const { return Unlocks.IsUnlocked(Kind, Index, *this); }
	FText UnlockReason(EUnlockKind Kind, int32 Index) const { return Unlocks.MissingReason(Kind, Index, *this); }
	const FUnlocks& GetUnlocks() const { return Unlocks; }
	/** Células de frente livres da zona, sem prédio (do último recálculo; 11.2). */
	int32 GetFreeLots(int32 Zone) const { return FreeLots.IsValidIndex(Zone) ? FreeLots[Zone] : 0; }
	FUnlocks& GetUnlocksMutable() { return Unlocks; }
	/** Classe sorteada para morar perto de um ponto da zona (o mesmo sorteio do crescimento). */
	int32 PickClassAt(int32 Zone, const FVector2D& PointM, bool bInCondo = false);
	/** Depois de mexer em prédio público fora de comando (testes): refaz o atendimento. */
	void RefreshServices();
	/** quadra.AnosDeMatricula (M17): passa dias só da educação (vida, escola, formatura), com a economia de agora. */
	void AdvanceEducationDays(int32 Days);

	int32 GetPendingCount() const { return Pending.Num(); }
	int64 GetAppliedCount() const { return AppliedCount; }
	int64 GetRejectedCount() const { return RejectedCount; }
	const TArray<FCommandLogEntry>& GetRecentCommands() const { return RecentCommands; }

	FRandomStream& GetRandom() { return Random; }
	int32 GetRandomSeed() const { return Random.GetCurrentSeed(); }

	/** Resumo legível do estado (quadra.Estado). */
	TSharedRef<FJsonObject> DumpState() const;
	/** Impressão digital do estado salvo; dois estados iguais dão o mesmo número. */
	uint32 ComputeStateHash() const;

	/** Prepara uma cidade vazia com os dados desta partida, para o load preencher. */
	void PrepareEmpty(FLoadedCity& Out) const;
	/** Usado pelo load: troca a partida inteira pelo que foi lido (já validado). */
	void RestoreLoaded(FLoadedCity& City);

private:
	void LogCommand(bool bOk, const FString& Text);
	/** Refaz as faixas de zona onde o grafo mudou e religa os prédios. */
	void SyncZones();
	void OnNewDay();
	/**
	 * P1 (01/11/2026): o trabalho do dia em fases, para a tela não engasgar o dia inteiro num quadro só.
	 * 1 serviços, fogo e lixo (dois passos antes da virada); 2 valor do terreno e níveis (no último passo do dia);
	 * 3 comércio, política, migração, crescimento e histórico, e 4 educação, marcos e desbloqueios (na virada).
	 * DayPhase é a próxima a rodar (0 = o dia ainda não começou).
	 */
	void RunDayPhase(int32 Phase);
	void FinishPendingDay();
	int32 DayPhase = 0;
	int32 PendingDisplaced[CitizenClassCount] = { 0, 0, 0 };
	int32 PendingBuildingsBefore = 0;
public:
	static constexpr int32 DayPhaseCount = 4;
	/**
	 * Anda os passos que faltam até o dia não ter fase pendente (no máximo dois). O save do jogo chama antes de
	 * gravar: a folga da rede que a fase 2 desconta não vai no save, e um save no meio continuaria diferente.
	 */
	void SettleDay();
	/** Fase do dia pendente e o que passa de uma fase para a outra (vai no save, seção DAYP). */
	int32 GetDayPhase() const { return DayPhase; }
	void WriteDayPhase(FArchive& Ar) const;
private:
	/** Aponta terreno, terrenos e comércio para quem lê deles (depois de partida nova e de carga). */
	void LinkParts();
	/** As zonas travadas de hoje para a demanda (11.2). */
	void UpdateLockedZones();
	/** Lotes livres de frente por zona (11.2), para o aviso de falta de área. */
	void CountFreeLots();
	TArray<int32> FreeLots;
	/** A rodovia de fora (M8): do terreno do meio até a borda do mapa, por onde o relevo deixar. */
	void BuildConnection();

	FCityData Data;
	/** Os dados sem as opções do mundo, e as opções (11.3). Data = BaseData com Options.ApplyTo. */
	FCityData BaseData;
	FWorldOptions Options;
	FCityClock Clock;
	FRoadGraph Roads;
	FZoneGrid Zones;
	FBuildingSet Buildings;
	FEconomy Economy;
	FCityServices Services;
	FTrafficSystem Traffic;
	FTransitSystem Transit;
	FEducationSystem Education;
	FCityWards Wards;
	FCityHistory History;
	FCondominiums Condos;
	FPedestrianSystem Pedestrians;
	FDistrictRecord LastDistrict;
	FLandValueGrid LandValue;
	FTerrain Terrain;
	FLandPlots Plots;
	FTrade Trade;
	FPolitics Politics;
	FWeather Weather;
	FProgression Progression;
	FUnlocks Unlocks;
	int64 Money = 0;
	FRandomStream Random;
	FDayProfile DayProfile;
	FFireDay FireDay;
	void UpdateFires();
	/** Ciclo 18: conta os dias sem coleta de cada prédio. */
	void UpdateTrash();
public:
	/** De 0 (limpo) a 1 (sujo de vez), já com a rampa da população. */
	double TrashDirtOf(const FBuilding& Building) const;
private:
	FDayProfile LastDayProfile;

	TArray<TUniquePtr<FCityCommand>> Pending;
	int64 AppliedCount = 0;
	int64 RejectedCount = 0;
	TArray<FCommandLogEntry> RecentCommands;
};
