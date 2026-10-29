#include "LandValue.h"
#include "BuildingSet.h"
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
	Value.Init(Data.LandValue.BaseValue, Count);
	Coverage.Init(0, Count);
	PowerShare.Init(-1.f, Count);
	WaterShare.Init(-1.f, Count);
	LevelUps = 0;
	LevelDowns = 0;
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

void FLandValueGrid::DecayAndSpread(const FCityData& Data)
{
	// Primeiro decai; depois cada célula fica com (1 - s) do que tem e recebe s vezes a média
	// dos quatro vizinhos. Na borda, vizinho que não existe conta como a própria célula.
	const double Keep = 1.0 - Data.LandValue.DecayPerDay;
	const double Spread = Data.LandValue.SpreadPerDay;
	TArray<double> Decayed = Pollution;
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
			Pollution[CellIndex(X, Y)] = Own * (1.0 - Spread) + Spread * (Left + Right + Down + Up) * 0.25;
		}
	}
}

double FLandValueGrid::BuildingValue(const FBuilding& Building, const FCityData& Data) const
{
	const FLandValueConfig& L = Data.LandValue;
	double V = L.BaseValue;
	for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
	{
		V += Building.HasCoverage(Kind) ? L.ServiceValue[Kind] : 0.0;
	}
	V -= L.ValuePerPollution * PollutionAt(Building.Center);
	return FMath::Clamp(V, 0.0, L.MaxValue);
}

void FLandValueGrid::ComputeGrid(const FBuildingSet& Buildings, const FCityData& Data)
{
	const FLandValueConfig& L = Data.LandValue;
	FMemory::Memzero(Coverage.GetData(), Coverage.Num());
	TArray<int32> Total;
	TArray<int32> Powered;
	TArray<int32> Watered;
	Total.Init(0, Size * Size);
	Powered.Init(0, Size * Size);
	Watered.Init(0, Size * Size);
	Buildings.ForEach([&](int32, const FBuilding& Building)
	{
		if (Building.IsPublic())
		{
			// Alcance em linha reta do serviço: as células cujo centro ele alcança.
			const FPublicBuildingType& Type = Data.Services.Types[Building.PublicType];
			if (IsUtility(Type.Service) || Type.RadiusM <= 0.0)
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
						Coverage[CellIndex(X, Y)] |= 1u << static_cast<int32>(Type.Service);
					}
				}
			}
			return;
		}
		const int32 Cell = CellOf(Building.Center);
		if (Cell != INDEX_NONE && !Building.bAbandoned)
		{
			++Total[Cell];
			Powered[Cell] += Building.bPower ? 1 : 0;
			Watered[Cell] += Building.bWater ? 1 : 0;
		}
	});
	for (int32 Cell = 0; Cell < Size * Size; ++Cell)
	{
		double V = L.BaseValue;
		for (int32 Kind = 0; Kind < ServiceKindCount; ++Kind)
		{
			V += (Coverage[Cell] & (1u << Kind)) ? L.ServiceValue[Kind] : 0.0;
		}
		Value[Cell] = FMath::Clamp(V - L.ValuePerPollution * Pollution[Cell], 0.0, L.MaxValue);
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

int32 FLandValueGrid::DailyUpdate(FBuildingSet& Buildings, const FCityData& Data, double EmissionScale)
{
	const FLandValueConfig& L = Data.LandValue;
	// Emissão do dia: vagas vezes a taxa do papel da zona, na célula do prédio.
	Buildings.ForEach([&](int32, const FBuilding& Building)
	{
		if (Building.IsPublic() || Building.bAbandoned || !Data.Zones.Types.IsValidIndex(Building.Zone))
		{
			return;
		}
		const int32 Role = static_cast<int32>(Data.Zones.Types[Building.Zone].Role);
		AddPollution(CellOf(Building.Center), Data.Buildings.Types[Building.Type].Jobs * L.EmissionPerJob[Role] * EmissionScale);
	});
	DecayAndSpread(Data);
	ComputeGrid(Buildings, Data);

	// Níveis: valor acima do mínimo do próximo nível, com energia e água, por N dias seguidos sobe;
	// abaixo do mínimo do próprio nível (menos a folga) por M dias seguidos desce.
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
		const int32 Up = Data.Buildings.FindLevelType(Building.Zone, Type.WidthCells, Type.DepthCells, Type.Level + 1, Type.Resource);
		if (Up != INDEX_NONE && L.LevelMinimum.IsValidIndex(Type.Level) && Change.Value >= L.LevelMinimum[Type.Level] && Building.bPower && Building.bWater)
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
			Change.NewType = Data.Buildings.FindLevelType(Building.Zone, Type.WidthCells, Type.DepthCells, Type.Level - 1, Type.Resource);
		}
		Changes.Add(Change);
	});
	int32 Changed = 0;
	for (const FChange& Change : Changes)
	{
		if (Change.NewType != INDEX_NONE)
		{
			const int32 OldLevel = Data.Buildings.Types[Buildings.Get(Change.Building).Type].Level;
			Buildings.ChangeType(Change.Building, Change.NewType, Data);
			Buildings.SetLandState(Change.Building, Change.Value, 0, 0);
			const bool bUp = Data.Buildings.Types[Change.NewType].Level > OldLevel;
			LevelUps += bUp ? 1 : 0;
			LevelDowns += bUp ? 0 : 1;
			++Changed;
		}
		else
		{
			Buildings.SetLandState(Change.Building, Change.Value, Change.DaysUp, Change.DaysDown);
		}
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
	int64 Ups = LevelUps;
	int64 Downs = LevelDowns;
	Ar << P << Ups << Downs;
}

void FLandValueGrid::SerializeSave(FArchive& Ar)
{
	Ar << Size << CellM << Origin << Pollution << LevelUps << LevelDowns;
	if (Ar.IsLoading())
	{
		// Valor, cobertura e energia por célula saem do resto: quem lê chama RefreshValues.
		const int32 Count = Size * Size;
		Value.Init(0.0, Count);
		Coverage.Init(0, Count);
		PowerShare.Init(-1.f, Count);
		WaterShare.Init(-1.f, Count);
		++Version;
	}
}
