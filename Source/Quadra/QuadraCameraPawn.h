#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "QuadraConfig.h"
#include "QuadraCameraPawn.generated.h"

class UCameraComponent;

/**
 * Câmera estilo RTS: um pivô no chão, direção (yaw), e distância. A inclinação
 * acompanha o zoom: perto fica mais deitada, longe olha mais de cima.
 * Quem lê teclado e mouse é o controle; aqui só se aplica movimento.
 */
UCLASS()
class QUADRA_API AQuadraCameraPawn : public APawn
{
	GENERATED_BODY()

public:
	AQuadraCameraPawn();

	virtual void Tick(float DeltaTime) override;

	/** Limites e velocidades da câmera; MapHalfSizeM prende o pivô dentro do mapa. */
	void ApplyConfig(const FQuadraCameraConfig& InConfig, double InMapHalfSizeM, bool bResetView);

	/** Direção no plano da câmera: X para frente, Y para a direita, cada um de -1 a 1. */
	void Pan(const FVector2D& Direction, float DeltaTime);
	void Rotate(double Degrees);
	/** Positivo aproxima, negativo afasta, em degraus da roda do mouse. */
	void Zoom(int32 Steps);
	/** Pula para uma vista (testes e futuro "ir para"). Distância em metros. */
	void SetView(const FVector2D& PivotM, double YawDeg, double DistanceM);

	FVector2D GetPivotM() const { return PivotM; }
	double GetYawDeg() const { return YawDeg; }
	double GetDistanceM() const { return DistanceM; }
	double GetPitchDeg() const;

private:
	void UpdateTransform();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Camera;

	FQuadraCameraConfig Config;
	double MapHalfSizeM = 4000.0;

	FVector2D PivotM = FVector2D::ZeroVector;
	double YawDeg = 45.0;
	double DistanceM = 450.0;
	double TargetDistanceM = 450.0;
};
