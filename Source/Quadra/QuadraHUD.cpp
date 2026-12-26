#include "QuadraHUD.h"
#include "QuadraCitySubsystem.h"
#include "QuadraPlayerController.h"
#include "QuadraNavigator.h"
#include "QuadraUi.h"
#include "SQuadraHud.h"
#include "SQuadraMenus.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Layout/SDPIScaler.h"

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
	AQuadraPlayerController* PC = Cast<AQuadraPlayerController>(GetOwningPlayerController());
	Hud = SNew(SQuadraHud).City(City).Controller(PC).Ui(Ui);
	Menus = SNew(SQuadraMenus).City(City).Ui(Ui);
	TWeakObjectPtr<UQuadraCitySubsystem> WeakCity = City;
	auto Scaled = [WeakCity](const TSharedRef<SWidget>& Content)
	{
		// Never visible to the mouse itself: a full screen widget in front would swallow every click.
		return SNew(SDPIScaler).Visibility(EVisibility::SelfHitTestInvisible)
			.DPIScale_Lambda([WeakCity]() { return WeakCity.IsValid() ? WeakCity->GetUserSettings().InterfaceSize : 1.f; })[Content];
	};
	HudRoot = Scaled(Hud.ToSharedRef());
	MenusRoot = Scaled(Menus.ToSharedRef());
	Viewport->AddViewportWidgetContent(HudRoot.ToSharedRef(), 10);
	Viewport->AddViewportWidgetContent(MenusRoot.ToSharedRef(), 20);

	Navigator = Ui->GetNavigator();
	TWeakPtr<SQuadraHud> WeakHud = Hud;
	TWeakPtr<SQuadraMenus> WeakMenus = Menus;
	Navigator->IsSuspended = [WeakMenus]() { const TSharedPtr<SQuadraMenus> M = WeakMenus.Pin(); return M.IsValid() && M->IsCapturing(); };
	Navigator->OnBack = [WeakCity, WeakHud]()
	{
		if (WeakCity.IsValid() && WeakCity->IsMenuOpen())
		{
			WeakCity->BackFromMenu();
			return true;
		}
		const TSharedPtr<SQuadraHud> H = WeakHud.Pin();
		return H.IsValid() && H->CloseTop();
	};
	Navigator->OnShoulder = [WeakCity, WeakHud, WeakMenus](int32 Delta)
	{
		if (WeakCity.IsValid() && WeakCity->IsMenuOpen())
		{
			const TSharedPtr<SQuadraMenus> M = WeakMenus.Pin();
			return M.IsValid() && M->StepTab(Delta);
		}
		const TSharedPtr<SQuadraHud> H = WeakHud.Pin();
		return H.IsValid() && H->StepBudgetTab(Delta);
	};
	if (PC)
	{
		PC->SetNavigator(Navigator);
	}
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().RegisterInputPreProcessor(Navigator);
	}
}

void AQuadraHUD::RemoveWidget()
{
	if (Navigator.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(Navigator);
	}
	Navigator.Reset();
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		for (const TSharedPtr<SWidget>& Root : { HudRoot, MenusRoot })
		{
			if (Root.IsValid())
			{
				Viewport->RemoveViewportWidgetContent(Root.ToSharedRef());
			}
		}
		Viewport->bDisableWorldRendering = false;
	}
	HudRoot.Reset();
	MenusRoot.Reset();
	Hud.Reset();
	Menus.Reset();
}

TSharedPtr<SQuadraHud> AQuadraHUD::GetHudWidget() const
{
	return Hud;
}

TSharedPtr<SQuadraMenus> AQuadraHUD::GetMenusWidget() const
{
	return Menus;
}
