#include "QuadraCameraPawn.h"
#include "QuadraPhotoMode.h"
#include "QuadraCitySubsystem.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"

AQuadraCameraPawn::AQuadraCameraPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	SetCanBeDamaged(false);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Pivo"));
	RootComponent = Root;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
	Camera->bConstrainAspectRatio = false;
}

void AQuadraCameraPawn::ApplyConfig(const FQuadraCameraConfig& InConfig, double InMapHalfSizeM, bool bResetView, const FVector2D& HomeM)
{
	Config = InConfig;
	MapHalfSizeM = InMapHalfSizeM;
	Camera->SetFieldOfView(Config.FovDeg);
	if (bResetView)
	{
		PitchDeg = Config.StartPitchDeg;
		SetView(HomeM, Config.StartYawDeg, Config.StartDistanceM);
	}
	else
	{
		PitchDeg = FMath::Clamp(PitchDeg, Config.PitchMinDeg, Config.PitchMaxDeg);
		SetView(PivotM, YawDeg, TargetDistanceM);
	}
}

void AQuadraCameraPawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// Foto Ultra: a câmera não pode nem tremer (o zoom suave nunca para de vez e zeraria a soma do path tracer).
	if (AQuadraPhotoMode::IsCapturing())
	{
		return;
	}
	// Zoom suave em escala logarítmica: cada degrau leva o mesmo tempo perto ou longe.
	const double Blend = 1.0 - FMath::Exp(-Config.ZoomSmoothing * DeltaTime);
	DistanceM = FMath::Exp(FMath::Lerp(FMath::Loge(DistanceM), FMath::Loge(TargetDistanceM), Blend));
	PivotZ = FMath::Lerp(PivotZ, GroundHeightM(PivotM), Blend);
	UpdateTransform();
}

void AQuadraCameraPawn::Pan(const FVector2D& Direction, float DeltaTime)
{
	if (Direction.IsNearlyZero())
	{
		return;
	}
	const FVector2D Clamped = Direction.GetSafeNormal() * FMath::Min(1.0, Direction.Size());
	const double YawRad = FMath::DegreesToRadians(YawDeg);
	const FVector2D Forward(FMath::Cos(YawRad), FMath::Sin(YawRad));
	const FVector2D Right(-Forward.Y, Forward.X);
	const double Speed = Config.PanSpeedPerDistance * DistanceM;
	PivotM += (Forward * Clamped.X + Right * Clamped.Y) * Speed * DeltaTime;
	PivotM.X = FMath::Clamp(PivotM.X, -MapHalfSizeM, MapHalfSizeM);
	PivotM.Y = FMath::Clamp(PivotM.Y, -MapHalfSizeM, MapHalfSizeM);
}

void AQuadraCameraPawn::Rotate(double Degrees)
{
	YawDeg = FRotator::NormalizeAxis(YawDeg + Degrees);
}

void AQuadraCameraPawn::Tilt(double Degrees)
{
	SetPitch(PitchDeg + Degrees);
}

void AQuadraCameraPawn::SetPitch(double InPitchDeg)
{
	PitchDeg = FMath::Clamp(InPitchDeg, Config.PitchMinDeg, Config.PitchMaxDeg);
	UpdateTransform();
}

void AQuadraCameraPawn::Zoom(int32 Steps)
{
	const double Factor = FMath::Pow(1.0 - Config.ZoomStep, static_cast<double>(Steps));
	TargetDistanceM = FMath::Clamp(TargetDistanceM * Factor, Config.MinDistanceM, Config.MaxDistanceM);
}

void AQuadraCameraPawn::SetView(const FVector2D& InPivotM, double InYawDeg, double InDistanceM)
{
	PivotM = FVector2D(FMath::Clamp(InPivotM.X, -MapHalfSizeM, MapHalfSizeM), FMath::Clamp(InPivotM.Y, -MapHalfSizeM, MapHalfSizeM));
	YawDeg = FRotator::NormalizeAxis(InYawDeg);
	TargetDistanceM = FMath::Clamp(InDistanceM, Config.MinDistanceM, Config.MaxDistanceM);
	DistanceM = TargetDistanceM;
	PivotZ = GroundHeightM(PivotM);
	UpdateTransform();
}

double AQuadraCameraPawn::GroundHeightM(const FVector2D& PointM) const
{
	const UWorld* World = GetWorld();
	const UQuadraCitySubsystem* City = World ? World->GetSubsystem<UQuadraCitySubsystem>() : nullptr;
	return City && City->IsReady() ? City->GroundM(PointM) : 0.0;
}

double AQuadraCameraPawn::GetClearanceM() const
{
	const FVector Location = Camera->GetComponentLocation() / QuadraUnitsPerMeter;
	return Location.Z - GroundHeightM(FVector2D(Location.X, Location.Y));
}

void AQuadraCameraPawn::UpdateTransform()
{
	const FRotator View(-PitchDeg, YawDeg, 0.0);
	const FVector PivotWorldM(PivotM.X, PivotM.Y, PivotZ);
	const FVector Back = -View.Vector();
	// Anda do pivô para trás e para antes da primeira amostra em que a linha entra no terreno (um morro
	// entre o pivô e a câmera). A folga só vale na ponta: perto do pivô a linha está rente ao chão.
	constexpr int32 Samples = 24;
	EffectiveDistanceM = DistanceM;
	for (int32 i = 1; i <= Samples; ++i)
	{
		const double Along = DistanceM * i / Samples;
		const FVector Point = PivotWorldM + Back * Along;
		if (Point.Z < GroundHeightM(FVector2D(Point.X, Point.Y)))
		{
			EffectiveDistanceM = FMath::Max(DistanceM * (i - 1) / Samples, 0.0);
			break;
		}
	}
	FVector CameraM = PivotWorldM + Back * EffectiveDistanceM;
	// Encostado no pivô e ainda baixo (inclinação mínima perto do chão): sobe até a folga.
	CameraM.Z = FMath::Max(CameraM.Z, GroundHeightM(FVector2D(CameraM.X, CameraM.Y)) + Config.GroundClearanceM);
	SetActorLocation(PivotWorldM * QuadraUnitsPerMeter);
	Camera->SetWorldLocationAndRotation(CameraM * QuadraUnitsPerMeter, View);
}
