#pragma once

#include "CoreMinimal.h"

class UStaticMesh;

/**
 * Monta uma UStaticMesh na hora, por código (M11): faces planas com normal
 * própria, sem arquivo de fora. Serve para os prismas de telhado, as árvores e,
 * depois, as malhas paramétricas de veículos. Unidades da Unreal (cm).
 */
class FQuadraMeshBuilder
{
public:
	/**
	 * Polígono convexo plano; a ordem dos cantos é corrigida pela normal (que aponta para fora).
	 * Slot é o material; UVs vazio usa a projeção plana da face.
	 */
	void AddFace(const TArray<FVector>& Corners, const FVector& Normal, int32 Slot = 0, const FLinearColor& Color = FLinearColor::White, const TArray<FVector2D>& UVs = TArray<FVector2D>());

	/** Prisma ao longo do X, de -HalfLength a +HalfLength, com a seção dada no plano YZ (convexa, anti-horária). */
	void AddPrism(const TArray<FVector2D>& Section, double HalfLength);

	/** Caixa alinhada aos eixos. */
	void AddBox(const FVector& Center, const FVector& Size, int32 Slot = 0, const FLinearColor& Color = FLinearColor::White);

	/** Tronco de cone de Sides lados entre dois pontos, sem tampa (galho, roda, poste). */
	void AddFrustum(const FVector& Start, const FVector& End, double StartRadius, double EndRadius, int32 Sides, int32 Slot = 0, const FLinearColor& Color = FLinearColor::White);

	/** Caixa girada em volta de Pivot (perna, braço, roda). Size e Center antes de girar. */
	void AddOrientedBox(const FVector& Center, const FVector& Size, const FQuat& Rotation, const FVector& Pivot, const FLinearColor& Color = FLinearColor::White);

	/** Cilindro com tampas, de eixo qualquer, com a volta começando em StartAngle (a roda gira por aqui). */
	void AddCylinder(const FVector& Center, const FVector& Axis, double Radius, double Length, int32 Sides, double StartAngle, const FLinearColor& Color = FLinearColor::White);

	/**
	 * Marca das próximas faces, gravada no segundo UV (Y): 0 comum, 1 farol, 2 lanterna, 3 vidro.
	 * O X do segundo UV é o número do canto (a coluna da textura de animação), se UseVertexIds.
	 */
	void SetFlag(float InFlag) { Flag = InFlag; }
	void SetUseVertexIds(bool bUse) { bVertexIds = bUse; }
	int32 NumCorners() const;
	/** Os cantos na ordem em que viram vértices (a mesma ordem das colunas da textura de animação). */
	void GetCorners(TArray<FVector>& Out) const;

	int32 NumFaces() const { return Faces.Num(); }
	int32 NumTriangles() const;

	/** Impressão digital da malha (cantos no décimo de milímetro, normal, material, cor e UV). */
	uint32 Hash() const;

	/** Constrói a malha (sem colisão), com SlotCount materiais. */
	UStaticMesh* Build(UObject* Outer, FName Name, int32 SlotCount = 1) const;

	/** Uma malha com vários LODs: um construtor por LOD e o tamanho na tela (0 a 1) em que cada LOD a partir do segundo entra. */
	static UStaticMesh* BuildLods(UObject* Outer, FName Name, const TArray<const FQuadraMeshBuilder*>& Lods, const TArray<float>& ScreenSizes, int32 SlotCount);

private:
	struct FFace
	{
		TArray<FVector> Corners;
		TArray<FVector2D> UVs;
		FVector Normal;
		FLinearColor Color;
		int32 Slot = 0;
		float Flag = 0.f;
	};
	TArray<FFace> Faces;
	float Flag = 0.f;
	bool bVertexIds = false;

	void Describe(struct FMeshDescription& Mesh, int32 SlotCount) const;
};
