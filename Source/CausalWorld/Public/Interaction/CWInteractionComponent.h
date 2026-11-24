// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CWInteractionComponent.generated.h"

class ACWItemActor;
class ACWNPCCharacter;
class ACWInteractableActor;
class UWorldSimulation;

/**
 * UCWInteractionComponent
 * 玩家过肩第三人称射线交互与磁性吸附组件。
 * 
 * 核心职能：
 * 1. 从摄像机视口正中发射 400cm 交互探测射线；
 * 2. 具备 50cm 半径 / 15° 视线夹角软性磁性吸附锥体，极大提升地面细小道具（钥匙、硬币）的拾取舒适度；
 * 3. 严格执行静态几何体遮挡判定（Line-of-Sight Occlusion Check），防止隔墙隔箱穿透拾取；
 * 4. 智能分流聚焦目标：活体 NPC（开启三通道对话）、亡者遗体（呼出老滚式搜刮面板）、地面物理道具（直接转移进背包）。
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class CAUSALWORLD_API UCWInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCWInteractionComponent();

	/** 视口正向射线最大交互探测距离 (厘米，默认 400cm = 4米) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|Interaction")
	float TraceDistance = 400.0f;

	/** 磁性软吸附判定球形半径 (厘米，默认 50cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|Interaction")
	float MagneticSnapRadius = 50.0f;

	/** 磁性软吸附最大允许偏转视线夹角 (度数，默认 15°) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|Interaction")
	float MagneticSnapMaxAngle = 15.0f;

	/** 玩家背包容器标识 (默认 "Player_Inventory") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|Interaction")
	FName PlayerContainerID = FName(TEXT("Player_Inventory"));

	/** 世界地面容器标识 (默认 "Ground") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|Interaction")
	FName GroundContainerID = FName(TEXT("Ground"));

	/** 当前准星磁性锁定的物理掉落道具 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Interaction")
	TObjectPtr<ACWItemActor> FocusedItem;

	/** 当前准星锁定的城镇 NPC (生者或遗体) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Interaction")
	TObjectPtr<ACWNPCCharacter> FocusedNPC;

	/** 当前准星锁定的场景通用交互实体 (宝箱、告示牌、机关大门) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Interaction")
	TObjectPtr<ACWInteractableActor> FocusedInteractable;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/**
	 * 空间射线扫描与磁性吸附寻找最佳物理道具
	 * @param ViewLocation    摄像机视点位置
	 * @param ViewDirection   摄像机视线正前方向量
	 * @param PawnLocation    玩家 Pawn 脚底坐标 (用于距离范围约束)
	 * @param bCheckOcclusion 是否执行视线掩体遮挡检测
	 * @return 最佳吸附道具 Actor 指针
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|Interaction")
	ACWItemActor* FindBestInteractable(
		const FVector& ViewLocation,
		const FVector& ViewDirection,
		const FVector& PawnLocation,
		bool bCheckOcclusion = true);

	/**
	 * 空间射线扫描寻找最佳交互 NPC (支持生者与遗体)
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|Interaction")
	ACWNPCCharacter* FindBestNPC(
		const FVector& ViewLocation,
		const FVector& ViewDirection,
		const FVector& PawnLocation,
		bool bCheckOcclusion = true);

	/**
	 * 空间射线扫描寻找最佳场景交互物 (宝箱、告示牌、机关大门)
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|Interaction")
	ACWInteractableActor* FindBestInteractableActor(
		const FVector& ViewLocation,
		const FVector& ViewDirection,
		const FVector& PawnLocation,
		bool bCheckOcclusion = true);

	/** 尝试对当前准星聚焦的目标执行交互 (按 [E] 触发) */
	UFUNCTION(BlueprintCallable, Category = "CW|Interaction")
	bool TryInteract();

	/** 与指定物理道具直接交互 (拾取转移入背包) */
	UFUNCTION(BlueprintCallable, Category = "CW|Interaction")
	bool InteractWithItem(ACWItemActor* ItemActor);

	/** 与指定场景交互物直接交互 (开启宝箱/阅读告示/开启城门) */
	UFUNCTION(BlueprintCallable, Category = "CW|Interaction")
	bool InteractWithInteractable(ACWInteractableActor* InteractableActor);

	/** 与指定 NPC 直接交互 (呼出对白会话或遗体搜刮) */
	UFUNCTION(BlueprintCallable, Category = "CW|Interaction")
	bool InteractWithNPC(ACWNPCCharacter* NPCActor);

	/**
	 * @brief 判定玩家是否处于目标 Actor 的背身/侧后方视线盲区 (Dot < 0.2f)
	 * 用于顺手牵羊/背刺等潜行交互的前提位置校验
	 */
	UFUNCTION(BlueprintPure, Category = "CW|Stealth")
	bool IsBehindActor(const AActor* TargetActor) const;

	/** 获取单写者仿真器指针 */
	UWorldSimulation* ResolveWorldSimulation() const;

private:
	/** 周期性更新准星当前聚焦的目标 */
	void UpdateFocusedTargets();
};

// ==========================================
// 向后兼容类型别名 (Deprecated Aliases)
// ==========================================
using UAIWorldInteractionComponent = UCWInteractionComponent;