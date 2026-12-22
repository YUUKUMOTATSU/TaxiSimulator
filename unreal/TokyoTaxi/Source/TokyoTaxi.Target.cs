using UnrealBuildTool;

public class TokyoTaxiTarget : TargetRules
{
	public TokyoTaxiTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("TokyoTaxi");
	}
}
