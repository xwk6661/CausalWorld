#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""migrate_phase1_animsets.py —— Phase 1 批次 A：生成「角色基础动作集」数据资产。

用法（无头执行，需先编译出 TheCovertWeb 模块）：
    UnrealEditor-Cmd.exe <Project>.uproject -run=pythonscript ^
        -script="<Project>/Scripts/migrations/migrate_phase1_animsets.py" -unattended -nullrhi -nosplash

行为：
    1. 在 /Game/Data/Characters/ 创建或更新 DA_CW_MannequinAnimSet（UCWCharacterAnimSetDataAsset）；
    2. 填入与改造前 C++ 构造函数**逐字段等价**的资产引用（保证零视觉/手感回归）；
    3. 保存资产并打印结果；不修改 Config/DefaultGame.ini（ini 已手工登记该路径）。

幂等：重复执行只覆盖字段，不重建资产。
"""
import unreal

ASSET_DIR = "/Game/Data/Characters"
ASSET_NAME = "DA_CW_MannequinAnimSet"
ASSET_PATH = "%s/%s" % (ASSET_DIR, ASSET_NAME)

# ---- 与改造前构造期硬编码逐条对应的软引用（顺序与注释保留原始语义） ----
SEQ = "/Game/Combat/Animations"
ANIM = "/Game/Characters/Mannequins/Anims"

# 软引用属性在 Python 侧不能直接写入 SoftObjectPath（Nativize 拒绝），
# 统一用 load_asset / load_class 取到硬引用再赋值，引擎会自动回写为软引用。
OBJECT_PATHS = {
    # 基础动作序列
    "dodge_anim": "%s/Unarmed/Jump/MM_Dash.MM_Dash" % ANIM,
    "block_anim": "%s/Unarmed/MM_Blocking_2.MM_Blocking_2" % SEQ,
    "hit_react_light": "%s/Rifle/HitReact/MM_HitReact_Front_Lgt_01.MM_HitReact_Front_Lgt_01" % ANIM,
    "hit_react_heavy": "%s/Rifle/HitReact/MM_HitReact_Front_Hvy_01.MM_HitReact_Front_Hvy_01" % ANIM,
    "death_anim": "%s/Death/MM_Death_Front_01.MM_Death_Front_01" % ANIM,
    "crouch_transition_anim": "%s/Crouch/MM_Standing_To_Crouch.MM_Standing_To_Crouch" % SEQ,
    "peaceful_idle_anim": "%s/Sword/MM_Standing_Idle_3.MM_Standing_Idle_3" % SEQ,
    # 蒙太奇
    "combo_montage": "%s/AM_ComboAttack.AM_ComboAttack" % SEQ,
    "charged_montage": "%s/AM_ChargedAttack.AM_ChargedAttack" % SEQ,
    # 默认招式
    "default_moveset": "/Game/Data/Combat/DA_MannyCombat.DA_MannyCombat",
}

CLASS_PATHS = {
    "unarmed_anim_bp_class": "%s/Unarmed/ABP_Unarmed.ABP_Unarmed_C" % ANIM,
    "crouch_anim_bp_class": "%s/Crouch/ABP_Crouch.ABP_Crouch_C" % SEQ,
}

SCALARS = {"block_pose_time": 0.2}


def log(msg):
    unreal.log("[P1-ANIMSET] " + str(msg))


def main():
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

    if unreal.EditorAssetLibrary.does_asset_exist(ASSET_PATH):
        asset = unreal.EditorAssetLibrary.load_asset(ASSET_PATH)
        log("已存在，覆盖字段：%s" % ASSET_PATH)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.CWCharacterAnimSetDataAsset)
        asset = asset_tools.create_asset(ASSET_NAME, ASSET_DIR, unreal.CWCharacterAnimSetDataAsset, factory)
        log("新建资产：%s" % ASSET_PATH)

    if not asset:
        raise RuntimeError("创建/加载 DA_CW_MannequinAnimSet 失败")

    failures = []
    for prop, path in OBJECT_PATHS.items():
        obj = unreal.load_asset(path)
        if not obj:
            failures.append("%s -> load_asset 失败: %s" % (prop, path))
            continue
        try:
            asset.set_editor_property(prop, obj)
        except Exception as exc:  # noqa: BLE001
            failures.append("%s -> %s" % (prop, exc))

    for prop, path in CLASS_PATHS.items():
        cls = unreal.load_class(None, path)
        if not cls:
            failures.append("%s -> load_class 失败: %s" % (prop, path))
            continue
        try:
            asset.set_editor_property(prop, cls)
        except Exception as exc:  # noqa: BLE001
            failures.append("%s -> %s" % (prop, exc))

    for prop, value in SCALARS.items():
        try:
            asset.set_editor_property(prop, value)
        except Exception as exc:  # noqa: BLE001
            failures.append("%s -> %s" % (prop, exc))

    unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)

    # 回读校验
    report = []
    for prop in list(OBJECT_PATHS) + list(CLASS_PATHS) + list(SCALARS):
        try:
            report.append("  %-26s = %s" % (prop, asset.get_editor_property(prop)))
        except Exception as exc:  # noqa: BLE001
            report.append("  %-26s READ_FAILED: %s" % (prop, exc))

    out = "E:/llmUsage/TheCovertWeb/Saved/phase1_animset_result.txt"
    with open(out, "w", encoding="utf-8") as fh:
        fh.write("ASSET=%s\n" % ASSET_PATH)
        fh.write("\n".join(report) + "\n")
        if failures:
            fh.write("\nFAILED:\n" + "\n".join(failures) + "\n")

    for line in report:
        log(line)
    if failures:
        log("字段写入失败 %d 项，详见 %s" % (len(failures), out))
    else:
        log("全部字段写入成功")


main()
