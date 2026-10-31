#pragma once

#include "CoreMinimal.h"

struct FCityData;
class FCitySimulation;

/** O que se libera (M14). */
enum class EUnlockKind : uint8
{
	Road,
	Public,
	Zone,
	Policy,
	/** M18: recursos do jogo que um prédio libera (EUnlockFeature). */
	Feature,
	Count
};

/** Recursos liberáveis (M18): sem requisito nos dados, já começam liberados. */
enum class EUnlockFeature : uint8
{
	/** Faixas de imposto além da zona (educação, renda), importação, exportação e o imposto do condomínio. */
	AdvancedTaxes,
	Policies,
	/** Trocar de governo. */
	Government,
	Loans,
	Army,
	Count
};
constexpr int32 UnlockFeatureCount = static_cast<int32>(EUnlockFeature::Count);
QUADRASIM_API const TCHAR* UnlockFeatureId(EUnlockFeature Feature);

/** Um requisito de um item liberável (DESIGN.md seção 28). */
struct FUnlockRequirement
{
	enum class EType : uint8
	{
		/** Marco de população alcançado (o maior marco fica gravado: trava liberado). */
		Milestone,
		/** Habitantes, pelo maior número que a cidade já teve (trava liberado). */
		Population,
		/** Prédio público funcionando, com energia e água e sem abandono (uma vez liberado, fica). */
		Building,
		/** Um dos governos da lista, ao vivo: trocar de governo trava de novo. */
		Government
	};
	EType Type = EType::Milestone;
	int64 Value = 0;
	/** Marco, tipo de prédio público ou governos (índices nos dados). */
	TArray<int32> Indices;
};

/** Um item liberável e o que ele pede: todos os requisitos precisam valer. */
struct FUnlockItem
{
	EUnlockKind Kind = EUnlockKind::Road;
	int32 Index = INDEX_NONE;
	/** "estrada:avenida", "zona:escritorio"...: a chave que o save guarda. */
	FString Key;
	TArray<FUnlockRequirement> Requirements;
};

/**
 * Os itens liberáveis montados dos dados (M14): os marcos do progressao.json viram requisito de marco das
 * estradas e prédios públicos, a lista de governos de cada política vira requisito de governo, e o
 * desbloqueios.json (opcional) acrescenta requisitos a qualquer item, inclusive zona.
 */
struct QUADRASIM_API FUnlocksConfig
{
	TArray<FUnlockItem> Items;

	int32 Find(EUnlockKind Kind, int32 Index) const
	{
		return Items.IndexOfByPredicate([Kind, Index](const FUnlockItem& Item) { return Item.Kind == Kind && Item.Index == Index; });
	}
	/** Monta a partir dos dados já lidos; Text é o desbloqueios.json (vazio = não existe). */
	static bool Build(const FString& Text, const FCityData& Data, FUnlocksConfig& Out, TArray<FString>& OutErrors);
	static FString KeyOf(EUnlockKind Kind, const FString& Id);
};

/**
 * O estado dos desbloqueios: o que já travou liberado por prédio (fica mesmo se a usina falhar depois) e o que
 * foi liberado à mão (quadra.Liberar). Marco e população vêm da progressão, governo da política.
 */
class QUADRASIM_API FUnlocks
{
public:
	void Reset() { Latched.Reset(); Forced.Reset(); }

	bool IsUnlocked(EUnlockKind Kind, int32 Index, const FCitySimulation& Sim) const;
	/** O primeiro requisito que falta, para a tela ("liberado no marco Cidade", "precisa de uma Prefeitura funcionando"). */
	FText MissingReason(EUnlockKind Kind, int32 Index, const FCitySimulation& Sim) const;
	/** O dia: trava liberado o que os prédios de agora liberam. Devolve as chaves que acabaram de liberar. */
	TArray<FString> DailyUpdate(const FCitySimulation& Sim);
	/** quadra.Liberar: libera um item à mão; false se a chave não existe. */
	bool Force(const FString& Key, const FCityData& Data);
	/** "zona:escritorio" e afins: o tipo existe e o id existe nos dados. */
	static bool IsValidKey(const FString& Key, const FCityData& Data);

	void WriteState(FArchive& Ar) const;
	/** Versão 2 (M18): save de antes libera todos os recursos (quem já tinha continua tendo). */
	void SerializeSave(FArchive& Ar, int32 Version = 2);

private:
	bool Meets(const FUnlockRequirement& Requirement, const FUnlockItem& Item, const FCitySimulation& Sim) const;

	TSet<FString> Latched;
	TSet<FString> Forced;
};
