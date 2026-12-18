from __future__ import annotations

from pathlib import Path

from Scripts.audit import validate_content_packs as contracts


ROOT = Path(__file__).resolve().parents[1]


def test_all_repository_json_is_parseable_and_content_packs_validate() -> None:
    for path in sorted((ROOT / "Content").rglob("*.json")):
        report = contracts.validate_file("pack", path)
        if path.parent.name in {"ContentPacks", "SceneDefs"}:
            assert report.errors == [], path


def test_optional_predicate_groups_are_omittable_but_never_silently_malformed() -> None:
    base = {
        "QuestID": "Q_Test",
        "QuestEpoch": 1,
        "SnapshotSeqID": 1,
        "Actions": [{"ActionType": "SatisfyObjective", "ObjectiveID": "Obj_Test"}],
    }
    assert contracts.validate_quest_proposal(base).errors == []
    malformed = {**base, "Actions": [{**base["Actions"][0], "CompletionPredicateGroups": {}}]}
    assert "expected array of predicate groups" in "\n".join(
        contracts.validate_quest_proposal(malformed).errors
    )


def test_dynamic_objective_still_requires_a_completion_group() -> None:
    proposal = {
        "QuestID": "Q_Test",
        "Actions": [{"ActionType": "AddDynamicObjective", "ObjectiveID": "Obj_Test"}],
    }
    assert "must contain at least one predicate group" in "\n".join(
        contracts.validate_quest_proposal(proposal).errors
    )


def test_selftest_covers_clean_and_malformed_protocol_inputs() -> None:
    report = contracts.selftest()
    assert report.errors == []
