// Copyright AIWorld Project. All Rights Reserved.

using UnrealBuildTool;
using System.Collections.Generic;

public class AIWorldEditorTarget : TargetRules
{
	public AIWorldEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		bUseAdaptiveUnityBuild = false;
		bUseUnityBuild = true;
		ExtraModuleNames.AddRange(new string[] { "AIWorld" });
	}
}
