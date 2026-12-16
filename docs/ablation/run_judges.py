#!/usr/bin/env python3
"""Run the independent blinded judge for every counted executor result."""

from __future__ import annotations

import argparse
import concurrent.futures
import json
import subprocess
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]


def judge(run_dir: Path) -> tuple[str, int, str]:
    result = subprocess.run(
        [sys.executable, str(ROOT / "docs" / "ablation" / "judge.py"), "--run-dir", str(run_dir)],
        cwd=ROOT,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
        timeout=660,
    )
    return run_dir.name, result.returncode, (result.stdout + result.stderr)[-1000:]


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--run-root",
        type=Path,
        default=ROOT / "_archive_local" / "agent_context_ablation" / "formal_2026-12-16",
    )
    parser.add_argument("--jobs", type=int, default=3)
    args = parser.parse_args()
    run_dirs = sorted(path.parent for path in (args.run_root / "runs").glob("task*_*/result.json"))
    outcomes: list[dict[str, object]] = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as executor:
        for name, code, detail in executor.map(judge, run_dirs):
            outcomes.append({"run": name, "exit_code": code, "detail": detail})
            print(name, code, flush=True)
    (args.run_root / "judge_matrix.json").write_text(
        json.dumps(outcomes, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )
    return 0 if all(item["exit_code"] == 0 for item in outcomes) else 1


if __name__ == "__main__":
    raise SystemExit(main())
