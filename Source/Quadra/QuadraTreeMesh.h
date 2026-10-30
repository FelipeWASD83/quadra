#pragma once

#include "CoreMinimal.h"
#include "TreeShape.h"

class FQuadraMeshBuilder;
class UStaticMesh;

/**
 * Árvore gerada (FTreeModel, em metros) virando malha (M11). Material 0 é a
 * casca (cor do vértice), material 1 são as folhas (textura de folhas com
 * recorte). Três LODs: inteira, galhos grossos com menos cartões, e de longe
 * só o tronco e cartões cruzados com a copa inteira desenhada (o impostor).
 */
namespace QuadraTreeMesh
{
	/** Regiões da textura de folhas (T_Folhas): quatro quadrados lado a lado. */
	constexpr int32 AtlasRegions = 4;
	constexpr int32 RegionRoundCrown = 1;
	constexpr int32 RegionConeCrown = 2;

	void AddLod(const FTreeModel& Model, ETreeForm Form, int32 Lod, const FLinearColor& Bark, FQuadraMeshBuilder& Out);

	UStaticMesh* Build(UObject* Outer, FName Name, const FTreeModel& Model, ETreeForm Form, const FLinearColor& Bark, const TArray<float>& ScreenSizes);
}
