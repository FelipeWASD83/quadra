#include "LandValue.h"
#include "Wards.h"
#include "BuildingSet.h"
#include "ZoneGrid.h"
#include "Services.h"
#include "QuadraSimLog.h"
#include "Serialization/Archive.h"

void FLandValueGrid::Reset(const FCityData& Data)
{
	CellM = Data.LandValue.GridM;
	const double MapM = Data.General.MapSizeM();
	Size = FMath::Max(1, FMath::CeilToInt32(MapM / CellM));
	// A grade cobre o mapa a partir do canto, centrada no mesmo centro.
	Origin = FVector2D(-Size * CellM * 0.5, -Size * CellM * 0.5);
	const int32 Count = Size * Size;
	Pollution.Init(0.0, Count);
	Noise.Init(0.0, Count);
	IndustryJobs.Init(0, Count);
	CommerceJobs.Init(0, Count);
	Value.Init(Data.LandValue.BaseValue, Count);
	Coverage.Init(0, Count);
	PowerShare.Init(-1.f, Count);
	WaterShare.Init(-1.f, Count);
	LevelUps = 0;
	LevelDowns = 0;
	AreaWait.Reset();
	++Version;
}

void FLandValueGrid::OnDataChanged(const FCityData& Data)
{
	if (Data.LandValue.GridM != CellM || FMath::CeilToInt32(Data.General.MapSizeM() / Data.LandValue.GridM) != Size)
	{
		Reset(Data);
	}
}

int32 FLandValueGrid::CellOf(const FVector2D& PointM) const
{
	const int32 X = FMath::FloorToInt32((PointM.X - Origin.X) / CellM);
	const int32 Y = FMath::FloorToInt32((PointM.Y - Origin.Y) / CellM);
	return X >= 0 && Y >= 0 && X < Size && Y < Size ? CellIndex(X, Y) : INDEX_NONE;
}

FVector2D FLandValueGrid::CellCenter(int32 Cell) const
{
	return Origin + FVector2D((Cell % Size) + 0.5, (Cell / Size) + 0.5) * CellM;
}

double FLandValueGrid::GetMaxPollution() const
{
	double Max = 0.0;
	for (const double P : Pollution)
	{
		Max = FMath::Max(Max, P);
	}
	return Max;
}

void FLandValueGrid::AddPollution(int32 Cell, double Amount)
{
	if (Pollution.IsValidIndex(Cell))
	{
		Pollution[Cell] += Amount;
	}
}

namespace
{
	/** Decai e espalha uma camada da grade (poluição, ruído). */
	void DecaySpreadLayer(TArray<double>& Layer, int32 Size, double Decay, double Spread)
	{
		// Primeiro decai; depois cada célula fica com (1 - s) do que tem e recebe s vezes a média
		// dos quatro vizinhos. Na borda, vizinho que não existe conta como a própria célula.
		auto CellIndex = [Size](int32 X, int32 Y) { return Y * Size + X; };
		if (Layer.Num() != Size * Size)
		{
			Layer.Init(0.0, Size * Size);
		}
		const double Keep = 1.0 - Decay;
		TArray<double> Decayed = Layer;
		for (double& P : Decayed)
		{
			P *= Keep;
		}
		for (int32 Y = 0; Y < Size; ++Y)
		{
			for (int32 X = 0; X < Size; ++X)
			{
				const double Own = Decayed[CellIndex(X, Y)];
				const double Left = X > 0 ? Decayed[CellIndex(X - 1, Y)] : Own;
				const double Right = X < Size - 1 ? Decayed[CellIndex(X + 1, Y)] : Own;
				const double Down = Y > 0 ? Decayed[CellIndex(X, Y - 1)] : Own;
				const double Up = Y < Size - 1 ? Decayed[CellIndex(X, Y + 1)] : Own;
				Layer[CellIndex(X, Y)] = Own * (1.0 - Spread) + Spread * (Left + Right + Down + Up) * 0.25;
			}
		}
	}
}

void FLandValueGrid::DecayAndSpread(const FCityData& Data)
{
	DecaySpreadLayer(Pollution, Size, Data.LandValue.DecayPerDay, Data.LandValue.SpreadPerDay);
	DecaySpreadLayer(Noise, Size, Data.LandValue.NoiseDecayPerDay, Data.LandValue.NoiseSpreadPerDay);
}

void FLandValueGrid::ResidentsNear(const FVector2D& PointM, double RadiusM, double OutByClass[CitizenClassCount]) const
{
	for (int32 Class = 0; Class < CitizenClassCount; ++Class)
	{
		OutByClass[Class] = 0.0;
	}
	const int32 Center = CellOf(PointM);
	if (Center == INDEX_NONE || Residents.Num() != Size * Size * CitizenClassCount)
	{
		return;
	}
	const int32 Reach = FMath::CeilToInt32(RadiusM / CellM);
	const int32 CX = Center % Size, CY = Center / Size;
	for (int32 Y = FMath::Max(0, CY - Reach); Y <= FMath::Min(Size - 1, CY + Reach); ++Y)
	{
		for (int32 X = FMath::Max(0, CX - Reach); X <= FMath::Min(Size - 1, CX + Reach); ++X)
		{
			if (FVector2D::DistSquared(CellCenter(CellIndex(X, Y)), PointM) > RadiusM * RadiusM)
			{
				continue;
			}
			for (int32 Class = 0; Class < CitizenClassCount; ++Class)
			{
				OutByClass[Class] += Residents[CellIndex(X, Y) * CitizenClassCount + Class];
			}
		}
	}
}

int32 FLandValueGrid::ServiceCount(const FBuilding& Building)
{
	int32 Count = 0;
	for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
	{
		Count += !IsUtility(static_cast<EServiceKind>(Kind)) && Building.HasCoverage(Kind) ? 1 : 0;
	}
	return Count;
}

double FLandValueGrid::LayerAt(EClassLayer Layer, const FVector2D& PointM, const FCityData& Data) const
{
	const FLandValueConfig& L = Data.LandValue;
	const int32 Cell = CellOf(PointM);
	if (Cell == INDEX_NONE)
	{
		return 0.0;
	}
	// Empregos perto: a célula e as oito vizinhas.
	auto Near = [this, Cell](const TArray<int32>& Jobs)
	{
		const int32 CX = Cell % Size, CY = Cell / Size;
		int32 Sum = 0;
		for (int32 Y = FMath::Max(0, CY - 1); Y <= FMath::Min(Size - 1, CY + 1); ++Y)
		{
			for (int32 X = FMath::Max(0, CX - 1); X <= FMath::Min(Size - 1, CX + 1); ++X)
			{
				Sum += Jobs.IsValidIndex(CellIndex(X, Y)) ? Jobs[CellIndex(X, Y)] : 0;
			}
		}
		return static_cast<double>(Sum);
	};
	switch (Layer)
	{
	case EClassLayer::LandValue: return GetValue(Cell) / FMath::Max(1.0, L.MaxValue);
	case EClassLayer::Pollution: { const double P = GetPollution(Cell); return P / (P + L.PollutionHalf); }
	case EClassLayer::Noise: { const double N = GetNoise(Cell); return N / (N + L.NoiseHalf); }
	case EClassLayer::IndustryNear: { const double J = Near(IndustryJobs); return J / (J + L.JobsNearHalf); }
	case EClassLayer::CommerceNear: { const double J = Near(CommerceJobs); return J / (J + L.JobsNearHalf); }
	default:
	{
		int32 Covered = 0, Kinds = 0;
		for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
		{
			if (!IsUtility(static_cast<EServiceKind>(Kind)) && static_cast<EServiceKind>(Kind) != EServiceKind::Transport)
			{
				++Kinds;
				Covered += (GetCoverage(Cell) & (1u << Kind)) ? 1 : 0;
			}
		}
		return Kinds > 0 ? static_cast<double>(Covered) / Kinds : 0.0;
	}
	}
}

double FLandValueGrid::ClassScore(int32 Class, const FVector2D& PointM, const FCityData& Data) const
{
	if (Class < 0 || Class >= CitizenClassCount)
	{
		return 0.0;
	}
	const FEconomyConfig::FClass& C = Data.Economy.Classes[Class];
	double Score = C.BaseScore;
	for (int32 Layer = 0; Layer < ClassLayerCount; ++Layer)
	{
		Score += C.Weight[Layer] * LayerAt(static_cast<EClassLayer>(Layer), PointM, Data);
	}
	return Score;
}

double FLandValueGrid::BuildingValue(const FBuilding& Building, const FCityData& Data) const
{
	const FLandValueConfig& L = Data.LandValue;
	double V = L.BaseValue;
	for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
	{
		V += Building.HasCoverage(Kind) ? L.ServiceValue[Kind] * StrengthOf(Building, Kind) : 0.0;
	}
	V -= L.ValuePerPollution * PollutionAt(Building.Center);
	V -= L.ValuePerCrime * CrimeAt(Building.Center);
	V -= Data.Services.TrashValue * TrashDirt(Building, Data);
	return FMath::Clamp(V, 0.0, L.MaxValue);
}

double FLandValueGrid::TrashDirt(const FBuilding& Building, const FCityData& Data) const
{
	const FServicesConfig& S = Data.Services;
	if (S.TrashDaysToDirty <= 0 || Building.TrashDays <= 0 || GridResidents < S.TrashMinPopulation)
	{
		return 0.0;
	}
	const double Ramp = S.TrashMinPopulation > 0 ? FMath::Clamp(static_cast<double>(GridResidents - S.TrashMinPopulation) / S.TrashMinPopulation, 0.0, 1.0) : 1.0;
	return Ramp * FMath::Min(1.0, static_cast<double>(Building.TrashDays) / S.TrashDaysToDirty);
}

double FLandValueGrid::MeanSick() const
{
	double Sum = 0.0;
	double People = 0.0;
	for (int32 Cell = 0; Cell < Sick.Num(); ++Cell)
	{
		int32 Here = 0;
		for (int32 Class = 0; Class < CitizenClassCount; ++Class)
		{
			Here += Residents.IsValidIndex(Cell * CitizenClassCount + Class) ? Residents[Cell * CitizenClassCount + Class] : 0;
		}
		Sum += Sick[Cell] * Here;
		People += Here;
	}
	return People > 0.0 ? Sum / People : 0.0;
}

double FLandValueGrid::MeanCrime() const
{
	double Sum = 0.0;
	double People = 0.0;
	for (int32 Cell = 0; Cell < Crime.Num(); ++Cell)
	{
		int32 Here = 0;
		for (int32 Class = 0; Class < CitizenClassCount; ++Class)
		{
			Here += Residents.IsValidIndex(Cell * CitizenClassCount + Class) ? Residents[Cell * CitizenClassCount + Class] : 0;
		}
		Sum += Crime[Cell] * Here;
		People += Here;
	}
	return People > 0.0 ? Sum / People : 0.0;
}

double FLandValueGrid::StrengthOf(const FBuilding& Building, int32 Kind) const
{
	if (!LotStrength || LotStrength->Num() == 0)
	{
		return 1.0;
	}
	// O lote mais perto do serviço manda: o prédio grande que encosta no alcance cheio vale cheio.
	int32 Best = -1;
	for (const int32 Cell : Building.Cells)
	{
		const int32 Index = Cell * ServiceKindCount + Kind;
		if (LotStrength->IsValidIndex(Index))
		{
			Best = FMath::Max(Best, static_cast<int32>((*LotStrength)[Index]));
		}
	}
	return Best < 0 ? 1.0 : Best / 255.0;
}

void FLandValueGrid::ComputeGrid(const FBuildingSet& Buildings, const FCityData& Data)
{
	const FLandValueConfig& L = Data.LandValue;
	Coverage.Init(0, Size * Size);
	// M15: com o alcance pela rede de cada célula de zona, a grade é a soma delas; o raio em linha reta fica para quem não tem.
	const bool bFromLots = LotZones && Lots && Lots->Num() > 0;
	// Com a queda (11.2), cada célula da grade fica com o lote mais forte dela em cada serviço.
	const bool bStrength = bFromLots && LotStrength && LotStrength->Num() > 0;
	TArray<uint8> GridStrength;
	if (bStrength)
	{
		GridStrength.Init(0, Size * Size * ServiceKindCount);
	}
	if (bFromLots)
	{
		LotZones->ForEachCell([&](int32 Index, const FZoneCell& Lot)
		{
			const int32 Cell = CellOf(Lot.Center);
			if (Cell != INDEX_NONE && Lots->IsValidIndex(Index))
			{
				Coverage[Cell] |= (*Lots)[Index];
				if (bStrength && LotStrength->IsValidIndex(Index * ServiceKindCount + ServiceKindCount - 1))
				{
					for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
					{
						uint8& S = GridStrength[Cell * ServiceKindCount + Kind];
						S = FMath::Max(S, (*LotStrength)[Index * ServiceKindCount + Kind]);
					}
				}
			}
		});
	}
	TArray<int32> Total;
	TArray<int32> Powered;
	TArray<int32> Watered;
	TArray<int32> Policed;
	Policed.Init(0, Size * Size);
	Crime.Init(0.0, Size * Size);
	Sick.Init(0.0, Size * Size);
	TArray<int32> Treated;
	Treated.Init(0, Size * Size);
	IndustryJobs.Init(0, Size * Size);
	CommerceJobs.Init(0, Size * Size);
	Residents.Init(0, Size * Size * CitizenClassCount);
	Total.Init(0, Size * Size);
	Powered.Init(0, Size * Size);
	Watered.Init(0, Size * Size);
	int64 TotalResidents = 0;
	Buildings.ForEach([&](int32, const FBuilding& Building)
	{
		if (Building.IsPublic())
		{
			// Alcance em linha reta do serviço: as células cujo centro ele alcança.
			const FPublicBuildingType& Type = Data.Services.Types[Building.PublicType];
			if (bFromLots || !IsReachService(Type.Service) || Type.RadiusM <= 0.0)
			{
				return;
			}
			const int32 Reach = FMath::CeilToInt32(Type.RadiusM / CellM) + 1;
			const int32 Center = CellOf(Building.Center);
			if (Center == INDEX_NONE)
			{
				return;
			}
			const int32 CX = Center % Size;
			const int32 CY = Center / Size;
			for (int32 Y = FMath::Max(0, CY - Reach); Y <= FMath::Min(Size - 1, CY + Reach); ++Y)
			{
				for (int32 X = FMath::Max(0, CX - Reach); X <= FMath::Min(Size - 1, CX + Reach); ++X)
				{
					if (FVector2D::Distance(CellCenter(CellIndex(X, Y)), Building.Center) <= Type.RadiusM)
					{
						Coverage[CellIndex(X, Y)] |= static_cast<uint16>(1u << static_cast<int32>(Type.Service));
					}
				}
			}
			return;
		}
		const int32 Cell = CellOf(Building.Center);
		if (Cell != INDEX_NONE && !Building.bAbandoned)
		{
			++Total[Cell];
			Policed[Cell] += Building.HasCoverage(static_cast<int32>(EServiceKind::Police)) ? 1 : 0;
			Treated[Cell] += Building.HasCoverage(static_cast<int32>(EServiceKind::Health)) ? 1 : 0;
			Powered[Cell] += Building.bPower ? 1 : 0;
			Watered[Cell] += Building.bWater ? 1 : 0;
			const EZoneRole Role = Data.Zones.Types.IsValidIndex(Building.Zone) ? Data.Zones.Types[Building.Zone].Role : EZoneRole::Housing;
			const int32 Jobs = Data.Buildings.Types.IsValidIndex(Building.Type) ? Data.Buildings.Types[Building.Type].Jobs : 0;
			IndustryJobs[Cell] += Role == EZoneRole::Industry ? Jobs : 0;
			CommerceJobs[Cell] += Role == EZoneRole::Commerce || Role == EZoneRole::Office ? Jobs : 0;
			if (Role == EZoneRole::Housing)
			{
				Residents[Cell * CitizenClassCount + FMath::Clamp(Building.Class, 0, CitizenClassCount - 1)] += Building.Occupants;
				TotalResidents += Building.Occupants;
			}
		}
	});
	GridResidents = TotalResidents;
	for (int32 Cell = 0; Cell < Size * Size; ++Cell)
	{
		double V = L.BaseValue;
		for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
		{
			const double S = bStrength ? GridStrength[Cell * ServiceKindCount + Kind] / 255.0 : 1.0;
			V += (Coverage[Cell] & (1u << Kind)) ? L.ServiceValue[Kind] * S : 0.0;
		}
		// Crime (ciclo 6): moradores pela classe e vagas, menos o que a polícia corta (prédios atendidos vezes a força do alcance).
		double Raw = (IndustryJobs[Cell] + CommerceJobs[Cell]) * L.CrimePerJob;
		for (int32 Class = 0; Class < CitizenClassCount; ++Class)
		{
			Raw += Residents[Cell * CitizenClassCount + Class] * L.CrimePerResident[Class];
		}
		const double Policed01 = Total[Cell] > 0 ? static_cast<double>(Policed[Cell]) / Total[Cell] : 0.0;
		const double PoliceStrength = bStrength ? GridStrength[Cell * ServiceKindCount + static_cast<int32>(EServiceKind::Police)] / 255.0 : 1.0;
		Crime[Cell] = Raw * (1.0 - L.CrimePoliceCut * Policed01 * PoliceStrength);
		// Doença (ciclo 8): base, poluição e ruído da célula, menos o que a saúde que atende ali corta. A vila, que
		// ainda não paga posto, não adoece (como o fogo), e depois dela a doença sobe aos poucos até o dobro da
		// população mínima (ciclo 9: ligar de uma vez derrubava a felicidade num dia só).
		if ((L.SickBase > 0.0 || L.SickPerPollution > 0.0 || L.SickPerNoise > 0.0) && TotalResidents >= L.SickMinPopulation)
		{
			const double Ramp = L.SickMinPopulation > 0 ? FMath::Clamp(static_cast<double>(TotalResidents - L.SickMinPopulation) / L.SickMinPopulation, 0.0, 1.0) : 1.0;
			const double Exposed = Ramp * FMath::Min(L.SickMax, L.SickBase + L.SickPerPollution * Pollution[Cell] + L.SickPerNoise * GetNoise(Cell));
			const double Treated01 = Total[Cell] > 0 ? static_cast<double>(Treated[Cell]) / Total[Cell] : 0.0;
			const double HealthStrength = bStrength ? GridStrength[Cell * ServiceKindCount + static_cast<int32>(EServiceKind::Health)] / 255.0 : 1.0;
			Sick[Cell] = Exposed * (1.0 - L.SickHealthCut * Treated01 * HealthStrength);
		}
		Value[Cell] = FMath::Clamp(V - L.ValuePerPollution * Pollution[Cell] - L.ValuePerCrime * Crime[Cell], 0.0, L.MaxValue);
		PowerShare[Cell] = Total[Cell] > 0 ? static_cast<float>(Powered[Cell]) / Total[Cell] : -1.f;
		WaterShare[Cell] = Total[Cell] > 0 ? static_cast<float>(Watered[Cell]) / Total[Cell] : -1.f;
	}
	++Version;
}

void FLandValueGrid::RefreshValues(FBuildingSet& Buildings, const FCityData& Data)
{
	ComputeGrid(Buildings, Data);
	TArray<TPair<int32, double>> Values;
	Buildings.ForEach([&](int32 Index, const FBuilding& Building)
	{
		if (!Building.IsPublic())
		{
			Values.Add({ Index, BuildingValue(Building, Data) });
		}
	});
	for (const TPair<int32, double>& Item : Values)
	{
		Buildings.SetLandValue(Item.Key, Item.Value);
	}
}

int32 FLandValueGrid::DailyUpdate(FBuildingSet& Buildings, const FCityData& Data, double EmissionScale, FLevelRules* Rules)
{
	const FLandValueConfig& L = Data.LandValue;
	if (Noise.Num() != Size * Size)
	{
		Noise.Init(0.0, Size * Size);
	}
	// Emissão do dia: vagas vezes a taxa do papel da zona, na célula do prédio; o ruído também (M14). Desde o M15
	// a usina e o aterro poluem e fazem barulho, e o prédio sem esgoto polui pelo consumo dele.
	Buildings.ForEach([&](int32, const FBuilding& Building)
	{
		if (Building.bAbandoned)
		{
			return;
		}
		if (Building.IsPublic())
		{
			const FPublicBuildingType& Type = Data.Services.Types[Building.PublicType];
			AddPollution(CellOf(Building.Center), Type.PollutionPerDay * EmissionScale * (Rules && Rules->Wards ? Rules->Wards->EffectsAt(Building.Center, Data).PollutionScale : 1.0));
			AddNoise(CellOf(Building.Center), Type.NoisePerDay);
			return;
		}
		if (!Data.Zones.Types.IsValidIndex(Building.Zone))
		{
			return;
		}
		const int32 Role = static_cast<int32>(Data.Zones.Types[Building.Zone].Role);
		const FBuildingType& Type = Data.Buildings.Types[Building.Type];
		AddPollution(CellOf(Building.Center), Type.Jobs * L.EmissionPerJob[Role] * EmissionScale * (Rules && Rules->Wards ? Rules->Wards->EffectsAt(Building.Center, Data).PollutionScale : 1.0));
		AddNoise(CellOf(Building.Center), Type.Jobs * L.NoisePerJob[Role]);
		if (!Building.bSewage)
		{
			AddPollution(CellOf(Building.Center), (Type.Households * Data.Services.ConsumptionPerHousehold + Type.Jobs * Data.Services.ConsumptionPerJob) * Data.Services.SewagePollutionPerConsumption);
		}
	});
	if (Rules)
	{
		for (const TPair<FVector2D, double>& Source : Rules->NoiseSources)
		{
			AddNoise(CellOf(Source.Key), Source.Value * L.NoisePerVehicle);
		}
	}
	DecayAndSpread(Data);
	ComputeGrid(Buildings, Data);

	// Níveis: valor acima do mínimo do próximo nível, com energia, água e os serviços do nível, dentro do
	// nível que o marco deixa e (moradia) com demanda da classe, por N dias seguidos sobe; abaixo do mínimo
	// do próprio nível (menos a folga) por M dias seguidos desce. Moradia fica na classe; o emprego pode mudar.
	const int32 MaxLevel = Rules ? Rules->MaxLevel : 5;
	auto IsHousing = [&Data](int32 Zone) { return Data.Zones.Types.IsValidIndex(Zone) && Data.Zones.Types[Zone].Role == EZoneRole::Housing; };
	// O tipo do nível pedido: o mesmo tamanho primeiro (troca no lugar); outro tamanho só com a grade.
	auto PickType = [&](const FBuilding& Building, int32 Level, double BuildingValueNow)
	{
		const FBuildingType& Type = Data.Buildings.Types[Building.Type];
		const bool bHousing = IsHousing(Building.Zone);
		int32 Best = INDEX_NONE;
		double BestMinimum = -1.0;
		// A zona de densidade (ciclo 11) fica na faixa dela: nem sobe acima nem desce abaixo.
		if (Level < Data.Buildings.MinLevelOf(Building.Zone) || Level > Data.Buildings.MaxLevelIn(Building.Zone))
		{
			return Best;
		}
		const int32 TypesZone = Data.Buildings.TypesZone(Building.Zone);
		for (int32 i = 0; i < Data.Buildings.Types.Num(); ++i)
		{
			const FBuildingType& T = Data.Buildings.Types[i];
			if (T.Zone != TypesZone || T.Level != Level || T.Resource != Type.Resource || (bHousing && T.Class != Type.Class) || T.ValueMinimum > BuildingValueNow)
			{
				continue;
			}
			const bool bSameSize = T.WidthCells == Type.WidthCells && T.DepthCells == Type.DepthCells;
			if (!bSameSize && !(Rules && Rules->Zones))
			{
				continue;
			}
			// Mesmo tamanho ganha; depois, o de valor mínimo mais alto (arranha-céu antes da mansão).
			const double Rank = (bSameSize ? 1000000.0 : 0.0) + T.ValueMinimum;
			if (Rank > BestMinimum)
			{
				BestMinimum = Rank;
				Best = i;
			}
		}
		return Best;
	};
	struct FChange
	{
		int32 Building;
		double Value;
		int32 DaysUp;
		int32 DaysDown;
		int32 NewType;
	};
	TArray<FChange> Changes;
	Buildings.ForEach([&](int32 Index, const FBuilding& Building)
	{
		if (Building.IsPublic() || Building.bAbandoned)
		{
			return;
		}
		const FBuildingType& Type = Data.Buildings.Types[Building.Type];
		FChange Change{ Index, BuildingValue(Building, Data), 0, 0, INDEX_NONE };
		const int32 Up = Type.Level < MaxLevel ? PickType(Building, Type.Level + 1, Change.Value) : INDEX_NONE;
		const bool bServices = !L.LevelServices.IsValidIndex(Type.Level) || ServiceCount(Building) >= L.LevelServices[Type.Level];
		// Escritório do nível do correio para cima (M15) precisa de correio no alcance.
		const bool bPost = !Data.Zones.Types.IsValidIndex(Building.Zone) || Data.Zones.Types[Building.Zone].Role != EZoneRole::Office
			|| Type.Level + 1 < Data.Services.OfficePostLevel || Building.HasCoverage(static_cast<int32>(EServiceKind::Post));
		const bool bDemand = !Rules || !IsHousing(Building.Zone) || Rules->ClassDemand[FMath::Clamp(Type.Class, 0, CitizenClassCount - 1)] > 0.0;
		if (Up != INDEX_NONE && L.LevelMinimum.IsValidIndex(Type.Level) && Change.Value >= L.LevelMinimum[Type.Level] && Building.bPower && Building.bWater && bServices && bDemand && bPost)
		{
			Change.DaysUp = Building.DaysToLevelUp + 1;
		}
		if (Type.Level > 1 && L.LevelMinimum.IsValidIndex(Type.Level - 1) && Change.Value < L.LevelMinimum[Type.Level - 1] - L.LevelDownMargin)
		{
			Change.DaysDown = Building.DaysToLevelDown + 1;
		}
		if (Change.DaysUp >= L.DaysToLevelUp)
		{
			Change.NewType = Up;
		}
		else if (Change.DaysDown >= L.DaysToLevelDown)
		{
			Change.NewType = PickType(Building, Type.Level - 1, TNumericLimits<double>::Max());
		}
		Changes.Add(Change);
	});
	// Freio da subida (11.2): quem está pronto sobe do lugar mais valorizado para o menos, um por quadrado a cada
	// AreaLimitDays dias, até a parte do dia da cidade, e só com folga de energia e água na rede dele. Quem fica
	// esperando continua pronto (o prazo não volta a zero). Descer não tem freio.
	for (auto It = AreaWait.CreateIterator(); It; ++It)
	{
		if (--It.Value() <= 0)
		{
			It.RemoveCurrent();
		}
	}
	const int32 DayCap = L.DailyLimitShare > 0.0 ? FMath::Max(1, FMath::CeilToInt32(Changes.Num() * L.DailyLimitShare)) : TNumericLimits<int32>::Max();
	int32 UpsToday = 0;
	auto IsUp = [&](const FChange& Change)
	{
		return Change.NewType != INDEX_NONE && Data.Buildings.Types[Change.NewType].Level > Data.Buildings.Types[Buildings.Get(Change.Building).Type].Level;
	};
	Changes.StableSort([&](const FChange& A, const FChange& B)
	{
		const bool bA = IsUp(A), bB = IsUp(B);
		return bA != bB ? bA : (bA && A.Value > B.Value);
	});
	auto Held = [&](const FChange& Change)
	{
		const FBuilding& Building = Buildings.Get(Change.Building);
		const FIntPoint Area = L.AreaLimitM > 0.0
			? FIntPoint(FMath::FloorToInt32(Building.Center.X / L.AreaLimitM), FMath::FloorToInt32(Building.Center.Y / L.AreaLimitM)) : FIntPoint::ZeroValue;
		if (UpsToday >= DayCap || (L.AreaLimitM > 0.0 && AreaWait.Contains(Area)))
		{
			return true;
		}
		if (Rules && Rules->Services && Rules->Zones)
		{
			const double Extra = FCityServices::ConsumptionOf(Data.Buildings.Types[Change.NewType], Data.Services)
				- FCityServices::ConsumptionOf(Data.Buildings.Types[Building.Type], Data.Services);
			if (Extra > 0.0)
			{
				const int32 Component = Rules->Services->ComponentOf(FCityServices::AccessEdgeOf(Building, *Rules->Zones));
				if (Component == INDEX_NONE)
				{
					return true;
				}
				// A folga é a da rede, descontada aqui: o crescimento que vem depois no mesmo dia já vê o que a subida usou.
				if (Rules->Services->GetSpare(Component, EServiceKind::Power) < Extra || Rules->Services->GetSpare(Component, EServiceKind::Water) < Extra)
				{
					return true;
				}
				Rules->Services->ConsumeComponent(Component, Extra);
			}
		}
		if (L.AreaLimitM > 0.0 && L.AreaLimitDays > 0)
		{
			AreaWait.Add(Area, L.AreaLimitDays);
		}
		++UpsToday;
		return false;
	};
	int32 Changed = 0;
	for (const FChange& Change : Changes)
	{
		if (!Buildings.IsAlive(Change.Building))
		{
			continue;
		}
		if (Change.NewType == INDEX_NONE)
		{
			Buildings.SetLandState(Change.Building, Change.Value, Change.DaysUp, Change.DaysDown);
			continue;
		}
		if (IsUp(Change) && Held(Change))
		{
			Buildings.SetLandState(Change.Building, Change.Value, FMath::Min(Change.DaysUp, L.DaysToLevelUp), Change.DaysDown);
			continue;
		}
		const FBuilding& Building = Buildings.Get(Change.Building);
		const FBuildingType& Old = Data.Buildings.Types[Building.Type];
		const FBuildingType& New = Data.Buildings.Types[Change.NewType];
		const bool bUp = New.Level > Old.Level;
		const int32 Class = FMath::Clamp(Old.Class, 0, CitizenClassCount - 1);
		if (New.WidthCells == Old.WidthCells && New.DepthCells == Old.DepthCells)
		{
			Buildings.ChangeType(Change.Building, Change.NewType, Data);
			Buildings.SetLandState(Change.Building, Change.Value, 0, 0);
		}
		else
		{
			// Outro tamanho (M14): demole e reconstrói; quem morava volta para a fila da classe.
			int32 Displaced = 0;
			const int32 Rebuilt = Buildings.Rebuild(Change.Building, Change.NewType, *Rules->Zones, Data, Displaced);
			if (Rebuilt == INDEX_NONE)
			{
				// Sem lote: tenta de novo depois de outro prazo inteiro.
				Buildings.SetLandState(Change.Building, Change.Value, 0, 0);
				continue;
			}
			Buildings.SetLandState(Rebuilt, Change.Value, 0, 0);
			Rules->Displaced[Class] += IsHousing(New.Zone) ? Displaced : 0;
		}
		LevelUps += bUp ? 1 : 0;
		LevelDowns += bUp ? 0 : 1;
		++Changed;
	}
	if (Changed > 0)
	{
		UE_LOG(LogCity, Log, TEXT("%d prédio(s) mudaram de nível (total: %lld subiram, %lld desceram)"), Changed, LevelUps, LevelDowns);
	}
	return Changed;
}

void FLandValueGrid::WriteState(FArchive& Ar) const
{
	TArray<double> P = Pollution;
	TArray<double> N = Noise;
	int64 Ups = LevelUps;
	int64 Downs = LevelDowns;
	Ar << P << N << Ups << Downs;
	TArray<FIntPoint> Keys;
	AreaWait.GenerateKeyArray(Keys);
	Keys.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.Y != B.Y ? A.Y < B.Y : A.X < B.X; });
	for (FIntPoint Key : Keys)
	{
		int32 Days = AreaWait[Key];
		Ar << Key << Days;
	}
}

void FLandValueGrid::SerializeSave(FArchive& Ar, int32 InVersion)
{
	Ar << Size << CellM << Origin << Pollution << LevelUps << LevelDowns;
	if (InVersion >= 2)
	{
		Ar << Noise;
	}
	else if (Ar.IsLoading())
	{
		Noise.Init(0.0, Size * Size);
	}
	if (InVersion >= 3)
	{
		// Em ordem, para o save sair igual byte a byte.
		TArray<FIntPoint> Keys;
		TArray<int32> Days;
		if (Ar.IsSaving())
		{
			AreaWait.GenerateKeyArray(Keys);
			Keys.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.Y != B.Y ? A.Y < B.Y : A.X < B.X; });
			for (const FIntPoint& Key : Keys)
			{
				Days.Add(AreaWait[Key]);
			}
		}
		Ar << Keys << Days;
		if (Ar.IsLoading())
		{
			AreaWait.Reset();
			for (int32 i = 0; i < Keys.Num() && i < Days.Num(); ++i)
			{
				AreaWait.Add(Keys[i], Days[i]);
			}
		}
	}
	else if (Ar.IsLoading())
	{
		AreaWait.Reset();
	}
	if (Ar.IsLoading())
	{
		IndustryJobs.Init(0, Size * Size);
		CommerceJobs.Init(0, Size * Size);
		Residents.Init(0, Size * Size * CitizenClassCount);
		Coverage.Init(0, Size * Size);
		// Valor, cobertura e energia por célula saem do resto: quem lê chama RefreshValues.
		const int32 Count = Size * Size;
		Value.Init(0.0, Count);
		Coverage.Init(0, Count);
		PowerShare.Init(-1.f, Count);
		WaterShare.Init(-1.f, Count);
		++Version;
	}
}
