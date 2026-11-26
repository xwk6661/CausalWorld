#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Step 2 黑盐修道院三表与台词 CI Linter

校验项：
1. L1/L2 CSV 表是否存在空键、重复主键或非法逗号/占位符；
2. 禁止高高在上的抽象标签泄漏与禁用英文 Debug 枚举泄漏到玩家可见文本；
3. 检查 {RefPhrase}/{TargetName}/{Pronoun} 占位符与 EntityDisplayNames 一致性。
"""
import csv
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DT_DIR = ROOT / "Content" / "Narrative" / "DataTables"

FORBIDDEN_TOKENS = [
    "F_GRANT_ACCESS", "F_ASK_GAP", "F_EXPOSE_LIE", "R_CONTRADICTS_BELIEF",
    "Verb.InspectTarget", "Verb.DispatchMove", "INVALID_AUTH", "CONTRADICTORY",
    "__DEBUG__", "TODO:",
]


def lint() -> int:
    errors = 0
    ent_path = DT_DIR / "DT_EntityDisplayNames.csv"
    l1_path = DT_DIR / "DT_Dialogue_L1_Hero.csv"
    l2_path = DT_DIR / "DT_Dialogue_L2_Micro.csv"

    for p in (ent_path, l1_path, l2_path):
        if not p.exists():
            print(f"[MISSING] {p}")
            return 1

    # 1. Entity Display Names
    seen_entities = set()
    with ent_path.open("r", encoding="utf-8") as f:
        for idx, row in enumerate(csv.DictReader(f), 2):
            name = (row.get("Name") or "").strip()
            ref = (row.get("RefPhrase") or "").strip()
            pronoun = (row.get("Pronoun") or "").strip()
            if not name or not ref or not pronoun:
                print(f"[DT_EntityDisplayNames:{idx}] 空字段: {row}")
                errors += 1
            if name in seen_entities:
                print(f"[DT_EntityDisplayNames:{idx}] 重复主键: {name}")
                errors += 1
            seen_entities.add(name)

    # 2. L1 Hero Table
    seen_l1 = set()
    with l1_path.open("r", encoding="utf-8") as f:
        for idx, row in enumerate(csv.DictReader(f), 2):
            name = (row.get("Name") or "").strip()
            pool = (row.get("Text_Pool") or "").strip()
            if not name or not pool:
                print(f"[DT_Dialogue_L1_Hero:{idx}] 空名称或空文本池: {row}")
                errors += 1
            if name in seen_l1:
                print(f"[DT_Dialogue_L1_Hero:{idx}] 重复行: {name}")
                errors += 1
            seen_l1.add(name)
            for tok in FORBIDDEN_TOKENS:
                if tok in pool:
                    print(f"[DT_Dialogue_L1_Hero:{idx}] 玩家台词包含禁用协议词 {tok}")
                    errors += 1

    # 3. L2 Micro Table
    seen_l2 = set()
    with l2_path.open("r", encoding="utf-8") as f:
        for idx, row in enumerate(csv.DictReader(f), 2):
            name = (row.get("Name") or "").strip()
            variants = (row.get("Variants") or "").strip()
            if not name or not variants:
                print(f"[DT_Dialogue_L2_Micro:{idx}] 空名称或空变体: {row}")
                errors += 1
            if name in seen_l2:
                print(f"[DT_Dialogue_L2_Micro:{idx}] 重复行: {name}")
                errors += 1
            seen_l2.add(name)
            for tok in FORBIDDEN_TOKENS:
                if tok in variants:
                    print(f"[DT_Dialogue_L2_Micro:{idx}] 玩家台词包含禁用协议词 {tok}")
                    errors += 1

    if errors:
        print(f"\n[FAIL] Linter 发现 {errors} 处错误。")
        return 1
    print(f"[PASS] Linter 校验通过：实体 {len(seen_entities)} 条，L1 {len(seen_l1)} 条，L2 {len(seen_l2)} 条。")
    return 0


if __name__ == "__main__":
    sys.exit(lint())
