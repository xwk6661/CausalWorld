#!/usr/bin/env python3
"""Generate reproducible file and statement inventories for the context audit."""

from __future__ import annotations

import csv
import hashlib
import json
import re
import subprocess
from collections import Counter
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
ARCHIVE_PREFIX = "docs/Z_历史归档/"
OUTPUT = ROOT / "docs"
# Pre-audit master commit holding the original context documents.
ORIGINAL_BASELINE = "ffaf2b56e78263f58922f362e9f9fb0350ad0a78"


def posix(path: Path) -> str:
    return path.relative_to(ROOT).as_posix()


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def in_original_scope(path: str) -> bool:
    if path.startswith(("_archive_local/", ARCHIVE_PREFIX)):
        return False
    return (
        path in {"AGENTS.md", "README.md", "docs/README.md"}
        or path.startswith(("docs/A_人类导读/", "docs/B_工程规约/", "docs/UI_Overhaul_v3/"))
        or path.startswith(".workbuddy/memory/")
        or path.endswith("SKILL.md")
        or "/.cursor/rules/" in path
    ) and Path(path).suffix.lower() in {".md", ".mdc", ".txt", ".rst", ".adoc"}


def current_active_paths() -> set[str]:
    paths = {
        "AGENTS.md",
        "README.md",
    }
    return {path for path in paths if (ROOT / path).exists()}


def conditions(path: str) -> str:
    if path == "AGENTS.md":
        return "ABC"
    if path == "README.md":
        return "AB"
    if path.startswith(("docs/A_人类导读/", "docs/B_工程规约/")):
        return "A"
    if path.startswith(".workbuddy/memory/"):
        return "A"
    return "-"


def original_text(path: str) -> str | None:
    raw = None
    for revision in (ORIGINAL_BASELINE, "HEAD"):
        tracked = subprocess.run(
            ["git", "show", f"{revision}:{path}"],
            cwd=ROOT,
            capture_output=True,
        )
        if tracked.returncode == 0:
            raw = tracked.stdout
            break
    if raw is not None:
        for encoding in ("utf-8", "gb18030"):
            try:
                text = raw.decode(encoding)
            except UnicodeDecodeError:
                continue
            if "\ufffd" not in text:
                return text
        return raw.decode("utf-8", errors="replace")
    current = ROOT / path
    if current.exists():
        return current.read_text(encoding="utf-8", errors="replace")
    return None


def normalise_statement(value: str) -> str:
    value = re.sub(r"^\s*(?:[-*+]|\d+\.)\s+", "", value)
    value = re.sub(r"^\s*>\s*", "", value)
    value = value.replace("`", "").replace("**", "")
    value = re.sub(r"^\s*(?:```|~~~)[A-Za-z0-9_-]*\s*$", "", value)
    return re.sub(r"\s+", " ", value).strip()


CODE_REFERENCE = re.compile(
    r"(?:Source/|Scripts/|Tests/|Content/|Run_[A-Za-z_]+\.bat|\.cpp\b|\.h\b|"
    r"\b(?:UCW|FCW|ECW)[A-Za-z0-9_]+|\b[a-z]+_[a-z0-9_]+\b|\b[A-Z][a-z]+[A-Z][A-Za-z]+\b)"
)
SCHEMA_FACT = re.compile(
    r"(?i)(?:\b(?:field|fields|schema|enum|enumeration|type|types|capacity|constant|"
    r"whitelist|parser|serializer|payload|json|budget|timeout|retry|limit|clamp)\b|"
    r"字段|枚举|类型|容量|常量|白名单|解析器|序列化|上限|预算|超时|重试|截断)"
)
COMMAND = re.compile(r"(?i)^\s*(?:python|git|pwsh|powershell|\./|\w:\\|```)")
NORMATIVE = re.compile(
    r"(?i)(?:\bMUST(?:\s+NOT)?\b|\bshall\b|\brequired?\b|\bonly\b|必须|禁止|不得|只允许|"
    r"至少|否则|应(?:当)?|不可|不得|强制)"
)
SUBJECTIVE = re.compile(
    r"(?i)(?:为什么|取舍|哲学|判断|偏好|可读|值得|合适|推荐|如果|可能|建议|原则|导向|体验|"
    r"\bprefer\b|\bjudg(?:e)?ment\b|\bwhy\b|\bmaintainable\b)"
)


def classify(statement: str, duplicate: bool) -> tuple[str, str]:
    if SUBJECTIVE.search(statement) and not NORMATIVE.search(statement):
        return "judgment", "retain only if blind ablation shows value; use minimal wording"
    if duplicate:
        return "duplicate_code", "same statement appears in another document; keep one generated source"
    if COMMAND.match(statement):
        return "duplicate_code", "executable command is owned by the script or CI entry point"
    if CODE_REFERENCE.search(statement) or SCHEMA_FACT.search(statement):
        return "duplicate_code", "symbol/path/schema fact is owned by source, type, or validator"
    if NORMATIVE.search(statement):
        return "mechanism", "encode as parser rule, validator case, lint check, or contract test"
    return "judgment", "retain only if blind ablation shows value; use minimal wording"


def main() -> int:
    old_inventory_path = ROOT / "docs" / "agent_context_inventory.csv"
    old_rows = list(csv.DictReader(old_inventory_path.open(encoding="utf-8-sig", newline="")))
    old = {row["Path"].replace("\\", "/"): row for row in old_rows}
    scope = sorted({path for path in old if in_original_scope(path)} | current_active_paths())
    scope_set = set(scope)
    active = current_active_paths()

    statements: list[tuple[str, int, str, str, str, str]] = []
    duplicate_count: Counter[str] = Counter()
    by_file: dict[str, list[tuple[int, str]]] = {}
    for path in scope:
        text = original_text(path)
        if text is None:
            continue
        rows: list[tuple[int, str]] = []
        for number, raw in enumerate(text.splitlines(), 1):
            statement = normalise_statement(raw)
            if not statement or re.fullmatch(r"[-:| ]+", statement):
                continue
            rows.append((number, statement))
            if len(statement) >= 24:
                duplicate_count[statement] += 1
        by_file[path] = rows

    current_statements: set[str] = set()
    for path in active:
        for raw in (ROOT / path).read_text(encoding="utf-8", errors="replace").splitlines():
            statement = normalise_statement(raw)
            if statement:
                current_statements.add(statement)

    for path in scope:
        for number, statement in by_file.get(path, []):
            category, mechanism = classify(statement, duplicate_count[statement] > 1)
            action = (
                "retained_in_active_context"
                if path in active and statement in current_statements
                else "removed_from_active_context"
            )
            statements.append((path, number, category, mechanism, action, statement))

    with (OUTPUT / "agent_context_statements.csv").open(
        "w", encoding="utf-8-sig", newline=""
    ) as handle:
        writer = csv.writer(handle)
        writer.writerow(
            ["OriginalPath", "Line", "Class", "Mechanism", "Action", "Statement"]
        )
        writer.writerows(statements)

    file_rows: list[list[object]] = []
    for path in scope:
        original = old.get(path)
        original_bytes = int(original["Bytes"]) if original else None
        current_path = ROOT / path
        if current_path.exists():
            current_raw = current_path.read_bytes().replace(b"\r\n", b"\n")
            current_bytes = len(current_raw)
            current_lines = current_raw.count(b"\n") + (1 if current_raw else 0)
        else:
            current_bytes = 0
            current_lines = 0
        status = "archived_inactive"
        if path in active:
            status = (
                "active_pruned"
                if original_bytes is not None and current_bytes < original_bytes
                else "active_retained"
            )
        elif not path.startswith(("docs/A_", "docs/B_", "docs/UI_")) and current_bytes:
            status = "inactive_supporting_text"
        authority = "Source/ + Tests/"
        if path.startswith(("docs/A_", "docs/UI_", ".workbuddy/")):
            authority = "human context / blind-ablation candidate"
        elif current_path.exists() and path.startswith("docs/B_"):
            authority = "tests and source pointer"
        file_rows.append(
            [
                path,
                original_bytes,
                current_bytes,
                current_lines,
                status,
                conditions(path),
                authority,
            ]
        )
    with (OUTPUT / "agent_context_files.csv").open(
        "w", encoding="utf-8-sig", newline=""
    ) as handle:
        writer = csv.writer(handle)
        writer.writerow(
            [
                "Path",
                "OriginalBytes",
                "CurrentActiveBytes",
                "CurrentLines",
                "Status",
                "UsedByConditions",
                "AuthorityAfterAudit",
            ]
        )
        writer.writerows(file_rows)

    summary = {
        "files_in_scope": len(scope),
        "original_bytes": sum(int(row[1] or 0) for row in file_rows if row[0] in scope_set),
        "current_active_bytes": sum(
            int(row[2]) for row in file_rows if row[4] in {"active_retained", "active_pruned"}
        ),
        "statements": len(statements),
        "classes": dict(Counter(row[2] for row in statements)),
        "actions": dict(Counter(row[4] for row in statements)),
        "skills": 0,
        "cursor_rule_files": 0,
    }
    (OUTPUT / "agent_context_audit_summary.json").write_text(
        json.dumps(summary, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )
    print(json.dumps(summary, ensure_ascii=False, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
