#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "QuadraHUD.generated.h"

class SQuadraHud;
class SWidget;

/** Põe o SQuadraHud na tela e refaz quando os dados recarregam (as velocidades podem mudar). */
UCLASS()
class QUADRA_API AQuadraHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void Rebuild();
	void RemoveWidget();

	TSharedPtr<SWidget> Container;
	FDelegateHandle ReloadHandle;
};
