// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

// 向后兼容历史别名宏
#ifndef AIWORLD_API
#define AIWORLD_API THECOVERTWEB_API
#endif

/**
 * @class FTheCovertWebModule
 * @brief TheCovertWeb 主游戏模块入口类
 *
 * 负责模块启动生命周期内的原生 GameplayTags 静态注册与因果世界全局日志通道挂接。
 */
class FTheCovertWebModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
