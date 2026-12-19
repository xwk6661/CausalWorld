// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "CWNPCVisualProfileDataAsset.generated.h"

class USkeletalMesh;

/**
 * @struct FCWNPCVisualProfileRow
 * @brief NPC 视觉档案行（行名 = VisualArchetype，如 HumanoidManny / MilitiaLeather）
 *
 * 方案 §3.2 L2「UCWNPCVisualProfileDataAsset」：把构造函数里写死的骨骼网格从代码搬到数据，
 * 支持按原型批量换皮（同一原型的所有 NPC 只改一行表）。
 */
USTRUCT(BlueprintType)
struct FCWNPCVisualProfileRow : public FTableRowBase
{
	GENERATED_BODY()

	/** @brief 骨骼网格（留空则走白盒圆柱占位） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TSoftObjectPtr<USkeletalMesh> SkeletalMesh;

	/** @brief 是否使用骨骼网格（false = 强制白盒占位，便于对照调试） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	bool bUseSkeletalMesh = true;

	/** @brief 归档说明（不影响运行） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	FString Notes;
};

/**
 * @class UCWNPCVisualProfileDataAsset
 * @brief NPC 视觉档案注册表（L2 数据层）
 */
UCLASS(BlueprintType)
class THECOVERTWEB_API UCWNPCVisualProfileDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TSoftObjectPtr<UDataTable> ProfileTable;

	/** @brief 按原型取档案；未命中回落 `Default` 行；都没有返回 nullptr */
	const FCWNPCVisualProfileRow* FindProfile(FName Archetype) const;

	bool IsTableReady() const;
	int32 GetRowCount() const;

private:
	const UDataTable* GetTable() const;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> CachedTable = nullptr;
};
