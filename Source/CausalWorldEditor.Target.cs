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

		// Dual-device guard: Device B / CI environments without Device A's external MCP plugin
		// still compile and generate a valid editor target receipt without mutating CausalWorld.uproject.
		bool bHasEngineWire = System.IO.Directory.Exists(@"E:\llmUsage\Unreal_mcp\plugins\EngineWire");
		if (!bHasEngineWire && Target.ProjectFile != null)
		{
			bHasEngineWire = System.IO.Directory.Exists(
				System.IO.Path.Combine(Target.ProjectFile.Directory.FullName, "Plugins", "EngineWire"));
		}
		if (!bHasEngineWire)
		{
			DisablePlugins.Add("EngineWire");
		}
	}
}
