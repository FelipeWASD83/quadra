#include "RoadProfile.h"
#include "CityData.h"
#include "RoadGeometry.h"
#include "Terrain.h"

double FRoadProfile::DeckAt(double S) const
{
	if (Samples.Num() == 0)
	{
		return 0.0;
	}
	if (S <= Samples[0].S)
	{
		return Samples[0].Deck;
	}
	for (int32 i = 1; i < Samples.Num(); ++i)
	{
		if (S <= Samples[i].S)
		{
			const double Span = FMath::Max(Samples[i].S - Samples[i - 1].S, 1e-6);
			return FMath::Lerp(Samples[i - 1].Deck, Samples[i].Deck, (S - Samples[i - 1].S) / Span);
		}
	}
	return Samples.Last().Deck;
}

bool FRoadProfile::IsBridgeAt(double S) const
{
	for (int32 i = 1; i < Samples.Num(); ++i)
	{
		if (S <= Samples[i].S)
		{
			return Samples[i].bBridge || Samples[i - 1].bBridge;
		}
	}
	return Samples.Num() > 0 && Samples.Last().bBridge;
}

double FRoadProfile::NodeHeight(const FTerrain& Terrain, const FVector2D& Point, const FRoadRules& Rules)
{
	double High = Terrain.SurfaceAt(Point);
	for (int32 i = 0; i < 8; ++i)
	{
		const double Angle = UE_DOUBLE_TWO_PI * i / 8.0;
		High = FMath::Max(High, Terrain.SurfaceAt(Point + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Rules.NodePadM));
	}
	return High;
}

FRoadProfile FRoadProfile::Build(const TArray<FVector2D>& Points, const FTerrain& Terrain, const FRoadRules& Rules, const FRoadType& Type)
{
	FRoadProfile Out;
	Out.Length = RoadGeometry::PolylineLength(Points);
	if (Points.Num() < 2 || Out.Length <= 0.0)
	{
		return Out;
	}
	const int32 Steps = FMath::Max(1, FMath::CeilToInt32(Out.Length / Rules.ProfileSampleM));
	const double Ds = Out.Length / Steps;
	Out.Samples.SetNum(Steps + 1);
	const double Half = Type.WidthM * 0.5;
	for (int32 i = 0; i <= Steps; ++i)
	{
		FRoadProfileSample& S = Out.Samples[i];
		S.S = Ds * i;
		const RoadGeometry::FPolylinePoint P = RoadGeometry::PointAt(Points, S.S);
		const FVector2D Side(-P.Tangent.Y, P.Tangent.X);
		S.Point = P.Point;
		S.bWater = Terrain.IsWaterAt(S.Point);
		S.Ground = Terrain.SurfaceAt(S.Point);
		S.GroundMax = FMath::Max3(S.Ground, Terrain.SurfaceAt(S.Point + Side * Half), Terrain.SurfaceAt(S.Point - Side * Half));
	}
	Out.bEndOnWater = Out.Samples[0].bWater || Out.Samples.Last().bWater;

	// Chão suavizado (só o seco: em cima da água o tabuleiro é a reta entre as margens).
	const int32 Window = FMath::Max(0, FMath::RoundToInt32(Rules.ProfileSmoothM * 0.5 / Ds));
	TArray<double> Deck;
	Deck.Init(0.0, Steps + 1);
	TArray<bool> Known;
	Known.Init(false, Steps + 1);
	for (int32 i = 0; i <= Steps; ++i)
	{
		if (Out.Samples[i].bWater)
		{
			continue;
		}
		double Sum = 0.0;
		int32 Count = 0;
		for (int32 k = FMath::Max(0, i - Window); k <= FMath::Min(Steps, i + Window); ++k)
		{
			if (!Out.Samples[k].bWater)
			{
				Sum += Out.Samples[k].GroundMax;
				++Count;
			}
		}
		Deck[i] = Sum / FMath::Max(Count, 1);
		Known[i] = true;
	}
	// As pontas no platô do nó: todo trecho que chega ao mesmo nó chega na mesma altura.
	Deck[0] = NodeHeight(Terrain, Out.Samples[0].Point, Rules);
	Deck[Steps] = NodeHeight(Terrain, Out.Samples[Steps].Point, Rules);
	Known[0] = Known[Steps] = true;
	for (int32 i = 0; i <= Steps; ++i)
	{
		if (Known[i])
		{
			continue;
		}
		int32 B = i;
		while (B <= Steps && !Known[B])
		{
			++B;
		}
		const int32 A = i - 1;
		for (int32 k = i; k < B; ++k)
		{
			const double T = static_cast<double>(k - A) / (B - A);
			Deck[k] = FMath::Lerp(Deck[A], Deck[B], T);
			Known[k] = true;
		}
		i = B - 1;
	}

	// Piso obrigatório: sobre a água, a superfície mais a folga; no seco, o chão mais alto da largura
	// (o terreno não atravessa o asfalto; na beira de um barranco a média puxaria a estrada para dentro
	// dele). O piso se espalha pela rampa: o tabuleiro já vem subindo antes da margem, e morro mais
	// íngreme que a rampa empurra o piso até a ponta, que é o platô do nó, e a estrada é recusada.
	const double Rise = Type.MaxGrade * Ds;
	TArray<double> Floor;
	Floor.Init(TNumericLimits<double>::Lowest(), Steps + 1);
	for (int32 i = 1; i < Steps; ++i)
	{
		Floor[i] = Out.Samples[i].bWater ? Out.Samples[i].Ground + Rules.BridgeWaterClearanceM : Out.Samples[i].GroundMax;
	}
	for (int32 i = 1; i <= Steps; ++i)
	{
		Floor[i] = FMath::Max(Floor[i], Floor[i - 1] - Rise);
	}
	for (int32 i = Steps - 1; i >= 0; --i)
	{
		Floor[i] = FMath::Max(Floor[i], Floor[i + 1] - Rise);
	}

	// Rampa: a diferença entre as pontas e a subida até a ponte têm de caber; depois três idas e
	// voltas prendendo cada passo na rampa máxima, sem descer do piso, com as pontas fixas.
	const double First = Deck[0], Last = Deck[Steps];
	Out.bEndsTooSteep = FMath::Abs(Last - First) > Type.MaxGrade * Out.Length + 0.01
		|| Floor[0] > First + 0.01 || Floor[Steps] > Last + 0.01;
	for (int32 i = 0; i <= Steps; ++i)
	{
		Deck[i] = FMath::Max(Deck[i], Floor[i]);
	}
	for (int32 Pass = 0; Pass < 3; ++Pass)
	{
		for (int32 i = 1; i <= Steps; ++i)
		{
			Deck[i] = FMath::Max(FMath::Clamp(Deck[i], Deck[i - 1] - Rise, Deck[i - 1] + Rise), Floor[i]);
		}
		Deck[Steps] = Last;
		for (int32 i = Steps - 1; i >= 0; --i)
		{
			Deck[i] = FMath::Max(FMath::Clamp(Deck[i], Deck[i + 1] - Rise, Deck[i + 1] + Rise), Floor[i]);
		}
		Deck[0] = First;
	}

	// Ponte onde o tabuleiro fica alto sobre o chão ou passa pela água; corte onde o chão sobe acima dele.
	double Run = 0.0, RunTallest = 0.0;
	for (int32 i = 0; i <= Steps; ++i)
	{
		FRoadProfileSample& S = Out.Samples[i];
		S.Deck = Deck[i];
		const double Below = S.bWater ? Terrain.HeightAt(S.Point) : S.Ground;
		S.bBridge = S.bWater || S.Deck - S.Ground > Rules.MaxFillM;
		Out.DeepestCutM = FMath::Max(Out.DeepestCutM, S.GroundMax - S.Deck);
		if (S.bBridge)
		{
			Run += i > 0 ? Ds : 0.0;
			RunTallest = FMath::Max(RunTallest, S.Deck - Below);
			Out.BridgeLengthM += i > 0 ? Ds : 0.0;
		}
		else
		{
			Run = 0.0;
		}
		Out.LongestBridgeM = FMath::Max(Out.LongestBridgeM, Run);
		Out.TallestBridgeM = FMath::Max(Out.TallestBridgeM, RunTallest);
	}
	return Out;
}
