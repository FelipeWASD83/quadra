#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuadraPhotoMode.generated.h"

/**
 * Modo foto em path tracing (M11, Ultra rotulado): pausa a cidade, liga o ray
 * tracing e o path tracer na tela, espera as amostras acumularem com tudo
 * parado, grava a foto sem a interface em Saved/Fotos e devolve o jogo como
 * estava (velocidade, ray tracing, path tracer). Só captura: não é um modo de
 * jogo.
 */
UCLASS()
class QUADRA_API AQuadraPhotoMode : public AActor
{
	GENERATED_BODY()

public:
	AQuadraPhotoMode();

	virtual void Tick(float DeltaSeconds) override;

	/** Começa uma foto; false se já tem uma sendo tirada ou a placa não faz ray tracing. */
	bool Start();
	bool IsBusy() const { return Stage != EStage::Idle; }
	/** Caminho da última foto gravada (vazio se ainda não teve). */
	const FString& GetLastPhoto() const { return LastPhoto; }
	int32 GetPhotoCount() const { return PhotoCount; }

	static bool IsSupported();
	/**
	 * Enquanto a luz se junta, quem mexe na cena todo quadro (céu, parâmetros do material, cursor, chuva)
	 * fica parado: qualquer mudança zera a soma do path tracer.
	 */
	static bool IsCapturing() { return bCapturing; }

private:
	enum class EStage : uint8
	{
		Idle,
		Accumulating,
		Saving,
		Restoring
	};

	void Finish();

	static bool bCapturing;
	EStage Stage = EStage::Idle;
	int32 FramesLeft = 0;
	int32 SavedSpeed = 0;
	int32 SavedRayTracing = 0;
	FString Pending;
	FString LastPhoto;
	int32 PhotoCount = 0;
};
