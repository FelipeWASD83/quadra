#include "QuadraSimLog.h"
#include "QuadraCarimbo.h"
#include "Modules/ModuleManager.h"

class FQuadraModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		// Usa o bloco do carimbo para o linker não jogá-lo fora.
		UE_LOG(LogCity, Verbose, TEXT("Quadra carregado (carimbo %s, %08x)"), QUADRA_CARIMBO, FCrc::MemCrc32(QuadraCarimboBloco, sizeof(QuadraCarimboBloco)));
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FQuadraModule, Quadra, "Quadra");
