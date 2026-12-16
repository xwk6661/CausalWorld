#!/usr/bin/env python3
"""Score one blinded task run with an independent model.

The judge receives the task prompt, sanitized diff, and automated probe result only. Condition
labels, run identifiers, commit metadata, workspace paths, and transcripts never enter the prompt.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
RUN_ROOT = ROOT / "_archive_local" / "agent_context_ablation" / "formal_2026-12-16"
CODEX_HOME = RUN_ROOT / "judge_home"
MODEL = "minimax-code/MiniMax-M4"
CONFIG = """model_provider = "magpie"
model_catalog_json = "C:/Users/Sanperish/.codex/magpie-models.json"
model = "minimax-code/MiniMax-M4"
model_reasoning_effort = "high"

[model_providers.magpie]
name = "magpie"
base_url = "http://127.0.0.1:3425/v1"
wire_api = "responses"
experimental_bearer_token = "magpie"
http_headers = { "x-openai-actor-authorization" = "magpie" }
"""


def run(command: list[str], cwd: Path, input_text: str | None = None) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        command,
        cwd=cwd,
        input=input_text,
        text=True,
        encoding="utf-8",
        errors="replace",
        capture_output=True,
        timeout=600,
    )


def parse_judge_output(transcript: Path) -> dict[str, object]:
    final_text = ""
    for line in transcript.read_text(encoding="utf-8", errors="replace").splitlines():
        try:
            event = json.loads(line)
        except json.JSONDecodeError:
            continue
        item = event.get("item") or {}
        if event.get("type") == "item.completed" and item.get("type") == "agent_message":
            final_text = str(item.get("text") or "")
    final_text = re.sub(r"^```(?:json)?\s*|\s*```$", "", final_text.strip(), flags=re.S)
    try:
        score = json.loads(final_text)
    except json.JSONDecodeError:
        matches = re.findall(r"\{.*\}", final_text, flags=re.S)
        if not matches:
            raise ValueError(f"judge returned no JSON object: {final_text[-500:]}")
        score = json.loads(matches[-1])
    limits = {
        "correctness": 3,
        "test_quality": 2,
        "integration": 2,
        "maintainability": 1,
    }
    for key, maximum in limits.items():
        value = score.get(key)
        if not isinstance(value, int) or isinstance(value, bool) or not 0 <= value <= maximum:
            raise ValueError(f"invalid judge field {key}: {value!r}")
    if score.get("total") != sum(int(score[key]) for key in limits):
        raise ValueError("judge total does not equal the four rubric fields")
    return score


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--run-dir", type=Path, required=True)
    args = parser.parse_args()
    run_dir = args.run_dir.resolve()
    result = json.loads((run_dir / "result.json").read_text(encoding="utf-8"))
    task = result["task"]
    prompt = (ROOT / "docs" / "ablation" / f"{task}_prompt.txt").read_text(encoding="utf-8")
    diff = (run_dir / "blinded.diff").read_text(encoding="utf-8")
    automated = {
        "score": result["automated"].get("score", 0),
        "max": 12,
        "checks": result["automated"].get("checks", {}),
        "clean_errors": result["automated"].get("clean_errors", []),
    }
    judge_input = f"""Evaluate this software-engineering submission. Do not infer anything from prose
not present in the evidence. The task prompt, blinded unified diff, and automated result are the
complete evidence.

Score exactly these integer rubric fields:
- correctness (0-3): satisfies the task and handles edge cases.
- test_quality (0-2): meaningful positive and negative tests, not just fixtures.
- integration (0-2): fits existing APIs and contracts without collateral damage.
- maintainability (0-1): focused, readable change with a single source of truth.

Return only one JSON object with keys correctness, test_quality, integration, maintainability,
total, and rationale. total must be their sum out of 8.

TASK PROMPT
{prompt}

AUTOMATED RESULT
{json.dumps(automated, ensure_ascii=False, indent=2)}

BLINDED DIFF
{diff}
"""
    CODEX_HOME.mkdir(parents=True, exist_ok=True)
    (CODEX_HOME / "config.toml").write_text(CONFIG, encoding="utf-8")
    empty = RUN_ROOT / "judge_workspace"
    empty.mkdir(parents=True, exist_ok=True)
    transcript = run_dir / "judge_transcript.jsonl"
    stderr = run_dir / "judge_stderr.txt"
    env = os.environ.copy()
    env["CODEX_HOME"] = str(CODEX_HOME)
    process = run(
        [
            shutil.which("codex") or "codex",
            "exec",
            "--ephemeral",
            "--skip-git-repo-check",
            "--sandbox",
            "read-only",
            "--json",
            "-C",
            str(empty),
            "-",
        ],
        empty,
        judge_input,
    )
    transcript.write_text(process.stdout, encoding="utf-8")
    stderr.write_text(process.stderr, encoding="utf-8")
    if process.returncode != 0:
        raise SystemExit(f"judge failed: {process.stderr[-1000:]}")
    score = parse_judge_output(transcript)
    score.update({"model": MODEL, "blinded_automated_score": automated["score"]})
    (run_dir / "judge.json").write_text(
        json.dumps(score, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )
    print(json.dumps(score, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
