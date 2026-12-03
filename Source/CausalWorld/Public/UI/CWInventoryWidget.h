// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/CWUserWidget.h"
#include "Core/CWTypes.h"
#include "CWInventoryWidget.generated.h"

class UInvalidationBox;
class UProgressBar;
class UTextBlock;
class UTexture2D;

/**
 * @struct FCWInventoryItemUIData
 * @brief UMG 渲染消费的单项道具数据包 (Data-Binding Payload)
 */
USTRUCT(BlueprintType)
struct FCWInventoryItemUIData
{
	GENERATED_BODY()

	/** @brief 背包中的槽位索引 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Inventory")
	int32 SlotIndex = -1;

	/** @brief 道具唯一标识 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Inventory")
	FName ItemID = NAME_None;

	/** @brief 道具展示名称 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Inventory")
	FText DisplayName;

	/** @brief 堆叠数量 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Inventory")
	int32 Count = 0;

	/** @brief 单重 (kg) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Inventory")
	float UnitWeight = 0.0f;

	/** @brief 总重 (kg) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Inventory")
	float TotalWeight = 0.0f;

	/** @brief 单价 (Gold) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Inventory")
	int32 UnitValue = 0;

	/** @brief 是否为窃取物品 (红标脏物) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Inventory")
	bool bIsStolen = false;

	/** @brief 原所有者 ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Inventory")
	FName OriginalOwnerID = NAME_None;

	/** @brief 是否为可使用/阅读/消耗物品 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Inventory")
	bool bCanUse = false;

	/** @brief 是否为可阅读文书 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Inventory")
	bool bReadable = false;

	/** @brief 是否允许丢弃至地面 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Inventory")
	bool bCanDrop = true;

	/** @brief 物品大类（消耗品/文书/物证/器具） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Inventory")
	ECWItemCategory Category = ECWItemCategory::Misc;

	/** @brief 物品稀有度 / 剧情关键度 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Inventory")
	ECWItemRarity Rarity = ECWItemRarity::Common;

	/** @brief 占位图标字符印记 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Inventory")
	FString IconGlyph = TEXT("物");

	/** @brief 占位图标徽章色调 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Inventory")
	FLinearColor IconColor = FLinearColor(0.55f, 0.62f, 0.72f, 1.0f);

	/** @brief 可选外部图标纹理资产槽位（留空时采用占位图标绘制） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Inventory")
	TObjectPtr<UTexture2D> IconTexture = nullptr;

	/** @brief 物品详细描述 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Inventory")
	FText DescriptionText;
};

/**
 * @struct FCWAttributeUIData
 * @brief SPECIAL 基础属性数据包
 */
USTRUCT(BlueprintType)
struct FCWAttributeUIData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Stats")
	FName AttributeName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Stats")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Stats")
	int32 CurrentValue = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Stats")
	bool bCanIncrease = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Stats")
	FText Description;
};

/**
 * @struct FCWSkillUIData
 * @brief 7 大派生技能数据包
 */
USTRUCT(BlueprintType)
struct FCWSkillUIData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Stats")
	FName SkillName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Stats")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Stats")
	int32 CurrentValue = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Stats")
	bool bCanIncrease = false;
};

/**
 * @struct FCWCharacterProgressionUIData
 * @brief 角色核心进阶与生存状态数据包
 */
USTRUCT(BlueprintType)
struct FCWCharacterProgressionUIData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Progression")
	int32 Level = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Progression")
	int32 CurrentXP = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Progression")
	int32 MaxXPForNextLevel = 100;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Progression")
	int32 UnassignedStatPoints = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Progression")
	int32 UnassignedSkillPoints = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Progression")
	float CurrentHealth = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Progression")
	float MaxHealth = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Progression")
	float CurrentActionPoints = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Progression")
	float MaxActionPoints = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Progression")
	float CurrentCarryWeight = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Progression")
	float MaxCarryWeight = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Progression")
	bool bIsOverencumbered = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Progression")
	int32 BountyAmount = 0;
};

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
class CAUSALWORLD_API UCWInventoryWidget : public UCWUserWidget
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

protected:
	/** @brief 属性组件数据变更回调 */
	UFUNCTION()
	void HandleSpecialStatsChanged();

	/** @brief 负重数据变更回调 */
	UFUNCTION()
	void HandleCarryWeightChanged(float CurrentWeight, float MaxWeight);

	/** @brief 世界单写者事件广播回调 */
	UFUNCTION()
	void HandleWorldEventEmitted(const FCWWorldEvent& EmittedEvent);

private:
	void BindToEvents();
	void UnbindFromEvents();
	bool bIsEventsBound = false;
};
