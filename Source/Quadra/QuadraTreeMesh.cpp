#include "QuadraTreeMesh.h"
#include "QuadraMeshBuilder.h"
#include "QuadraConfig.h"

namespace
{
	constexpr int32 BarkSlot = 0;
	constexpr int32 LeafSlot = 1;

	void AddCard(FQuadraMeshBuilder& Out, const FVector& CenterM, const FVector& Right, const FVector& Up, const FVector2D& SizeM, int32 Region, const FLinearColor& Tint)
	{
		const FVector C = CenterM * QuadraUnitsPerMeter;
		const FVector R = Right * SizeM.X * 0.5 * QuadraUnitsPerMeter;
		const FVector U = Up * SizeM.Y * 0.5 * QuadraUnitsPerMeter;
		const double U0 = Region / double(QuadraTreeMesh::AtlasRegions);
		const double U1 = (Region + 1) / double(QuadraTreeMesh::AtlasRegions);
		const FVector Normal = FVector::CrossProduct(Right, Up).GetSafeNormal();
		Out.AddFace({ C - R - U, C + R - U, C + R + U, C - R + U }, Normal, LeafSlot, Tint,
			{ FVector2D(U0, 1.0), FVector2D(U1, 1.0), FVector2D(U1, 0.0), FVector2D(U0, 0.0) });
	}
}

void QuadraTreeMesh::AddLod(const FTreeModel& Model, ETreeForm Form, int32 Lod, const FLinearColor& Bark, FQuadraMeshBuilder& Out)
{
	const int32 Sides = Lod == 0 ? 6 : (Lod == 1 ? 4 : 3);
	const int32 MaxDepth = Lod == 0 ? 255 : (Lod == 1 ? 2 : 0);
	for (const FTreeBranch& B : Model.Branches)
	{
		if (B.Depth > MaxDepth)
		{
			continue;
		}
		// A casca escurece um pouco nos galhos finos: dá volume sem textura.
		const FLinearColor Color = Bark * (1.f - 0.08f * FMath::Min<int32>(B.Depth, 4));
		Out.AddFrustum(B.Start * QuadraUnitsPerMeter, B.End * QuadraUnitsPerMeter, B.StartRadius * QuadraUnitsPerMeter, B.EndRadius * QuadraUnitsPerMeter, Sides, BarkSlot, Color);
	}

	if (Lod < 2)
	{
		// Cartões: no LOD 1 só um em dois, maiores, para a copa continuar fechada.
		for (int32 i = 0; i < Model.Leaves.Num(); ++i)
		{
			const FTreeLeaf& L = Model.Leaves[i];
			if (Lod == 1 && L.Region != 3 && i % 2 == 1)
			{
				continue;
			}
			const FVector Right = FVector::CrossProduct(L.Up, L.Normal).GetSafeNormal();
			const double Grow = (Lod == 1 && L.Region != 3) ? 1.4 : 1.0;
			// O tom do cartão varia com a altura: a copa clareia em cima.
			const float Light = Model.HeightM > 0.0 ? 0.8f + 0.25f * static_cast<float>(L.Center.Z / Model.HeightM) : 1.f;
			AddCard(Out, L.Center, Right, L.Up, L.Size * Grow, L.Region, FLinearColor(Light, Light, Light, 1.f));
		}
		return;
	}

	// De longe: dois cartões em pé cruzados e um deitado (a câmera quase sempre olha de cima), com a copa inteira desenhada.
	if (!Model.Crown.IsValid)
	{
		return;
	}
	const int32 Region = Form == ETreeForm::Conifer ? RegionConeCrown : RegionRoundCrown;
	const FVector Center = Model.Crown.GetCenter();
	const FVector Extent = Model.Crown.GetExtent();
	const double Width = FMath::Max(Extent.X, Extent.Y) * 2.0;
	for (int32 k = 0; k < 2; ++k)
	{
		const double Yaw = UE_PI * k / 2.0;
		const FVector Right(FMath::Cos(Yaw), FMath::Sin(Yaw), 0.0);
		AddCard(Out, Center, Right, FVector::UpVector, FVector2D(Width, Extent.Z * 2.0), Region, FLinearColor::White);
	}
	AddCard(Out, FVector(Center.X, Center.Y, Center.Z + Extent.Z * 0.35), FVector::ForwardVector, FVector::RightVector, FVector2D(Width * 0.9, Width * 0.9), RegionRoundCrown, FLinearColor::White);
}

UStaticMesh* QuadraTreeMesh::Build(UObject* Outer, FName Name, const FTreeModel& Model, ETreeForm Form, const FLinearColor& Bark, const TArray<float>& ScreenSizes)
{
	FQuadraMeshBuilder Lods[3];
	for (int32 Lod = 0; Lod < 3; ++Lod)
	{
		AddLod(Model, Form, Lod, Bark, Lods[Lod]);
	}
	return FQuadraMeshBuilder::BuildLods(Outer, Name, { &Lods[0], &Lods[1], &Lods[2] }, ScreenSizes, 2);
}
