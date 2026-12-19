// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Core/CWGameplayTypes.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CWUIKitProbeLibrary.generated.h"

/**
 * @class UCWUIKitProbeLibrary
 * @brief UI 语义映射探针（编辑器专用，用于 Phase 1 数据化改造的等价性验收）
 *
 * 提供与原 `CWUIKitMap.h` 硬编码逻辑**逐一对应**的查询入口，让迁移脚本/CI 可以在
 * 编辑器 Python 中直接对照"旧逻辑期望值 vs 新注册表返回值"，无需截图即可证明零回归。
 *
 * 也便于后续美术在细节面板里快速确认某个派系/文书/地标最终会取到哪张素材。
 */
UCLASS()
class THECOVERTWEBEDITOR_API UCWUIKitProbeLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** @brief 注册表是否就绪（ini 已配 DA_UIKitRegistry 且别名表已加载） */
	UFUNCTION(BlueprintCallable, Category = "CW|Probe|UI")
	static bool IsUIKitRegistryReady();

	/** @brief 别名表行数 */
	UFUNCTION(BlueprintCallable, Category = "CW|Probe|UI")
	static int32 GetAliasRowCount();

	/** @brief 精确别名查询（Domain + Key） */
	UFUNCTION(BlueprintCallable, Category = "CW|Probe|UI")
	static FName ProbeAlias(const FString& Domain, FName Key);

	UFUNCTION(BlueprintCallable, Category = "CW|Probe|UI")
	static FName ProbeCrestForFaction(FName FactionId);

	UFUNCTION(BlueprintCallable, Category = "CW|Probe|UI")
	static FName ProbeCrestForBadgeChar(const FString& BadgeChar);

	UFUNCTION(BlueprintCallable, Category = "CW|Probe|UI")
	static FName ProbeEmotionIcon(ECWEmotion Emotion);

	UFUNCTION(BlueprintCallable, Category = "CW|Probe|UI")
	static FName ProbeParchmentForItem(FName ItemId);

	UFUNCTION(BlueprintCallable, Category = "CW|Probe|UI")
	static FName ProbeParchmentForTitle(const FString& Title);

	UFUNCTION(BlueprintCallable, Category = "CW|Probe|UI")
	static FName ProbeLandmarkBadge(const FString& ZoneNameOrId);

	UFUNCTION(BlueprintCallable, Category = "CW|Probe|UI")
	static FName ProbeAttributeIcon(const FString& AttrKey);

	UFUNCTION(BlueprintCallable, Category = "CW|Probe|UI")
	static FName ProbeSkillIcon(const FString& SkillKey);

	UFUNCTION(BlueprintCallable, Category = "CW|Probe|UI")
	static FName ProbeVitalIcon(const FString& VitalKey);
};
