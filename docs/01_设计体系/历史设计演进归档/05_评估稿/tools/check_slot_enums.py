#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""五槽符号静态检查器（GDD/TDD 一致性门禁的最小实现）

用途：扫描 Markdown 文档中出现的 [T:..][M:..][E:..][F:..][G:..] 符号，
      校验其取值是否落在 GDD 附录 C 的封闭枚举内，防止新增案例再次越界。
用法：python check_slot_enums.py <file1.md> [file2.md ...]
退出码：0 = 全部合规；1 = 发现越界符号
"""
import re
import sys
from pathlib import Path

ENUMS = {
    "T": {"DECISIVE", "LEVERAGE", "PARTIAL", "REJECT"},
    "M": {"N1", "N2", "N3", "STAY"},
    "E": {"CALM", "SUSPICIOUS", "ALERT", "PANIC", "GREED", "RAGE"},
    "F": {"FB_01", "FB_02", "FB_03", "FB_04", "FB_05", "FB_WRONG_NPC"},
    "G": {
        "NONE", "MISS_IDENTITY_LINK", "MISS_LETHAL_STATE", "MISS_AUTH_SEAL",
        "REASON_RANK_FEAR", "REASON_SELF_GUILT", "REASON_NO_JURISDICTION",
    },
}

# 匹配 [槽:值]，值允许带中文注释后缀（如 [F:FB_05折扣结算]）
PATTERN = re.compile(r"\[([TMEFG]):([A-Za-z0-9_]+)")


def check(path: Path) -> int:
    bad = 0
    for lineno, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        # 附录 C / 评估报告中作为"反例"列举的越界写法，跳过整行
        if any(k in line for k in ("均属越界", "无此项", "只能是", "表外")):
            continue
        for slot, value in PATTERN.findall(line):
            if value not in ENUMS[slot]:
                bad += 1
                print(f"[越界] {path.name}:{lineno}  [{slot}:{value}]  "
                      f"合法值={sorted(ENUMS[slot])}")
                print(f"        {line.strip()[:110]}")
    return bad


def main() -> int:
    files = [Path(p) for p in sys.argv[1:]]
    if not files:
        print(__doc__)
        return 1
    total = sum(check(f) for f in files)
    if total:
        print(f"\n共发现 {total} 处越界符号。")
        return 1
    print("通过：未发现越界符号，五槽取值全部落在封闭枚举内。")
    return 0


if __name__ == "__main__":
    sys.exit(main())
