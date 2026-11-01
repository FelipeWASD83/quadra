#pragma once

#include "CoreMinimal.h"
#include "Terrain.h"
#include "LandPlots.h"
#include "Trade.h"
#include "Politics.h"
#include "Weather.h"
#include "Unlocks.h"
#include "WorldOptions.h"

struct FSpeedDef
{
	FString Id;
	double Multiplier = 0.0;
};

/** Data/geral.json: mapa, tempo e partida. */
struct FGeneralConfig
{
	double CellSizeM = 0.0;
	int32 CellsPerSide = 0;

	double StepSeconds = 0.0;
	int32 StepsPerDay = 0;
	/** P1 (01/11/2026): serviços e valor do terreno antes da virada (falso: o dia inteiro na virada, como antes). */
	bool bDayPhases = true;
	int32 MaxStepsPerFrame = 0;
	/**
	 * Tempo máximo de simulação por quadro, em ms (0: sem limite). Nas velocidades altas a cidade grande
	 * não cabe em um quadro; o que passa do orçamento é descartado como o que passa do máximo de passos,
	 * e o tempo do jogo anda mais devagar que o pedido em vez de derrubar o fps.
	 */
	double StepBudgetMs = 0.0;
	FDateTime StartDate;
	TArray<FSpeedDef> Speeds;
	int32 InitialSpeedIndex = 0;
	/** Dia e noite (M11): o dia da simulação é curto demais para a luz; ela tem um ciclo próprio, em passos. */
	int32 LightCycleSteps = 9600;
	double StartHour = 9.0;

	int64 StartMoney = 0;
	FString Currency;
	int32 Seed = 0;

	double MapSizeM() const { return CellSizeM * CellsPerSide; }
};

/** Um tipo de estrada do estradas.json. */
/** Quem anda num veículo (M13): a via diz quais classes entram. */
enum class EVehicleClass : uint8
{
	Car,
	Truck,
	Bus,
	/** Lixo, ambulância, bombeiro, polícia, manutenção: entra até no calçadão. */
	Service,
	Count
};
constexpr int32 VehicleClassCount = static_cast<int32>(EVehicleClass::Count);
constexpr uint8 AllVehicleClasses = (1u << VehicleClassCount) - 1;

/** Acesso da via (M13): livre, só por rampa (rodovia) ou rampa (liga qualquer uma). */
enum class ERoadAccess : uint8
{
	Free,
	RampOnly,
	Ramp
};

struct FRoadType
{
	FString Id;
	FString Name;
	double WidthM = 8.0;
	int32 LanesPerDirection = 1;
	double SpeedKmh = 40.0;
	double CostPerM = 0.0;
	double UpkeepPerMMonth = 0.0;
	/** Rampa máxima (subida por metro andado). */
	double MaxGrade = 0.1;
	/** Falso na rodovia de fora: o jogador não constrói nem demole (M8). */
	bool bPlayerBuildable = true;
	/** Falso na rodovia: não ganha faixa de zona dos lados. */
	bool bZoneable = true;
	/** Mão única (M13): o trecho nasce no sentido em que foi desenhado e todas as faixas vão para lá. */
	bool bOneway = false;
	/** Canteiro central (M13), já dentro da largura. */
	double MedianM = 0.0;
	ERoadAccess Access = ERoadAccess::Free;
	/** Classes de veículo que entram (bit por EVehicleClass). */
	uint8 VehicleMask = AllVehicleClasses;
	/** Calçada dos dois lados (pedestres andam nela); zero na rodovia. */
	bool bSidewalk = true;

	bool Allows(EVehicleClass Class) const { return (VehicleMask & (1u << static_cast<uint8>(Class))) != 0; }
};

/** Id da classe nos JSON ("carro", "caminhao", "onibus", "servico"). */
QUADRASIM_API const TCHAR* VehicleClassId(EVehicleClass Class);

/** Regras de colocação do estradas.json. */
struct FRoadRules
{
	double NodeSnapM = 10.0;
	double EdgeSnapM = 6.0;
	double MinAngleDeg = 30.0;
	/** 0 desliga o encaixe de ângulo. */
	double AngleSnapDeg = 15.0;
	double MinLengthM = 16.0;
	double MaxLengthM = 2000.0;
	bool bRoundLength = true;
	double DemolishRefund = 0.5;
	double CurveSampleM = 4.0;
	double IndexCellM = 64.0;
	/** Raio da ilha da rotatória pequena, média e grande (M13). */
	double RoundaboutIslandM[3] = { 4.0, 7.0, 11.0 };

	/** Estrada no relevo (estradas.json, "relevo"). */
	double ProfileSampleM = 4.0;
	double ProfileSmoothM = 24.0;
	/** Estrada mais alta que o chão além disto vira ponte (viaduto). */
	double MaxFillM = 2.5;
	/** Chão mais alto que a estrada além disto: a encosta é íngreme demais (sem túnel). */
	double MaxCutM = 3.0;
	double BridgeWaterClearanceM = 4.0;
	/** Custo da ponte por metro = custo da estrada por metro vezes isto. */
	double BridgeCostFactor = 6.0;
	double BridgeMaxLengthM = 400.0;
	double BridgeMaxHeightM = 40.0;
	/** Raio do platô do cruzamento: o nó fica na altura do ponto mais alto dentro dele. */
	double NodePadM = 7.0;
};

/** Data/estradas.json */
struct FRoadsConfig
{
	FRoadRules Rules;
	TArray<FRoadType> Types;
	int32 InitialTypeIndex = 0;

	int32 FindType(const FString& Id) const
	{
		return Types.IndexOfByPredicate([&Id](const FRoadType& Type) { return Type.Id == Id; });
	}
	double MaxWidthM() const
	{
		double Max = 0.0;
		for (const FRoadType& Type : Types)
		{
			Max = FMath::Max(Max, Type.WidthM);
		}
		return Max;
	}
};

/** O que a zona é para a economia: as fórmulas da demanda trabalham por papel. */
enum class EZoneRole : uint8
{
	Housing,
	Commerce,
	Industry,
	/** Escritório (M14): empregos de classe média e alta. */
	Office,
	Count
};
constexpr int32 ZoneRoleCount = static_cast<int32>(EZoneRole::Count);

/** Classe de morador (M14). Cada prédio residencial é de uma; cada vaga tem uma classe mínima. */
enum class ECitizenClass : uint8
{
	Low,
	Middle,
	High,
	Count
};
constexpr int32 CitizenClassCount = static_cast<int32>(ECitizenClass::Count);
/** Id da classe nos JSON e nos comandos (baixa, media, alta). */
QUADRASIM_API const TCHAR* CitizenClassId(int32 Class);
QUADRASIM_API FText CitizenClassName(int32 Class);
/** INDEX_NONE se o id não é de classe nenhuma. */
QUADRASIM_API int32 FindCitizenClass(const FString& Id);

/** As camadas que dão nota a um lugar para cada classe morar (DESIGN.md seção 24). */
enum class EClassLayer : uint8
{
	LandValue,
	Pollution,
	Noise,
	IndustryNear,
	CommerceNear,
	ServiceNear,
	Count
};
constexpr int32 ClassLayerCount = static_cast<int32>(EClassLayer::Count);

/** Um tipo de zona do zonas.json. */
struct FZoneType
{
	FString Id;
	FString Name;
	EZoneRole Role = EZoneRole::Housing;
	/**
	 * Densidade (ciclo 11): a zona usa os prédios de outra zona do mesmo papel (`predios_de`), só entre MinLevel e
	 * MaxLevel (nasce no MinLevel). INDEX_NONE: os prédios dela mesma, em qualquer nível.
	 */
	int32 BuildingZone = INDEX_NONE;
	int32 MinLevel = 1;
	int32 MaxLevel = 99;
};

/** Data/zonas.json */
struct FZonesConfig
{
	int32 MaxDepthCells = 4;
	/** Célula mais inclinada que isto não nasce (prédio abaixo disto ganha fundação). */
	double MaxSlopeDeg = 10.0;
	TArray<FZoneType> Types;

	int32 FindType(const FString& Id) const
	{
		return Types.IndexOfByPredicate([&Id](const FZoneType& Type) { return Type.Id == Id; });
	}
};

/** Um tipo de prédio do predios.json. */
struct FBuildingType
{
	FString Id;
	FString Name;
	int32 Zone = 0;
	int32 Level = 1;
	int32 WidthCells = 1;
	int32 DepthCells = 1;
	double HeightM = 6.0;
	int32 Households = 0;
	int32 Jobs = 0;
	double UpkeepPerMonth = 0.0;
	/** Extrativa (M8): o recurso que ela tira (EResource) e quanto por dia; INDEX_NONE na indústria comum. */
	int32 Resource = INDEX_NONE;
	double ProductionPerDay = 0.0;
	/**
	 * Classe (M14): de quem mora (residencial) ou a mínima para pegar a vaga (comércio, indústria,
	 * escritório). ECitizenClass.
	 */
	int32 Class = static_cast<int32>(ECitizenClass::Middle);
	/** Só nasce ou sobe para este tipo com o valor do terreno a partir disto (arranha-céu contra mansão). */
	double ValueMinimum = 0.0;
	/** Comércio (M15): um bit por classe de cliente (ECitizenClass), se pede frente para avenida e se o cliente vem de carro. */
	uint8 ClientMask = 0x7;
	bool bNeedsAvenue = false;
	bool bNeedsCar = false;
	/** Quanto o tipo pesa nas viagens de compras (shopping atrai mais que a farmácia). */
	double TrafficFactor = 1.0;
};

/** A partir de um marco, uma zona (e classe) nasce num nível acima do 1 (M14). */
struct FBirthLevel
{
	FString MilestoneId;
	/** Índice no progressao.json, resolvido depois de ler os dois arquivos. */
	int32 Milestone = INDEX_NONE;
	int32 Zone = INDEX_NONE;
	/** INDEX_NONE: qualquer classe. */
	int32 Class = INDEX_NONE;
	int32 Level = 1;
};

/** Data/predios.json */
struct FBuildingsConfig
{
	TArray<FBuildingType> Types;
	TArray<FBirthLevel> BirthLevels;
	/** Por zona (ciclo 11, do zonas.json, `LinkZones`): a zona dos prédios e a faixa de nível. Vazio: cada zona os seus. */
	TArray<int32> ZoneTypes;
	TArray<int32> ZoneMinLevel;
	TArray<int32> ZoneMaxLevel;

	/** Copia a densidade das zonas (chamado na carga, e por teste que muda as zonas). */
	void LinkZones(const struct FZonesConfig& Zones);
	/** A zona cujos prédios a zona usa (ela mesma, fora das zonas de densidade). */
	int32 TypesZone(int32 Zone) const { return ZoneTypes.IsValidIndex(Zone) ? ZoneTypes[Zone] : Zone; }
	int32 MinLevelOf(int32 Zone) const { return ZoneMinLevel.IsValidIndex(Zone) ? ZoneMinLevel[Zone] : 1; }
	int32 MaxLevelIn(int32 Zone) const { return ZoneMaxLevel.IsValidIndex(Zone) ? ZoneMaxLevel[Zone] : 99; }

	/** Nível em que a zona (e a classe) nasce com o marco alcançado (M14); 1 sem regra, dentro da faixa da zona. */
	int32 BirthLevel(int32 Zone, int32 Class, int32 ReachedMilestone) const
	{
		int32 Level = 1;
		const int32 Own = TypesZone(Zone);
		for (const FBirthLevel& Rule : BirthLevels)
		{
			if (Rule.Zone == Own && (Rule.Class == INDEX_NONE || Rule.Class == Class) && Rule.Milestone != INDEX_NONE && ReachedMilestone >= Rule.Milestone)
			{
				Level = FMath::Max(Level, Rule.Level);
			}
		}
		return FMath::Clamp(Level, MinLevelOf(Zone), FMath::Max(MinLevelOf(Zone), MaxLevelIn(Zone)));
	}
	/** Os tipos de uma zona, classe e nível (M14); Resource como em FindLevelType. */
	TArray<int32> TypesFor(int32 Zone, int32 Class, int32 Level, int32 Resource = INDEX_NONE) const
	{
		TArray<int32> Out;
		if (Level < MinLevelOf(Zone) || Level > MaxLevelIn(Zone))
		{
			return Out;
		}
		const int32 Own = TypesZone(Zone);
		for (int32 i = 0; i < Types.Num(); ++i)
		{
			const FBuildingType& T = Types[i];
			if (T.Zone == Own && T.Class == Class && T.Level == Level && T.Resource == Resource)
			{
				Out.Add(i);
			}
		}
		return Out;
	}
	/** Maior nível que a zona e a classe têm. */
	int32 MaxLevelOf(int32 Zone, int32 Class) const
	{
		int32 Level = 0;
		const int32 Own = TypesZone(Zone);
		for (const FBuildingType& T : Types)
		{
			Level = T.Zone == Own && T.Class == Class ? FMath::Max(Level, T.Level) : Level;
		}
		return FMath::Min(Level, MaxLevelIn(Zone));
	}

	/** O tipo de um nível na mesma zona e do mesmo tamanho (o prédio troca de tipo sem mudar de lugar). */
	int32 FindLevelType(int32 Zone, int32 WidthCells, int32 DepthCells, int32 Level, int32 Resource = INDEX_NONE) const
	{
		if (Level < MinLevelOf(Zone) || Level > MaxLevelIn(Zone))
		{
			return INDEX_NONE;
		}
		const int32 Own = TypesZone(Zone);
		return Types.IndexOfByPredicate([=](const FBuildingType& Type)
		{
			return Type.Zone == Own && Type.WidthCells == WidthCells && Type.DepthCells == DepthCells && Type.Level == Level && Type.Resource == Resource;
		});
	}
	/** Há extrativa para o recurso? */
	bool HasExtractor(int32 Resource) const
	{
		return Types.ContainsByPredicate([Resource](const FBuildingType& Type) { return Type.Resource == Resource; });
	}
};

/** O que um prédio público faz. Energia e água correm pela rede de estradas; o resto atende por raio. */
enum class EServiceKind : uint8
{
	Power,
	Water,
	Police,
	Fire,
	Health,
	Garbage,
	/** Conexão externa (M10): aeroporto, trem, porto, heliporto. Soma carga e gente na rodovia de fora. */
	Transport,
	/** M15: esgoto (rede como a água), lazer (parque e praça), correio e biblioteca (por alcance). */
	Sewage,
	Leisure,
	Post,
	Library,
	/** M17: escolas (a matrícula é do FEducationSystem, por vaga de aluno) e cemitério (guarda quem morre). */
	Education,
	Cemetery,
	/** M18: prédio que libera (prefeitura, banco, quartel, tribunal): não atende ninguém. */
	Civic,
	Count
};
constexpr int32 ServiceKindCount = static_cast<int32>(EServiceKind::Count);
inline bool IsUtility(EServiceKind Kind) { return Kind == EServiceKind::Power || Kind == EServiceKind::Water || Kind == EServiceKind::Sewage; }
/** Serviço que atende por alcance (a cobertura do prédio); o transporte não atende ninguém. */
inline bool IsReachService(EServiceKind Kind) { return !IsUtility(Kind) && Kind != EServiceKind::Transport && Kind != EServiceKind::Education && Kind != EServiceKind::Cemetery && Kind != EServiceKind::Civic; }

/** O que um prédio do lixo faz com o que a coleta junta (M15). */
enum class EGarbageRole : uint8
{
	None,
	/** Aterro: guarda até encher. */
	Landfill,
	/** Reciclagem: tira uma parte por dia antes do aterro. */
	Recycling
};
/** Id do serviço nos JSON e nos comandos (energia, agua, policia...). */
QUADRASIM_API const TCHAR* ServiceKindId(EServiceKind Kind);
/** Nome para a tela. */
QUADRASIM_API FText ServiceKindName(EServiceKind Kind);
/** INDEX_NONE se o id não é de serviço nenhum. */
QUADRASIM_API int32 FindServiceKind(const FString& Id);

/** Prédio público do utilidades.json ou do servicos.json. */
struct FPublicBuildingType
{
	FString Id;
	FString Name;
	EServiceKind Service = EServiceKind::Power;
	int32 WidthCells = 1;
	int32 DepthCells = 1;
	double HeightM = 8.0;
	int64 Cost = 0;
	double UpkeepPerMonth = 0.0;
	/** Utilidade: pontos de consumo. Serviço: prédios atendidos. */
	double Capacity = 0.0;
	/** Só serviço: alcance em linha reta. */
	double RadiusM = 0.0;
	/** Conexão externa (M10): carga e pessoas por dia que ela soma, e se precisa de água ao lado (porto). */
	double TradePerDay = 0.0;
	double MigrationPerDay = 0.0;
	bool bNeedsWater = false;
	/** M15: poluição e ruído que o prédio faz por dia (usina a carvão, aterro). */
	double PollutionPerDay = 0.0;
	double NoisePerDay = 0.0;
	/** M15 (cadeia): soma esta capacidade aos prédios do mesmo serviço até este alcance pela rede. */
	double BoostRadiusM = 0.0;
	double BoostCapacity = 0.0;
	/** M15: aterro (guarda até Storage) e reciclagem (RecyclePerDay unidades por dia). */
	EGarbageRole GarbageRole = EGarbageRole::None;
	double Storage = 0.0;
	double RecyclePerDay = 0.0;
	/** M16: garagem de ônibus (a capacidade é quantos ônibus ela guarda). */
	bool bBusDepot = false;
	/** M17: escola; o nível que ela ensina (1 fundamental, 2 médio, 3 faculdade, 4 universidade, que também forma pós) e se é privada. */
	int32 SchoolLevel = 0;
	bool bPrivateSchool = false;
};

/** Idade e educação (M17): seis faixas de idade e cinco níveis. */
constexpr int32 AgeBandCount = 6;
constexpr int32 EducationLevelCount = 5;
/** Faixas de idade que trabalham e a que tem filhos (18 a 24 e 25 a 64). */
constexpr int32 FirstAdultBand = 3;
constexpr int32 LastAdultBand = 4;
QUADRASIM_API const TCHAR* EducationLevelId(int32 Level);
QUADRASIM_API FText EducationLevelName(int32 Level);
QUADRASIM_API const TCHAR* AgeBandId(int32 Band);

/** Data/educacao.json (M17). Sem o arquivo, a população não tem idade nem educação, como antes. */
struct FEducationConfig
{
	bool bEnabled = false;
	/** Quantos dias de jogo valem um ano de vida. */
	double DaysPerYear = 30.0;
	double BandYears[AgeBandCount] = { 6, 9, 3, 7, 40, 20 };
	/** Nascimentos por adulto (18 a 64) por ano de vida, e mortes por pessoa por ano em cada faixa. */
	double BirthsPerAdultYear = 0.03;
	double DeathsPerYear[AgeBandCount] = { 0.002, 0.0005, 0.0005, 0.001, 0.004, 0.05 };
	/** Anos de estudo para subir do nível n ao n+1 (fundamental, médio, superior, pós). */
	double StageYears[EducationLevelCount - 1] = { 9, 3, 4, 2 };
	/** Quem chega na migração: faixa de idade e, por classe, a educação; e o quanto puxa para o nível com vaga aberta. */
	double ArrivalAges[AgeBandCount] = { 0.12, 0.14, 0.05, 0.22, 0.42, 0.05 };
	double ArrivalEducation[CitizenClassCount][EducationLevelCount] = {
		{ 0.2, 0.5, 0.25, 0.05, 0.0 }, { 0.05, 0.25, 0.45, 0.22, 0.03 }, { 0.0, 0.05, 0.25, 0.5, 0.2 } };
	double ArrivalPullToJobs = 0.3;
	/** Educação mínima da vaga por papel da zona (moradia, comércio, indústria, escritório) e nível do prédio (1 a 5). */
	int32 MinEducation[4][5] = { { 0, 0, 0, 0, 0 }, { 1, 1, 1, 2, 2 }, { 0, 0, 1, 1, 2 }, { 2, 2, 3, 3, 4 } };
	/** Quanto rende a mais a indústria e o escritório por nível médio de educação de quem trabalha, acima do fundamental. */
	double ProductivityPerLevel = 0.08;
	/** Educado (superior e pós) sem vaga do nível dele: parte que vai embora por dia, vezes o desemprego do nível. */
	double EmigratePerDay = 0.01;
	/** Salário relativo por nível (decisão de estudar e renda tributável da casa). */
	double Salary[EducationLevelCount] = { 0.6, 0.8, 1.0, 1.6, 2.2 };
	double DecisionK = 4.0;
	double HorizonYears = 30.0;
	/** Mensalidade da privada por nível de escola (1 a 4), em salários do nível de agora por ano, para a decisão. */
	double Tuition[4] = { 0.05, 0.1, 0.25, 0.35 };
	/** Escola privada: raio onde conta quem está sem vaga, quantos precisam estar, a cada quantos dias olha, classe mínima de quem paga, indenização. */
	double PrivateRadiusM = 600.0;
	double PrivateMinUnserved = 40.0;
	int32 PrivateEveryDays = 10;
	int32 PrivateMinClass = 1;
	double ExpropriationMonths = 6.0;
	/** Mensalidade por aluno por mês (o que a privada fatura; entra na indenização). */
	double TuitionMoneyPerMonth[4] = { 40, 60, 120, 160 };
	/** Sem cemitério com lugar, a felicidade cai isto. */
	double NoCemeteryHappiness = 0.05;

	static bool Parse(const FString& Text, FEducationConfig& Out, TArray<FString>& OutErrors);
};

/** Data/utilidades.json + Data/servicos.json */
struct FServicesConfig
{
	double ConsumptionPerHousehold = 1.0;
	double ConsumptionPerJob = 0.5;
	int32 DaysToAbandon = 10;
	int32 DaysToVanish = 20;
	/** M18: prefeitura, banco, quartel e tribunal liberam recursos (EServiceKind::Civic). */
	/** Esgoto (M15): sem ele, o prédio polui por ponto de consumo e quem mora fica menos feliz. */
	double SewagePollutionPerConsumption = 0.0;
	double NoSewageHappiness = 0.0;
	/** Lixo (M15): unidades por prédio coberto pela coleta por dia, e o custo por unidade que não tem aterro nem reciclagem. */
	double GarbagePerBuildingDay = 0.0;
	double GarbageExportCostPerUnit = 0.0;
	/** Escritório deste nível para cima precisa de correio no alcance (M15). */
	int32 OfficePostLevel = 99;
	/**
	 * Incêndio (ciclo 7): chance por dia de um prédio de zona pegar fogo, com e sem bombeiro cobrindo. Com bombeiro
	 * o fogo apaga no dia seguinte; sem, o prédio queima até o chão em FireDaysToBurn dias e pode passar para quem
	 * está a FireSpreadM dele. Zero (dados de teste): sem fogo.
	 */
	double FireChanceUncovered = 0.0;
	double FireChanceCovered = 0.0;
	int32 FireDaysToBurn = 3;
	double FireSpreadChance = 0.0;
	double FireSpreadM = 12.0;
	/** Abaixo desta população nada pega fogo (a vila ainda não tem como pagar bombeiro; como a revolta, que só vem acima de mil). */
	int64 FireMinPopulation = 0;
	/**
	 * Lixo acumulado (ciclo 18): o prédio sem coleta conta os dias; em TrashDaysToDirty fica sujo de vez, perdendo
	 * TrashValue de valor do terreno e TrashHappiness de felicidade de quem mora (proporcional antes disso). A partir
	 * de TrashMinPopulation, subindo até o dobro dela (como a doença). Zero em TrashDaysToDirty: desligado.
	 */
	int32 TrashDaysToDirty = 0;
	double TrashValue = 0.0;
	double TrashHappiness = 0.0;
	int64 TrashMinPopulation = 0;
	TArray<FPublicBuildingType> Types;

	int32 FindType(const FString& Id) const
	{
		return Types.IndexOfByPredicate([&Id](const FPublicBuildingType& Type) { return Type.Id == Id; });
	}
};

/** Data/trafego.json */
/** Ônibus (M16), no bloco "onibus" do trafego.json; sem o bloco, ninguém escolhe modo e todo mundo vai de carro, como antes. */
struct FBusConfig
{
	bool bEnabled = false;
	/** Pessoas num ônibus. */
	double Capacity = 40.0;
	int32 MaxBusesPerLine = 12;
	int32 MaxStopsPerLine = 24;
	double BusCostPerMonth = 400.0;
	/** Tarifa por pessoa. */
	double Fare = 3.0;
	double StopCost = 300.0;
	double LineCost = 1000.0;
	/** Até onde a pessoa anda até o ponto, na origem e no destino. */
	double WalkToStopM = 400.0;
	double DwellS = 8.0;
	/** Esperando mais que isso no ponto, a pessoa desiste (a viagem conta como perdida). */
	double MaxWaitS = 900.0;
	/** Velocidade média do ônibus para estimar o tempo a bordo e a frequência. */
	double SpeedKmh = 30.0;
	/** Quanto custa ir de carro, por pessoa (combustível, estacionamento), além do tempo. */
	double CarTripCost = 4.0;
	/** Quem não tem carro nem ônibus e mora longe chega assim mesmo nesta fração (carona, bicicleta, van). */
	double ReachWithoutMode = 0.75;
};

/** Pedágio (M18), no bloco "pedagio" do trafego.json; sem o bloco, não há cabine. */
struct FTollConfig
{
	bool bEnabled = false;
	/** Tarifa por classe de veículo (carro, caminhão, ônibus, serviço: serviço é isento). */
	double Tariff[VehicleClassCount] = { 3.0, 8.0, 4.0, 0.0 };
	/** Veículos por segundo que a cabine atende; acima disso, fila. */
	double ThroughputPerS = 1.2;
	double Cost = 5000.0;
	/** Quanto vale o tempo de quem dirige, por classe de quem mora (vezes o valor do tempo da rota). */
	double TimeValueByClass[CitizenClassCount] = { 0.5, 1.0, 2.5 };
};

struct FTrafficConfig
{
	/** Quanto das viagens sai em cada hora do dia (M11); sem o campo, todas iguais. */
	double HourlyTrips[24] = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };
	double VehicleLengthM = 4.5;
	double MinGapM = 2.5;
	double AccelerationMs2 = 2.5;

	/** Um veículo leva este tanto de gente (cada carro é um grupo de viagens). */
	double PeoplePerVehicle = 12.0;
	/** Cada pessoa sai a cada tantos segundos, em média. */
	double SecondsBetweenTrips = 240.0;
	double ShoppingShare = 0.35;
	/** Viagem que leva mais que isso vezes o tempo de estrada livre conta como atrasada. */
	double LateFactor = 2.5;
	/** Somada ao limite: viagem curta não fica atrasada por uma espera de cruzamento. */
	double LateAllowanceS = 30.0;
	/** Parado por mais que isso, o veículo desiste (desfaz impasse). */
	double MaxWaitS = 25.0;
	int32 MaxVehicles = 4000;

	double NodeThroughputPerS = 3.0;
	/** M13: vazão de cada controle em relação à de cima, e a rotatória por tamanho (P, M, G). */
	double SignalThroughput = 1.5;
	double StopThroughput = 0.8;
	double RoundaboutThroughput[3] = { 0.9, 1.3, 1.7 };
	/** Quanto custa pôr cada controle e uma faixa de pedestres (M13); tirar e voltar ao automático é de graça. */
	double SignalCost = 2000.0;
	double StopCost = 150.0;
	double YieldCost = 100.0;
	double RoundaboutCost[3] = { 3000.0, 6000.0, 10000.0 };
	double CrossingCost = 300.0;
	/** Ajustar o tempo de um sinal (ciclo e divisão fixos). */
	double SignalTimingCost = 50.0;
	/** Sinal: amarelo, limites do ciclo automático (Webster) e a perda por fase. */
	double YellowS = 3.0;
	double SignalCycleMinS = 30.0;
	double SignalCycleMaxS = 120.0;
	double SignalLostPerPhaseS = 4.0;
	/** Pare: quanto o carro fica parado na faixa antes de entrar. */
	double StopWaitS = 2.0;
	/** Custo generalizado: quanto vale uma hora de viagem, na moeda do jogo (dinheiro / valor = segundos). */
	double ValueOfTimePerHour = 30.0;
	/** Veículos de serviço público: viagens por segundo de um prédio público usando toda a capacidade. */
	double ServiceTripsPerS = 0.02;

	/** Pedestres (M13): pessoas por agente, velocidade, quanto anda a pé e o teto de agentes. */
	double PedestrianGroup = 4.0;
	double WalkSpeedMs = 1.3;
	double MaxWalkM = 600.0;
	double WalkShare = 0.25;
	int32 MaxPedestrians = 6000;

	double CongestionWeight = 3.0;
	double CongestionRefreshS = 4.0;

	/** As últimas tantas viagens decidem quanto da cidade chega ao destino a tempo. */
	int32 EffectWindowTrips = 200;

	FBusConfig Bus;
	FTollConfig Toll;
};

/** Um marco do progressao.json: a população que ele pede e o que libera. */
struct FMilestone
{
	FString Id;
	FString Name;
	int64 Population = 0;
	/** Índices no estradas.json e na lista de prédios públicos. */
	TArray<int32> RoadTypes;
	TArray<int32> PublicTypes;
	/** Quantos terrenos a cidade pode ter a partir deste marco (M8). */
	int32 Plots = 1;
	/** Até que nível os prédios sobem a partir deste marco (M14). */
	int32 MaxLevel = 5;
};

/** Data/progressao.json */
struct FProgressionConfig
{
	TArray<FMilestone> Milestones;
	/** Em que marco cada tipo de estrada e de prédio público é liberado. */
	TArray<int32> RoadMilestone;
	TArray<int32> PublicMilestone;

	int32 PlotsAllowed(int32 Reached) const { return Milestones.IsValidIndex(Reached) ? Milestones[Reached].Plots : 1; }
	int32 MaxLevelAt(int32 Reached) const { return Milestones.IsValidIndex(Reached) ? Milestones[Reached].MaxLevel : 5; }
	int32 FindMilestone(const FString& Id) const
	{
		return Milestones.IndexOfByPredicate([&Id](const FMilestone& M) { return M.Id == Id; });
	}
};

/** Data/valor_terreno.json */
struct FLandValueConfig
{
	double GridM = 64.0;
	/** Poluição por vaga e por dia, pelo papel da zona. */
	double EmissionPerJob[ZoneRoleCount] = { 0.0, 0.0, 0.0, 0.0 };
	double DecayPerDay = 0.1;
	/** Fração que vai para os vizinhos por dia. */
	double SpreadPerDay = 0.25;

	double BaseValue = 30.0;
	/** Por serviço de raio (EServiceKind); energia e água não entram. */
	double ServiceValue[ServiceKindCount] = {};
	double ValuePerPollution = 4.0;
	double MaxValue = 100.0;

	/** Ruído (M14): trânsito por veículo no trecho (vezes a velocidade da via sobre 40 km/h) e por vaga do papel da zona. */
	double NoisePerVehicle = 0.02;
	double NoisePerJob[ZoneRoleCount] = { 0.0, 0.002, 0.01, 0.001 };
	double NoiseDecayPerDay = 0.5;
	double NoiseSpreadPerDay = 0.25;
	/**
	 * Crime (ciclo 6), por célula da grade: cada morador (pela classe) e cada vaga somam, e a polícia corta até
	 * CrimePoliceCut (a parte dos prédios atendidos vezes a força do alcance). Tira valor do terreno; a felicidade
	 * fica no politica.json. Zero em tudo (dados de teste): sem crime.
	 */
	double CrimePerResident[CitizenClassCount] = { 0.0, 0.0, 0.0 };
	double CrimePerJob = 0.0;
	double CrimePoliceCut = 0.0;
	double ValuePerCrime = 0.0;
	/**
	 * Doença (ciclo 8), parte dos moradores da célula doente: base mais poluição e ruído, até SickMax, cortada por
	 * SickHealthCut vezes a saúde que atende ali (prédios cobertos vezes a força do alcance). Tira felicidade
	 * (SickHappiness por fração doente) e soma mortes (SickDeaths: a morte de cada faixa vezes 1 + isso vezes a
	 * fração). Zero em tudo (dados de teste): ninguém fica doente. Abaixo de SickMinPopulation, também não.
	 */
	double SickBase = 0.0;
	double SickPerPollution = 0.0;
	double SickPerNoise = 0.0;
	double SickMax = 0.6;
	double SickHealthCut = 0.0;
	double SickHappiness = 0.0;
	double SickDeaths = 0.0;
	/** Abaixo desta população (moradores na grade) ninguém adoece. */
	int64 SickMinPopulation = 0;
	/** Onde a camada vale a metade (nota de cada classe): a camada normalizada é x / (x + meio). */
	double PollutionHalf = 5.0;
	double NoiseHalf = 5.0;
	double JobsNearHalf = 60.0;

	/** Valor mínimo de cada nível (o primeiro é o nível 1). */
	TArray<double> LevelMinimum;
	/** Quantos serviços de raio diferentes precisam cobrir o prédio para cada nível (o primeiro é o nível 1). */
	TArray<int32> LevelServices;
	int32 DaysToLevelUp = 10;
	int32 DaysToLevelDown = 20;
	double LevelDownMargin = 5.0;
	/** O serviço vale cheio até esta fração do alcance e cai suave até zero na borda (1: cheio no alcance todo, como até a 11.1). */
	double FullReachShare = 1.0;
	/**
	 * Freio da subida de nível (11.2): num quadrado de AreaLimitM de lado, uma subida a cada AreaLimitDays dias; na
	 * cidade, no máximo DailyLimitShare dos prédios por dia (pelo menos um). Zero desliga cada um.
	 */
	double AreaLimitM = 0.0;
	int32 AreaLimitDays = 0;
	double DailyLimitShare = 0.0;
};

/** Data/economia.json */
struct FEconomyConfig
{
	double PeoplePerHousehold = 2.6;
	double WorkingShare = 0.55;
	/** Fração da vaga livre de moradia que é ocupada por dia. */
	double MoveInPerDay = 0.2;
	/** Migração (M10): quantas pessoas por dia a rodovia de fora traz (e leva), e quantas chegam sem conexão nenhuma. */
	double HighwayMigrationPerDay = 40.0;
	double NoConnectionMigrationPerDay = 0.0;
	/** Felicidade abaixo da mínima: ninguém quer vir; na cheia: vem todo mundo que cabe. */
	double MigrationHappyMin = 0.35;
	double MigrationHappyFull = 0.6;
	/** Desemprego em que ninguém mais quer vir. */
	double MigrationUnemploymentStop = 0.2;
	/** Fração dos moradores que vai embora por dia quando a cidade é totalmente infeliz. */
	double LeavePerDay = 0.01;
	/** Abaixo desta felicidade (ou com desemprego acima do de parar) gente vai embora. */
	double LeaveBelowHappiness = 0.3;

	double DemandBase[ZoneRoleCount] = { 0.35, 0.0, 0.15, 0.0 };
	/** Fração das vagas da cidade que o escritório quer (M14), sobre a força de trabalho de média e alta. */
	double OfficeShareOfJobs = 0.35;
	/** Comércio por tipo (M15): até onde vêm os clientes, quanto o mesmo tipo perto pesa contra, e a velocidade da avenida. */
	double CommerceClientRadiusM = 800.0;
	double CommerceSameTypePenalty = 1.0;
	double CommerceAvenueKmh = 60.0;
	double FreeJobsWeight = 1.0;
	double UnemploymentWeight = 1.0;
	double ResidentsPerCommercialJob = 5.0;
	double IndustryShareOfJobs = 0.6;
	/** Divisor mínimo das contas de demanda, para cidade minúscula não oscilar de -1 a 1. */
	double MinScale = 20.0;
	double BuildingsPerDayAtFullDemand = 6.0;
	/**
	 * Espalhamento (11.2): pessoas (moradores e vagas) na célula de 64 m em que o lote atrai a metade, e quanto cada
	 * domicílio do tipo pesa contra ele onde a cidade é rala (a casa baixa nasce na borda). Zero desliga.
	 */
	double SpreadDensityHalf = 0.0;
	double EdgePenaltyPerHousehold = 0.0;

	int32 DefaultTax = 9;
	int32 MinTax = 0;
	int32 MaxTax = 29;
	/** Verba por serviço (ciclo 5), em por cento do normal: capacidade, alcance e manutenção andam com ela. */
	int32 FundingMin = 50;
	int32 FundingMax = 150;
	int32 FundingStep = 10;
	double TaxableIncomePerHousehold = 400.0;
	double TaxableIncomePerJob = 300.0;
	double DemandPerTaxPoint = 0.03;

	int32 BankruptMonths = 3;

	/** Banco (M18): as ofertas de empréstimo (valor, prazo em meses, juros por mês) e quantos podem estar ativos. */
	struct FLoanOption
	{
		int64 Amount = 0;
		int32 Months = 12;
		double MonthlyRate = 0.01;
	};
	TArray<FLoanOption> LoanOptions;
	int32 MaxLoans = 3;

	/** Condomínio (M18): mensalidade inicial, o que custa a segurança e a coleta por domicílio, e a obra (base e por metro de muro). */
	bool bCondos = false;
	double CondoDefaultFee = 40.0;
	double CondoCostPerHousehold = 15.0;
	double CondoBaseCost = 3000.0;
	double CondoWallCostPerM = 8.0;

	/** As três classes (M14). */
	struct FClass
	{
		FString Name;
		/** Fração dos moradores com carro (o ônibus do M16 é que usa). */
		double CarShare = 1.0;
		/** Renda tributável por domicílio vezes isto. */
		double IncomeFactor = 1.0;
		/** Peso de cada camada na nota do lugar (EClassLayer), e uma parte fixa (a alta é rara onde ainda não há nada). */
		double Weight[ClassLayerCount] = { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
		double BaseScore = 0.0;
	};
	FClass Classes[CitizenClassCount];

	FEconomyConfig()
	{
		Classes[0].Name = TEXT("Baixa");
		Classes[0].CarShare = 0.35;
		Classes[0].IncomeFactor = 0.6;
		Classes[1].Name = TEXT("Média");
		Classes[1].CarShare = 0.8;
		Classes[2].Name = TEXT("Alta");
		Classes[2].IncomeFactor = 2.5;
	}
};

/**
 * Tudo que a simulação lê dos JSON de Data/. Somente leitura depois de
 * carregado; cada marco acrescenta o arquivo do seu sistema aqui.
 */
struct QUADRASIM_API FCityData
{
	FGeneralConfig General;
	FRoadsConfig Roads;
	FZonesConfig Zones;
	FBuildingsConfig Buildings;
	FEconomyConfig Economy;
	FServicesConfig Services;
	FTrafficConfig Traffic;
	FProgressionConfig Progression;
	FLandValueConfig LandValue;
	FTerrainConfig Terrain;
	FPlotsConfig Plots;
	FTradeConfig Trade;
	FPoliticsConfig Politics;
	FWeatherConfig Weather;
	/** Os itens liberáveis e o que cada um pede (M14): marcos, políticas e o desbloqueios.json. */
	FUnlocksConfig Unlocks;
	FEducationConfig Education;
	/** As dificuldades da criação do mundo (11.3, dificuldade.json); sempre com pelo menos a Normal. */
	FDifficultyConfig Difficulty;

	/** Carrega os JSON da simulação de uma pasta. Com qualquer erro devolve false e Out fica como estava. */
	static bool LoadFromDirectory(const FString& Directory, FCityData& Out, TArray<FString>& OutErrors);

	/** Lê o conteúdo de um geral.json. Separado para os testes passarem texto direto. */
	static bool ParseGeneral(const FString& Text, FGeneralConfig& Out, TArray<FString>& OutErrors);
	/** Lê o conteúdo de um estradas.json; General serve para conferir contra o tamanho da célula. */
	static bool ParseRoads(const FString& Text, const FGeneralConfig& General, FRoadsConfig& Out, TArray<FString>& OutErrors);
	static bool ParseZones(const FString& Text, FZonesConfig& Out, TArray<FString>& OutErrors);
	/** Os prédios apontam para zonas pelo id, então precisam do zonas.json já lido. */
	static bool ParseBuildings(const FString& Text, const FZonesConfig& Zones, FBuildingsConfig& Out, TArray<FString>& OutErrors);
	static bool ParseEconomy(const FString& Text, FEconomyConfig& Out, TArray<FString>& OutErrors);
	/** Os dois arquivos de prédio público viram uma lista só. */
	static bool ParseServices(const FString& UtilitiesText, const FString& ServicesText, FServicesConfig& Out, TArray<FString>& OutErrors);
	static bool ParseTraffic(const FString& Text, FTrafficConfig& Out, TArray<FString>& OutErrors);
	/** Os marcos apontam para estradas e prédios públicos pelo id: precisa dos dois já lidos. */
	static bool ParseProgression(const FString& Text, const FRoadsConfig& Roads, const FServicesConfig& Services, FProgressionConfig& Out, TArray<FString>& OutErrors);
	static bool ParseLandValue(const FString& Text, FLandValueConfig& Out, TArray<FString>& OutErrors);
};
