// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "AI/CWAIPackageTypes.h"
#include "CWAIController.generated.h"

class ACWNPCCharacter;
class UCWNPCAIDataAsset;
class UBehaviorTreeComponent;
class UBlackboardComponent;

/**
 * @class ACWAIController
 * @brief 因果世界通用 NPC AI 控制器 (Elder Scrolls Style AI Controller)
 *
 * 核心架构特色：
 * 1. 行为包优先级抢占调度 (AI Package Priority Stack):
 *    支持高优先级行为包（交涉对话 200 > 战斗/逃跑 100/80 > 侦察 50 > 寒暄注视 30 > 常态日常 10）
 *    对低优先级日常包进行无缝抢占，并在高阶事件结束后优雅退回原常态作息。
 * 2. 空间感知与动态反馈:
 *    感知玩家进入注视半径并转身瞩目；近距寒暄播报；察觉潜行声响/可疑异动转入探查；
 *    目击犯罪或遭受攻击根据胆量特质（Brave vs Craven）决策近战迎击或惊恐逃亡。
 * 3. 策划数据解耦:
 *    既支持直接读取 UCWNPCAIDataAsset 数据资产驱动，也支持关卡设计人员在实例细节面板
 *    InlineAIPackages 自定义覆盖，无需改动任何 C++ 代码。
 * 4. 双模运行能力:
 *    具备原生 UE5 行为树 (BehaviorTree & Blackboard) 接口，同时内置全确定性 C++ 步进回退机制，
 *    在无图形界面的自动化回归测试 (-nullrhi -aiwbench) 下 100% 稳定运行。
 */
UCLASS()
class CAUSALWORLD_API ACWAIController : public AAIController
{
	GENERATED_BODY()

public:
	ACWAIController();

	// ==========================================
	// 组件与数据配置
	// ==========================================

	/** @brief 行为树组件实例 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|AI")
	TObjectPtr<UBehaviorTreeComponent> BehaviorTreeComponent;

	/** @brief 黑板组件实例 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|AI")
	TObjectPtr<UBlackboardComponent> BlackboardComponent;

	/** @brief 当前 NPC 绑定的 AI 配置数据资产（若有） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|AI")
	TObjectPtr<UCWNPCAIDataAsset> AIDataAsset;

	// ==========================================
	// 行为包堆栈与状态机
	// ==========================================

	/** @brief 注册的所有可用行为包列表 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|AI|Packages")
	TArray<FCWAIPackage> RegisteredPackages;

	/** @brief 当前正在执行的行为包 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|AI|Packages")
	FCWAIPackage CurrentPackage;

	/** @brief 当前是否有活跃行为包 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|AI|Packages")
	bool bHasActivePackage = false;

	/** @brief 当前巡逻路点索引 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|AI|Patrol")
	int32 CurrentWaypointIndex = 0;

	/** @brief 巡逻往返方向 (1=递增, -1=递减，PingPong 模式专用) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|AI|Patrol")
	int32 PatrolDirection = 1;

	/** @brief 当前移动目标世界坐标 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|AI|Locomotion")
	FVector CurrentDestination = FVector::ZeroVector;

	/** @brief 当前是否正在到站驻留等待中 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|AI|Timing")
	bool bIsDwelling = false;

	/** @brief 当前到站驻留计时器（秒） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|AI|Timing")
	float CurrentDwellTimer = 0.0f;

	/** @brief 本次驻留设定的总时长（秒） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|AI|Timing")
	float CurrentDwellDuration = 0.0f;

	// ==========================================
	// 感知与警觉状态
	// ==========================================

	/** @brief 当前警觉层级 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|AI|Alert")
	ECWAlertLevel AlertLevel = ECWAlertLevel::Normal;

	/** @brief 可疑探查的目标世界坐标 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|AI|Alert")
	FVector SuspiciousInvestigationLocation = FVector::ZeroVector;

	/** @brief 探查停留倒计时（秒） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|AI|Alert")
	float InvestigationTimer = 0.0f;

	/** @brief 寒暄问候冷却计时器（秒） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|AI|Perception")
	float GreetingCooldownTimer = 0.0f;

	/** @brief 锁定的威胁或攻击者 Actor */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|AI|Combat")
	TWeakObjectPtr<AActor> ThreatActor;

	/** @brief 最近一次触发播报的台词 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|AI|Dialogue")
	FText LastEmittedBark;

	// ==========================================
	// 生命周期与核心方法
	// ==========================================

	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void Tick(float DeltaTime) override;

	/**
	 * @brief 注册/更新行为包列表
	 * @param InPackages 行为包数组
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|AI")
	void RegisterPackages(const TArray<FCWAIPackage>& InPackages);

	/**
	 * @brief 评估并抢占行为包堆栈 (Package Priority Evaluator)
	 * 根据当前环境标签、生命值、警觉层级选择优先级最高且满足前置条件的 Package
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|AI")
	void EvaluateActivePackage();

	/**
	 * @brief 驱动当前行为包位移与逻辑步进
	 */
	void ExecuteCurrentPackage(float DeltaTime);

	/**
	 * @brief 步进空间感知与玩家动态反馈
	 */
	void TickPerceptionFeedback(float DeltaTime);

	/**
	 * @brief 进阶到下一个巡逻路点 (依据 Loop / PingPong / Random)
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|AI|Patrol")
	void AdvancePatrolWaypoint();

	/**
	 * @brief 在漫步半径内选取下一个随机漫步目标点
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|AI|Wander")
	void PickNextWanderDestination();

	/**
	 * @brief 触发播报对白台词 (Bark)
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|AI|Dialogue")
	void EmitBark(const FText& BarkText);

	// ==========================================
	// 动态感知与因果事件触发器
	// ==========================================

	/**
	 * @brief 触发起疑声响探查 (如潜行暴露、踩碎陶罐、可疑动静)
	 * @param SuspiciousLocation 声源世界坐标
	 * @param OptionalBark 可选起疑台词
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|AI|Alert")
	void TriggerSuspiciousInvestigation(const FVector& SuspiciousLocation, const FText& OptionalBark = FText::GetEmpty());

	/**
	 * @brief 触发敌对战斗迎击 (守卫/勇敢 NPC 目击罪行或遭受攻击)
	 * @param InAttacker 攻击者或罪犯 Actor
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|AI|Alert")
	void TriggerHostileCombat(AActor* InAttacker);

	/**
	 * @brief 触发恐慌逃窜 (胆怯 NPC 遭遇威胁或目睹暴行)
	 * @param InThreatActor 威胁源 Actor
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|AI|Alert")
	void TriggerFlee(AActor* InThreatActor);

	/**
	 * @brief 玩家开启对话通知
	 * @param DialoguePartner 玩家 Actor
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|AI|Dialogue")
	void NotifyDialogueStarted(AActor* DialoguePartner);

	/**
	 * @brief 对话结束关闭通知
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|AI|Dialogue")
	void NotifyDialogueEnded();

	/**
	 * @brief 设定警觉层级
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|AI|Alert")
	void SetAlertLevel(ECWAlertLevel NewLevel);

	/** @brief 获取当前警觉层级 */
	UFUNCTION(BlueprintPure, Category = "CW|AI|Alert")
	ECWAlertLevel GetAlertLevel() const { return AlertLevel; }

	/** @brief 获取当前生效的行为包类型 */
	UFUNCTION(BlueprintPure, Category = "CW|AI|Packages")
	ECWAIPackageType GetCurrentPackageType() const { return CurrentPackage.PackageType; }

	/** @brief 获取当前生效的行为包详情 */
	UFUNCTION(BlueprintPure, Category = "CW|AI|Packages")
	const FCWAIPackage& GetCurrentPackage() const { return CurrentPackage; }

	/** @brief 是否有活跃的行为包 */
	UFUNCTION(BlueprintPure, Category = "CW|AI|Packages")
	bool HasActivePackage() const { return bHasActivePackage; }

	/** @brief 获取最近一次播报台词 */
	UFUNCTION(BlueprintPure, Category = "CW|AI|Dialogue")
	FText GetLastEmittedBark() const { return LastEmittedBark; }

	/** @brief 获取被控制的 NPC 角色 */
	UFUNCTION(BlueprintPure, Category = "CW|AI")
	ACWNPCCharacter* GetControlledNPC() const;

private:
	/** @brief 当前对话交互对象 */
	TWeakObjectPtr<AActor> CurrentDialoguePartner;

	/** @brief 上一次评估时的警觉层级，用于捕捉状态跳变 */
	ECWAlertLevel PreviousAlertLevel = ECWAlertLevel::Normal;
};
