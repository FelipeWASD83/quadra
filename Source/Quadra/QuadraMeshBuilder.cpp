#include "QuadraMeshBuilder.h"
#include "Engine/StaticMesh.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshResources.h"

namespace
{
	FName MeshSlotName(int32 Slot)
	{
		return FName(*FString::Printf(TEXT("Material%d"), Slot));
	}
}

void FQuadraMeshBuilder::AddFace(const TArray<FVector>& Corners, const FVector& Normal, int32 Slot, const FLinearColor& Color, const TArray<FVector2D>& UVs)
{
	if (Corners.Num() < 3)
	{
		return;
	}
	FFace& Face = Faces.AddDefaulted_GetRef();
	Face.Corners = Corners;
	Face.UVs = UVs.Num() == Corners.Num() ? UVs : TArray<FVector2D>();
	Face.Normal = Normal.GetSafeNormal();
	Face.Color = Color;
	Face.Slot = Slot;
	Face.Flag = Flag;
	// A Unreal desenha a face cujo giro (B - A) x (C - A) aponta para dentro (a mesma regra da malha das estradas).
	const FVector Cross = FVector::CrossProduct(Corners[1] - Corners[0], Corners[2] - Corners[0]);
	if (FVector::DotProduct(Cross, Face.Normal) > 0.0)
	{
		Algo::Reverse(Face.Corners);
		Algo::Reverse(Face.UVs);
	}
}

void FQuadraMeshBuilder::AddPrism(const TArray<FVector2D>& Section, double HalfLength)
{
	TArray<FVector> Near, Far;
	for (const FVector2D& P : Section)
	{
		Near.Add(FVector(-HalfLength, P.X, P.Y));
		Far.Add(FVector(HalfLength, P.X, P.Y));
	}
	AddFace(Near, FVector(-1.0, 0.0, 0.0));
	AddFace(Far, FVector(1.0, 0.0, 0.0));
	for (int32 i = 0; i < Section.Num(); ++i)
	{
		const FVector2D A = Section[i];
		const FVector2D B = Section[(i + 1) % Section.Num()];
		const FVector2D Edge = B - A;
		// Seção anti-horária: a normal de fora fica à direita da aresta.
		const FVector Normal(0.0, Edge.Y, -Edge.X);
		AddFace({ FVector(-HalfLength, A.X, A.Y), FVector(HalfLength, A.X, A.Y), FVector(HalfLength, B.X, B.Y), FVector(-HalfLength, B.X, B.Y) }, Normal);
	}
}

void FQuadraMeshBuilder::AddBox(const FVector& Center, const FVector& Size, int32 Slot, const FLinearColor& Color)
{
	const FVector H = Size * 0.5;
	const FVector C = Center;
	AddFace({ C + FVector(-H.X, -H.Y, H.Z), C + FVector(H.X, -H.Y, H.Z), C + FVector(H.X, H.Y, H.Z), C + FVector(-H.X, H.Y, H.Z) }, FVector::UpVector, Slot, Color);
	AddFace({ C + FVector(-H.X, -H.Y, -H.Z), C + FVector(H.X, -H.Y, -H.Z), C + FVector(H.X, H.Y, -H.Z), C + FVector(-H.X, H.Y, -H.Z) }, FVector::DownVector, Slot, Color);
	AddFace({ C + FVector(H.X, -H.Y, -H.Z), C + FVector(H.X, H.Y, -H.Z), C + FVector(H.X, H.Y, H.Z), C + FVector(H.X, -H.Y, H.Z) }, FVector::ForwardVector, Slot, Color);
	AddFace({ C + FVector(-H.X, -H.Y, -H.Z), C + FVector(-H.X, H.Y, -H.Z), C + FVector(-H.X, H.Y, H.Z), C + FVector(-H.X, -H.Y, H.Z) }, FVector::BackwardVector, Slot, Color);
	AddFace({ C + FVector(-H.X, H.Y, -H.Z), C + FVector(H.X, H.Y, -H.Z), C + FVector(H.X, H.Y, H.Z), C + FVector(-H.X, H.Y, H.Z) }, FVector::RightVector, Slot, Color);
	AddFace({ C + FVector(-H.X, -H.Y, -H.Z), C + FVector(H.X, -H.Y, -H.Z), C + FVector(H.X, -H.Y, H.Z), C + FVector(-H.X, -H.Y, H.Z) }, FVector::LeftVector, Slot, Color);
}

void FQuadraMeshBuilder::AddFrustum(const FVector& Start, const FVector& End, double StartRadius, double EndRadius, int32 Sides, int32 Slot, const FLinearColor& Color)
{
	const FVector Axis = (End - Start).GetSafeNormal();
	if (Axis.IsNearlyZero() || Sides < 3)
	{
		return;
	}
	const FVector Helper = FMath::Abs(Axis.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector;
	const FVector A = FVector::CrossProduct(Axis, Helper).GetSafeNormal();
	const FVector B = FVector::CrossProduct(Axis, A);
	for (int32 i = 0; i < Sides; ++i)
	{
		const double T0 = UE_TWO_PI * i / Sides, T1 = UE_TWO_PI * (i + 1) / Sides;
		const FVector D0 = A * FMath::Cos(T0) + B * FMath::Sin(T0);
		const FVector D1 = A * FMath::Cos(T1) + B * FMath::Sin(T1);
		const FVector Normal = (D0 + D1).GetSafeNormal();
		AddFace({ Start + D0 * StartRadius, Start + D1 * StartRadius, End + D1 * EndRadius, End + D0 * EndRadius }, Normal, Slot, Color,
			{ FVector2D(i / double(Sides), 0.0), FVector2D((i + 1) / double(Sides), 0.0), FVector2D((i + 1) / double(Sides), 1.0), FVector2D(i / double(Sides), 1.0) });
	}
}

void FQuadraMeshBuilder::AddOrientedBox(const FVector& Center, const FVector& Size, const FQuat& Rotation, const FVector& Pivot, const FLinearColor& Color)
{
	const FVector H = Size * 0.5;
	auto P = [&](double X, double Y, double Z) { return Pivot + Rotation.RotateVector(Center + FVector(X, Y, Z) - Pivot); };
	auto N = [&](const FVector& Axis) { return Rotation.RotateVector(Axis); };
	AddFace({ P(-H.X, -H.Y, H.Z), P(H.X, -H.Y, H.Z), P(H.X, H.Y, H.Z), P(-H.X, H.Y, H.Z) }, N(FVector::UpVector), 0, Color);
	AddFace({ P(-H.X, -H.Y, -H.Z), P(H.X, -H.Y, -H.Z), P(H.X, H.Y, -H.Z), P(-H.X, H.Y, -H.Z) }, N(FVector::DownVector), 0, Color);
	AddFace({ P(H.X, -H.Y, -H.Z), P(H.X, H.Y, -H.Z), P(H.X, H.Y, H.Z), P(H.X, -H.Y, H.Z) }, N(FVector::ForwardVector), 0, Color);
	AddFace({ P(-H.X, -H.Y, -H.Z), P(-H.X, H.Y, -H.Z), P(-H.X, H.Y, H.Z), P(-H.X, -H.Y, H.Z) }, N(FVector::BackwardVector), 0, Color);
	AddFace({ P(-H.X, H.Y, -H.Z), P(H.X, H.Y, -H.Z), P(H.X, H.Y, H.Z), P(-H.X, H.Y, H.Z) }, N(FVector::RightVector), 0, Color);
	AddFace({ P(-H.X, -H.Y, -H.Z), P(H.X, -H.Y, -H.Z), P(H.X, -H.Y, H.Z), P(-H.X, -H.Y, H.Z) }, N(FVector::LeftVector), 0, Color);
}

void FQuadraMeshBuilder::AddCylinder(const FVector& Center, const FVector& Axis, double Radius, double Length, int32 Sides, double StartAngle, const FLinearColor& Color)
{
	const FVector Dir = Axis.GetSafeNormal();
	const FVector Helper = FMath::Abs(Dir.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector;
	const FVector A = FVector::CrossProduct(Dir, Helper).GetSafeNormal();
	const FVector B = FVector::CrossProduct(Dir, A);
	const FVector Near = Center - Dir * Length * 0.5, Far = Center + Dir * Length * 0.5;
	TArray<FVector> CapNear, CapFar;
	for (int32 i = 0; i < Sides; ++i)
	{
		const double T0 = StartAngle + UE_TWO_PI * i / Sides, T1 = StartAngle + UE_TWO_PI * (i + 1) / Sides;
		const FVector D0 = A * FMath::Cos(T0) + B * FMath::Sin(T0);
		const FVector D1 = A * FMath::Cos(T1) + B * FMath::Sin(T1);
		AddFace({ Near + D0 * Radius, Near + D1 * Radius, Far + D1 * Radius, Far + D0 * Radius }, (D0 + D1).GetSafeNormal(), 0, Color);
		CapNear.Add(Near + D0 * Radius);
		CapFar.Add(Far + D0 * Radius);
	}
	AddFace(CapNear, -Dir, 0, Color);
	AddFace(CapFar, Dir, 0, Color);
}

int32 FQuadraMeshBuilder::NumCorners() const
{
	int32 Total = 0;
	for (const FFace& Face : Faces)
	{
		Total += Face.Corners.Num();
	}
	return Total;
}

void FQuadraMeshBuilder::GetCorners(TArray<FVector>& Out) const
{
	Out.Reset(NumCorners());
	for (const FFace& Face : Faces)
	{
		Out.Append(Face.Corners);
	}
}

int32 FQuadraMeshBuilder::NumTriangles() const
{
	int32 Total = 0;
	for (const FFace& Face : Faces)
	{
		Total += Face.Corners.Num() - 2;
	}
	return Total;
}

uint32 FQuadraMeshBuilder::Hash() const
{
	uint32 Hash = 2166136261u;
	auto Mix = [&Hash](int64 Value)
	{
		for (int32 i = 0; i < 8; ++i)
		{
			Hash = (Hash ^ static_cast<uint8>(Value >> (i * 8))) * 16777619u;
		}
	};
	for (const FFace& Face : Faces)
	{
		Mix(Face.Slot);
		Mix(FMath::RoundToInt64(Face.Flag * 100.0));
		Mix(Face.Color.ToFColor(false).DWColor());
		for (const FVector& C : Face.Corners)
		{
			Mix(FMath::RoundToInt64(C.X * 10.0));
			Mix(FMath::RoundToInt64(C.Y * 10.0));
			Mix(FMath::RoundToInt64(C.Z * 10.0));
		}
		for (const FVector2D& UV : Face.UVs)
		{
			Mix(FMath::RoundToInt64(UV.X * 10000.0));
			Mix(FMath::RoundToInt64(UV.Y * 10000.0));
		}
		Mix(FMath::RoundToInt64(Face.Normal.X * 1000.0));
		Mix(FMath::RoundToInt64(Face.Normal.Y * 1000.0));
		Mix(FMath::RoundToInt64(Face.Normal.Z * 1000.0));
	}
	return Hash;
}

void FQuadraMeshBuilder::Describe(FMeshDescription& Mesh, int32 SlotCount) const
{
	FStaticMeshAttributes Attributes(Mesh);
	Attributes.Register();
	TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
	TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector3f> Tangents = Attributes.GetVertexInstanceTangents();
	TVertexInstanceAttributesRef<float> Signs = Attributes.GetVertexInstanceBinormalSigns();
	TVertexInstanceAttributesRef<FVector4f> Colors = Attributes.GetVertexInstanceColors();
	TVertexInstanceAttributesRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();
	TPolygonGroupAttributesRef<FName> SlotNames = Attributes.GetPolygonGroupMaterialSlotNames();
	UVs.SetNumChannels(2);
	const int32 TotalCorners = FMath::Max(1, NumCorners());
	int32 CornerIndex = 0;
	TArray<FPolygonGroupID> Groups;
	for (int32 Slot = 0; Slot < SlotCount; ++Slot)
	{
		Groups.Add(Mesh.CreatePolygonGroup());
		SlotNames[Groups.Last()] = MeshSlotName(Slot);
	}

	for (const FFace& Face : Faces)
	{
		// Sem UV dada: projeção plana na face, em metros.
		const FVector Tangent = FMath::Abs(Face.Normal.Z) > 0.9 ? FVector::ForwardVector : FVector::CrossProduct(FVector::UpVector, Face.Normal).GetSafeNormal();
		const FVector Bitangent = FVector::CrossProduct(Face.Normal, Tangent);
		const FLinearColor Color = Face.Color;
		TArray<FVertexInstanceID> Instances;
		for (int32 i = 0; i < Face.Corners.Num(); ++i)
		{
			const FVector& Corner = Face.Corners[i];
			const FVertexID Vertex = Mesh.CreateVertex();
			Positions[Vertex] = FVector3f(Corner);
			const FVertexInstanceID Instance = Mesh.CreateVertexInstance(Vertex);
			Normals[Instance] = FVector3f(Face.Normal);
			Tangents[Instance] = FVector3f(Tangent);
			Signs[Instance] = 1.f;
			Colors[Instance] = FVector4f(Color.R, Color.G, Color.B, Color.A);
			const FVector2D UV = Face.UVs.Num() ? Face.UVs[i] : FVector2D(FVector::DotProduct(Corner, Tangent) / 100.0, FVector::DotProduct(Corner, Bitangent) / 100.0);
			UVs.Set(Instance, 0, FVector2f(UV));
			// Segundo UV: a coluna do canto na textura de animação e a marca da face (farol, lanterna, vidro).
			UVs.Set(Instance, 1, FVector2f(bVertexIds ? (CornerIndex + 0.5f) / TotalCorners : 0.f, Face.Flag));
			++CornerIndex;
			Instances.Add(Instance);
		}
		const FPolygonGroupID Group = Groups[FMath::Clamp(Face.Slot, 0, SlotCount - 1)];
		for (int32 i = 1; i + 1 < Instances.Num(); ++i)
		{
			Mesh.CreateTriangle(Group, { Instances[0], Instances[i], Instances[i + 1] });
		}
	}
}

UStaticMesh* FQuadraMeshBuilder::Build(UObject* Outer, FName Name, int32 SlotCount) const
{
	return BuildLods(Outer, Name, { this }, {}, SlotCount);
}

UStaticMesh* FQuadraMeshBuilder::BuildLods(UObject* Outer, FName Name, const TArray<const FQuadraMeshBuilder*>& Lods, const TArray<float>& ScreenSizes, int32 SlotCount)
{
	TArray<FMeshDescription> Descriptions;
	Descriptions.SetNum(Lods.Num());
	TArray<const FMeshDescription*> Pointers;
	for (int32 i = 0; i < Lods.Num(); ++i)
	{
		Lods[i]->Describe(Descriptions[i], SlotCount);
		Pointers.Add(&Descriptions[i]);
	}

	UStaticMesh* Static = NewObject<UStaticMesh>(Outer, Name, RF_Transient);
	for (int32 Slot = 0; Slot < SlotCount; ++Slot)
	{
		Static->GetStaticMaterials().Add(FStaticMaterial(nullptr, MeshSlotName(Slot), MeshSlotName(Slot)));
	}
	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bMarkPackageDirty = false;
	Params.bCommitMeshDescription = false;
	Params.bFastBuild = true;
	Params.bBuildSimpleCollision = false;
	Static->BuildFromMeshDescriptions(Pointers, Params);
	// O caminho rápido não calcula a troca de LOD: vale o tamanho na tela dado (o LOD 0 sempre 1).
	if (FStaticMeshRenderData* RenderData = Static->GetRenderData())
	{
		// Sem o LOD 0 em 1, a faixa dele fica vazia e a malha some de perto.
		RenderData->ScreenSize[0].Default = 1.f;
		for (int32 i = 1; i < Lods.Num() && i < MAX_STATIC_MESH_LODS; ++i)
		{
			RenderData->ScreenSize[i].Default = ScreenSizes.IsValidIndex(i - 1) ? ScreenSizes[i - 1] : 0.f;
		}
	}
	return Static;
}
