#include "RoadGeometry.h"

namespace RoadGeometry
{
	namespace
	{
		constexpr double ParallelEpsilon = 1e-9;
		/** Abaixo disso, dois segmentos paralelos colados contam como sobrepostos (metros). */
		constexpr double OverlapToleranceM = 0.05;

		FVector2D SafeDirection(const FVector2D& From, const FVector2D& To)
		{
			const FVector2D Delta = To - From;
			const double Size = Delta.Size();
			return Size > UE_DOUBLE_SMALL_NUMBER ? Delta / Size : FVector2D(1.0, 0.0);
		}

		double PointSegmentDistance(const FVector2D& P, const FVector2D& A, const FVector2D& B, double* OutT = nullptr)
		{
			const FVector2D AB = B - A;
			const double LengthSq = AB.SizeSquared();
			const double T = LengthSq > UE_DOUBLE_SMALL_NUMBER ? FMath::Clamp(FVector2D::DotProduct(P - A, AB) / LengthSq, 0.0, 1.0) : 0.0;
			if (OutT)
			{
				*OutT = T;
			}
			return FVector2D::Distance(P, A + AB * T);
		}
	}

	FVector2D QuadraticPoint(const FVector2D& A, const FVector2D& C, const FVector2D& B, double T)
	{
		const double U = 1.0 - T;
		return A * (U * U) + C * (2.0 * U * T) + B * (T * T);
	}

	FVector2D QuadraticTangent(const FVector2D& A, const FVector2D& C, const FVector2D& B, double T)
	{
		const FVector2D D = (C - A) * (2.0 * (1.0 - T)) + (B - C) * (2.0 * T);
		const double Size = D.Size();
		return Size > UE_DOUBLE_SMALL_NUMBER ? D / Size : SafeDirection(A, B);
	}

	FVector2D QuadraticSubControl(const FVector2D& A, const FVector2D& C, const FVector2D& B, double T0, double T1)
	{
		return A * ((1.0 - T0) * (1.0 - T1)) + C * ((1.0 - T0) * T1 + T0 * (1.0 - T1)) + B * (T0 * T1);
	}

	void SampleQuadratic(const FVector2D& A, const FVector2D& C, const FVector2D& B, double SampleM, TArray<FVector2D>& Out)
	{
		// Comprimento aproximado pelo polígono de controle; só serve para escolher quantas amostras.
		const double Estimate = 0.5 * (FVector2D::Distance(A, B) + FVector2D::Distance(A, C) + FVector2D::Distance(C, B));
		const int32 Segments = FMath::Clamp(FMath::CeilToInt32(Estimate / FMath::Max(SampleM, 0.1)), 4, 128);
		Out.Reset(Segments + 1);
		for (int32 i = 0; i <= Segments; ++i)
		{
			Out.Add(QuadraticPoint(A, C, B, static_cast<double>(i) / Segments));
		}
	}

	double PolylineLength(const TArray<FVector2D>& Points)
	{
		double Length = 0.0;
		for (int32 i = 1; i < Points.Num(); ++i)
		{
			Length += FVector2D::Distance(Points[i - 1], Points[i]);
		}
		return Length;
	}

	FPolylinePoint PointAt(const TArray<FVector2D>& Points, double Along)
	{
		FPolylinePoint Out;
		if (Points.Num() == 0)
		{
			return Out;
		}
		if (Points.Num() == 1)
		{
			Out.Point = Points[0];
			return Out;
		}
		double Walked = 0.0;
		const double Target = FMath::Max(0.0, Along);
		for (int32 i = 1; i < Points.Num(); ++i)
		{
			const double SegmentLength = FVector2D::Distance(Points[i - 1], Points[i]);
			if (Walked + SegmentLength >= Target || i == Points.Num() - 1)
			{
				const double F = SegmentLength > UE_DOUBLE_SMALL_NUMBER ? FMath::Clamp((Target - Walked) / SegmentLength, 0.0, 1.0) : 0.0;
				Out.Point = FMath::Lerp(Points[i - 1], Points[i], F);
				Out.Tangent = SafeDirection(Points[i - 1], Points[i]);
				Out.Along = Walked + F * SegmentLength;
				Out.Segment = i - 1;
				Out.SegmentFraction = F;
				return Out;
			}
			Walked += SegmentLength;
		}
		return Out;
	}

	FPolylinePoint Closest(const TArray<FVector2D>& Points, const FVector2D& Query)
	{
		FPolylinePoint Best;
		Best.Distance = TNumericLimits<double>::Max();
		double Walked = 0.0;
		for (int32 i = 1; i < Points.Num(); ++i)
		{
			double T = 0.0;
			const double Distance = PointSegmentDistance(Query, Points[i - 1], Points[i], &T);
			const double SegmentLength = FVector2D::Distance(Points[i - 1], Points[i]);
			if (Distance < Best.Distance)
			{
				Best.Distance = Distance;
				Best.Point = FMath::Lerp(Points[i - 1], Points[i], T);
				Best.Tangent = SafeDirection(Points[i - 1], Points[i]);
				Best.Along = Walked + T * SegmentLength;
				Best.Segment = i - 1;
				Best.SegmentFraction = T;
			}
			Walked += SegmentLength;
		}
		return Best;
	}

	double ParameterAt(const TArray<FVector2D>& Points, double Along)
	{
		if (Points.Num() < 2)
		{
			return 0.0;
		}
		const FPolylinePoint P = PointAt(Points, Along);
		return (P.Segment + P.SegmentFraction) / static_cast<double>(Points.Num() - 1);
	}

	ESegmentRelation IntersectSegments(const FVector2D& A0, const FVector2D& A1, const FVector2D& B0, const FVector2D& B1, FSegmentHit& OutHit)
	{
		const FVector2D R = A1 - A0;
		const FVector2D S = B1 - B0;
		const double Denominator = FVector2D::CrossProduct(R, S);
		const FVector2D QP = B0 - A0;
		const double LengthR = R.Size();
		const double LengthS = S.Size();
		if (LengthR < UE_DOUBLE_SMALL_NUMBER || LengthS < UE_DOUBLE_SMALL_NUMBER)
		{
			return ESegmentRelation::None;
		}

		if (FMath::Abs(Denominator) <= ParallelEpsilon * LengthR * LengthS)
		{
			// Paralelos: só interessa se estão na mesma linha e se sobrepõem.
			const double LineDistance = FMath::Abs(FVector2D::CrossProduct(QP, R)) / LengthR;
			if (LineDistance > OverlapToleranceM)
			{
				return ESegmentRelation::None;
			}
			const double T0 = FVector2D::DotProduct(B0 - A0, R) / (LengthR * LengthR);
			const double T1 = FVector2D::DotProduct(B1 - A0, R) / (LengthR * LengthR);
			const double Low = FMath::Max(0.0, FMath::Min(T0, T1));
			const double High = FMath::Min(1.0, FMath::Max(T0, T1));
			return (High - Low) * LengthR > OverlapToleranceM ? ESegmentRelation::Overlap : ESegmentRelation::None;
		}

		const double T = FVector2D::CrossProduct(QP, S) / Denominator;
		const double U = FVector2D::CrossProduct(QP, R) / Denominator;
		// Folga de 0,1 mm: encostar exatamente na ponta conta como cruzamento.
		const double SlackA = 1e-4 / LengthR;
		const double SlackB = 1e-4 / LengthS;
		if (T < -SlackA || T > 1.0 + SlackA || U < -SlackB || U > 1.0 + SlackB)
		{
			return ESegmentRelation::None;
		}
		OutHit.Ta = FMath::Clamp(T, 0.0, 1.0);
		OutHit.Tb = FMath::Clamp(U, 0.0, 1.0);
		OutHit.Point = A0 + R * OutHit.Ta;
		return ESegmentRelation::Cross;
	}

	double SegmentDistance(const FVector2D& A0, const FVector2D& A1, const FVector2D& B0, const FVector2D& B1)
	{
		FSegmentHit Hit;
		if (IntersectSegments(A0, A1, B0, B1, Hit) != ESegmentRelation::None)
		{
			return 0.0;
		}
		return FMath::Min(FMath::Min(PointSegmentDistance(A0, B0, B1), PointSegmentDistance(A1, B0, B1)),
			FMath::Min(PointSegmentDistance(B0, A0, A1), PointSegmentDistance(B1, A0, A1)));
	}

	double PolylineDistance(const TArray<FVector2D>& A, const TArray<FVector2D>& B)
	{
		double Best = TNumericLimits<double>::Max();
		for (int32 i = 1; i < A.Num(); ++i)
		{
			for (int32 k = 1; k < B.Num(); ++k)
			{
				Best = FMath::Min(Best, SegmentDistance(A[i - 1], A[i], B[k - 1], B[k]));
			}
		}
		return Best;
	}

	double LineAngleDeg(const FVector2D& DirA, const FVector2D& DirB)
	{
		const double Cos = FMath::Abs(FVector2D::DotProduct(DirA.GetSafeNormal(), DirB.GetSafeNormal()));
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Cos, 0.0, 1.0)));
	}

	double DirectionAngleDeg(const FVector2D& DirA, const FVector2D& DirB)
	{
		const double Cos = FVector2D::DotProduct(DirA.GetSafeNormal(), DirB.GetSafeNormal());
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Cos, -1.0, 1.0)));
	}

	FBox2D Bounds(const TArray<FVector2D>& Points, double Expand)
	{
		FBox2D Box(ForceInit);
		for (const FVector2D& P : Points)
		{
			Box += P;
		}
		return Box.ExpandBy(Expand);
	}
}
