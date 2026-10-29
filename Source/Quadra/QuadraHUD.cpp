#include "QuadraHUD.h"
#include "QuadraCitySubsystem.h"
#include "QuadraPlayerController.h"
#include "SQuadraHud.h"
#include "Engine/GameViewportClient.h"

void AQuadraHUD::BeginPlay()
{
	Super::BeginPlay();
	if (UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>())
	{
		ReloadHandle = City->OnDataReloaded.AddUObject(this, &AQuadraHUD::Rebuild);
	}
	Rebuild();
}

void AQuadraHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>())
	{
		City->OnDataReloaded.Remove(ReloadHandle);
	}
	RemoveWidget();
	Super::EndPlay(Reason);
}

void AQuadraHUD::Rebuild()
{
	RemoveWidget();
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!Viewport)
	{
		return;
	}
	Container = SNew(SQuadraHud)
		.City(GetWorld()->GetSubsystem<UQuadraCitySubsystem>())
		.Controller(Cast<AQuadraPlayerController>(GetOwningPlayerController()));
	Viewport->AddViewportWidgetContent(Container.ToSharedRef(), 10);
}

void AQuadraHUD::RemoveWidget()
{
	if (Container.IsValid())
	{
		if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
		{
			Viewport->RemoveViewportWidgetContent(Container.ToSharedRef());
		}
		Container.Reset();
	}
}
