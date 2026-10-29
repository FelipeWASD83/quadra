#pragma once

#include "CoreMinimal.h"
#include "QuadraConfig.h"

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
	virtual FString GetName() const = 0;
	/** Linha de estado embaixo da barra de ferramentas. */
	virtual FString GetStatus(const FQuadraCursor& Cursor) const = 0;
	/** O quadrado de célula só faz sentido em ferramenta que trabalha por célula. */
	virtual bool UsesCellCursor() const { return true; }
	virtual void Tick(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) {}
	virtual void OnPress(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) {}
	virtual void OnRelease(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) {}
	/** Cancela o que estiver pela metade; false se não havia nada (aí o controle volta para Selecionar). */
	virtual bool OnCancel() { return false; }
	virtual void OnToolKey(EQuadraAction Action) {}
	virtual void GetPreview(FQuadraToolPreview& Out) const {}
};

TUniquePtr<FQuadraTool> MakeQuadraTool(EQuadraTool Kind);
