#pragma once

#include "CoreMinimal.h"
#include "QuadraConfig.h"

/** Volumes de 0 a 1. O efetivo de cada som é o geral vezes o do grupo. */
enum class EQuadraVolume : uint8
{
	Master,
	Effects,
	Ambience,
	Interface,
	Count
};
constexpr int32 QuadraVolumeCount = static_cast<int32>(EQuadraVolume::Count);

/**
 * Configurações do jogador (menu Configurações): volumes, velocidade da câmera
 * e teclas trocadas. O padrão vem do Data/configuracoes.json; o que ele mudou
 * fica em Saved/QuadraConfiguracoes.json. Gráficos têm arquivo próprio
 * (FQuadraGraphics).
 */
struct FQuadraUserSettings
{
	float Volume[QuadraVolumeCount] = { 0.8f, 0.9f, 0.45f, 0.7f };
	/** Multiplicadores da câmera (1 = como no camera.json). */
	float PanSpeed = 1.f;
	float RotateSpeed = 1.f;
	float ZoomSpeed = 1.f;
	/** Ação (id do controles.json) para as teclas novas; ação fora daqui usa as do JSON. */
	TMap<FString, TArray<FKey>> KeyOverrides;

	/** Lê o padrão do JSON de dados; com erro, Out fica como estava. */
	static bool LoadDefaults(const FString& DataDirectory, FQuadraUserSettings& Out, TArray<FString>& OutErrors);
	/** Por cima do padrão, o que ele gravou. Arquivo com erro é ignorado (com aviso no log). */
	void LoadSaved();
	void Save() const;
	static FString SavePath();

	FQuadraCameraConfig ApplyCamera(const FQuadraCameraConfig& Base) const;
	FQuadraInputConfig ApplyInput(const FQuadraInputConfig& Base) const;

	static const TCHAR* VolumeId(EQuadraVolume Group);
	static const TCHAR* VolumeName(EQuadraVolume Group);
	float Effective(EQuadraVolume Group) const { return Volume[static_cast<int32>(EQuadraVolume::Master)] * Volume[static_cast<int32>(Group)]; }
};
