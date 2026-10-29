// Comandos de console de depuração (quadra.*). Cada marco acrescenta os do seu sistema.

#include "QuadraCitySubsystem.h"
#include "QuadraSimLog.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace
{
	UQuadraCitySubsystem* CityOf(UWorld* World)
	{
		UQuadraCitySubsystem* City = World ? World->GetSubsystem<UQuadraCitySubsystem>() : nullptr;
		if (!City)
		{
			UE_LOG(LogCity, Warning, TEXT("quadra.*: nenhum jogo rodando neste mundo"));
		}
		else if (!City->IsReady())
		{
			UE_LOG(LogCity, Warning, TEXT("quadra.*: os dados têm erro; só quadra.RecarregarDados funciona"));
		}
		return City;
	}

	void Report(bool bOk, const FString& Message)
	{
		if (bOk)
		{
			UE_LOG(LogCity, Display, TEXT("%s"), *Message);
		}
		else
		{
			UE_LOG(LogCity, Warning, TEXT("%s"), *Message);
		}
	}

	void Money(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		int64 Amount = 0;
		if (!City || !City->IsReady() || Args.Num() != 1 || !LexTryParseString(Amount, *Args[0]))
		{
			Report(false, TEXT("uso: quadra.Dinheiro <valor> (negativo tira)"));
			return;
		}
		City->Enqueue(MakeUnique<FCmdAdjustMoney>(Amount));
		Report(true, FString::Printf(TEXT("quadra.Dinheiro: %lld na fila"), Amount));
	}

	void Speed(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady() || Args.Num() != 1)
		{
			Report(false, TEXT("uso: quadra.Velocidade <id do geral.json, ex. pausa, 1x, 4x>"));
			return;
		}
		const int32 Index = City->GetSim().GetClock().FindSpeed(Args[0]);
		if (Index == INDEX_NONE)
		{
			Report(false, FString::Printf(TEXT("quadra.Velocidade: \"%s\" não existe"), *Args[0]));
			return;
		}
		City->SetSpeedIndex(Index);
	}

	void State(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City || !City->IsReady())
		{
			return;
		}
		const bool bToFile = Args.Num() > 0 && Args[0] == TEXT("arquivo");
		FString Path;
		const FString Json = City->DumpState(bToFile, Path);
		Report(true, FString::Printf(TEXT("quadra.Estado: %s"), *Json));
		if (bToFile)
		{
			Report(true, FString::Printf(TEXT("quadra.Estado: gravado em %s"), *Path));
		}
	}

	void Overlay(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City)
		{
			return;
		}
		const bool bVisible = Args.Num() > 0 ? Args[0] != TEXT("0") : !City->IsOverlayVisible();
		City->SetOverlayVisible(bVisible);
		Report(true, FString::Printf(TEXT("quadra.Overlay: %s"), bVisible ? TEXT("ligado") : TEXT("desligado")));
	}

	void Save(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City)
		{
			return;
		}
		FString Message;
		const bool bOk = City->SaveGame(Args.Num() > 0 ? Args[0] : FString(TEXT("rapido")), Message);
		Report(bOk, FString::Printf(TEXT("quadra.Salvar: %s"), *Message));
	}

	void Load(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = CityOf(World);
		if (!City)
		{
			return;
		}
		FString Message;
		const bool bOk = City->LoadGame(Args.Num() > 0 ? Args[0] : FString(TEXT("rapido")), Message);
		Report(bOk, FString::Printf(TEXT("quadra.Carregar: %s"), *Message));
	}

	void Reload(const TArray<FString>& Args, UWorld* World)
	{
		UQuadraCitySubsystem* City = World ? World->GetSubsystem<UQuadraCitySubsystem>() : nullptr;
		if (!City)
		{
			Report(false, TEXT("quadra.RecarregarDados: nenhum jogo rodando"));
			return;
		}
		FString Message;
		const bool bOk = City->ReloadData(Message);
		Report(bOk, FString::Printf(TEXT("quadra.RecarregarDados: %s"), *Message));
	}

	FAutoConsoleCommandWithWorldAndArgs CmdMoney(TEXT("quadra.Dinheiro"),
		TEXT("quadra.Dinheiro <valor>: põe (ou tira, se negativo) dinheiro do caixa, pela fila de comandos."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Money));
	FAutoConsoleCommandWithWorldAndArgs CmdSpeed(TEXT("quadra.Velocidade"),
		TEXT("quadra.Velocidade <id>: muda a velocidade do tempo (ids do geral.json: pausa, 1x, 2x, 4x)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Speed));
	FAutoConsoleCommandWithWorldAndArgs CmdState(TEXT("quadra.Estado"),
		TEXT("quadra.Estado [arquivo]: imprime o estado da simulação; com 'arquivo' grava JSON em Saved/QuadraDebug."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&State));
	FAutoConsoleCommandWithWorldAndArgs CmdOverlay(TEXT("quadra.Overlay"),
		TEXT("quadra.Overlay [0|1]: liga ou desliga o painel de números da simulação (F3)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Overlay));
	FAutoConsoleCommandWithWorldAndArgs CmdSave(TEXT("quadra.Salvar"),
		TEXT("quadra.Salvar [nome]: salva a partida em Saved/SaveGames/<nome>.quadra (padrão: rapido)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Save));
	FAutoConsoleCommandWithWorldAndArgs CmdLoad(TEXT("quadra.Carregar"),
		TEXT("quadra.Carregar [nome]: carrega Saved/SaveGames/<nome>.quadra (padrão: rapido)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Load));
	FAutoConsoleCommandWithWorldAndArgs CmdReload(TEXT("quadra.RecarregarDados"),
		TEXT("quadra.RecarregarDados: relê os JSON de Data/ sem fechar o jogo; com erro, nada muda."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Reload));
}
