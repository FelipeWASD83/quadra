#pragma once

#include "CoreMinimal.h"

class FCitySimulation;

struct QUADRASIM_API FCommandResult
{
	bool bOk = true;
	int64 Cost = 0;
	/** O que o jogador lê quando não dá (status da ferramenta, menu). */
	FText Reason;

	static FCommandResult Ok(int64 InCost = 0);
	static FCommandResult Fail(const FText& InReason);
};

/**
 * Toda ação do jogador vira um comando. A ferramenta não mexe no estado: põe
 * o comando na fila, e a simulação aplica na próxima fronteira de passo.
 */
class QUADRASIM_API FCityCommand
{
public:
	virtual ~FCityCommand() = default;

	virtual FString Describe() const = 0;
	/** Diz se dá para aplicar e quanto custa, sem mexer em nada. O preview das ferramentas chama a mesma função. */
	virtual FCommandResult Validate(const FCitySimulation& Sim) const = 0;
	/** Só é chamado depois de Validate passar e o custo já ter saído do caixa. */
	virtual void Apply(FCitySimulation& Sim) const = 0;
	/** Depois da falência só passa comando de depuração. */
	virtual bool AllowedWhenBankrupt() const { return false; }
};

/** Depuração (quadra.Dinheiro): põe ou tira dinheiro do caixa. */
class QUADRASIM_API FCmdAdjustMoney final : public FCityCommand
{
public:
	explicit FCmdAdjustMoney(int64 InAmount) : Amount(InAmount) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;
	virtual bool AllowedWhenBankrupt() const override { return true; }

private:
	int64 Amount;
};
