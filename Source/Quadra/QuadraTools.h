#pragma once

#include "CoreMinimal.h"
#include "QuadraConfig.h"
#include "District.h"

class FCitySimulation;
class UQuadraCitySubsystem;

/** Onde o mouse aponta no chão, já em célula da grade. */
struct FQuadraCursor
{
	bool bOnGround = false;
	bool bInsideMap = false;
	FVector2D WorldM = FVector2D::ZeroVector;
	FIntPoint Cell = FIntPoint::ZeroValue;
	FVector2D CellCenterM = FVector2D::ZeroVector;
};

/** Uma faixa da prévia (estrada fantasma, destaque de demolição, marcador). */
struct FQuadraPreviewShape
{
	TArray<FVector2D> Points;
	double WidthM = 1.0;
	FLinearColor Color = FLinearColor::White;
};

struct FQuadraToolPreview
{
	TArray<FQuadraPreviewShape> Shapes;
};

/**
 * Uma ferramenta do jogador. O controle repassa apertar, soltar, cancelar e as
 * teclas da ferramenta; a ferramenta lê a simulação, monta a prévia e manda
 * comandos. Ela nunca mexe no estado direto.
 */
class FQuadraTool
{
public:
	virtual ~FQuadraTool() = default;

	virtual EQuadraTool GetKind() const = 0;
	virtual FText GetName() const = 0;
	/** Linha de estado embaixo da barra de ferramentas. */
	virtual FText GetStatus(const FQuadraCursor& Cursor) const = 0;
	/**
	 * Tipo escolhido no submenu, pelo id dos JSON ("rua", "residencial",
	 * "apagar", "usina"). Falso se a ferramenta não tem esse tipo.
	 */
	virtual bool SelectType(const FString& Id, const FCitySimulation& Sim) { return false; }
	/** Id do tipo escolhido agora (o submenu marca o item ativo com ele). */
	virtual FString GetTypeId(const FCitySimulation& Sim) const { return FString(); }
	virtual bool IsCurve() const { return false; }
	virtual void SetCurve(bool bCurve) {}
	/** Modo que um item de menu liga e desliga ("curva"; "converter", ciclo 12). */
	/** Ciclo 14: o prédio que a ferramenta Selecionar escolheu (INDEX_NONE se nenhum). */
	virtual int32 GetSelectedBuilding() const { return INDEX_NONE; }
	/** Ciclo 17: o trecho que a ferramenta Selecionar escolheu. */
	virtual FRoadEdgeId GetSelectedRoad() const { return FRoadEdgeId(); }
	virtual void ClearSelection() {}
	virtual bool IsToggleOn(const FString& Toggle) const { return Toggle == TEXT("curva") && IsCurve(); }
	virtual void SetToggle(const FString& Toggle, bool bOn) { if (Toggle == TEXT("curva")) { SetCurve(bOn); } }
	/** O quadrado de célula só faz sentido em ferramenta que trabalha por célula. */
	virtual bool UsesCellCursor() const { return true; }
	virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) {}
	virtual void OnPress(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) {}
	virtual void OnRelease(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) {}
	/** Cancela o que estiver pela metade; false se não havia nada (aí o controle volta para Selecionar). */
	virtual bool OnCancel() { return false; }
	virtual void OnToolKey(EQuadraAction Action) {}
	virtual void GetPreview(FQuadraToolPreview& Out) const {}
	/** Só a ferramenta Bairro: as opções que o painel dela mexe (molde, quarteirão, vias, zonear, giro). */
	virtual FDistrictRequest* DistrictOptions() { return nullptr; }
	/** Só o controle de cruzamento: o último cruzamento clicado, que o painel do sinal mostra e ajusta. */
	virtual FRoadNodeId* SelectedNode() { return nullptr; }
};

TUniquePtr<FQuadraTool> MakeQuadraTool(EQuadraTool Kind);
