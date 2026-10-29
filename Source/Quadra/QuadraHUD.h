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

private:
	void Rebuild();
	void RemoveWidget();

	TSharedPtr<SWidget> Container;
	TSharedPtr<SWidget> Menus;
	FDelegateHandle ReloadHandle;
	FDelegateHandle LanguageHandle;
};
