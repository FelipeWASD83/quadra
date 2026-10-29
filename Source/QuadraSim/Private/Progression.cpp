#include "Progression.h"
#include "QuadraSimLog.h"
#include "Serialization/Archive.h"

void FProgression::Reset()
{
	Reached = 0;
	BestPopulation = 0;
}

TArray<int32> FProgression::Update(int64 Residents, const FCityData& Data)
{
	TArray<int32> New;
	BestPopulation = FMath::Max(BestPopulation, Residents);
	const TArray<FMilestone>& Milestones = Data.Progression.Milestones;
	while (Milestones.IsValidIndex(Reached + 1) && BestPopulation >= Milestones[Reached + 1].Population)
	{
		++Reached;
		New.Add(Reached);
		UE_LOG(LogCity, Log, TEXT("Marco alcançado: %s (%lld habitantes); liberou %s"), *Milestones[Reached].Name, Milestones[Reached].Population, *DescribeUnlocks(Data, Reached));
	}
	return New;
}

bool FProgression::IsRoadUnlocked(const FCityData& Data, int32 Type) const
{
	return Data.Progression.RoadMilestone.IsValidIndex(Type) && Data.Progression.RoadMilestone[Type] <= Reached;
}

bool FProgression::IsPublicUnlocked(const FCityData& Data, int32 Type) const
{
	return Data.Progression.PublicMilestone.IsValidIndex(Type) && Data.Progression.PublicMilestone[Type] <= Reached;
}

FString FProgression::DescribeUnlocks(const FCityData& Data, int32 Milestone)
{
	if (!Data.Progression.Milestones.IsValidIndex(Milestone))
	{
		return FString();
	}
	const FMilestone& M = Data.Progression.Milestones[Milestone];
	TArray<FString> Names;
	for (const int32 Type : M.RoadTypes)
	{
		Names.Add(Data.Roads.Types[Type].Name);
	}
	for (const int32 Type : M.PublicTypes)
	{
		Names.Add(Data.Services.Types[Type].Name);
	}
	if (Names.Num() <= 1)
	{
		return Names.Num() == 1 ? Names[0] : FString(TEXT("nada novo"));
	}
	const FString Last = Names.Pop();
	return FString::Printf(TEXT("%s e %s"), *FString::Join(Names, TEXT(", ")), *Last);
}

FString FProgression::LockedReason(const FCityData& Data, int32 Milestone)
{
	if (!Data.Progression.Milestones.IsValidIndex(Milestone))
	{
		return TEXT("ainda bloqueado");
	}
	const FMilestone& M = Data.Progression.Milestones[Milestone];
	return FString::Printf(TEXT("liberado no marco %s (%lld habitantes)"), *M.Name, M.Population);
}

void FProgression::WriteState(FArchive& Ar) const
{
	int32 R = Reached;
	int64 Best = BestPopulation;
	Ar << R << Best;
}
