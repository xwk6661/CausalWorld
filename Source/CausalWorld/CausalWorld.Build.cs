// Copyright CausalWorld Project. All Rights Reserved.

using UnrealBuildTool;

public class CausalWorld : ModuleRules
{
	public CausalWorld(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.AddRange(new string[]
		{
			ModuleDirectory,
			System.IO.Path.Combine(ModuleDirectory, "Public"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "Framework"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "Character"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "Components"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "Inventory"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "Dialogue"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "Quest"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "Simulation"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "Interaction"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "AI"),
			System.IO.Path.Combine(ModuleDirectory, "Public", "Combat")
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
			"JsonUtilities"
		});

		PrivateDependencyModuleNames.AddRange(new string[] {
			"Slate",
			"SlateCore",
			"UMG"
		});
	}
}
