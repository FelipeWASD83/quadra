#include "Terrain.h"
#include "CityData.h"
#include "DataReader.h"
#include "Math/RandomStream.h"
#include "Misc/Compression.h"
#include "Serialization/Archive.h"

namespace
{
	/** Ruído de gradiente com semente: mesma semente, mesmo relevo, sem estado global. */
	struct FGradientNoise
	{
		uint32 Seed = 0;

		static double Fade(double T) { return T * T * T * (T * (T * 6.0 - 15.0) + 10.0); }

		double Corner(int32 X, int32 Y, double Dx, double Dy) const
		{
			uint32 H = static_cast<uint32>(X) * 0x8da6b343u ^ static_cast<uint32>(Y) * 0xd8163841u ^ Seed * 0xcb1ab31fu;
			H ^= H >> 13;
			H *= 0x5bd1e995u;
			H ^= H >> 15;
			// Oito direções fixas: sem seno e cosseno por amostra, e o resultado não depende da biblioteca de matemática.
			static const double Dirs[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 0.7071, 0.7071 }, { -0.7071, 0.7071 }, { 0.7071, -0.7071 }, { -0.7071, -0.7071 } };
			const double* D = Dirs[H & 7];
			return D[0] * Dx + D[1] * Dy;
		}

		/** De -1 a 1, mais ou menos. */
		double Sample(double X, double Y) const
		{
			const int32 X0 = FMath::FloorToInt32(X);
			const int32 Y0 = FMath::FloorToInt32(Y);
			const double Fx = X - X0;
			const double Fy = Y - Y0;
			const double U = Fade(Fx);
			const double V = Fade(Fy);
			const double A = FMath::Lerp(Corner(X0, Y0, Fx, Fy), Corner(X0 + 1, Y0, Fx - 1.0, Fy), U);
			const double B = FMath::Lerp(Corner(X0, Y0 + 1, Fx, Fy - 1.0), Corner(X0 + 1, Y0 + 1, Fx - 1.0, Fy - 1.0), U);
			return FMath::Clamp(FMath::Lerp(A, B, V) * 1.414, -1.0, 1.0);
		}

		double Fbm(double X, double Y, int32 Octaves, double Persistence) const
		{
			double Sum = 0.0, Amp = 1.0, Norm = 0.0, Freq = 1.0;
			for (int32 i = 0; i < Octaves; ++i)
			{
				Sum += Sample(X * Freq + i * 17.3, Y * Freq - i * 9.1) * Amp;
				Norm += Amp;
				Amp *= Persistence;
				Freq *= 2.0;
			}
			return Norm > 0.0 ? Sum / Norm : 0.0;
		}
	};

	double SmoothStep(double A, double B, double X)
	{
		const double T = FMath::Clamp((X - A) / FMath::Max(B - A, 1e-9), 0.0, 1.0);
		return T * T * (3.0 - 2.0 * T);
	}

	constexpr float Dry = -1e9f;

	void CompressArray(FArchive& Ar, TArray<uint8>& Bytes)
	{
		int32 RawSize = Bytes.Num();
		Ar << RawSize;
		if (Ar.IsSaving())
		{
			int32 Bound = FCompression::CompressMemoryBound(NAME_Zlib, RawSize);
			TArray<uint8> Packed;
			Packed.SetNumUninitialized(Bound);
			FCompression::CompressMemory(NAME_Zlib, Packed.GetData(), Bound, Bytes.GetData(), RawSize);
			Packed.SetNum(Bound);
			Ar << Packed;
		}
		else
		{
			TArray<uint8> Packed;
			Ar << Packed;
			Bytes.SetNumUninitialized(FMath::Max(RawSize, 0));
			if (RawSize < 0 || !FCompression::UncompressMemory(NAME_Zlib, Bytes.GetData(), RawSize, Packed.GetData(), Packed.Num()))
			{
				Ar.SetError();
			}
		}
	}

	template <typename T>
	void SerializeCompressed(FArchive& Ar, TArray<T>& Array)
	{
		TArray<uint8> Bytes;
		if (Ar.IsSaving())
		{
			Bytes.Append(reinterpret_cast<const uint8*>(Array.GetData()), Array.Num() * sizeof(T));
		}
		CompressArray(Ar, Bytes);
		if (Ar.IsLoading() && !Ar.IsError())
		{
			Array.SetNumUninitialized(Bytes.Num() / sizeof(T));
			FMemory::Memcpy(Array.GetData(), Bytes.GetData(), Array.Num() * sizeof(T));
		}
	}
}

const TCHAR* ResourceId(EResource Resource)
{
	static const TCHAR* Ids[ResourceCount] = { TEXT("fertilidade"), TEXT("madeira"), TEXT("minerio"), TEXT("petroleo"), TEXT("agua_subterranea") };
	return Ids[static_cast<int32>(Resource)];
}

bool FTerrainConfig::Parse(const FString& Text, FTerrainConfig& Out, TArray<FString>& OutErrors)
{
	FDataReader R(TEXT("terreno.json"), OutErrors);
	const int32 Before = OutErrors.Num();
	const TSharedPtr<FJsonObject> Root = R.ParseText(Text);
	if (!Root.IsValid())
	{
		return false;
	}
	R.OnlyFields(Root, TEXT(""), { TEXT("relevo"), TEXT("planalto"), TEXT("erosao"), TEXT("agua"), TEXT("aptidao") });
	FTerrainConfig C;
	TSharedPtr<FJsonObject> Relief, Plateau, Erosion, Water, Aptitude;
	if (R.Object(Root, TEXT(""), TEXT("relevo"), Relief))
	{
		const FString P = TEXT("relevo");
		R.OnlyFields(Relief, P, { TEXT("altura_max_m"), TEXT("escala_m"), TEXT("oitavas"), TEXT("persistencia"), TEXT("cristas"), TEXT("queda_para_borda_m") });
		R.Number(Relief, P, TEXT("altura_max_m"), 0.0, 2000.0, C.MaxHeightM);
		R.Number(Relief, P, TEXT("escala_m"), 100.0, 50000.0, C.ScaleM);
		R.Integer32(Relief, P, TEXT("oitavas"), 1, 10, C.Octaves);
		R.Number(Relief, P, TEXT("persistencia"), 0.1, 0.9, C.Persistence);
		R.Number(Relief, P, TEXT("cristas"), 0.0, 1.0, C.RidgeMix);
		R.Number(Relief, P, TEXT("queda_para_borda_m"), 0.0, 2000.0, C.EdgeDropM);
	}
	if (R.Object(Root, TEXT(""), TEXT("planalto"), Plateau))
	{
		const FString P = TEXT("planalto");
		R.OnlyFields(Plateau, P, { TEXT("raio_m"), TEXT("nivel_percentil_borda"), TEXT("relevo_fracao"), TEXT("domo_m") });
		R.Number(Plateau, P, TEXT("raio_m"), 0.0, 20000.0, C.PlateauRadiusM);
		R.Number(Plateau, P, TEXT("nivel_percentil_borda"), 0.0, 1.0, C.PlateauRingPercentile);
		R.Number(Plateau, P, TEXT("relevo_fracao"), 0.0, 1.0, C.PlateauRelief);
		R.Number(Plateau, P, TEXT("domo_m"), 0.0, 200.0, C.PlateauDomeM);
	}
	if (R.Object(Root, TEXT(""), TEXT("erosao"), Erosion))
	{
		const FString P = TEXT("erosao");
		R.OnlyFields(Erosion, P, { TEXT("gotas"), TEXT("passos_por_gota"), TEXT("erosao"), TEXT("deposito"), TEXT("evaporacao"), TEXT("termica_passadas"), TEXT("angulo_repouso_graus") });
		R.Integer32(Erosion, P, TEXT("gotas"), 0, 2000000, C.Droplets);
		R.Integer32(Erosion, P, TEXT("passos_por_gota"), 1, 500, C.DropletSteps);
		R.Number(Erosion, P, TEXT("erosao"), 0.0, 1.0, C.ErosionRate);
		R.Number(Erosion, P, TEXT("deposito"), 0.0, 1.0, C.DepositRate);
		R.Number(Erosion, P, TEXT("evaporacao"), 0.0, 1.0, C.Evaporation);
		R.Integer32(Erosion, P, TEXT("termica_passadas"), 0, 100, C.ThermalPasses);
		R.Number(Erosion, P, TEXT("angulo_repouso_graus"), 5.0, 89.0, C.ReposeAngleDeg);
	}
	if (R.Object(Root, TEXT(""), TEXT("agua"), Water))
	{
		const FString P = TEXT("agua");
		R.OnlyFields(Water, P, { TEXT("rio_vazao_min"), TEXT("rio_largura_max_celulas"), TEXT("rio_profundidade_m"), TEXT("rio_distancia_centro_min_m"),
			TEXT("lago_profundidade_min_m"), TEXT("lago_celulas_min") });
		R.Integer32(Water, P, TEXT("rio_vazao_min"), 1, 100000000, C.RiverMinFlow);
		R.Integer32(Water, P, TEXT("rio_largura_max_celulas"), 1, 20, C.RiverMaxWidthCells);
		R.Number(Water, P, TEXT("rio_profundidade_m"), 0.5, 50.0, C.RiverDepthM);
		R.Number(Water, P, TEXT("rio_distancia_centro_min_m"), 0.0, 50000.0, C.RiverMinDistanceM);
		R.Number(Water, P, TEXT("lago_profundidade_min_m"), 0.1, 100.0, C.LakeMinDepthM);
		R.Integer32(Water, P, TEXT("lago_celulas_min"), 1, 1000000, C.LakeMinCells);
	}
	if (R.Object(Root, TEXT(""), TEXT("aptidao"), Aptitude))
	{
		const FString P = TEXT("aptidao");
		R.OnlyFields(Aptitude, P, { TEXT("umidade_alcance_m"), TEXT("grade_m") });
		R.Number(Aptitude, P, TEXT("umidade_alcance_m"), 8.0, 20000.0, C.MoistureReachM);
		R.Number(Aptitude, P, TEXT("grade_m"), 8.0, 1024.0, C.ResourceGridM);
	}
	if (OutErrors.Num() > Before)
	{
		return false;
	}
	Out = C;
	return true;
}

void FTerrain::Allocate(const FGeneralConfig& General)
{
	CellSizeM = General.CellSizeM;
	PointsPerSide = General.CellsPerSide + 1;
	HalfSizeM = General.MapSizeM() * 0.5;
	const int32 Cells = General.CellsPerSide * General.CellsPerSide;
	Heights.Init(0.f, PointsPerSide * PointsPerSide);
	WaterLevels.Init(Dry, Cells);
	WaterKinds.Init(static_cast<uint8>(EWaterKind::None), Cells);
	Moisture.Init(0, Cells);
}

FVector2D FTerrainRegions::PlotCenter(int32 X, int32 Y) const
{
	const double Half = Side * PlotSizeM * 0.5;
	return FVector2D((X + 0.5) * PlotSizeM - Half, (Y + 0.5) * PlotSizeM - Half);
}

FVector2D FTerrainRegions::HomeCenter() const
{
	return IsSet() && HomePlot >= 0 && HomePlot < Side * Side ? PlotCenter(HomePlot % Side, HomePlot / Side) : FVector2D::ZeroVector;
}

double FTerrainRegions::Blend(const FVector2D& PointM, TFunctionRef<double(int32 Plot)> Value) const
{
	if (!IsSet())
	{
		return 1.0;
	}
	const double Half = Side * PlotSizeM * 0.5;
	const double Gx = FMath::Clamp((PointM.X + Half) / PlotSizeM - 0.5, 0.0, Side - 1.0);
	const double Gy = FMath::Clamp((PointM.Y + Half) / PlotSizeM - 0.5, 0.0, Side - 1.0);
	const int32 X0 = FMath::Min(FMath::FloorToInt32(Gx), Side - 1), Y0 = FMath::Min(FMath::FloorToInt32(Gy), Side - 1);
	const int32 X1 = FMath::Min(X0 + 1, Side - 1), Y1 = FMath::Min(Y0 + 1, Side - 1);
	// Suavizada (smoothstep) para a costura entre dois terrenos não virar um vinco no relevo.
	auto Smooth = [](double T) { return T * T * (3.0 - 2.0 * T); };
	const double U = Smooth(Gx - X0), V = Smooth(Gy - Y0);
	const double A = FMath::Lerp(Value(Y0 * Side + X0), Value(Y0 * Side + X1), U);
	const double B = FMath::Lerp(Value(Y1 * Side + X0), Value(Y1 * Side + X1), U);
	return FMath::Lerp(A, B, V);
}

double FTerrainRegions::ReliefAt(const FVector2D& PointM) const
{
	return Blend(PointM, [this](int32 Plot) { return static_cast<double>(Relief[Plot]); });
}

double FTerrainRegions::ResourceScaleAt(int32 Resource, const FVector2D& PointM) const
{
	if (ResourceScale.Num() != Side * Side * ResourceCount)
	{
		return 1.0;
	}
	return Blend(PointM, [this, Resource](int32 Plot) { return static_cast<double>(ResourceScale[Plot * ResourceCount + Resource]); });
}

bool FTerrainRegions::InVillage(const FVector2D& PointM, FVector2D* OutCenter) const
{
	if (!IsSet() || VillageRadiusM <= 0.0)
	{
		return false;
	}
	const double Half = Side * PlotSizeM * 0.5;
	const int32 X = FMath::Clamp(FMath::FloorToInt32((PointM.X + Half) / PlotSizeM), 0, Side - 1);
	const int32 Y = FMath::Clamp(FMath::FloorToInt32((PointM.Y + Half) / PlotSizeM), 0, Side - 1);
	const int32 Home = HomePlot >= 0 && HomePlot < Side * Side ? HomePlot : (Side / 2) * Side + Side / 2;
	if (Y * Side + X == Home)
	{
		return false;
	}
	const FVector2D Center = PlotCenter(X, Y);
	if (OutCenter)
	{
		*OutCenter = Center;
	}
	return FVector2D::Distance(PointM, Center) < VillageRadiusM;
}

FArchive& operator<<(FArchive& Ar, FTerrainRegions& R)
{
	Ar << R.Side << R.PlotSizeM << R.VillageRadiusM << R.VillageRelief << R.Relief << R.ResourceScale;
	return Ar;
}

bool FTerrain::InDryZone(const FVector2D& PointM, double CenterRadiusM) const
{
	return (PointM - Regions.HomeCenter()).Size() < CenterRadiusM || Regions.InVillage(PointM);
}

void FTerrain::Generate(const FTerrainConfig& Config, const FGeneralConfig& General, int32 InSeed, const FTerrainRegions& InRegions)
{
	Seed = InSeed;
	Regions = InRegions;
	Allocate(General);
	bFlat = Config.MaxHeightM <= 0.0;
	if (!bFlat)
	{
		ShapeHeights(Config, Seed);
		ErodeThermal(Config);
		ErodeHydraulic(Config, Seed);
		FloodAndRivers(Config);
	}
	RebuildDerived(Config);
}

void FTerrain::BuildFromFunctions(const FGeneralConfig& General, TFunctionRef<double(const FVector2D&)> Height, TFunctionRef<double(const FVector2D&)> WaterLevel)
{
	Seed = 0;
	Regions = FTerrainRegions();
	Allocate(General);
	bFlat = false;
	for (int32 Y = 0; Y < PointsPerSide; ++Y)
	{
		for (int32 X = 0; X < PointsPerSide; ++X)
		{
			Heights[PointIndex(X, Y)] = static_cast<float>(Height(PointPosition(X, Y)));
		}
	}
	const int32 Cells = PointsPerSide - 1;
	for (int32 Y = 0; Y < Cells; ++Y)
	{
		for (int32 X = 0; X < Cells; ++X)
		{
			const double Level = WaterLevel(CellCenter(X, Y));
			if (Level > CellMinHeight(X, Y))
			{
				WaterLevels[CellIndex(X, Y)] = static_cast<float>(Level);
				WaterKinds[CellIndex(X, Y)] = static_cast<uint8>(EWaterKind::River);
			}
		}
	}
	FTerrainConfig Defaults;
	RebuildDerived(Defaults);
}

void FTerrain::ShapeHeights(const FTerrainConfig& C, int32 InSeed)
{
	FGradientNoise Base{ static_cast<uint32>(InSeed) };
	FGradientNoise Ridges{ static_cast<uint32>(InSeed) ^ 0x9E3779B9u };
	TArray<float> Ring;
	// O planalto fica em volta do terreno inicial (12.0); a queda para a borda continua pela distância do meio do mapa.
	const FVector2D Home = Regions.HomeCenter();
	for (int32 Y = 0; Y < PointsPerSide; ++Y)
	{
		for (int32 X = 0; X < PointsPerSide; ++X)
		{
			const FVector2D P = PointPosition(X, Y);
			const double Nx = P.X / C.ScaleM;
			const double Ny = P.Y / C.ScaleM;
			const double Hills = (Base.Fbm(Nx, Ny, C.Octaves, C.Persistence) + 1.0) * 0.5;
			const double Ridge = FMath::Square(1.0 - FMath::Abs(Ridges.Fbm(Nx * 0.7, Ny * 0.7, C.Octaves, C.Persistence)));
			// Vale largo e pico estreito: o expoente achata o fundo.
			const double D = P.Size();
			const double Drop = C.MaxHeightM > 0.0 ? C.EdgeDropM / C.MaxHeightM * FMath::Min(D / HalfSizeM, 1.0) : 0.0;
			const double H = FMath::Pow(FMath::Clamp(FMath::Lerp(Hills, Ridge, C.RidgeMix), 0.0, 1.0), 1.35) - Drop;
			Heights[PointIndex(X, Y)] = static_cast<float>(H);
			const double FromHome = (P - Home).Size();
			if (FromHome > C.PlateauRadiusM * 1.6 && FromHome < C.PlateauRadiusM * 1.8)
			{
				Ring.Add(static_cast<float>(H));
			}
		}
	}
	// Planalto no meio, na altura do anel em volta (não abaixo dele, senão vira cratera e enche de água):
	// relevo amortecido e um domo leve, para a água escorrer para fora da cidade inicial.
	Ring.Sort();
	const double Level = Ring.Num() > 0 ? Ring[FMath::Clamp(FMath::FloorToInt32(C.PlateauRingPercentile * Ring.Num()), 0, Ring.Num() - 1)] : 0.3;
	// Perfil de cada terreno: o relevo dele cresce ou encolhe em volta do nível do planalto.
	if (Regions.IsSet())
	{
		for (int32 Y = 0; Y < PointsPerSide; ++Y)
		{
			for (int32 X = 0; X < PointsPerSide; ++X)
			{
				float& Raw = Heights[PointIndex(X, Y)];
				Raw = static_cast<float>(Level + (Raw - Level) * Regions.ReliefAt(PointPosition(X, Y)));
			}
		}
	}
	// Vilarejo no meio de cada terreno: chão quase plano na altura que o relevo tem ali.
	TArray<float> VillageLevel;
	if (Regions.IsSet())
	{
		VillageLevel.Init(0.f, Regions.Side * Regions.Side);
		for (int32 Plot = 0; Plot < VillageLevel.Num(); ++Plot)
		{
			const FVector2D Center = Regions.PlotCenter(Plot % Regions.Side, Plot / Regions.Side);
			const int32 Px = FMath::Clamp(FMath::RoundToInt32((Center.X + HalfSizeM) / CellSizeM), 0, PointsPerSide - 1);
			const int32 Py = FMath::Clamp(FMath::RoundToInt32((Center.Y + HalfSizeM) / CellSizeM), 0, PointsPerSide - 1);
			VillageLevel[Plot] = Heights[PointIndex(Px, Py)];
		}
	}
	for (int32 Y = 0; Y < PointsPerSide; ++Y)
	{
		for (int32 X = 0; X < PointsPerSide; ++X)
		{
			const FVector2D P = PointPosition(X, Y);
			const double D = (P - Home).Size();
			const double Outside = SmoothStep(C.PlateauRadiusM, C.PlateauRadiusM * 1.8, D);
			const double Keep = C.PlateauRelief + (1.0 - C.PlateauRelief) * Outside;
			double H = Level + (Heights[PointIndex(X, Y)] - Level) * Keep;
			FVector2D Village;
			if (Regions.IsSet() && Regions.InVillage(P, &Village))
			{
				const int32 Plot = FMath::Clamp(FMath::FloorToInt32((Village.Y + Regions.Side * Regions.PlotSizeM * 0.5) / Regions.PlotSizeM), 0, Regions.Side - 1) * Regions.Side
					+ FMath::Clamp(FMath::FloorToInt32((Village.X + Regions.Side * Regions.PlotSizeM * 0.5) / Regions.PlotSizeM), 0, Regions.Side - 1);
				const double Near = 1.0 - SmoothStep(Regions.VillageRadiusM * 0.5, Regions.VillageRadiusM, FVector2D::Distance(P, Village));
				const double VillageKeep = FMath::Lerp(1.0, Regions.VillageRelief, Near);
				H = VillageLevel[Plot] + (H - VillageLevel[Plot]) * VillageKeep;
			}
			const double Dome = C.PlateauDomeM * (1.0 - SmoothStep(0.0, C.PlateauRadiusM * 1.4, D));
			Heights[PointIndex(X, Y)] = static_cast<float>(H * C.MaxHeightM + Dome);
		}
	}
}

void FTerrain::ErodeThermal(const FTerrainConfig& C)
{
	const double Talus = FMath::Tan(FMath::DegreesToRadians(C.ReposeAngleDeg)) * CellSizeM;
	const int32 N = PointsPerSide;
	for (int32 Pass = 0; Pass < C.ThermalPasses; ++Pass)
	{
		for (int32 Y = 1; Y < N - 1; ++Y)
		{
			for (int32 X = 1; X < N - 1; ++X)
			{
				const int32 I = PointIndex(X, Y);
				const int32 Around[4] = { I - 1, I + 1, I - N, I + N };
				for (const int32 J : Around)
				{
					const double Diff = Heights[I] - Heights[J];
					if (Diff > Talus)
					{
						const float Move = static_cast<float>((Diff - Talus) * 0.25);
						Heights[I] -= Move;
						Heights[J] += Move;
					}
				}
			}
		}
	}
}

void FTerrain::ErodeHydraulic(const FTerrainConfig& C, int32 InSeed)
{
	if (C.Droplets <= 0)
	{
		return;
	}
	FRandomStream Random(InSeed ^ 0x5EEDu);
	const int32 N = PointsPerSide;
	const double MaxCoord = N - 2.001;
	constexpr double Inertia = 0.1;
	constexpr double CapacityFactor = 4.0;
	constexpr double MaxStepChange = 0.6;
	auto Sample = [this, N](double Gx, double Gy, double& OutDx, double& OutDy)
	{
		const int32 X = FMath::FloorToInt32(Gx);
		const int32 Y = FMath::FloorToInt32(Gy);
		const double U = Gx - X, V = Gy - Y;
		const double H00 = Heights[Y * N + X], H10 = Heights[Y * N + X + 1], H01 = Heights[(Y + 1) * N + X], H11 = Heights[(Y + 1) * N + X + 1];
		OutDx = (H10 - H00) * (1 - V) + (H11 - H01) * V;
		OutDy = (H01 - H00) * (1 - U) + (H11 - H10) * U;
		return H00 * (1 - U) * (1 - V) + H10 * U * (1 - V) + H01 * (1 - U) * V + H11 * U * V;
	};
	auto Add = [this, N](double Gx, double Gy, double Amount)
	{
		const int32 X = FMath::FloorToInt32(Gx);
		const int32 Y = FMath::FloorToInt32(Gy);
		const double U = Gx - X, V = Gy - Y;
		Heights[Y * N + X] += static_cast<float>(Amount * (1 - U) * (1 - V));
		Heights[Y * N + X + 1] += static_cast<float>(Amount * U * (1 - V));
		Heights[(Y + 1) * N + X] += static_cast<float>(Amount * (1 - U) * V);
		Heights[(Y + 1) * N + X + 1] += static_cast<float>(Amount * U * V);
	};
	for (int32 Drop = 0; Drop < C.Droplets; ++Drop)
	{
		double Gx = Random.FRandRange(1.0, MaxCoord);
		double Gy = Random.FRandRange(1.0, MaxCoord);
		double Dx = 0.0, Dy = 0.0, Speed = 1.0, Water = 1.0, Sediment = 0.0;
		for (int32 Step = 0; Step < C.DropletSteps; ++Step)
		{
			double Gradx, Grady;
			const double Old = Sample(Gx, Gy, Gradx, Grady);
			Dx = Dx * Inertia - Gradx * (1.0 - Inertia);
			Dy = Dy * Inertia - Grady * (1.0 - Inertia);
			const double Len = FMath::Sqrt(Dx * Dx + Dy * Dy);
			if (Len < 1e-9)
			{
				break;
			}
			Dx /= Len;
			Dy /= Len;
			const double Nx = Gx + Dx, Ny = Gy + Dy;
			if (Nx < 1.0 || Ny < 1.0 || Nx > MaxCoord || Ny > MaxCoord)
			{
				break;
			}
			double Unused1, Unused2;
			const double New = Sample(Nx, Ny, Unused1, Unused2);
			const double Dh = New - Old;
			const double Capacity = FMath::Max(-Dh, 0.01) * Speed * Water * CapacityFactor;
			if (Sediment > Capacity || Dh > 0.0)
			{
				const double Drop1 = Dh > 0.0 ? FMath::Min(Dh, Sediment) : (Sediment - Capacity) * C.DepositRate;
				Sediment -= Drop1;
				Add(Gx, Gy, FMath::Min(Drop1, MaxStepChange));
			}
			else
			{
				const double Take = FMath::Min(FMath::Min((Capacity - Sediment) * C.ErosionRate, -Dh), MaxStepChange);
				Add(Gx, Gy, -Take);
				Sediment += Take;
			}
			Speed = FMath::Sqrt(FMath::Max(0.0, Speed * Speed - Dh * 0.5));
			Water *= 1.0 - C.Evaporation;
			Gx = Nx;
			Gy = Ny;
		}
	}
}

void FTerrain::FloodAndRivers(const FTerrainConfig& C)
{
	const int32 N = PointsPerSide;
	const int32 Total = N * N;
	TArray<float> Filled = Heights;
	TArray<int32> Receiver;
	Receiver.Init(INDEX_NONE, Total);
	TArray<uint8> Closed;
	Closed.Init(0, Total);
	TArray<int32> Order;
	Order.Reserve(Total);

	// Inundação por prioridade a partir da borda: cada ponto sobe ao nível de transbordo e
	// aponta para quem o alcançou (é a direção da água). Empate decide pelo índice: determinístico.
	struct FItem
	{
		float H;
		int32 I;
		bool operator<(const FItem& O) const { return H < O.H || (H == O.H && I < O.I); }
	};
	TArray<FItem> Heap;
	Heap.Reserve(Total / 4);
	for (int32 I = 0; I < Total; ++I)
	{
		const int32 X = I % N, Y = I / N;
		if (X == 0 || Y == 0 || X == N - 1 || Y == N - 1)
		{
			Closed[I] = 1;
			Heap.HeapPush(FItem{ Filled[I], I });
		}
	}
	constexpr float Epsilon = 1e-4f;
	while (Heap.Num() > 0)
	{
		FItem Top;
		Heap.HeapPop(Top, EAllowShrinking::No);
		Order.Add(Top.I);
		const int32 X = Top.I % N, Y = Top.I / N;
		const int32 Around[4][2] = { { X - 1, Y }, { X + 1, Y }, { X, Y - 1 }, { X, Y + 1 } };
		for (const auto& A : Around)
		{
			if (A[0] < 0 || A[1] < 0 || A[0] >= N || A[1] >= N)
			{
				continue;
			}
			const int32 J = A[1] * N + A[0];
			if (Closed[J])
			{
				continue;
			}
			Closed[J] = 1;
			Filled[J] = FMath::Max(Filled[J], Top.H + Epsilon);
			Receiver[J] = Top.I;
			Heap.HeapPush(FItem{ Filled[J], J });
		}
	}

	// Vazão: cada ponto manda a água dele e a que recebeu para o receptor, do alto para a borda.
	TArray<int32> Flow;
	Flow.Init(1, Total);
	for (int32 k = Order.Num() - 1; k >= 0; --k)
	{
		const int32 I = Order[k];
		if (Receiver[I] != INDEX_NONE)
		{
			Flow[Receiver[I]] += Flow[I];
		}
	}

	// Lagos: depressões fundas e grandes o bastante, ou por onde passa rio (a água enche a bacia
	// antes de seguir). As outras ficam baixadas secas (sem poça solta).
	TArray<int32> Component;
	Component.Init(INDEX_NONE, Total);
	TArray<float> LakeLevel;
	LakeLevel.Init(Dry, Total);
	for (int32 I = 0; I < Total; ++I)
	{
		if (Component[I] != INDEX_NONE || Filled[I] - Heights[I] < C.LakeMinDepthM * 0.25)
		{
			continue;
		}
		TArray<int32> Members;
		TArray<int32> Stack = { I };
		Component[I] = I;
		double Deepest = 0.0;
		int32 MostFlow = 0;
		float Level = Filled[I];
		while (Stack.Num() > 0)
		{
			const int32 P = Stack.Pop(EAllowShrinking::No);
			Members.Add(P);
			Deepest = FMath::Max(Deepest, static_cast<double>(Filled[P] - Heights[P]));
			MostFlow = FMath::Max(MostFlow, Flow[P]);
			Level = FMath::Max(Level, Filled[P]);
			const int32 X = P % N, Y = P / N;
			const int32 Around[4][2] = { { X - 1, Y }, { X + 1, Y }, { X, Y - 1 }, { X, Y + 1 } };
			for (const auto& A : Around)
			{
				if (A[0] < 0 || A[1] < 0 || A[0] >= N || A[1] >= N)
				{
					continue;
				}
				const int32 J = A[1] * N + A[0];
				if (Component[J] == INDEX_NONE && Filled[J] - Heights[J] >= C.LakeMinDepthM * 0.25)
				{
					Component[J] = I;
					Stack.Add(J);
				}
			}
		}
		// O planalto do começo fica seco: depressão que toca o raio sem água fica baixada seca.
		bool bNearCenter = false;
		for (const int32 P : Members)
		{
			if (InDryZone(PointPosition(P % N, P / N), C.RiverMinDistanceM))
			{
				bNearCenter = true;
				break;
			}
		}
		const bool bLake = !bNearCenter && ((Deepest >= C.LakeMinDepthM && Members.Num() >= C.LakeMinCells) || MostFlow >= C.RiverMinFlow);
		if (bLake)
		{
			for (const int32 P : Members)
			{
				LakeLevel[P] = Level;
			}
		}
	}


	const int32 Cells = N - 1;
	auto MarkCell = [this, Cells](int32 Cx, int32 Cy, float Level, EWaterKind Kind)
	{
		if (Cx < 0 || Cy < 0 || Cx >= Cells || Cy >= Cells)
		{
			return;
		}
		const int32 Ci = CellIndex(Cx, Cy);
		if (Level > WaterLevels[Ci])
		{
			WaterLevels[Ci] = Level;
			WaterKinds[Ci] = static_cast<uint8>(Kind);
		}
	};

	// Rio: escava o leito em volta dos pontos de vazão grande; a superfície fica no nível original.
	const TArray<float> Surface = Filled;
	for (int32 I = 0; I < Total; ++I)
	{
		if (Flow[I] < C.RiverMinFlow || LakeLevel[I] > Dry)
		{
			continue;
		}
		const int32 X = I % N, Y = I / N;
		// Dentro do raio seco, e por cima de baixada seca (o leito ficaria no ar), não tem rio.
		if (InDryZone(PointPosition(X, Y), C.RiverMinDistanceM) || Filled[I] - Heights[I] > C.RiverDepthM)
		{
			continue;
		}
		const int32 Width = FMath::Clamp(FMath::RoundToInt32(FMath::Sqrt(static_cast<double>(Flow[I]) / C.RiverMinFlow)), 1, C.RiverMaxWidthCells);
		const float Level = Surface[I] - 0.4f;
		for (int32 Oy = -Width; Oy <= Width; ++Oy)
		{
			for (int32 Ox = -Width; Ox <= Width; ++Ox)
			{
				const int32 Px = X + Ox, Py = Y + Oy;
				if (Px < 0 || Py < 0 || Px >= N || Py >= N)
				{
					continue;
				}
				const double R = FMath::Sqrt(static_cast<double>(Ox * Ox + Oy * Oy));
				if (R > Width + 0.5)
				{
					continue;
				}
				const float Bed = static_cast<float>(Surface[I] - C.RiverDepthM * (1.0 - R / (Width + 1.0)));
				float& H = Heights[Py * N + Px];
				H = FMath::Min(H, Bed);
				// As quatro células que tocam este ponto ficam com água.
				MarkCell(Px - 1, Py - 1, Level, EWaterKind::River);
				MarkCell(Px, Py - 1, Level, EWaterKind::River);
				MarkCell(Px - 1, Py, Level, EWaterKind::River);
				MarkCell(Px, Py, Level, EWaterKind::River);
			}
		}
	}
	for (int32 Cy = 0; Cy < Cells; ++Cy)
	{
		for (int32 Cx = 0; Cx < Cells; ++Cx)
		{
			const int32 Corners[4] = { PointIndex(Cx, Cy), PointIndex(Cx + 1, Cy), PointIndex(Cx, Cy + 1), PointIndex(Cx + 1, Cy + 1) };
			float Level = Dry;
			int32 InLake = 0;
			for (const int32 P : Corners)
			{
				if (LakeLevel[P] > Dry)
				{
					++InLake;
					Level = FMath::Max(Level, LakeLevel[P]);
				}
			}
			if (InLake >= 2)
			{
				MarkCell(Cx, Cy, Level, EWaterKind::Lake);
			}
		}
	}
	// Só é água onde o fundo fica abaixo do nível (a borda de um rio largo pode ter ficado acima).
	for (int32 Cy = 0; Cy < Cells; ++Cy)
	{
		for (int32 Cx = 0; Cx < Cells; ++Cx)
		{
			const int32 Ci = CellIndex(Cx, Cy);
			if (WaterLevels[Ci] > Dry && WaterLevels[Ci] <= CellMinHeight(Cx, Cy))
			{
				WaterLevels[Ci] = Dry;
				WaterKinds[Ci] = static_cast<uint8>(EWaterKind::None);
			}
		}
	}
}

void FTerrain::RebuildDerived(const FTerrainConfig& Config)
{
	ComputeMoisture(Config);
	ComputeResources(Config);
	Finish();
}

void FTerrain::ComputeMoisture(const FTerrainConfig& C)
{
	const int32 Cells = PointsPerSide - 1;
	if (Cells <= 0)
	{
		return;
	}
	// Distância até a água em células (busca em largura a partir de toda célula molhada).
	const int32 Reach = FMath::Max(1, FMath::RoundToInt32(C.MoistureReachM / CellSizeM));
	TArray<int32> Distance;
	Distance.Init(MAX_int32, Cells * Cells);
	TArray<int32> Queue;
	for (int32 I = 0; I < Cells * Cells; ++I)
	{
		if (WaterLevels[I] > Dry)
		{
			Distance[I] = 0;
			Queue.Add(I);
		}
	}
	for (int32 Head = 0; Head < Queue.Num(); ++Head)
	{
		const int32 I = Queue[Head];
		if (Distance[I] >= Reach)
		{
			continue;
		}
		const int32 X = I % Cells, Y = I / Cells;
		const int32 Around[4][2] = { { X - 1, Y }, { X + 1, Y }, { X, Y - 1 }, { X, Y + 1 } };
		for (const auto& A : Around)
		{
			if (A[0] < 0 || A[1] < 0 || A[0] >= Cells || A[1] >= Cells)
			{
				continue;
			}
			const int32 J = A[1] * Cells + A[0];
			if (Distance[J] == MAX_int32)
			{
				Distance[J] = Distance[I] + 1;
				Queue.Add(J);
			}
		}
	}
	FGradientNoise Noise{ static_cast<uint32>(Seed) ^ 0x4D4F4953u };
	for (int32 Y = 0; Y < Cells; ++Y)
	{
		for (int32 X = 0; X < Cells; ++X)
		{
			const int32 I = Y * Cells + X;
			const double Near = Distance[I] == MAX_int32 ? 0.0 : 1.0 - static_cast<double>(Distance[I]) / Reach;
			const FVector2D P = CellCenter(X, Y);
			const double Base = (Noise.Fbm(P.X / 1500.0, P.Y / 1500.0, 3, 0.5) + 1.0) * 0.5;
			Moisture[I] = static_cast<uint8>(FMath::Clamp((Near * 0.7 + Base * 0.3) * 255.0, 0.0, 255.0));
		}
	}
}

void FTerrain::ComputeResources(const FTerrainConfig& C)
{
	ResourceGridM = C.ResourceGridM;
	ResourceCellsPerSide = FMath::Max(1, FMath::CeilToInt32(HalfSizeM * 2.0 / ResourceGridM));
	FGradientNoise Wood{ static_cast<uint32>(Seed) ^ 0x57303044u };
	FGradientNoise Ore{ static_cast<uint32>(Seed) ^ 0x0E5E0E5Eu };
	FGradientNoise Oil{ static_cast<uint32>(Seed) ^ 0x011011ABu };
	FGradientNoise Ground{ static_cast<uint32>(Seed) ^ 0x6A6A6A6Au };
	// Altura mínima e máxima antes do Finish: calcula aqui para não depender da ordem.
	double Lo = TNumericLimits<double>::Max(), Hi = TNumericLimits<double>::Lowest();
	for (const float H : Heights)
	{
		Lo = FMath::Min(Lo, static_cast<double>(H));
		Hi = FMath::Max(Hi, static_cast<double>(H));
	}
	const double Range = FMath::Max(Hi - Lo, 1.0);
	for (int32 k = 0; k < ResourceCount; ++k)
	{
		Resources[k].Init(0.f, ResourceCellsPerSide * ResourceCellsPerSide);
	}
	for (int32 Y = 0; Y < ResourceCellsPerSide; ++Y)
	{
		for (int32 X = 0; X < ResourceCellsPerSide; ++X)
		{
			const FVector2D P((X + 0.5) * ResourceGridM - HalfSizeM, (Y + 0.5) * ResourceGridM - HalfSizeM);
			const int32 I = Y * ResourceCellsPerSide + X;
			const FIntPoint Cell = CellOf(P);
			const int32 Cells = PointsPerSide - 1;
			const bool bInside = Cell.X >= 0 && Cell.Y >= 0 && Cell.X < Cells && Cell.Y < Cells;
			const double M = bInside ? Moisture[CellIndex(Cell.X, Cell.Y)] / 255.0 : 0.0;
			const double Hn = bFlat ? 0.3 : (HeightAt(P) - Lo) / Range;
			const double Slope = bFlat ? 0.0 : SlopeDegAt(P);
			const bool bWet = IsWaterAt(P);
			auto Scale = [this, &P](EResource R) { return Regions.ResourceScaleAt(static_cast<int32>(R), P); };
			auto Unit = [](double V) { return static_cast<float>(FMath::Clamp(V, 0.0, 1.0)); };
			const double Nw = (Wood.Fbm(P.X / 900.0, P.Y / 900.0, 3, 0.5) + 1.0) * 0.5;
			const double No = (Ore.Fbm(P.X / 700.0, P.Y / 700.0, 3, 0.55) + 1.0) * 0.5;
			const double Nl = (Oil.Fbm(P.X / 1200.0, P.Y / 1200.0, 2, 0.5) + 1.0) * 0.5;
			const double Ng = (Ground.Fbm(P.X / 1000.0, P.Y / 1000.0, 2, 0.5) + 1.0) * 0.5;
			Resources[static_cast<int32>(EResource::Fertility)][I] = bWet ? 0.f : Unit(M * (1.0 - Slope / 15.0) * (1.0 - Hn * 0.7) * 1.4 * Scale(EResource::Fertility));
			Resources[static_cast<int32>(EResource::Wood)][I] = bWet ? 0.f : Unit(Nw * (0.4 + 0.6 * M) * (1.0 - FMath::Abs(Hn - 0.45) * 1.6) * 1.6 * Scale(EResource::Wood));
			Resources[static_cast<int32>(EResource::Ore)][I] = bWet ? 0.f : Unit(FMath::Square(No) * (0.3 + Hn) * (0.5 + Slope / 20.0) * 2.0 * Scale(EResource::Ore));
			Resources[static_cast<int32>(EResource::Oil)][I] = bWet ? 0.f : Unit((Nl - 0.55) * 4.0 * (1.0 - Slope / 10.0) * (1.0 - Hn * 0.5) * Scale(EResource::Oil));
			Resources[static_cast<int32>(EResource::Groundwater)][I] = bWet ? 1.f : Unit((M * 0.75 + Ng * 0.35 - 0.1) * Scale(EResource::Groundwater));
		}
	}
}

void FTerrain::Finish()
{
	MinHeight = TNumericLimits<double>::Max();
	MaxHeight = TNumericLimits<double>::Lowest();
	for (const float H : Heights)
	{
		MinHeight = FMath::Min(MinHeight, static_cast<double>(H));
		MaxHeight = FMath::Max(MaxHeight, static_cast<double>(H));
	}
	// Único entre todos os terrenos: partida nova não repete a versão da anterior (o desenho refaz tudo).
	static int64 Counter = 0;
	Version = ++Counter;
}

bool FTerrain::Raycast(const FVector& OriginM, const FVector& DirectionM, double MaxDistM, FVector& OutHitM) const
{
	const FVector Dir = DirectionM.GetSafeNormal();
	if (!IsReady() || Dir.IsNearlyZero())
	{
		return false;
	}
	auto Below = [this](const FVector& P) { return P.Z <= SurfaceAt(FVector2D(P.X, P.Y)); };
	if (Below(OriginM))
	{
		OutHitM = OriginM;
		return true;
	}
	// Do alto do mapa o raio só começa a testar onde pode encostar no relevo.
	double Start = 0.0;
	if (Dir.Z < -KINDA_SMALL_NUMBER && OriginM.Z > MaxHeight)
	{
		Start = (OriginM.Z - MaxHeight) / -Dir.Z;
	}
	const double Step = CellSizeM * 0.5;
	double Prev = Start;
	for (double T = Start; T <= MaxDistM; T += Step)
	{
		if (Below(OriginM + Dir * T))
		{
			double Lo = Prev, Hi = T;
			for (int32 i = 0; i < 16; ++i)
			{
				const double Mid = (Lo + Hi) * 0.5;
				(Below(OriginM + Dir * Mid) ? Hi : Lo) = Mid;
			}
			OutHitM = OriginM + Dir * Hi;
			return true;
		}
		Prev = T;
		if (Dir.Z > 0.0 && OriginM.Z + Dir.Z * T > MaxHeight)
		{
			return false;
		}
	}
	return false;
}

FIntPoint FTerrain::CellOf(const FVector2D& PointM) const
{
	return FIntPoint(FMath::FloorToInt32((PointM.X + HalfSizeM) / CellSizeM), FMath::FloorToInt32((PointM.Y + HalfSizeM) / CellSizeM));
}

FVector2D FTerrain::CellCenter(int32 CellX, int32 CellY) const
{
	return FVector2D((CellX + 0.5) * CellSizeM - HalfSizeM, (CellY + 0.5) * CellSizeM - HalfSizeM);
}

double FTerrain::HeightAt(const FVector2D& PointM) const
{
	if (PointsPerSide < 2)
	{
		return 0.0;
	}
	const double Gx = FMath::Clamp((PointM.X + HalfSizeM) / CellSizeM, 0.0, PointsPerSide - 1.0001);
	const double Gy = FMath::Clamp((PointM.Y + HalfSizeM) / CellSizeM, 0.0, PointsPerSide - 1.0001);
	const int32 X = FMath::FloorToInt32(Gx), Y = FMath::FloorToInt32(Gy);
	const double U = Gx - X, V = Gy - Y;
	const double H00 = Heights[PointIndex(X, Y)], H10 = Heights[PointIndex(X + 1, Y)];
	const double H01 = Heights[PointIndex(X, Y + 1)], H11 = Heights[PointIndex(X + 1, Y + 1)];
	// Dois triângulos por célula, cortados na diagonal do canto (0,0) ao (1,1): o mesmo plano que a malha desenha.
	return U >= V ? H00 + U * (H10 - H00) + V * (H11 - H10) : H00 + V * (H01 - H00) + U * (H11 - H01);
}

double FTerrain::WaterLevelAt(const FVector2D& PointM) const
{
	const FIntPoint C = CellOf(PointM);
	const int32 Cells = PointsPerSide - 1;
	if (C.X < 0 || C.Y < 0 || C.X >= Cells || C.Y >= Cells)
	{
		return Dry;
	}
	return WaterLevels[CellIndex(C.X, C.Y)];
}

bool FTerrain::IsWaterAt(const FVector2D& PointM) const
{
	return WaterLevelAt(PointM) > Dry;
}

EWaterKind FTerrain::WaterKindAt(const FVector2D& PointM) const
{
	const FIntPoint C = CellOf(PointM);
	const int32 Cells = PointsPerSide - 1;
	if (C.X < 0 || C.Y < 0 || C.X >= Cells || C.Y >= Cells)
	{
		return EWaterKind::None;
	}
	return static_cast<EWaterKind>(WaterKinds[CellIndex(C.X, C.Y)]);
}

double FTerrain::SurfaceAt(const FVector2D& PointM) const
{
	return FMath::Max(HeightAt(PointM), WaterLevelAt(PointM));
}

bool FTerrain::IsCellWater(int32 CellX, int32 CellY) const
{
	const int32 Cells = PointsPerSide - 1;
	return CellX >= 0 && CellY >= 0 && CellX < Cells && CellY < Cells && WaterLevels[CellIndex(CellX, CellY)] > Dry;
}

double FTerrain::CellMinHeight(int32 CellX, int32 CellY) const
{
	return FMath::Min(FMath::Min(Heights[PointIndex(CellX, CellY)], Heights[PointIndex(CellX + 1, CellY)]),
		FMath::Min(Heights[PointIndex(CellX, CellY + 1)], Heights[PointIndex(CellX + 1, CellY + 1)]));
}

double FTerrain::CellMaxHeight(int32 CellX, int32 CellY) const
{
	return FMath::Max(FMath::Max(Heights[PointIndex(CellX, CellY)], Heights[PointIndex(CellX + 1, CellY)]),
		FMath::Max(Heights[PointIndex(CellX, CellY + 1)], Heights[PointIndex(CellX + 1, CellY + 1)]));
}

double FTerrain::CellSlopeDeg(int32 CellX, int32 CellY) const
{
	const int32 Cells = PointsPerSide - 1;
	if (CellX < 0 || CellY < 0 || CellX >= Cells || CellY >= Cells)
	{
		return 0.0;
	}
	const double H00 = Heights[PointIndex(CellX, CellY)], H10 = Heights[PointIndex(CellX + 1, CellY)];
	const double H01 = Heights[PointIndex(CellX, CellY + 1)], H11 = Heights[PointIndex(CellX + 1, CellY + 1)];
	const double Side = FMath::Max(FMath::Max(FMath::Abs(H10 - H00), FMath::Abs(H11 - H01)), FMath::Max(FMath::Abs(H01 - H00), FMath::Abs(H11 - H10)));
	const double Diagonal = FMath::Max(FMath::Abs(H11 - H00), FMath::Abs(H10 - H01)) / UE_SQRT_2;
	return FMath::RadiansToDegrees(FMath::Atan(FMath::Max(Side, Diagonal) / CellSizeM));
}

double FTerrain::SlopeDegAt(const FVector2D& PointM) const
{
	const FIntPoint C = CellOf(PointM);
	return CellSlopeDeg(C.X, C.Y);
}

double FTerrain::ResourceAt(EResource Resource, const FVector2D& PointM) const
{
	if (ResourceCellsPerSide <= 0)
	{
		return 0.0;
	}
	const int32 X = FMath::Clamp(FMath::FloorToInt32((PointM.X + HalfSizeM) / ResourceGridM), 0, ResourceCellsPerSide - 1);
	const int32 Y = FMath::Clamp(FMath::FloorToInt32((PointM.Y + HalfSizeM) / ResourceGridM), 0, ResourceCellsPerSide - 1);
	return Resources[static_cast<int32>(Resource)][Y * ResourceCellsPerSide + X];
}

uint32 FTerrain::Hash() const
{
	uint32 H = FCrc::MemCrc32(Heights.GetData(), Heights.Num() * sizeof(float));
	H = FCrc::MemCrc32(WaterLevels.GetData(), WaterLevels.Num() * sizeof(float), H);
	return FCrc::MemCrc32(WaterKinds.GetData(), WaterKinds.Num(), H);
}

int32 FTerrain::CountWaterCells(EWaterKind Kind) const
{
	int32 Count = 0;
	for (const uint8 K : WaterKinds)
	{
		Count += K == static_cast<uint8>(Kind) ? 1 : 0;
	}
	return Count;
}

void FTerrain::SerializeSave(FArchive& Ar, int32 InVersion)
{
	Ar << PointsPerSide << CellSizeM << HalfSizeM << Seed << bFlat;
	if (InVersion >= 2)
	{
		Ar << Regions;
	}
	else if (Ar.IsLoading())
	{
		Regions = FTerrainRegions();
	}
	SerializeCompressed(Ar, Heights);
	SerializeCompressed(Ar, WaterLevels);
	SerializeCompressed(Ar, WaterKinds);
	if (Ar.IsLoading())
	{
		const int32 Cells = FMath::Max(PointsPerSide - 1, 0);
		if (Heights.Num() != PointsPerSide * PointsPerSide || WaterLevels.Num() != Cells * Cells || WaterKinds.Num() != Cells * Cells)
		{
			Ar.SetError();
			return;
		}
		Moisture.Init(0, Cells * Cells);
	}
}
