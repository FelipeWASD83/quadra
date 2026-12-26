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
	/** Dia e noite (M11): o mesmo bairro de manhã, no pôr do sol e de noite. */
	void TickNight();
	/** Árvores (M11): florestas de longe e de perto, e a estrada que abre caminho. */
	void TickTrees();
	/** Veículos e pedestres (M11): a rua de perto, de dia e de noite, sem esqueleto em ninguém. */
	void TickPeople();
	/** Clima (M11): chuva de dia, tempestade de noite com raio, neblina e neve acumulada. */
	void TickWeather();
	/** Ultra (M11): reflexos com ray tracing na chuva e a foto em path tracing gravada. */
	void TickUltra();
	/** Clique de mouse de verdade (evento do Slate na posição do botão) nos botões do HUD. */
	void TickClicks();
	/** Every screen of the interface: photo, layout for the checker, and all buttons reached by mouse, keyboard and controller (QuadraInterfaceTest.cpp). */
	void TickInterface();
	TSharedPtr<struct FQuadraInterfaceRun> Interface;
	/** Estradas 2 (M13): sinal, pare, rotatória, mão única, canteiro, calçadão, rodovia com rampa, faixas, bairro e pedestres. */
	void TickRoads2();
	/** Classes, níveis e lotes (M14): mapas de classe, nível e ruído, vitrine dos prédios novos e o desbloqueio do escritório. */
	void TickClasses();
	/** Comércio e serviços (M15): esgoto, lixo, lazer, mapas novos e a vitrine dos prédios públicos e do comércio. */
	void TickServices2();
	/** Ônibus (M16): pontos, duas linhas, mapa dos pontos, ônibus na avenida, garagem e o painel das linhas. */
	void TickBuses();
	/** Educação (M17): escolas de cada etapa, privada, cemitério, mapas de educação, escola e vagas, e o painel. */
	void TickEducation();
	/** M18: prefeitura, banco, quartel e tribunal; pedágio na avenida, condomínio com portaria, empréstimo e os painéis. */
	void TickGovernment();
	/** Dificuldade e sandbox (11.3): mundo novo pelo console, painel de clima e hora, resumo na pausa. */
	void TickWorld();
	/** Criação do mundo (12.0): prévia, alemão, mapa pequeno com o terreno do canto, e a cidade começando nele. */
	void TickCreation();
	/** Ciclo de melhoria: a cidade grande do jogador-robô (Saved/QuadraRobo/atual) em posições fixas de câmera, de dia, de noite e com chuva. */
	void TickRobot();
	/** Ciclo 15: a aba Histórico do orçamento na cidade do robô. */
	void TickHistory();
	/** Ciclo de melhoria: o benchmark de fps na cidade grande do robô, à noite, com chuva e a câmera passeando. */
	void TickRobotFps(float DeltaSeconds);
	/** Carrega o save do robô (cenário do -QuadraRoboCenario=, padrão grande-sandbox: a maior, e o sandbox nunca acaba em fim de jogo); falso se não existe. */
	bool LoadRobotCity(UQuadraCitySubsystem& CitySubsystem);
	/** Medição de fps: guarda o quadro e escreve o relatório (o mesmo da cena fps). */
	void RecordFrame(float DeltaSeconds);
	void WriteFpsReport(const FString& FileName);
	int32 RobotPhase = -1;
	double RobotPhaseStart = 0.0;
	int32 CreationPhase = -1;
	double CreationPhaseStart = 0.0;
	/**
	 * Clica no meio do texto visível Label como o mouse faria: o Slate acha o widget de cima naquele ponto
	 * e manda descer e subir o botão. Devolve o que estava por cima (vazio se não achou o texto).
	 */
	/** Clica no texto visível; na barra só de ícones, BarKey (o selo da tecla) acha o botão quando o rótulo não aparece. */
	FString ClickWidget(const TSharedPtr<SWidget>& Target);
	FString ClickText(const FString& Label, const TCHAR* BarKey = nullptr);
	int32 LightningBefore = 0;
	double LightningAt = 0.0;
	double StormShift = 0.0;
	double PhotoDone = 0.0;
	double PhotoStarted = 0.0;
	bool bProgressShot = false;
	FVector2D TreeSpot = FVector2D::ZeroVector;
	int32 TreesBeforeRoad = 0;
	class AQuadraWorldVisuals* Visuals() const;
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
	/** Ciclo 12: prédios antes de converter a via na cena de zonas. */
	int32 ConvertBuildings = 0;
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
