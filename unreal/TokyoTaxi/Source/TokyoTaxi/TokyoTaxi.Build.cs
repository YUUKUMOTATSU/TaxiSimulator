using UnrealBuildTool;

public class TokyoTaxi : ModuleRules
{
	public TokyoTaxi(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "AudioMixer", "Json", "MeshDescription", "StaticMeshDescription", "GeometryCore", "RenderCore", "Slate", "SlateCore" });
		PrivateIncludePaths.Add(ModuleDirectory);
		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			PublicSystemLibraries.AddRange(new string[] { "hid.lib", "setupapi.lib" });
		}
	}
}
