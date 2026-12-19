// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"

/**
 * @class FTheCovertWebEditorModule
 * @brief TheCovertWebEditor 模块入口：注册/注销编辑器期资产修复控制台命令
 *
 * 命令清单（与迁移前 Runtime 模块内的命令名保持一致，避免既有脚本/文档失效）：
 *   cw.UpgradeLayeredCrouchABP   —— 升级 SK_Mannequin 插槽组 + ABP_Unarmed 分层蹲伏
 *   cw.DiagnoseABP               —— 转储指定动画蓝图的编译消息与 AnimGraph 连线
 *   cw.FixupBlendSpaces          —— 重建 Sword/GreatSword/Crouch 三个 BlendSpace 采样
 *   cw.FixupAllAnimAssets        —— 一次性跑完全部动画资产修复
 */
class FTheCovertWebEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	/** 已注册的控制台对象，ShutdownModule 时逐个注销 */
	TArray<class IConsoleObject*> RegisteredConsoleObjects;
};
