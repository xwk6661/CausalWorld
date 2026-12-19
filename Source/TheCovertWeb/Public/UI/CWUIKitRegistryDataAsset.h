// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "CWUIKitRegistryDataAsset.generated.h"

/**
 * @struct FCWUIKitAliasRow
 * @brief 业务语义 → 2D 素材 ID 的别名行（方案 §3.2 L2「DT_UIKitAssets」的语义映射表）
 *
 * 取代 `CWUIKitMap.h` 中按派系 ID、单字徽章、中文标题/区域子串硬编码 asset id 的写法：
 * 新增任意内容包（新派系 / 新区域 / 新文书）只需在数据表里加行，**0 行 C++ 改动**。
 *
 * Domain 取值约定：
 *   Faction            —— 派系标签 → 阵营纹章
 *   FactionBadgeChar   —— 旧单字徽章（执/商/教/帮）→ 阵营纹章
 *   Emotion            —— ECWEmotion 枚举名 → 情绪图标
 *   ParchmentItem      —— 物品 ID → 可读文书羊皮纸底图（精确匹配）
 *   ParchmentTitle     —— 文书标题关键词 → 羊皮纸底图（子串匹配，按 Priority 升序）
 *   Landmark           —— 存档地标区域名/区域 ID 关键词 → 地标徽章（子串匹配，按 Priority 升序）
 */
USTRUCT(BlueprintType)
struct FCWUIKitAliasRow : public FTableRowBase
{
	GENERATED_BODY()

	/** @brief 语义域（见上方约定） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UIKit")
	FName Domain;

	/** @brief 原始键：精确匹配时为目标 ID / 枚举名；关键词匹配时为子串 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UIKit")
	FName Key;

	/** @brief 命中后返回的素材 ID（须登记在 CWUIKitTable / DT_UIKitAssets） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UIKit")
	FName AssetId;

	/** @brief 关键词匹配优先级（数值小的先匹配；精确匹配域忽略此字段） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UIKit")
	int32 Priority = 0;
};

/**
 * @class UCWUIKitRegistryDataAsset
 * @brief UI 素材语义注册表（L2 数据层）
 *
 * 只负责"业务语义 → 素材 ID"的翻译，不负责纹理加载（加载仍由 UCWUIKitSubsystem 懒加载 + 缓存）。
 * 配置入口：Project Settings -> Game -> TheCovertWeb -> UIKitRegistry。
 *
 * 缺省行为：注册表缺失 / 表为空 / 未命中 → 返回调用方传入的 Fallback，
 * 保证"干净检出未导入素材时游戏仍可玩"的既有红线。
 */
UCLASS(BlueprintType)
class THECOVERTWEB_API UCWUIKitRegistryDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** @brief 语义别名表（DT_UIKitAliases，行结构 FCWUIKitAliasRow） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UIKit")
	TSoftObjectPtr<UDataTable> AliasTable;

	/** @brief 素材登记表（DT_UIKitAssets，Phase B2：显式纹理软引用与九宫格边距；留空则沿用生成常量表） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UIKit")
	TSoftObjectPtr<UDataTable> AssetTable;

	/** @brief 精确匹配：Domain + Key → AssetId；未命中返回 NAME_None */
	FName ResolveAlias(FName Domain, FName Key) const;

	/** @brief 关键词匹配：按 Priority 升序（同优先级按行名）做子串命中；未命中返回 NAME_None */
	FName ResolveKeyword(FName Domain, const FString& Text) const;

	/** @brief 别名表是否可用（诊断用） */
	bool IsAliasTableReady() const;

	/** @brief 已登记的别名行数（诊断用） */
	int32 GetAliasRowCount() const;

private:
	const UDataTable* GetAliasTable() const;

	/** @brief 别名表缓存（懒加载，const 方法内通过 const_cast 写入） */
	UPROPERTY(Transient)
	TObjectPtr<UDataTable> CachedAliasTable = nullptr;
};
