// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/CWUserWidget.h"
#include "UI/CWInventoryWidgetViewModel.h"
#include "CWInventoryWidget.generated.h"

class UCWInventoryWidgetController;
class UInvalidationBox;

/**
 * @class UCWInventoryWidget
 * @brief 现代 UMG/Slate 角色加点与背包面板核心逻辑类
 *
 * 遵循《客户端架构演进与大厂求职战略纲要》战役三落地指标：
 * 1. 采用委托驱动与 MVVM 数据包解耦，杜绝 NativeTick 轮询消耗；
 * 2. 引入 UInvalidationBox（失效网格缓存），静态几何全量 GPU 缓存，仅在数据突变时精准刷新；
 * 3. 严格遵循单写者 WorldSimulation 权威事务接口进行丢弃与消耗。
 */
UCLASS(BlueprintType, Blueprintable)
class THECOVERTWEB_API UCWInventoryWidget : public UCWUserWidget
{
	GENERATED_BODY()

public:
	UCWInventoryWidget(const FObjectInitializer& ObjectInitializer);

	// ==========================================
	// Invalidation Box 渲染缓存优化核心
	// ==========================================

	/** @brief 根节点失效缓存盒（可选绑定），提供 Slate 渲染树几何级缓存优化 */
	UPROPERTY(BlueprintReadWrite, meta = (BindWidgetOptional), Category = "CW|Optimization")
	TObjectPtr<UInvalidationBox> RootInvalidationBox;

	/** @brief 手动使 Slate 视口几何缓存失效，触发重新绘制 */
	UFUNCTION(BlueprintCallable, Category = "CW|Optimization")
	void InvalidateUIRetainedCache();

	// ==========================================
	// 生命周期与事件订阅
	// ==========================================

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void OnModalOpened() override;
	virtual void OnModalClosed() override;

	// ==========================================
	// MVVM 数据提取与状态查询接口 (BlueprintPure)
	// ==========================================

	/** @brief 全量刷新所有数据并触发 InvalidationBox 缓存失效 */
	UFUNCTION(BlueprintCallable, Category = "CW|Inventory")
	void RefreshAllData();

	/** @brief 将只读呈现模型应用到控件 */
	void ApplyViewModel(const FCWInventoryWidgetViewModel& ViewModel);

	/** @brief 获取当前背包内所有道具展示数据包 */
	UFUNCTION(BlueprintPure, Category = "CW|Inventory")
	void GetInventoryItemsData(TArray<FCWInventoryItemUIData>& OutItems) const;

	/** @brief 获取 7 大 SPECIAL 基础属性展示数据 */
	UFUNCTION(BlueprintPure, Category = "CW|Inventory")
	void GetAttributesData(TArray<FCWAttributeUIData>& OutAttributes) const;

	/** @brief 获取 7 大派生技能展示数据 */
	UFUNCTION(BlueprintPure, Category = "CW|Inventory")
	void GetSkillsData(TArray<FCWSkillUIData>& OutSkills) const;

	/** @brief 获取角色进阶与生存核心数据包 */
	UFUNCTION(BlueprintPure, Category = "CW|Inventory")
	void GetProgressionData(FCWCharacterProgressionUIData& OutProgression) const;

	// ==========================================
	// 玩家交互权威事务请求
	// ==========================================

	/** @brief 请求分配基础属性点 (Strength, Perception, etc.) */
	UFUNCTION(BlueprintCallable, Category = "CW|Inventory")
	bool RequestAllocateStat(FName StatName);

	/** @brief 请求分配派生技能点 (Speech, Sneak, etc.) */
	UFUNCTION(BlueprintCallable, Category = "CW|Inventory")
	bool RequestAllocateSkill(FName SkillName);

	/** @brief 请求丢弃背包中指定槽位的物品（生成物理实体） */
	UFUNCTION(BlueprintCallable, Category = "CW|Inventory")
	bool RequestDropItem(int32 SlotIndex);

	/** @brief 请求使用/阅读背包中指定槽位的物品 */
	UFUNCTION(BlueprintCallable, Category = "CW|Inventory")
	bool RequestUseItem(int32 SlotIndex);

	/** @brief 关闭背包模态窗口 */
	UFUNCTION(BlueprintCallable, Category = "CW|Inventory")
	void RequestClose();

	// ==========================================
	// 蓝图响应事件 (BlueprintImplementableEvent)
	// ==========================================

	/** @brief 数据完全刷新通知（蓝图据此更新列表与文本） */
	UFUNCTION(BlueprintImplementableEvent, Category = "CW|Inventory", meta = (DisplayName = "On Data Refreshed"))
	void BP_OnDataRefreshed();

	/** @brief 属性/技能数值刷新通知 */
	UFUNCTION(BlueprintImplementableEvent, Category = "CW|Inventory", meta = (DisplayName = "On Stats Data Refreshed"))
	void BP_OnStatsDataRefreshed();

	/** @brief 背包道具列表刷新通知 */
	UFUNCTION(BlueprintImplementableEvent, Category = "CW|Inventory", meta = (DisplayName = "On Inventory Data Refreshed"))
	void BP_OnInventoryDataRefreshed();

	/** @brief 道具成功使用通知 */
	UFUNCTION(BlueprintImplementableEvent, Category = "CW|Inventory", meta = (DisplayName = "On Item Used"))
	void BP_OnItemUsed(FName ItemID);

	/** @brief 道具成功丢弃通知 */
	UFUNCTION(BlueprintImplementableEvent, Category = "CW|Inventory", meta = (DisplayName = "On Item Dropped"))
	void BP_OnItemDropped(FName ItemID);

private:
	void EnsureController();

	UPROPERTY(Transient)
	TObjectPtr<UCWInventoryWidgetController> Controller = nullptr;

	FCWInventoryWidgetViewModel CurrentViewModel;
};
