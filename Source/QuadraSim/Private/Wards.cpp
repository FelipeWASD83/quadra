#include "Wards.h"
#include "BuildingSet.h"
#include "CityData.h"
#include "Politics.h"

int32 FCityWards::Add(const FBox2D& Area)
{
	int32 Number = 1;
	for (const FWard& W : Wards)
	{
		Number = W.bAlive ? FMath::Max(Number, W.Number + 1) : Number;
	}
	FWard Ward;
	Ward.bAlive = true;
	Ward.Number = Number;
	Ward.Areas.Add(Area);
	++Version;
	return Wards.Add(Ward);
}

void FCityWards::AddArea(int32 Ward, const FBox2D& Area)
{
	if (IsAlive(Ward))
	{
		Wards[Ward].Areas.Add(Area);
		++Version;
	}
}

void FCityWards::Remove(int32 Ward)
{
	if (IsAlive(Ward))
	{
		Wards[Ward] = FWard();
		++Version;
	}
}

void FCityWards::SetTaxDelta(int32 Ward, int32 Delta)
{
	if (IsAlive(Ward))
	{
		Wards[Ward].TaxDelta = FMath::Clamp(Delta, -MaxTaxDelta, MaxTaxDelta);
		++Version;
	}
}

void FCityWards::SetPolicy(int32 Ward, int32 Policy, bool bOn)
{
	if (IsAlive(Ward) && Policy >= 0)
	{
		if (Wards[Ward].Policies.Num() <= Policy)
		{
			Wards[Ward].Policies.SetNumZeroed(Policy + 1);
		}
		Wards[Ward].Policies[Policy] = bOn ? 1 : 0;
		++Version;
	}
}

int32 FCityWards::Count() const
{
	int32 N = 0;
	for (const FWard& W : Wards)
	{
		N += W.bAlive ? 1 : 0;
	}
	return N;
}

int32 FCityWards::Find(const FVector2D& Point) const
{
	for (int32 i = 0; i < Wards.Num(); ++i)
	{
		if (!Wards[i].bAlive)
		{
			continue;
		}
		for (const FBox2D& Area : Wards[i].Areas)
		{
			if (Area.IsInside(Point))
			{
				return i;
			}
		}
	}
	return INDEX_NONE;
}

FWardEffects FCityWards::EffectsAt(const FVector2D& Point, const FCityData& Data) const
{
	FWardEffects E;
	const int32 Ward = Wards.Num() > 0 ? Find(Point) : INDEX_NONE;
	if (Ward == INDEX_NONE)
	{
		return E;
	}
	E.TaxDelta = Wards[Ward].TaxDelta;
	const TArray<FPolicyType>& Policies = Data.Politics.Policies;
	for (int32 P = 0; P < Policies.Num(); ++P)
	{
		if (Policies[P].bWard && HasPolicy(Ward, P))
		{
			E.Happiness += Policies[P].Happiness;
			E.PollutionScale *= Policies[P].PollutionScale;
			E.TaxIncomeScale *= Policies[P].TaxIncomeScale;
		}
	}
	return E;
}

int64 FCityWards::PolicyCost(const FBuildingSet& Buildings, const FCityData& Data) const
{
	if (Count() == 0)
	{
		return 0;
	}
	TArray<int64> People;
	People.Init(0, Wards.Num());
	int64 Total = 0;
	Buildings.ForEach([&](int32, const FBuilding& B)
	{
		if (B.IsPublic())
		{
			return;
		}
		Total += B.Occupants;
		const int32 Ward = Find(B.Center);
		if (Ward != INDEX_NONE)
		{
			People[Ward] += B.Occupants;
		}
	});
	double Cost = 0.0;
	const TArray<FPolicyType>& Policies = Data.Politics.Policies;
	for (int32 W = 0; W < Wards.Num(); ++W)
	{
		const double Share = FMath::Max(MinCostShare, Total > 0 ? static_cast<double>(People[W]) / Total : 0.0);
		for (int32 P = 0; P < Policies.Num(); ++P)
		{
			Cost += Policies[P].bWard && HasPolicy(W, P) ? Policies[P].CostPerMonth * Share : 0.0;
		}
	}
	return FMath::RoundToInt64(Cost);
}
