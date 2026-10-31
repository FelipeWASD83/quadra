#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "Brushes/SlateImageBrush.h"
#include "UObject/GCObject.h"
#include "CityData.h"

class UTexture2D;

/**
 * Prévia do mapa da tela de criação do mundo (12.0): o mesmo gerador de relevo da partida, com as opções do
 * rascunho, rodando numa thread do pool; quando termina, vira uma textura (altura, sombra do relevo, água, a grade
 * dos terrenos e o terreno inicial marcado). Pedido novo no meio de uma geração espera ela acabar e roda em seguida.
 */
class FQuadraWorldPreview : public FGCObject
{
public:
	static constexpr int32 PixelSize = 512;

	/** Pede a prévia destas opções; repetir o mesmo pedido não gera de novo. */
	void Request(const FCityData& BaseData, const FWorldOptions& Options);
	/** No quadro do jogo: pega o que a thread terminou e começa o próximo pedido. */
	void Tick();

	const FSlateBrush* GetBrush() const { return Texture ? &Brush : nullptr; }
	bool IsBusy() const { return Running.IsValid() || bHasNext; }
	/** Quanto a última geração levou (ms), para o log e a tela. */
	double GetLastMs() const { return LastMs; }
	/** Terrenos por lado da prévia pronta; o terreno no ponto (0 a 1, de cima para baixo) da imagem. */
	int32 GetSide() const { return Side; }
	int32 PlotAtUv(const FVector2D& Uv) const;

	virtual void AddReferencedObjects(FReferenceCollector& Collector) override;
	virtual FString GetReferencerName() const override { return TEXT("FQuadraWorldPreview"); }

private:
	struct FResult
	{
		TArray<FColor> Pixels;
		int32 Side = 1;
		uint32 Key = 0;
		double Ms = 0.0;
	};
	static uint32 KeyOf(const FWorldOptions& Options);
	static FResult Build(FCityData Data, FWorldOptions Options, uint32 Key);
	void Start(const FCityData& BaseData, const FWorldOptions& Options, uint32 Key);

	TFuture<FResult> Running;
	uint32 RunningKey = 0;
	uint32 ShownKey = 0;
	bool bHasNext = false;
	FCityData NextData;
	FWorldOptions NextOptions;
	uint32 NextKey = 0;
	TObjectPtr<UTexture2D> Texture = nullptr;
	FSlateBrush Brush;
	int32 Side = 1;
	double LastMs = 0.0;
};
