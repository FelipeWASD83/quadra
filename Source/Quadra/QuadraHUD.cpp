#include "QuadraHUD.h"
#include "QuadraCitySubsystem.h"
#include "QuadraPlayerController.h"
#include "QuadraUi.h"
#include "SQuadraHud.h"
#include "SQuadraMenus.h"
#include "Engine/GameViewportClient.h"

void AQuadraHUD::BeginPlay()
{
	Super::BeginPlay();
	if (UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>())
	{
		ReloadHandle = City->OnDataReloaded.AddUObject(this, &AQuadraHUD::Rebuild);
		LanguageHandle = City->OnLanguageChanged.AddUObject(this, &AQuadraHUD::Rebuild);
	}
	Rebuild();
}

void AQuadraHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>())
	{
		City->OnDataReloaded.Remove(ReloadHandle);
		City->OnLanguageChanged.Remove(LanguageHandle);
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
	UQuadraCitySubsystem* City = GetWorld()->GetSubsystem<UQuadraCitySubsystem>();
	const TSharedRef<FQuadraUi> Ui = FQuadraUi::Create(City);
	Container = SNew(SQuadraHud)
		.City(City)
		.Controller(Cast<AQuadraPlayerController>(GetOwningPlayerController()))
		.Ui(Ui);
	Viewport->AddViewportWidgetContent(Container.ToSharedRef(), 10);
	Menus = SNew(SQuadraMenus).City(City).Ui(Ui);
	Viewport->AddViewportWidgetContent(Menus.ToSharedRef(), 20);
}

void AQuadraHUD::RemoveWidget()
{
	if (Container.IsValid())
	{
		if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
		{
			Viewport->RemoveViewportWidgetContent(Container.ToSharedRef());
			if (Menus.IsValid())
			{
				Viewport->RemoveViewportWidgetContent(Menus.ToSharedRef());
			}
		}
		Container.Reset();
		Menus.Reset();
	}
}

TSharedPtr<SQuadraHud> AQuadraHUD::GetHudWidget() const
{
	return StaticCastSharedPtr<SQuadraHud>(Container);
}

TSharedPtr<SQuadraMenus> AQuadraHUD::GetMenusWidget() const
{
	return StaticCastSharedPtr<SQuadraMenus>(Menus);
}
