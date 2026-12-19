// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "Interaction/CWSmartObjectComponent.h"
#include "CWSmartObjectRegistrySubsystem.generated.h"

/**
 * @struct FCWSmartObjectReservation
 * @brief 智能对象工位槽位预约句柄
 */
USTRUCT(BlueprintType)
struct THECOVERTWEB_API FCWSmartObjectReservation
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SmartObject")
	TWeakObjectPtr<UCWSmartObjectComponent> Component;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SmartObject")
	int32 SlotIndex = INDEX_NONE;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SmartObject")
	FName ClaimerNPCID = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SmartObject")
	FName SlotID = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SmartObject")
	FGameplayTag ActionTag;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SmartObject")
	FName GestureName = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SmartObject")
	bool bUseUpperBodySlot = false;

	bool IsValid() const
	{
		return Component.IsValid() && SlotIndex != INDEX_NONE && !ClaimerNPCID.IsNone();
	}

	void Reset()
	{
		Component.Reset();
		SlotIndex = INDEX_NONE;
		ClaimerNPCID = NAME_None;
		SlotID = NAME_None;
		ActionTag = FGameplayTag();
		GestureName = NAME_None;
		bUseUpperBodySlot = false;
	}
};

/**
 * @class UCWSmartObjectRegistrySubsystem
 * @brief 通用多槽位智能对象注册与并发预约中心 (Acquire -> Navigate -> Claim -> Execute -> Release)
 *
 * 脱离任何特定地图的泛用世界子系统：
 * - 自动汇集场景中所有激活的 UCWSmartObjectComponent；
 * - 按 FGameplayTagQuery 或单动作标签就近筛选空闲槽位；
 * - 维护租约防死锁（NPC 离线/死亡/切换包/超时自动释放，彻底避免多个 NPC 重叠站桩）。
 */
UCLASS()
class THECOVERTWEB_API UCWSmartObjectRegistrySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** @brief 注册智能对象组件至全球空间目录 */
	void RegisterSmartObject(UCWSmartObjectComponent* Component);

	/** @brief 注销智能对象组件并清理挂起预约 */
	void UnregisterSmartObject(UCWSmartObjectComponent* Component);

	/**
	 * @brief 依据标签查询表达式或保底动作标签，在搜索半径内就近申请空闲工位槽位
	 * @param NPCID 发起预约的 NPC 标识
	 * @param SearchOrigin 检索圆心世界坐标
	 * @param MaxRadius 最大允许距离 (厘米)
	 * @param SlotQuery 复合标签匹配条件 (为空时退化使用 FallbackActionTag)
	 * @param FallbackActionTag 简化单标签条件
	 * @param OutReservation 成功返回预约凭据
	 * @param LeaseSeconds 槽位租约时长 (秒)
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|SmartObject")
	bool TryAcquireBestSlot(
		FName NPCID,
		const FVector& SearchOrigin,
		float MaxRadius,
		const FGameplayTagQuery& SlotQuery,
		FGameplayTag FallbackActionTag,
		FCWSmartObjectReservation& OutReservation,
		float LeaseSeconds = 20.0f);

	/** @brief 续签仍在工位执行中的槽位租约 */
	UFUNCTION(BlueprintCallable, Category = "CW|SmartObject")
	bool RenewReservation(const FCWSmartObjectReservation& Reservation, float LeaseSeconds = 20.0f);

	/** @brief 显式释放已完成的工位预约 */
	UFUNCTION(BlueprintCallable, Category = "CW|SmartObject")
	void ReleaseReservation(UPARAM(ref) FCWSmartObjectReservation& Reservation);

	/** @brief 释放指定 NPC 持有的全部工位预约 */
	UFUNCTION(BlueprintCallable, Category = "CW|SmartObject")
	void ReleaseAllSlotsForNPC(FName NPCID);

	/** @brief 解析预约槽位的世界站位点与朝向 */
	UFUNCTION(BlueprintPure, Category = "CW|SmartObject")
	bool GetReservationWorldTransform(const FCWSmartObjectReservation& Reservation, FVector& OutLocation, FRotator& OutRotation) const;

	/** @brief 获取当前活跃注册的智能对象总数 */
	UFUNCTION(BlueprintPure, Category = "CW|SmartObject")
	int32 GetRegisteredSmartObjectCount() const { return RegisteredObjects.Num(); }

private:
	UPROPERTY()
	TArray<TWeakObjectPtr<UCWSmartObjectComponent>> RegisteredObjects;

	void PruneInvalidEntries(float CurrentWorldTime);
};
