using UnrealBuildTool;

public class Quadra : ModuleRules
{
	public Quadra(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"Slate",
			"SlateCore",
			"Json",
			"ProceduralMeshComponent",
			"QuadraSim"
		});

		// Os testes ficam em Tests/ e incluem os headers da raiz do módulo.
		PrivateIncludePaths.Add(ModuleDirectory);

		PrivateDependencyModuleNames.AddRange(new string[] {
			"EngineSettings",
			"RHI",
			"RenderCore"
		});
	}
}
