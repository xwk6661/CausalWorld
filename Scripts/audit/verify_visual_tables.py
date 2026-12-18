#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""verify_visual_tables.py —— Phase 1 批次 B2 外观数据化等价性验收。

三道校验（全部无需截图）：
  A. 真源一致性：用 extract_visual_specs.py 从**改造前提交**重新抽取，与仓库内
     Scripts/data/visual_specs.json 逐字节比较 → 证明 JSON 是旧代码的忠实快照；
  B. 落盘一致性：读取 UE 内的 DT_InteractableVisuals / DT_ItemVisuals，逐行逐部件
     比较 PartSlot / Shape / Location / Rotation / Scale / Color / Roughness / Metallic；
  C. 注册表可用性：DA_InteractableVisuals / DA_ItemVisuals 是否在 ini 配好后可解析并命中。

用法：
    python Scripts/audit/verify_visual_tables.py --rev <改造前提交>      # 含 A 段
    python Scripts/audit/verify_visual_tables.py                          # 仅 B/C 段
（A 段需要 git，建议在仓库根目录执行；B/C 段需在 UE 内以 pythonscript 运行。）
"""
import argparse
import json
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
SPEC_PATH = ROOT / "Scripts" / "data" / "visual_specs.json"
OUT = ROOT / "Saved" / "phase1_visual_verify.txt"

EPS = 1e-4


def cmp_num(a, b):
    return abs(float(a) - float(b)) <= EPS


def run_source_check(rev):
    """A 段：从旧提交重新抽取并与仓库 JSON 比较。"""
    old = ROOT / "Saved" / "_visual_specs_from_git.json"
    subprocess.check_call(
        [sys.executable, str(ROOT / "Scripts" / "extract_visual_specs.py"),
         "--git", rev, "--out", str(old)],
        cwd=str(ROOT))
    a = json.loads(old.read_text(encoding="utf-8"))
    b = json.loads(SPEC_PATH.read_text(encoding="utf-8"))
    a.pop("source_rev", None)
    b.pop("source_rev", None)
    return a == b


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rev", default="")
    args = ap.parse_args()

    lines = []

    def log(msg):
        lines.append(str(msg))

    if args.rev:
        same = run_source_check(args.rev)
        log("[A] 真源一致性（git %s vs 仓库 JSON）：%s" % (args.rev, "PASS" if same else "FAIL"))
        if not same:
            log("    详见 Saved/_visual_specs_from_git.json 与 Scripts/data/visual_specs.json 的差异")

    try:
        import unreal  # noqa: F401
    except Exception:
        log("[B] 跳过：非 UE Python 环境")
        OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
        print("\n".join(lines))
        return 0

    spec = json.loads(SPEC_PATH.read_text(encoding="utf-8"))
    mismatches = []
    checked = 0

    def check_parts(tag, expected_parts, row_parts):
        nonlocal checked
        if len(expected_parts) != len(row_parts):
            mismatches.append("%s 部件数不符 expected=%d got=%d" % (tag, len(expected_parts), len(row_parts)))
            return
        by_slot = {str(p.get_editor_property("part_slot")): p for p in row_parts}
        for exp in expected_parts:
            slot = exp["slot"]
            part = by_slot.get(slot)
            if part is None:
                mismatches.append("%s 缺少部件 %s" % (tag, slot))
                continue
            checked += 1
            if bool(part.get_editor_property("apply_mesh")) != bool(exp.get("shape")):
                mismatches.append("%s/%s apply_mesh 不符" % (tag, slot))
            if exp.get("shape"):
                want = exp["shape"].upper()
                raw = str(part.get_editor_property("shape"))
                got = raw.split(".")[-1].split(":")[0].strip().upper()
                if got != want:
                    mismatches.append("%s/%s shape 不符 expected=%s got=%s" % (tag, slot, want, raw))
            if exp.get("visible") is not None:
                if bool(part.get_editor_property("visible")) != bool(exp["visible"]):
                    mismatches.append("%s/%s visible 不符" % (tag, slot))
            for axis, idx in (("x", 0), ("y", 1), ("z", 2)):
                if exp.get("loc"):
                    got = getattr(part.get_editor_property("location"), axis)
                    if not cmp_num(got, exp["loc"][idx]):
                        mismatches.append("%s/%s loc.%s expected=%s got=%s" % (tag, slot, axis, exp["loc"][idx], got))
                if exp.get("scale"):
                    got = getattr(part.get_editor_property("scale"), axis)
                    if not cmp_num(got, exp["scale"][idx]):
                        mismatches.append("%s/%s scale.%s expected=%s got=%s" % (tag, slot, axis, exp["scale"][idx], got))
            for axis, idx, cname in (("pitch", 0, "Pitch"), ("yaw", 1, "Yaw"), ("roll", 2, "Roll")):
                if exp.get("rot"):
                    got = part.get_editor_property("rotation")
                    val = getattr(got, axis)
                    if not cmp_num(val, exp["rot"][idx]):
                        mismatches.append("%s/%s rot.%s expected=%s got=%s" % (tag, slot, axis, exp["rot"][idx], val))
            if exp.get("color"):
                col = part.get_editor_property("color")
                for axis, idx in (("r", 0), ("g", 1), ("b", 2)):
                    if not cmp_num(getattr(col, axis), exp["color"][idx]):
                        mismatches.append("%s/%s color.%s expected=%s got=%s" % (tag, slot, axis, exp["color"][idx], getattr(col, axis)))
            if not cmp_num(part.get_editor_property("roughness"), exp.get("rough", 0.6)):
                mismatches.append("%s/%s roughness 不符" % (tag, slot))
            if not cmp_num(part.get_editor_property("metallic"), exp.get("metal", 0.0)):
                mismatches.append("%s/%s metallic 不符" % (tag, slot))

    # ---- B1 交互物表 ----
    P = unreal.CWVisualProbeLibrary
    log("[B1] 交互物注册表 ready=%s rows=%d" % (P.is_interactable_visual_ready(), P.get_interactable_row_count()))
    for type_name, spec_row in spec["interactables"].items():
        parts = P.get_interactable_parts(type_name)
        if not parts:
            mismatches.append("交互物缺少行 / 部件为空: %s" % type_name)
            continue
        check_parts("interactable:%s" % type_name, spec_row["parts"], list(parts))

    # ---- B2 道具表 ----
    log("[B2] 道具注册表 ready=%s rows=%d" % (P.is_item_visual_ready(), P.get_item_row_count()))
    for profile_name, spec_row in spec["items"].items():
        parts = P.get_item_parts(profile_name)
        if not parts:
            mismatches.append("道具缺少档案 / 部件为空: %s" % profile_name)
            continue
        check_parts("item:%s" % profile_name, spec_row["parts"], list(parts))

    # ---- B3 关键词解析（物品 ID -> 档案） ----
    keyword_cases = {
        "Item_LordshipCandlestick": "Candlestick",
        "Item_RustyDagger": "Dagger",
        "Item_WoodcutterAxe": "Axe",
        "Item_TradeCharter": "Default",
        "Item_CaravanLedger": "Permit",
        "Item_CaravanContract": "Permit",
        "Item_MysteryPebble": "Default",
    }
    for item_id, expect in keyword_cases.items():
        got = str(P.resolve_item_profile_name(item_id))
        log("[B3] %-26s -> %s（期望 %s）" % (item_id, got, expect))
        if got != expect:
            mismatches.append("关键词解析不符 %s expected=%s got=%s" % (item_id, expect, got))

    # ---- C 注册表就绪性（聚合判定） ----
    if not P.is_interactable_visual_ready():
        mismatches.append("DA_InteractableVisuals 未就绪")
    if not P.is_item_visual_ready():
        mismatches.append("DA_ItemVisuals 未就绪")

    log("[B/C] 检查部件数 = %d，不一致 = %d" % (checked, len(mismatches)))
    for m in mismatches[:40]:
        log("    " + m)
    log("结论 = %s" % ("PASS" if not mismatches and checked > 0 else "FAIL"))

    OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines))
    return 0


if __name__ == "__main__":
    sys.exit(main())
