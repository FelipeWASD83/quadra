#include "TreeShape.h"
#include "Math/RandomStream.h"

namespace
{
	struct FTreeGrower
	{
		const FTreeSpecies& Species;
		FTreeModel& Out;
		FRandomStream Random;

		FTreeGrower(const FTreeSpecies& InSpecies, uint32 Seed, FTreeModel& InOut)
			: Species(InSpecies), Out(InOut), Random(static_cast<int32>(Seed & 0x7fffffff))
		{
		}

		double Rand(double Min, double Max) { return Min + (Max - Min) * Random.GetFraction(); }

		/** Um eixo qualquer perpendicular a Dir, girado ao acaso em volta dele. */
		FVector RandomPerpendicular(const FVector& Dir)
		{
			const FVector Helper = FMath::Abs(Dir.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector;
			const FVector A = FVector::CrossProduct(Dir, Helper).GetSafeNormal();
			const FVector B = FVector::CrossProduct(Dir, A);
			const double Phase = Rand(0.0, UE_TWO_PI);
			return A * FMath::Cos(Phase) + B * FMath::Sin(Phase);
		}

		void Branch(const FVector& Start, const FVector& End, double R0, double R1, int32 Depth)
		{
			FTreeBranch& B = Out.Branches.AddDefaulted_GetRef();
			B.Start = Start;
			B.End = End;
			B.StartRadius = static_cast<float>(FMath::Max(0.02, R0));
			B.EndRadius = static_cast<float>(FMath::Max(0.015, R1));
			B.Depth = static_cast<uint8>(FMath::Clamp(Depth, 0, 255));
		}

		void Leaf(const FVector& Center, double Size, uint8 Region = 0)
		{
			FTreeLeaf& L = Out.Leaves.AddDefaulted_GetRef();
			L.Center = Center;
			// Cartões em pé ou meio deitados, virados para lados sorteados: de cima e de lado a copa fecha.
			const double Yaw = Rand(0.0, UE_TWO_PI);
			const double Tilt = Rand(-0.6, 0.6);
			L.Normal = FVector(FMath::Cos(Yaw) * FMath::Cos(Tilt), FMath::Sin(Yaw) * FMath::Cos(Tilt), FMath::Sin(Tilt)).GetSafeNormal();
			const FVector Side = FVector::CrossProduct(FVector::UpVector, L.Normal).GetSafeNormal();
			L.Up = FVector::CrossProduct(L.Normal, Side).GetSafeNormal();
			L.Size = FVector2D(Size, Size);
			L.Region = Region;
		}

		void Grow(const FVector& Start, const FVector& Dir, double Length, double Radius, int32 Depth)
		{
			const FVector End = Start + Dir * Length;
			const bool bTip = Depth >= Species.Depth;
			Branch(Start, End, Radius, Radius * (bTip ? 0.4 : 0.7), Depth);
			if (bTip)
			{
				for (int32 i = 0; i < Species.LeavesPerTip; ++i)
				{
					const FVector Jitter = FVector(Rand(-1, 1), Rand(-1, 1), Rand(-0.5, 1)) * Species.LeafSizeM * 0.35;
					Leaf(End + Jitter, Species.LeafSizeM * Rand(0.8, 1.25));
				}
				return;
			}
			if (Depth >= Species.Depth - 1)
			{
				// Folhas também no meio dos últimos galhos: a copa não fica oca.
				Leaf(Start + Dir * Length * 0.6, Species.LeafSizeM * Rand(0.7, 1.0));
			}
			const int32 Count = FMath::Max(1, Species.Children + (Random.GetFraction() < 0.3 ? 1 : 0) - (Random.GetFraction() < 0.2 ? 1 : 0));
			for (int32 c = 0; c < Count; ++c)
			{
				const FVector Axis = RandomPerpendicular(Dir);
				const double Angle = FMath::DegreesToRadians(Species.AngleDeg * Rand(0.7, 1.3));
				FVector NewDir = Dir * FMath::Cos(Angle) + Axis * FMath::Sin(Angle);
				NewDir = (NewDir + FVector::UpVector * Species.Upward).GetSafeNormal();
				Grow(End, NewDir, Length * Species.LengthRatio * Rand(0.85, 1.1), Radius * 0.62, Depth + 1);
			}
		}

		void Branching()
		{
			const double Height = Species.HeightM * Rand(0.85, 1.15);
			const double TrunkH = Height * Rand(0.3, 0.42);
			const FVector Lean = FVector(Rand(-0.08, 0.08), Rand(-0.08, 0.08), 1.0).GetSafeNormal();
			const FVector Top = Lean * TrunkH;
			Branch(FVector::ZeroVector, Top, Species.TrunkRadiusM, Species.TrunkRadiusM * 0.75, 0);
			// O tronco abre nos primeiros galhos, cada um com o comprimento que leva a copa até a altura.
			const double FirstLength = (Height - TrunkH) * 0.42;
			const int32 Count = FMath::Max(2, Species.Children);
			for (int32 c = 0; c < Count; ++c)
			{
				const FVector Axis = RandomPerpendicular(Lean);
				const double Angle = FMath::DegreesToRadians(Species.AngleDeg * Rand(0.6, 1.1));
				const FVector Dir = (Lean * FMath::Cos(Angle) + Axis * FMath::Sin(Angle) + FVector::UpVector * Species.Upward).GetSafeNormal();
				Grow(Top, Dir, FirstLength * Rand(0.85, 1.1), Species.TrunkRadiusM * 0.6, 1);
			}
		}

		void Conifer()
		{
			const double Height = Species.HeightM * Rand(0.85, 1.15);
			const int32 Segments = 4;
			for (int32 s = 0; s < Segments; ++s)
			{
				const double R0 = Species.TrunkRadiusM * (1.0 - s / double(Segments));
				const double R1 = Species.TrunkRadiusM * (1.0 - (s + 1) / double(Segments)) + 0.02;
				Branch(FVector(0, 0, Height * s / Segments), FVector(0, 0, Height * (s + 1) / Segments), R0, R1, 0);
			}
			const int32 Whorls = FMath::Max(3, Species.Depth * 2 + 2);
			const double CrownBase = Height * Rand(0.18, 0.28);
			const double CrownRadius = Height * Rand(0.2, 0.26);
			for (int32 w = 0; w < Whorls; ++w)
			{
				const double T = w / double(Whorls);
				const double Z = FMath::Lerp(CrownBase, Height * 0.96, T);
				const double Reach = CrownRadius * (1.0 - T) * Rand(0.85, 1.1) + 0.3;
				const int32 Count = Species.Children + 2;
				const double Phase = Rand(0.0, UE_TWO_PI);
				for (int32 c = 0; c < Count; ++c)
				{
					const double Yaw = Phase + UE_TWO_PI * c / Count + Rand(-0.25, 0.25);
					const FVector Dir = FVector(FMath::Cos(Yaw), FMath::Sin(Yaw), -FMath::Tan(FMath::DegreesToRadians(Species.AngleDeg * 0.3))).GetSafeNormal();
					const FVector Start(0, 0, Z);
					const FVector End = Start + Dir * Reach;
					Branch(Start, End, Species.TrunkRadiusM * 0.25 * (1.0 - T) + 0.03, 0.02, 1);
					const int32 Leaves = FMath::Max(1, FMath::RoundToInt32(Reach / (Species.LeafSizeM * 0.7)));
					for (int32 l = 0; l < Leaves; ++l)
					{
						Leaf(FMath::Lerp(Start, End, (l + 1.0) / (Leaves + 0.5)), Species.LeafSizeM * Rand(0.8, 1.1));
					}
				}
			}
			Leaf(FVector(0, 0, Height * 0.98), Species.LeafSizeM * 0.9);
		}

		void Palm()
		{
			const double Height = Species.HeightM * Rand(0.85, 1.15);
			const double Yaw = Rand(0.0, UE_TWO_PI);
			const FVector LeanDir(FMath::Cos(Yaw), FMath::Sin(Yaw), 0.0);
			const double LeanAmount = Rand(0.05, 0.25);
			const int32 Segments = 6;
			FVector Previous = FVector::ZeroVector;
			for (int32 s = 1; s <= Segments; ++s)
			{
				const double T = s / double(Segments);
				// O tronco curva aos poucos: a inclinação cresce com o quadrado da altura.
				const FVector Point = FVector(0, 0, Height * T) + LeanDir * (Height * LeanAmount * T * T);
				Branch(Previous, Point, Species.TrunkRadiusM * (1.0 - 0.25 * (T - 1.0 / Segments)), Species.TrunkRadiusM * (1.0 - 0.25 * T), 0);
				Previous = Point;
			}
			const int32 Fronds = FMath::Max(5, Species.Children * 3);
			const double Phase = Rand(0.0, UE_TWO_PI);
			for (int32 f = 0; f < Fronds; ++f)
			{
				const double A = Phase + UE_TWO_PI * f / Fronds + Rand(-0.15, 0.15);
				const FVector Out2D(FMath::Cos(A), FMath::Sin(A), 0.0);
				const double Droop = FMath::DegreesToRadians(Rand(10.0, Species.AngleDeg));
				const FVector Along = (Out2D * FMath::Cos(Droop) - FVector::UpVector * FMath::Sin(Droop)).GetSafeNormal();
				const double Length = Species.LeafSizeM * Rand(0.85, 1.15);
				FTreeLeaf& L = Out.Leaves.AddDefaulted_GetRef();
				L.Center = Previous + Along * Length * 0.5;
				L.Up = Along;
				L.Normal = FVector::CrossProduct(Along, FVector::CrossProduct(FVector::UpVector, Along).GetSafeNormal()).GetSafeNormal();
				L.Size = FVector2D(Length * 0.32, Length);
				L.Region = 3;
			}
		}
	};

	void HashTreeInt(uint32& Hash, int64 Value)
	{
		for (int32 i = 0; i < 8; ++i)
		{
			Hash = (Hash ^ static_cast<uint8>(Value >> (i * 8))) * 16777619u;
		}
	}

	void HashTreeVector(uint32& Hash, const FVector& V)
	{
		HashTreeInt(Hash, FMath::RoundToInt64(V.X * 1000.0));
		HashTreeInt(Hash, FMath::RoundToInt64(V.Y * 1000.0));
		HashTreeInt(Hash, FMath::RoundToInt64(V.Z * 1000.0));
	}
}

bool FTreeGenerator::ParseForm(const FString& Text, ETreeForm& Out)
{
	if (Text == TEXT("galhos")) { Out = ETreeForm::Branching; return true; }
	if (Text == TEXT("conifera")) { Out = ETreeForm::Conifer; return true; }
	if (Text == TEXT("palmeira")) { Out = ETreeForm::Palm; return true; }
	return false;
}

void FTreeGenerator::Generate(const FTreeSpecies& Species, uint32 Seed, FTreeModel& Out)
{
	Out = FTreeModel();
	FTreeGrower Grower(Species, Seed, Out);
	switch (Species.Form)
	{
	case ETreeForm::Conifer: Grower.Conifer(); break;
	case ETreeForm::Palm: Grower.Palm(); break;
	default: Grower.Branching(); break;
	}
	for (const FTreeLeaf& Leaf : Out.Leaves)
	{
		const double Half = FMath::Max(Leaf.Size.X, Leaf.Size.Y) * 0.5;
		Out.Crown += Leaf.Center + FVector(Half, Half, Half);
		Out.Crown += Leaf.Center - FVector(Half, Half, Half);
	}
	for (const FTreeBranch& Branch : Out.Branches)
	{
		Out.HeightM = FMath::Max(Out.HeightM, FMath::Max(Branch.Start.Z, Branch.End.Z));
	}
	if (Out.Crown.IsValid)
	{
		Out.HeightM = FMath::Max(Out.HeightM, Out.Crown.Max.Z);
	}
}

uint32 FTreeGenerator::Hash(const FTreeModel& Model)
{
	uint32 Hash = 2166136261u;
	for (const FTreeBranch& B : Model.Branches)
	{
		HashTreeVector(Hash, B.Start);
		HashTreeVector(Hash, B.End);
		HashTreeInt(Hash, FMath::RoundToInt64(B.StartRadius * 1000.0));
		HashTreeInt(Hash, FMath::RoundToInt64(B.EndRadius * 1000.0));
		HashTreeInt(Hash, B.Depth);
	}
	for (const FTreeLeaf& L : Model.Leaves)
	{
		HashTreeVector(Hash, L.Center);
		HashTreeVector(Hash, L.Normal);
		HashTreeVector(Hash, L.Up);
		HashTreeVector(Hash, FVector(L.Size.X, L.Size.Y, L.Region));
	}
	return Hash;
}
