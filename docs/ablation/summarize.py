#!/usr/bin/env python3
"""Aggregate counted A/B/C runs, blind-judge scores, and transcript opens."""

from __future__ import annotations

import argparse
import json
import os
import statistics
import sys
from collections import Counter
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))

from Scripts.agent_context_ablation import transcript_paths  # noqa: E402


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--run-root",
        type=Path,
        default=ROOT / "_archive_local" / "agent_context_ablation" / "formal_2026-12-16",
    )
    args = parser.parse_args()
    run_root = args.run_root.resolve()
    runs = sorted((run_root / "runs").glob("task*_*/result.json"))
    records: list[dict[str, object]] = []
    missing: list[str] = []
    for result_path in runs:
        run_dir = result_path.parent
        result = json.loads(result_path.read_text(encoding="utf-8"))
        judge_path = run_dir / "judge.json"
        if not judge_path.exists():
            missing.append(run_dir.name)
            continue
        judge = json.loads(judge_path.read_text(encoding="utf-8"))
        automated = int(result["automated"].get("score", 0))
        records.append(
            {
                "task": result["task"],
                "condition": result["condition"],
                "run": int(result["run"]),
                "automated": automated,
                "judge": int(judge["total"]),
                "total": automated + int(judge["total"]),
                "timed_out": bool(result["execution"]["timed_out"]),
                "checks": result["automated"].get("checks", {}),
            }
        )

    medians = {
        condition: statistics.median(
            record["total"] for record in records if record["condition"] == condition
        )
        for condition in ("A", "B", "C")
        if any(record["condition"] == condition for record in records)
    }
    automated_medians = {
        condition: statistics.median(
            record["automated"] for record in records if record["condition"] == condition
        )
        for condition in ("A", "B", "C")
        if any(record["condition"] == condition for record in records)
    }

    opened: dict[str, Counter[str]] = {"A": Counter(), "B": Counter()}
    label_leaks: list[str] = []
    for transcript in sorted((run_root / "runs").glob("task*_*/transcript.jsonl")):
        result_path = transcript.parent / "result.json"
        if not result_path.exists():
            continue
        result = json.loads(result_path.read_text(encoding="utf-8"))
        condition = result.get("condition")
        if condition not in opened:
            continue
        workspace = Path(result["execution"]["workspace"])
        paths = transcript_paths(transcript, workspace)
        opened[condition].update(paths)
        text = transcript.read_text(encoding="utf-8", errors="replace")
        if "task1_A_" in text or "task1_B_" in text or "task1_C_" in text:
            label_leaks.append(str(transcript))
        if "task2_A_" in text or "task2_B_" in text or "task2_C_" in text:
            label_leaks.append(str(transcript))

    manifest = json.loads((run_root / "manifest_utf8.json").read_text(encoding="utf-8"))
    instruction_paths = {
        item["path"] for condition in ("A", "B") for item in manifest[condition]
    }
    restored_manifest: dict[str, list[dict[str, object]]] = {}
    for condition, items in manifest.items():
        restored_manifest[condition] = []
        for item in items:
            raw = bytes.fromhex(item["path_hex"])
            restored_manifest[condition].append(
                {
                    **item,
                    "path": raw.decode("utf-8"),
                }
            )
    instruction_paths = {
        item["path"] for condition in ("A", "B") for item in restored_manifest[condition]
    }
    never_opened = sorted(
        path for path in instruction_paths if opened["A"][path] + opened["B"][path] == 0
    )
    failed_checks = Counter(
        key
        for record in records
        for key, value in dict(record["checks"]).items()
        if value is False
    )
    payload = {
        "records": records,
        "missing_judgments": missing,
        "medians_out_of_20": medians,
        "automated_medians_out_of_12": automated_medians,
        "retain_a_over_b": (
            medians.get("A", -1) >= medians.get("B", 0) + 2
            if {"A", "B"} <= medians.keys()
            else False
        ),
        "retain_b_over_c": (
            medians.get("B", -1) >= medians.get("C", 0) + 2
            if {"B", "C"} <= medians.keys()
            else False
        ),
        "opened_by_condition": {key: dict(value) for key, value in opened.items()},
        "never_opened_instruction_paths": never_opened,
        "condition_label_leaks": label_leaks,
        "failed_automated_checks": dict(failed_checks),
    }
    output = run_root / "summary.json"
    output.write_text(json.dumps(payload, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(payload, ensure_ascii=False, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
