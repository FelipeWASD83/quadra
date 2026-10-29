#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuadraConfig.h"
#include "QuadraMapRenderer.generated.h"

class AQuadraWorldVisuals;
class AQuadraZoneRenderer;
class UQuadraCitySubsystem;
class UTexture2D;

/**
 * Pinta o mapa escolhido (tecla M) no chão: uma textura com um pixel por
 * célula da grade de 64 m, refeita quando a grade muda ou o mapa troca. O mapa
 * de trânsito não usa o chão: quem pinta as ruas é o desenhista das estradas.
 */
UCLASS()
class QUADRA_API AQuadraMapRenderer : public AActor
{
	GENERATED_BODY()

public:
	AQuadraMapRenderer();

	virtual void Tick(float DeltaSeconds) override;

	int32 GetRebuilds() const { return Rebuilds; }
	/** Cor de um pixel do último desenho (testes do roteiro de fotos). */
	FColor GetPixel(int32 X, int32 Y) const { return Pixels.IsValidIndex(Y * Size + X) ? Pixels[Y * Size + X] : FColor::Transparent; }
	int32 GetSize() const { return Size; }

private:
	void Rebuild(const UQuadraCitySubsystem& City, EQuadraMap Map);

	UPROPERTY()
	TObjectPtr<UTexture2D> Texture;

	UPROPERTY()
	TObjectPtr<AQuadraWorldVisuals> Visuals;

	UPROPERTY()
	TObjectPtr<AQuadraZoneRenderer> Zones;

	TArray<FColor> Pixels;
	int32 Size = 0;
	EQuadraMap SeenMap = EQuadraMap::None;
	int64 SeenVersion = -1;
	int64 SeenTerrainVersion = -1;
	bool bWasShowing = false;
	int32 Rebuilds = 0;
};
