#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""verify_uikit_registry.py —— UI 语义映射等价性验收（旧硬编码逻辑 vs 新数据表）。

用法（无头执行，需先跑 migrate_uikit_registry.py）：
    UnrealEditor-Cmd.exe <Project>.uproject -run=pythonscript ^
        -script="<Project>/Scripts/audit/verify_uikit_registry.py" -unattended -nullrhi -nosplash

原理：脚本内保留改造前 `CWUIKitMap.h` 的**原始硬编码逻辑**作为期望值，
逐条与 `UCWUIKitProbeLibrary`（走 ini → DA_UIKitRegistry → DT_UIKitAliases → C++ 查询）
的运行时返回值比对。全部一致 ⇒ 数据化改造零语义回归（无需截图）。

结果写入 Saved/phase1_uikit_verify.txt；有不一致时进程内打印明细。
"""
import unreal

OUT = "E:/llmUsage/TheCovertWeb/Saved/phase1_uikit_verify.txt"
lines = []


def log(msg):
    lines.append(str(msg))


# ---------------------------------------------------------------- 旧逻辑复刻
def old_crest(fid):
    if fid in ("Faction.Lordship", "Faction.Guard"):
        return "UI_Fac_Lordship"
    if fid in ("Faction.Caravan", "Faction.Merchant"):
        return "UI_Fac_Caravan"
    if fid in ("Faction.Herbalist", "Faction.Clergy"):
        return "UI_Fac_Herbalist"
    if fid in ("Faction.RiverGuild", "Faction.Outlaw"):
        return "UI_Fac_RiverGuild"
    return "UI_Fac_Neutral"


def old_badge(ch):
    return {"执": "UI_Fac_Lordship", "商": "UI_Fac_Caravan",
            "教": "UI_Fac_Herbalist", "帮": "UI_Fac_RiverGuild"}.get(ch, "UI_Fac_Neutral")


def old_emotion(name):
    m = {"Rage": "UI_Emo_Rage", "Alert": "UI_Emo_Alert", "Suspicious": "UI_Emo_Suspicious",
         "Panic": "UI_Emo_Panic", "Greed": "UI_Emo_Greed", "Fearful": "UI_Emo_Fearful",
         "Cooperative": "UI_Emo_Cooperative", "Defensive": "UI_Emo_Suspicious",
         "Hostile": "UI_Emo_Rage", "Calm": "UI_Emo_Calm"}
    return m.get(name, "UI_Emo_Calm")


def old_parch_item(iid):
    m = {"Item_CaravanLedger": "Doc_CaravanLedger", "Item_DockBribeNote": "Doc_DockBribeNote",
         "Item_CaravanManifest": "Doc_CaravanManifest", "Item_TradeCharter": "Doc_BoardDecree",
         "Item_TaxSealCopy": "Doc_BoardDecree"}
    return m.get(iid, "Doc_BoardDecree")


def old_parch_title(t):
    if "暗账" in t or "账册" in t:
        return "Doc_CaravanLedger"
    if "密信" in t or "行贿" in t:
        return "Doc_DockBribeNote"
    if "货单" in t:
        return "Doc_CaravanManifest"
    return "Doc_BoardDecree"


def old_landmark(s):
    if "哨卡" in s or "LordCheckpoint" in s:
        return "UI_Save_LordCheckpoint"
    if "营地" in s or "CaravanCamp" in s:
        return "UI_Save_CaravanCamp"
    if "药" in s or "Herbalist" in s:
        return "UI_Save_HerbalistShed"
    if "码头" in s or "Dock" in s:
        return "UI_Save_RiverDock"
    if "驿集" in s or "Market" in s:
        return "UI_Save_CrossroadMarket"
    return "UI_Save_SouthFerry"


def old_attr(k):
    return {"S": "UI_Attr_Strength", "P": "UI_Attr_Perception", "E": "UI_Attr_Endurance",
            "C": "UI_Attr_Charisma", "I": "UI_Attr_Intelligence", "A": "UI_Attr_Agility",
            "L": "UI_Attr_Luck"}.get(k, "")


def old_skill(k):
    return {"Speech": "UI_Skill_Speech", "Barter": "UI_Skill_Barter", "Sneak": "UI_Skill_Sneak",
            "Lockpick": "UI_Skill_Lockpick", "Sleight": "UI_Skill_Sleight",
            "Melee": "UI_Skill_Melee", "Observation": "UI_Skill_Observation"}.get(k, "")


def old_vital(k):
    return {"HP": "UI_Vital_HP", "AP": "UI_Vital_AP", "Stamina": "UI_Vital_Stamina",
            "Poise": "UI_Vital_Poise", "Carry": "UI_Vital_Carry"}.get(k, "")


# ---------------------------------------------------------------- 运行时探针
P = unreal.CWUIKitProbeLibrary


def name_of(value):
    text = str(value)
    return "" if text == "None" else text


def main():
    log("IsUIKitRegistryReady = %s" % P.is_ui_kit_registry_ready())
    log("AliasRowCount        = %d" % P.get_alias_row_count())

    cases = []

    for fid in ("Faction.Lordship", "Faction.Guard", "Faction.Caravan", "Faction.Merchant",
                "Faction.Herbalist", "Faction.Clergy", "Faction.RiverGuild", "Faction.Outlaw",
                "Faction.Unknown", "Faction.Guard.Exiled"):
        cases.append(("crest", fid, old_crest(fid)))

    for ch in ("执", "商", "教", "帮", "民", "?"):
        cases.append(("badge", ch, old_badge(ch)))

    for emo in ("Calm", "Suspicious", "Alert", "Panic", "Greed", "Rage",
                "Cooperative", "Defensive", "Fearful", "Hostile"):
        cases.append(("emotion", emo, old_emotion(emo)))

    for iid in ("Item_CaravanLedger", "Item_DockBribeNote", "Item_CaravanManifest",
                "Item_TradeCharter", "Item_TaxSealCopy", "Item_UnknownThing"):
        cases.append(("parchment_item", iid, old_parch_item(iid)))

    for title in ("商队暗账", "货物账册", "码头密信", "行贿记录", "黑河货单", "北门防卫军戒严通告"):
        cases.append(("parchment_title", title, old_parch_title(title)))

    for zone in ("北门哨卡 · 城镇动向", "LordCheckpoint", "河岸营地", "CaravanCamp",
                 "草药棚", "HerbalistShed", "河湾码头", "RiverDock", "西驿集", "CrossroadMarket",
                 "SouthFerry"):
        cases.append(("landmark", zone, old_landmark(zone)))

    for key in ("S", "P", "E", "C", "I", "A", "L"):
        cases.append(("attribute", key, old_attr(key)))
    for key in ("Speech", "Barter", "Sneak", "Lockpick", "Sleight", "Melee", "Observation"):
        cases.append(("skill", key, old_skill(key)))
    for key in ("HP", "AP", "Stamina", "Poise", "Carry"):
        cases.append(("vital", key, old_vital(key)))

    # 情绪枚举：找 python 侧枚举类型
    emotion_enum = getattr(unreal, "CWEmotion", None)
    if emotion_enum is None:
        for attr in dir(unreal):
            if attr.endswith("Emotion"):
                emotion_enum = getattr(unreal, attr)
                log("情绪枚举类型 = %s" % attr)
                break

    mismatches = []
    checked = 0
    for kind, arg, expected in cases:
        try:
            if kind == "crest":
                got = name_of(P.probe_crest_for_faction(unreal.Name(arg)))
            elif kind == "badge":
                got = name_of(P.probe_crest_for_badge_char(arg))
            elif kind == "emotion":
                if emotion_enum is None:
                    continue
                enum_value = getattr(emotion_enum, arg.upper(), None)
                if enum_value is None:
                    continue
                got = name_of(P.probe_emotion_icon(enum_value))
            elif kind == "parchment_item":
                got = name_of(P.probe_parchment_for_item(unreal.Name(arg)))
            elif kind == "parchment_title":
                got = name_of(P.probe_parchment_for_title(arg))
            elif kind == "landmark":
                got = name_of(P.probe_landmark_badge(arg))
            elif kind == "attribute":
                got = name_of(P.probe_attribute_icon(arg))
            elif kind == "skill":
                got = name_of(P.probe_skill_icon(arg))
            elif kind == "vital":
                got = name_of(P.probe_vital_icon(arg))
            else:
                continue
        except Exception as exc:  # noqa: BLE001
            mismatches.append("[EXC] %-16s %-28s %s" % (kind, arg, exc))
            continue

        checked += 1
        if got != expected:
            mismatches.append("[MISMATCH] %-16s %-28s expected=%s got=%s" % (kind, arg, expected, got))

    log("检查用例数 = %d" % checked)
    log("不一致数   = %d" % len(mismatches))
    for m in mismatches:
        log(m)
    log("结论 = %s" % ("PASS" if not mismatches and checked > 0 else "FAIL"))


try:
    main()
except Exception as exc:  # noqa: BLE001
    log("[FATAL] %s" % exc)
finally:
    with open(OUT, "w", encoding="utf-8") as fh:
        fh.write("\n".join(lines) + "\n")
