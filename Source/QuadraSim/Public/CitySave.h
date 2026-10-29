#pragma once

#include "CoreMinimal.h"

class FCitySimulation;

/**
 * Formato do save: cabeçalho (assinatura, versão do formato, versão do jogo)
 * e depois uma seção por sistema, cada uma com etiqueta, versão própria e
 * tamanho. Seção desconhecida é pulada; save inválido não toca na partida.
 * O M0 salva relógio, dinheiro e sorteio; o M7 completa com o resto.
 */
namespace QuadraSave
{
	constexpr uint32 Magic = 0x41524451; // "QDRA" em little-endian
	constexpr int32 FormatVersion = 1;

	struct FHeader
	{
		int32 FormatVersion = 0;
		FString GameVersion;
	};

	QUADRASIM_API void Write(const FCitySimulation& Sim, const FString& GameVersion, TArray<uint8>& Out);
	/** Só altera Sim se o save inteiro for válido. */
	QUADRASIM_API bool Read(FCitySimulation& Sim, const TArray<uint8>& Bytes, FString& OutError);
	QUADRASIM_API bool ReadHeader(const TArray<uint8>& Bytes, FHeader& OutHeader, FString& OutError);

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
