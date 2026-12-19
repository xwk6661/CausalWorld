// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimSequence.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "CWGestureLibraryDataAsset.generated.h"

/**
 * @struct FCWGestureRow
 * @brief 手势行：关键词/标签 → 动画序列 + 槽位策略（方案 §5.1「UCWGestureLibraryDataAsset」）
 *
 * 取代 `ACWNPCCharacter::PlayGesture` 中 14 路 `if / else if (NameStr.Contains(...))` 硬编码路径。
 * 迁移阶段保留"关键词子串匹配"语义（`MatchKeywords` + `Priority` 复刻旧判定顺序），
 * Phase 2 接入 `UCWGestureComponent` 后改为按 `GestureTag` 精确查询，关键词仅作兼容层。
 */
USTRUCT(BlueprintType)
struct FCWGestureRow : public FTableRowBase
{
	GENERATED_BODY()

	/** @brief 语义标签（Phase 2 精确查询用，如 Anim.Gesture.Talk） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gesture")
	FName GestureTag;

	/** @brief 兼容层关键词（小写子串，任一命中即选中该行；空表示兜底行） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gesture")
	TArray<FString> MatchKeywords;

	/** @brief 判定优先级（数值小的先匹配，复刻旧 if/else 链顺序） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gesture")
	int32 Priority = 0;

	/** @brief 目标动画序列 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gesture")
	TSoftObjectPtr<UAnimSequence> Anim;

	/** @brief 该动作是否强制走全身 DefaultSlot（旧代码的 bDefaultFullBody） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gesture")
	bool bFullBodyByDefault = false;
};

/**
 * @class UCWGestureLibraryDataAsset
 * @brief 手势库（L2 数据层）
 */
UCLASS(BlueprintType)
class THECOVERTWEB_API UCWGestureLibraryDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gesture")
	TSoftObjectPtr<UDataTable> GestureTable;

	/** @brief 按旧式手势名（已转小写）解析；未命中回落兜底行；都没有则 nullptr */
	const FCWGestureRow* FindForLegacyName(const FString& LowerName) const;

	/** @brief 按语义标签精确解析（Phase 2 使用）；未命中返回 nullptr */
	const FCWGestureRow* FindByTag(FName Tag) const;

	bool IsTableReady() const;
	int32 GetRowCount() const;

private:
	const UDataTable* GetTable() const;
	TArray<FCWGestureRow*> LoadRowsOrdered() const;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> CachedTable = nullptr;
};
