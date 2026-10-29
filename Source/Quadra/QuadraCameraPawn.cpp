#include "QuadraCameraPawn.h"
#include "Camera/CameraComponent.h"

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

void AQuadraCameraPawn::ApplyConfig(const FQuadraCameraConfig& InConfig, double InMapHalfSizeM, bool bResetView)
{
	Config = InConfig;
	MapHalfSizeM = InMapHalfSizeM;
	Camera->SetFieldOfView(Config.FovDeg);
	if (bResetView)
	{
		SetView(FVector2D::ZeroVector, Config.StartYawDeg, Config.StartDistanceM);
	}
	else
	{
		SetView(PivotM, YawDeg, TargetDistanceM);
	}
}

void AQuadraCameraPawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// Zoom suave em escala logarítmica: cada degrau leva o mesmo tempo perto ou longe.
	const double Blend = 1.0 - FMath::Exp(-Config.ZoomSmoothing * DeltaTime);
	DistanceM = FMath::Exp(FMath::Lerp(FMath::Loge(DistanceM), FMath::Loge(TargetDistanceM), Blend));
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
	UpdateTransform();
}

double AQuadraCameraPawn::GetPitchDeg() const
{
	const double Span = FMath::Loge(Config.MaxDistanceM) - FMath::Loge(Config.MinDistanceM);
	const double T = Span > 0.0 ? FMath::Clamp((FMath::Loge(DistanceM) - FMath::Loge(Config.MinDistanceM)) / Span, 0.0, 1.0) : 0.0;
	return FMath::Lerp(Config.PitchNearDeg, Config.PitchFarDeg, T);
}

void AQuadraCameraPawn::UpdateTransform()
{
	const FRotator View(-GetPitchDeg(), YawDeg, 0.0);
	const FVector Pivot(PivotM.X * QuadraUnitsPerMeter, PivotM.Y * QuadraUnitsPerMeter, 0.0);
	SetActorLocation(Pivot);
	Camera->SetWorldLocationAndRotation(Pivot - View.Vector() * DistanceM * QuadraUnitsPerMeter, View);
}
