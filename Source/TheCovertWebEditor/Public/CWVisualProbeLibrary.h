// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Core/CWVisualStylingTypes.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CWVisualProbeLibrary.generated.h"

/**
 * @class UCWVisualProbeLibrary
 * @brief 交互物/道具外观数据化验收探针（编辑器专用）
 *
 * 走完整链路 `UCWProjectSettings -> DA_InteractableVisuals/DA_ItemVisuals -> DT_*` 返回部件规格，
 * 供 `Scripts/verify_visual_tables.py` 与美术同事在无截图条件下核对"数据表 = 改造前代码数值"。
 */
UCLASS()
class THECOVERTWEBEDITOR_API UCWVisualProbeLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "CW|Probe|Visual")
	static bool IsInteractableVisualReady();

	UFUNCTION(BlueprintCallable, Category = "CW|Probe|Visual")
	static bool IsItemVisualReady();

	UFUNCTION(BlueprintCallable, Category = "CW|Probe|Visual")
	static int32 GetInteractableRowCount();

	UFUNCTION(BlueprintCallable, Category = "CW|Probe|Visual")
	static int32 GetItemRowCount();

	/** @brief 按交互物类型名（Chest/NoticeBoard/...）取部件规格；未命中返回空数组 */
	UFUNCTION(BlueprintCallable, Category = "CW|Probe|Visual")
	static TArray<FCWVisualPartSpec> GetInteractableParts(const FString& TypeName);

	/** @brief 按视觉档案 ID（Candlestick/Dagger/Axe/Permit/Default）取部件规格 */
	UFUNCTION(BlueprintCallable, Category = "CW|Probe|Visual")
	static TArray<FCWVisualPartSpec> GetItemParts(const FString& ProfileName);

	/** @brief 按物品 ID 做关键词解析，返回命中的视觉档案 ID（空串表示未命中且无兜底） */
	UFUNCTION(BlueprintCallable, Category = "CW|Probe|Visual")
	static FString ResolveItemProfileName(const FString& ItemId);
};
