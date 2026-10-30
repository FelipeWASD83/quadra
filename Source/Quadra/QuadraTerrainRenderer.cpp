#include "QuadraTerrainRenderer.h"
#include "QuadraCitySubsystem.h"
#include "QuadraRoadMesh.h"
#include "QuadraSimLog.h"
#include "QuadraWorldVisuals.h"
#include "Terrain.h"
#include "EngineUtils.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

const TCHAR* AQuadraTerrainRenderer::TerrainMaterialPath = TEXT("/Game/Quadra/Materiais/M_Terreno.M_Terreno");
const TCHAR* AQuadraTerrainRenderer::WaterMaterialPath = TEXT("/Game/Quadra/Materiais/M_Agua.M_Agua");

namespace
{
	/** Meia faixa de transição entre grama, terra e rocha, em graus. */
	constexpr double SlopeBlendDeg = 4.0;

	void AddVertex(FQuadraMeshData& Out, const FVector& PointM, const FVector& Normal, const FLinearColor& Color)
	{
		Out.Vertices.Add(PointM * QuadraUnitsPerMeter);
		Out.Normals.Add(Normal);
		Out.Colors.Add(Color);
	}

	/** Dois triângulos A-B-C e A-C-D virados para Facing (a Unreal mostra a face cujo produto vetorial aponta para o outro lado). */
	void AddQuad(FQuadraMeshData& Out, int32 A, int32 B, int32 C, int32 D, const FVector& Facing)
	{
		const FVector Cross = FVector::CrossProduct(Out.Vertices[B] - Out.Vertices[A], Out.Vertices[C] - Out.Vertices[A]);
		if (FVector::DotProduct(Cross, Facing) < 0.0)
		{
			Out.Triangles.Append({ A, B, C, A, C, D });
		}
		else
		{
			Out.Triangles.Append({ A, C, B, A, D, C });
		}
	}

	double SmoothStep(double A, double B, double X)
	{
		const double T = FMath::Clamp((X - A) / FMath::Max(B - A, 1e-6), 0.0, 1.0);
		return T * T * (3.0 - 2.0 * T);
	}

	void Upload(UProceduralMeshComponent* Mesh, int32 Section, const FQuadraMeshData& Data)
	{
		if (Data.IsEmpty())
		{
			return;
		}
		Mesh->CreateMeshSection_LinearColor(Section, Data.Vertices, Data.Triangles, Data.Normals, TArray<FVector2D>(), Data.Colors, TArray<FProcMeshTangent>(), false);
	}
}

AQuadraTerrainRenderer::AQuadraTerrainRenderer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
}

void AQuadraTerrainRenderer::BeginPlay()
{
	Super::BeginPlay();
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TerrainMaterialPath);
	WaterMaterial = LoadObject<UMaterialInterface>(nullptr, WaterMaterialPath);
	if (!Base || !WaterMaterial)
	{
		UE_LOG(LogCity, Error, TEXT("Material %s ou %s não existe: rode o preparar.ps1 (ele gera os materiais)."), TerrainMaterialPath, WaterMaterialPath);
	}
	if (Base)
	{
		TerrainMaterial = UMaterialInstanceDynamic::Create(Base, this);
	}
}

void AQuadraTerrainRenderer::SetOverlay(UTexture* Texture, float Strength, double HalfExtentUU)
{
	if (!TerrainMaterial)
	{
		return;
	}
	if (Texture)
	{
		TerrainMaterial->SetTextureParameterValue(TEXT("Overlay"), Texture);
	}
	TerrainMaterial->SetScalarParameterValue(TEXT("OverlayForca"), Strength);
	TerrainMaterial->SetScalarParameterValue(TEXT("MeioOverlay"), HalfExtentUU);
}

void AQuadraTerrainRenderer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>();
	if (City && City->IsReady() && City->GetSim().GetTerrain().GetVersion() != SeenTerrainVersion)
	{
		Rebuild(*City);
	}
}

void AQuadraTerrainRenderer::Rebuild(const UQuadraCitySubsystem& City)
{
	const double Start = FPlatformTime::Seconds();
	const FTerrain& Terrain = City.GetSim().GetTerrain();
	const FQuadraVisualConfig& Visual = City.GetPresentation().Visual;
	SeenTerrainVersion = Terrain.GetVersion();
	for (UProceduralMeshComponent* Mesh : Chunks)
	{
		if (Mesh)
		{
			Mesh->DestroyComponent();
		}
	}
	Chunks.Reset();
	Triangles = 0;
	if (!Terrain.IsReady())
	{
		return;
	}

	const int32 Cells = Terrain.GetCellsPerSide();
	const double CellUU = Terrain.GetCellSizeM() * QuadraUnitsPerMeter;
	const double FloorM = Terrain.GetMinHeight() - Visual.EdgeDepthM;
	if (TerrainMaterial)
	{
		TerrainMaterial->SetScalarParameterValue(TEXT("TamanhoCelula"), CellUU);
		TerrainMaterial->SetScalarParameterValue(TEXT("CelulasLinhaForte"), Visual.CellsPerMajorLine);
		TerrainMaterial->SetScalarParameterValue(TEXT("EspessuraPx"), Visual.GridLinePixels);
		TerrainMaterial->SetScalarParameterValue(TEXT("ForcaGrade"), Visual.GridStrength);
		TerrainMaterial->SetScalarParameterValue(TEXT("MeioMapa"), Cells * CellUU * 0.5);
	}

	const int32 Size = Visual.TerrainChunkCells;
	int32 Counter = 0;
	for (int32 Y0 = 0; Y0 < Cells; Y0 += Size)
	{
		for (int32 X0 = 0; X0 < Cells; X0 += Size)
		{
			FQuadraMeshData Ground, Water;
			BuildChunk(Terrain, Visual, X0, Y0, FMath::Min(X0 + Size, Cells), FMath::Min(Y0 + Size, Cells), FloorM, Ground, Water);
			UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this, FName(*FString::Printf(TEXT("Terreno_%d"), Counter++)));
			Mesh->SetupAttachment(RootComponent);
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh->bUseAsyncCooking = false;
			Mesh->RegisterComponent();
			Upload(Mesh, 0, Ground);
			Upload(Mesh, 1, Water);
			if (TerrainMaterial)
			{
				Mesh->SetMaterial(0, TerrainMaterial);
			}
			if (WaterMaterial && !Water.IsEmpty())
			{
				Mesh->SetMaterial(1, WaterMaterial);
			}
			Triangles += (Ground.Triangles.Num() + Water.Triangles.Num()) / 3;
			Chunks.Add(Mesh);
		}
	}

	// O plano de fora desce até o pé da parede da borda.
	for (TActorIterator<AQuadraWorldVisuals> It(GetWorld()); It; ++It)
	{
		It->SetGroundHeight(FloorM);
	}
	LastRebuildMs = (FPlatformTime::Seconds() - Start) * 1000.0;
	UE_LOG(LogCity, Log, TEXT("Terreno desenhado: %d pedaços, %d triângulos, %.0f ms"), Chunks.Num(), Triangles, LastRebuildMs);
}

FLinearColor AQuadraTerrainRenderer::GroundColor(const FTerrain& Terrain, const FQuadraVisualConfig& Visual, int32 X, int32 Y, const FVector& Normal) const
{
	const int32 Cells = Terrain.GetCellsPerSide();
	const int32 Points = Terrain.GetPointsPerSide();
	const double H = Terrain.GetHeights()[Y * Points + X];
	const double Moisture = Terrain.GetMoisture()[FMath::Min(Y, Cells - 1) * Cells + FMath::Min(X, Cells - 1)] / 255.0;

	FLinearColor Color = Moisture < 0.5
		? FMath::Lerp(Visual.TerrainDry, Visual.TerrainGrass, static_cast<float>(Moisture * 2.0))
		: FMath::Lerp(Visual.TerrainGrass, Visual.TerrainLush, static_cast<float>((Moisture - 0.5) * 2.0));
	const double SlopeDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Normal.Z, -1.0, 1.0)));
	Color = FMath::Lerp(Color, Visual.TerrainDirt, static_cast<float>(SmoothStep(Visual.DirtSlopeDeg - SlopeBlendDeg, Visual.DirtSlopeDeg + SlopeBlendDeg, SlopeDeg)));
	Color = FMath::Lerp(Color, Visual.TerrainRock, static_cast<float>(SmoothStep(Visual.RockSlopeDeg - SlopeBlendDeg, Visual.RockSlopeDeg + SlopeBlendDeg, SlopeDeg)));

	// Beira de rio e de lago: areia até um pouco acima da água das células em volta.
	for (int32 Cy = Y - 1; Cy <= Y; ++Cy)
	{
		for (int32 Cx = X - 1; Cx <= X; ++Cx)
		{
			if (Cx >= 0 && Cy >= 0 && Cx < Cells && Cy < Cells && Terrain.IsCellWater(Cx, Cy)
				&& H <= Terrain.GetWaterLevels()[Cy * Cells + Cx] + Visual.SandAboveWaterM)
			{
				Color = Visual.TerrainSand;
			}
		}
	}
	// Cada vértice um pouco mais claro ou mais escuro, sempre o mesmo: tira a cara de cor chapada.
	const double Noise = (HashCombine(::GetTypeHash(X), ::GetTypeHash(Y * 7919)) % 1000) / 999.0;
	return Color * static_cast<float>(1.0 + Visual.TerrainVariation * (Noise * 2.0 - 1.0));
}

void AQuadraTerrainRenderer::BuildChunk(const FTerrain& Terrain, const FQuadraVisualConfig& Visual, int32 X0, int32 Y0, int32 X1, int32 Y1, double FloorM,
	FQuadraMeshData& Ground, FQuadraMeshData& Water) const
{
	const int32 Cells = Terrain.GetCellsPerSide();
	const int32 Points = Terrain.GetPointsPerSide();
	const double Cell = Terrain.GetCellSizeM();
	const double Half = Cells * Cell * 0.5;
	const TArray<float>& Heights = Terrain.GetHeights();
	auto HeightOf = [&Heights, Points](int32 X, int32 Y) { return static_cast<double>(Heights[FMath::Clamp(Y, 0, Points - 1) * Points + FMath::Clamp(X, 0, Points - 1)]); };
	auto Position = [Cell, Half](int32 X, int32 Y, double Z) { return FVector(X * Cell - Half, Y * Cell - Half, Z); };

	// Chão: um vértice por ponto da grade, normal pelas diferenças com os vizinhos.
	const int32 Columns = X1 - X0 + 1;
	for (int32 Y = Y0; Y <= Y1; ++Y)
	{
		for (int32 X = X0; X <= X1; ++X)
		{
			const FVector Normal = FVector(HeightOf(X - 1, Y) - HeightOf(X + 1, Y), HeightOf(X, Y - 1) - HeightOf(X, Y + 1), 2.0 * Cell).GetSafeNormal();
			AddVertex(Ground, Position(X, Y, HeightOf(X, Y)), Normal, GroundColor(Terrain, Visual, X, Y, Normal));
		}
	}
	for (int32 Y = 0; Y < Y1 - Y0; ++Y)
	{
		for (int32 X = 0; X < X1 - X0; ++X)
		{
			const int32 P00 = Y * Columns + X;
			const int32 P10 = P00 + 1;
			const int32 P01 = P00 + Columns;
			const int32 P11 = P01 + 1;
			// A diagonal do canto (0,0) ao (1,1), a mesma do FTerrain::HeightAt.
			Ground.Triangles.Append({ P00, P11, P10, P00, P01, P11 });
		}
	}

	// Parede da borda do mapa, do chão até o plano de fora.
	auto Wall = [&](int32 Ax, int32 Ay, int32 Bx, int32 By, const FVector& Facing)
	{
		const int32 First = Ground.Vertices.Num();
		AddVertex(Ground, Position(Ax, Ay, HeightOf(Ax, Ay)), Facing, Visual.TerrainEdge);
		AddVertex(Ground, Position(Bx, By, HeightOf(Bx, By)), Facing, Visual.TerrainEdge);
		AddVertex(Ground, Position(Bx, By, FloorM), Facing, Visual.TerrainEdge);
		AddVertex(Ground, Position(Ax, Ay, FloorM), Facing, Visual.TerrainEdge);
		AddQuad(Ground, First, First + 1, First + 2, First + 3, Facing);
	};
	for (int32 X = X0; X < X1; ++X)
	{
		if (Y0 == 0)
		{
			Wall(X, 0, X + 1, 0, FVector(0, -1, 0));
		}
		if (Y1 == Cells)
		{
			Wall(X, Cells, X + 1, Cells, FVector(0, 1, 0));
		}
	}
	for (int32 Y = Y0; Y < Y1; ++Y)
	{
		if (X0 == 0)
		{
			Wall(0, Y, 0, Y + 1, FVector(-1, 0, 0));
		}
		if (X1 == Cells)
		{
			Wall(Cells, Y, Cells, Y + 1, FVector(1, 0, 0));
		}
	}

	// Água: um quadrado por célula molhada, no nível dela, mais escuro onde é fundo.
	const TArray<float>& Levels = Terrain.GetWaterLevels();
	for (int32 Y = Y0; Y < Y1; ++Y)
	{
		for (int32 X = X0; X < X1; ++X)
		{
			if (!Terrain.IsCellWater(X, Y))
			{
				continue;
			}
			// Cada canto na água mais alta das células que o tocam: as células vizinhas dividem o canto
			// (superfície contínua, sem degrau), e a cor sai da profundidade no canto (sem ladrilho).
			auto CornerLevel = [&](int32 Px, int32 Py)
			{
				double Best = Levels[Y * Cells + X];
				for (int32 Cy = Py - 1; Cy <= Py; ++Cy)
				{
					for (int32 Cx = Px - 1; Cx <= Px; ++Cx)
					{
						if (Cx >= 0 && Cy >= 0 && Cx < Cells && Cy < Cells && Terrain.IsCellWater(Cx, Cy))
						{
							Best = FMath::Max(Best, static_cast<double>(Levels[Cy * Cells + Cx]));
						}
					}
				}
				return Best;
			};
			const int32 First = Water.Vertices.Num();
			const FIntPoint Corners[4] = { { X, Y }, { X + 1, Y }, { X + 1, Y + 1 }, { X, Y + 1 } };
			for (const FIntPoint& Corner : Corners)
			{
				const double Level = CornerLevel(Corner.X, Corner.Y);
				const float Deep = static_cast<float>(FMath::Clamp((Level - HeightOf(Corner.X, Corner.Y)) / Visual.WaterDeepM, 0.0, 1.0));
				// O alfa leva a profundidade para o material: perto de zero é margem, onde aparece a espuma.
				FLinearColor Color = FMath::Lerp(Visual.WaterShallow, Visual.WaterDeep, Deep);
				Color.A = Deep;
				AddVertex(Water, Position(Corner.X, Corner.Y, Level), FVector::UpVector, Color);
			}
			AddQuad(Water, First, First + 1, First + 2, First + 3, FVector::UpVector);
		}
	}
}
