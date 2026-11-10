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
	const float MaxBufferTime = 0.28f;

	// 卡肉定时器句柄
	FTimerHandle HitStopTimerHandle;
	FTimerHandle CombatActionEndTimerHandle;
	FTimerHandle ComboWindowTimerHandle;
	FTimerHandle DodgeTimerHandle;
	FTimerHandle IFrameTimerHandle;
	void RestoreTimeDilation();

	// 连招超时自动重置
	float ComboResetTimer = 0.0f;
	const float MaxComboResetDelay = 0.9f;

	void ExecuteAttack(const FCWAttackData& AttackData);
};
