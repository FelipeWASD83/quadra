#pragma once

#include "CoreMinimal.h"

/**
 * Texto que o jogador lê, saindo da simulação. FText mora no Core, então a
 * simulação continua sem Engine. Os nomes escritos nos JSON (zona, prédio,
 * marco) passam por uma tabela de textos (Content/Localization/QuadraDados.csv,
 * gerada pelo Ferramentas/textos_dos_dados.py) que a coleta da Unreal leva para
 * os .po.
 */
namespace QuadraText
{
	/** Id e namespace da tabela de textos dos JSON. */
	QUADRASIM_API extern const TCHAR* const DataTable;

	/**
	 * Texto de um campo de JSON. Usa a tradução da tabela só se o texto de
	 * origem dela for igual ao do JSON de agora; JSON editado depois da última
	 * geração da tabela aparece como está escrito, nunca com nome velho.
	 */
	QUADRASIM_API FText Data(const FString& Key, const FString& Source);

	/** Nome de um tipo: chave "<arquivo>.<id>.nome" (ex.: "zonas.residencial.nome"). */
	QUADRASIM_API FText Name(const TCHAR* File, const FString& Id, const FString& Source);

	/** Inteiro com separador de milhar da cultura ativa. */
	QUADRASIM_API FText Number(int64 Value);

	/** Lista "a, b e c" (o "e" traduzido). */
	QUADRASIM_API FText JoinAnd(const TArray<FText>& Items);
}
