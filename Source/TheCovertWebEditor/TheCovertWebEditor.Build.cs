// Copyright TheCovertWeb Project. All Rights Reserved.

using UnrealBuildTool;

/// <summary>
/// TheCovertWebEditor —— 编辑器期工具模块（Type: Editor，仅编辑器目标编译）
///
/// 职责：
///   1. 承载全部 `#if WITH_EDITOR` 的资产生成/校验/修复逻辑（AnimGraph 程序化连线、
///      BlendSpace 采样重绑、ControlRig 旁路等一次性资产修复工具）；
///   2. 以控制台命令 / CallInEditor 蓝图函数 / 编辑器 Python 三种入口暴露给执行 Agent；
///   3. 让 TheCovertWeb Runtime 模块彻底摆脱 UnrealEd / AnimGraph / BlueprintGraph 依赖。
/// </summary>
public class TheCovertWebEditor : ModuleRules
{
	public TheCovertWebEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"TheCovertWeb"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// 资产与蓝图图谱操作（原 TheCovertWeb Runtime 模块的编辑器依赖，迁移至此）
			"UnrealEd",
			"AnimGraph",
			"AnimGraphRuntime",
			"BlueprintGraph",
			"AssetRegistry",
			"Slate",
			"SlateCore"
		});
	}
}
