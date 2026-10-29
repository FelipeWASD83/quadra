#include "QuadraSimLog.h"
#include "QuadraCarimbo.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogCity);
DEFINE_LOG_CATEGORY(LogCitySave);
DEFINE_LOG_CATEGORY(LogRoads);
DEFINE_LOG_CATEGORY(LogZoning);
DEFINE_LOG_CATEGORY(LogEconomy);
DEFINE_LOG_CATEGORY(LogServices);
DEFINE_LOG_CATEGORY(LogTraffic);

class FQuadraSimModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		// Usa o bloco do carimbo para o linker não jogá-lo fora.
		UE_LOG(LogCity, Verbose, TEXT("QuadraSim carregado (carimbo %s, %08x)"), QUADRA_CARIMBO, FCrc::MemCrc32(QuadraCarimboBloco, sizeof(QuadraCarimboBloco)));
	}
};

IMPLEMENT_MODULE(FQuadraSimModule, QuadraSim);
