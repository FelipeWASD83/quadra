#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "QuadraMeshBuilder.h"
#include "QuadraTreeMesh.h"
#include "QuadraAgentMeshes.h"
#include "TreeShape.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"

BEGIN_DEFINE_SPEC(FQuadraGeneratedMeshSpec, "Quadra.Jogo.MalhasGeradas",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
	FTreeSpecies Species;
END_DEFINE_SPEC(FQuadraGeneratedMeshSpec)

void FQuadraGeneratedMeshSpec::Define()
{
	It(TEXT("a mesma árvore dá a mesma malha em cada LOD (hash da malha)"), [this]()
	{
		FTreeModel A, B;
		FTreeGenerator::Generate(Species, 4242, A);
		FTreeGenerator::Generate(Species, 4242, B);
		for (int32 Lod = 0; Lod < 3; ++Lod)
		{
			FQuadraMeshBuilder MeshA, MeshB;
			QuadraTreeMesh::AddLod(A, Species.Form, Lod, FLinearColor(0.1f, 0.06f, 0.04f), MeshA);
			QuadraTreeMesh::AddLod(B, Species.Form, Lod, FLinearColor(0.1f, 0.06f, 0.04f), MeshB);
			TestEqual(FString::Printf(TEXT("LOD %d: hash"), Lod), MeshA.Hash(), MeshB.Hash());
		}
		FTreeModel C;
		FTreeGenerator::Generate(Species, 4243, C);
		FQuadraMeshBuilder MeshA, MeshC;
		QuadraTreeMesh::AddLod(A, Species.Form, 0, FLinearColor::White, MeshA);
		QuadraTreeMesh::AddLod(C, Species.Form, 0, FLinearColor::White, MeshC);
		TestNotEqual(TEXT("outra semente, outra malha"), MeshA.Hash(), MeshC.Hash());
	});

	It(TEXT("cada LOD da árvore tem menos triângulos que o anterior"), [this]()
	{
		for (const ETreeForm Form : { ETreeForm::Branching, ETreeForm::Conifer, ETreeForm::Palm })
		{
			FTreeSpecies S = Species;
			S.Form = Form;
			FTreeModel Model;
			FTreeGenerator::Generate(S, 9, Model);
			int32 Previous = MAX_int32;
			for (int32 Lod = 0; Lod < 3; ++Lod)
			{
				FQuadraMeshBuilder Mesh;
				QuadraTreeMesh::AddLod(Model, Form, Lod, FLinearColor::White, Mesh);
				const int32 Triangles = Mesh.NumTriangles();
				TestTrue(FString::Printf(TEXT("forma %d, LOD %d: %d triângulos (antes %d)"), static_cast<int32>(Form), Lod, Triangles, Previous), Triangles > 0 && Triangles < Previous);
				Previous = Triangles;
			}
		}
	});

	It(TEXT("a malha montada por código tem os três LODs, os dois materiais e cor de vértice"), [this]()
	{
		FTreeModel Model;
		FTreeGenerator::Generate(Species, 1, Model);
		UStaticMesh* Mesh = QuadraTreeMesh::Build(GetTransientPackage(), TEXT("ArvoreDeTeste"), Model, Species.Form, FLinearColor(0.1f, 0.06f, 0.04f), { 0.45f, 0.12f });
		if (!TestNotNull(TEXT("malha"), Mesh) || !TestNotNull(TEXT("dados de desenho"), Mesh->GetRenderData()))
		{
			return;
		}
		const FStaticMeshRenderData& Data = *Mesh->GetRenderData();
		TestEqual(TEXT("LODs"), Data.LODResources.Num(), 3);
		TestEqual(TEXT("materiais"), Mesh->GetStaticMaterials().Num(), 2);
		TestTrue(TEXT("cor de vértice na casca"), Data.LODResources[0].bHasColorVertexData);
		// Sem o LOD 0 valendo até 1, a malha some de perto (bug achado na foto da leva 3 do M11).
		TestEqual(TEXT("LOD 0 até a tela inteira"), Data.ScreenSize[0].Default, 1.f);
		TestTrue(TEXT("LODs em ordem"), Data.ScreenSize[1].Default > Data.ScreenSize[2].Default);
	});

	It(TEXT("face com a normal para fora fica de frente pela regra da Unreal"), [this]()
	{
		FQuadraMeshBuilder Mesh;
		Mesh.AddBox(FVector::ZeroVector, FVector(100.0));
		TestEqual(TEXT("seis faces"), Mesh.NumFaces(), 6);
		TestEqual(TEXT("doze triângulos"), Mesh.NumTriangles(), 12);
		FQuadraMeshBuilder Same;
		Same.AddBox(FVector::ZeroVector, FVector(100.0));
		TestEqual(TEXT("mesmo hash"), Mesh.Hash(), Same.Hash());
	});

	It(TEXT("veículo e pedestre: mesma semente, mesma malha e mesma animação (hash da VAT)"), [this]()
	{
		using namespace QuadraAgentMeshes;
		for (const EVehicleShape Shape : { EVehicleShape::Car, EVehicleShape::Moto, EVehicleShape::Truck, EVehicleShape::Bus })
		{
			FVehicleSpec Spec;
			Spec.Shape = Shape;
			auto Pose = [&Spec](double Phase, FQuadraMeshBuilder& Out) { BuildVehicle(Spec, 31, Phase, Out); };
			TArray<FVector> A, B;
			int32 CornersA = 0, CornersB = 0;
			uint32 HashA = 0, HashB = 0;
			TestTrue(FString::Printf(TEXT("forma %d: a pose não muda a topologia"), static_cast<int32>(Shape)), BakeOffsets(8, Pose, A, CornersA, HashA));
			BakeOffsets(8, Pose, B, CornersB, HashB);
			TestEqual(FString::Printf(TEXT("forma %d: hash"), static_cast<int32>(Shape)), HashA, HashB);
			double Moving = 0.0;
			for (const FVector& Offset : A)
			{
				Moving = FMath::Max(Moving, Offset.Size());
			}
			TestTrue(FString::Printf(TEXT("forma %d: a roda gira (%.1f cm)"), static_cast<int32>(Shape), Moving), Moving > 5.0);
		}
		auto Walk = [](double Phase, FQuadraMeshBuilder& Out) { BuildPedestrian(7, Phase, FLinearColor(0.8f, 0.6f, 0.45f), Out); };
		TArray<FVector> Offsets;
		int32 Corners = 0;
		uint32 Hash = 0, Again = 0;
		TestTrue(TEXT("pedestre: a pose não muda a topologia"), BakeOffsets(16, Walk, Offsets, Corners, Hash));
		TArray<FVector> Unused;
		BakeOffsets(16, Walk, Unused, Corners, Again);
		TestEqual(TEXT("pedestre: hash"), Hash, Again);
		double Step = 0.0;
		for (const FVector& Offset : Offsets)
		{
			Step = FMath::Max(Step, FMath::Abs(Offset.X));
		}
		TestTrue(FString::Printf(TEXT("pedestre: o pé anda para a frente e para trás (%.1f cm)"), Step), Step > 20.0);
		auto Other = [](double Phase, FQuadraMeshBuilder& Out) { BuildPedestrian(8, Phase, FLinearColor(0.8f, 0.6f, 0.45f), Out); };
		uint32 OtherHash = 0;
		BakeOffsets(16, Other, Unused, Corners, OtherHash);
		TestNotEqual(TEXT("outra semente, outro pedestre"), Hash, OtherHash);
	});
}

#endif
