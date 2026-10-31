using System.IO;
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
			"ApplicationCore",
			"Json",
			"ProceduralMeshComponent",
			"QuadraSim"
		});

		// Os testes ficam em Tests/ e incluem os headers da raiz do módulo.
		PrivateIncludePaths.Add(ModuleDirectory);

		PrivateDependencyModuleNames.AddRange(new string[] {
			"EngineSettings",
			"MeshDescription",
			"StaticMeshDescription",
			"RHI",
			"RenderCore"
		});

		// DLSS, geração de quadros e Reflex só entram quando os plugins da NVIDIA estão em
		// Plugins/ (ficam fora do git); sem eles o jogo compila e usa TSR.
		string Plugins = Path.Combine(ModuleDirectory, "..", "..", "Plugins");
		bool bNvidia = Directory.Exists(Path.Combine(Plugins, "DLSS"))
			&& Directory.Exists(Path.Combine(Plugins, "StreamlineCore"))
			&& Directory.Exists(Path.Combine(Plugins, "StreamlineDLSSG"))
			&& Directory.Exists(Path.Combine(Plugins, "StreamlineReflex"));
		if (bNvidia)
		{
			PrivateDependencyModuleNames.AddRange(new string[] {
				"DLSSBlueprint",
				"StreamlineBlueprint",
				"StreamlineDLSSGBlueprint",
				"StreamlineReflexBlueprint"
			});
		}
		PrivateDefinitions.Add("QUADRA_COM_NVIDIA=" + (bNvidia ? "1" : "0"));
	}
}
