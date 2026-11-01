#include "WorldOptions.h"
#include "CityData.h"
#include "DataReader.h"
#include "Serialization/Archive.h"

namespace
{
	const TCHAR* DifficultyFile = TEXT("dificuldade.json");
	const TCHAR* FieldIds[FDifficulty::FieldCount] = {
		TEXT("receita_impostos"), TEXT("imigracao"), TEXT("emigracao"), TEXT("custo_construcao"), TEXT("custo_manutencao"),
		TEXT("dinheiro_inicial"), TEXT("custo_terrenos"), TEXT("sensibilidade_felicidade"), TEXT("limiar_revolta"), TEXT("juros_emprestimo") };
	// Limites da tela de Personalizado e do leitor: de um quarto a quatro vezes, o dinheiro de zero a dez vezes.
	const double FieldMins[FDifficulty::FieldCount] = { 0.25, 0.25, 0.25, 0.25, 0.25, 0.0, 0.25, 0.25, 0.5, 0.0 };
	const double FieldMaxs[FDifficulty::FieldCount] = { 4.0, 4.0, 4.0, 4.0, 4.0, 10.0, 4.0, 4.0, 2.0, 4.0 };
	const TCHAR* ReliefIds[static_cast<int32>(EReliefKind::Count)] = { TEXT("normal"), TEXT("planicie"), TEXT("montanhoso"), TEXT("rio"), TEXT("lagos") };

	int64 Scale(int64 Value, double By) { return FMath::RoundToInt64(Value * By); }
}

double& FDifficulty::Field(int32 Index)
{
	switch (FMath::Clamp(Index, 0, FieldCount - 1))
	{
	case 0: return TaxIncome;
	case 1: return Immigration;
	case 2: return Emigration;
	case 3: return BuildCost;
	case 4: return Upkeep;
	case 5: return StartMoney;
	case 6: return PlotCost;
	case 7: return Happiness;
	case 8: return UnrestThreshold;
	default: return LoanInterest;
	}
}

const TCHAR* FDifficulty::FieldId(int32 Index) { return FieldIds[FMath::Clamp(Index, 0, FieldCount - 1)]; }
double FDifficulty::FieldMin(int32 Index) { return FieldMins[FMath::Clamp(Index, 0, FieldCount - 1)]; }
double FDifficulty::FieldMax(int32 Index) { return FieldMaxs[FMath::Clamp(Index, 0, FieldCount - 1)]; }

bool FDifficulty::SameValues(const FDifficulty& Other) const
{
	for (int32 i = 0; i < FieldCount; ++i)
	{
		if (!FMath::IsNearlyEqual(Field(i), Other.Field(i), 1e-6))
		{
			return false;
		}
	}
	return true;
}

FArchive& operator<<(FArchive& Ar, FDifficulty& D)
{
	Ar << D.Id << D.Name;
	for (int32 i = 0; i < FDifficulty::FieldCount; ++i)
	{
		Ar << D.Field(i);
	}
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSandboxOptions& S)
{
	Ar << S.bEnabled << S.bInfiniteMoney << S.bAllUnlocked << S.bAllPlots << S.bNoGameOver << S.bWeatherControl << S.HourOffset;
	return Ar;
}

bool FDifficultyConfig::Parse(const FString& Text, FDifficultyConfig& Out, TArray<FString>& OutErrors)
{
	FDifficultyConfig C;
	FDataReader R(DifficultyFile, OutErrors);
	const int32 ErrorsBefore = OutErrors.Num();
	const TSharedPtr<FJsonObject> Root = R.ParseText(Text);
	if (!Root.IsValid())
	{
		return false;
	}
	R.OnlyFields(Root, TEXT(""), { TEXT("padrao"), TEXT("predefinicoes") });
	TArray<TSharedPtr<FJsonValue>> Items;
	if (R.Array(Root, TEXT(""), TEXT("predefinicoes"), 1, 16, Items))
	{
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			const FString P = FDataReader::Index(TEXT("predefinicoes"), i);
			const TSharedPtr<FJsonObject> Item = Items[i].IsValid() ? Items[i]->AsObject() : nullptr;
			if (!Item.IsValid())
			{
				R.Error(P, TEXT("esperado objeto"));
				continue;
			}
			R.OnlyFields(Item, P, { TEXT("id"), TEXT("nome"), FieldIds[0], FieldIds[1], FieldIds[2], FieldIds[3], FieldIds[4], FieldIds[5], FieldIds[6], FieldIds[7],
				FieldIds[8], FieldIds[9] });
			FDifficulty D;
			R.String(Item, P, TEXT("id"), D.Id);
			R.String(Item, P, TEXT("nome"), D.Name);
			for (int32 f = 0; f < FDifficulty::FieldCount; ++f)
			{
				R.Number(Item, P, FieldIds[f], FieldMins[f], FieldMaxs[f], D.Field(f));
			}
			if (C.Find(D.Id) != INDEX_NONE)
			{
				R.Error(FDataReader::Join(P, TEXT("id")), FString::Printf(TEXT("\"%s\" repetido"), *D.Id));
			}
			C.Presets.Add(D);
		}
	}
	FString DefaultId;
	if (R.String(Root, TEXT(""), TEXT("padrao"), DefaultId))
	{
		C.Default = C.Find(DefaultId);
		if (C.Default == INDEX_NONE)
		{
			R.Error(TEXT("padrao"), FString::Printf(TEXT("\"%s\" não está nas predefinições"), *DefaultId));
		}
	}
	if (OutErrors.Num() > ErrorsBefore)
	{
		return false;
	}
	Out = MoveTemp(C);
	return true;
}

FWorldOptions FWorldOptions::Defaults(const FCityData& Data)
{
	FWorldOptions Options;
	Options.Seed = Data.General.Seed;
	Options.Difficulty = Data.Difficulty.DefaultPreset();
	return Options;
}

const TCHAR* FWorldOptions::ReliefId(EReliefKind Kind)
{
	return ReliefIds[FMath::Clamp(static_cast<int32>(Kind), 0, static_cast<int32>(EReliefKind::Count) - 1)];
}

void FWorldOptions::ApplyTo(FCityData& D) const
{
	const FDifficulty& X = Difficulty;
	// Receita e migração.
	D.Economy.TaxableIncomePerHousehold *= X.TaxIncome;
	D.Economy.TaxableIncomePerJob *= X.TaxIncome;
	D.Economy.MoveInPerDay = FMath::Min(1.0, D.Economy.MoveInPerDay * X.Immigration);
	D.Economy.LeavePerDay = FMath::Min(1.0, D.Economy.LeavePerDay * X.Emigration);
	// Obra: estrada, prédio público, controle de cruzamento, ônibus, pedágio e condomínio.
	for (FRoadType& Type : D.Roads.Types)
	{
		Type.CostPerM *= X.BuildCost;
		Type.UpkeepPerMMonth *= X.Upkeep;
	}
	for (FPublicBuildingType& Type : D.Services.Types)
	{
		Type.Cost = Scale(Type.Cost, X.BuildCost);
		Type.UpkeepPerMonth *= X.Upkeep;
	}
	for (FBuildingType& Type : D.Buildings.Types)
	{
		Type.UpkeepPerMonth *= X.Upkeep;
	}
	FTrafficConfig& T = D.Traffic;
	T.SignalCost *= X.BuildCost;
	T.StopCost *= X.BuildCost;
	T.YieldCost *= X.BuildCost;
	for (double& Cost : T.RoundaboutCost)
	{
		Cost *= X.BuildCost;
	}
	T.CrossingCost *= X.BuildCost;
	T.SignalTimingCost *= X.BuildCost;
	T.Bus.StopCost *= X.BuildCost;
	T.Bus.LineCost *= X.BuildCost;
	T.Bus.BusCostPerMonth *= X.Upkeep;
	T.Toll.Cost *= X.BuildCost;
	D.Economy.CondoBaseCost *= X.BuildCost;
	D.Economy.CondoWallCostPerM *= X.BuildCost;
	D.Economy.CondoCostPerHousehold *= X.Upkeep;
	// Começo, terrenos e banco.
	D.General.StartMoney = Scale(D.General.StartMoney, X.StartMoney);
	D.Plots.BasePrice = Scale(D.Plots.BasePrice, X.PlotCost);
	for (FEconomyConfig::FLoanOption& Loan : D.Economy.LoanOptions)
	{
		Loan.MonthlyRate *= X.LoanInterest;
	}
	// Felicidade e aprovação: quanto cada coisa pesa; a revolta: a aprovação abaixo da qual a agitação cresce.
	FPoliticsConfig& P = D.Politics;
	P.HappinessPerService *= X.Happiness;
	P.HappinessNoUtility *= X.Happiness;
	P.HappinessUnemployment *= X.Happiness;
	P.HappinessPerTaxPoint *= X.Happiness;
	P.HappinessPerPollution *= X.Happiness;
	P.HappinessPerCrime *= X.Happiness;
	D.LandValue.SickHappiness *= X.Happiness;
	P.ApprovalPerTaxPoint *= X.Happiness;
	P.ApprovalInRed *= X.Happiness;
	for (FGovernmentType& Government : P.Governments)
	{
		Government.HappinessWeight *= X.Happiness;
		Government.UnrestBelow = FMath::Clamp(Government.UnrestBelow * X.UnrestThreshold, 0.0, 0.95);
	}

	// Clima: o ciclo da luz e a duração de cada tempo andam juntos; chuva e neve pesam mais ou menos no sorteio.
	if (!FMath::IsNearlyEqual(DayLength, 1.0))
	{
		D.General.LightCycleSteps = FMath::Max(600, FMath::RoundToInt32(D.General.LightCycleSteps * DayLength));
		D.Weather.MinSteps = FMath::Max(60, FMath::RoundToInt32(D.Weather.MinSteps * DayLength));
		D.Weather.MaxSteps = FMath::Max(D.Weather.MinSteps, FMath::RoundToInt32(D.Weather.MaxSteps * DayLength));
		D.Weather.TransitionSteps = FMath::Max(30, FMath::RoundToInt32(D.Weather.TransitionSteps * DayLength));
	}
	for (FWeatherState& State : D.Weather.States)
	{
		const double By = State.Snow > 0.0 ? Snow : State.Rain > 0.0 ? Rain : 1.0;
		for (double& Weight : State.MonthWeight)
		{
			Weight *= By;
		}
	}

	// Mapa: mesmo tamanho de terreno, mais ou menos terrenos por lado.
	if (PlotsPerSide > 0 && D.Plots.Side > 0 && PlotsPerSide != D.Plots.Side)
	{
		const double PlotM = D.General.MapSizeM() / D.Plots.Side;
		D.Plots.Side = PlotsPerSide;
		D.General.CellsPerSide = FMath::RoundToInt32(PlotM * PlotsPerSide / D.General.CellSizeM);
	}
	// Relevo: o que o gerador já faz, com mais ou menos força.
	FTerrainConfig& Terrain = D.Terrain;
	switch (Relief)
	{
	case EReliefKind::Plains:
		Terrain.MaxHeightM *= 0.3;
		break;
	case EReliefKind::Mountains:
		Terrain.MaxHeightM *= 1.7;
		break;
	case EReliefKind::River:
		Terrain.RiverMinFlow = FMath::Max(1, FMath::RoundToInt32(Terrain.RiverMinFlow * 0.6));
		break;
	case EReliefKind::Lakes:
		Terrain.LakeMinCells = FMath::Max(1, FMath::RoundToInt32(Terrain.LakeMinCells * 0.25));
		Terrain.LakeMinDepthM *= 0.5;
		break;
	default:
		break;
	}
	// Recursos: mais estoque por célula e mais chão que serve para extrair.
	if (!FMath::IsNearlyEqual(Resources, 1.0))
	{
		for (double& Stock : D.Trade.StockPerCell)
		{
			Stock *= Resources;
		}
		D.Trade.MinResource = FMath::Clamp(D.Trade.MinResource / FMath::Sqrt(FMath::Max(Resources, 0.05)), 0.05, 0.95);
	}
}

void FWorldOptions::Serialize(FArchive& Ar, int32 Version)
{
	uint8 ReliefByte = static_cast<uint8>(Relief);
	Ar << CityName << Seed << PlotsPerSide << ReliefByte << Resources << DayLength << NightShare << Rain << Snow << Difficulty << Sandbox << StartPlot;
	if (Ar.IsLoading())
	{
		Relief = ReliefByte < static_cast<uint8>(EReliefKind::Count) ? static_cast<EReliefKind>(ReliefByte) : EReliefKind::Normal;
	}
}
