#pragma once

#include "CoreMinimal.h"
#include "QuadraConfig.h"

/** Volumes de 0 a 1. O efetivo de cada som é o geral vezes o do grupo. */
enum class EQuadraVolume : uint8
{
	Master,
	Music,
	Effects,
	Ambience,
	Interface,
	Count
};
constexpr int32 QuadraVolumeCount = static_cast<int32>(EQuadraVolume::Count);

/** How much of the interface stays on screen while playing. */
enum class EQuadraHudMode : uint8
{
	Full,
	/** Money, people, time, alerts and tools. */
	Minimal,
	/** Nothing; the keys still work. */
	None,
	Count
};

/**
 * Configurações do jogador (menu Configurações): volumes, velocidade da câmera
 * e teclas trocadas. O padrão vem do Data/configuracoes.json; o que ele mudou
 * fica em Saved/QuadraConfiguracoes.json. Gráficos têm arquivo próprio
 * (FQuadraGraphics).
 */
struct FQuadraUserSettings
{
	float Volume[QuadraVolumeCount] = { 0.8f, 0.6f, 0.9f, 0.45f, 0.7f };
	/** Multiplicadores da câmera (1 = como no camera.json). */
	float PanSpeed = 1.f;
	float RotateSpeed = 1.f;
	float ZoomSpeed = 1.f;
	bool bInvertTilt = false;
	/** Size of everything written on screen, over the size that follows the resolution. */
	float InterfaceSize = 1.f;
	static constexpr float MinInterfaceSize = 0.8f;
	static constexpr float MaxInterfaceSize = 2.f;
	EQuadraHudMode HudMode = EQuadraHudMode::Full;
	/** Good and bad on the maps become blue and orange. */
	bool bColorBlind = false;
	/** Ação (id do controles.json) para as teclas novas; ação fora daqui usa as do JSON. */
	TMap<FString, TArray<FKey>> KeyOverrides;
	/** Cultura escolhida ("pt-BR", "ja"...); vazio = a do Windows, se o jogo tiver, senão inglês. */
	FString Language;
	/** Salvamento automático (ciclo 13): de quantos em quantos minutos de tempo andando (0 desliga) e em quantos saves que se revezam. */
	int32 AutosaveMinutes = 10;
	int32 AutosaveSlots = 3;

	/** Nome do save automático de número Index (1 em diante). */
	static FString AutosaveSlot(int32 Index) { return FString::Printf(TEXT("automatico-%d"), Index); }
	/** Qual save automático gravar agora: o primeiro que falta; se todos existem, o mais velho. Stamps: MinValue = não existe. */
	static int32 PickAutosave(const TArray<FDateTime>& Stamps);

	/** Os idiomas do jogo, na ordem da lista das configurações. */
	static const TArray<FString>& Languages();
	/** Nome do idioma escrito nele mesmo ("Deutsch", "日本語"): não se traduz. */
	static FText LanguageNativeName(const FString& Culture);
	/** A cultura que vale agora para esta escolha (resolve o "do Windows"). */
	static FString ResolveLanguage(const FString& Chosen);

	/** Lê o padrão do JSON de dados; com erro, Out fica como estava. */
	static bool LoadDefaults(const FString& DataDirectory, FQuadraUserSettings& Out, TArray<FString>& OutErrors);
	/** Por cima do padrão, o que ele gravou. Arquivo com erro é ignorado (com aviso no log). */
	void LoadSaved();
	void Save() const;
	static FString SavePath();

	FQuadraCameraConfig ApplyCamera(const FQuadraCameraConfig& Base) const;
	FQuadraInputConfig ApplyInput(const FQuadraInputConfig& Base) const;

	static const TCHAR* VolumeId(EQuadraVolume Group);
	static FText VolumeName(EQuadraVolume Group);
	static const TCHAR* HudModeId(EQuadraHudMode Mode);
	float Effective(EQuadraVolume Group) const { return Volume[static_cast<int32>(EQuadraVolume::Master)] * Volume[static_cast<int32>(Group)]; }
};
