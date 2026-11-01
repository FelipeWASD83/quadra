#pragma once

#include "CoreMinimal.h"

class FBuildingSet;
class FPolitics;
struct FCityData;

/**
 * Um distrito (ciclo 16): áreas desenhadas, um ajuste de imposto em pontos e as políticas ligadas só dentro dele.
 * O nome na tela é "Distrito N" pela ordem; o número não muda quando outro sai.
 */
struct FWard
{
	bool bAlive = false;
	int32 Number = 0;
	TArray<FBox2D> Areas;
	int32 TaxDelta = 0;
	/** Uma marca por política do politica.json (só as de distrito valem). */
	TArray<uint8> Policies;

	friend FArchive& operator<<(FArchive& Ar, FWard& W)
	{
		Ar << W.bAlive << W.Number << W.Areas << W.TaxDelta << W.Policies;
		return Ar;
	}
};

/** O que as políticas do distrito fazem com quem está nele (somado por cima das da cidade). */
struct FWardEffects
{
	double Happiness = 0.0;
	double PollutionScale = 1.0;
	double TaxIncomeScale = 1.0;
	int32 TaxDelta = 0;
};

/**
 * Distritos (DESIGN.md, seção 44). Guardam as áreas e respondem "este ponto é de qual distrito"; quem aplica é a
 * economia (imposto e renda), a política (felicidade das casas) e o valor do terreno (poluição emitida). O prédio
 * é do primeiro distrito cuja área contém o centro dele.
 */
class QUADRASIM_API FCityWards
{
public:
	static constexpr int32 MaxTaxDelta = 5;
	/** Quantos distritos a cidade tem no máximo (o painel do Governo mostra todos). */
	static constexpr int32 MaxWards = 8;
	/** O custo de uma política no distrito é o da cidade vezes a parte da população dele, nunca abaixo disto. */
	static constexpr double MinCostShare = 0.2;

	void Reset() { Wards.Reset(); ++Version; }
	/** Distrito novo com uma área; devolve o índice. */
	int32 Add(const FBox2D& Area);
	void AddArea(int32 Ward, const FBox2D& Area);
	void Remove(int32 Ward);
	void SetTaxDelta(int32 Ward, int32 Delta);
	void SetPolicy(int32 Ward, int32 Policy, bool bOn);

	bool IsAlive(int32 Ward) const { return Wards.IsValidIndex(Ward) && Wards[Ward].bAlive; }
	int32 NumSlots() const { return Wards.Num(); }
	int32 Count() const;
	const FWard& Get(int32 Ward) const { return Wards[Ward]; }
	bool HasPolicy(int32 Ward, int32 Policy) const { return IsAlive(Ward) && Wards[Ward].Policies.IsValidIndex(Policy) && Wards[Ward].Policies[Policy] != 0; }
	/** O distrito do ponto; INDEX_NONE fora de todos. */
	int32 Find(const FVector2D& Point) const;
	/** Os efeitos de quem está no ponto (nenhum fora de distrito). */
	FWardEffects EffectsAt(const FVector2D& Point, const FCityData& Data) const;
	/** Custo do mês das políticas ligadas nos distritos (pela parte da população de cada um). */
	int64 PolicyCost(const FBuildingSet& Buildings, const FCityData& Data) const;
	/** P2 (01/11/2026): a aprovação das políticas de distrito, pela parte da população de cada um. */
	double ApprovalEffect(const FBuildingSet& Buildings, const FCityData& Data) const;
	/** P4: desliga nos distritos o que o governo de agora não permite (ao trocar de governo). */
	void DropDisallowed(const FPolitics& Politics, const FCityData& Data);
	/**
	 * P3: a política ligada na cidade inteira não soma com a do distrito (nem cobra duas vezes). A simulação aponta
	 * a política da cidade aqui.
	 */
	void SetCity(const FPolitics* InCity) { City = InCity; }
	bool CountsLocally(int32 Ward, int32 Policy, const FCityData& Data) const;
	int32 GetVersion() const { return Version; }

	void SerializeSave(FArchive& Ar) { Ar << Wards; if (Ar.IsLoading()) { ++Version; } }

private:
	/** Parte da população de cada distrito (a soma dos de dentro sobre a cidade). */
	TArray<double> Shares(const FBuildingSet& Buildings) const;

	TArray<FWard> Wards;
	int32 Version = 0;
	const FPolitics* City = nullptr;
};
