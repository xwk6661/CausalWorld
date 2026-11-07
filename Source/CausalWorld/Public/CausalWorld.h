// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

// 向后兼容历史别名宏
#ifndef AIWORLD_API
#define AIWORLD_API CAUSALWORLD_API
#endif

/**
 * @class FCausalWorldModule
 * @brief CausalWorld 主游戏模块入口类
 *
 * 负责模块启动生命周期内的原生 GameplayTags 静态注册与因果世界全局日志通道挂接。
 */
class FCausalWorldModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
