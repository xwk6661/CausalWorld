// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CWUserWidget.generated.h"

class ACWCharacter;
class ACWGameModeBase;
class ACWHUD;
class UCWSpecialStatsComponent;
class UCWWorldSimulation;
class UCWWorldState;

/**
 * @class UCWUserWidget
 * @brief CausalWorld 现代 UMG 控件通用基类
 *
 * 遵循《系统架构总纲》与《客户端架构演进与大厂求职战略纲要》战役三规约：
 * 1. 统一封装 Gameplay 框架对象指针安全获取契约；
 * 2. 提供模态开闭生命周期切片（OnModalOpened / OnModalClosed）；
 * 3. 规范标准 Slate 渲染树优化与事件驱动数据绑定基底。
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class CAUSALWORLD_API UCWUserWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UCWUserWidget(const FObjectInitializer& ObjectInitializer);

	/** @brief 模态窗口激活时触发 */
	virtual void OnModalOpened();

	/** @brief 模态窗口关闭时触发 */
	virtual void OnModalClosed();

	/** @brief 蓝图可覆写的模态打开事件 */
	UFUNCTION(BlueprintImplementableEvent, Category = "CW|UI", meta = (DisplayName = "On Modal Opened"))
	void BP_OnModalOpened();

	/** @brief 蓝图可覆写的模态关闭事件 */
	UFUNCTION(BlueprintImplementableEvent, Category = "CW|UI", meta = (DisplayName = "On Modal Closed"))
	void BP_OnModalClosed();

	// ==========================================
	// 架构指针安全获取辅助接口
	// ==========================================

	/** @brief 获取拥有此控件的玩家角色 */
	UFUNCTION(BlueprintPure, Category = "CW|UI")
	ACWCharacter* GetOwningCWCharacter() const;

	/** @brief 获取拥有此控件的角色 SPECIAL 属性组件 */
	UFUNCTION(BlueprintPure, Category = "CW|UI")
	UCWSpecialStatsComponent* GetOwningSpecialStats() const;

	/** @brief 获取当前权威 GameModeBase */
	UFUNCTION(BlueprintPure, Category = "CW|UI")
	ACWGameModeBase* GetCWGameMode() const;

	/** @brief 获取单写者权威世界仿真器 */
	UFUNCTION(BlueprintPure, Category = "CW|UI")
	UCWWorldSimulation* GetWorldSimulation() const;

	/** @brief 获取世界单一真理源状态实体 */
	UFUNCTION(BlueprintPure, Category = "CW|UI")
	UCWWorldState* GetWorldState() const;

	/** @brief 获取所属的 ACWHUD 实例 */
	UFUNCTION(BlueprintPure, Category = "CW|UI")
	ACWHUD* GetCWHUD() const;
};
