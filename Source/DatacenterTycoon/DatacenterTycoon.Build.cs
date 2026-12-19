using UnrealBuildTool;

public class DatacenterTycoon : ModuleRules
{
	public DatacenterTycoon(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "RenderCore", "RHI", "InputCore", "ImageCore", "EnhancedInput", "UMG", "Slate", "SlateCore", "WebBrowser", "Json" });
	}
}
