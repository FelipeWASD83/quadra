#include "Education.h"
#include "LandValue.h"
#include "BuildingSet.h"
#include "Economy.h"
#include "RoadGraph.h"
#include "RoadReach.h"
#include "Async/ParallelFor.h"
#include "Services.h"
#include "ZoneGrid.h"

namespace
{
	bool IsHousing(const FCityData& Data, const FBuilding& B)
	{
		return !B.IsPublic() && !B.bAbandoned && Data.Buildings.Types.IsValidIndex(B.Type) && Data.Buildings.Types[B.Type].Households > 0;
	}

	int32 CapacityOf(const FCityData& Data, const FBuilding& B)
	{
		return FMath::FloorToInt32(Data.Buildings.Types[B.Type].Households * Data.Economy.PeoplePerHousehold);
	}

	/** Etapa que a escola ensina: o nível dela; a universidade ensina superior e pós. */
	bool Teaches(int32 SchoolLevel, int32 Stage)
	{
		return SchoolLevel == Stage || (SchoolLevel == 4 && Stage == 3);
	}

	/** Um aluno candidato perto de uma escola: distância pela rede, prédio, escola. */
	struct FSeatOffer
	{
		double Distance;
		int32 Building;
		int32 School;
		bool operator<(const FSeatOffer& O) const
		{
			return Distance != O.Distance ? Distance < O.Distance : (Building != O.Building ? Building < O.Building : School < O.School);
		}
	};
}

void FEducationSystem::Reset()
{
	Cohorts.Reset();
	Enrollment.Reset();
	LotSchools.Reset();
	Stats = FEducationStats();
}

double FEducationSystem::MeanAdultEducation(int32 Building) const
{
	const FCohort* C = Cohorts.Find(Building);
	if (!C || C->AllAdults() <= 0.0)
	{
		return -1.0;
	}
	double Sum = 0.0;
	for (int32 l = 0; l < EducationLevelCount; ++l)
	{
		Sum += C->Adults(l) * l;
	}
	return Sum / C->AllAdults();
}

double FEducationSystem::BracketPointsOf(int32 Building, const int32 (&EduBrackets)[EducationLevelCount]) const
{
	const FCohort* C = Cohorts.Find(Building);
	if (!C || C->AllAdults() <= 0.0)
	{
		return EduBrackets[2];
	}
	double Sum = 0.0;
	for (int32 l = 0; l < EducationLevelCount; ++l)
	{
		Sum += C->Adults(l) * EduBrackets[l];
	}
	return Sum / C->AllAdults();
}

double FEducationSystem::SalaryFactorOf(int32 Building, const FCityData& Data) const
{
	const FCohort* C = Cohorts.Find(Building);
	if (!C || C->AllAdults() <= 0.0)
	{
		return 1.0;
	}
	double Sum = 0.0;
	for (int32 l = 0; l < EducationLevelCount; ++l)
	{
		Sum += C->Adults(l) * Data.Education.Salary[l];
	}
	// Relativo ao fundamental: a cidade que começa com gente de fundamental rende o que rendia antes do M17.
	return Sum / C->AllAdults() / FMath::Max(0.01, Data.Education.Salary[1]);
}

void FEducationSystem::ArrivalShares(const FCityData& Data, const FCityStats* CityStats, double (&Out)[CitizenClassCount][EducationLevelCount]) const
{
	const FEducationConfig& E = Data.Education;
	double Open[EducationLevelCount] = {};
	double OpenSum = 0.0;
	if (CityStats)
	{
		// Só vaga que pede estudo atrai gente daquele nível (vaga que aceita qualquer um não puxa ninguém sem estudo).
		for (int32 l = 1; l < EducationLevelCount; ++l)
		{
			Open[l] = static_cast<double>(FMath::Max<int64>(0, CityStats->FreeJobsByLevel[l]));
			OpenSum += Open[l];
		}
	}
	for (int32 c = 0; c < CitizenClassCount; ++c)
	{
		double Sum = 0.0;
		for (int32 l = 0; l < EducationLevelCount; ++l)
		{
			Sum += E.ArrivalEducation[c][l];
		}
		for (int32 l = 0; l < EducationLevelCount; ++l)
		{
			const double Base = Sum > 0.0 ? E.ArrivalEducation[c][l] / Sum : (l == 2 ? 1.0 : 0.0);
			// Vaga aberta de um nível atrai gente dele: quem procura emprego vem para onde tem.
			Out[c][l] = OpenSum > 0.0 ? (1.0 - E.ArrivalPullToJobs) * Base + E.ArrivalPullToJobs * Open[l] / OpenSum : Base;
		}
	}
}

void FEducationSystem::Sync(const FBuildingSet& Buildings, const FCityData& Data, const FCityStats* CityStats)
{
	const FEducationConfig& E = Data.Education;
	double Shares[CitizenClassCount][EducationLevelCount];
	ArrivalShares(Data, CityStats, Shares);
	double AgeSum = 0.0;
	for (const double A : E.ArrivalAges)
	{
		AgeSum += A;
	}
	TSet<int32> Seen;
	Buildings.ForEach([&](int32 Index, const FBuilding& B)
	{
		if (!IsHousing(Data, B))
		{
			return;
		}
		Seen.Add(Index);
		FCohort& C = Cohorts.FindOrAdd(Index);
		const double Total = C.Total();
		const double Want = B.Occupants;
		if (Want <= 0.0)
		{
			C = FCohort();
			return;
		}
		// Os moradores são inteiros e a coorte é fração (o dia de vida mexe em décimos): só acerta o que passa do arredondamento.
		if (Want > Total + 0.5)
		{
			const double Arriving = Want - Total;
			const double* Edu = Shares[FMath::Clamp(B.Class, 0, CitizenClassCount - 1)];
			for (int32 b = 0; b < AgeBandCount; ++b)
			{
				const double InBand = Arriving * (AgeSum > 0.0 ? E.ArrivalAges[b] / AgeSum : 1.0 / AgeBandCount);
				if (b <= 1)
				{
					// Criança chega sem estudo concluído.
					C.N[b][0] += InBand;
				}
				else if (b == 2)
				{
					C.N[b][0] += InBand * (Edu[0] / FMath::Max(1e-9, Edu[0] + Edu[1] + Edu[2] + Edu[3] + Edu[4]));
					C.N[b][1] += InBand * (1.0 - Edu[0] / FMath::Max(1e-9, Edu[0] + Edu[1] + Edu[2] + Edu[3] + Edu[4]));
				}
				else
				{
					for (int32 l = 0; l < EducationLevelCount; ++l)
					{
						C.N[b][l] += InBand * Edu[l];
					}
				}
			}
		}
		else if (Want < Total - 0.5)
		{
			C.Scale(Want / Total);
		}
	});
	for (auto It = Cohorts.CreateIterator(); It; ++It)
	{
		if (!Seen.Contains(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = Enrollment.CreateIterator(); It; ++It)
	{
		if (!Seen.Contains(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
}

void FEducationSystem::CommitOccupants(FBuildingSet& Buildings, const FCityData& Data, int32 Building, FCohort& Cohort)
{
	Buildings.SetOccupants(Building, FMath::RoundToInt32(Cohort.Total()));
}

void FEducationSystem::Live(FBuildingSet& Buildings, const FCityData& Data)
{
	const FEducationConfig& E = Data.Education;
	const double Dpy = FMath::Max(1.0, E.DaysPerYear);
	double Deaths = 0.0;
	for (TPair<int32, FCohort>& Pair : Cohorts)
	{
		if (!Buildings.IsAlive(Pair.Key))
		{
			continue;
		}
		FCohort& C = Pair.Value;
		// Morte, por faixa; a doença do lugar (ciclo 8) soma.
		const double SickFactor = Land ? 1.0 + Data.LandValue.SickDeaths * Land->SickAt(Buildings.Get(Pair.Key).Center) : 1.0;
		for (int32 b = 0; b < AgeBandCount; ++b)
		{
			for (int32 l = 0; l < EducationLevelCount; ++l)
			{
				const double D = C.N[b][l] * E.DeathsPerYear[b] * SickFactor / Dpy;
				C.N[b][l] -= D;
				Deaths += D;
			}
		}
		// Envelhecer: uma fração de cada faixa passa para a de cima (de cima para baixo, para ninguém pular duas).
		for (int32 b = AgeBandCount - 2; b >= 0; --b)
		{
			for (int32 l = 0; l < EducationLevelCount; ++l)
			{
				const double Move = C.N[b][l] / (E.BandYears[b] * Dpy);
				C.N[b][l] -= Move;
				C.N[b + 1][l] += Move;
			}
		}
		// Nascer: dos adultos, até a casa encher.
		double Adults = 0.0;
		for (int32 l = 0; l < EducationLevelCount; ++l)
		{
			Adults += C.Adults(l);
		}
		const double Room = FMath::Max(0.0, CapacityOf(Data, Buildings.Get(Pair.Key)) - C.Total());
		const double Births = FMath::Min(Room, Adults * E.BirthsPerAdultYear / Dpy);
		C.N[0][0] += Births;
		Stats.BornToday += Births;
		CommitOccupants(Buildings, Data, Pair.Key, C);
	}
	Stats.DiedToday = Deaths;
	// Quem morre vai para o cemitério com lugar, do mais vazio para o mais cheio; sem lugar, a cidade fica triste.
	double Left = Deaths;
	Stats.Graves = 0.0;
	Stats.Buried = 0.0;
	TArray<int32> Cemeteries;
	Buildings.ForEach([&](int32 Index, const FBuilding& B)
	{
		if (B.IsPublic() && !B.bAbandoned && Data.Services.Types[B.PublicType].Service == EServiceKind::Cemetery)
		{
			Cemeteries.Add(Index);
		}
	});
	for (const int32 Index : Cemeteries)
	{
		const FBuilding& B = Buildings.Get(Index);
		const double Room = FMath::Max(0.0, Data.Services.Types[B.PublicType].Capacity - B.Stored);
		const double Put = FMath::Min(Room, Left);
		Buildings.SetStored(Index, B.Stored + Put);
		Left -= Put;
		Stats.Graves += Data.Services.Types[B.PublicType].Capacity;
		Stats.Buried += Buildings.Get(Index).Stored;
	}
	Stats.bCemeteryFull = Left > 1e-6;
}

double FEducationSystem::StudyChance(int32 Level, const FCityData& Data, const FCityStats& CityStats, const int32 (&EduBrackets)[EducationLevelCount], int32 HousingTax,
	double PrivateShare)
{
	const FEducationConfig& E = Data.Education;
	const int32 Next = FMath::Clamp(Level, 1, EducationLevelCount - 1);
	const int32 Now = Next - 1;
	auto Tax = [&](int32 L) { return FMath::Clamp((HousingTax + EduBrackets[L]) / 100.0, 0.0, 0.95); };
	auto Employment = [&](int32 L)
	{
		return CityStats.WorkforceByLevel[L] > 0 ? static_cast<double>(CityStats.EmployedByLevel[L]) / CityStats.WorkforceByLevel[L] : 0.8;
	};
	const double Gain = E.Salary[Next] * (1.0 - Tax(Next)) * Employment(Next) - E.Salary[Now] * (1.0 - Tax(Now)) * Employment(Now);
	const double Earning = E.Salary[Now] * (1.0 - Tax(Now)) * Employment(Now);
	const double Cost = PrivateShare * E.Tuition[Next - 1] * E.Salary[Now] + Earning * E.StageYears[Now] / FMath::Max(1.0, E.HorizonYears);
	const double X = E.DecisionK * (Gain - Cost) / FMath::Max(0.01, E.Salary[Now]);
	return 1.0 / (1.0 + FMath::Exp(-X));
}

void FEducationSystem::Enroll(FBuildingSet& Buildings, const FZoneGrid& Zones, const FRoadGraph& Roads, const FCityData& Data)
{
	// Quem quer estudar em cada prédio, por etapa.
	TMap<int32, TStaticArray<double, SchoolStageCount>> Wanting;
	for (int32 s = 0; s < SchoolStageCount; ++s)
	{
		Stats.Wanting[s] = Stats.Enrolled[s] = Stats.EnrolledPrivate[s] = Stats.Seats[s] = Stats.PrivateSeats[s] = 0.0;
	}
	for (const TPair<int32, FCohort>& Pair : Cohorts)
	{
		const FCohort& C = Pair.Value;
		TStaticArray<double, SchoolStageCount> W;
		W[0] = C.N[1][0];
		W[1] = C.N[2][1] * Stats.Chance[1];
		W[2] = C.N[3][2] * Stats.Chance[2];
		W[3] = (C.N[3][3] + C.N[4][3] * 0.1) * Stats.Chance[3];
		for (int32 s = 0; s < SchoolStageCount; ++s)
		{
			Stats.Wanting[s] += W[s];
		}
		Wanting.Add(Pair.Key, W);
	}
	Enrollment.Reset();
	int32 CellSlots = 0;
	Zones.ForEachCell([&CellSlots](int32 Cell, const FZoneCell&) { CellSlots = FMath::Max(CellSlots, Cell + 1); });
	LotSchools.Init(0, CellSlots);

	struct FSchool
	{
		int32 Building;
		int32 Level;
		bool bPrivate;
		double Remaining;
		FRoadEdgeId Edge;
		FVector2D Center;
		double RadiusM;
	};
	TArray<FSchool> Schools;
	Buildings.ForEach([&](int32 Index, const FBuilding& B)
	{
		if (!B.IsPublic() || B.bAbandoned)
		{
			return;
		}
		const FPublicBuildingType& T = Data.Services.Types[B.PublicType];
		if (T.Service != EServiceKind::Education || T.SchoolLevel <= 0)
		{
			return;
		}
		const FRoadEdgeId Edge = FCityServices::AccessEdgeOf(B, Zones);
		if (!Edge.IsSet() || !Roads.IsAlive(Edge))
		{
			return;
		}
		// Verba (ciclo 5): só a escola pública; a privada vive da mensalidade.
		const double Share = T.bPrivateSchool || !FundingFrom ? 1.0 : FundingFrom->FundingShare(EServiceKind::Education);
		Schools.Add({ Index, T.SchoolLevel, T.bPrivateSchool, T.Capacity * Share, Edge, B.Center, T.RadiusM * FEconomyExtras::ReachShare(Share) });
		// A vaga da universidade serve o superior e o pós: conta nas duas etapas.
		for (int32 s = 1; s <= SchoolStageCount; ++s)
		{
			if (Teaches(T.SchoolLevel, s))
			{
				(T.bPrivateSchool ? Stats.PrivateSeats : Stats.Seats)[s - 1] += T.Capacity;
			}
		}
	});
	if (Schools.Num() == 0)
	{
		return;
	}
	// Distância pela rede de cada escola a cada prédio com aluno e a cada célula de zona (o mapa). The walk is never shorter
	// than the straight line, so who is outside the circle is skipped first; each school is measured on its own, and the
	// offers are sorted below, so the order of the threads does not matter.
	const int32 NodeSlots = RoadReach::NodeSlots(Roads);
	struct FStudentPlace
	{
		int32 Building;
		TStaticArray<double, SchoolStageCount> Wants;
		RoadReach::FAccess Access;
	};
	TArray<FStudentPlace> Places;
	Places.Reserve(Wanting.Num());
	for (const TPair<int32, TStaticArray<double, SchoolStageCount>>& Pair : Wanting)
	{
		const FBuilding& B = Buildings.Get(Pair.Key);
		const FRoadEdgeId Edge = FCityServices::AccessEdgeOf(B, Zones);
		if (Edge.IsSet())
		{
			Places.Add({ Pair.Key, Pair.Value, RoadReach::AccessOf(Roads, Edge, B.Center) });
		}
	}
	TArray<TPair<int32, RoadReach::FAccess>> Lots;
	Lots.Reserve(CellSlots);
	Zones.ForEachCell([&](int32 Cell, const FZoneCell& Lot)
	{
		if (Roads.IsAlive(Lot.Edge))
		{
			Lots.Add({ Cell, RoadReach::AccessOf(Roads, Lot.Edge, Lot.Center) });
		}
	});
	struct FSchoolReach
	{
		TArray<TPair<double, int32>> Students;
		TArray<int32> Lots;
	};
	TArray<FSchoolReach> Reached;
	Reached.SetNum(Schools.Num());
	ParallelFor(Schools.Num(), [&](int32 i)
	{
		const FSchool& School = Schools[i];
		const double CircleSq = FMath::Square(School.RadiusM + 1.0);
		TArray<double> NodeDistance;
		RoadReach::NodeDistances(Roads, School.Edge, School.Center, NodeSlots, NodeDistance, School.RadiusM);
		auto DistanceIn = [&](const RoadReach::FAccess& To)
		{
			return FVector2D::DistSquared(To.Center, School.Center) > CircleSq ? TNumericLimits<double>::Max()
				: RoadReach::DistanceTo(NodeDistance, School.Edge, School.Center, To);
		};
		for (int32 p = 0; p < Places.Num(); ++p)
		{
			const double D = DistanceIn(Places[p].Access);
			if (D <= School.RadiusM)
			{
				Reached[i].Students.Add({ D, p });
			}
		}
		for (const TPair<int32, RoadReach::FAccess>& Lot : Lots)
		{
			if (DistanceIn(Lot.Value) <= School.RadiusM)
			{
				Reached[i].Lots.Add(Lot.Key);
			}
		}
	}, EParallelForFlags::Unbalanced);
	TArray<TArray<FSeatOffer>> Offers;
	Offers.SetNum(SchoolStageCount);
	for (int32 i = 0; i < Schools.Num(); ++i)
	{
		uint8 Bits = 0;
		for (int32 s = 1; s <= SchoolStageCount; ++s)
		{
			if (!Teaches(Schools[i].Level, s))
			{
				continue;
			}
			Bits |= static_cast<uint8>(1u << (s - 1));
			for (const TPair<double, int32>& Student : Reached[i].Students)
			{
				if (Places[Student.Value].Wants[s - 1] > 0.0)
				{
					Offers[s - 1].Add({ Student.Key, Places[Student.Value].Building, i });
				}
			}
		}
		for (const int32 Cell : Reached[i].Lots)
		{
			LotSchools[Cell] |= Bits;
		}
	}
	// Pós primeiro (só a universidade ensina, e a vaga dela também serve o superior); depois o superior, o médio e o fundamental.
	// Escola pública primeiro; a privada fica com quem sobrou e pode pagar (classe da casa).
	for (const int32 Stage : { 4, 3, 2, 1 })
	{
		TArray<FSeatOffer>& List = Offers[Stage - 1];
		List.Sort();
		for (const bool bPrivatePass : { false, true })
		{
			for (const FSeatOffer& Offer : List)
			{
				FSchool& School = Schools[Offer.School];
				if (School.bPrivate != bPrivatePass || School.Remaining <= 0.0)
				{
					continue;
				}
				if (bPrivatePass && Buildings.Get(Offer.Building).Class < Data.Education.PrivateMinClass)
				{
					continue;
				}
				FEnrollment& En = Enrollment.FindOrAdd(Offer.Building);
				const double Left = Wanting[Offer.Building][Stage - 1] - En.Students[Stage - 1];
				const double Take = FMath::Min(Left, School.Remaining);
				if (Take <= 0.0)
				{
					continue;
				}
				En.Students[Stage - 1] += Take;
				En.Private[Stage - 1] += School.bPrivate ? Take : 0.0;
				School.Remaining -= Take;
			}
		}
	}
	Stats.TuitionPerMonth = 0.0;
	for (const TPair<int32, FEnrollment>& Pair : Enrollment)
	{
		for (int32 s = 0; s < SchoolStageCount; ++s)
		{
			Stats.Enrolled[s] += Pair.Value.Students[s];
			Stats.EnrolledPrivate[s] += Pair.Value.Private[s];
			Stats.TuitionPerMonth += Pair.Value.Private[s] * Data.Education.TuitionMoneyPerMonth[s];
		}
	}
}

void FEducationSystem::Graduate(const FCityData& Data)
{
	const FEducationConfig& E = Data.Education;
	const double Dpy = FMath::Max(1.0, E.DaysPerYear);
	for (int32 s = 0; s < SchoolStageCount; ++s)
	{
		Stats.GraduatedToday[s] = 0.0;
	}
	for (const TPair<int32, FEnrollment>& Pair : Enrollment)
	{
		FCohort* C = Cohorts.Find(Pair.Key);
		if (!C)
		{
			continue;
		}
		// Cada etapa: quem estuda nela termina numa fração por dia (1 sobre os dias de estudo) e sobe um nível.
		const int32 Bands[SchoolStageCount] = { 1, 2, 3, 3 };
		for (int32 s = 0; s < SchoolStageCount; ++s)
		{
			const double Rate = 1.0 / (E.StageYears[s] * Dpy);
			double Done = Pair.Value.Students[s] * Rate;
			if (s < 3)
			{
				Done = FMath::Min(Done, C->N[Bands[s]][s]);
				C->N[Bands[s]][s] -= Done;
				C->N[Bands[s]][s + 1] += Done;
			}
			else
			{
				// Pós: das duas faixas adultas, na proporção de quem quis.
				const double Young = C->N[3][3], Old = C->N[4][3] * 0.1;
				const double Sum = Young + Old;
				if (Sum <= 0.0)
				{
					continue;
				}
				Done = FMath::Min(Done, Sum);
				const double FromYoung = Done * Young / Sum, FromOld = Done * Old / Sum;
				C->N[3][3] -= FromYoung;
				C->N[3][4] += FromYoung;
				C->N[4][3] -= FromOld;
				C->N[4][4] += FromOld;
			}
			Stats.GraduatedToday[s] += Done;
			Stats.Graduated[s] += Done;
		}
	}
}

void FEducationSystem::BrainDrain(FBuildingSet& Buildings, const FCityData& Data, const FCityStats& CityStats)
{
	// Superior e pós sem vaga do nível: uma parte vai embora a cada dia, na proporção do desemprego do nível.
	double Rate[EducationLevelCount] = {};
	for (int32 l = 3; l < EducationLevelCount; ++l)
	{
		const int64 Workforce = CityStats.WorkforceByLevel[l];
		const double Unemployment = Workforce > 0 ? static_cast<double>(Workforce - CityStats.EmployedByLevel[l]) / Workforce : 0.0;
		Rate[l] = Data.Education.EmigratePerDay * FMath::Clamp(Unemployment, 0.0, 1.0);
	}
	Stats.EmigratedToday = 0.0;
	if (Rate[3] <= 0.0 && Rate[4] <= 0.0)
	{
		return;
	}
	for (TPair<int32, FCohort>& Pair : Cohorts)
	{
		FCohort& C = Pair.Value;
		double Out = 0.0;
		for (int32 l = 3; l < EducationLevelCount; ++l)
		{
			for (int32 b = FirstAdultBand; b <= LastAdultBand; ++b)
			{
				const double Leaving = C.N[b][l] * Rate[l];
				C.N[b][l] -= Leaving;
				Out += Leaving;
			}
		}
		if (Out > 0.0)
		{
			Stats.EmigratedToday += Out;
			CommitOccupants(Buildings, Data, Pair.Key, C);
		}
	}
	Stats.Emigrated += Stats.EmigratedToday;
}

int32 FEducationSystem::OpenPrivateSchool(FBuildingSet& Buildings, FZoneGrid& Zones, const FCityData& Data, const FVector2D& Near, int32 Stage)
{
	// O tipo privado da etapa (o superior vem da faculdade privada).
	const int32 Level = FMath::Clamp(Stage, 1, SchoolStageCount);
	const int32 Type = Data.Services.Types.IndexOfByPredicate([Level](const FPublicBuildingType& T) { return T.bPrivateSchool && T.SchoolLevel == Level; });
	if (Type == INDEX_NONE)
	{
		return INDEX_NONE;
	}
	// A célula livre de comércio ou moradia mais perto que comporta o prédio.
	TArray<TPair<double, int32>> Candidates;
	Zones.ForEachCell([&](int32 Cell, const FZoneCell& Lot)
	{
		const double D = FVector2D::DistSquared(Lot.Center, Near);
		if (Lot.Building != INDEX_NONE || !Data.Zones.Types.IsValidIndex(Lot.Zone) || D > FMath::Square(Data.Education.PrivateRadiusM))
		{
			return;
		}
		const EZoneRole Role = Data.Zones.Types[Lot.Zone].Role;
		if (Role == EZoneRole::Commerce || Role == EZoneRole::Housing)
		{
			Candidates.Add({ D, Cell });
		}
	});
	Candidates.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value; });
	const FPublicBuildingType& T = Data.Services.Types[Type];
	for (const TPair<double, int32>& Candidate : Candidates)
	{
		FText Reason;
		const TArray<int32> Footprint = FBuildingSet::FindFootprint(Zones, Candidate.Value, T.WidthCells, T.DepthCells, Reason);
		if (Footprint.Num() > 0)
		{
			++Stats.PrivateSchoolsOpened;
			return Buildings.AddPublic(Zones, Data, Type, Footprint);
		}
	}
	return INDEX_NONE;
}

void FEducationSystem::MaybeOpenPrivate(FBuildingSet& Buildings, FZoneGrid& Zones, const FCityData& Data, int64 DayIndex)
{
	const FEducationConfig& E = Data.Education;
	if (E.PrivateEveryDays <= 0 || DayIndex % E.PrivateEveryDays != 0)
	{
		return;
	}
	// Por etapa: o prédio com mais gente sem vaga que pode pagar; se a vizinhança dele soma o bastante, nasce uma privada ali.
	for (int32 Stage = 1; Stage <= SchoolStageCount; ++Stage)
	{
		TArray<TPair<int32, double>> Unserved;
		for (const TPair<int32, FCohort>& Pair : Cohorts)
		{
			const FBuilding& B = Buildings.Get(Pair.Key);
			if (B.Class < E.PrivateMinClass)
			{
				continue;
			}
			const FCohort& C = Pair.Value;
			const double Want = Stage == 1 ? C.N[1][0] : Stage == 2 ? C.N[2][1] * Stats.Chance[1] : Stage == 3 ? C.N[3][2] * Stats.Chance[2] : (C.N[3][3] + C.N[4][3] * 0.1) * Stats.Chance[3];
			const FEnrollment* En = Enrollment.Find(Pair.Key);
			const double Without = Want - (En ? En->Students[Stage - 1] : 0.0);
			if (Without > 0.5)
			{
				Unserved.Add({ Pair.Key, Without });
			}
		}
		if (Unserved.Num() == 0)
		{
			continue;
		}
		Unserved.Sort([](const TPair<int32, double>& A, const TPair<int32, double>& B) { return A.Value != B.Value ? A.Value > B.Value : A.Key < B.Key; });
		const FVector2D Center = Buildings.Get(Unserved[0].Key).Center;
		double Around = 0.0;
		for (const TPair<int32, double>& U : Unserved)
		{
			Around += FVector2D::DistSquared(Buildings.Get(U.Key).Center, Center) <= FMath::Square(E.PrivateRadiusM) ? U.Value : 0.0;
		}
		if (Around >= E.PrivateMinUnserved)
		{
			OpenPrivateSchool(Buildings, Zones, Data, Center, Stage);
		}
	}
}

void FEducationSystem::Tally()
{
	for (int32 l = 0; l < EducationLevelCount; ++l)
	{
		Stats.People[l] = Stats.Adults[l] = 0.0;
	}
	for (int32 b = 0; b < AgeBandCount; ++b)
	{
		Stats.PeopleByBand[b] = 0.0;
	}
	for (const TPair<int32, FCohort>& Pair : Cohorts)
	{
		for (int32 b = 0; b < AgeBandCount; ++b)
		{
			for (int32 l = 0; l < EducationLevelCount; ++l)
			{
				Stats.People[l] += Pair.Value.N[b][l];
				Stats.PeopleByBand[b] += Pair.Value.N[b][l];
			}
		}
		for (int32 l = 0; l < EducationLevelCount; ++l)
		{
			Stats.Adults[l] += Pair.Value.Adults(l);
		}
	}
}

void FEducationSystem::DailyUpdate(FBuildingSet& Buildings, FZoneGrid& Zones, const FRoadGraph& Roads, const FCityData& Data, const FCityStats& CityStats,
	const FEconomyExtras& Extras, int32 HousingTax, int64 DayIndex)
{
	Stats.BornToday = 0.0;
	Sync(Buildings, Data, &CityStats);
	Live(Buildings, Data);
	Stats.Born += Stats.BornToday;
	Stats.Died += Stats.DiedToday;
	// A decisão de seguir estudando, com os impostos e o emprego de hoje (a privada pesa pela parte dela nas vagas de ontem).
	for (int32 Level = 2; Level <= SchoolStageCount; ++Level)
	{
		const double PrivateShare = Stats.Enrolled[Level - 1] > 0.0 ? Stats.EnrolledPrivate[Level - 1] / Stats.Enrolled[Level - 1] : 0.0;
		Stats.Chance[Level - 1] = StudyChance(Level, Data, CityStats, Extras.EduBrackets, HousingTax, PrivateShare);
	}
	Stats.Chance[0] = 1.0;
	Enroll(Buildings, Zones, Roads, Data);
	Graduate(Data);
	BrainDrain(Buildings, Data, CityStats);
	MaybeOpenPrivate(Buildings, Zones, Data, DayIndex);
	Tally();
}

void FEducationSystem::SetCohort(FBuildingSet& Buildings, const FCityData& Data, int32 Building, int32 Band, int32 Level, double People)
{
	if (!Buildings.IsAlive(Building) || Band < 0 || Band >= AgeBandCount || Level < 0 || Level >= EducationLevelCount)
	{
		return;
	}
	FCohort& C = Cohorts.FindOrAdd(Building);
	C.N[Band][Level] = FMath::Max(0.0, People);
	CommitOccupants(Buildings, Data, Building, C);
	Tally();
}

TArray<FString> FEducationSystem::Validate(const FBuildingSet& Buildings) const
{
	TArray<FString> Problems;
	for (const TPair<int32, FCohort>& Pair : Cohorts)
	{
		if (!Buildings.IsAlive(Pair.Key))
		{
			Problems.Add(FString::Printf(TEXT("coorte do prédio %d, que não existe"), Pair.Key));
			continue;
		}
		const double Total = Pair.Value.Total();
		if (FMath::Abs(Total - Buildings.Get(Pair.Key).Occupants) > 1.0)
		{
			Problems.Add(FString::Printf(TEXT("prédio %d: coorte soma %.2f, moram %d"), Pair.Key, Total, Buildings.Get(Pair.Key).Occupants));
		}
		for (int32 b = 0; b < AgeBandCount; ++b)
		{
			for (int32 l = 0; l < EducationLevelCount; ++l)
			{
				if (Pair.Value.N[b][l] < -1e-6)
				{
					Problems.Add(FString::Printf(TEXT("prédio %d: faixa %d nível %d negativo"), Pair.Key, b, l));
				}
			}
		}
	}
	return Problems;
}

void FEducationSystem::SerializeSave(FArchive& Ar, int32 Version)
{
	Ar << Cohorts << Enrollment << LotSchools << Stats;
}
