using UnrealBuildTool;

public class QuadraEditorTarget : TargetRules
{
	public QuadraEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.AddRange(new string[] { "QuadraSim", "Quadra" });
	}
}
