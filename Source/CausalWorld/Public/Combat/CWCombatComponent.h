// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CWCombatTypes.h"
#include "CWCombatComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCombatStateChanged, ECWCombatActionState, OldState, ECWCombatActionState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnStaminaChanged, float, CurrentStamina, float, MaxStamina);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPoiseChanged, float, CurrentPoise, float, MaxPoise);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPrecisionHitLanded, const FCWPrecisionHitResult&, HitResult);

class UCWWeaponDataAsset;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWeaponEquippedSignature, UCWWeaponDataAsset*, WeaponData);

/**
 * 类魂高扩展性战斗组件 (Souls-like Combat Component)
 * 职责：精力与韧性管理、动作状态机、连招步进、输入缓冲、精准打击处理与受创卡肉反馈
 */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class CAUSALWORLD_API UCWCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCWCombatComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// -------------------------------------------------------------------------
	// 状态机与委托
	// -------------------------------------------------------------------------
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|State")
	ECWCombatActionState CurrentCombatState = ECWCombatActionState::Idle;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnCombatStateChanged OnCombatStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnStaminaChanged OnStaminaChanged;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnPoiseChanged OnPoiseChanged;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnPrecisionHitLanded OnPrecisionHitLanded;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnWeaponEquippedSignature OnWeaponEquipped;

	UFUNCTION(BlueprintCallable, Category = "Combat|State")
	void SetCombatState(ECWCombatActionState NewState);

	UFUNCTION(BlueprintPure, Category = "Combat|State")
	bool CanPerformAttack() const;

	UFUNCTION(BlueprintPure, Category = "Combat|State")
	bool CanPerformDodge() const;

	UFUNCTION(BlueprintPure, Category = "Combat|State")
	bool CanBlock() const;

	UFUNCTION(BlueprintPure, Category = "Combat|State")
	bool CanParry() const;

	// -------------------------------------------------------------------------
	// 手感调优：连招取消窗口 / 攻速缩放 / 位移控制 (Combat Feel Tuning)
	// -------------------------------------------------------------------------
	/**
	 * @brief 连招取消窗口比例（0~1）
	 *
	 * 当前招式播放进度超过该比例后，允许立即取消后摇接续下一段轻击（而非等动作播完）。
	 * 数值越小越"跟手"，但过小会变成无脑连点。
	 * 注意：内部会以"判定窗口 (40%) + 5%"作为下限兜底，避免取消掉尚未结算的伤害。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Feel")
	float ComboCancelRatio = 0.45f;

	/**
	 * @brief 全局攻速倍率（叠加在招式数据自带的 AttackSpeedMultiplier 之上）
	 *
	 * 官方 Manny 徒手招式原始单段时长约 1.0s、终结技 1.67s，作为连招手感明显偏慢；
	 * 1.3 ~ 1.5 可让三段连招紧凑跟手，同时保持动作可读性。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Feel")
	float GlobalAttackSpeedScale = 1.35f;

	/**
	 * @brief 起手前冲速度（cm/s，0 = 完全原地站桩出招）
	 *
	 * 仅在"动画根运动被关闭"时由代码补一个瞬时冲量；保持 0 可获得绝对零滑步的出招手感。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Feel")
	float AttackLungeSpeed = 0.0f;

	/**
	 * @brief 终结技（第三段飞踢）原地起跳初速（cm/s，0 = 不起跳）
	 *
	 * 关闭动画根运动后，飞踢的腾空位移需要由代码补偿，否则角色会"贴地踢腿"。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Feel")
	float FinisherHopVelocity = 320.0f;

	/**
	 * @brief 获取当前正在播放的攻击蒙太奇进度 (0~1)；未处于攻击播放时返回 1.0
	 *
	 * 用于连招取消窗口判定与运行期手感诊断。
	 */
	UFUNCTION(BlueprintPure, Category = "Combat|Feel")
	float GetActiveAttackProgress() const;

	/** @brief 是否正在播放攻击蒙太奇 */
	UFUNCTION(BlueprintPure, Category = "Combat|Feel")
	bool IsAttackMontagePlaying() const;

	// -------------------------------------------------------------------------
	// 战斗碰撞与判定可视化调试
	// -------------------------------------------------------------------------
	/** @brief 是否开启当前角色武器攻击节点与受击碰撞箱的可视化调试 */
	bool bShowCombatDebug = false;

	/** @brief 全局静态开关（供快捷键统一切换） */
	static bool bGlobalCombatDebugEnabled;

	static void ToggleGlobalCombatDebug();
	static bool IsGlobalCombatDebugEnabled();
	bool IsCombatDebugVisualsEnabled() const { return bGlobalCombatDebugEnabled || bShowCombatDebug; }

	/** @brief 绘制武器节点与附近敌人受击盒的实时可视化 */
	void DrawCombatDebugVisuals();

	/** @brief 获取当前攻击动作快照数据 */
	const FCWAttackData& GetPendingAttackData() const { return PendingAttackData; }

	// -------------------------------------------------------------------------
	// 核心数值：精力 (Stamina)
	// -------------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Stamina")
	float MaxStamina = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Stamina")
	float CurrentStamina = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Stamina")
	float StaminaRegenRate = 35.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Stamina")
	float StaminaRegenDelay = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Stamina")
	float DodgeStaminaCost = 22.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Stamina")
	float ParryStaminaCost = 15.0f;

	UFUNCTION(BlueprintCallable, Category = "Combat|Stamina")
	bool ConsumeStamina(float Amount);

	UFUNCTION(BlueprintPure, Category = "Combat|Stamina")
	bool HasEnoughStamina(float Amount) const { return CurrentStamina >= Amount; }

	// -------------------------------------------------------------------------
	// 核心数值：架势条 / 韧性 (Poise & Posture)
	// -------------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Poise")
	float MaxPoise = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Poise")
	float CurrentPoise = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Poise")
	float PoiseRegenRate = 22.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Poise")
	float PoiseRegenDelay = 3.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Poise")
	float PoiseBrokenDuration = 3.2f;

	UFUNCTION(BlueprintCallable, Category = "Combat|Poise")
	void ApplyPoiseDamage(float PoiseDamage, AActor* Attacker);

	UFUNCTION(BlueprintCallable, Category = "Combat|Poise")
	void ResetPoise();

	// -------------------------------------------------------------------------
	// 动作输入与缓冲池 (Input Buffering)
	// -------------------------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "Combat|Action")
	bool RequestLightAttack();

	UFUNCTION(BlueprintCallable, Category = "Combat|Action")
	bool RequestHeavyAttack();

	UFUNCTION(BlueprintCallable, Category = "Combat|Action")
	bool RequestDodge(const FVector& Direction);

	UFUNCTION(BlueprintCallable, Category = "Combat|Action")
	void RequestBlock(bool bEnable);

	UFUNCTION(BlueprintCallable, Category = "Combat|Action")
	bool RequestParry();

	UFUNCTION(BlueprintCallable, Category = "Combat|Action")
	bool RequestRiposte(AActor* Target);

	/** 触发武器专属黑魂3式战技 (Weapon Art) */
	UFUNCTION(BlueprintCallable, Category = "Combat|Action")
	bool RequestWeaponArt();

	/** 动态装备/切换武器数据资产 (解耦动作表、数值与网格体) */
	UFUNCTION(BlueprintCallable, Category = "Combat|Weapon")
	bool EquipWeapon(UCWWeaponDataAsset* NewWeapon);

	UFUNCTION(BlueprintPure, Category = "Combat|Weapon")
	UCWWeaponDataAsset* GetCurrentWeapon() const { return CurrentWeapon; }

	/** 打开连招输入接纳窗口 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Window")
	void OpenComboWindow();

	/** 关闭连招接纳窗口 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Window")
	void CloseComboWindow();

	/** 结束一次挥砍或翻滚恢复 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Action")
	void EndCurrentCombatAction();

	// -------------------------------------------------------------------------
	// 物理骨骼真实打击仲裁与卡肉顿帧 (Precision Hit Authority & Hit Stop)
	// -------------------------------------------------------------------------
	/** 由 AnimNotifyState 扫掠碰撞检测触发，执行物理精准打击裁定 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Hit")
	void ProcessPrecisionHit(const FHitResult& SweepHit, const FVector& SwingDirection, float Damage, float PoiseDamage);

	/** 触发微小全局卡肉顿帧 (0.05~0.12s) 赋予打击肉感 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Feel")
	void TriggerHitStop(float Duration = 0.08f, float TimeDilation = 0.05f);

	/** 触发武器砍到坚固盾牌或墙体时的反弹 (弹刀) */
	UFUNCTION(BlueprintCallable, Category = "Combat|Feel")
	void TriggerDeflection(const FVector& ImpactPoint, const FVector& ImpactNormal);

	// -------------------------------------------------------------------------
	// 配置表与连招定义
	// -------------------------------------------------------------------------
	// -------------------------------------------------------------------------
	// 解耦武器数据资产 (Decoupled Weapon Data Assets)
	// -------------------------------------------------------------------------
	/** 默认初始装备的武器数据资产 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Weapon")
	TObjectPtr<UCWWeaponDataAsset> DefaultWeapon;

	/** 当前正在生效的武器数据资产 (SSOT 武器源) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Weapon")
	TObjectPtr<UCWWeaponDataAsset> CurrentWeapon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Config")
	TArray<FCWAttackData> LightAttackCombo;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Config")
	FCWAttackData HeavyAttack;

	/** 翻滚闪避动作蒙太奇 (Dodge Roll Montage) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Config")
	TObjectPtr<UAnimMontage> DodgeMontage;

	/** 招架/弹反动作蒙太奇（可选，未配置时使用纯时间窗口） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Config")
	TObjectPtr<UAnimMontage> ParryMontage;

	/** 招架蒙太奇使用的 Section 名（为空则从头播放） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Config")
	FName ParrySectionName = NAME_None;

	/** 招架蒙太奇播放速率 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Config")
	float ParryPlayRate = 1.4f;

	/** 格挡姿态蒙太奇（可选，进入格挡时定位到 BlockPoseTime 并暂停保持架势） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Config")
	TObjectPtr<UAnimMontage> BlockMontage;

	/** 格挡蒙太奇使用的 Section 名 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Config")
	FName BlockSectionName = NAME_None;

	/** 格挡姿态定格时间点（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Config")
	float BlockPoseTime = 0.2f;

	/** 弹反有效判定窗口时长（秒），窗口外仅保持架势 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Config")
	float ParryWindowDuration = 0.25f;

	/** 未受击时招架架势自动收招时长（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Config")
	float ParryRecoveryTime = 0.45f;

	/** 普通受创硬直恢复时长（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Config")
	float StaggerRecoveryTime = 0.45f;

	/** 处决动作完成后双方恢复时长（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Config")
	float RiposteRecoveryTime = 1.1f;

	/** 翻滚闪避基础动画序列 (若无蒙太奇可直接指定 MM_Dash 等序列) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Config")
	TObjectPtr<UAnimSequenceBase> DodgeAnimSequence;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Config")
	FCWAttackData DodgeAttack;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Config")
	FCWAttackData RiposteAttack;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Combo")
	int32 CurrentComboIndex = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Window")
	bool bIsComboWindowOpen = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Window")
	bool bIsParryWindowOpen = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Window")
	bool bIsIFrameActive = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Window")
	bool bIsHyperArmorActive = false;

private:
	float StaminaDelayTimer = 0.0f;
	float PoiseDelayTimer = 0.0f;
	float PoiseBrokenTimer = 0.0f;

	// 输入缓冲池记录
	ECWAttackType BufferedAttack = ECWAttackType::None;
	float BufferTimer = 0.0f;
	const float MaxBufferTime = 0.45f;

	// 卡肉定时器句柄
	FTimerHandle HitStopTimerHandle;

	/** 记录上一次被命中的受创实体弱指针，便于快速恢复受创实体的局部时间膨胀 */
	TWeakObjectPtr<AActor> LastHitVictimActor = nullptr;
	FTimerHandle CombatActionEndTimerHandle;
	FTimerHandle ComboWindowTimerHandle;
	FTimerHandle DodgeTimerHandle;
	FTimerHandle IFrameTimerHandle;
	FTimerHandle ParryWindowTimerHandle;
	FTimerHandle ParryRecoveryTimerHandle;
	FTimerHandle StaggerRecoveryTimerHandle;
	FTimerHandle RiposteRecoveryTimerHandle;
	FTimerHandle FallbackHitTimerHandle;
	FTimerHandle FallbackRecoveryTimerHandle;
	void RestoreTimeDilation();

	/** 当前攻击的运行时数据快照（供无 AnimNotify 蒙太奇的原生判定回退使用） */
	FCWAttackData PendingAttackData;

	/** 处决目标弱引用（用于处决结束后恢复双方状态） */
	TWeakObjectPtr<AActor> RiposteTarget;

	/** 状态自动恢复（招架/硬直/处决/判定回退） */
	void RecoverFromParry();
	void RecoverFromStagger();
	void RecoverFromRiposte();
	void RecoverFromActiveDamage();

	/** 停止格挡/招架姿态蒙太奇 */
	void StopBlockMontage();
	void StopParryMontage();

	/** 无 CWWeaponTrace AnimNotify 时的原生刀锋扫掠判定回退 */
	bool MontageHasWeaponTraceNotify(const UAnimMontage* Montage) const;
	void ExecuteFallbackHitWindow();
	void PerformNativeWeaponSweep(float Damage, float PoiseDamage);

	/** 统一受创结算：单写者账本 + 实体生命/AI 反馈 */
	void CommitDamage(AActor* Victim, AActor* Attacker, float Damage, float PoiseDamage);

	// 连招超时自动重置
	float ComboResetTimer = 0.0f;
	const float MaxComboResetDelay = 1.25f;

	// 当前攻击蒙太奇追踪（用于连招取消窗口与进度诊断）
	TWeakObjectPtr<UAnimMontage> ActiveAttackMontage;
	FName ActiveAttackSectionName = NAME_None;
	float ActiveSectionStartTime = 0.0f;
	float ActiveSectionLength = 0.0f;

	bool ExecuteAttack(const FCWAttackData& AttackData);
};
