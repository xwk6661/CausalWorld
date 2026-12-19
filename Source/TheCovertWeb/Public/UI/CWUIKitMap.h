// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Core/CWGameplayTypes.h"

/**
 * @brief 业务概念 → 2D 素材 ID 的映射层
 *
 * 素材 ID 由切图脚本统一命名（见 ArtSource/UI/BlackRiver/_CATALOG.md）。
 * Phase 1 批次 B 起，凡是"内容包相关"的映射（派系 / 徽章字 / 情绪 / 羊皮纸 / 地标 / 属性 / 技能 / 生存条）
 * 一律查 **UCWUIKitRegistryDataAsset::AliasTable**（`DT_UIKitAliases`），
 * 本命名空间只保留「枚举名 → 键字符串」这类结构性翻译与缺省兜底常量。
 *
 * 新增内容包（新派系 / 新区域 / 新文书）时：**只加数据表行，0 行 C++ 改动**。
 */
namespace CWUIKitMap
{
	// ---- 注册表查询（实现见 CWUIKitMap.cpp；注册表缺失或未命中返回 NAME_None） ----
	THECOVERTWEB_API FName ResolveAlias(const TCHAR* Domain, FName Key);
	THECOVERTWEB_API FName ResolveKeyword(const TCHAR* Domain, const FString& Text);

	/** @brief 先查表，未命中用 Fallback */
	inline FName ResolveAliasOr(const TCHAR* Domain, FName Key, FName Fallback)
	{
		const FName Id = ResolveAlias(Domain, Key);
		return Id.IsNone() ? Fallback : Id;
	}

	/** @brief 派系 ID（Faction.Lordship / Faction.Caravan / ...）→ 纹章 */
	inline FName CrestForFaction(FName FactionId)
	{
		return ResolveAliasOr(TEXT("Faction"), FactionId, FName(TEXT("UI_Fac_Neutral")));
	}

	/** @brief 旧单字徽章（执/商/教/帮/民）→ 纹章，用于"按 RoleTags 判定"的旧路径 */
	inline FName CrestForBadgeChar(const FString& BadgeChar)
	{
		return ResolveAliasOr(TEXT("FactionBadgeChar"), FName(*BadgeChar), FName(TEXT("UI_Fac_Neutral")));
	}

	/** @brief 场景实体（尸体/容器/壁炉）徽章 → 中立行旅徽章 */
	inline FName CrestForInteractable()
	{
		return ResolveAliasOr(TEXT("Faction"), FName(TEXT("Interactable")), FName(TEXT("UI_Fac_Neutral")));
	}

	/** @brief NPCID → 对话/档案头像（先查 Portrait 域，缺省走 Portrait_<NPCID> 命名约定） */
	inline FName PortraitForNPC(FName NPCID)
	{
		if (NPCID.IsNone())
		{
			return NAME_None;
		}
		const FName Alias = ResolveAlias(TEXT("Portrait"), NPCID);
		return Alias.IsNone() ? FName(*FString::Printf(TEXT("Portrait_%s"), *NPCID.ToString())) : Alias;
	}

	/** @brief 主角头像 */
	inline FName PortraitForPlayer()
	{
		return ResolveAliasOr(TEXT("Portrait"), FName(TEXT("Player")), FName(TEXT("Portrait_Player")));
	}

	/** @brief 物品 ID → 背包图标（物品 ID 已自带 Item_ 前缀） */
	inline FName ItemIcon(FName ItemID)
	{
		if (ItemID.IsNone())
		{
			return FName(TEXT("UI_Icon_EmptyPouch"));
		}
		const FName Alias = ResolveAlias(TEXT("ItemIcon"), ItemID);
		return Alias.IsNone() ? ItemID : Alias;
	}

	/** @brief 情绪枚举 → 情绪图标 */
	inline FName EmotionIcon(ECWEmotion Emotion)
	{
		FName Key;
		switch (Emotion)
		{
		case ECWEmotion::Rage:        Key = TEXT("Rage");        break;
		case ECWEmotion::Alert:       Key = TEXT("Alert");       break;
		case ECWEmotion::Suspicious:  Key = TEXT("Suspicious");  break;
		case ECWEmotion::Panic:       Key = TEXT("Panic");       break;
		case ECWEmotion::Greed:       Key = TEXT("Greed");       break;
		case ECWEmotion::Fearful:     Key = TEXT("Fearful");     break;
		case ECWEmotion::Cooperative: Key = TEXT("Cooperative"); break;
		case ECWEmotion::Defensive:   Key = TEXT("Defensive");   break;
		case ECWEmotion::Hostile:     Key = TEXT("Hostile");     break;
		default:                      Key = TEXT("Calm");        break;
		}
		return ResolveAliasOr(TEXT("Emotion"), Key, FName(TEXT("UI_Emo_Calm")));
	}

	/** @brief 任务 ID（Q1_TradeDispute …）→ 任务徽记（先查表，缺省走 UI_Quest_<ID> 命名约定） */
	inline FName QuestIcon(FName QuestID)
	{
		if (QuestID.IsNone())
		{
			return NAME_None;
		}
		const FName Alias = ResolveAlias(TEXT("Quest"), QuestID);
		return Alias.IsNone() ? FName(*FString::Printf(TEXT("UI_Quest_%s"), *QuestID.ToString())) : Alias;
	}

	/** @brief 可读文书所属物品 → 羊皮纸底图 */
	inline FName ParchmentForItem(FName ItemID)
	{
		return ResolveAliasOr(TEXT("ParchmentItem"), ItemID, FName(TEXT("Doc_BoardDecree")));
	}

	/** @brief 文书标题 → 羊皮纸底图（阅读器只有标题可用时按表中关键词顺序子串判定） */
	inline FName ParchmentForTitle(const FString& Title)
	{
		const FName Id = ResolveKeyword(TEXT("ParchmentTitle"), Title);
		return Id.IsNone() ? FName(TEXT("Doc_BoardDecree")) : Id;
	}

	/** @brief 通用告示/通知底图（告示牌、非物品文书） */
	inline FName ParchmentForNotice()
	{
		return ResolveAliasOr(TEXT("ParchmentNotice"), FName(TEXT("Default")), FName(TEXT("Doc_BoardDecree")));
	}

	/** @brief 罗盘 POI ID → POI 图标（内容包 POIID 与素材 ID 同构） */
	inline FName POIIcon(FName POIID) { return POIID; }

	/** @brief 存档地标中文区域名 / 区域 ID → 地标徽章 */
	inline FName LandmarkBadge(const FString& ZoneNameOrID)
	{
		const FName Id = ResolveKeyword(TEXT("Landmark"), ZoneNameOrID);
		return Id.IsNone() ? FName(TEXT("UI_Save_SouthFerry")) : Id;
	}

	/** @brief SPECIAL 属性键（S/P/E/C/I/A/L）→ 属性图标 */
	inline FName AttributeIcon(TCHAR Key)
	{
		FName AttrKey;
		switch (Key)
		{
		case 'S': AttrKey = TEXT("S"); break;
		case 'P': AttrKey = TEXT("P"); break;
		case 'E': AttrKey = TEXT("E"); break;
		case 'C': AttrKey = TEXT("C"); break;
		case 'I': AttrKey = TEXT("I"); break;
		case 'A': AttrKey = TEXT("A"); break;
		case 'L': AttrKey = TEXT("L"); break;
		default: return NAME_None;
		}
		return ResolveAlias(TEXT("Attribute"), AttrKey);
	}

	/** @brief 技能键 → 技能图标 */
	inline FName SkillIcon(const FString& SkillKey)
	{
		return ResolveAlias(TEXT("Skill"), FName(*SkillKey));
	}

	/** @brief 生存计量条标签键 → 图标 */
	inline FName VitalIcon(const FString& VitalKey)
	{
		return ResolveAlias(TEXT("Vital"), FName(*VitalKey));
	}
}
