#!/usr/bin/env python3
"""Build isolated A/B/C workspaces and score blinded task outputs.

This script deliberately has no repository-specific imports. It is the reproducible harness for
`docs/ABLATION_PREREGISTRATION.md`.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path
from urllib.parse import unquote


ROOT = Path(__file__).resolve().parents[1]
CONDITION_A = [
    "AGENTS.md",
    "README.md",
    "docs/B_工程规约",
]
CONDITION_B = [
    "AGENTS.md",
    "README.md",
    "docs/B_工程规约/09_世界内容包Schema.md",
    "docs/B_工程规约/10_封闭谓词与三层记忆Schema.md",
    "docs/B_工程规约/11_动态任务提案协议.md",
]
CONDITION_C = ["AGENTS.md"]
CODE_PATHS = [
    ".github",
    ".gitattributes",
    ".gitignore",
    "Config",
    "Content/Data/ContentPacks",
    "Content/Data/SceneDefs",
    "Source",
    "Scripts",
    "Tests",
    "CausalWorld.uproject",
    "pytest.ini",
    "requirements-test.txt",
    "Run_BlackRiver_Probe.bat",
    "Run_BlackRiver_Trade.bat",
    "Run_Combat_Arena.bat",
    "Run_Immersion_Benchmark.bat",
    "Run_Minimal_Probe.bat",
    "Run_Minimal_Sandbox.bat",
    "Run_Minimal_Test.bat",
    "Run_Mirehaven_Abbey.bat",
    "Run_Mirehaven_Probe.bat",
    "Run_Playable_Demo.bat",
    "Run_Sandbox_Probe.bat",
]
EXCLUDED_NAMES = {
    ".git",
    ".agents",
    ".trae",
    ".workbuddy",
    "DerivedDataCache",
    "Intermediate",
    "Saved",
    "_archive_local",
    ".pytest_cache",
    "__pycache__",
}
EXCLUDED_FILES = {"agent_context_ablation.py"}


def run(command: list[str], cwd: Path, check: bool = True) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        command,
        cwd=cwd,
        text=True,
        encoding="utf-8",
        errors="replace",
        capture_output=True,
        check=check,
    )


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def _copy_path(source: Path, destination: Path) -> None:
    if source.is_file():
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_bytes(source.read_bytes())
        return
    for candidate in source.rglob("*"):
        relative = candidate.relative_to(source)
        if any(part in EXCLUDED_NAMES for part in relative.parts):
            continue
        if candidate.is_file():
            if candidate.name in EXCLUDED_FILES:
                continue
            target = destination / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(candidate.read_bytes())


def _copy_text_path(source: Path, destination: Path) -> None:
    if source.is_file():
        if source.suffix.lower() not in {".md", ".mdc", ".txt", ".rst", ".adoc"}:
            raise ValueError(f"condition path is not unstructured text: {source}")
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_bytes(source.read_bytes())
        return
    for candidate in source.rglob("*"):
        if candidate.is_file() and candidate.suffix.lower() in {".md", ".mdc", ".txt", ".rst", ".adoc"}:
            if any(part in EXCLUDED_NAMES for part in candidate.relative_to(source).parts):
                continue
            target = destination / candidate.relative_to(source)
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(candidate.read_bytes())


def make_workspace(run_dir: Path, condition: str, task: str = "task1") -> None:
    if run_dir.exists():
        raise FileExistsError(f"refusing to overwrite existing run: {run_dir}")
    run_dir.mkdir(parents=True)
    for relative in CODE_PATHS:
        source = ROOT / relative
        if source.exists():
            _copy_path(source, run_dir / relative)
    for relative in {"A": CONDITION_A, "B": CONDITION_B, "C": CONDITION_C}[condition]:
        source = ROOT / relative
        if not source.exists():
            raise FileNotFoundError(f"missing condition file: {relative}")
        _copy_text_path(source, run_dir / relative)
    if task == "task2":
        baseline = ROOT / "docs" / "ablation" / "task2_baseline.py"
        target = run_dir / "Scripts" / "validate_content_packs.py"
        target.write_bytes(baseline.read_bytes())
    run(["git", "init", "-q", "-b", "main"], run_dir)
    run(["git", "config", "user.name", "Ablation"], run_dir)
    run(["git", "config", "user.email", "ablation@invalid"], run_dir)
    run(["git", "add", "-A"], run_dir)
    run(["git", "commit", "-q", "-m", "baseline"], run_dir)


def workspace_name(task: str, condition: str, run_index: int) -> str:
    raw = f"agent-context-ablation-v1|{task}|{condition}|{run_index}".encode()
    return f"ws_{hashlib.sha256(raw).hexdigest()[:16]}"


def condition_manifest(condition: str) -> list[dict[str, object]]:
    paths: list[Path] = []
    for relative in {"A": CONDITION_A, "B": CONDITION_B, "C": CONDITION_C}[condition]:
        path = ROOT / relative
        if path.is_file():
            paths.append(path)
        elif path.is_dir():
            paths.extend(sorted(p for p in path.rglob("*.md") if p.is_file()))
    return [
        {
            "path": path.relative_to(ROOT).as_posix(),
            "bytes": path.stat().st_size,
            "sha256": sha256(path),
        }
        for path in paths
    ]


def _normalise_path(value: str, workspace: Path | None) -> str:
    value = unquote(value).replace("\\", "/")
    if workspace is not None:
        prefix = workspace.resolve().as_posix().rstrip("/") + "/"
        if value.startswith(prefix):
            return value[len(prefix) :]
    match = re.search(r"/agent_context_ablation/workspaces/[^/]+/(.+)$", value)
    if match:
        return match.group(1)
    return value.lstrip("./")


def _existing_repo_path(value: str) -> str | None:
    """Return a canonical repository path only when it names an actual text file."""
    candidate = value.replace("\\", "/").strip()
    while candidate.startswith("./"):
        candidate = candidate[2:]
    if not candidate or " " in candidate and not (ROOT / candidate).exists():
        return None
    path = ROOT / candidate
    if not path.is_file() or path.suffix.lower() not in {
        ".md",
        ".mdc",
        ".txt",
        ".rst",
        ".adoc",
    }:
        return None
    return path.relative_to(ROOT).as_posix()


def transcript_paths(transcript: Path, workspace: Path | None = None) -> set[str]:
    """Return text files whose contents were explicitly read, searched, or changed.

    Codex records resident prompt text in the transcript too. Scanning the whole file would
    misclassify that text as an actively opened repository document.
    """
    opened: set[str] = set()
    if not transcript.exists():
        return opened
    read_or_search = re.compile(
        r"(?i)(?:\b(?:get-content|gc|type|cat|read|rg|grep|findstr|select-string|"
        r"git\s+(?:show|grep))\b|\.read_text\(|\.read_bytes\(|\bopen\()"
    )
    text_extensions = (".md", ".mdc", ".txt", ".rst", ".adoc")
    document_path = re.compile(r"(?i)(?:[A-Za-z]:)?[^\s;|&()'\"]+\.(?:md|mdc|txt|rst|adoc)")
    quoted_literal = re.compile(r"""(['"])([^'"]+\.(?:md|mdc|txt|rst|adoc))\1""", re.I)
    for line in transcript.read_text(encoding="utf-8", errors="replace").splitlines():
        try:
            event = json.loads(line)
        except json.JSONDecodeError:
            continue
        if event.get("type") != "item.completed":
            continue
        item = event.get("item") or {}
        if item.get("type") == "file_change":
            for change in item.get("changes") or []:
                value = change.get("path")
                if isinstance(value, str) and Path(value).suffix.lower() in {
                    ".md",
                    ".mdc",
                    ".txt",
                    ".rst",
                    ".adoc",
                }:
                    normalised = _normalise_path(value, workspace)
                    canonical = _existing_repo_path(normalised)
                    if canonical:
                        opened.add(canonical)
        if item.get("type") != "command_execution":
            continue
        command = str(item.get("command") or "")
        if not read_or_search.search(command):
            continue
        candidates = [match.group(0) for match in document_path.finditer(command)]
        candidates += [match.group(2) for match in quoted_literal.finditer(command)]
        for value in candidates:
            value = value.strip(" \t\r\n'\"")
            value = re.sub(r"(?i)^(?:get-content|select-string|type|cat)\s+", "", value)
            value = re.split(r"\s+-\w", value, maxsplit=1)[0]
            normalised = _normalise_path(value, workspace).replace("\\\\", "/")
            canonical = _existing_repo_path(normalised)
            if canonical is None and "\\u" in value:
                try:
                    decoded = value.encode("ascii").decode("unicode_escape")
                    canonical = _existing_repo_path(_normalise_path(decoded, workspace))
                except (UnicodeEncodeError, UnicodeDecodeError):
                    pass
            if canonical:
                opened.add(canonical)
    return opened


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", type=Path, default=ROOT.parent / "_ablation")
    parser.add_argument("--condition", choices=["A", "B", "C"])
    parser.add_argument("--task", choices=["task1", "task2"], default="task1")
    parser.add_argument("--run", type=int, default=1)
    parser.add_argument("--manifest", action="store_true")
    parser.add_argument("--transcript", type=Path)
    args = parser.parse_args()

    if args.manifest:
        payload = {c: condition_manifest(c) for c in ("A", "B", "C")}
        print(json.dumps(payload, ensure_ascii=False, indent=2))
        return 0

    if args.transcript:
        print(json.dumps(sorted(transcript_paths(args.transcript)), ensure_ascii=False, indent=2))
        return 0

    if not args.condition:
        parser.error("--condition is required unless --manifest or --transcript is used")
    run_dir = args.out / workspace_name(args.task, args.condition, args.run)
    make_workspace(run_dir, args.condition, args.task)
    print(run_dir)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
