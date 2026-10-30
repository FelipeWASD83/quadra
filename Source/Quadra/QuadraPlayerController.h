#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "QuadraConfig.h"
#include "QuadraTools.h"
#include "QuadraPlayerController.generated.h"

class AQuadraCameraPawn;
class AQuadraRoadRenderer;
class AQuadraWorldVisuals;
class AQuadraZoneRenderer;
class UInputAction;
class UInputMappingContext;
class UQuadraCitySubsystem;

/**
 * Lê teclado e mouse (Enhanced Input, com as ações criadas em código e as
 * teclas vindas do controles.json), move a câmera, acha o cursor no chão e
 * repassa clique e cancelamento para a ferramenta ativa.
 */
UCLASS()
class QUADRA_API AQuadraPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AQuadraPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual void SetupInputComponent() override;

	EQuadraTool GetActiveTool() const { return ActiveTool; }
	void SetActiveTool(EQuadraTool Tool);
	const FQuadraTool& GetTool(EQuadraTool Tool) const { return *Tools[static_cast<int32>(Tool)]; }
	FText GetToolStatus() const;
	/** Item do submenu de construção: escolhe ferramenta e tipo, ou liga e desliga a curva. */
	void ChooseMenuItem(const FQuadraMenuItem& Item);
	/** O item é o que está valendo agora (ferramenta e tipo, ou curva ligada). */
	bool IsMenuItemActive(const FQuadraMenuItem& Item) const;
	const FQuadraCursor& GetCursor() const { return Cursor; }

	/** Testes automáticos desligam a rolagem pela borda (o mouse invisível fica num canto). */
	void SetEdgeScrollAllowed(bool bAllowed) { bEdgeScrollAllowed = bAllowed; }
	/** Testes automáticos: o modo escondido não tem mouse, então o roteiro diz onde o cursor está (em metros). */
	void SetTestCursor(const TOptional<FVector2D>& WorldM) { TestCursorM = WorldM; }
	/** Testes automáticos: aperta ou solta o botão de confirmar como o mouse faria. */
	void SimulateConfirm(bool bPressed) { bPressed ? OnConfirmPressed() : OnConfirmReleased(); }
	/** Testes automáticos: a tecla de próximo tipo (R). */
	void SimulateNextType() { OnNextType(); }

private:
	void ApplyConfig(bool bResetView);
	void RebuildKeyMappings();
	bool IsDown(EQuadraAction Action) const;
	void UpdateCamera(float DeltaTime);
	void UpdateCursor();

	UQuadraCitySubsystem* City() const;
	AQuadraCameraPawn* CameraPawn() const;

	void OnConfirmPressed();
	void OnConfirmReleased();
	void OnNextType();
	void OnToggleCurve();
	void UpdateTool();
	void OnCancel();
	void OnZoomIn();
	void OnZoomOut();
	void OnTogglePause();
	void OnSpeedUp();
	void OnSpeedDown();
	void OnToggleOverlay();
	void OnToggleBudget();
	void OnToggleGraphics();
	void OnPhotoUltra();
	void OnNextMap();
	void OnMenu();
	/** Menu aberto: câmera, cursor e ferramentas param. */
	bool IsBlockedByMenu() const;
	void OnMenuChanged();
	void OnToolKey(EQuadraTool Tool) { if (!IsBlockedByMenu()) { SetActiveTool(Tool); } }
	void OnToolSelect() { OnToolKey(EQuadraTool::Select); }
	void OnToolRoad() { OnToolKey(EQuadraTool::Road); }
	void OnToolZone() { OnToolKey(EQuadraTool::Zone); }
	void OnToolDemolish() { OnToolKey(EQuadraTool::Demolish); }
	void OnToolService() { OnToolKey(EQuadraTool::Service); }

	UPROPERTY()
	TObjectPtr<UInputMappingContext> Mapping;

	UPROPERTY()
	TArray<TObjectPtr<UInputAction>> Actions;

	UPROPERTY()
	TObjectPtr<AQuadraWorldVisuals> Visuals;

	UPROPERTY()
	TObjectPtr<AQuadraRoadRenderer> RoadRenderer;

	UPROPERTY()
	TObjectPtr<AQuadraZoneRenderer> ZoneRenderer;

	/** Pawn que já recebeu a configuração da câmera (o pawn chega depois do BeginPlay). */
	TWeakObjectPtr<AQuadraCameraPawn> ConfiguredPawn;

	TArray<TUniquePtr<FQuadraTool>> Tools;
	EQuadraTool ActiveTool = EQuadraTool::Select;
	FQuadraCursor Cursor;

	bool bEdgeScrollAllowed = true;
	TOptional<FVector2D> TestCursorM;
	bool bHasLastMouse = false;
	FVector2D LastMouse = FVector2D::ZeroVector;
	FDelegateHandle ReloadHandle;
	FDelegateHandle SettingsHandle;
	bool bWasMenuOpen = false;
};
