#include "QuadraSimLog.h"
#include "QuadraCarimbo.h"
#include "Modules/ModuleManager.h"
#include "Internationalization/StringTableRegistry.h"

class FQuadraModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		// Usa o bloco do carimbo para o linker não jogá-lo fora.
		UE_LOG(LogCity, Verbose, TEXT("Quadra carregado (carimbo %s, %08x)"), QUADRA_CARIMBO, FCrc::MemCrc32(QuadraCarimboBloco, sizeof(QuadraCarimboBloco)));
		// Nomes escritos nos JSON (zona, prédio, marco, menu), gerados pelo Ferramentas/textos_dos_dados.py.
		// O id e o namespace têm de bater com QuadraText::DataTable; a coleta de texto lê esta macro.
		LOCTABLE_FROMFILE_GAME("QuadraDados", "QuadraDados", "Localization/QuadraDados.csv");
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FQuadraModule, Quadra, "Quadra");
