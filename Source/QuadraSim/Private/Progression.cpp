#include "Progression.h"
#include "QuadraSimLog.h"
#include "Serialization/Archive.h"
#include "QuadraText.h"

#define LOCTEXT_NAMESPACE "Quadra.Marcos"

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
		UE_LOG(LogCity, Log, TEXT("Marco alcançado: %s (%lld habitantes); liberou %s"), *Milestones[Reached].Name, Milestones[Reached].Population, *DescribeUnlocks(Data, Reached).ToString());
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

FText FProgression::DescribeUnlocks(const FCityData& Data, int32 Milestone)
{
	if (!Data.Progression.Milestones.IsValidIndex(Milestone))
	{
		return FText::GetEmpty();
	}
	const FMilestone& M = Data.Progression.Milestones[Milestone];
	TArray<FText> Names;
	for (const int32 Type : M.RoadTypes)
	{
		Names.Add(QuadraText::Name(TEXT("estradas"), Data.Roads.Types[Type].Id, Data.Roads.Types[Type].Name));
	}
	for (const int32 Type : M.PublicTypes)
	{
		Names.Add(QuadraText::Name(TEXT("servicos"), Data.Services.Types[Type].Id, Data.Services.Types[Type].Name));
	}
	return Names.Num() == 0 ? LOCTEXT("NadaNovo", "nada novo") : QuadraText::JoinAnd(Names);
}

FText FProgression::MilestoneName(const FCityData& Data, int32 Milestone)
{
	if (!Data.Progression.Milestones.IsValidIndex(Milestone))
	{
		return FText::GetEmpty();
	}
	const FMilestone& M = Data.Progression.Milestones[Milestone];
	return QuadraText::Name(TEXT("progressao"), M.Id, M.Name);
}

FText FProgression::LockedReason(const FCityData& Data, int32 Milestone)
{
	if (!Data.Progression.Milestones.IsValidIndex(Milestone))
	{
		return LOCTEXT("Bloqueado", "ainda bloqueado");
	}
	return FText::Format(LOCTEXT("LiberaNoMarco", "liberado no marco {0} ({1} habitantes)"),
		MilestoneName(Data, Milestone), QuadraText::Number(Data.Progression.Milestones[Milestone].Population));
}

void FProgression::WriteState(FArchive& Ar) const
{
	int32 R = Reached;
	int64 Best = BestPopulation;
	Ar << R << Best;
}

#undef LOCTEXT_NAMESPACE
