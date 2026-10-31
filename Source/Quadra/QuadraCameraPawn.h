#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "QuadraConfig.h"
#include "QuadraCameraPawn.generated.h"

class UCameraComponent;

/**
 * Câmera estilo RTS: um pivô no chão, direção (yaw), inclinação (pitch) e
 * distância, cada um no seu eixo. Nunca atravessa o chão: se a linha entre o
 * pivô e a câmera passaria por baixo do terreno mais a folga, a câmera chega
 * mais perto do pivô. Quem lê teclado e mouse é o controle; aqui só se aplica
 * movimento.
 */
UCLASS()
class QUADRA_API AQuadraCameraPawn : public APawn
{
	GENERATED_BODY()

public:
	AQuadraCameraPawn();

	virtual void Tick(float DeltaTime) override;

	/** Limites e velocidades da câmera; MapHalfSizeM prende o pivô dentro do mapa. */
	void ApplyConfig(const FQuadraCameraConfig& InConfig, double InMapHalfSizeM, bool bResetView, const FVector2D& HomeM = FVector2D::ZeroVector);

	/** Direção no plano da câmera: X para frente, Y para a direita, cada um de -1 a 1. */
	void Pan(const FVector2D& Direction, float DeltaTime);
	void Rotate(double Degrees);
	/** Positivo olha mais de cima, negativo deita a câmera. */
	void Tilt(double Degrees);
	/** Positivo aproxima, negativo afasta, em degraus da roda do mouse. */
	void Zoom(int32 Steps);
	/** Pula para uma vista (testes e futuro "ir para"). Distância em metros. */
	void SetView(const FVector2D& PivotM, double YawDeg, double DistanceM);
	void SetPitch(double PitchDeg);

	FVector2D GetPivotM() const { return PivotM; }
	double GetYawDeg() const { return YawDeg; }
	double GetDistanceM() const { return DistanceM; }
	double GetPitchDeg() const { return PitchDeg; }
	/** Altura da câmera acima do chão embaixo dela, em metros (o teste de colisão confere). */
	double GetClearanceM() const;
	/** Distância de verdade depois da colisão (pode ser menor que a do zoom). */
	double GetEffectiveDistanceM() const { return EffectiveDistanceM; }

private:
	void UpdateTransform();
	/** Altura do chão em metros. Plano até o M7; o relevo entra aqui. */
	double GroundHeightM(const FVector2D& PointM) const;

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
	double PitchDeg = 50.0;
	/** Altura do pivô: segue o chão embaixo dele, suavizada. */
	double PivotZ = 0.0;
	double EffectiveDistanceM = 450.0;
};
