#pragma once

#include "CoreMinimal.h"
#include "QuadraConfig.h"

/** As linhas do painel de gráficos, na ordem em que aparecem. */
enum class EQuadraGraphicsOption : uint8
{
	Window,
	Quality,
	Shadows,
	PostProcess,
	Textures,
	Effects,
	AntiAliasing,
	Scale,
	FrameGen,
	Reflex,
	VSync,
	FrameLimit,
	Count
};

constexpr int32 QuadraGraphicsOptionCount = static_cast<int32>(EQuadraGraphicsOption::Count);

/**
 * As opções de gráficos: guarda a escolha do jogador em Saved/QuadraGraficos.json
 * e aplica no motor (qualidade, janela, vsync e limite pelo UGameUserSettings;
 * TSR por variável de console; DLSS, geração de quadros e Reflex pelos plugins
 * da NVIDIA, que só entram na compilação quando estão em Plugins/).
 */
class FQuadraGraphics
{
public:
	/** bPersist = false nos roteiros de teste: usa o padrão do JSON e não grava nada. */
	void Init(const FQuadraGraphicsConfig& InConfig, bool bPersist);
	/** Recarga do graficos.json: mantém a escolha que ainda fizer sentido. */
	void SetConfig(const FQuadraGraphicsConfig& InConfig);
	void Apply();

	const FQuadraGraphicsSettings& GetSettings() const { return Settings; }

	FString GetLabel(EQuadraGraphicsOption Option) const;
	FString GetValue(EQuadraGraphicsOption Option) const;
	/** Por que a opção não muda nesta máquina; vazio se muda. */
	FString GetBlockedReason(EQuadraGraphicsOption Option) const;
	void Step(EQuadraGraphicsOption Option, int32 Delta);

	bool IsDLSSAvailable() const;
	bool IsFrameGenModeAvailable(EQuadraFrameGen Mode) const;
	bool IsReflexAvailable() const;

	/** Resumo para o overlay do F3 e para os roteiros de teste. */
	FString Describe() const;

	static FString SavePath();

private:
	void Sanitize();
	void Save() const;
	double EffectivePercent() const;

	/** O que esta máquina aceita, consultado uma vez no Init (os plugins já subiram). */
	void QuerySupport();

	FQuadraGraphicsConfig Config;
	FQuadraGraphicsSettings Settings;
	bool bPersist = false;

	bool bDLSSSupported = false;
	bool bReflexSupported = false;
	bool FrameGenSupported[static_cast<int32>(EQuadraFrameGen::Count)] = {};
	FString DLSSReason;
	FString FrameGenReason;
	FString ReflexReason;
};
