#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""verify_character_tables.py —— 批次 C1 手势库 / NPC 视觉档案等价性验收。

把改造前 `ACWNPCCharacter::PlayGesture` 的 if/else 链与构造函数网格选择复刻为期望值，
逐条与运行时探针（ini -> DA -> DT -> C++ 查询）比对。无需截图。

用法：
    UnrealEditor-Cmd.exe <Project>.uproject -run=pythonscript ^
        -script="<Project>/Scripts/audit/verify_character_tables.py" -unattended -nullrhi -nosplash
"""
import unreal

OUT = "E:/llmUsage/TheCovertWeb/Saved/phase1_char_verify.txt"
lines = []


def log(msg):
    lines.append(str(msg))


# ---- 改造前 PlayGesture 链的复刻：(关键词列表, 动画名, fullBody) ----
CHAIN = [
    (["talk"], "MM_Talking", False),
    (["nod", "agree", "yes"], "MM_Head_Nod_Yes", False),
    (["dismiss", "reject", "refuse"], "MM_Dismissing_Gesture", False),
    (["point", "gate", "pass"], "MM_Pointing_Gesture", False),
    (["pain", "panic", "scared", "threaten"], "MM_Pain_Gesture", False),
    (["bow", "formal"], "MM_Quick_Formal_Bow", False),
    (["work", "device", "brew", "craft"], "MM_Working_On_Device", True),
    (["kneel", "inspect", "examine"], "MM_Kneeling_Inspecting", True),
    (["pray"], "MM_Praying", True),
    (["think", "study"], "MM_Thinking", False),
    (["look", "search"], "MM_Looking_Around", False),
    (["argu", "warn"], "MM_Standing_Arguing", False),
    (["place", "tend", "warm"], "MM_Tender_Placement", True),
]
FALLBACK = ("MM_Talking", False)


def old_gesture(name):
    low = name.lower()
    for keys, anim, full in CHAIN:
        if any(k in low for k in keys):
            return anim, full
    return FALLBACK


CASES = [
    "Talk", "Talk_Soft", "NPC_Talk_Loop",
    "Nod", "Agree", "SayYes", "Nod_Yes_Short",
    "Dismiss", "Reject", "Refuse_Offer",
    "Point", "Gate_Point", "Pass_Gesture",
    "Pain", "Panic", "Scared", "Threaten",
    "Bow", "Formal_Bow",
    "Work", "Device", "Brew", "Craft",
    "Kneel", "Inspect", "Examine",
    "Pray",
    "Think", "Study",
    "Look", "Search",
    "Argue", "Warn",
    "Place", "Tend", "Warm_Hands",
    "UnknownGestureXyz", "",
]


def main():
    P = unreal.CWCharacterProbeLibrary
    log("IsGestureLibraryReady  = %s" % P.is_gesture_library_ready())
    log("GetGestureRowCount     = %d" % P.get_gesture_row_count())
    log("IsNPCVisualProfileReady= %s" % P.is_npc_visual_profile_ready())

    mismatches = []
    for name in CASES:
        raw = str(P.resolve_gesture(name))
        got_anim, got_full = ("", False)
        if raw and "|" in raw:
            got_anim, flag = raw.split("|", 1)
            got_full = (flag == "1")
        exp_anim, exp_full = old_gesture(name)
        ok = (got_anim == exp_anim) and (got_full == exp_full)
        if not ok:
            mismatches.append("%-18s expected=%s/%s got=%s/%s" % (name, exp_anim, exp_full, got_anim, got_full))

    log("手势用例 = %d，不一致 = %d" % (len(CASES), len(mismatches)))
    for m in mismatches:
        log("    " + m)

    # NPC 视觉档案：Default / HumanoidManny / 未知原型 均应解析到 SKM_Manny_Simple
    for arch in ("HumanoidManny", "Default", "UnknownArchetype"):
        mesh = str(P.resolve_npc_profile_mesh(arch))
        log("NPC 原型 %-18s -> %s" % (arch, mesh if mesh else "<空>"))
        if mesh != "SKM_Manny_Simple":
            mismatches.append("NPC 原型 %s 解析网格不符: %s" % (arch, mesh))

    log("结论 = %s" % ("PASS" if not mismatches else "FAIL"))


try:
    main()
except Exception as exc:  # noqa: BLE001
    log("[FATAL] %s" % exc)
finally:
    with open(OUT, "w", encoding="utf-8") as fh:
        fh.write("\n".join(lines) + "\n")
