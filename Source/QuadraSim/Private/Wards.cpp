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
		if (CountsLocally(Ward, P, Data))
		{
			E.Happiness += Policies[P].Happiness;
			E.PollutionScale *= Policies[P].PollutionScale;
			E.TaxIncomeScale *= Policies[P].TaxIncomeScale;
		}
	}
	return E;
}

bool FCityWards::CountsLocally(int32 Ward, int32 Policy, const FCityData& Data) const
{
	return Data.Politics.Policies.IsValidIndex(Policy) && Data.Politics.Policies[Policy].bWard && HasPolicy(Ward, Policy)
		&& !(City && City->IsPolicyActive(Policy));
}

TArray<double> FCityWards::Shares(const FBuildingSet& Buildings) const
{
	TArray<double> Out;
	Out.Init(0.0, Wards.Num());
	double Total = 0.0;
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
			Out[Ward] += B.Occupants;
		}
	});
	for (double& Share : Out)
	{
		Share = Total > 0.0 ? Share / Total : 0.0;
	}
	return Out;
}

int64 FCityWards::PolicyCost(const FBuildingSet& Buildings, const FCityData& Data) const
{
	if (Count() == 0)
	{
		return 0;
	}
	const TArray<double> Share = Shares(Buildings);
	double Cost = 0.0;
	const TArray<FPolicyType>& Policies = Data.Politics.Policies;
	for (int32 W = 0; W < Wards.Num(); ++W)
	{
		for (int32 P = 0; P < Policies.Num(); ++P)
		{
			Cost += CountsLocally(W, P, Data) ? Policies[P].CostPerMonth * FMath::Max(MinCostShare, Share[W]) : 0.0;
		}
	}
	return FMath::RoundToInt64(Cost);
}

double FCityWards::ApprovalEffect(const FBuildingSet& Buildings, const FCityData& Data) const
{
	if (Count() == 0)
	{
		return 0.0;
	}
	const TArray<double> Share = Shares(Buildings);
	double Approval = 0.0;
	const TArray<FPolicyType>& Policies = Data.Politics.Policies;
	for (int32 W = 0; W < Wards.Num(); ++W)
	{
		for (int32 P = 0; P < Policies.Num(); ++P)
		{
			Approval += CountsLocally(W, P, Data) ? Policies[P].Approval * Share[W] : 0.0;
		}
	}
	return Approval;
}

void FCityWards::DropDisallowed(const FPolitics& Politics, const FCityData& Data)
{
	for (int32 W = 0; W < Wards.Num(); ++W)
	{
		for (int32 P = 0; P < Wards[W].Policies.Num(); ++P)
		{
			if (Wards[W].Policies[P] && !Politics.IsPolicyAllowed(P, Data))
			{
				Wards[W].Policies[P] = 0;
				++Version;
			}
		}
	}
}
