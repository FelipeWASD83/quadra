#include "Unlocks.h"
#include "CityData.h"
#include "CitySimulation.h"
#include "DataReader.h"
#include "Progression.h"
#include "QuadraSimLog.h"
#include "QuadraText.h"
#include "Serialization/Archive.h"

#define LOCTEXT_NAMESPACE "Quadra.Desbloqueio"

namespace
{
	const TCHAR* UnlocksFile = TEXT("desbloqueios.json");
	const TCHAR* KindIds[static_cast<int32>(EUnlockKind::Count)] = { TEXT("estrada"), TEXT("predio"), TEXT("zona"), TEXT("politica"), TEXT("recurso") };
	const TCHAR* FeatureIds[UnlockFeatureCount] = { TEXT("impostos_avancados"), TEXT("politicas"), TEXT("governo"), TEXT("emprestimo"), TEXT("exercito") };

	int32 FindFeature(const FString& Id)
	{
		for (int32 f = 0; f < UnlockFeatureCount; ++f)
		{
			if (Id == FeatureIds[f])
			{
				return f;
			}
		}
		return INDEX_NONE;
	}

	/** O índice do item nos dados pelo tipo e pelo id; INDEX_NONE se não existe. */
	int32 FindIndex(const FCityData& Data, EUnlockKind Kind, const FString& Id)
	{
		switch (Kind)
		{
		case EUnlockKind::Road: return Data.Roads.FindType(Id);
		case EUnlockKind::Public: return Data.Services.FindType(Id);
		case EUnlockKind::Zone: return Data.Zones.FindType(Id);
		case EUnlockKind::Feature: return FindFeature(Id);
		default: return Data.Politics.FindPolicy(Id);
		}
	}

	FString IdOf(const FCityData& Data, EUnlockKind Kind, int32 Index)
	{
		switch (Kind)
		{
		case EUnlockKind::Road: return Data.Roads.Types.IsValidIndex(Index) ? Data.Roads.Types[Index].Id : FString();
		case EUnlockKind::Public: return Data.Services.Types.IsValidIndex(Index) ? Data.Services.Types[Index].Id : FString();
		case EUnlockKind::Zone: return Data.Zones.Types.IsValidIndex(Index) ? Data.Zones.Types[Index].Id : FString();
		case EUnlockKind::Feature: return Index >= 0 && Index < UnlockFeatureCount ? FString(FeatureIds[Index]) : FString();
		default: return Data.Politics.Policies.IsValidIndex(Index) ? Data.Politics.Policies[Index].Id : FString();
		}
	}

	FUnlockItem& ItemFor(FUnlocksConfig& Config, const FCityData& Data, EUnlockKind Kind, int32 Index)
	{
		const int32 Found = Config.Find(Kind, Index);
		if (Found != INDEX_NONE)
		{
			return Config.Items[Found];
		}
		FUnlockItem& Item = Config.Items.AddDefaulted_GetRef();
		Item.Kind = Kind;
		Item.Index = Index;
		Item.Key = FUnlocksConfig::KeyOf(Kind, IdOf(Data, Kind, Index));
		return Item;
	}

	int32 WorkingCount(const FCitySimulation& Sim, int32 PublicType)
	{
		int32 Count = 0;
		Sim.GetBuildings().ForEach([&Count, PublicType](int32, const FBuilding& B)
		{
			Count += B.PublicType == PublicType && B.bPower && B.bWater && !B.bAbandoned ? 1 : 0;
		});
		return Count;
	}
}

FString FUnlocksConfig::KeyOf(EUnlockKind Kind, const FString& Id)
{
	return FString::Printf(TEXT("%s:%s"), KindIds[FMath::Clamp(static_cast<int32>(Kind), 0, static_cast<int32>(EUnlockKind::Count) - 1)], *Id);
}

bool FUnlocksConfig::Build(const FString& Text, const FCityData& Data, FUnlocksConfig& Out, TArray<FString>& OutErrors)
{
	FUnlocksConfig Config;
	// O que já existia vira requisito: marco das estradas e dos prédios públicos, governos das políticas.
	for (int32 Type = 0; Type < Data.Progression.RoadMilestone.Num(); ++Type)
	{
		if (Data.Progression.RoadMilestone[Type] != INDEX_NONE)
		{
			FUnlockRequirement Requirement;
			Requirement.Type = FUnlockRequirement::EType::Milestone;
			Requirement.Indices.Add(Data.Progression.RoadMilestone[Type]);
			ItemFor(Config, Data, EUnlockKind::Road, Type).Requirements.Add(Requirement);
		}
	}
	for (int32 Type = 0; Type < Data.Progression.PublicMilestone.Num(); ++Type)
	{
		if (Data.Progression.PublicMilestone[Type] != INDEX_NONE)
		{
			FUnlockRequirement Requirement;
			Requirement.Type = FUnlockRequirement::EType::Milestone;
			Requirement.Indices.Add(Data.Progression.PublicMilestone[Type]);
			ItemFor(Config, Data, EUnlockKind::Public, Type).Requirements.Add(Requirement);
		}
	}
	for (int32 Policy = 0; Policy < Data.Politics.Policies.Num(); ++Policy)
	{
		FUnlockRequirement Requirement;
		Requirement.Type = FUnlockRequirement::EType::Government;
		Requirement.Indices = Data.Politics.Policies[Policy].Governments;
		ItemFor(Config, Data, EUnlockKind::Policy, Policy).Requirements.Add(Requirement);
	}

	if (!Text.IsEmpty())
	{
		FDataReader R(UnlocksFile, OutErrors);
		const int32 ErrorsBefore = OutErrors.Num();
		const TSharedPtr<FJsonObject> Root = R.ParseText(Text);
		if (!Root.IsValid())
		{
			return false;
		}
		R.OnlyFields(Root, TEXT(""), { TEXT("itens") });
		TArray<TSharedPtr<FJsonValue>> Items;
		if (R.Array(Root, TEXT(""), TEXT("itens"), 0, 256, Items))
		{
			for (int32 i = 0; i < Items.Num(); ++i)
			{
				const FString ItemPath = FDataReader::Index(TEXT("itens"), i);
				const TSharedPtr<FJsonObject> Item = Items[i].IsValid() ? Items[i]->AsObject() : nullptr;
				if (!Item.IsValid())
				{
					R.Error(ItemPath, TEXT("esperado objeto"));
					continue;
				}
				R.OnlyFields(Item, ItemPath, { TEXT("tipo"), TEXT("id"), TEXT("requisitos") });
				FString KindId, Id;
				R.String(Item, ItemPath, TEXT("tipo"), KindId);
				R.String(Item, ItemPath, TEXT("id"), Id);
				int32 Kind = INDEX_NONE;
				for (int32 k = 0; k < static_cast<int32>(EUnlockKind::Count); ++k)
				{
					Kind = KindId == KindIds[k] ? k : Kind;
				}
				if (Kind == INDEX_NONE)
				{
					R.Error(FDataReader::Join(ItemPath, TEXT("tipo")), FString::Printf(TEXT("\"%s\" não é estrada, predio, zona, politica nem recurso"), *KindId));
					continue;
				}
				const int32 Index = FindIndex(Data, static_cast<EUnlockKind>(Kind), Id);
				if (Index == INDEX_NONE)
				{
					R.Error(FDataReader::Join(ItemPath, TEXT("id")), FString::Printf(TEXT("\"%s\" não existe entre os %s"), *Id, KindIds[Kind]));
					continue;
				}
				FUnlockItem& Target = ItemFor(Config, Data, static_cast<EUnlockKind>(Kind), Index);
				TArray<TSharedPtr<FJsonValue>> Requirements;
				if (!R.Array(Item, ItemPath, TEXT("requisitos"), 1, 16, Requirements))
				{
					continue;
				}
				for (int32 k = 0; k < Requirements.Num(); ++k)
				{
					const FString ReqPath = FDataReader::Index(FDataReader::Join(ItemPath, TEXT("requisitos")), k);
					const TSharedPtr<FJsonObject> Req = Requirements[k].IsValid() ? Requirements[k]->AsObject() : nullptr;
					if (!Req.IsValid())
					{
						R.Error(ReqPath, TEXT("esperado objeto"));
						continue;
					}
					R.OnlyFields(Req, ReqPath, { TEXT("marco"), TEXT("populacao"), TEXT("predio"), TEXT("quantidade"), TEXT("governo") });
					FUnlockRequirement Requirement;
					if (Req->HasField(TEXT("marco")))
					{
						FString MilestoneId;
						R.String(Req, ReqPath, TEXT("marco"), MilestoneId);
						const int32 Milestone = Data.Progression.FindMilestone(MilestoneId);
						if (Milestone == INDEX_NONE)
						{
							R.Error(FDataReader::Join(ReqPath, TEXT("marco")), FString::Printf(TEXT("\"%s\" não está no progressao.json"), *MilestoneId));
							continue;
						}
						Requirement.Type = FUnlockRequirement::EType::Milestone;
						Requirement.Indices.Add(Milestone);
					}
					else if (Req->HasField(TEXT("populacao")))
					{
						Requirement.Type = FUnlockRequirement::EType::Population;
						R.Integer(Req, ReqPath, TEXT("populacao"), 0, 1000000000, Requirement.Value);
					}
					else if (Req->HasField(TEXT("predio")))
					{
						FString BuildingId;
						R.String(Req, ReqPath, TEXT("predio"), BuildingId);
						const int32 Type = Data.Services.FindType(BuildingId);
						if (Type == INDEX_NONE)
						{
							R.Error(FDataReader::Join(ReqPath, TEXT("predio")), FString::Printf(TEXT("\"%s\" não é prédio público"), *BuildingId));
							continue;
						}
						Requirement.Type = FUnlockRequirement::EType::Building;
						Requirement.Indices.Add(Type);
						Requirement.Value = 1;
						if (Req->HasField(TEXT("quantidade")))
						{
							R.Integer(Req, ReqPath, TEXT("quantidade"), 1, 1000, Requirement.Value);
						}
					}
					else if (Req->HasField(TEXT("governo")))
					{
						TArray<FString> Governments;
						R.StringList(Req, ReqPath, TEXT("governo"), 1, Governments);
						Requirement.Type = FUnlockRequirement::EType::Government;
						for (const FString& Government : Governments)
						{
							const int32 Found = Data.Politics.FindGovernment(Government);
							if (Found == INDEX_NONE)
							{
								R.Error(FDataReader::Join(ReqPath, TEXT("governo")), FString::Printf(TEXT("\"%s\" não está no politica.json"), *Government));
								continue;
							}
							Requirement.Indices.Add(Found);
						}
					}
					else
					{
						R.Error(ReqPath, TEXT("precisa de marco, populacao, predio ou governo"));
						continue;
					}
					Target.Requirements.Add(Requirement);
				}
			}
		}
		if (OutErrors.Num() > ErrorsBefore)
		{
			return false;
		}
	}
	Out = MoveTemp(Config);
	return true;
}

bool FUnlocks::Meets(const FUnlockRequirement& Requirement, const FUnlockItem& Item, const FCitySimulation& Sim) const
{
	switch (Requirement.Type)
	{
	case FUnlockRequirement::EType::Milestone:
		return Requirement.Indices.Num() == 0 || Sim.GetProgression().GetReached() >= Requirement.Indices[0];
	case FUnlockRequirement::EType::Population:
		return Sim.GetProgression().GetBestPopulation() >= Requirement.Value;
	case FUnlockRequirement::EType::Building:
		return Latched.Contains(Item.Key) || (Requirement.Indices.Num() > 0 && WorkingCount(Sim, Requirement.Indices[0]) >= Requirement.Value);
	default:
		return Requirement.Indices.Contains(Sim.GetPolitics().GetGovernment());
	}
}

bool FUnlocks::IsUnlocked(EUnlockKind Kind, int32 Index, const FCitySimulation& Sim) const
{
	// Sandbox com tudo liberado (11.3).
	if (Sim.GetOptions().Sandbox.AllUnlocked())
	{
		return true;
	}
	const FUnlocksConfig& Config = Sim.GetData().Unlocks;
	const int32 Found = Config.Find(Kind, Index);
	if (Found == INDEX_NONE)
	{
		return true;
	}
	const FUnlockItem& Item = Config.Items[Found];
	if (Forced.Contains(Item.Key))
	{
		return true;
	}
	for (const FUnlockRequirement& Requirement : Item.Requirements)
	{
		if (!Meets(Requirement, Item, Sim))
		{
			return false;
		}
	}
	return true;
}

FText FUnlocks::MissingReason(EUnlockKind Kind, int32 Index, const FCitySimulation& Sim) const
{
	const FCityData& Data = Sim.GetData();
	const int32 Found = Data.Unlocks.Find(Kind, Index);
	if (Found == INDEX_NONE)
	{
		return FText::GetEmpty();
	}
	const FUnlockItem& Item = Data.Unlocks.Items[Found];
	for (const FUnlockRequirement& Requirement : Item.Requirements)
	{
		if (Meets(Requirement, Item, Sim))
		{
			continue;
		}
		switch (Requirement.Type)
		{
		case FUnlockRequirement::EType::Milestone:
			return FProgression::LockedReason(Data, Requirement.Indices[0]);
		case FUnlockRequirement::EType::Population:
			return FText::Format(LOCTEXT("PrecisaPopulacao", "liberado com {0} habitantes"), QuadraText::Number(Requirement.Value));
		case FUnlockRequirement::EType::Building:
		{
			const FPublicBuildingType& Type = Data.Services.Types[Requirement.Indices[0]];
			return FText::Format(LOCTEXT("PrecisaPredio", "precisa de {0} x {1} funcionando"), QuadraText::Number(Requirement.Value),
				QuadraText::Name(TEXT("servicos"), Type.Id, Type.Name));
		}
		default:
		{
			TArray<FText> Names;
			for (const int32 Government : Requirement.Indices)
			{
				if (Data.Politics.Governments.IsValidIndex(Government))
				{
					Names.Add(QuadraText::Name(TEXT("governos"), Data.Politics.Governments[Government].Id, Data.Politics.Governments[Government].Name));
				}
			}
			return FText::Format(LOCTEXT("SoNoGoverno", "só no governo {0}"), FText::Join(LOCTEXT("Ou", " ou "), Names));
		}
		}
	}
	return FText::GetEmpty();
}

TArray<FString> FUnlocks::DailyUpdate(const FCitySimulation& Sim)
{
	TArray<FString> New;
	for (const FUnlockItem& Item : Sim.GetData().Unlocks.Items)
	{
		bool bHasBuilding = false;
		bool bAll = true;
		for (const FUnlockRequirement& Requirement : Item.Requirements)
		{
			if (Requirement.Type == FUnlockRequirement::EType::Building)
			{
				bHasBuilding = true;
				bAll &= Requirement.Indices.Num() > 0 && WorkingCount(Sim, Requirement.Indices[0]) >= Requirement.Value;
			}
		}
		if (bHasBuilding && bAll && !Latched.Contains(Item.Key))
		{
			Latched.Add(Item.Key);
			New.Add(Item.Key);
			UE_LOG(LogCity, Log, TEXT("Desbloqueio: %s liberado pelo prédio"), *Item.Key);
		}
	}
	return New;
}

bool FUnlocks::IsValidKey(const FString& Key, const FCityData& Data)
{
	FString KindId, Id;
	if (!Key.Split(TEXT(":"), &KindId, &Id))
	{
		return false;
	}
	for (int32 Kind = 0; Kind < static_cast<int32>(EUnlockKind::Count); ++Kind)
	{
		if (KindId == KindIds[Kind] && FindIndex(Data, static_cast<EUnlockKind>(Kind), Id) != INDEX_NONE)
		{
			return true;
		}
	}
	return false;
}

bool FUnlocks::Force(const FString& Key, const FCityData& Data)
{
	if (!IsValidKey(Key, Data))
	{
		return false;
	}
	Forced.Add(Key);
	UE_LOG(LogCity, Log, TEXT("Desbloqueio: %s liberado à mão"), *Key);
	return true;
}

void FUnlocks::WriteState(FArchive& Ar) const
{
	TArray<FString> L = Latched.Array();
	TArray<FString> F = Forced.Array();
	L.Sort();
	F.Sort();
	Ar << L << F;
}

void FUnlocks::SerializeSave(FArchive& Ar, int32 Version)
{
	TArray<FString> L = Latched.Array();
	TArray<FString> F = Forced.Array();
	L.Sort();
	F.Sort();
	Ar << L << F;
	if (Ar.IsLoading())
	{
		Latched = TSet<FString>(L);
		Forced = TSet<FString>(F);
		if (Version < 2)
		{
			// Save de antes do M18: impostos, políticas, governo, empréstimo e exército já estavam abertos.
			for (int32 f = 0; f < UnlockFeatureCount; ++f)
			{
				Forced.Add(FUnlocksConfig::KeyOf(EUnlockKind::Feature, FeatureIds[f]));
			}
		}
	}
}

const TCHAR* UnlockFeatureId(EUnlockFeature Feature)
{
	return FeatureIds[FMath::Clamp(static_cast<int32>(Feature), 0, UnlockFeatureCount - 1)];
}

#undef LOCTEXT_NAMESPACE
