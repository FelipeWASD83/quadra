#pragma once

#include "CoreMinimal.h"

class FBuildingSet;
class FLandValueGrid;
struct FCityData;
struct FCityStats;
constexpr int32 PoliticsRoleCount = 3;

/** O que as políticas, o governo e a agitação fazem com a cidade num dia (somado). */
struct FPolicyEffects
{
	double Happiness = 0.0;
	double Approval = 0.0;
	/** Multiplica a poluição emitida. */
	double PollutionScale = 1.0;
	/** Multiplica a receita de impostos. */
	double TaxIncomeScale = 1.0;
	/** Multiplica a manutenção dos serviços. */
	double ServiceUpkeepScale = 1.0;
	double Repression = 0.0;
	/** Somado à demanda de cada papel de zona (moradia, comércio, indústria). */
	double Demand[PoliticsRoleCount] = { 0.0, 0.0, 0.0 };
	/** Quanto de cada papel ainda rende com protesto ou greve (1 = tudo). */
	double WorkScale[PoliticsRoleCount] = { 1.0, 1.0, 1.0 };
	int64 PolicyCost = 0;
	int64 ArmyCost = 0;

	friend FArchive& operator<<(FArchive& Ar, FPolicyEffects& E);
};

/** Uma política do politica.json. */
struct FPolicyType
{
	FString Id;
	FString Name;
	int64 CostPerMonth = 0;
	/** Índices dos governos que permitem a política. */
	TArray<int32> Governments;
	double Happiness = 0.0;
	double Approval = 0.0;
	double PollutionScale = 1.0;
	double TaxIncomeScale = 1.0;
	double ServiceUpkeepScale = 1.0;
	double Repression = 0.0;
	double Demand[PoliticsRoleCount] = { 0.0, 0.0, 0.0 };
	/** Ciclo 16: pode valer só num distrito (felicidade, poluição e renda; a aprovação fica da cidade). */
	bool bWard = false;
};

/** Um governo do politica.json: como a aprovação reage, quando a revolta vem, quanto o exército pesa. */
struct FGovernmentType
{
	FString Id;
	FString Name;
	double ApprovalBase = 0.5;
	/** Quanto a felicidade puxa a aprovação (acima ou abaixo de 0,5). */
	double HappinessWeight = 1.0;
	/** Fração do caminho até a aprovação de equilíbrio andada por dia. */
	double ApprovalInertia = 0.05;
	/** Abaixo desta aprovação a agitação cresce. */
	double UnrestBelow = 0.35;
	double UnrestPerDay = 0.02;
	double CalmPerDay = 0.01;
	/** Quanto a força do exército vira repressão. */
	double RepressionFactor = 0.3;
	/** Quanto a repressão custa de aprovação. */
	double RepressionApprovalCost = 0.1;
	/** Força do exército abaixo da qual cresce o risco de golpe. */
	double CoupBelow = 0.3;
	double CoupPerDay = 0.01;
	/** Abaixo desta população ninguém dá golpe (cidade pequena não tem exército para isso). */
	int64 CoupMinPopulation = 0;
	int32 StartArmyLevel = 0;
};

/** Data/politica.json */
struct FPoliticsConfig
{
	TArray<FGovernmentType> Governments;
	int32 StartGovernment = 0;
	TArray<FPolicyType> Policies;

	double HappinessBase = 0.55;
	double HappinessPerService = 0.06;
	double HappinessNoUtility = 0.25;
	double HappinessUnemployment = 0.6;
	/** Desemprego acima disto não pesa mais (bairro novo, só de casas, não vira tragédia). */
	double HappinessUnemploymentCap = 0.5;
	double HappinessPerTaxPoint = 0.01;
	double HappinessPerPollution = 0.05;
	/** Ciclo 6: felicidade que cada ponto de crime da célula tira de quem mora nela (zero sem o campo). */
	double HappinessPerCrime = 0.0;
	double ApprovalPerTaxPoint = 0.01;
	double ApprovalInRed = 0.1;

	double ProtestAt = 0.34;
	double StrikeAt = 0.67;
	double ProtestWorkLoss = 0.15;
	double StrikeWorkLoss = 0.4;
	double CoupWarnAt = 0.5;
	/** Abaixo desta população a agitação não cresce: vila pequena não derruba governo. */
	int64 UnrestMinPopulation = 0;

	TArray<int64> ArmyLevelCost;
	double ArmyNeededBase = 1000.0;
	double ArmyNeededPerResident = 1.0;

	int64 GovernmentChangeCost = 0;
	double GovernmentChangeShock = 0.15;

	/** Ajuste do imposto residencial por faixa de renda (nível do prédio 1 a 3), em pontos. */
	int32 BracketMin = -20;
	int32 BracketMax = 30;
	int32 TradeTaxMax = 50;
	double ExportTaxDemandPerPoint = 0.008;
	double TariffInputLossPerPoint = 0.01;

	static bool Parse(const FString& Text, FPoliticsConfig& Out, TArray<FString>& OutErrors);
	int32 FindGovernment(const FString& Id) const { return Governments.IndexOfByPredicate([&Id](const FGovernmentType& G) { return G.Id == Id; }); }
	int32 FindPolicy(const FString& Id) const { return Policies.IndexOfByPredicate([&Id](const FPolicyType& P) { return P.Id == Id; }); }
};

enum class EGameOver : uint8
{
	None,
	Revolt,
	Coup
};

/**
 * Aviso do exército (ciclo 3): o golpe acabava com cidade feliz porque o aviso só vinha com ele a caminho e não dizia o
 * que fazer. Soon*: a cidade passou de 70% da população em que o exército cobra soldo e a força ainda não basta.
 * Coup*: o risco passou do aviso. *Barracks: falta o quartel para poder pagar; *Pay: o quartel existe, falta soldo.
 */
enum class EArmyAlert : uint8
{
	None,
	SoonBarracks,
	SoonPay,
	CoupBarracks,
	CoupPay
};

/**
 * Felicidade, aprovação e o governo (M9). Felicidade é de cada casa
 * (serviços, energia e água, emprego, imposto, poluição, políticas) e da
 * cidade (média pelos moradores). Aprovação é do governo: anda devagar para
 * um equilíbrio que vem da felicidade, dos impostos, do caixa e da repressão.
 * Aprovação baixa por tempo demais vira agitação: protesto, greve e, no fim,
 * revolta que acaba o jogo; cada degrau avisa antes. Exército mal financiado
 * faz o risco de golpe crescer, com aviso também.
 */
class QUADRASIM_API FPolitics
{
public:
	/** O aviso do exército para o painel; bArmyOpen: o soldo já pode ser pago (quartel funcionando). */
	static EArmyAlert ArmyAlert(int64 Residents, double ArmyStrength, double CoupRisk, bool bArmyOpen, const struct FGovernmentType& Government,
		const struct FPoliticsConfig& Config);

	void Reset(const FCityData& Data);
	/** O dia: felicidade das casas, aprovação, agitação, golpe. Depois, os efeitos do dia seguinte. */
	void DailyUpdate(const FBuildingSet& Buildings, const FLandValueGrid& Land, const FCityStats& Stats, const TArray<int32>& Taxes, const int32 (&Brackets)[3],
		int32 MonthsInRed, const FCityData& Data);
	/** Depois de carregar: só a grade do mapa de felicidade (o resto veio no save, e recalcular mudaria a cidade). */
	void RebuildGrid(const FBuildingSet& Buildings, const FLandValueGrid& Land, const FCityStats& Stats, const TArray<int32>& Taxes, const int32 (&Brackets)[3],
		const FCityData& Data);
	/** Recalcula felicidade e efeitos sem andar o tempo (depois de mudar governo, política, exército ou imposto). */
	void Refresh(const FBuildingSet& Buildings, const FLandValueGrid& Land, const FCityStats& Stats, const TArray<int32>& Taxes, const int32 (&Brackets)[3],
		const FCityData& Data);

	const FPolicyEffects& GetEffects() const { return Effects; }
	double GetHappiness() const { return Happiness; }
	/** Felicidade de cada classe (M14): o desemprego e a faixa de imposto de cada uma; -1 sem morador dela. */
	double GetClassHappiness(int32 Class) const { return Class >= 0 && Class < 3 ? ClassHappiness[Class] : -1.0; }
	double GetApproval() const { return Approval; }
	double GetApprovalTarget() const { return ApprovalTarget; }
	double GetUnrest() const { return Unrest; }
	double GetCoupRisk() const { return CoupRisk; }
	/** 0 calma, 1 protesto, 2 greve. */
	int32 GetStage() const { return Stage; }
	EGameOver GetGameOver() const { return GameOver; }
	int32 GetGovernment() const { return Government; }
	bool IsPolicyActive(int32 Policy) const { return Active.IsValidIndex(Policy) && Active[Policy] != 0; }
	bool IsPolicyAllowed(int32 Policy, const FCityData& Data) const;
	int32 GetArmyLevel() const { return ArmyLevel; }
	double GetArmyStrength() const { return ArmyStrength; }
	/** Sobe a cada aviso novo (degrau de agitação, risco de golpe): o HUD toca o alerta. */
	int32 GetWarningCount() const { return WarningCount; }
	/** Dias até o próximo degrau de agitação no ritmo de hoje; -1 se ela não está subindo. */
	int32 DaysToNextStage(const FCityData& Data) const;

	/** Felicidade e aprovação por célula da grade de 64 m (só onde mora alguém; -1 sem casa). */
	const TArray<float>& GetHappinessGrid() const { return HappinessGrid; }
	double LocalApproval(int32 Cell) const;

	void SetGovernment(int32 InGovernment, const FCityData& Data);
	void SetPolicy(int32 Policy, bool bOn);
	void SetArmyLevel(int32 Level) { ArmyLevel = Level; }
	/** Testes e console: põe a aprovação e a agitação direto. */
	void SetStateForTests(double InApproval, double InUnrest) { Approval = InApproval; Unrest = InUnrest; }

	/** Felicidade de uma casa (fórmula pura, para os testes). */
	static double HouseHappiness(bool bPower, bool bWater, int32 Services, double Pollution, double Unemployment, int32 TaxPoints, double PolicyHappiness,
		const FCityData& Data, double Crime = 0.0, double Sick = 0.0);

	uint32 Hash() const;
	void SerializeSave(FArchive& Ar);

	/** M17: com educação, a faixa de imposto da casa é a dos níveis de quem mora (o pacote de faixas da economia). */
	void SetTaxExtras(const struct FEconomyExtras* InExtras) { TaxExtras = InExtras; }
	/** M17: sem cemitério com lugar, todo mundo fica menos feliz. */
	void SetCemeteryPenalty(double Penalty) { CemeteryPenalty = Penalty; }
	/** Ciclo 16: os distritos (imposto e políticas locais na felicidade das casas). */
	void SetWards(const class FCityWards* InWards) { Wards = InWards; }
	/** Sandbox sem fim de jogo (11.3): a agitação e o risco de golpe ficam em zero. */
	void SetCalm(bool bInCalm) { bCalm = bInCalm; }

private:
	const struct FEconomyExtras* TaxExtras = nullptr;
	double CemeteryPenalty = 0.0;
	const class FCityWards* Wards = nullptr;
	bool bCalm = false;
	void ComputeHappiness(const FBuildingSet& Buildings, const FLandValueGrid& Land, const FCityStats& Stats, const TArray<int32>& Taxes, const int32 (&Brackets)[3],
		const FCityData& Data);
	void ComputeEffects(const FCityStats& Stats, const FCityData& Data);

	int32 Government = 0;
	TArray<uint8> Active;
	int32 ArmyLevel = 0;
	double ArmyStrength = 0.0;
	double Happiness = 0.5;
	double Approval = 0.5;
	double ApprovalTarget = 0.5;
	double Unrest = 0.0;
	double UnrestTrend = 0.0;
	double CoupRisk = 0.0;
	int32 Stage = 0;
	bool bCoupWarned = false;
	EGameOver GameOver = EGameOver::None;
	int32 WarningCount = 0;
	FPolicyEffects Effects;
	TArray<float> HappinessGrid;
	double ClassHappiness[3] = { -1.0, -1.0, -1.0 };
};
