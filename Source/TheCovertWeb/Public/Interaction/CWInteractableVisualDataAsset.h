// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "Core/CWVisualStylingTypes.h"
#include "CWInteractableVisualDataAsset.generated.h"

/**
 * @class UCWInteractableVisualDataAsset
 * @brief 交互物外观注册表（L2 数据层）
 *
 * 以 `ECWInteractableType` 枚举名为行键，配置每个交互物的多部件白盒/正式网格装配规格。
 * 取代 `UCWInteractableVisualLibrary::ApplyVisualStyling` 中 7 路 `switch` 与 49 个部件的硬编码数值。
 *
 * 缺失行为：注册表缺失 / 表为空 / 未命中该类型 → 返回 nullptr，调用方走极简通用占位（body cube），
 * 保证"未导入资产也能玩"的既有红线。
 */
UCLASS(BlueprintType)
class THECOVERTWEB_API UCWInteractableVisualDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** @brief 交互物外观表（行结构 FCWInteractableVisualRow，行名 = 枚举名） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TSoftObjectPtr<UDataTable> VisualTable;

	/** @brief 按交互物类型取外观行；未命中返回 nullptr */
	const FCWInteractableVisualRow* FindRow(FName TypeName) const;

	/** @brief 外观表是否可用（诊断用） */
	bool IsTableReady() const;

	/** @brief 已登记类型数（诊断用） */
	int32 GetRowCount() const;

private:
	const UDataTable* GetTable() const;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> CachedTable = nullptr;
};
