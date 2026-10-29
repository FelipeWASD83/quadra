#pragma once

#include "CoreMinimal.h"

/**
 * Geometria 2D das estradas, em metros. Toda estrada é uma polilinha (reta =
 * dois pontos, curva = Bézier quadrática amostrada), então cruzamento,
 * distância e corte são sempre conta de polilinha.
 */
namespace RoadGeometry
{
	/** Ponto numa polilinha, achado por distância ao longo dela ou por proximidade. */
	struct FPolylinePoint
	{
		FVector2D Point = FVector2D::ZeroVector;
		FVector2D Tangent = FVector2D(1.0, 0.0);
		double Along = 0.0;
		/** Distância do ponto pedido até a polilinha (só em Closest). */
		double Distance = 0.0;
		int32 Segment = 0;
		double SegmentFraction = 0.0;
	};

	struct FSegmentHit
	{
		double Ta = 0.0;
		double Tb = 0.0;
		FVector2D Point = FVector2D::ZeroVector;
	};

	enum class ESegmentRelation : uint8
	{
		None,
		Cross,
		/** Paralelos, na mesma linha e sobrepostos por mais que a tolerância. */
		Overlap
	};

	QUADRASIM_API FVector2D QuadraticPoint(const FVector2D& A, const FVector2D& C, const FVector2D& B, double T);
	QUADRASIM_API FVector2D QuadraticTangent(const FVector2D& A, const FVector2D& C, const FVector2D& B, double T);
	/** Controle da sub-curva entre T0 e T1 (blossom da quadrática). */
	QUADRASIM_API FVector2D QuadraticSubControl(const FVector2D& A, const FVector2D& C, const FVector2D& B, double T0, double T1);
	/** Amostra a curva em segmentos de uns SampleM metros (no mínimo 4, no máximo 128). */
	QUADRASIM_API void SampleQuadratic(const FVector2D& A, const FVector2D& C, const FVector2D& B, double SampleM, TArray<FVector2D>& Out);

	QUADRASIM_API double PolylineLength(const TArray<FVector2D>& Points);
	QUADRASIM_API FPolylinePoint PointAt(const TArray<FVector2D>& Points, double Along);
	QUADRASIM_API FPolylinePoint Closest(const TArray<FVector2D>& Points, const FVector2D& Query);
	/** Parâmetro T da curva para uma distância ao longo da polilinha amostrada uniformemente em T. */
	QUADRASIM_API double ParameterAt(const TArray<FVector2D>& Points, double Along);

	QUADRASIM_API ESegmentRelation IntersectSegments(const FVector2D& A0, const FVector2D& A1, const FVector2D& B0, const FVector2D& B1, FSegmentHit& OutHit);
	QUADRASIM_API double SegmentDistance(const FVector2D& A0, const FVector2D& A1, const FVector2D& B0, const FVector2D& B1);
	QUADRASIM_API double PolylineDistance(const TArray<FVector2D>& A, const TArray<FVector2D>& B);

	/** Ângulo entre duas retas, de 0 a 90 graus (sentido não importa). */
	QUADRASIM_API double LineAngleDeg(const FVector2D& DirA, const FVector2D& DirB);
	/** Ângulo entre duas direções, de 0 a 180 graus. */
	QUADRASIM_API double DirectionAngleDeg(const FVector2D& DirA, const FVector2D& DirB);

	QUADRASIM_API FBox2D Bounds(const TArray<FVector2D>& Points, double Expand);
}
