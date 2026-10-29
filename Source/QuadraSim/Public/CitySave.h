#pragma once

#include "CoreMinimal.h"

class FCitySimulation;

/**
 * Formato do save: cabeçalho (assinatura, versão do formato, versão do jogo)
 * e depois uma seção por sistema, cada uma com etiqueta, versão própria e
 * tamanho. Seção desconhecida é pulada; save inválido não toca na partida.
 * Formato 1 (M0 a M6): relógio, dinheiro e sorteio. Formato 2 (M7): a cidade
 * inteira. Save do formato 1 abre com a data e o dinheiro dele e a cidade vazia.
 */
namespace QuadraSave
{
	constexpr uint32 Magic = 0x41524451; // "QDRA" em little-endian
	constexpr int32 FormatVersion = 2;

	struct FHeader
	{
		int32 FormatVersion = 0;
		FString GameVersion;
	};

	QUADRASIM_API void Write(const FCitySimulation& Sim, const FString& GameVersion, TArray<uint8>& Out);
	/** Save do formato 1, como o jogo gravava até o M6 (para o teste de migração). */
	QUADRASIM_API void WriteFormat1(const FCitySimulation& Sim, const FString& GameVersion, TArray<uint8>& Out);
	/** Só altera Sim se o save inteiro for válido. */
	QUADRASIM_API bool Read(FCitySimulation& Sim, const TArray<uint8>& Bytes, FString& OutError);
	QUADRASIM_API bool ReadHeader(const TArray<uint8>& Bytes, FHeader& OutHeader, FString& OutError);

	/** O que a lista de saves mostra, lido sem carregar a cidade. */
	struct FSummary
	{
		FHeader Header;
		int64 DayIndex = 0;
		int64 Money = 0;
	};
	QUADRASIM_API bool ReadSummary(const TArray<uint8>& Bytes, FSummary& Out, FString& OutError);

	QUADRASIM_API bool SaveToFile(const FCitySimulation& Sim, const FString& GameVersion, const FString& Path, FString& OutError);
	QUADRASIM_API bool LoadFromFile(FCitySimulation& Sim, const FString& Path, FString& OutError);

	/** Hash do estado salvável (sem o cabeçalho), usado pelos testes de determinismo. */
	QUADRASIM_API uint32 HashState(const FCitySimulation& Sim);

	/** Etiqueta de 4 letras em uint32, como fica gravada no arquivo. */
	constexpr uint32 Tag(char A, char B, char C, char D)
	{
		return static_cast<uint32>(A) | (static_cast<uint32>(B) << 8) | (static_cast<uint32>(C) << 16) | (static_cast<uint32>(D) << 24);
	}
}
