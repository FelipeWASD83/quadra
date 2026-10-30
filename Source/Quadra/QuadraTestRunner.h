#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuadraTestRunner.generated.h"

class AQuadraCameraPawn;
class AQuadraPlayerController;
class AQuadraRoadRenderer;
class AQuadraZoneRenderer;
class UQuadraCitySubsystem;

/**
 * Roteiros fixos para conferir o jogo sem abrir janela (Ferramentas\fotografar.ps1
 * roda o jogo com -RenderOffscreen -QuadraTeste=<cena>). Tira fotos, mede fps e
 * escreve "QUADRA: ok ..." ou "QUADRA: FALHA ..." no log.
 */
UCLASS()
class QUADRA_API AQuadraTestRunner : public AActor
{
	GENERATED_BODY()

public:
	AQuadraTestRunner();

	virtual void Tick(float DeltaSeconds) override;

	static bool IsRequested();

private:
	void TickHud();
	void TickCamera();
	void TickFps(float DeltaSeconds);
	void TickRoads();
	void TickZones();
	void TickEconomy();
	void TickServices();
	void TickTraffic();
	void TickProgression();
	void TickMenus();
	void TickLanguages();
	void TickTerrain();
	/** Abas Impostos e Políticas do orçamento, aviso de agitação e a tela de fim de jogo (M9). */
	void TickPolitics();
	/** Acha um rio fora do planalto e uma estrada que o atravessa com ponte (a primeira que o planejador aceita). */
	bool FindBridgeSite(FVector2D& OutFrom, FVector2D& OutTo) const;
	/** Textos da tela mais largos que o espaço deles (cortados), em toda a árvore de widgets visível. */
	void FindOverflow(const TSharedPtr<SWidget>& Root, TArray<FString>& Out) const;
	/** Põe um prédio público no primeiro lugar livre perto do alvo (procura com a mesma conta do comando). */
	bool PlacePublicNear(const TCHAR* Id, const FVector2D& Target) const;
	void Console(const TCHAR* Command) const;
	/** Rua da grade do roteiro (de -GridHalfM a GridHalfM) até a ponta da rodovia de fora: com ela vem gente (M10). */
	void ConnectToHighway(double GridHalfM) const;
	void CheckGraph(const TCHAR* When) const;

	/** Uma fase por quadro: depois de um quadro lento (foto), o relógio pula e várias fases rodariam juntas. */
	bool At(int32 Index, double Seconds) const { return Phase == Index && PhaseAtTickStart == Index && Clock >= Seconds; }
	void Photo(const FString& Name) const;
	void Check(bool bOk, const FString& What) const;
	void Quit();

	UQuadraCitySubsystem* City() const;
	AQuadraPlayerController* Controller() const;
	AQuadraCameraPawn* Camera() const;
	AQuadraRoadRenderer* RoadRenderer() const;
	AQuadraZoneRenderer* ZoneRenderer() const;

	FString Scene;
	double Clock = 0.0;
	int32 Phase = 0;
	int32 PhaseAtTickStart = 0;

	int64 SavedMoney = 0;
	int64 MoneyBeforeCommand = 0;
	int32 BuiltEdgesBefore = 0;
	int32 BuildingsBefore = 0;
	int32 ZonedBefore = 0;
	double DemandBefore = 0.0;
	int32 IslandBuildings = 0;

	TArray<float> FrameSeconds;
	TArray<float> GameThreadMs;
	TArray<float> RenderThreadMs;
	TArray<float> GpuMs;
	TArray<float> TrafficMs;
	int32 VehiclesBefore = 0;
	int32 MapRebuildsBefore = 0;
	int32 RunningSpeedBefore = 0;
	int32 LanguageIndex = 0;
	int32 LanguageStep = 0;
	double LanguageStepAt = 0.0;
	int32 OverflowTotal = 0;
	FVector2D BridgeFrom = FVector2D::ZeroVector;
	FVector2D BridgeTo = FVector2D::ZeroVector;
	FVector2D HillM = FVector2D::ZeroVector;
	bool bBridgeFound = false;
};
