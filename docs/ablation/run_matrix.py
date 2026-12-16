#!/usr/bin/env python3
"""Run all 18 counted isolated reproductions and retain per-run outcomes."""

from __future__ import annotations

import argparse
import concurrent.futures
import json
import subprocess
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
RUN_ROOT = ROOT / "_archive_local" / "agent_context_ablation" / "formal_2026-12-16"


def execute(item: tuple[str, str, int]) -> dict[str, object]:
    task, condition, run_index = item
    command = [
        sys.executable,
        str(ROOT / "docs" / "ablation" / "run_ablation.py"),
        "--task",
        task,
        "--condition",
        condition,
        "--run",
        str(run_index),
        "--timeout",
        "420",
    ]
    result = subprocess.run(
        command,
        cwd=ROOT,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
        timeout=520,
    )
    return {
        "task": task,
        "condition": condition,
        "run": run_index,
        "exit_code": result.returncode,
        "stdout_tail": result.stdout[-1000:],
        "stderr_tail": result.stderr[-1000:],
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--jobs", type=int, default=3)
    args = parser.parse_args()
    RUN_ROOT.mkdir(parents=True, exist_ok=True)
    work = [
        (task, condition, run_index)
        for task in ("task1", "task2")
        for condition in ("A", "B", "C")
        for run_index in (1, 2, 3)
    ]
    outcomes: list[dict[str, object]] = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as executor:
        futures = [executor.submit(execute, item) for item in work]
        for future in concurrent.futures.as_completed(futures):
            outcome = future.result()
            outcomes.append(outcome)
            (RUN_ROOT / "matrix_progress.json").write_text(
                json.dumps(outcomes, ensure_ascii=False, indent=2) + "\n",
                encoding="utf-8",
            )
            print(
                outcome["task"],
                outcome["condition"],
                outcome["run"],
                outcome["exit_code"],
                flush=True,
            )
    (RUN_ROOT / "matrix_result.json").write_text(
        json.dumps(outcomes, ensure_ascii=False, indent=2) + "\n",
        encoding="utf-8",
    )
    return 0 if all(item["exit_code"] == 0 for item in outcomes) else 1


if __name__ == "__main__":
    raise SystemExit(main())
