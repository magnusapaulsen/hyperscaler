using UnrealBuildTool;
using System.Collections.Generic;

public class DatacenterTycoonTarget : TargetRules
{
	public DatacenterTycoonTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("DatacenterTycoon");
	}
}
