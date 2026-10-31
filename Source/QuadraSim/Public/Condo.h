#pragma once

#include "CoreMinimal.h"
#include "CityData.h"
#include "RoadGraph.h"


/** Um condomínio (M18): a área com muro, a mensalidade por domicílio por mês. */
struct FCondo
{
	bool bAlive = false;
	FBox2D Box = FBox2D(ForceInit);
	double Fee = 0.0;

	friend FArchive& operator<<(FArchive& Ar, FCondo& C) { Ar << C.bAlive << C.Box << C.Fee; return Ar; }
};

/**
 * Condomínios (DESIGN.md, seção 29). Só guarda as áreas e responde "este ponto
 * ou trecho é de qual condomínio": quem aplica as regras é o crescimento (só
 * média e alta), os serviços (cobertura própria), a economia (imposto sobre a
 * mensalidade) e o trânsito (rua de dentro não serve de passagem).
 */
class QUADRASIM_API FCondominiums
{
public:
	void Reset() { Condos.Reset(); ++Version; }

	int32 Add(const FBox2D& Box, double Fee);
	void Remove(int32 Index) { if (IsAlive(Index)) { Condos[Index] = FCondo(); ++Version; } }
	void SetFee(int32 Index, double Fee) { if (IsAlive(Index)) { Condos[Index].Fee = FMath::Max(0.0, Fee); ++Version; } }

	bool IsAlive(int32 Index) const { return Condos.IsValidIndex(Index) && Condos[Index].bAlive; }
	int32 NumSlots() const { return Condos.Num(); }
	int32 Count() const;
	const FCondo& Get(int32 Index) const { return Condos[Index]; }
	/** O condomínio do ponto; INDEX_NONE se é cidade aberta. */
	int32 Find(const FVector2D& Point) const;
	/** Condomínio de um trecho: o trecho inteiro (pontas e meio) dentro da área. */
	int32 FindEdge(const FRoadGraph& Roads, FRoadEdgeId Edge) const;
	/** A mensalidade paga a segurança e a coleta próprias (cobertura de polícia e lixo dentro)? */
	bool IsFunded(int32 Index, const FCityData& Data) const { return IsAlive(Index) && Condos[Index].Fee >= Data.Economy.CondoCostPerHousehold; }
	/** Muda a cada condomínio posto, tirado ou mexido (trânsito, desenho e serviços refazem). */
	int32 GetVersion() const { return Version; }

	void SerializeSave(FArchive& Ar, int32 SaveVersion = 1) { Ar << Condos; if (Ar.IsLoading()) { ++Version; } }
	void WriteState(FArchive& Ar) const { TArray<FCondo> Copy = Condos; Ar << Copy; }

private:
	TArray<FCondo> Condos;
	int32 Version = 0;
};
