#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "QuadraHUD.generated.h"

class SQuadraHud;
class SQuadraMenus;
class SWidget;

/** Põe o SQuadraHud na tela e refaz quando os dados recarregam (as velocidades podem mudar). */
UCLASS()
class QUADRA_API AQuadraHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Para o roteiro de teste (régua e menus). */
	TSharedPtr<SQuadraHud> GetHudWidget() const;
	TSharedPtr<SQuadraMenus> GetMenusWidget() const;
	TSharedPtr<class FQuadraNavigator> GetNavigator() const { return Navigator; }

private:
	void Rebuild();
	void RemoveWidget();

	TSharedPtr<SQuadraHud> Hud;
	TSharedPtr<SQuadraMenus> Menus;
	/** The same two inside what applies the interface size of the options. */
	TSharedPtr<SWidget> HudRoot;
	TSharedPtr<SWidget> MenusRoot;
	TSharedPtr<class FQuadraNavigator> Navigator;
	FDelegateHandle ReloadHandle;
	FDelegateHandle LanguageHandle;
};
