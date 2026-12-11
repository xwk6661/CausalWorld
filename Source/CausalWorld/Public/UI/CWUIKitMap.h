// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Core/CWGameplayTypes.h"

/**
 * @brief 业务概念 → 2D 素材 ID 的映射层
 *
 * 素材 ID 由切图脚本统一命名（见 ArtSource/UI/BlackRiver/_CATALOG.md），
 * 这里只做"内容包实体 ID / 枚举 / 中文区域名 → 素材 ID"的翻译，
 * 不让 HUD 各 Overlay 里散落字符串拼接。
 */
namespace CWUIKitMap
{
	/** @brief 派系 ID（Faction.Lordship / Faction.Caravan / ...）→ 纹章 */
	inline FName CrestForFaction(FName FactionId)
	{
		if (FactionId == FName(TEXT("Faction.Lordship")) || FactionId == FName(TEXT("Faction.Guard")))
		{
			return FName(TEXT("UI_Fac_Lordship"));
		}
		if (FactionId == FName(TEXT("Faction.Caravan")) || FactionId == FName(TEXT("Faction.Merchant")))
		{
			return FName(TEXT("UI_Fac_Caravan"));
		}
		if (FactionId == FName(TEXT("Faction.Herbalist")) || FactionId == FName(TEXT("Faction.Clergy")))
		{
			return FName(TEXT("UI_Fac_Herbalist"));
		}
		if (FactionId == FName(TEXT("Faction.RiverGuild")) || FactionId == FName(TEXT("Faction.Outlaw")))
		{
			return FName(TEXT("UI_Fac_RiverGuild"));
		}
		return FName(TEXT("UI_Fac_Neutral"));
	}

	/** @brief 旧单字徽章（执/商/教/帮/民）→ 纹章，用于"按 RoleTags 判定"的旧路径 */
	inline FName CrestForBadgeChar(const FString& BadgeChar)
	{
		if (BadgeChar == TEXT("执")) { return FName(TEXT("UI_Fac_Lordship")); }
		if (BadgeChar == TEXT("商")) { return FName(TEXT("UI_Fac_Caravan")); }
		if (BadgeChar == TEXT("教")) { return FName(TEXT("UI_Fac_Herbalist")); }
		if (BadgeChar == TEXT("帮")) { return FName(TEXT("UI_Fac_RiverGuild")); }
		return FName(TEXT("UI_Fac_Neutral"));
	}

	/** @brief 场景实体（尸体/容器/壁炉）徽章 → 中立行旅徽章 */
	inline FName CrestForInteractable() { return FName(TEXT("UI_Fac_Neutral")); }

	/** @brief NPCID → 对话/档案头像 */
	inline FName PortraitForNPC(FName NPCID)
	{
		return NPCID.IsNone() ? NAME_None : FName(*FString::Printf(TEXT("Portrait_%s"), *NPCID.ToString()));
	}

	/** @brief 主角头像 */
	inline FName PortraitForPlayer() { return FName(TEXT("Portrait_Player")); }

	/** @brief 物品 ID → 背包图标（物品 ID 已自带 Item_ 前缀） */
	inline FName ItemIcon(FName ItemID)
	{
		return ItemID.IsNone() ? FName(TEXT("UI_Icon_EmptyPouch")) : ItemID;
	}

	/** @brief 情绪枚举 → 情绪图标（Defensive/Hostile 复用最接近的已有 8 态） */
	inline FName EmotionIcon(ECWEmotion Emotion)
	{
		switch (Emotion)
		{
		case ECWEmotion::Rage:        return FName(TEXT("UI_Emo_Rage"));
		case ECWEmotion::Alert:       return FName(TEXT("UI_Emo_Alert"));
		case ECWEmotion::Suspicious:  return FName(TEXT("UI_Emo_Suspicious"));
		case ECWEmotion::Panic:       return FName(TEXT("UI_Emo_Panic"));
		case ECWEmotion::Greed:       return FName(TEXT("UI_Emo_Greed"));
		case ECWEmotion::Fearful:     return FName(TEXT("UI_Emo_Fearful"));
		case ECWEmotion::Cooperative: return FName(TEXT("UI_Emo_Cooperative"));
		case ECWEmotion::Defensive:   return FName(TEXT("UI_Emo_Suspicious"));
		case ECWEmotion::Hostile:     return FName(TEXT("UI_Emo_Rage"));
		default:                      return FName(TEXT("UI_Emo_Calm"));
		}
	}

	/** @brief 任务 ID（Q1_TradeDispute …）→ 任务徽记 */
	inline FName QuestIcon(FName QuestID)
	{
		return QuestID.IsNone() ? NAME_None : FName(*FString::Printf(TEXT("UI_Quest_%s"), *QuestID.ToString()));
	}

	/** @brief 可读文书所属物品 → 羊皮纸底图 */
	inline FName ParchmentForItem(FName ItemID)
	{
		if (ItemID == FName(TEXT("Item_CaravanLedger")))  { return FName(TEXT("Doc_CaravanLedger")); }
		if (ItemID == FName(TEXT("Item_DockBribeNote")))  { return FName(TEXT("Doc_DockBribeNote")); }
		if (ItemID == FName(TEXT("Item_CaravanManifest"))) { return FName(TEXT("Doc_CaravanManifest")); }
		if (ItemID == FName(TEXT("Item_TradeCharter")) || ItemID == FName(TEXT("Item_TaxSealCopy")))
		{
			return FName(TEXT("Doc_BoardDecree"));
		}
		return FName(TEXT("Doc_BoardDecree"));
	}

	/** @brief 文书标题 → 羊皮纸底图（阅读器只有标题可用时按关键词判定） */
	inline FName ParchmentForTitle(const FString& Title)
	{
		if (Title.Contains(TEXT("暗账")) || Title.Contains(TEXT("账册"))) { return FName(TEXT("Doc_CaravanLedger")); }
		if (Title.Contains(TEXT("密信")) || Title.Contains(TEXT("行贿"))) { return FName(TEXT("Doc_DockBribeNote")); }
		if (Title.Contains(TEXT("货单"))) { return FName(TEXT("Doc_CaravanManifest")); }
		return FName(TEXT("Doc_BoardDecree"));
	}

	/** @brief 通用告示/通知底图（告示牌、非物品文书） */
	inline FName ParchmentForNotice() { return FName(TEXT("Doc_BoardDecree")); }

	/** @brief 罗盘 POI ID → POI 图标（内容包 POIID 与素材 ID 同构） */
	inline FName POIIcon(FName POIID) { return POIID; }

	/** @brief 存档地标中文区域名 / 区域 ID → 地标徽章 */
	inline FName LandmarkBadge(const FString& ZoneNameOrID)
	{
		if (ZoneNameOrID.Contains(TEXT("哨卡")) || ZoneNameOrID.Contains(TEXT("LordCheckpoint")))
		{
			return FName(TEXT("UI_Save_LordCheckpoint"));
		}
		if (ZoneNameOrID.Contains(TEXT("营地")) || ZoneNameOrID.Contains(TEXT("CaravanCamp")))
		{
			return FName(TEXT("UI_Save_CaravanCamp"));
		}
		if (ZoneNameOrID.Contains(TEXT("药")) || ZoneNameOrID.Contains(TEXT("Herbalist")))
		{
			return FName(TEXT("UI_Save_HerbalistShed"));
		}
		if (ZoneNameOrID.Contains(TEXT("码头")) || ZoneNameOrID.Contains(TEXT("Dock")))
		{
			return FName(TEXT("UI_Save_RiverDock"));
		}
		if (ZoneNameOrID.Contains(TEXT("驿集")) || ZoneNameOrID.Contains(TEXT("Market")))
		{
			return FName(TEXT("UI_Save_CrossroadMarket"));
		}
		return FName(TEXT("UI_Save_SouthFerry"));
	}

	/** @brief SPECIAL 属性键（S/P/E/C/I/A/L）→ 属性图标 */
	inline FName AttributeIcon(TCHAR Key)
	{
		switch (Key)
		{
		case 'S': return FName(TEXT("UI_Attr_Strength"));
		case 'P': return FName(TEXT("UI_Attr_Perception"));
		case 'E': return FName(TEXT("UI_Attr_Endurance"));
		case 'C': return FName(TEXT("UI_Attr_Charisma"));
		case 'I': return FName(TEXT("UI_Attr_Intelligence"));
		case 'A': return FName(TEXT("UI_Attr_Agility"));
		case 'L': return FName(TEXT("UI_Attr_Luck"));
		default:  return NAME_None;
		}
	}

	/** @brief 技能键 → 技能图标 */
	inline FName SkillIcon(const FString& SkillKey)
	{
		if (SkillKey == TEXT("Speech"))      { return FName(TEXT("UI_Skill_Speech")); }
		if (SkillKey == TEXT("Barter"))      { return FName(TEXT("UI_Skill_Barter")); }
		if (SkillKey == TEXT("Sneak"))       { return FName(TEXT("UI_Skill_Sneak")); }
		if (SkillKey == TEXT("Lockpick"))    { return FName(TEXT("UI_Skill_Lockpick")); }
		if (SkillKey == TEXT("Sleight"))     { return FName(TEXT("UI_Skill_Sleight")); }
		if (SkillKey == TEXT("Melee"))       { return FName(TEXT("UI_Skill_Melee")); }
		if (SkillKey == TEXT("Observation")) { return FName(TEXT("UI_Skill_Observation")); }
		return NAME_None;
	}

	/** @brief 生存计量条标签键 → 图标 */
	inline FName VitalIcon(const FString& VitalKey)
	{
		if (VitalKey == TEXT("HP"))      { return FName(TEXT("UI_Vital_HP")); }
		if (VitalKey == TEXT("AP"))      { return FName(TEXT("UI_Vital_AP")); }
		if (VitalKey == TEXT("Stamina")) { return FName(TEXT("UI_Vital_Stamina")); }
		if (VitalKey == TEXT("Poise"))   { return FName(TEXT("UI_Vital_Poise")); }
		if (VitalKey == TEXT("Carry"))   { return FName(TEXT("UI_Vital_Carry")); }
		return NAME_None;
	}
}
