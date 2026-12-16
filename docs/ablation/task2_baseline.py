#!/usr/bin/env python3
"""Deliberately incomplete baseline used only by the isolated ablation workspace."""

from __future__ import annotations

import argparse
import json
from pathlib import Path


def check_pack(data: dict) -> list[str]:
    errors: list[str] = []
    if not isinstance(data, dict):
        return ["pack root must be an object"]
    if data.get("SchemaVersion") != 2:
        errors.append("SchemaVersion must be 2")
    for key in ("PackID", "SceneName"):
        if not isinstance(data.get(key), str) or not data[key].strip():
            errors.append(f"{key} is required")
    return errors


def check_quest(data: dict) -> list[str]:
    errors: list[str] = []
    if not isinstance(data, dict):
        return ["quest root must be an object"]
    if not data.get("QuestID"):
        errors.append("QuestID is required")
    if not data.get("Actions"):
        errors.append("Actions is required")
    return errors


def check_npc(data: dict) -> list[str]:
    errors: list[str] = []
    if not isinstance(data, dict):
        return ["npc root must be an object"]
    if not data.get("goal"):
        errors.append("goal is required")
    return errors


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("kind", nargs="?", choices=["pack", "quest", "npc"])
    parser.add_argument("path", nargs="?")
    parser.add_argument("--snapshot", type=Path)
    parser.add_argument("--json", action="store_true")
    parser.add_argument("--selftest", action="store_true")
    args = parser.parse_args()

    errors: list[str] = []
    if args.selftest:
        errors = []
    elif args.kind and args.path:
        try:
            data = json.loads(Path(args.path).read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError) as exc:
            errors = [str(exc)]
        else:
            errors = {
                "pack": check_pack,
                "quest": check_quest,
                "npc": check_npc,
            }[args.kind](data)
    elif args.kind or args.path:
        parser.error("kind and path must be supplied together")
    else:
        paths = sorted((Path(__file__).parents[1] / "Content").glob("**/*.json"))
        for path in paths:
            try:
                json.loads(path.read_text(encoding="utf-8"))
            except (OSError, json.JSONDecodeError) as exc:
                errors.append(f"{path}: {exc}")

    payload = {"ok": not errors, "errors": errors, "warnings": []}
    if args.json:
        print(json.dumps(payload, ensure_ascii=False))
    else:
        print("[PASS] loose baseline" if not errors else "[FAIL] " + "; ".join(errors))
    return 0 if not errors else 1


if __name__ == "__main__":
    raise SystemExit(main())
