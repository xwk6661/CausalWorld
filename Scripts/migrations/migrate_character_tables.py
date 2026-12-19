#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""migrate_character_tables.py —— Phase 1 批次 C1：生成NPC 视觉档案表与手势库表。

产出：
    /Game/Data/Characters/DT_NPCVisualProfiles   （FCWNPCVisualProfileRow，行名 = VisualArchetype）
    /Game/Data/Characters/DA_NPCVisualProfiles
    /Game/Data/Characters/DT_Gestures            （FCWGestureRow，关键词+优先级复刻旧 if/else 链）
    /Game/Data/Characters/DA_GestureLibrary

数据真源：本文件内联的 GESTURES / PROFILES（与改造前 C++ 逐条对应，由 verify 脚本复核）。
"""
import json
import pathlib
import unreal

DIR = "/Game/Data/Characters"
RESULT = "E:/llmUsage/TheCovertWeb/Saved/phase1_char_tables.txt"

MANNY = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"
GEST = "/Game/Combat/Animations/Gestures"

# 与改造前 PlayGesture 的 if/else 链一一对应（顺序 = 判定顺序）
GESTURES = [
    ("Talk",        "Anim.Gesture.Talk",        ["talk"],                              "%s/MM_Talking.MM_Talking" % GEST,                 False),
    ("NodYes",      "Anim.Gesture.Nod",         ["nod", "agree", "yes"],                "%s/MM_Head_Nod_Yes.MM_Head_Nod_Yes" % GEST,       False),
    ("Dismiss",     "Anim.Gesture.Dismiss",     ["dismiss", "reject", "refuse"],        "%s/MM_Dismissing_Gesture.MM_Dismissing_Gesture" % GEST, False),
    ("Point",       "Anim.Gesture.Point",       ["point", "gate", "pass"],              "%s/MM_Pointing_Gesture.MM_Pointing_Gesture" % GEST, False),
    ("Pain",        "Anim.Gesture.Pain",        ["pain", "panic", "scared", "threaten"], "%s/MM_Pain_Gesture.MM_Pain_Gesture" % GEST,      False),
    ("Bow",         "Anim.Gesture.Bow",         ["bow", "formal"],                      "%s/MM_Quick_Formal_Bow.MM_Quick_Formal_Bow" % GEST, False),
    ("Work",        "Anim.Gesture.Work",        ["work", "device", "brew", "craft"],    "%s/MM_Working_On_Device.MM_Working_On_Device" % GEST, True),
    ("Kneel",       "Anim.Gesture.Kneel",       ["kneel", "inspect", "examine"],        "%s/MM_Kneeling_Inspecting.MM_Kneeling_Inspecting" % GEST, True),
    ("Pray",        "Anim.Gesture.Pray",        ["pray"],                               "%s/MM_Praying.MM_Praying" % GEST,                 True),
    ("Think",       "Anim.Gesture.Think",       ["think", "study"],                     "%s/MM_Thinking.MM_Thinking" % GEST,               False),
    ("Look",        "Anim.Gesture.Look",        ["look", "search"],                     "%s/MM_Looking_Around.MM_Looking_Around" % GEST,   False),
    ("Argue",       "Anim.Gesture.Argue",       ["argu", "warn"],                       "%s/MM_Standing_Arguing.MM_Standing_Arguing" % GEST, False),
    ("Place",       "Anim.Gesture.Place",       ["place", "tend", "warm"],              "%s/MM_Tender_Placement.MM_Tender_Placement" % GEST, True),
    ("Default",     "Anim.Gesture.Default",     [],                                     "%s/MM_Talking.MM_Talking" % GEST,                 False),
]

PROFILES = [
    ("Default",      MANNY, "通用人形（改造前构造函数唯一硬编码网格）"),
    ("HumanoidManny", MANNY, "标准 Manny 骨架（玩家同源）"),
]

lines = []


def log(msg):
    lines.append(str(msg))
    unreal.log("[P1-CHAR] " + str(msg))


def make_table(name, row_struct_path, rows_json):
    json_path = "E:/llmUsage/TheCovertWeb/Saved/%s.json" % name
    pathlib.Path(json_path).write_text(json.dumps(rows_json, ensure_ascii=False, indent=1), encoding="utf-8")

    asset_path = "%s/%s" % (DIR, name)
    if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
        unreal.EditorAssetLibrary.delete_asset(asset_path)

    row_struct = unreal.load_object(None, row_struct_path)
    factory = unreal.DataTableFactory()
    factory.set_editor_property("struct", row_struct)
    table = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, DIR, unreal.DataTable, factory)
    if not table:
        raise RuntimeError("建表失败: %s" % asset_path)
    if not unreal.DataTableFunctionLibrary.fill_data_table_from_json_file(table, json_path):
        raise RuntimeError("JSON 导入失败: %s" % asset_path)
    unreal.EditorAssetLibrary.save_loaded_asset(table, only_if_is_dirty=False)
    log("数据表：%s（%d 行）" % (asset_path, len(rows_json)))
    return table


def make_da(name, da_class, table):
    path = "%s/%s" % (DIR, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        da = unreal.EditorAssetLibrary.load_asset(path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", da_class)
        da = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, DIR, da_class, factory)
    if not da:
        raise RuntimeError("建 DA 失败: %s" % path)
    for prop in ("gesture_table", "profile_table"):
        if prop in dir(da):
            da.set_editor_property(prop, table)
    unreal.EditorAssetLibrary.save_loaded_asset(da, only_if_is_dirty=False)
    log("注册表：%s" % path)
    return da


def main():
    profile_rows = [{
        "Name": name,
        "SkeletalMesh": mesh,
        "bUseSkeletalMesh": True,
        "Notes": notes,
    } for name, mesh, notes in PROFILES]
    profile_table = make_table("DT_NPCVisualProfiles", "/Script/TheCovertWeb.CWNPCVisualProfileRow", profile_rows)
    make_da("DA_NPCVisualProfiles", unreal.CWNPCVisualProfileDataAsset, profile_table)

    gesture_rows = [{
        "Name": row[0],
        "GestureTag": row[1],
        "MatchKeywords": row[2],
        "Priority": (idx + 1) * 10,
        "Anim": row[3],
        "bFullBodyByDefault": row[4],
    } for idx, row in enumerate(GESTURES)]
    gesture_table = make_table("DT_Gestures", "/Script/TheCovertWeb.CWGestureRow", gesture_rows)
    make_da("DA_GestureLibrary", unreal.CWGestureLibraryDataAsset, gesture_table)

    log("完成：NPC 档案 %d 行 / 手势 %d 行" % (len(profile_rows), len(gesture_rows)))


try:
    main()
except Exception as exc:  # noqa: BLE001
    log("失败：%s" % exc)
finally:
    with open(RESULT, "w", encoding="utf-8") as fh:
        fh.write("\n".join(lines) + "\n")
