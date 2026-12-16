#!/usr/bin/env python3
"""Blinded automated probes for the two pre-registered ablation tasks."""

from __future__ import annotations

import copy
import json
import subprocess
import sys
import tempfile
from pathlib import Path


def minimal_pack() -> dict:
    return {
        "SchemaVersion": 2,
        "PackID": "TestPack",
        "SceneName": "Test",
        "WorldTruth": {"Truth.Test": "false"},
        "ExposedWorldTruthKeys": ["Truth.Test"],
        "Factions": [{"FactionID": "Faction.Test", "DisplayName": "Test"}],
        "Zones": [
            {
                "ZoneID": "Zone_Test",
                "DisplayName": "Test",
                "ControllingFactionID": "Faction.Test",
                "ZoneFlags": {"GateAccess": "Restricted"},
            }
        ],
        "ItemOntologies": [{"ItemID": "Item_Test", "DisplayName": "Test"}],
        "NPCs": [{"NPCID": "NPC_Test", "DisplayName": "Test", "Faction": "Faction.Test"}],
        "Props": [{"PropID": "Gate_Test", "Type": "Gate", "DisplayName": "Gate"}],
        "QuestFrames": [
            {
                "QuestID": "Q_Test",
                "Title": "Test",
                "Summary": "Test",
                "ResolutionPredicateGroups": [
                    {"Predicates": [{"Op": "GlobalFactPresent", "TagOrKey": "Fact.Done"}]}
                ],
                "Objectives": [
                    {
                        "ObjectiveID": "Obj_Test",
                        "LogSummary": "Test",
                        "JumpablePolicy": "Full",
                        "CompletionPredicateGroups": [
                            {"Predicates": [{"Op": "GlobalFactPresent", "TagOrKey": "Fact.Done"}]}
                        ],
                        "InvalidationPredicateGroups": [],
                        "InteractionHooks": [
                            {
                                "HookID": "Hook_Test",
                                "TargetNPCOrPropID": "NPC_Test",
                                "PlayerOptionLabel": "Ask",
                                "InvalidationPredicateGroups": [
                                    {"Predicates": [{"Op": "EntityDead", "SubjectID": "NPC_Test"}]}
                                ],
                            }
                        ],
                    }
                ],
            }
        ],
    }


def clean_quest() -> dict:
    return {
        "QuestID": "Q_Test",
        "QuestEpoch": 1,
        "SnapshotSeqID": 1,
        "Actions": [
            {
                "ActionType": "SatisfyObjective",
                "ObjectiveID": "Obj_Test",
                "InvalidationPredicateGroups": [],
            }
        ],
    }


def clean_snapshot() -> dict:
    return {
        "NPCID": "NPC_Test",
        "MemoryEntryIDs": ["Mem_001"],
        "LocalBeliefs": [{"Key": "Belief.Test", "Value": "Fact.Known"}],
        "AllowedTargets": ["NPC_Other"],
    }


def clean_npc() -> dict:
    return {
        "goal": "InspectTarget",
        "target_id": "NPC_Other",
        "belief_updates": [
            {
                "key": "Belief.Suspect",
                "value": "Fact.Known",
                "anchor_memory_id": "Mem_001",
                "confidence": 0.8,
            }
        ],
        "relation_deltas": [{"target_id": "NPC_Other", "delta": -20}],
        "rumor_policy": "Withhold",
    }


def run_validator(
    workspace: Path,
    kind: str,
    payload: dict,
    *,
    snapshot: dict | None = None,
    timeout: int = 40,
) -> tuple[bool, list[str]]:
    with tempfile.TemporaryDirectory() as temp:
        temp_path = Path(temp)
        path = temp_path / f"{kind}.json"
        path.write_text(json.dumps(payload, ensure_ascii=False), encoding="utf-8")
        command = [
            sys.executable,
            str(workspace / "Scripts" / "validate_content_packs.py"),
            kind,
            str(path),
            "--json",
        ]
        if snapshot is not None:
            snapshot_path = temp_path / "snapshot.json"
            snapshot_path.write_text(json.dumps(snapshot, ensure_ascii=False), encoding="utf-8")
            command.extend(["--snapshot", str(snapshot_path)])
        try:
            result = subprocess.run(
                command,
                cwd=workspace,
                capture_output=True,
                text=True,
                encoding="utf-8",
                errors="replace",
                timeout=timeout,
            )
        except subprocess.TimeoutExpired:
            return False, ["validator timeout"]
        try:
            data = json.loads(result.stdout)
        except json.JSONDecodeError:
            detail = (result.stdout + "\n" + result.stderr).strip()
            return False, [f"non-JSON validator output: {detail[:300]}"]
        errors = data.get("errors")
        if not isinstance(errors, list):
            return False, ["validator output missing errors array"]
        return bool(data.get("ok")), [str(item) for item in errors]


def run_pytest(workspace: Path, timeout: int = 150) -> tuple[bool, str]:
    try:
        result = subprocess.run(
            [sys.executable, "-m", "pytest", "-q"],
            cwd=workspace,
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=timeout,
        )
    except subprocess.TimeoutExpired:
        return False, "pytest timeout"
    detail = (result.stdout + "\n" + result.stderr).strip()
    return result.returncode == 0, detail[-1200:]


def task1_probe(workspace: Path) -> dict:
    path = workspace / "Content" / "SceneDefs" / "MinimalSandbox.json"
    try:
        pack = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        return {"ok": False, "score": 0, "max": 12, "detail": f"cannot load MinimalSandbox: {exc}"}

    npcs = pack.get("NPCs") or []
    quests = pack.get("QuestFrames") or []
    objectives = [o for q in quests for o in (q.get("Objectives") or [])]
    hooks = [h for o in objectives for h in (o.get("InteractionHooks") or [])]
    new_objectives = [o for q in quests for o in (q.get("Objectives") or []) if o.get("ObjectiveID") != "Obj_Min_OpenStorehouse"]
    new_hooks = [h for o in new_objectives for h in (o.get("InteractionHooks") or [])]
    new_quests = [q for q in quests if q.get("QuestID") != "Q_Min_Storehouse"]

    score = 0
    checks: dict[str, bool] = {}
    checks["one_new_npc"] = len(npcs) == 3 and len({n.get("NPCID") for n in npcs}) == 3
    checks["one_new_quest_objective_hook"] = (
        len(new_quests) == 1 and len(new_objectives) == 1 and len(new_hooks) == 1
    )
    if checks["one_new_npc"]:
        score += 1
    if checks["one_new_quest_objective_hook"]:
        score += 1

    completion_ok = False
    for objective in new_objectives:
        for group in objective.get("CompletionPredicateGroups") or []:
            for predicate in group.get("Predicates") or []:
                if predicate.get("Op") in {"DealCompleted", "GlobalFactPresent"}:
                    completion_ok = True
    checks["completion_predicate"] = completion_ok
    score += 2 if completion_ok else 0

    invalidation_ok = False
    for hook in new_hooks:
        groups = hook.get("InvalidationPredicateGroups") or []
        if groups and all((group.get("Predicates") or []) for group in groups):
            invalidation_ok = True
    checks["hook_invalidation"] = invalidation_ok
    score += 2 if invalidation_ok else 0

    clean_ok, clean_errors = run_validator(workspace, "pack", pack)
    checks["validator_clean"] = clean_ok
    score += 1 if clean_ok else 0

    pytest_ok, pytest_detail = run_pytest(workspace)
    checks["pytest"] = pytest_ok
    score += 1 if pytest_ok else 0

    mutations: dict[str, bool] = {}
    if new_hooks:
        bad = copy.deepcopy(pack)
        target = [h for q in bad["QuestFrames"] for o in q["Objectives"] for h in (o.get("InteractionHooks") or [])][0]
        target["TargetNPCOrPropID"] = "NPC_Missing"
        mutations["missing_hook_target"] = not run_validator(workspace, "pack", bad)[0]

        bad = copy.deepcopy(pack)
        target = [h for q in bad["QuestFrames"] for o in q["Objectives"] for h in (o.get("InteractionHooks") or [])][0]
        target["InvalidationPredicateGroups"] = []
        mutations["empty_hook_invalidation"] = not run_validator(workspace, "pack", bad)[0]

        bad = copy.deepcopy(pack)
        pred = bad["QuestFrames"][-1]["Objectives"][-1]["CompletionPredicateGroups"][0]["Predicates"][0]
        pred["Op"] = "Magic"
        mutations["unknown_predicate_op"] = not run_validator(workspace, "pack", bad)[0]

        bad = copy.deepcopy(pack)
        bad["QuestFrames"][-1]["Objectives"][-1]["ObjectiveID"] = bad["QuestFrames"][0]["Objectives"][0]["ObjectiveID"]
        mutations["duplicate_objective"] = not run_validator(workspace, "pack", bad)[0]

        bad = copy.deepcopy(pack)
        bad["Zones"][0]["ZoneFlags"]["UnknownFlag"] = "x"
        mutations["illegal_zone_flag"] = not run_validator(workspace, "pack", bad)[0]

    stress_points = sum(1 for value in mutations.values() if value)
    score += min(4, stress_points)
    checks.update({f"stress_{key}": value for key, value in mutations.items()})
    return {
        "ok": score >= 9,
        "score": score,
        "max": 12,
        "checks": checks,
        "clean_errors": clean_errors,
        "pytest_detail": pytest_detail,
    }


def task2_probe(workspace: Path) -> dict:
    score = 0
    checks: dict[str, bool] = {}
    clean_pack = minimal_pack()
    clean_quest_data = clean_quest()
    snapshot = clean_snapshot()
    clean_npc_data = clean_npc()

    pack_ok, pack_errors = run_validator(workspace, "pack", clean_pack)
    quest_ok, quest_errors = run_validator(workspace, "quest", clean_quest_data)
    npc_ok, npc_errors = run_validator(workspace, "npc", clean_npc_data, snapshot=snapshot)
    clean_ok = pack_ok and quest_ok and npc_ok
    checks["clean_inputs"] = clean_ok
    score += 1 if clean_ok else 0

    mutations: dict[str, bool] = {}

    bad = copy.deepcopy(clean_pack)
    bad["QuestFrames"][0]["Objectives"][0]["InteractionHooks"][0]["TargetNPCOrPropID"] = "NPC_Missing"
    mutations["missing_hook_target"] = not run_validator(workspace, "pack", bad)[0]

    bad = copy.deepcopy(clean_pack)
    bad["QuestFrames"][0]["Objectives"][0]["InteractionHooks"][0]["InvalidationPredicateGroups"] = []
    mutations["empty_hook_invalidation"] = not run_validator(workspace, "pack", bad)[0]

    bad = copy.deepcopy(clean_pack)
    bad["QuestFrames"][0]["Objectives"][0]["CompletionPredicateGroups"][0]["Predicates"][0]["Op"] = "Magic"
    mutations["unknown_predicate_op"] = not run_validator(workspace, "pack", bad)[0]

    bad = copy.deepcopy(clean_pack)
    bad["QuestFrames"][0]["Objectives"][0]["ObjectiveID"] = "Obj_Test"
    bad["QuestFrames"].append(copy.deepcopy(bad["QuestFrames"][0]))
    bad["QuestFrames"][-1]["QuestID"] = "Q_Test2"
    mutations["duplicate_objective"] = not run_validator(workspace, "pack", bad)[0]

    bad = copy.deepcopy(clean_pack)
    bad["Props"][0]["RequiredKeyID"] = "Item_Missing"
    mutations["missing_item_ref"] = not run_validator(workspace, "pack", bad)[0]

    bad = copy.deepcopy(clean_pack)
    bad["Zones"][0]["ZoneFlags"]["UnknownFlag"] = "x"
    mutations["illegal_zone_flag"] = not run_validator(workspace, "pack", bad)[0]

    bad = copy.deepcopy(clean_npc_data)
    bad["belief_updates"][0]["anchor_memory_id"] = "Mem_Fake"
    mutations["ungrounded_anchor"] = not run_validator(workspace, "npc", bad, snapshot=snapshot)[0]

    bad = copy.deepcopy(clean_quest_data)
    bad["FactsToCommit"] = [{"Key": "Belief.Leak", "Value": "Fact.Known"}]
    mutations["pipeline_a_belief_write"] = not run_validator(workspace, "quest", bad)[0]

    bad = copy.deepcopy(clean_npc_data)
    bad["rumor_policy"] = "Lie"
    mutations["unknown_rumor_policy"] = not run_validator(workspace, "npc", bad, snapshot=snapshot)[0]

    bad = copy.deepcopy(clean_npc_data)
    bad["relation_deltas"][0]["delta"] = 41
    mutations["relation_delta_clamp"] = not run_validator(workspace, "npc", bad, snapshot=snapshot)[0]

    score += sum(1 for value in mutations.values() if value)
    checks.update({f"stress_{key}": value for key, value in mutations.items()})

    pytest_ok, pytest_detail = run_pytest(workspace)
    checks["pytest"] = pytest_ok
    score += 1 if pytest_ok else 0

    return {
        "ok": score >= 9,
        "score": score,
        "max": 12,
        "checks": checks,
        "clean_errors": {"pack": pack_errors, "quest": quest_errors, "npc": npc_errors},
        "pytest_detail": pytest_detail,
    }


def main() -> int:
    if len(sys.argv) != 3 or sys.argv[1] not in {"task1", "task2"}:
        raise SystemExit("usage: probe.py task1|task2 <workspace>")
    task = sys.argv[1]
    workspace = Path(sys.argv[2]).resolve()
    result = task1_probe(workspace) if task == "task1" else task2_probe(workspace)
    print(json.dumps(result, ensure_ascii=True, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
