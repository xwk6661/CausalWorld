// Copyright CausalWorld Project. All Rights Reserved.

using UnrealBuildTool;

public class CausalWorld : ModuleRules
{
	public CausalWorld(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;

		PublicIncludePaths.AddRange(new string[]
		{
			ModuleDirectory,
			System.IO.Path.Combine(ModuleDirectory, "Public"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "Core"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "Character"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "Inventory"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "Dialogue"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "Simulation"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "Simulation", "Quest"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "Interaction"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "AI"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "Combat"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "UI")
		});

		PrivateIncludePaths.AddRange(new string[]
		{
			System.IO.Path.Combine(ModuleDirectory, "Private")
		});

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"GameplayTags",
			"AIModule",
			"NavigationSystem",
			"GameplayTasks",
			"HTTP",
			"Json",
			"JsonUtilities",
			"Slate",
			"SlateCore",
			"UMG"
		});

		PrivateDependencyModuleNames.AddRange(new string[] {
		});

		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] {
				"UnrealEd",
				"AnimGraph",
				"AnimGraphRuntime",
				"BlueprintGraph"
			});
		}
	}
}
