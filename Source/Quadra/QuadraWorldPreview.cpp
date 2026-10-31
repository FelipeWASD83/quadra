#include "QuadraWorldPreview.h"
#include "Async/Async.h"
#include "Engine/Texture2D.h"
#include "LandPlots.h"
#include "QuadraSimLog.h"
#include "Terrain.h"

uint32 FQuadraWorldPreview::KeyOf(const FWorldOptions& O)
{
	// Só o que muda o mapa: semente, tamanho, relevo, recursos e o terreno inicial (o planalto vai com ele).
	uint32 Key = GetTypeHash(O.Seed);
	Key = HashCombine(Key, GetTypeHash(O.PlotsPerSide));
	Key = HashCombine(Key, GetTypeHash(static_cast<uint8>(O.Relief)));
	Key = HashCombine(Key, GetTypeHash(O.Resources));
	Key = HashCombine(Key, GetTypeHash(O.StartPlot));
	return Key == 0 ? 1 : Key;
}

void FQuadraWorldPreview::Request(const FCityData& BaseData, const FWorldOptions& Options)
{
	const uint32 Key = KeyOf(Options);
	if (Key == RunningKey || (Key == ShownKey && !Running.IsValid()) || (bHasNext && Key == NextKey))
	{
		return;
	}
	if (Running.IsValid())
	{
		NextData = BaseData;
		NextOptions = Options;
		NextKey = Key;
		bHasNext = true;
		return;
	}
	Start(BaseData, Options, Key);
}

void FQuadraWorldPreview::Start(const FCityData& BaseData, const FWorldOptions& Options, uint32 Key)
{
	RunningKey = Key;
	FCityData Copy = BaseData;
	Running = Async(EAsyncExecution::ThreadPool, [Data = MoveTemp(Copy), Options, Key]() mutable { return Build(MoveTemp(Data), Options, Key); });
}

void FQuadraWorldPreview::Tick()
{
	if (Running.IsValid() && Running.IsReady())
	{
		FResult Result = Running.Get();
		Running = TFuture<FResult>();
		RunningKey = 0;
		if (!Texture)
		{
			Texture = UTexture2D::CreateTransient(PixelSize, PixelSize, PF_B8G8R8A8, TEXT("PreviaDoMundo"));
			Texture->Filter = TF_Bilinear;
			Texture->SRGB = true;
			Texture->AddressX = TA_Clamp;
			Texture->AddressY = TA_Clamp;
			Texture->UpdateResource();
			Brush.SetResourceObject(Texture);
			Brush.ImageSize = FVector2D(PixelSize, PixelSize);
			Brush.DrawAs = ESlateBrushDrawType::Image;
		}
		FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
		void* Raw = Mip.BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(Raw, Result.Pixels.GetData(), Result.Pixels.Num() * sizeof(FColor));
		Mip.BulkData.Unlock();
		Texture->UpdateResource();
		ShownKey = Result.Key;
		Side = Result.Side;
		LastMs = Result.Ms;
		UE_LOG(LogCity, Log, TEXT("Prévia do mundo pronta em %.0f ms (%d x %d terrenos)"), Result.Ms, Result.Side, Result.Side);
	}
	if (!Running.IsValid() && bHasNext)
	{
		bHasNext = false;
		if (NextKey != ShownKey)
		{
			Start(NextData, NextOptions, NextKey);
		}
	}
}

int32 FQuadraWorldPreview::PlotAtUv(const FVector2D& Uv) const
{
	if (Uv.X < 0.0 || Uv.Y < 0.0 || Uv.X >= 1.0 || Uv.Y >= 1.0)
	{
		return INDEX_NONE;
	}
	// A imagem tem o norte (Y maior) em cima.
	const int32 X = FMath::Clamp(FMath::FloorToInt32(Uv.X * Side), 0, Side - 1);
	const int32 Y = FMath::Clamp(FMath::FloorToInt32((1.0 - Uv.Y) * Side), 0, Side - 1);
	return Y * Side + X;
}

FQuadraWorldPreview::FResult FQuadraWorldPreview::Build(FCityData Data, FWorldOptions Options, uint32 Key)
{
	const double Start = FPlatformTime::Seconds();
	FResult Result;
	Result.Key = Key;
	Options.ApplyTo(Data);
	FLandPlots Plots;
	Plots.Reset(Data.Plots, Data.General, Options.Seed, Options.StartPlot);
	FTerrain Terrain;
	Terrain.Generate(Data.Terrain, Data.General, Options.Seed, Plots.MakeRegions(Data.Plots));
	Result.Side = FMath::Max(1, Plots.GetSide());

	const double Half = Data.General.MapSizeM() * 0.5;
	const double Step = Half * 2.0 / PixelSize;
	const double Low = Terrain.GetMinHeight();
	const double Range = FMath::Max(1.0, Terrain.GetMaxHeight() - Low);
	const FVector2D Home = Plots.Num() > 1 ? Plots.Center(Plots.GetHomePlot()) : FVector2D::ZeroVector;
	const double PlotM = Data.General.MapSizeM() / Result.Side;
	Result.Pixels.SetNumUninitialized(PixelSize * PixelSize);
	for (int32 Row = 0; Row < PixelSize; ++Row)
	{
		for (int32 Col = 0; Col < PixelSize; ++Col)
		{
			// Linha 0 é o norte (Y maior), como a câmera começa olhando.
			const FVector2D P(-Half + (Col + 0.5) * Step, Half - (Row + 0.5) * Step);
			FLinearColor Color;
			if (Terrain.IsWaterAt(P))
			{
				const double Depth = FMath::Clamp((Terrain.WaterLevelAt(P) - Terrain.HeightAt(P)) / 6.0, 0.0, 1.0);
				Color = FMath::Lerp(FLinearColor(0.20f, 0.42f, 0.55f), FLinearColor(0.08f, 0.22f, 0.36f), static_cast<float>(Depth));
			}
			else
			{
				const double T = FMath::Clamp((Terrain.HeightAt(P) - Low) / Range, 0.0, 1.0);
				// Baixada verde, meia encosta amarelada, alto em pedra.
				Color = T < 0.45 ? FMath::Lerp(FLinearColor(0.30f, 0.45f, 0.22f), FLinearColor(0.55f, 0.55f, 0.32f), static_cast<float>(T / 0.45))
					: FMath::Lerp(FLinearColor(0.55f, 0.55f, 0.32f), FLinearColor(0.62f, 0.60f, 0.56f), static_cast<float>((T - 0.45) / 0.55));
				// Sombra do relevo: luz vinda do noroeste.
				const double Dx = Terrain.HeightAt(P + FVector2D(Step, 0.0)) - Terrain.HeightAt(P - FVector2D(Step, 0.0));
				const double Dy = Terrain.HeightAt(P + FVector2D(0.0, Step)) - Terrain.HeightAt(P - FVector2D(0.0, Step));
				const double Shade = FMath::Clamp(1.0 + (Dx - Dy) / (Step * 2.0) * 1.2, 0.55, 1.25);
				Color = Color * static_cast<float>(Shade);
			}
			// Divisas dos terrenos e o inicial marcado.
			const double Fx = FMath::Fmod(P.X + Half, PlotM), Fy = FMath::Fmod(P.Y + Half, PlotM);
			const bool bLine = FMath::Min(Fx, PlotM - Fx) < Step * 0.8 || FMath::Min(Fy, PlotM - Fy) < Step * 0.8;
			const bool bHome = FMath::Abs(P.X - Home.X) < PlotM * 0.5 && FMath::Abs(P.Y - Home.Y) < PlotM * 0.5;
			const bool bHomeEdge = bHome && (FMath::Abs(FMath::Abs(P.X - Home.X) - PlotM * 0.5) < Step * 2.5 || FMath::Abs(FMath::Abs(P.Y - Home.Y) - PlotM * 0.5) < Step * 2.5);
			if (bHomeEdge)
			{
				Color = FLinearColor(0.98f, 0.78f, 0.25f);
			}
			else if (bLine)
			{
				Color = Color * 0.55f;
			}
			else if (!bHome)
			{
				Color = FMath::Lerp(Color, FLinearColor(0.10f, 0.12f, 0.16f), 0.18f);
			}
			Color.A = 1.f;
			Result.Pixels[Row * PixelSize + Col] = Color.ToFColor(true);
		}
	}
	Result.Ms = (FPlatformTime::Seconds() - Start) * 1000.0;
	return Result;
}

void FQuadraWorldPreview::AddReferencedObjects(FReferenceCollector& Collector)
{
	Collector.AddReferencedObject(Texture);
}
