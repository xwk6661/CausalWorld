// Copyright CausalWorld Project. All Rights Reserved.

using UnrealBuildTool;
using System.Collections.Generic;

public class CausalWorldEditorTarget : TargetRules
{
	public CausalWorldEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		bUseAdaptiveUnityBuild = false;
		bUseUnityBuild = true;
		ExtraModuleNames.AddRange(new string[] { "CausalWorld" });
	}
}
