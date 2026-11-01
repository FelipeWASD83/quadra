#pragma once

#include "CoreMinimal.h"
#include "CityData.h"

class FBuildingSet;
class FZoneGrid;
class FRoadGraph;
struct FCityStats;
struct FEconomyExtras;

/** Quantos moradores de um prédio há em cada faixa de idade e nível de educação (M17). Em fração: a soma é Occupants. */
struct FCohort
{
	double N[AgeBandCount][EducationLevelCount] = {};

	double Total() const
	{
		double Sum = 0.0;
		for (int32 b = 0; b < AgeBandCount; ++b)
		{
			for (int32 l = 0; l < EducationLevelCount; ++l)
			{
				Sum += N[b][l];
			}
		}
		return Sum;
	}
	double Adults(int32 Level) const { return N[FirstAdultBand][Level] + N[LastAdultBand][Level]; }
	double AllAdults() const
	{
		double Sum = 0.0;
		for (int32 l = 0; l < EducationLevelCount; ++l)
		{
			Sum += Adults(l);
		}
		return Sum;
	}
	void Scale(double Factor)
	{
		for (int32 b = 0; b < AgeBandCount; ++b)
		{
			for (int32 l = 0; l < EducationLevelCount; ++l)
			{
				N[b][l] *= Factor;
			}
		}
	}
	friend FArchive& operator<<(FArchive& Ar, FCohort& C)
	{
		for (int32 b = 0; b < AgeBandCount; ++b)
		{
			for (int32 l = 0; l < EducationLevelCount; ++l)
			{
				Ar << C.N[b][l];
			}
		}
		return Ar;
	}
};

/** Escolas que contam: as quatro etapas (1 fundamental, 2 médio, 3 superior, 4 pós). */
constexpr int32 SchoolStageCount = 4;

/** Quem estuda num prédio, por etapa, e quanto disso está em escola privada. */
struct FEnrollment
{
	double Students[SchoolStageCount] = {};
	double Private[SchoolStageCount] = {};

	friend FArchive& operator<<(FArchive& Ar, FEnrollment& E)
	{
		for (int32 s = 0; s < SchoolStageCount; ++s)
		{
			Ar << E.Students[s] << E.Private[s];
		}
		return Ar;
	}
};

struct FEducationStats
{
	/** Pessoas por nível (todas as idades) e adultos por nível. */
	double People[EducationLevelCount] = {};
	double Adults[EducationLevelCount] = {};
	double PeopleByBand[AgeBandCount] = {};
	/** Por etapa: quem quer estudar, quem estuda (e em privada), vagas públicas e privadas. */
	double Wanting[SchoolStageCount] = {};
	double Enrolled[SchoolStageCount] = {};
	double EnrolledPrivate[SchoolStageCount] = {};
	double Seats[SchoolStageCount] = {};
	double PrivateSeats[SchoolStageCount] = {};
	/** Chance de seguir estudando pela decisão (etapas 2 a 4; a 1 é sempre 1). */
	double Chance[SchoolStageCount] = { 1.0, 1.0, 1.0, 1.0 };
	double BornToday = 0.0;
	double DiedToday = 0.0;
	double EmigratedToday = 0.0;
	double GraduatedToday[SchoolStageCount] = {};
	double Born = 0.0;
	double Died = 0.0;
	double Emigrated = 0.0;
	double Graduated[SchoolStageCount] = {};
	/** Cemitério: lugares, ocupados, e se hoje alguém ficou sem lugar. */
	double Graves = 0.0;
	double Buried = 0.0;
	bool bCemeteryFull = false;
	int32 PrivateSchoolsOpened = 0;
	double TuitionPerMonth = 0.0;

	friend FArchive& operator<<(FArchive& Ar, FEducationStats& S)
	{
		Ar << S.Born << S.Died << S.Emigrated << S.Buried << S.Graves << S.bCemeteryFull << S.PrivateSchoolsOpened << S.TuitionPerMonth;
		Ar << S.BornToday << S.DiedToday << S.EmigratedToday;
		for (int32 s = 0; s < SchoolStageCount; ++s)
		{
			Ar << S.Graduated[s] << S.GraduatedToday[s] << S.Chance[s] << S.Wanting[s] << S.Enrolled[s] << S.EnrolledPrivate[s] << S.Seats[s] << S.PrivateSeats[s];
		}
		for (int32 l = 0; l < EducationLevelCount; ++l)
		{
			Ar << S.People[l] << S.Adults[l];
		}
		for (int32 b = 0; b < AgeBandCount; ++b)
		{
			Ar << S.PeopleByBand[b];
		}
		return Ar;
	}
};

/**
 * Idade e educação da população (DESIGN.md, seção 27). Cada prédio de moradia
 * tem uma coorte que soma os moradores dele; a economia continua dona de
 * quantos moram (migração), e aqui se decide quem são: quem chega, nasce,
 * envelhece, morre, estuda, se forma e vai embora por falta de vaga.
 */
class QUADRASIM_API FEducationSystem
{
public:
	void Reset();
	static bool IsEnabled(const FCityData& Data) { return Data.Education.bEnabled; }
	/** Ciclo 5: a verba das escolas públicas (da economia); nulo é 100%. A privada não depende dela. */
	void SetFunding(const struct FEconomyExtras* InExtras) { FundingFrom = InExtras; }
	/** Ciclo 8: a grade com a doença de cada célula (a morte sobe com ela); nulo é ninguém doente. */
	void SetLand(const class FLandValueGrid* InLand) { Land = InLand; }

	/**
	 * O dia: acerta as coortes com os moradores (quem chegou ou saiu na migração), vida (nascer, envelhecer,
	 * morrer), matrícula pela rede, formatura, fuga de cérebros e escola privada. Muda os moradores dos
	 * prédios (nascimento, morte, emigração) e o que o cemitério guarda.
	 */
	void DailyUpdate(FBuildingSet& Buildings, FZoneGrid& Zones, const FRoadGraph& Roads, const FCityData& Data, const FCityStats& Stats,
		const FEconomyExtras& Extras, int32 HousingTax, int64 DayIndex);
	/** Só acerta as coortes com os moradores, sem passar o dia (depois da carga e para a economia ver o certo). */
	void Sync(const FBuildingSet& Buildings, const FCityData& Data, const FCityStats* Stats);

	const FCohort* Find(int32 Building) const { return Cohorts.Find(Building); }
	const FEnrollment* FindEnrollment(int32 Building) const { return Enrollment.Find(Building); }
	const FEducationStats& GetStats() const { return Stats; }
	/** Nível médio (0 a 4) dos adultos do prédio; -1 sem coorte. */
	double MeanAdultEducation(int32 Building) const;
	/** Pontos de imposto pela educação dos adultos da casa (média das faixas por nível). */
	double BracketPointsOf(int32 Building, const int32 (&EduBrackets)[EducationLevelCount]) const;
	/** Salário relativo médio dos adultos da casa (1 = todo mundo com fundamental). */
	double SalaryFactorOf(int32 Building, const FCityData& Data) const;
	/** Etapas com escola ao alcance de cada célula de zona (bit da etapa - 1), do último dia. */
	uint8 SchoolsAtLot(int32 Cell) const { return LotSchools.IsValidIndex(Cell) ? LotSchools[Cell] : 0; }
	/** Chance de seguir estudando para o nível Level (2 a 4) com estes impostos: a decisão do DESIGN.md. */
	static double StudyChance(int32 Level, const FCityData& Data, const FCityStats& Stats, const int32 (&EduBrackets)[EducationLevelCount], int32 HousingTax,
		double PrivateShare);

	/** Console e testes: põe N pessoas da faixa e do nível no prédio (os moradores do prédio acompanham). */
	void SetCohort(FBuildingSet& Buildings, const FCityData& Data, int32 Building, int32 Band, int32 Level, double People);
	/** Escola privada nova perto do ponto, na etapa (1 a 4); INDEX_NONE se não coube. */
	int32 OpenPrivateSchool(FBuildingSet& Buildings, FZoneGrid& Zones, const FCityData& Data, const FVector2D& Near, int32 Stage);

	TArray<FString> Validate(const FBuildingSet& Buildings) const;
	void SerializeSave(FArchive& Ar, int32 Version = 1);

private:
	const struct FEconomyExtras* FundingFrom = nullptr;
	const class FLandValueGrid* Land = nullptr;
	/** Distribuição de educação de quem chega, por classe, puxada para o nível com vaga aberta. */
	void ArrivalShares(const FCityData& Data, const FCityStats* Stats, double (&Out)[CitizenClassCount][EducationLevelCount]) const;
	void Live(FBuildingSet& Buildings, const FCityData& Data);
	void Enroll(FBuildingSet& Buildings, const FZoneGrid& Zones, const FRoadGraph& Roads, const FCityData& Data);
	void Graduate(const FCityData& Data);
	void BrainDrain(FBuildingSet& Buildings, const FCityData& Data, const FCityStats& Stats);
	void MaybeOpenPrivate(FBuildingSet& Buildings, FZoneGrid& Zones, const FCityData& Data, int64 DayIndex);
	void Tally();
	/** Os moradores do prédio passam a ser o total da coorte (arredondado) e a coorte acompanha o arredondamento. */
	void CommitOccupants(FBuildingSet& Buildings, const FCityData& Data, int32 Building, FCohort& Cohort);

	TMap<int32, FCohort> Cohorts;
	TMap<int32, FEnrollment> Enrollment;
	TArray<uint8> LotSchools;
	FEducationStats Stats;
};
