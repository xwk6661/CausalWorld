// Copyright TheCovertWeb Project. All Rights Reserved.

#include "TheCovertWebEditorModule.h"

#include "CWEditorAnimationTools.h"
#include "CWEditorLog.h"
#include "HAL/IConsoleManager.h"

#define LOCTEXT_NAMESPACE "TheCovertWebEditorModule"

void FTheCovertWebEditorModule::StartupModule()
{
	// 编辑器期动画资产修复命令。
	// 命令名与迁移前 Runtime 模块内的 cw.UpgradeLayeredCrouchABP / cw.DiagnoseABP 保持一致，
	// 既有执行脚本与文档无需修改；模块未加载（打包运行时）时这些命令自然不存在。
	auto Register = [this](const TCHAR* Name, const TCHAR* Help, FConsoleCommandDelegate&& Delegate)
	{
		RegisteredConsoleObjects.Add(
			IConsoleManager::Get().RegisterConsoleCommand(Name, Help, MoveTemp(Delegate), ECVF_Default));
	};

	Register(
		TEXT("cw.UpgradeLayeredCrouchABP"),
		TEXT("Upgrade SK_Mannequin and ABP_Unarmed to native layered crouch + UpperBody slot"),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			const bool bOk = UCWEditorAnimationTools::UpgradeLayeredCrouchAnimBPs();
			UE_LOG(LogCWEditor, Display, TEXT("[LayeredCrouchUpgrade] ConsoleCommand Finished Result=%s"),
				bOk ? TEXT("TRUE") : TEXT("FALSE"));
		}));

	Register(
		TEXT("cw.FixupBlendSpaces"),
		TEXT("Rebuild Sword/GreatSword/Crouch locomotion BlendSpaces and bypass FootIK ControlRig"),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			const bool bOk = UCWEditorAnimationTools::FixupLocomotionBlendSpaces();
			UE_LOG(LogCWEditor, Display, TEXT("[Animation] cw.FixupBlendSpaces Finished Result=%s"),
				bOk ? TEXT("TRUE") : TEXT("FALSE"));
		}));

	Register(
		TEXT("cw.FixupAllAnimAssets"),
		TEXT("Run every editor animation asset fixup in one pass"),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			UCWEditorAnimationTools::RunAllAnimationFixups();
		}));

	Register(
		TEXT("cw.DiagnoseABP"),
		TEXT("cw.DiagnoseABP <PackagePath>  | Dump AnimBlueprint compile messages and AnimGraph links"),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			UCWEditorAnimationTools::DiagnoseAnimBlueprint(FString());
		}));

	UE_LOG(LogCWEditor, Log, TEXT("[TheCovertWebEditor] 编辑器工具模块已加载：动画资产修复命令可用 "
		"(cw.FixupBlendSpaces / cw.UpgradeLayeredCrouchABP / cw.FixupAllAnimAssets / cw.DiagnoseABP)。"));
}

void FTheCovertWebEditorModule::ShutdownModule()
{
	for (IConsoleObject* Obj : RegisteredConsoleObjects)
	{
		if (Obj)
		{
			IConsoleManager::Get().UnregisterConsoleObject(Obj);
		}
	}
	RegisteredConsoleObjects.Reset();
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FTheCovertWebEditorModule, TheCovertWebEditor)
