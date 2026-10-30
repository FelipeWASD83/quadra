#pragma once

#include "CoreMinimal.h"

/** Números, dinheiro e datas na cultura ativa (o separador e o nome do mês mudam com o idioma). */
namespace QuadraFormat
{
	/** 70000 -> "70.000" em pt-BR, "70,000" em inglês. */
	FText Integer(int64 Value);
	/** "$ 70.000", "-$ 1.200". A moeda vem do geral.json e não é traduzida. */
	FText Money(int64 Value, const FString& Currency);
	/** Data da cidade, por extenso curto ("1 de jan. de 2031" em pt-BR). */
	FText Date(const FDateTime& Date);
	/** Data da cidade em números (lista de saves). */
	FText ShortDate(const FDateTime& Date);
	/** Data e hora de arquivo (vem em UTC; mostra na hora daqui). */
	FText FileTime(const FDateTime& Utc);
	/** Porcentagem inteira: 0,8 -> "80%". */
	FText Percent(double Fraction);
	/** Multiplicador de velocidade: "4x", "1,5x". */
	FText Speed(double Multiplier);
	/** Velocidade pedida com a de verdade quando a simulação não dá conta: "50x (real 23x)". */
	FText SpeedWithReal(double Requested, double Effective);
	/** A simulação está andando abaixo de 90% do pedido (o orçamento de tempo segurou). */
	bool IsSpeedBehind(double Requested, double Effective);
}
