#pragma once

#include "CoreMinimal.h"
#include "CityData.h"

class FBuildingSet;
class FRoadGraph;
class FEducationSystem;
class FCondominiums;
class FZoneGrid;
struct FRandomStream;
struct FZoneCell;

/** Números da cidade num instante (agregados, sem cidadão individual). */
struct FCityStats
{
	int64 Residents = 0;
	int64 HousingCapacity = 0;
	int64 Households = 0;
	int64 OccupiedHouseholds = 0;
	int64 Workforce = 0;
	int64 Jobs = 0;
	int64 JobsByRole[ZoneRoleCount] = { 0, 0, 0, 0 };
	int64 Employed = 0;
	int64 Unemployed = 0;
	int64 FreeJobs = 0;

	/**
	 * Por classe (M14): moradores, vagas de moradia, trabalhadores, vagas cuja classe mínima é a da classe,
	 * empregados (de cima para baixo: ninguém pega vaga acima da classe), vagas livres dela e moradores com carro.
	 */
	int64 ResidentsByClass[CitizenClassCount] = { 0, 0, 0 };
	int64 CapacityByClass[CitizenClassCount] = { 0, 0, 0 };
	int64 WorkforceByClass[CitizenClassCount] = { 0, 0, 0 };
	int64 JobsByClass[CitizenClassCount] = { 0, 0, 0 };
	int64 EmployedByClass[CitizenClassCount] = { 0, 0, 0 };
	int64 FreeJobsByClass[CitizenClassCount] = { 0, 0, 0 };
	int64 CarOwners = 0;
	/**
	 * Por nível de educação (M17, só com o educacao.json): trabalhadores, vagas cuja educação mínima é o nível,
	 * empregados (ninguém pega vaga acima da classe nem da educação), vagas livres e o nível médio de quem trabalha.
	 */
	int64 WorkforceByLevel[EducationLevelCount] = { 0, 0, 0, 0, 0 };
	int64 JobsByLevel[EducationLevelCount] = { 0, 0, 0, 0, 0 };
	int64 EmployedByLevel[EducationLevelCount] = { 0, 0, 0, 0, 0 };
	int64 FreeJobsByLevel[EducationLevelCount] = { 0, 0, 0, 0, 0 };
	double MeanEmployedEducation = -1.0;

	double UnemploymentRate() const { return Workforce > 0 ? static_cast<double>(Unemployed) / Workforce : 0.0; }
	double UnemploymentRateOf(int32 Class) const
	{
		if (Class < 0 || Class >= CitizenClassCount || WorkforceByClass[Class] <= 0)
		{
			return 0.0;
		}
		return static_cast<double>(WorkforceByClass[Class] - EmployedByClass[Class]) / WorkforceByClass[Class];
	}
};

/** Migração do dia (M10): o portão que a simulação monta antes do dia da economia. */
struct FMigrationDay
{
	/** Pessoas por dia que as conexões deixam passar (cada sentido). */
	double Capacity = TNumericLimits<double>::Max();
	/** De 0 (ninguém quer vir) a 1 (vem todo mundo que cabe). */
	double Attraction = 1.0;
	/** Quantos querem ir embora hoje. */
	double Leaving = 0.0;
	/** O que aconteceu: chegaram e saíram de fato. */
	int32 Arrived = 0;
	int32 Left = 0;
	/** Por classe (M14): de 0 a 1, quanto a classe quer vir (a baixa atrás de vaga, a média e a alta também). */
	double ClassAttraction[CitizenClassCount] = { 1.0, 1.0, 1.0 };
	/** Desalojados que não acharam outra casa da classe e foram embora. */
	int32 Displaced = 0;
};

/** Impostos além do da zona (M9) e o efeito da política do dia. */
struct FEconomyExtras
{
	FEconomyExtras()
	{
		for (int32& Percent : Funding)
		{
			Percent = 100;
		}
	}
	/**
	 * Verba de cada serviço (ciclo 5, índice EServiceKind), em por cento do normal: a capacidade e a manutenção
	 * andam junto, e o alcance vai de 75% (verba de 50%) a 125% (150%).
	 */
	int32 Funding[ServiceKindCount];
	double FundingShare(EServiceKind Kind) const { return Funding[static_cast<int32>(Kind)] / 100.0; }
	static double ReachShare(double Share) { return 0.5 + 0.5 * Share; }
	/** Pontos somados ao imposto residencial pela faixa de renda: a classe de quem mora (M14; até o M13 era o nível 1, 2 e 3). */
	int32 Brackets[3] = { 0, 0, 0 };
	/** M17: com educação, a faixa passa a ser o nível de educação de quem mora (pontos por nível, média dos adultos da casa). */
	int32 EduBrackets[EducationLevelCount] = { 0, 0, 0, 0, 0 };
	/** Quem sabe a idade e a educação de cada casa (M17); nulo sem o educacao.json. Não vai no save: a simulação liga. */
	const FEducationSystem* Education = nullptr;
	/** M18: imposto sobre a mensalidade do condomínio, em pontos (por cento dela), e os condomínios (a simulação liga). */
	int32 CondoTax = 10;
	const FCondominiums* Condos = nullptr;
	/** Ciclo 16: imposto, renda e custo das políticas por distrito. */
	const class FCityWards* Wards = nullptr;
	double EduBracketMean() const
	{
		double Sum = 0.0;
		for (const int32 V : EduBrackets)
		{
			Sum += V;
		}
		return Sum / EducationLevelCount;
	}
	/**
	 * Zonas ainda travadas (11.2, índice do zonas.json; a simulação liga a cada recálculo, não vai no save): a demanda
	 * delas fica em zero e o emprego que o escritório travado daria passa para o comércio e a indústria.
	 */
	TArray<bool> LockedZones;
	/** Tarifa sobre o que é importado e imposto sobre o que é exportado, em pontos. */
	int32 ImportTariff = 0;
	int32 ExportTax = 0;
	FPolicyEffects Policy;
};

/** Um empréstimo do banco (M18): quanto falta pagar, a parcela fixa, os juros por mês e os meses que faltam. */
struct FLoan
{
	double Remaining = 0.0;
	int64 Payment = 0;
	double MonthlyRate = 0.0;
	int32 MonthsLeft = 0;

	friend FArchive& operator<<(FArchive& Ar, FLoan& L) { Ar << L.Remaining << L.Payment << L.MonthlyRate << L.MonthsLeft; return Ar; }
};

/** Um mês do orçamento: receita por zona (índice do zonas.json) e despesas. */
struct FMonthReport
{
	int32 Year = 0;
	int32 Month = 0;
	TArray<int64> TaxIncome;
	int64 RoadUpkeep = 0;
	int64 BuildingUpkeep = 0;
	/** Usinas, estações e prédios de serviço. */
	int64 ServiceUpkeep = 0;
	/** Quanto de imposto o trânsito levou (viagem atrasada ou perdida); já está fora da receita. */
	int64 TrafficLoss = 0;
	/** Comércio (M8): a parte da cidade no que foi exportado. */
	int64 ExportIncome = 0;
	/** Quanto a indústria deixou de render por falta de insumo ou por insumo importado; já está fora da receita. */
	int64 IndustryLoss = 0;
	/** Unidades no mês: importadas, exportadas e paradas na rodovia. */
	int64 ImportedUnits = 0;
	int64 ExportedUnits = 0;
	int64 StuckUnits = 0;
	/** Política (M9): tarifa de importação, custo das políticas e do exército, e o que protesto e greve levaram. */
	int64 TariffIncome = 0;
	int64 PolicyCost = 0;
	int64 ArmyCost = 0;
	int64 UnrestLoss = 0;
	/** Lixo (M15): o que custou levar para fora o que não coube em aterro nem reciclagem. */
	int64 GarbageCost = 0;
	/** Ônibus (M16): as tarifas do mês e o custo dos ônibus rodando. */
	int64 FareIncome = 0;
	int64 BusCost = 0;
	/** Banco (M18): as parcelas dos empréstimos no mês (juros e amortização). */
	int64 LoanPayment = 0;
	/** Pedágio (M18): o que as cabines receberam no mês. */
	int64 TollIncome = 0;
	/** Condomínio (M18): o imposto da cidade sobre as mensalidades. */
	int64 CondoTaxIncome = 0;

	int64 Income() const
	{
		int64 Total = ExportIncome + TariffIncome + FareIncome + TollIncome + CondoTaxIncome;
		for (const int64 Value : TaxIncome)
		{
			Total += Value;
		}
		return Total;
	}
	int64 Expenses() const { return RoadUpkeep + BuildingUpkeep + ServiceUpkeep + PolicyCost + ArmyCost + GarbageCost + BusCost + LoanPayment; }
	int64 Balance() const { return Income() - Expenses(); }
};

/**
 * População, emprego, demanda e dinheiro da cidade. Tudo agregado: o prédio
 * residencial guarda quantos moram nele; vagas e trabalhadores se casam no
 * total da cidade. Roda uma vez por dia (mudança, demanda, crescimento) e
 * fecha o orçamento na virada do mês.
 */
class QUADRASIM_API FEconomy
{
public:
	void Reset(const FCityData& Data, const FDateTime& Today);
	/** Recarga de dados: mantém os impostos que ainda fazem sentido. */
	void OnDataChanged(const FCityData& Data);

	/** Fórmulas puras, separadas para os testes. */
	/** Com Education, o emprego também pede educação mínima (M17). */
	static FCityStats ComputeStats(const FBuildingSet& Buildings, const FCityData& Data, const FEducationSystem* Education = nullptr);
	static void ComputeDemand(const FCityStats& Stats, const FCityData& Data, const TArray<int32>& Taxes, TArray<double>& OutDemandByZone, const FEconomyExtras* Extras = nullptr,
		double* OutDemandByClass = nullptr);
	/**
	 * CommuteEfficiency e ShoppingEfficiency (0 a 1): fração das viagens que chegam a tempo.
	 * Vaga cujo trabalhador não chega não rende; loja sem cliente rende menos ainda.
	 */
	static FMonthReport ComputeMonth(const FCityStats& Stats, const FRoadGraph& Roads, const FBuildingSet& Buildings, const FCityData& Data, const TArray<int32>& Taxes,
		double CommuteEfficiency = 1.0, double ShoppingEfficiency = 1.0, const FTradeFigures* Trade = nullptr, const FEconomyExtras* Extras = nullptr);

	/**
	 * O dia da cidade: gente se muda para os prédios com vaga, a demanda é
	 * recalculada, prédios crescem pela demanda e, se o mês virou, o orçamento
	 * fecha (Money recebe o saldo). CanGrowAt diz onde a rede deixa crescer.
	 */
	void DailyUpdate(FBuildingSet& Buildings, FZoneGrid& Zones, const FRoadGraph& Roads, const FCityData& Data, FRandomStream& Random, const FDateTime& Today, int64& Money,
		TFunctionRef<bool(const FZoneCell& Front)> CanGrowAt, const struct FGrowRules* Rules = nullptr);
	/**
	 * Desalojados de uma classe (M14, prédio reconstruído no nível de cima): procuram casa da mesma classe com
	 * vaga, fora de Except; quem não acha vai embora pela migração. Devolve quantos acharam casa.
	 */
	int32 Rehouse(FBuildingSet& Buildings, const FCityData& Data, int32 Class, int32 Count, const TSet<int32>& Except);
	/** Recalcula números e projeção do mês sem passar o dia (depois de construir ou demolir). */
	void Refresh(const FBuildingSet& Buildings, const FRoadGraph& Roads, const FCityData& Data);

	/** quadra.Cidadaos: põe moradores nos prédios com vaga, até Count. Devolve quantos couberam. */
	int32 AddResidents(FBuildingSet& Buildings, const FCityData& Data, int32 Count);

	int32 GetTax(int32 Zone) const { return Taxes.IsValidIndex(Zone) ? Taxes[Zone] : 0; }
	const TArray<int32>& GetTaxes() const { return Taxes; }
	void SetTax(int32 Zone, int32 Percent);
	/** O tráfego avisa, uma vez por dia, quanto das viagens chega a tempo. */
	void SetTrafficEfficiency(double Commute, double Shopping) { CommuteEfficiency = FMath::Clamp(Commute, 0.0, 1.0); ShoppingEfficiency = FMath::Clamp(Shopping, 0.0, 1.0); }
	/** O comércio do dia (M8): entra no mês do jeito que o trânsito entra. */
	void SetTrade(const FTradeFigures& Figures) { Trade = Figures; }
	/** M17: a educação da cidade (nulo desliga). */
	void SetEducation(const FEducationSystem* InEducation) { Extras.Education = InEducation; }
	/** Banco (M18): pega o empréstimo da oferta (o dinheiro entra na hora) e quita o de índice dado. */
	void TakeLoan(const FEconomyConfig::FLoanOption& Option);
	void RepayLoan(int32 Index) { if (Loans.IsValidIndex(Index)) { Loans.RemoveAt(Index); } }
	/** Pedágio (M18): a média diária das cabines; o mês projeta. */
	void SetTolls(double PerDay) { TollPerDay = PerDay; }
	double GetTollPerDay() const { return TollPerDay; }
	void SetCondos(const FCondominiums* InCondos) { Extras.Condos = InCondos; }
	void SetWards(const class FCityWards* InWards) { Extras.Wards = InWards; }
	void SetCondoTax(int32 Points) { Extras.CondoTax = Points; }
	void SetFunding(EServiceKind Kind, int32 Percent) { Extras.Funding[static_cast<int32>(Kind)] = Percent; }
	const TArray<FLoan>& GetLoans() const { return Loans; }
	/** Testes: fecha um mês agora (o empréstimo amortiza), sem falência. */
	void CloseMonthForTests(int64& Money, const FDateTime& Today) { CloseMonth(Money, Today, TNumericLimits<int32>::Max()); }
	/** A parcela fixa (tabela Price) de um valor a juros por mês num prazo. */
	static int64 LoanPaymentOf(int64 Amount, double MonthlyRate, int32 Months);
	/** Faixa de imposto por nível de educação (M17), em pontos. */
	void SetEduBracketTax(int32 Level, int32 Points) { if (Level >= 0 && Level < EducationLevelCount) { Extras.EduBrackets[Level] = Points; } }
	/** Lixo levado para fora por dia (M15): entra no mês como despesa. */
	void SetGarbageExport(double UnitsPerDay) { GarbageExportPerDay = UnitsPerDay; }
	/** Ônibus (M16): tarifa do último dia e ônibus rodando; o mês projeta os dois. */
	void SetTransit(double FarePerDay, int32 Buses) { TransitFarePerDay = FarePerDay; TransitBuses = Buses; }
	double GetTransitFarePerDay() const { return TransitFarePerDay; }
	/** Migração do dia (M10): sem chamar, a casa enche como antes (dados de teste). */
	void SetMigration(const FMigrationDay& Day) { Migration = Day; }
	const FMigrationDay& GetMigration() const { return Migration; }
	/** Política do dia (M9): entra na demanda e no mês. */
	void SetPolicyEffects(const FPolicyEffects& Effects) { Extras.Policy = Effects; }
	void SetLockedZones(const TArray<bool>& Locked) { Extras.LockedZones = Locked; }
	/** Sandbox sem fim de jogo (11.3): os meses no vermelho contam, mas a cidade não fale. */
	void SetBankruptcyAllowed(bool bAllowed) { bBankruptcyAllowed = bAllowed; }
	const FEconomyExtras& GetExtras() const { return Extras; }
	void SetBracketTax(int32 Bracket, int32 Points) { if (Bracket >= 0 && Bracket < 3) { Extras.Brackets[Bracket] = Points; } }
	void SetImportTariff(int32 Points) { Extras.ImportTariff = Points; }
	void SetExportTax(int32 Points) { Extras.ExportTax = Points; }
	const FTradeFigures& GetTrade() const { return Trade; }
	double GetCommuteEfficiency() const { return CommuteEfficiency; }
	double GetShoppingEfficiency() const { return ShoppingEfficiency; }

	double GetDemand(int32 Zone) const { return Demand.IsValidIndex(Zone) ? Demand[Zone] : 0.0; }
	/** Demanda de moradia de cada classe (M14), de -1 a 1. */
	double GetClassDemand(int32 Class) const { return Class >= 0 && Class < CitizenClassCount ? ClassDemand[Class] : 0.0; }
	const FCityStats& GetStats() const { return Stats; }
	const FMonthReport& GetLastMonth() const { return LastMonth; }
	const FMonthReport& GetProjection() const { return Projection; }
	int32 GetMonthsInRed() const { return MonthsInRed; }
	bool IsBankrupt() const { return bBankrupt; }

	/** Depois de carregar um save: a contagem de meses no vermelho recomeça. */
	void ResetAfterLoad(const FDateTime& Today);
	void WriteState(FArchive& Ar) const;
	/** Save (M7): grava e lê o estado inteiro; o que é calculado a partir do resto é refeito na leitura. Versão 3 (M8) com o comércio, 5 (M15) com o lixo, 6 (M16) com o ônibus, 7 (M17) com o imposto por educação, 8 (M18) com os empréstimos. */
	void SerializeSave(FArchive& Ar, int32 Version = 8);

private:
	void CloseMonth(int64& Money, const FDateTime& Today, int32 BankruptMonths);

	TArray<int32> Taxes;
	TArray<double> Demand;
	double ClassDemand[CitizenClassCount] = { 0.0, 0.0, 0.0 };
	/** Fração de prédio que sobrou de um dia para o outro, por zona (demanda 0,3 x 6 = 1,8 prédio). */
	TArray<double> GrowthCarry;
	FCityStats Stats;
	FMonthReport LastMonth;
	FMonthReport Projection;
	int32 MonthsInRed = 0;
	bool bBankrupt = false;
	double CommuteEfficiency = 1.0;
	double ShoppingEfficiency = 1.0;
	FTradeFigures Trade;
	FEconomyExtras Extras;
	bool bBankruptcyAllowed = true;
	FMigrationDay Migration;
	double GarbageExportPerDay = 0.0;
	double TransitFarePerDay = 0.0;
	int32 TransitBuses = 0;
	TArray<FLoan> Loans;
	double TollPerDay = 0.0;
	int32 CurrentMonth = 0;
	int32 CurrentYear = 0;
};
