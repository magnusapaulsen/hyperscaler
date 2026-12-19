using UnrealBuildTool;
using System.Collections.Generic;

public class DatacenterTycoonEditorTarget : TargetRules
{
	public DatacenterTycoonEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("DatacenterTycoon");
	}
}
