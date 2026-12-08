#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
audit_scene_assets.py —— 场景资产唯一来源三合一自检（词表 / 玩家文案 / 迭代器）

用途：把看板里 HARDCODE_ZERO_OK / DUAL_TRACK_ZERO_OK / 核心路径 TActorIterator=0
三条结论变成后来者可一键复跑的审查门。

用法：
    python Scripts/audit_scene_assets.py            # 审查并输出结论
    python Scripts/audit_scene_assets.py --strict   # 三门任一命中即返回码 1

返回码：0 = 三门全 0 命中；1 = 存在命中（--strict 生效时）
"""
import argparse
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
SRC = ROOT / "Source" / "CausalWorld"

# ---- 1) 蓝图词表清零门（排除基准套件与归档场景构建器） ----
WORDLIST = re.compile(
    r"Mirehaven|Abbey|Vael|Corvus|Nera|Dorn|Kunesh|Radim|Fritz|Greg|Hans|Alena"
    r"|CipherBox|NorthGate|MirehavenEscaped"
)
WORDLIST_EXEMPT = ("/Benchmark/", "CWTownSceneBuilder", "CWArenaSceneBuilder")

# ---- 2) 玩家可见文案抽样（R4 收口后应零命中） ----
TEXT_SAMPLE = re.compile(
    r"探索者|现场调查|销毁物证|起身离开|仔细勘验周边与细节痕迹|北门哨卡 · 城镇动向"
    r"|全城戒严|修道院壁炉|修道院设施|地窖的私酒账|失窃的纯银烛台|北门防卫军戒严通告"
    r"|城镇区域|调查北门关卡|哨卡放行|翻检随身遗物与行囊|打开箱子查看内部物品|将【%s】投入烈火彻底焚毁"
)
TEXT_EXEMPT = ("/Benchmark/", "CWTownSceneBuilder", "CWArenaSceneBuilder", "CWVisualProbeSubsystem",
               # CausalWorld.cpp 的 AddTag 第二参数是 GameplayTag 的开发期说明文字（非玩家 UI 文案）
               "Private/CausalWorld.cpp")

# ---- 3) 每帧热路径迭代器门（这些文件必须 0 命中） ----
HOT_FILES = (
    "CWHUDCompassRenderer.cpp",
    "CWHUDInventoryOverlay.cpp",
    "CWNPCPerceptionComponent.cpp",
    "CWLocomotionComponent.cpp",
    "CWKnowledgePropagationSubsystem.cpp",
    "CWHUD.cpp",
    "CWTargetingComponent.cpp",
)

# ---- 4) 豁免登记（仅报告，不计入失败） ----
EXEMPT_FILES = {
    "CWInteractionComponent.cpp": "物品吸附扫描（交互候选求值级，非每帧；v4.2 视规模扩 ItemGrid）",
    "CWCombatComponent.cpp": "调试可视化（对齐 CWVisualProbeSubsystem 豁免口径）",
    "CWSaveSerializer.cpp": "存读档一次性扫描",
    "CWTownSceneBuilder.cpp": "场景构建期一次性扫描",
    "CWArenaSceneBuilder.cpp": "场景构建期一次性扫描",
    "CWSceneSetupSubsystem.cpp": "场景装配期一次性扫描",
    "CWGameModeBase.cpp": "调试探针路径",
    "CWSpatialRegistrySubsystem.cpp": "注册表自身遍历",
}


def iter_cpp():
    for p in SRC.rglob("*.cpp"):
        yield p
    for p in SRC.rglob("*.h"):
        yield p


def strip_comment_lines(line: str) -> bool:
    s = line.strip()
    return s.startswith("//") or s.startswith("*") or s.startswith("/*")


def scan(pattern, exempt_paths=(), skip_comments=True):
    hits = []
    for path in iter_cpp():
        posix = path.as_posix()
        if any(tok in posix for tok in exempt_paths):
            continue
        try:
            lines = path.read_text(encoding="utf-8", errors="ignore").splitlines()
        except OSError:
            continue
        for no, line in enumerate(lines, 1):
            if skip_comments and strip_comment_lines(line):
                continue
            if pattern.search(line):
                hits.append((path.relative_to(ROOT).as_posix(), no, line.strip()))
    return hits


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--strict", action="store_true", help="存在命中时返回码 1")
    args = ap.parse_args()

    print("=" * 72)
    print("  CausalWorld 场景资产唯一来源自检（词表 / 文案 / 迭代器）")
    print("=" * 72)

    g1 = scan(WORDLIST, WORDLIST_EXEMPT)
    print(f"[1] 蓝图词表清零门: {len(g1)} 命中（期望 0）")
    for f, n, l in g1[:10]:
        print(f"    {f}:{n}  {l[:100]}")

    g2 = scan(TEXT_SAMPLE, TEXT_EXEMPT)
    print(f"[2] 玩家文案抽样: {len(g2)} 命中（期望 0）")
    for f, n, l in g2[:10]:
        print(f"    {f}:{n}  {l[:100]}")

    g3 = []
    for name in HOT_FILES:
        path = SRC / "Private" / name
        if not path.exists():
            for cand in SRC.rglob(name):
                path = cand
                break
        if not path.exists():
            print(f"[3] 跳过（未找到）: {name}")
            continue
        lines = path.read_text(encoding="utf-8", errors="ignore").splitlines()
        for no, line in enumerate(lines, 1):
            if "TActorIterator" in line and not strip_comment_lines(line):
                g3.append((path.relative_to(ROOT).as_posix(), no, line.strip()))
    print(f"[3] 每帧热路径迭代器: {len(g3)} 命中（期望 0）")
    for f, n, l in g3[:10]:
        print(f"    {f}:{n}  {l[:100]}")

    print("-" * 72)
    print("豁免登记（不计入失败，仅提示）：")
    for name, why in EXEMPT_FILES.items():
        cnt = 0
        for path in SRC.rglob(name):
            lines = path.read_text(encoding="utf-8", errors="ignore").splitlines()
            cnt += sum(1 for line in lines
                       if "TActorIterator" in line and not strip_comment_lines(line))
        print(f"    {name:<34} {cnt:>2} 处  {why}")

    total = len(g1) + len(g2) + len(g3)
    print("-" * 72)
    print(f"结论: {'PASS (0 命中)' if total == 0 else 'FAIL (%d 命中)' % total}")
    print("=" * 72)
    return 1 if (args.strict and total) else 0


if __name__ == "__main__":
    sys.exit(main())
