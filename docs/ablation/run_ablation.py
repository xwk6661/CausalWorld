#!/usr/bin/env python3
"""Run the pre-registered isolated A/B/C ablation with the Codex CLI executor."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
RUN_ROOT = ROOT / "_archive_local" / "agent_context_ablation" / "formal_2026-12-16"
WORKSPACE_ROOT = RUN_ROOT / "workspaces"
CODEX_HOME = RUN_ROOT / "codex_home"
PROMPT_DIR = ROOT / "docs" / "ablation"
MODEL = "group/deepseek"

CONFIG = """model_provider = "magpie"
model_catalog_json = "C:/Users/Sanperish/.codex/magpie-models.json"
model = "group/deepseek"
model_reasoning_effort = "low"

[model_providers.magpie]
name = "magpie"
base_url = "http://127.0.0.1:3425/v1"
wire_api = "responses"
experimental_bearer_token = "magpie"
http_headers = { "x-openai-actor-authorization" = "magpie" }
"""


def run(command: list[str], cwd: Path, timeout: int = 180) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        command,
        cwd=cwd,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
        timeout=timeout,
    )


def prepare() -> None:
    CODEX_HOME.mkdir(parents=True, exist_ok=True)
    target = CODEX_HOME / "config.toml"
    if target.exists() and target.read_text(encoding="utf-8") == CONFIG:
        return
    temporary = CODEX_HOME / f"config.{os.getpid()}.tmp"
    temporary.write_text(CONFIG, encoding="utf-8")
    temporary.replace(target)


def workspace_path(task: str, condition: str, run_index: int) -> Path:
    raw = f"agent-context-ablation-v1|{task}|{condition}|{run_index}".encode()
    return WORKSPACE_ROOT / f"ws_{hashlib.sha256(raw).hexdigest()[:16]}"


def make_workspace(task: str, condition: str, run_index: int) -> Path:
    workspace = workspace_path(task, condition, run_index)
    harness = ROOT / "Scripts" / "agent_context_ablation.py"
    result = run(
        [
            sys.executable,
            str(harness),
            "--out",
            str(WORKSPACE_ROOT),
            "--condition",
            condition,
            "--task",
            task,
            "--run",
            str(run_index),
        ],
        ROOT,
        timeout=180,
    )
    if result.returncode != 0:
        raise RuntimeError(f"workspace preparation failed: {result.stdout}\n{result.stderr}")
    if not workspace.exists():
        raise RuntimeError(f"workspace missing after preparation: {workspace}")
    return workspace


def run_executor(task: str, condition: str, run_index: int, timeout: int) -> dict:
    workspace = make_workspace(task, condition, run_index)
    out_dir = RUN_ROOT / "runs" / f"{task}_{condition}_{run_index}"
    out_dir.mkdir(parents=True, exist_ok=True)
    prompt_path = PROMPT_DIR / f"{task}_prompt.txt"
    transcript_path = out_dir / "transcript.jsonl"
    stderr_path = out_dir / "stderr.txt"
    prompt = prompt_path.read_text(encoding="utf-8")
    env = os.environ.copy()
    env["CODEX_HOME"] = str(CODEX_HOME)
    started = time.time()
    timed_out = False
    with transcript_path.open("w", encoding="utf-8") as transcript, stderr_path.open(
        "w", encoding="utf-8"
    ) as stderr:
        process = subprocess.Popen(
            [
                shutil.which("codex") or "codex",
                "exec",
                "--ephemeral",
                "--skip-git-repo-check",
                "--dangerously-bypass-approvals-and-sandbox",
                "--json",
                "-C",
                str(workspace),
                "-",
            ],
            cwd=workspace,
            stdin=subprocess.PIPE,
            stdout=transcript,
            stderr=stderr,
            text=True,
            encoding="utf-8",
            errors="replace",
            env=env,
        )
        try:
            process.communicate(prompt, timeout=timeout)
        except subprocess.TimeoutExpired:
            timed_out = True
            process.kill()
            process.communicate()
    elapsed = time.time() - started
    return {
        "workspace": str(workspace),
        "transcript": str(transcript_path),
        "stderr": str(stderr_path),
        "exit_code": process.returncode,
        "timed_out": timed_out,
        "elapsed_seconds": round(elapsed, 2),
    }


def capture_diff(workspace: Path, out_dir: Path) -> Path:
    run(["git", "add", "-A"], workspace)
    result = run(["git", "diff", "--cached", "--no-color"], workspace, timeout=60)
    diff_path = out_dir / "blinded.diff"
    blinded = "\n".join(
        line for line in result.stdout.splitlines() if not re.match(r"^index [0-9a-f]+\.\.[0-9a-f]+", line)
    )
    diff_path.write_text(blinded + ("\n" if blinded else ""), encoding="utf-8")
    return diff_path


def probe(task: str, workspace: Path) -> dict:
    result = run(
        [sys.executable, str(PROMPT_DIR / "probe.py"), task, str(workspace)],
        ROOT,
        timeout=240,
    )
    if result.returncode != 0:
        return {"ok": False, "score": 0, "max": 12, "detail": result.stderr[-1500:]}
    try:
        return json.loads(result.stdout)
    except json.JSONDecodeError:
        return {"ok": False, "score": 0, "max": 12, "detail": result.stdout[-1500:]}


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--task", choices=["task1", "task2"], required=True)
    parser.add_argument("--condition", choices=["A", "B", "C"], required=True)
    parser.add_argument("--run", type=int, required=True)
    parser.add_argument("--timeout", type=int, default=420)
    parser.add_argument("--prepare-only", action="store_true")
    args = parser.parse_args()

    prepare()
    if args.prepare_only:
        workspace = make_workspace(args.task, args.condition, args.run)
        print(workspace)
        return 0
    execution = run_executor(args.task, args.condition, args.run, args.timeout)
    workspace = Path(execution["workspace"])
    out_dir = RUN_ROOT / "runs" / f"{args.task}_{args.condition}_{args.run}"
    diff_path = capture_diff(workspace, out_dir)
    automated = probe(args.task, workspace)
    payload = {
        "task": args.task,
        "condition": args.condition,
        "run": args.run,
        "workspace_token": workspace.name,
        "executor_model": MODEL,
        "execution": execution,
        "blinded_diff": str(diff_path),
        "automated": automated,
    }
    (out_dir / "result.json").write_text(
        json.dumps(payload, ensure_ascii=False, indent=2), encoding="utf-8"
    )
    print(json.dumps(payload, ensure_ascii=False, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
