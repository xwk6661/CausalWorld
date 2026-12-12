// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "CWProjectSettings.generated.h"

class APawn;
class AHUD;
class UDataAsset;
class UStringTable;

/**
 * @class UCWProjectSettings
 * @brief L1 全局项目配置层（Project Settings -> Game -> CausalWorld）
 *
 * 设计目标（对应《CausalWorld 项目架构审计与工程化改造实施方案》§3.2 L1）：
 *   1. 成为 Runtime 业务代码唯一的"默认类 / 默认资产"入口，杜绝 ConstructorHelpers 与
 *      `/Game/`、`/Engine/` 硬编码路径散落在构造函数中；
 *   2. 全部资产引用使用软引用（TSoftClassPtr / TSoftObjectPtr），支持编辑器下拉选择、
 *      跨设备兼容下发与按需同步解析，不参与 CDO 构造期同步加载；
 *   3. 配置持久化到 Config/DefaultGame.ini 的 `[/Script/CausalWorld.CWProjectSettings]` 段，
 *      替换默认资产 **0 行 C++ 改动、0 次重编译**。
 *
 * 约定：C++ 默认值一律为空（nullptr），实际资产路径只写在 ini / 编辑器面板中。
 * 任何消费方都必须写成 `Settings->ResolveXxx(原生兜底类)` 的空指针安全形式。
 */
UCLASS(config = Game, defaultconfig, BlueprintType, meta = (DisplayName = "CausalWorld"))
class CAUSALWORLD_API UCWProjectSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UCWProjectSettings();

	/** @brief 全局唯一访问器（返回 CDO，永不返回空指针） */
	static const UCWProjectSettings* Get();

	/** @brief 便捷访问器（可写，仅限编辑器工具/编辑器面板使用） */
	static UCWProjectSettings* GetMutable();

	virtual FName GetCategoryName() const override;
	virtual FName GetSectionName() const override;

	// ------------------------------------------------------------------
	// 核心框架类（P0 已接入 ACWGameModeBase）
	// ------------------------------------------------------------------

	/** @brief 默认玩家 Pawn 蓝图类（建议 BP_CWCharacter）；未配置或加载失败时回退原生 ACWCharacter */
	UPROPERTY(config, EditAnywhere, Category = "Core|Classes", meta = (AllowedClasses = "/Script/Engine.Pawn"))
	TSoftClassPtr<APawn> DefaultPawnClass;

	/** @brief 默认 HUD 蓝图类（建议 BP_CWHUD）；未配置或加载失败时回退原生 ACWHUD */
	UPROPERTY(config, EditAnywhere, Category = "Core|Classes", meta = (AllowedClasses = "/Script/Engine.HUD"))
	TSoftClassPtr<AHUD> DefaultHUDClass;

	// ------------------------------------------------------------------
	// L2 数据资产层（Phase 1 落地，当前仅注册槽位，消费方以空指针安全兜底）
	// ------------------------------------------------------------------

	/** @brief 交互物视觉注册表（Phase 1：UCWInteractableVisualDataAsset / DT_InteractableVisuals） */
	UPROPERTY(config, EditAnywhere, Category = "Data|Visuals")
	TSoftObjectPtr<UDataAsset> InteractableVisualRegistry;

	/** @brief 道具视觉注册表（Phase 1：UCWItemVisualDataAsset / DT_ItemVisuals） */
	UPROPERTY(config, EditAnywhere, Category = "Data|Visuals")
	TSoftObjectPtr<UDataAsset> ItemVisualRegistry;

	/** @brief NPC 视觉档案表（Phase 1：UCWNPCVisualProfileDataAsset） */
	UPROPERTY(config, EditAnywhere, Category = "Data|Visuals")
	TSoftObjectPtr<UDataAsset> NPCVisualProfileRegistry;

	/** @brief UIKit 资产注册表（Phase 1：DA_UIKitRegistry，取代 CWUIKitMap.h / CWUIKitTable.inl） */
	UPROPERTY(config, EditAnywhere, Category = "Data|UI")
	TSoftObjectPtr<UDataAsset> UIKitRegistry;

	/** @brief UI 主题数据资产（Phase 3：DA_CW_UITheme，取代 CWUITheme.h 静态常量） */
	UPROPERTY(config, EditAnywhere, Category = "Data|UI")
	TSoftObjectPtr<UDataAsset> UITheme;

	/** @brief 战斗数值配置（Phase 1：DA_CombatTuning，取代 CWCombatComponent 构造函数常量） */
	UPROPERTY(config, EditAnywhere, Category = "Data|Tuning")
	TSoftObjectPtr<UDataAsset> CombatTuning;

	/** @brief 移动与胶囊体配置（Phase 1：DA_LocomotionConfig） */
	UPROPERTY(config, EditAnywhere, Category = "Data|Tuning")
	TSoftObjectPtr<UDataAsset> LocomotionConfig;

	/** @brief 角色基础动作集（Phase 2：DA_CharacterAnimSet） */
	UPROPERTY(config, EditAnywhere, Category = "Data|Animation")
	TSoftObjectPtr<UDataAsset> CharacterAnimSet;

	/** @brief 手势库（Phase 2：DA_GestureLibrary） */
	UPROPERTY(config, EditAnywhere, Category = "Data|Animation")
	TSoftObjectPtr<UDataAsset> GestureLibrary;

	/** @brief 全局 UI 文案 StringTable（Phase 1：ST_CausalWorld_UI） */
	UPROPERTY(config, EditAnywhere, Category = "Data|Localization")
	TSoftObjectPtr<UStringTable> GlobalUIStringTable;

	/** @brief 全局系统提示 StringTable（Phase 1：ST_CausalWorld_System） */
	UPROPERTY(config, EditAnywhere, Category = "Data|Localization")
	TSoftObjectPtr<UStringTable> GlobalSystemStringTable;

	// ------------------------------------------------------------------
	// 灰度开关（回滚/对照验证用，默认关闭新路径）
	// ------------------------------------------------------------------

	/** @brief 编辑器启动时是否自动执行动画资产修复（原 ACWGameModeBase 内联行为，默认关闭，改由 CausalWorldEditor 显式命令触发） */
	UPROPERTY(config, EditAnywhere, Category = "Switches|Runtime")
	bool bEnableEditorAssetFixupsOnStartup = false;

	/** @brief UMG 界面灰度开关（Phase 3：0=沿用 Canvas HUD，1=使用 UMG 层级；逐面板验证后切换） */
	UPROPERTY(config, EditAnywhere, Category = "Switches|Runtime")
	bool bUseUMGUI = false;

	/** @brief Enhanced Input 灰度开关（Phase 4：0=旧式输入绑定，1=IMC/IA 资产驱动） */
	UPROPERTY(config, EditAnywhere, Category = "Switches|Runtime")
	bool bUseEnhancedInput = false;

	// ------------------------------------------------------------------
	// 空指针安全的解析入口（软引用 -> 硬引用，失败即回退原生类）
	// ------------------------------------------------------------------

	/** @brief 解析默认 Pawn 类；未配置/加载失败时返回 Fallback 并打 Warning */
	TSubclassOf<APawn> ResolveDefaultPawnClass(TSubclassOf<APawn> Fallback) const;

	/** @brief 解析默认 HUD 类；未配置/加载失败时返回 Fallback 并打 Warning */
	TSubclassOf<AHUD> ResolveDefaultHUDClass(TSubclassOf<AHUD> Fallback) const;

	/** @brief 同步解析任意数据资产槽位；空值返回 nullptr（不告警，允许功能未启用） */
	UDataAsset* ResolveDataAsset(const TSoftObjectPtr<UDataAsset>& Slot, const TCHAR* SlotName) const;
};
