#include "Transit.h"
#include "BuildingSet.h"
#include "RoadGeometry.h"
#include "Services.h"
#include "Traffic.h"
#include "ZoneGrid.h"

namespace
{
	/** O ônibus não anda em linha reta entre os pontos: as ruas fazem a volta. */
	constexpr double BusDetour = 1.3;

	/** Distância somada em linha reta desde o primeiro ponto, ponto a ponto. */
	void CumulativeM(const TArray<FBusStop>& Stops, const FBusLine& Line, TArray<double>& Out)
	{
		Out.Reset(Line.Stops.Num());
		double Sum = 0.0;
		for (int32 i = 0; i < Line.Stops.Num(); ++i)
		{
			if (i > 0)
			{
				Sum += FVector2D::Distance(Stops[Line.Stops[i - 1]].Point, Stops[Line.Stops[i]].Point);
			}
			Out.Add(Sum);
		}
	}
}

void FTransitSystem::Reset()
{
	Stops.Reset();
	Lines.Reset();
	Buses.Reset();
	Stats = FTransitStats();
	Version = 0;
	SeenRoadVersion = -1;
}

int32 FTransitSystem::AddStop(const FRoadGraph& Roads, FRoadEdgeId Edge, double AlongA, int8 Side)
{
	FBusStop Stop;
	Stop.bAlive = true;
	Stop.Edge = Edge;
	Stop.AlongA = AlongA;
	Stop.Side = Side >= 0 ? 1 : -1;
	Stop.Point = RoadGeometry::PointAt(Roads.GetEdge(Edge).Points, AlongA).Point;
	int32 Index = Stops.IndexOfByPredicate([](const FBusStop& S) { return !S.bAlive; });
	if (Index == INDEX_NONE)
	{
		Index = Stops.Add(Stop);
	}
	else
	{
		Stops[Index] = Stop;
	}
	++Version;
	return Index;
}

int32 FTransitSystem::AddLine(const TArray<int32>& StopIds, int32 Depot, int32 WantedBuses)
{
	FBusLine Line;
	Line.bAlive = true;
	Line.Stops = StopIds;
	Line.Depot = Depot;
	Line.WantedBuses = WantedBuses;
	Line.Waiting.SetNum(StopIds.Num());
	int32 Index = Lines.IndexOfByPredicate([](const FBusLine& L) { return !L.bAlive; });
	// A cor segue a ordem das linhas: a primeira livre que nenhuma viva usa.
	TSet<int32> Used;
	for (const FBusLine& Other : Lines)
	{
		if (Other.bAlive)
		{
			Used.Add(Other.Color);
		}
	}
	while (Used.Contains(Line.Color))
	{
		++Line.Color;
	}
	if (Index == INDEX_NONE)
	{
		Index = Lines.Add(MoveTemp(Line));
	}
	else
	{
		Lines[Index] = MoveTemp(Line);
	}
	++Version;
	return Index;
}

void FTransitSystem::FailRiders(TArray<FBusRiders>& Group, FTrafficSystem& Traffic, const FCityData& Data, FBusLine* Line)
{
	for (const FBusRiders& R : Group)
	{
		Traffic.RecordTrip(static_cast<ETripKind>(R.Kind), false, Data);
		++Stats.GaveUp;
		if (Line)
		{
			Line->LeftBehindToday += R.People;
		}
	}
	Group.Reset();
}

void FTransitSystem::RemoveLine(int32 LineIndex, FTrafficSystem& Traffic, const FCityData& Data)
{
	if (!IsLineAlive(LineIndex))
	{
		return;
	}
	FBusLine& Line = Lines[LineIndex];
	for (TArray<FBusRiders>& Group : Line.Waiting)
	{
		FailRiders(Group, Traffic, Data, &Line);
	}
	for (FBus& Bus : Buses)
	{
		if (Bus.bAlive && Bus.Line == LineIndex)
		{
			FailRiders(Bus.Riders, Traffic, Data, &Line);
			if (Bus.Slot != INDEX_NONE)
			{
				Traffic.RemoveSilently(Bus.Slot);
			}
			Bus = FBus();
		}
	}
	Line = FBusLine();
	++Version;
}

void FTransitSystem::RemoveStop(int32 Stop, FTrafficSystem& Traffic, const FCityData& Data)
{
	if (!IsStopAlive(Stop))
	{
		return;
	}
	for (int32 L = 0; L < Lines.Num(); ++L)
	{
		FBusLine& Line = Lines[L];
		const int32 At = Line.bAlive ? Line.Stops.Find(Stop) : INDEX_NONE;
		if (At == INDEX_NONE)
		{
			continue;
		}
		FailRiders(Line.Waiting[At], Traffic, Data, &Line);
		Line.Stops.RemoveAt(At);
		Line.Waiting.RemoveAt(At);
		if (Line.Stops.Num() < 2)
		{
			RemoveLine(L, Traffic, Data);
		}
		else
		{
			ResetLineBuses(L, Traffic, Data);
		}
	}
	Stops[Stop] = FBusStop();
	++Version;
}

void FTransitSystem::ResetLineBuses(int32 LineIndex, FTrafficSystem& Traffic, const FCityData& Data)
{
	FBusLine& Line = Lines[LineIndex];
	for (FBus& Bus : Buses)
	{
		if (!Bus.bAlive || Bus.Line != LineIndex)
		{
			continue;
		}
		if (Bus.Slot != INDEX_NONE)
		{
			Traffic.RemoveSilently(Bus.Slot);
			Bus.Slot = INDEX_NONE;
		}
		// Quem ia descer num ponto que saiu da linha desiste; os outros seguem.
		for (int32 i = Bus.Riders.Num() - 1; i >= 0; --i)
		{
			if (!Line.Stops.Contains(Bus.Riders[i].ToStop))
			{
				TArray<FBusRiders> Lost = { Bus.Riders[i] };
				Bus.Load -= Bus.Riders[i].People;
				FailRiders(Lost, Traffic, Data, &Line);
				Bus.Riders.RemoveAt(i);
			}
		}
		Bus.Leg = FMath::Clamp(Bus.Leg, 0, Line.Stops.Num() - 1);
		if (!Bus.bAtDepot)
		{
			Bus.bAtStop = true;
			Bus.DwellLeftS = 0.0;
		}
	}
	++Version;
}

int32 FTransitSystem::CountLines() const
{
	int32 Count = 0;
	for (const FBusLine& L : Lines)
	{
		Count += L.bAlive ? 1 : 0;
	}
	return Count;
}

int32 FTransitSystem::CountStops() const
{
	int32 Count = 0;
	for (const FBusStop& S : Stops)
	{
		Count += S.bAlive ? 1 : 0;
	}
	return Count;
}

int32 FTransitSystem::FindStopNear(const FVector2D& Point, double MaxM) const
{
	int32 Best = INDEX_NONE;
	double BestDist = MaxM * MaxM;
	for (int32 i = 0; i < Stops.Num(); ++i)
	{
		const double D = FVector2D::DistSquared(Stops[i].Point, Point);
		if (Stops[i].bAlive && D <= BestDist)
		{
			Best = i;
			BestDist = D;
		}
	}
	return Best;
}

int32 FTransitSystem::CountBuses(int32 Line) const
{
	int32 Count = 0;
	for (const FBus& Bus : Buses)
	{
		Count += Bus.bAlive && Bus.Line == Line ? 1 : 0;
	}
	return Count;
}

int32 FTransitSystem::TotalBuses() const
{
	int32 Count = 0;
	for (const FBus& Bus : Buses)
	{
		Count += Bus.bAlive ? 1 : 0;
	}
	return Count;
}

int32 FTransitSystem::BusesAtDepot(int32 Depot) const
{
	int32 Count = 0;
	for (const FBusLine& Line : Lines)
	{
		Count += Line.bAlive && Line.Depot == Depot ? Line.WantedBuses : 0;
	}
	return Count;
}

double FTransitSystem::WaitingAt(int32 LineIndex) const
{
	double People = 0.0;
	if (IsLineAlive(LineIndex))
	{
		for (const TArray<FBusRiders>& Group : Lines[LineIndex].Waiting)
		{
			for (const FBusRiders& R : Group)
			{
				People += R.People;
			}
		}
	}
	return People;
}

double FTransitSystem::LoopSeconds(int32 LineIndex, const FCityData& Data) const
{
	const FBusLine& Line = Lines[LineIndex];
	TArray<double> Cum;
	CumulativeM(Stops, Line, Cum);
	const double Speed = Data.Traffic.Bus.SpeedKmh / 3.6;
	return Cum.Num() > 0 ? 2.0 * Cum.Last() * BusDetour / Speed + Data.Traffic.Bus.DwellS * LegCount(Line.Stops.Num()) : 0.0;
}

double FTransitSystem::HeadwaySeconds(int32 LineIndex, const FCityData& Data) const
{
	const int32 Running = FMath::Max(1, CountBuses(LineIndex));
	return LoopSeconds(LineIndex, Data) / Running;
}

bool FTransitSystem::ChooseBus(const FVector2D& From, const FVector2D& To, const FCityData& Data, FTransitChoice& Out) const
{
	const FBusConfig& B = Data.Traffic.Bus;
	const double Speed = B.SpeedKmh / 3.6;
	bool bFound = false;
	TArray<double> Cum;
	for (int32 L = 0; L < Lines.Num(); ++L)
	{
		const FBusLine& Line = Lines[L];
		if (!Line.bAlive || CountBuses(L) == 0)
		{
			continue;
		}
		int32 Board = INDEX_NONE, Alight = INDEX_NONE;
		double BoardM = B.WalkToStopM, AlightM = B.WalkToStopM;
		for (int32 i = 0; i < Line.Stops.Num(); ++i)
		{
			const FVector2D& P = Stops[Line.Stops[i]].Point;
			const double DF = FVector2D::Distance(P, From);
			const double DT = FVector2D::Distance(P, To);
			if (DF <= BoardM)
			{
				Board = i;
				BoardM = DF;
			}
			if (DT <= AlightM)
			{
				Alight = i;
				AlightM = DT;
			}
		}
		if (Board == INDEX_NONE || Alight == INDEX_NONE || Board == Alight)
		{
			continue;
		}
		CumulativeM(Stops, Line, Cum);
		const double Walk = (BoardM + AlightM) / Data.Traffic.WalkSpeedMs;
		const double Wait = HeadwaySeconds(L, Data) * 0.5;
		const double Ride = FMath::Abs(Cum[Alight] - Cum[Board]) * BusDetour / Speed + B.DwellS * FMath::Abs(Alight - Board);
		const double Seconds = Walk + Wait + Ride;
		if (!bFound || Seconds < Out.Seconds)
		{
			Out = { L, Board, Alight, Seconds };
			bFound = true;
		}
	}
	return bFound;
}

void FTransitSystem::AddWaiting(const FTransitChoice& Choice, uint8 Kind, double People)
{
	FBusLine& Line = Lines[Choice.Line];
	FBusRiders Group;
	Group.ToStop = Line.Stops[Choice.To];
	Group.Kind = Kind;
	Group.People = People;
	Line.Waiting[Choice.From].Add(Group);
}

int32 FTransitSystem::SpawnBusOnRoad(int32 BusIndex, FRoadEdgeId FromEdge, double FromAlongA, const FBusStop& To, const FRoadGraph& Roads, const FCityData& Data, FTrafficSystem& Traffic)
{
	if (!Roads.IsAlive(FromEdge) || !Roads.IsAlive(To.Edge))
	{
		return INDEX_NONE;
	}
	return Traffic.Spawn(Roads, Data, FromEdge, FromAlongA, To.Edge, To.AlongA, ETripKind::Bus, EVehicleClass::Bus, BusIndex);
}

void FTransitSystem::ArriveAtStop(int32 BusIndex, const FCityData& Data, FTrafficSystem& Traffic)
{
	FBus& Bus = Buses[BusIndex];
	FBusLine& Line = Lines[Bus.Line];
	const int32 At = StopAt(Line.Stops.Num(), Bus.Leg);
	const int32 StopId = Line.Stops[At];
	// Desce quem chegou.
	for (int32 i = Bus.Riders.Num() - 1; i >= 0; --i)
	{
		if (Bus.Riders[i].ToStop == StopId)
		{
			Traffic.RecordTrip(static_cast<ETripKind>(Bus.Riders[i].Kind), true, Data);
			++Stats.Arrived;
			Bus.Load -= Bus.Riders[i].People;
			Bus.Riders.RemoveAt(i);
		}
	}
	Bus.Load = FMath::Max(0.0, Bus.Load);
	// Sobe quem cabe, na ordem de chegada; um grupo pode subir só em parte.
	const double Capacity = Data.Traffic.Bus.Capacity;
	TArray<FBusRiders>& Waiting = Line.Waiting[At];
	while (Waiting.Num() > 0 && Bus.Load < Capacity - 0.01)
	{
		FBusRiders& Group = Waiting[0];
		const double Take = FMath::Min(Group.People, Capacity - Bus.Load);
		FBusRiders Aboard = Group;
		Aboard.People = Take;
		Aboard.WaitedS = 0.0;
		Bus.Riders.Add(Aboard);
		Bus.Load += Take;
		Line.PeopleToday += Take;
		Line.FareToday += Take * Data.Traffic.Bus.Fare;
		Stats.FareTotal += Take * Data.Traffic.Bus.Fare;
		Group.People -= Take;
		if (Group.People <= 0.01)
		{
			++Stats.Boarded;
			Waiting.RemoveAt(0);
		}
	}
	Line.LoadSum += Bus.Load / FMath::Max(1.0, Capacity);
	++Line.LoadSamples;
	Bus.bAtStop = true;
	Bus.DwellLeftS = Data.Traffic.Bus.DwellS;
}

void FTransitSystem::Revalidate(const FRoadGraph& Roads, FTrafficSystem& Traffic, const FCityData& Data)
{
	// Estrada refeita (trecho partido, demolido): o ponto procura o trecho novo onde estava; sem trecho perto, sai.
	for (int32 i = 0; i < Stops.Num(); ++i)
	{
		FBusStop& Stop = Stops[i];
		if (!Stop.bAlive || Roads.IsAlive(Stop.Edge))
		{
			continue;
		}
		double Along = 0.0;
		const FRoadEdgeId Edge = Roads.FindNearestEdge(Stop.Point, 6.0, &Along);
		if (Edge.IsSet())
		{
			Stop.Edge = Edge;
			Stop.AlongA = Along;
			++Version;
		}
		else
		{
			RemoveStop(i, Traffic, Data);
		}
	}
}

void FTransitSystem::Step(double Dt, const FRoadGraph& Roads, const FBuildingSet& Buildings, const FZoneGrid& Zones, const FCityData& Data, FTrafficSystem& Traffic)
{
	if (SeenRoadVersion != Roads.GetVersion())
	{
		Revalidate(Roads, Traffic, Data);
		SeenRoadVersion = Roads.GetVersion();
	}
	// Quem o trânsito tirou da rua: chegou ao ponto, ou desistiu (impasse, estrada sumiu) e segue de lá.
	for (const TPair<int32, bool>& Event : Traffic.TakeBusEvents())
	{
		if (!Buses.IsValidIndex(Event.Key) || !Buses[Event.Key].bAlive)
		{
			continue;
		}
		Buses[Event.Key].Slot = INDEX_NONE;
		if (IsLineAlive(Buses[Event.Key].Line))
		{
			ArriveAtStop(Event.Key, Data, Traffic);
		}
	}
	// Linhas com ônibus de menos ganham um na garagem.
	for (int32 L = 0; L < Lines.Num(); ++L)
	{
		if (!Lines[L].bAlive)
		{
			continue;
		}
		for (int32 Missing = Lines[L].WantedBuses - CountBuses(L); Missing > 0; --Missing)
		{
			FBus Bus;
			Bus.bAlive = true;
			Bus.Line = L;
			int32 Index = Buses.IndexOfByPredicate([](const FBus& B) { return !B.bAlive; });
			if (Index == INDEX_NONE)
			{
				Index = Buses.Add(Bus);
			}
			else
			{
				Buses[Index] = Bus;
			}
		}
	}
	for (int32 i = 0; i < Buses.Num(); ++i)
	{
		FBus& Bus = Buses[i];
		if (!Bus.bAlive || Bus.Slot != INDEX_NONE)
		{
			continue;
		}
		if (!IsLineAlive(Bus.Line))
		{
			Bus = FBus();
			continue;
		}
		FBusLine& Line = Lines[Bus.Line];
		const int32 Count = Line.Stops.Num();
		if (Bus.bAtStop)
		{
			Bus.DwellLeftS -= Dt;
			if (Bus.DwellLeftS > 0.0)
			{
				continue;
			}
			// Ônibus a mais (o jogador tirou): sai de linha no ponto, e quem estava nele desiste.
			if (CountBuses(Bus.Line) > Line.WantedBuses)
			{
				FailRiders(Bus.Riders, Traffic, Data, &Line);
				Bus = FBus();
				continue;
			}
		}
		Bus.RetryS -= Dt;
		if (Bus.RetryS > 0.0)
		{
			continue;
		}
		int32 Slot = INDEX_NONE;
		if (Bus.bAtDepot)
		{
			// Da garagem para o primeiro ponto; sem garagem viva, começa no primeiro ponto.
			const FBuilding* Depot = Buildings.IsAlive(Line.Depot) ? &Buildings.Get(Line.Depot) : nullptr;
			const FRoadEdgeId DepotEdge = Depot ? FCityServices::AccessEdgeOf(*Depot, Zones) : FRoadEdgeId();
			if (!DepotEdge.IsSet() || !Roads.IsAlive(DepotEdge))
			{
				Bus.bAtDepot = false;
				Bus.Leg = 0;
				ArriveAtStop(i, Data, Traffic);
				continue;
			}
			Bus.Leg = 0;
			Slot = SpawnBusOnRoad(i, DepotEdge, RoadGeometry::Closest(Roads.GetEdge(DepotEdge).Points, Depot->Center).Along, Stops[Line.Stops[0]], Roads, Data, Traffic);
			if (Slot != INDEX_NONE)
			{
				Bus.bAtDepot = false;
			}
		}
		else
		{
			const int32 Next = (Bus.Leg + 1) % LegCount(Count);
			const FBusStop& From = Stops[Line.Stops[StopAt(Count, Bus.Leg)]];
			Slot = SpawnBusOnRoad(i, From.Edge, From.AlongA, Stops[Line.Stops[StopAt(Count, Next)]], Roads, Data, Traffic);
			if (Slot != INDEX_NONE)
			{
				Bus.Leg = Next;
				Bus.bAtStop = false;
			}
		}
		Bus.Slot = Slot;
		Bus.RetryS = Slot == INDEX_NONE ? 2.0 : 0.0;
	}
	// Quem espera demais desiste.
	for (FBusLine& Line : Lines)
	{
		if (!Line.bAlive)
		{
			continue;
		}
		for (TArray<FBusRiders>& Group : Line.Waiting)
		{
			for (int32 g = Group.Num() - 1; g >= 0; --g)
			{
				Group[g].WaitedS += Dt;
				if (Group[g].WaitedS > Data.Traffic.Bus.MaxWaitS)
				{
					TArray<FBusRiders> Lost = { Group[g] };
					FailRiders(Lost, Traffic, Data, &Line);
					Group.RemoveAt(g);
				}
			}
		}
	}
}

void FTransitSystem::OnNewDay()
{
	for (FBusLine& Line : Lines)
	{
		if (!Line.bAlive)
		{
			continue;
		}
		Line.PeopleDay = Line.PeopleToday;
		Line.FareDay = Line.FareToday;
		Line.LoadDay = Line.LoadSamples > 0 ? Line.LoadSum / Line.LoadSamples : 0.0;
		Line.LeftBehindDay = Line.LeftBehindToday;
		constexpr double AverageDays = 30.0;
		Line.PeopleAvgDay += (Line.PeopleToday - Line.PeopleAvgDay) / AverageDays;
		Line.FareAvgDay += (Line.FareToday - Line.FareAvgDay) / AverageDays;
		Line.PeopleToday = Line.FareToday = Line.LoadSum = Line.LeftBehindToday = 0.0;
		Line.LoadSamples = 0;
	}
}

double FTransitSystem::GetFarePerDay() const
{
	double Sum = 0.0;
	for (const FBusLine& Line : Lines)
	{
		Sum += Line.bAlive ? Line.FareAvgDay : 0.0;
	}
	return Sum;
}

void FTransitSystem::GetParkedBuses(const FRoadGraph& Roads, const FCityData& Data, TArray<FParkedBus>& Out) const
{
	Out.Reset();
	for (const FBus& Bus : Buses)
	{
		if (!Bus.bAlive || !Bus.bAtStop || Bus.Slot != INDEX_NONE || !IsLineAlive(Bus.Line))
		{
			continue;
		}
		const FBusLine& Line = Lines[Bus.Line];
		const FBusStop& Stop = Stops[Line.Stops[StopAt(Line.Stops.Num(), Bus.Leg)]];
		if (!Roads.IsAlive(Stop.Edge))
		{
			continue;
		}
		const FRoadEdge& E = Roads.GetEdge(Stop.Edge);
		const RoadGeometry::FPolylinePoint P = RoadGeometry::PointAt(E.Points, Stop.AlongA);
		// Parado na faixa da direita de quem vai para o próximo ponto (ida: sentido da linha).
		const int32 Next = StopAt(Line.Stops.Num(), (Bus.Leg + 1) % LegCount(Line.Stops.Num()));
		const FVector2D Toward = Stops[Line.Stops[Next]].Point - Stop.Point;
		const double Dir = FVector2D::DotProduct(Toward, P.Tangent) >= 0.0 ? 1.0 : -1.0;
		const FVector2D Forward = P.Tangent * Dir;
		const FVector2D Right(Forward.Y, -Forward.X);
		const double Half = Data.Roads.Types.IsValidIndex(E.Type) ? Data.Roads.Types[E.Type].WidthM * 0.5 : 4.0;
		Out.Add({ P.Point + Right * FMath::Max(1.5, Half - 1.8), static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Forward.Y, Forward.X))), Line.Color });
	}
}

TArray<FString> FTransitSystem::Validate(const FRoadGraph& Roads) const
{
	TArray<FString> Problems;
	for (int32 L = 0; L < Lines.Num(); ++L)
	{
		const FBusLine& Line = Lines[L];
		if (!Line.bAlive)
		{
			continue;
		}
		if (Line.Stops.Num() < 2 || Line.Waiting.Num() != Line.Stops.Num())
		{
			Problems.Add(FString::Printf(TEXT("linha %d com %d ponto(s) e %d fila(s)"), L, Line.Stops.Num(), Line.Waiting.Num()));
		}
		for (const int32 Stop : Line.Stops)
		{
			if (!IsStopAlive(Stop))
			{
				Problems.Add(FString::Printf(TEXT("linha %d aponta para o ponto %d, que não existe"), L, Stop));
			}
		}
	}
	for (int32 i = 0; i < Stops.Num(); ++i)
	{
		if (Stops[i].bAlive && !Roads.IsAlive(Stops[i].Edge))
		{
			Problems.Add(FString::Printf(TEXT("ponto %d num trecho que não existe"), i));
		}
	}
	for (int32 i = 0; i < Buses.Num(); ++i)
	{
		if (Buses[i].bAlive && !IsLineAlive(Buses[i].Line))
		{
			Problems.Add(FString::Printf(TEXT("ônibus %d de uma linha que não existe"), i));
		}
	}
	return Problems;
}

void FTransitSystem::SerializeSave(FArchive& Ar, int32 SaveVersion)
{
	Ar << Stops << Lines << Buses << Stats << Version;
	if (Ar.IsLoading())
	{
		// O grafo lido já é o dos pontos: nada a refazer.
		SeenRoadVersion = -1;
	}
}
