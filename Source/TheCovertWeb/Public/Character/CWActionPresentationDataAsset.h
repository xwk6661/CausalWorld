// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "CWActionPresentationDataAsset.generated.h"

/**
 * @struct FCWActionPresentationRow
 * @brief 动作语义演出映射行（DT_ActionPresentations）
 *
 * 将逻辑层的 PresentationTag（如 Pres.Social.WhisperDeal）与具体骨骼动画、
 * 停步距离、朝向对齐和无头回归兜底时长完全解耦。
 * 支持按 NPC 的 Trait / VisualArchetype 覆写差异化演出。
 */
USTRUCT(BlueprintType)
struct THECOVERTWEB_API FCWActionPresentationRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 语义演出标签（由 DT_CognitiveActions.PresentationTag 传入） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	FName PresentationTag = NAME_None;

	/** 可选性格或视觉原型过滤（如 Trait.Coward；NAME_None 表示通用默认行） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	FName ArchetypeOrTraitFilter = NAME_None;

	/** 复杂多阶段动作蒙太奇（支持 Intro -> Loop -> Outro_Accept / Outro_Reject） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimMontage> StagingMontage;

	/** 未配置 Montage 时的轻量回退手势序列 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimSequence> FallbackSequence;

	/** 是否优先走 UpperBody 分层插槽（不打断下半身移动） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	bool bUseUpperBodySlot = false;

	/** 到位演出的期望停步距离（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spatial")
	float PreferredDistance = 135.0f;

	/** 到位后是否强制转向目标 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spatial")
	bool bFaceTarget = true;

	/** 无头测试（-nullrhi）或未配置动画时的确定性兜底时长（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing")
	float FallbackDuration = 1.5f;
};

/**
 * @class UCWActionPresentationDataAsset
 * @brief L2 语义演出库（DA_ActionPresentations -> DT_ActionPresentations）
 */
UCLASS(BlueprintType)
class THECOVERTWEB_API UCWActionPresentationDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	TSoftObjectPtr<UDataTable> PresentationTable;

	/**
	 * 三级回退查找：
	 * 1) 精确匹配 (PresentationTag + 任一 NPC RoleTag/Trait/VisualArchetype)
	 * 2) 回退匹配 (PresentationTag + NAME_None 默认行)
	 * 3) 未命中返回 false（调用方回落至现有 DT_Gestures）
	 */
	bool FindPresentation(
		FName PresentationTag,
		const TArray<FName>& NPCTraitsOrArchetypes,
		FCWActionPresentationRow& OutRow) const;

	/** 静态解析入口（自动通过 UCWProjectSettings 解析） */
	static bool ResolvePresentation(
		FName PresentationTag,
		const TArray<FName>& NPCTraitsOrArchetypes,
		FCWActionPresentationRow& OutRow);

private:
	const UDataTable* GetTable() const;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> CachedTable = nullptr;
};
