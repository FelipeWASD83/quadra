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
	/** O painel do Bairro (M13) mexe nas opções da ferramenta. */
	FQuadraTool& GetToolMutable(EQuadraTool Tool) { return *Tools[static_cast<int32>(Tool)]; }
	FText GetToolStatus() const;
	/** Ciclo 14: o prédio aberto no painel (da ferramenta Selecionar, ativa), ou INDEX_NONE. */
	int32 GetSelectedBuilding() const;
	/** Ciclo 17: o trecho aberto no painel, ou vazio. */
	FRoadEdgeId GetSelectedRoad() const;
	void ClearSelection();
	/** Item do submenu de construção: escolhe ferramenta e tipo, ou liga e desliga a curva. */
	void ChooseMenuItem(const FQuadraMenuItem& Item);
	/** O item é o que está valendo agora (ferramenta e tipo, ou curva ligada). */
	bool IsMenuItemActive(const FQuadraMenuItem& Item) const;
	/** Estrada ou prédio que o marco atual ainda não liberou. */
	bool IsMenuItemLocked(const FQuadraMenuItem& Item) const;
	/**
	 * Botão da barra pela posição (0 é Selecionar, 1 é Demolir, depois as
	 * categorias): a categoria pega o último item usado nela (ou o primeiro
	 * liberado) e pede ao HUD para abrir o submenu dela.
	 */
	void ChooseBarSlot(int32 Slot);
	/** Pedido de submenu da última tecla da barra; o HUD confere o número para saber se é novo. */
	int32 GetBarRequestSerial() const { return BarRequestSerial; }
	int32 GetBarRequestCategory() const { return BarRequestCategory; }
	/** Foto em path tracing (F9 ou o botão do HUD). */
	void TakeUltraPhoto();
	const FQuadraCursor& GetCursor() const { return Cursor; }
	/** The last thing touched was the controller: the tool works at the middle of the screen. */
	bool IsUsingPad() const;
	void SetNavigator(const TSharedPtr<class FQuadraNavigator>& InNavigator) { Navigator = InNavigator; }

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
	/** Left stick moves, right stick turns and tilts, triggers zoom. */
	void UpdatePadCamera(AQuadraCameraPawn& CamPawn, const FQuadraCameraConfig& Config, FVector2D& Direction, float DeltaTime);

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
	void OnBarSlot(int32 Slot) { if (!IsBlockedByMenu()) { ChooseBarSlot(Slot); } }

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
	int32 SeenWorldSerial = -1;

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
	/** Índice do último item escolhido em cada categoria (pelo id da categoria). */
	TMap<FString, int32> LastMenuItem;
	TWeakPtr<class FQuadraNavigator> Navigator;
	/** Part of a zoom step left over by the triggers. */
	double PadZoom = 0.0;
	int32 BarRequestSerial = 0;
	int32 BarRequestCategory = INDEX_NONE;
};
