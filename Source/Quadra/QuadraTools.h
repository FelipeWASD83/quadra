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

/**
 * Uma ferramenta do jogador. O controle repassa clique e cancelamento para a
 * ferramenta ativa; a ferramenta lê o cursor e, nos marcos seguintes, monta
 * comandos para a simulação.
 */
class FQuadraTool
{
public:
	virtual ~FQuadraTool() = default;

	virtual EQuadraTool GetKind() const = 0;
	virtual FString GetName() const = 0;
	/** Linha de estado embaixo da barra de ferramentas. */
	virtual FString GetStatus(const FQuadraCursor& Cursor) const = 0;
	virtual void OnConfirm(const FQuadraCursor& Cursor, UQuadraCitySubsystem& City) {}
	virtual void OnCancel() {}
};

TUniquePtr<FQuadraTool> MakeQuadraTool(EQuadraTool Kind);
