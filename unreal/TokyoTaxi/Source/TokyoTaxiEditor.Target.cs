using UnrealBuildTool;

public class TokyoTaxiEditorTarget : TargetRules
{
	public TokyoTaxiEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("TokyoTaxi");
	}
}
