using UnrealBuildTool;

public class QuadraSim : ModuleRules
{
	public QuadraSim(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Sem Engine de propósito: a simulação roda nos testes sem mundo e sem
		// tela. Se algo aqui precisar de Engine, a lógica está no módulo errado.
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"Json"
		});
	}
}
