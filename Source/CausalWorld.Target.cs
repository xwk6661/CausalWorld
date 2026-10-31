// Copyright CausalWorld Project. All Rights Reserved.

using UnrealBuildTool;
using System.Collections.Generic;

public class CausalWorldTarget : TargetRules
{
	public CausalWorldTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		bUseAdaptiveUnityBuild = false;
		bUseUnityBuild = true;
		ExtraModuleNames.AddRange(new string[] { "CausalWorld" });
	}
}
