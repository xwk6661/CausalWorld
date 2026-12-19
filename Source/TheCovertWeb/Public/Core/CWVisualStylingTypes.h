// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Core/CWProjectSettings.h"
#include "CWVisualStylingTypes.generated.h"

class UStaticMesh;

/**
 * @struct FCWVisualPartSpec
 * @brief 单个白盒部件的装配规格（方案 §3.2 L2「多部件附加列表」）
 *
 * 完全取代 `CWInteractableVisualLibrary::ApplyVisualStyling` 与 `CWItemActor::ApplyStyle` 中
 * 逐部件写死的 `SetStaticMesh / SetRelativeLocation / SetRelativeRotation / SetRelativeScale3D / SetMaterial`。
 *
 * 取值真源：`Scripts/data/visual_specs.json`（由 `extract_visual_specs.py` 从改造前 C++ 机械抽取，
 * 保证 0 视觉漂移），再经 `migrate_visual_tables.py` 生成为 DataTable 行。
 *
 * 正式美术接入：填 `MeshOverride`（真实静态网格）即可，无需改代码；留空则按 `Shape` 走白盒回退几何。
 */
USTRUCT(BlueprintType)
struct FCWVisualPartSpec
{
	GENERATED_BODY()

	/** @brief 部件槽位：Body / LidOrRoof / LeftPost / RightPost / TrimOrLock / DetailPlacard / GateDoor / Sub1~Sub3 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	FName PartSlot;

	/** @brief 是否写入网格（对应旧代码"该部件设置了 SetStaticMesh"） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	bool bApplyMesh = false;

	/** @brief 白盒回退几何（未配置 MeshOverride 时使用，按 UCWProjectSettings::ResolveWhiteboxMesh 解析） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	ECWWhiteboxShape Shape = ECWWhiteboxShape::Cube;

	/** @brief 正式静态网格（优先于 Shape；留空表示仍走白盒） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	TSoftObjectPtr<UStaticMesh> MeshOverride;

	/** @brief 是否写入可见性（false = 保留组件当前状态，对应旧代码"隐藏部件只调 SetVisibility"之外的场景） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	bool bApplyVisibility = false;

	/** @brief 目标可见性（仅 bApplyVisibility 为 true 时生效） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	bool bVisible = true;

	/** @brief 是否写入相对位移（根组件上等于传送 Actor，必须严格按旧代码是否调用过 SetRelativeLocation 来置位） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	bool bApplyLocation = false;

	/** @brief 是否写入相对旋转 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	bool bApplyRotation = false;

	/** @brief 是否写入缩放 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	bool bApplyScale = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	FVector Scale = FVector::OneVector;

	/** @brief 是否使用世界缩放（道具主体历史上用 SetWorldScale3D） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	bool bWorldScale = false;

	/** @brief 是否套用材质（隐藏部件通常无需） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	bool bApplyMaterial = true;

	/** @brief 基础色 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	FLinearColor Color = FLinearColor::White;

	/** @brief 是否启用"赃物替换色"（仅道具通用兜底分支使用） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	bool bHasStolenColor = false;

	/** @brief 赃物状态下的替换色 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	FLinearColor StolenColor = FLinearColor::Red;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	float Roughness = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	float Metallic = 0.0f;
};

/**
 * @struct FCWInteractableVisualRow
 * @brief 交互物外观行（行名 = ECWInteractableType 枚举名，如 Chest / NoticeBoard / Gate）
 */
USTRUCT(BlueprintType)
struct FCWInteractableVisualRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TArray<FCWVisualPartSpec> Parts;
};

/**
 * @struct FCWItemVisualRow
 * @brief 道具外观行（行名 = 视觉档案 ID；MatchKeywords 命中物品 ID 子串即选用该档案）
 */
USTRUCT(BlueprintType)
struct FCWItemVisualRow : public FTableRowBase
{
	GENERATED_BODY()

	/** @brief 关键词列表：物品 ID 包含任一关键词即命中（空列表表示通用兜底档案） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TArray<FString> MatchKeywords;

	/** @brief 匹配优先级（数值小的先判定，复刻旧 if/else 链顺序） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	int32 Priority = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TArray<FCWVisualPartSpec> Parts;
};
