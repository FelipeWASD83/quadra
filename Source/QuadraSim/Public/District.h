#pragma once

#include "CoreMinimal.h"
#include "CityCommands.h"
#include "RoadPlanner.h"

class FCitySimulation;

/** Os moldes de bairro (M13, ferramenta Bairro). */
enum class EDistrictLayout : uint8
{
	Grid,
	LongBlocks,
	Radial,
	Organic,
	CulDeSac,
	Count
};
constexpr int32 DistrictLayoutCount = static_cast<int32>(EDistrictLayout::Count);
QUADRASIM_API const TCHAR* DistrictLayoutId(EDistrictLayout Layout);
QUADRASIM_API int32 FindDistrictLayout(const FString& Id);

/** O que o jogador escolheu: a área (retângulo girado), o molde e as vias. */
struct FDistrictRequest
{
	FVector2D Center = FVector2D::ZeroVector;
	FVector2D HalfSize = FVector2D(160.0, 160.0);
	double AngleDeg = 0.0;
	EDistrictLayout Layout = EDistrictLayout::Grid;
	double BlockM = 80.0;
	int32 MainType = 0;
	int32 LocalType = 0;
	/** Zoneia junto: residencial nas locais, comercial nas principais. */
	bool bZone = false;
	int32 Seed = 1;
};

/** Um pedaço do bairro: a estrada pedida, se é principal, e o que o planejador disse dela agora. */
struct FDistrictPiece
{
	FRoadRequest Request;
	bool bMain = false;
	FRoadPlan Plan;
};

struct FDistrictPlan
{
	TArray<FDistrictPiece> Pieces;
	int64 Cost = 0;
	int32 Accepted = 0;
};

/**
 * Gera as estradas de um bairro inteiro. Cada pedaço é um pedido normal de
 * estrada que passa pelo mesmo planejador (água, rampa do tipo, terreno
 * comprado, prédio no caminho): o que ele recusar fica de fora. Pedaço é de
 * quarteirão a quarteirão, para um trecho ruim não derrubar a rua inteira.
 */
class QUADRASIM_API FDistrictGenerator
{
public:
	static TArray<FDistrictPiece> Generate(const FDistrictRequest& Request);
	/** Prévia: cada pedaço planejado contra o grafo de agora, e o custo do que passa. */
	static FDistrictPlan Plan(const FCitySimulation& Sim, const FDistrictRequest& Request);
};

/** Constrói o bairro (o que passar) e guarda o que fez para o desfazer. */
class QUADRASIM_API FCmdBuildDistrict final : public FCityCommand
{
public:
	explicit FCmdBuildDistrict(const FDistrictRequest& InRequest) : Request(InRequest) {}

	virtual FString Describe() const override;
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	FDistrictRequest Request;
};

/** Desfaz o último bairro: tira os trechos dele e devolve o que custou, se nada foi construído neles. */
class QUADRASIM_API FCmdUndoDistrict final : public FCityCommand
{
public:
	virtual FString Describe() const override { return TEXT("desfazer o último bairro"); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;
};

/** Zoneia as células das estradas do bairro (comercial nas principais, residencial nas locais). */
class QUADRASIM_API FCmdZoneDistrict final : public FCityCommand
{
public:
	explicit FCmdZoneDistrict(const TArray<FDistrictPiece>& InPieces) : Pieces(InPieces) {}

	virtual FString Describe() const override { return TEXT("zonear o bairro"); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override { return FCommandResult::Ok(); }
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	TArray<FDistrictPiece> Pieces;
};

/** Inverte o sentido de um trecho de mão única (duplo continua duplo). */
class QUADRASIM_API FCmdFlipOneway final : public FCityCommand
{
public:
	explicit FCmdFlipOneway(FRoadEdgeId InEdge) : Edge(InEdge) {}

	virtual FString Describe() const override { return FString::Printf(TEXT("inverter o sentido do trecho %d"), Edge.Index); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	FRoadEdgeId Edge;
};

/** Troca o controle de um cruzamento (sinal, pare, preferência, rotatória, nenhum, automático). */
class QUADRASIM_API FCmdSetNodeControl final : public FCityCommand
{
public:
	FCmdSetNodeControl(FRoadNodeId InNode, ENodeControl InControl) : Node(InNode), Control(InControl) {}

	virtual FString Describe() const override { return FString::Printf(TEXT("controle %s no cruzamento %d"), NodeControlId(Control), Node.Index); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

	static int64 CostOf(const FCitySimulation& Sim, ENodeControl Control);

private:
	FRoadNodeId Node;
	ENodeControl Control;
};

/**
 * Fixa o tempo de um sinal: ciclo em segundos e a parte do verde que fica com a primeira fase.
 * Zero em qualquer um volta aquele valor ao automático (Webster pelo fluxo).
 */
class QUADRASIM_API FCmdSetSignalTiming final : public FCityCommand
{
public:
	FCmdSetSignalTiming(FRoadNodeId InNode, float InCycleS, float InSplit) : Node(InNode), CycleS(InCycleS), Split(InSplit) {}

	virtual FString Describe() const override { return FString::Printf(TEXT("tempo do sinal no cruzamento %d: ciclo %.0f s, divisão %.2f"), Node.Index, CycleS, Split); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

private:
	FRoadNodeId Node;
	float CycleS;
	float Split;
};

/**
 * Põe ou tira faixa de pedestres: no braço de um cruzamento (bAtNode, ponta do
 * trecho mais perto do ponto) ou no meio do trecho, no ponto.
 */
class QUADRASIM_API FCmdToggleCrossing final : public FCityCommand
{
public:
	FCmdToggleCrossing(FRoadEdgeId InEdge, double InAlongA) : Edge(InEdge), AlongA(InAlongA) {}

	virtual FString Describe() const override { return FString::Printf(TEXT("faixa de pedestres no trecho %d a %.0f m"), Edge.Index, AlongA); }
	virtual FCommandResult Validate(const FCitySimulation& Sim) const override;
	virtual void Apply(FCitySimulation& Sim) const override;

	/** Perto da ponta (até esta distância) a faixa vai no braço do cruzamento. */
	static constexpr double NodeReachM = 18.0;

private:
	FRoadEdgeId Edge;
	double AlongA;
};
