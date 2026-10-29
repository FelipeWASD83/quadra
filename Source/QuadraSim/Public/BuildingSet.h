#pragma once

#include "CoreMinimal.h"
#include "AreaChangeLog.h"
#include "ZoneGrid.h"

struct FCityData;
struct FRandomStream;

/** Um prédio: ocupa um retângulo de células de uma faixa só, com a frente na estrada. */
struct FBuilding
{
	int32 Type = 0;
	int32 Zone = 0;
	TArray<int32> Cells;
	/** Centro de cada célula, para achar a célula nova quando a faixa é refeita. */
	TArray<FVector2D> CellCenters;
	FVector2D Center = FVector2D::ZeroVector;
	FVector2D Forward = FVector2D(1.0, 0.0);
	FVector2D Right = FVector2D(0.0, 1.0);
	double WidthM = 8.0;
	double DepthM = 8.0;
	double HeightM = 6.0;
	/** Moradores (prédio residencial); nasce vazio e enche aos poucos. */
	int32 Occupants = 0;
	bool bAlive = false;
};

/**
 * Os prédios da cidade. Crescem sozinhos nas células de zona livres com
 * frente para a estrada; somem quando perdem a célula (estrada demolida) ou
 * quando a zona embaixo muda.
 */
class QUADRASIM_API FBuildingSet
{
public:
	void Reset();

	/**
	 * Tenta pôr até Count prédios de nível 1 na zona. Escolhe as células na sorte
	 * da simulação (determinístico) e o tipo que couber. Devolve quantos pôs.
	 */
	int32 Grow(FZoneGrid& Zones, const FCityData& Data, FRandomStream& Random, int32 Zone, int32 Count);

	/** Depois de as faixas serem refeitas: prédio acha as células novas no mesmo lugar ou some. */
	void Relink(FZoneGrid& Zones, const TArray<FRemovedZoneCell>& Removed);

	void Remove(int32 Building, FZoneGrid& Zones);
	void SetOccupants(int32 Building, int32 Count)
	{
		if (IsAlive(Building))
		{
			Buildings[Building].Occupants = FMath::Max(0, Count);
		}
	}

	bool IsAlive(int32 Building) const { return Buildings.IsValidIndex(Building) && Buildings[Building].bAlive; }
	const FBuilding& Get(int32 Building) const { return Buildings[Building]; }
	int32 Num() const { return AliveCount; }
	int32 CountInZone(int32 Zone) const { const int32* Count = ZoneCounts.Find(Zone); return Count ? *Count : 0; }

	template <typename TFunc>
	void ForEach(TFunc&& Func) const
	{
		for (int32 i = 0; i < Buildings.Num(); ++i)
		{
			if (Buildings[i].bAlive)
			{
				Func(i, Buildings[i]);
			}
		}
	}

	const FAreaChangeLog& GetChanges() const { return Changes; }
	TArray<FString> Validate(const FZoneGrid& Zones) const;
	void WriteState(FArchive& Ar) const;

private:
	bool TryPlace(FZoneGrid& Zones, const FCityData& Data, int32 FrontCell, int32 TypeIndex);
	FBox2D BoundsOf(const FBuilding& Building) const;

	TArray<FBuilding> Buildings;
	TArray<int32> FreeSlots;
	int32 AliveCount = 0;
	TMap<int32, int32> ZoneCounts;
	FAreaChangeLog Changes;
};
