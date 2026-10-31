#include "LandPlots.h"
#include "CityData.h"
#include "DataReader.h"
#include "Math/RandomStream.h"

#define LOCTEXT_NAMESPACE "Quadra.Terrenos"

bool FPlotsConfig::Parse(const FString& Text, FPlotsConfig& Out, TArray<FString>& OutErrors)
{
	FDataReader R(TEXT("terrenos.json"), OutErrors);
	const int32 Before = OutErrors.Num();
	const TSharedPtr<FJsonObject> Root = R.ParseText(Text);
	if (!Root.IsValid())
	{
		return false;
	}
	FPlotsConfig C;
	R.OnlyFields(Root, TEXT(""), { TEXT("lado"), TEXT("preco_base"), TEXT("aumento_por_compra"), TEXT("vilarejo"), TEXT("perfil_do_meio"), TEXT("perfis") });
	R.Integer32(Root, TEXT(""), TEXT("lado"), 1, 15, C.Side);
	if (C.Side % 2 == 0)
	{
		R.Error(TEXT("lado"), TEXT("precisa ser ímpar (a partida começa no terreno do meio)"));
	}
	R.Integer(Root, TEXT(""), TEXT("preco_base"), 0, 1000000000, C.BasePrice);
	R.Number(Root, TEXT(""), TEXT("aumento_por_compra"), 1.0, 10.0, C.PriceGrowth);
	TSharedPtr<FJsonObject> Village;
	if (R.Object(Root, TEXT(""), TEXT("vilarejo"), Village))
	{
		R.OnlyFields(Village, TEXT("vilarejo"), { TEXT("raio_m"), TEXT("relevo_fracao") });
		R.Number(Village, TEXT("vilarejo"), TEXT("raio_m"), 0.0, 2000.0, C.VillageRadiusM);
		R.Number(Village, TEXT("vilarejo"), TEXT("relevo_fracao"), 0.0, 1.0, C.VillageRelief);
	}
	TArray<TSharedPtr<FJsonValue>> Items;
	if (R.Array(Root, TEXT(""), TEXT("perfis"), 1, 64, Items))
	{
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			const FString Path = FString::Printf(TEXT("perfis[%d]"), i);
			const TSharedPtr<FJsonObject>* Item = nullptr;
			if (!Items[i]->TryGetObject(Item))
			{
				R.Error(Path, TEXT("esperado objeto"));
				continue;
			}
			FPlotProfile Profile;
			R.OnlyFields(*Item, Path, { TEXT("id"), TEXT("nome"), TEXT("relevo"), TEXT("recursos") });
			R.String(*Item, Path, TEXT("id"), Profile.Id);
			R.String(*Item, Path, TEXT("nome"), Profile.Name);
			R.Number(*Item, Path, TEXT("relevo"), 0.1, 4.0, Profile.Relief);
			TSharedPtr<FJsonObject> Scales;
			if (R.Object(*Item, Path, TEXT("recursos"), Scales))
			{
				const FString ScalePath = FDataReader::Join(Path, TEXT("recursos"));
				R.OnlyFields(Scales, ScalePath, { TEXT("fertilidade"), TEXT("madeira"), TEXT("minerio"), TEXT("petroleo"), TEXT("agua_subterranea") });
				for (int32 k = 0; k < ResourceCount; ++k)
				{
					R.Number(Scales, ScalePath, ResourceId(static_cast<EResource>(k)), 0.0, 10.0, Profile.ResourceScale[k]);
				}
			}
			if (C.FindProfile(Profile.Id) != INDEX_NONE)
			{
				R.Error(Path, FString::Printf(TEXT("perfil \"%s\" repetido"), *Profile.Id));
			}
			C.Profiles.Add(Profile);
		}
	}
	FString Center;
	if (R.String(Root, TEXT(""), TEXT("perfil_do_meio"), Center))
	{
		C.CenterProfile = C.FindProfile(Center);
		if (C.CenterProfile == INDEX_NONE)
		{
			R.Error(TEXT("perfil_do_meio"), FString::Printf(TEXT("perfil \"%s\" não existe"), *Center));
			C.CenterProfile = 0;
		}
	}
	if (OutErrors.Num() > Before)
	{
		return false;
	}
	Out = MoveTemp(C);
	return true;
}

void FLandPlots::Reset(const FPlotsConfig& Config, const FGeneralConfig& General, int32 Seed, int32 InHomePlot)
{
	Side = FMath::Max(1, Config.Side);
	HalfSizeM = General.MapSizeM() * 0.5;
	PlotSizeM = General.MapSizeM() / Side;
	Owned.Init(0, Side * Side);
	Profiles.Init(Config.CenterProfile, Side * Side);
	HomePlot = InHomePlot >= 0 && InHomePlot < Side * Side ? InHomePlot : CenterPlot();
	// Perfil de cada terreno pela semente da partida (o do meio é sempre o mesmo).
	FRandomStream Random(Seed ^ 0x7E44A105);
	for (int32 Plot = 0; Plot < Num(); ++Plot)
	{
		if (Plot != HomePlot && Config.Profiles.Num() > 0)
		{
			Profiles[Plot] = Random.RandRange(0, Config.Profiles.Num() - 1);
		}
	}
	OwnedCount = 0;
	// Um terreno só (dados de teste): o mapa inteiro já é seu.
	SetOwned(HomePlot, true);
	++Version;
}

int32 FLandPlots::PlotAt(const FVector2D& PointM) const
{
	if (Side <= 1)
	{
		return FMath::Abs(PointM.X) <= HalfSizeM && FMath::Abs(PointM.Y) <= HalfSizeM ? 0 : INDEX_NONE;
	}
	const int32 X = FMath::FloorToInt32((PointM.X + HalfSizeM) / PlotSizeM);
	const int32 Y = FMath::FloorToInt32((PointM.Y + HalfSizeM) / PlotSizeM);
	if (X < 0 || Y < 0 || X >= Side || Y >= Side)
	{
		// A borda do mapa conta como do terreno da borda (a estrada encaixa nela).
		const bool bOnEdge = FMath::Abs(PointM.X) <= HalfSizeM + 0.01 && FMath::Abs(PointM.Y) <= HalfSizeM + 0.01;
		return bOnEdge ? IndexOf(FMath::Clamp(X, 0, Side - 1), FMath::Clamp(Y, 0, Side - 1)) : INDEX_NONE;
	}
	return IndexOf(X, Y);
}

FBox2D FLandPlots::Bounds(int32 Plot) const
{
	const FIntPoint C = CoordOf(Plot);
	const FVector2D Min(C.X * PlotSizeM - HalfSizeM, C.Y * PlotSizeM - HalfSizeM);
	return FBox2D(Min, Min + FVector2D(PlotSizeM, PlotSizeM));
}

FVector2D FLandPlots::Center(int32 Plot) const
{
	return Bounds(Plot).GetCenter();
}

bool FLandPlots::IsNeighborOfOwned(int32 Plot) const
{
	const FIntPoint C = CoordOf(Plot);
	const FIntPoint Around[4] = { { C.X - 1, C.Y }, { C.X + 1, C.Y }, { C.X, C.Y - 1 }, { C.X, C.Y + 1 } };
	for (const FIntPoint& A : Around)
	{
		if (A.X >= 0 && A.Y >= 0 && A.X < Side && A.Y < Side && IsOwned(IndexOf(A.X, A.Y)))
		{
			return true;
		}
	}
	return false;
}

int64 FLandPlots::NextPrice(const FPlotsConfig& Config) const
{
	return FMath::RoundToInt64(Config.BasePrice * FMath::Pow(Config.PriceGrowth, static_cast<double>(FMath::Max(0, OwnedCount - 1))));
}

bool FLandPlots::CanBuy(int32 Plot, int32 Allowed, FText& OutReason) const
{
	if (!Owned.IsValidIndex(Plot))
	{
		OutReason = LOCTEXT("ForaDoMapa", "fora do mapa");
		return false;
	}
	if (IsOwned(Plot))
	{
		OutReason = LOCTEXT("JaESeu", "esse terreno já é seu");
		return false;
	}
	if (!IsNeighborOfOwned(Plot))
	{
		OutReason = LOCTEXT("NaoEncosta", "só dá para comprar terreno vizinho de um seu");
		return false;
	}
	if (OwnedCount >= Allowed)
	{
		OutReason = FText::Format(LOCTEXT("MarcoTerrenos", "a cidade ainda não pode ter mais de {0} terreno(s): cresça até o próximo marco"), Allowed);
		return false;
	}
	return true;
}

void FLandPlots::SetOwned(int32 Plot, bool bOwned)
{
	if (!Owned.IsValidIndex(Plot) || IsOwned(Plot) == bOwned)
	{
		return;
	}
	Owned[Plot] = bOwned ? 1 : 0;
	OwnedCount += bOwned ? 1 : -1;
	++Version;
}

FTerrainRegions FLandPlots::MakeRegions(const FPlotsConfig& Config) const
{
	FTerrainRegions R;
	if (Side <= 1 || Config.Profiles.Num() == 0)
	{
		return R;
	}
	R.Side = Side;
	R.PlotSizeM = PlotSizeM;
	R.VillageRadiusM = Config.VillageRadiusM;
	R.VillageRelief = Config.VillageRelief;
	R.HomePlot = GetHomePlot();
	R.Relief.Init(1.f, Num());
	R.ResourceScale.Init(1.f, Num() * ResourceCount);
	for (int32 Plot = 0; Plot < Num(); ++Plot)
	{
		const FPlotProfile& Profile = Config.Profiles[FMath::Clamp(Profiles[Plot], 0, Config.Profiles.Num() - 1)];
		R.Relief[Plot] = static_cast<float>(Profile.Relief);
		for (int32 k = 0; k < ResourceCount; ++k)
		{
			R.ResourceScale[Plot * ResourceCount + k] = static_cast<float>(Profile.ResourceScale[k]);
		}
	}
	return R;
}

uint32 FLandPlots::Hash() const
{
	uint32 H = FCrc::MemCrc32(Owned.GetData(), Owned.Num());
	return FCrc::MemCrc32(Profiles.GetData(), Profiles.Num() * sizeof(int32), H);
}

void FLandPlots::SerializeSave(FArchive& Ar)
{
	Ar << Side << PlotSizeM << HalfSizeM << Owned << Profiles;
	if (Ar.IsLoading())
	{
		if (Owned.Num() != Side * Side || Profiles.Num() != Side * Side)
		{
			Ar.SetError();
			return;
		}
		OwnedCount = 0;
		for (const uint8 Bit : Owned)
		{
			OwnedCount += Bit ? 1 : 0;
		}
		++Version;
	}
}

#undef LOCTEXT_NAMESPACE
