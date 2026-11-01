#include "QuadraMapRenderer.h"
#include "Transit.h"
#include "Education.h"
#include "QuadraCitySubsystem.h"
#include "QuadraTerrainRenderer.h"
#include "QuadraWorldVisuals.h"
#include "QuadraZoneRenderer.h"
#include "EngineUtils.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"

AQuadraMapRenderer::AQuadraMapRenderer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
}

void AQuadraMapRenderer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>();
	if (!City || !City->IsReady())
	{
		return;
	}
	if (!Visuals)
	{
		for (TActorIterator<AQuadraWorldVisuals> It(GetWorld()); It; ++It)
		{
			Visuals = *It;
			break;
		}
		if (!Visuals)
		{
			return;
		}
	}
	if (!Zones)
	{
		for (TActorIterator<AQuadraZoneRenderer> It(GetWorld()); It; ++It)
		{
			Zones = *It;
			break;
		}
	}
	const EQuadraMap Map = City->GetMapMode();
	const bool bShow = Map != EQuadraMap::None && Map != EQuadraMap::Traffic;
	const FLandValueGrid& Grid = City->GetSim().GetLandValue();
	// O mapa dos terrenos muda com a compra e com o marco (o que dá para comprar).
	const int64 TerrainVersion = City->GetSim().GetTerrain().GetVersion() * 1000 + City->GetSim().GetPlots().GetVersion() * 16 + City->GetSim().GetPlotsAllowed()
		+ ((Map == EQuadraMap::Happiness || Map == EQuadraMap::Approval) ? City->GetSim().GetClock().GetDayIndex() * 7919 : 0);
	if (bShow && (Map != SeenMap || Grid.GetVersion() != SeenVersion || TerrainVersion != SeenTerrainVersion || !Texture || Size != Grid.GetSize()))
	{
		Rebuild(*City, Map);
		SeenMap = Map;
		SeenVersion = Grid.GetVersion();
		SeenTerrainVersion = TerrainVersion;
	}
	if (bShow != bWasShowing || bShow)
	{
		const double HalfExtentUU = Grid.GetSize() * Grid.GetCellM() * 0.5 * QuadraUnitsPerMeter;
		const float Strength = bShow ? static_cast<float>(City->GetPresentation().Visual.MapStrength) : 0.f;
		Visuals->SetOverlay(Texture, Strength, HalfExtentUU);
		for (TActorIterator<AQuadraTerrainRenderer> It(GetWorld()); It; ++It)
		{
			It->SetOverlay(Texture, Strength, HalfExtentUU);
		}
		if (Zones)
		{
			Zones->SetShowZoned(!bShow);
		}
		bWasShowing = bShow;
	}
	if (!bShow)
	{
		SeenMap = EQuadraMap::None;
	}
}

void AQuadraMapRenderer::Rebuild(const UQuadraCitySubsystem& City, EQuadraMap Map)
{
	const FLandValueGrid& Grid = City.GetSim().GetLandValue();
	const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
	const FCityData& Data = City.GetSim().GetData();
	Size = Grid.GetSize();
	if (!Texture || Texture->GetSizeX() != Size)
	{
		Texture = UTexture2D::CreateTransient(Size, Size, PF_B8G8R8A8, TEXT("MapaNoChao"));
		Texture->Filter = TF_Bilinear;
		Texture->SRGB = true;
		Texture->AddressX = TA_Clamp;
		Texture->AddressY = TA_Clamp;
		Texture->UpdateResource();
	}
	Pixels.SetNumUninitialized(Size * Size);
	// Classe (moradores de cada uma) e nível médio dos prédios de zona em cada pedaço (M14).
	TArray<int64> ClassPeople;
	TArray<double> LevelSum;
	TArray<int32> LevelCount;
	if (Map == EQuadraMap::CitizenClass || Map == EQuadraMap::BuildingLevel)
	{
		ClassPeople.Init(0, Size * Size * 3);
		LevelSum.Init(0.0, Size * Size);
		LevelCount.Init(0, Size * Size);
		City.GetSim().GetBuildings().ForEach([&](int32, const FBuilding& B)
		{
			const int32 Cell = Grid.CellOf(B.Center);
			if (Cell == INDEX_NONE || B.IsPublic() || B.bAbandoned || !Data.Buildings.Types.IsValidIndex(B.Type))
			{
				return;
			}
			const FBuildingType& Type = Data.Buildings.Types[B.Type];
			if (Type.Households > 0)
			{
				ClassPeople[Cell * 3 + FMath::Clamp(B.Class, 0, 2)] += FMath::Max(1, B.Occupants);
			}
			LevelSum[Cell] += Type.Level;
			++LevelCount[Cell];
		});
	}
	// Educação (M17): nível médio dos adultos por pedaço, vagas abertas por pedaço e escola ao alcance de cada lote.
	TArray<double> EduSum, EduWeight, OpenJobs, AllJobs;
	TArray<uint8> SchoolBits;
	const bool bEducationMap = Map == EQuadraMap::Education || Map == EQuadraMap::OpenJobs
		|| (Map >= EQuadraMap::SchoolPrimary && Map <= EQuadraMap::SchoolPost);
	if (bEducationMap)
	{
		const FEducationSystem& Education = City.GetSim().GetEducation();
		const FCityStats& Stats = City.GetSim().GetEconomy().GetStats();
		EduSum.Init(0.0, Size * Size);
		EduWeight.Init(0.0, Size * Size);
		OpenJobs.Init(0.0, Size * Size);
		AllJobs.Init(0.0, Size * Size);
		SchoolBits.Init(0, Size * Size);
		City.GetSim().GetBuildings().ForEach([&](int32 Index, const FBuilding& B)
		{
			const int32 Cell = Grid.CellOf(B.Center);
			if (Cell == INDEX_NONE || B.IsPublic() || B.bAbandoned || !Data.Buildings.Types.IsValidIndex(B.Type))
			{
				return;
			}
			if (const FCohort* C = Education.Find(Index))
			{
				for (int32 l = 0; l < EducationLevelCount; ++l)
				{
					EduSum[Cell] += C->Adults(l) * l;
					EduWeight[Cell] += C->Adults(l);
				}
			}
			const FBuildingType& Type = Data.Buildings.Types[B.Type];
			if (Type.Jobs > 0)
			{
				// A vaga aberta do prédio: a parte livre das vagas do nível que ele pede, na cidade.
				const int32 Role = FMath::Clamp(static_cast<int32>(Data.Zones.Types.IsValidIndex(B.Zone) ? Data.Zones.Types[B.Zone].Role : EZoneRole::Housing), 0, 3);
				const int32 Level = FMath::Clamp(Data.Education.MinEducation[Role][FMath::Clamp(Type.Level, 1, 5) - 1], 0, EducationLevelCount - 1);
				const double Free = Stats.JobsByLevel[Level] > 0 ? static_cast<double>(Stats.FreeJobsByLevel[Level]) / Stats.JobsByLevel[Level] : 0.0;
				OpenJobs[Cell] += Type.Jobs * Free;
				AllJobs[Cell] += Type.Jobs;
			}
		});
		City.GetSim().GetZones().ForEachCell([&](int32 Index, const FZoneCell& Lot)
		{
			const int32 Cell = Grid.CellOf(Lot.Center);
			if (Cell != INDEX_NONE)
			{
				SchoolBits[Cell] |= Education.SchoolsAtLot(Index);
			}
		});
	}
	// Esgoto (M15): a parte dos prédios de zona de cada pedaço que tem a rede.
	TArray<int32> SewageServed;
	TArray<int32> SewageCount;
	if (Map == EQuadraMap::Sewage)
	{
		SewageServed.Init(0, Size * Size);
		SewageCount.Init(0, Size * Size);
		City.GetSim().GetBuildings().ForEach([&](int32, const FBuilding& B)
		{
			const int32 Cell = Grid.CellOf(B.Center);
			if (Cell != INDEX_NONE && !B.IsPublic() && !B.bAbandoned)
			{
				SewageServed[Cell] += B.bSewage ? 1 : 0;
				++SewageCount[Cell];
			}
		});
	}
	// Ônibus (M16): os pontos que têm linha; o pedaço é coberto se o centro dele está a até a caminhada do ponto.
	TArray<FVector2D> LineStops;
	if (Map == EQuadraMap::Transit)
	{
		const FTransitSystem& Transit = City.GetSim().GetTransit();
		for (int32 L = 0; L < Transit.NumLineSlots(); ++L)
		{
			if (Transit.IsLineAlive(L))
			{
				for (const int32 Stop : Transit.GetLine(L).Stops)
				{
					LineStops.AddUnique(Transit.GetStop(Stop).Point);
				}
			}
		}
	}
	// Onde há lote (célula de zona, pintada ou não): o valor só pinta ali, não no mapa vazio.
	TArray<bool> HasLots;
	HasLots.Init(false, Size * Size);
	City.GetSim().GetZones().ForEachCell([&](int32, const FZoneCell& Lot)
	{
		const int32 Cell = Grid.CellOf(Lot.Center);
		if (Cell != INDEX_NONE)
		{
			HasLots[Cell] = true;
		}
	});
	for (int32 Cell = 0; Cell < Size * Size; ++Cell)
	{
		FLinearColor Color = FLinearColor::Transparent;
		switch (Map)
		{
		case EQuadraMap::LandValue:
			Color = Visual.ValueRamp.Eval(Grid.GetValue(Cell) / Data.LandValue.MaxValue);
			Color.A = HasLots[Cell] ? 1.f : 0.f;
			break;
		case EQuadraMap::Pollution:
		{
			// Sem poluição o chão fica como está; a cor aparece com ela e fica forte perto da escala.
			const double T = Grid.GetPollution(Cell) / Visual.PollutionScale;
			Color = Visual.PollutionRamp.Eval(T);
			Color.A = T < 0.01 ? 0.f : static_cast<float>(FMath::Lerp(0.5, 1.0, FMath::Min(1.0, T)));
			break;
		}
		case EQuadraMap::Noise:
		{
			const double T = Grid.GetNoise(Cell) / Visual.NoiseScale;
			Color = Visual.NoiseRamp.Eval(T);
			Color.A = T < 0.01 ? 0.f : static_cast<float>(FMath::Lerp(0.5, 1.0, FMath::Min(1.0, T)));
			break;
		}
		case EQuadraMap::Disease:
		{
			// A fração doente sobre a máxima do valor_terreno.json.
			const double T = Grid.GetSick(Cell) / FMath::Max(0.01, Data.LandValue.SickMax * 0.5);
			Color = Visual.PollutionRamp.Eval(T);
			Color.A = T < 0.05 ? 0.f : static_cast<float>(FMath::Lerp(0.5, 1.0, FMath::Min(1.0, T)));
			break;
		}
		case EQuadraMap::Crime:
		{
			const double T = Grid.GetCrime(Cell) / Visual.CrimeScale;
			Color = Visual.NoiseRamp.Eval(T);
			Color.A = T < 0.01 ? 0.f : static_cast<float>(FMath::Lerp(0.5, 1.0, FMath::Min(1.0, T)));
			break;
		}
		case EQuadraMap::CitizenClass:
		{
			// A classe que mais mora no pedaço; a força da cor diz quanto ela domina.
			const int64* People = &ClassPeople[Cell * 3];
			const int64 Total = People[0] + People[1] + People[2];
			const int32 Top = People[2] > People[1] && People[2] > People[0] ? 2 : (People[1] >= People[0] ? 1 : 0);
			Color = Visual.ClassColors[Top];
			Color.A = Total <= 0 ? 0.f : static_cast<float>(FMath::Lerp(0.45, 1.0, static_cast<double>(People[Top]) / Total));
			break;
		}
		case EQuadraMap::BuildingLevel:
		{
			Color = Visual.ValueRamp.Eval(LevelCount[Cell] > 0 ? (LevelSum[Cell] / LevelCount[Cell] - 1.0) / 4.0 : 0.0);
			Color.A = LevelCount[Cell] > 0 ? 1.f : 0.f;
			break;
		}
		case EQuadraMap::Police:
		case EQuadraMap::Fire:
		case EQuadraMap::Health:
		case EQuadraMap::Garbage:
		{
			static const EServiceKind Kinds[] = { EServiceKind::Police, EServiceKind::Fire, EServiceKind::Health, EServiceKind::Garbage };
			const EServiceKind Kind = Kinds[static_cast<int32>(Map) - static_cast<int32>(EQuadraMap::Police)];
			Color = Visual.CoverageColor;
			Color.A = (Grid.GetCoverage(Cell) & (1u << static_cast<int32>(Kind))) ? 1.f : 0.f;
			break;
		}
		case EQuadraMap::Leisure:
		case EQuadraMap::Post:
		case EQuadraMap::Library:
		{
			static const EServiceKind Kinds[] = { EServiceKind::Leisure, EServiceKind::Post, EServiceKind::Library };
			const EServiceKind Kind = Kinds[static_cast<int32>(Map) - static_cast<int32>(EQuadraMap::Leisure)];
			Color = Visual.CoverageColor;
			Color.A = (Grid.GetCoverage(Cell) & (1u << static_cast<int32>(Kind))) ? 1.f : 0.f;
			break;
		}
		case EQuadraMap::Transit:
		{
			const double Half = Size * Grid.GetCellM() * 0.5;
			const FVector2D Center(((Cell % Size) + 0.5) * Grid.GetCellM() - Half, ((Cell / Size) + 0.5) * Grid.GetCellM() - Half);
			const double Reach = Data.Traffic.Bus.WalkToStopM;
			bool bNear = false;
			for (const FVector2D& Stop : LineStops)
			{
				if (FVector2D::DistSquared(Stop, Center) <= Reach * Reach)
				{
					bNear = true;
					break;
				}
			}
			Color = Visual.CoverageColor;
			Color.A = bNear && HasLots[Cell] ? 1.f : 0.f;
			break;
		}
		case EQuadraMap::Education:
		{
			// Vermelho sem estudo, verde com pós: o nível médio dos adultos de 0 a 4.
			Color = Visual.ValueRamp.Eval(EduWeight[Cell] > 0.0 ? EduSum[Cell] / EduWeight[Cell] / 4.0 : 0.0);
			Color.A = EduWeight[Cell] > 0.0 ? 1.f : 0.f;
			break;
		}
		case EQuadraMap::SchoolPrimary:
		case EQuadraMap::SchoolSecondary:
		case EQuadraMap::SchoolHigher:
		case EQuadraMap::SchoolPost:
		{
			const int32 Stage = static_cast<int32>(Map) - static_cast<int32>(EQuadraMap::SchoolPrimary);
			Color = Visual.CoverageColor;
			Color.A = (SchoolBits[Cell] & (1u << Stage)) ? 1.f : 0.f;
			break;
		}
		case EQuadraMap::OpenJobs:
		{
			// Vagas abertas por pedaço: forte onde a vaga não acha gente com a educação que pede.
			Color = Visual.PollutionRamp.Eval(AllJobs[Cell] > 0.0 ? FMath::Clamp(OpenJobs[Cell] / AllJobs[Cell], 0.0, 1.0) : 0.0);
			Color.A = AllJobs[Cell] > 0.0 ? 1.f : 0.f;
			break;
		}
		case EQuadraMap::Sewage:
		{
			Color = Visual.UtilityRamp.Eval(SewageCount[Cell] > 0 ? static_cast<double>(SewageServed[Cell]) / SewageCount[Cell] : 0.0);
			Color.A = SewageCount[Cell] > 0 ? 1.f : 0.f;
			break;
		}
		case EQuadraMap::Power:
		case EQuadraMap::Water:
		{
			const float Share = Map == EQuadraMap::Power ? Grid.GetPowerShare(Cell) : Grid.GetWaterShare(Cell);
			Color = Visual.UtilityRamp.Eval(FMath::Max(0.f, Share));
			Color.A = Share < 0.f ? 0.f : 1.f;
			break;
		}
		case EQuadraMap::Happiness:
		case EQuadraMap::Approval:
		{
			// Só onde mora alguém; a escala vai de 20% (vermelho) a 80% (verde).
			const FPolitics& Politics = City.GetSim().GetPolitics();
			const double Value = Map == EQuadraMap::Happiness
				? (Politics.GetHappinessGrid().IsValidIndex(Cell) ? Politics.GetHappinessGrid()[Cell] : -1.0)
				: Politics.LocalApproval(Cell);
			Color = Visual.ValueRamp.Eval(FMath::Clamp((Value - 0.2) / 0.6, 0.0, 1.0));
			Color.A = Value < 0.0 ? 0.f : 1.f;
			break;
		}
		case EQuadraMap::Plots:
		{
			// Dono de cada pedaço de 64 m; a linha da divisa fica mais forte para os terrenos se lerem.
			const FLandPlots& Plots = City.GetSim().GetPlots();
			const double Half = Size * Grid.GetCellM() * 0.5;
			const FVector2D Center(((Cell % Size) + 0.5) * Grid.GetCellM() - Half, ((Cell / Size) + 0.5) * Grid.GetCellM() - Half);
			const int32 Plot = Plots.PlotAt(Center);
			FText Unused;
			Color = Plots.IsOwned(Plot) ? Visual.PlotOwned
				: (Plots.CanBuy(Plot, City.GetSim().GetPlotsAllowed(), Unused) ? Visual.PlotBuyable : Visual.PlotOther);
			const FBox2D Bounds = Plots.Bounds(FMath::Max(Plot, 0));
			const double ToEdge = FMath::Min(FMath::Min(Center.X - Bounds.Min.X, Bounds.Max.X - Center.X), FMath::Min(Center.Y - Bounds.Min.Y, Bounds.Max.Y - Center.Y));
			Color.A = ToEdge < Grid.GetCellM() ? 1.f : 0.55f;
			break;
		}
		case EQuadraMap::Fertility:
		case EQuadraMap::Wood:
		case EQuadraMap::Ore:
		case EQuadraMap::Oil:
		case EQuadraMap::Groundwater:
		{
			// O mapa inteiro, não só onde tem lote: é para escolher onde a cidade cresce.
			const int32 Resource = static_cast<int32>(Map) - static_cast<int32>(EQuadraMap::Fertility);
			const double Half = Size * Grid.GetCellM() * 0.5;
			const FVector2D Center(((Cell % Size) + 0.5) * Grid.GetCellM() - Half, ((Cell / Size) + 0.5) * Grid.GetCellM() - Half);
			const double Amount = City.GetSim().GetTerrain().ResourceAt(static_cast<EResource>(Resource), Center);
			Color = Visual.ResourceColors[Resource];
			Color.A = Amount < 0.05 ? 0.f : static_cast<float>(FMath::Lerp(0.25, 1.0, Amount));
			break;
		}
		default:
			break;
		}
		Pixels[Cell] = Color.ToFColor(true);
	}
	FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
	void* Raw = Mip.BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(Raw, Pixels.GetData(), Pixels.Num() * sizeof(FColor));
	Mip.BulkData.Unlock();
	Texture->UpdateResource();
	++Rebuilds;
}
