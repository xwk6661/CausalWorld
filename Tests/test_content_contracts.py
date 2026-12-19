from __future__ import annotations

import copy
import json
from pathlib import Path

import pytest

from Scripts.audit import validate_content_packs as contracts


ROOT = Path(__file__).resolve().parents[1]


def load_pack(name: str) -> dict:
    return json.loads((ROOT / "Content" / "Data" / "ContentPacks" / name).read_text(encoding="utf-8"))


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


@pytest.mark.parametrize(
    "name",
    ["BlackRiverTrade.json", "MirehavenAbbey.json", "TownSandbox.json"],
)
def test_real_content_packs_are_strictly_valid(name: str) -> None:
    report = contracts.validate_content_pack(load_pack(name))
    assert report.errors == []


def test_scene_definition_is_strictly_valid() -> None:
    data = json.loads((ROOT / "Content" / "Data" / "SceneDefs" / "MinimalSandbox.json").read_text(encoding="utf-8"))
    assert contracts.validate_content_pack(data).errors == []


def test_blackriver_clerk_hale_is_authority_without_inspect_verb() -> None:
    pack = load_pack("BlackRiverTrade.json")
    hale = next(npc for npc in pack["NPCs"] if npc["NPCID"] == "NPC_ClerkHale")
    assert "EnforceLaw" in hale["Capabilities"]
    assert "InspectTarget" not in hale["AllowedVerbs"]


@pytest.mark.parametrize(
    "mutate, needle",
    [
        (lambda p: p["Zones"][0]["ZoneFlags"].__setitem__("UnknownFlag", "x"), "closed whitelist"),
        (lambda p: p["Props"][0].__setitem__("bConsumeKey", False), "unknown field"),
        (
            lambda p: p["QuestFrames"][0]["Objectives"][0]["InteractionHooks"][0].__setitem__(
                "InvalidationPredicateGroups", []
            ),
            "at least one predicate group",
        ),
        (
            lambda p: p["QuestFrames"][0]["Objectives"][0].__setitem__("CompletionPredicateGroups", []),
            "at least one predicate group",
        ),
        (
            lambda p: p["QuestFrames"][0]["Objectives"][0]["CompletionPredicateGroups"][0]["Predicates"][0].__setitem__(
                "Op", "Magic"
            ),
            "unknown ECWPredicateOp",
        ),
        (lambda p: p["Props"][0].__setitem__("RequiredKeyID", "Item_Missing"), "unknown item"),
        (lambda p: p["NPCs"].append(copy.deepcopy(p["NPCs"][0])), "duplicate ID"),
        (
            lambda p: p["QuestFrames"][0]["Objectives"][0]["InteractionHooks"][0].__setitem__(
                "TargetNPCOrPropID", "NPC_Missing"
            ),
            "unknown entity",
        ),
        (
            lambda p: p["NPCs"][0].__setitem__("NegotiableGrants", "Item_Test"),
            "NegotiableGrants: expected",
        ),
        (
            lambda p: p["Factions"][0].__setitem__("AuthorityCapabilityTags", ["EnforceLaw"]),
            "authority NPCs must declare EnforceLaw",
        ),
        (
            lambda p: p["NPCs"][0].__setitem__(
                "HTNMethods",
                [
                    {
                        "MethodID": "M_Test",
                        "CompoundTaskID": "MaintainRoutine",
                        "OnCompleteEffects": [{"EffectType": "AddGlobalFact", "Unexpected": True}],
                    }
                ],
            ),
            "unknown field",
        ),
        (
            lambda p: p["QuestFrames"][0].__setitem__("NPCStakeHints", {"NPC_Missing": "Hint"}),
            "unknown NPC or faction",
        ),
        (
            lambda p: p["QuestFrames"][0].__setitem__("NPCStakeHints", {"NPC_Test": "  "}),
            "must be non-empty",
        ),
        (
            lambda p: (
                p["QuestFrames"][0]["Objectives"][0]["InteractionHooks"][0]["InvalidationPredicateGroups"][0][
                    "Predicates"
                ][0].__setitem__("Op", "NPCBeliefMatches"),
                p["QuestFrames"][0]["Objectives"][0]["InteractionHooks"][0]["InvalidationPredicateGroups"][0][
                    "Predicates"
                ][0].__setitem__("SubjectID", "NPC_Missing"),
            ),
            "unknown NPC",
        ),
    ],
)
def test_content_pack_negative_cases_fail_closed(mutate, needle: str) -> None:
    pack = minimal_pack()
    mutate(pack)
    errors = "\n".join(contracts.validate_content_pack(pack).errors)
    assert needle in errors


def test_quest_proposal_rejects_belief_write() -> None:
    proposal = {
        "QuestID": "Q_Test",
        "QuestEpoch": 1,
        "SnapshotSeqID": 1,
        "Actions": [{"ActionType": "UpdateNPCBelief", "ObjectiveID": "Obj_Test"}],
    }
    errors = "\n".join(contracts.validate_quest_proposal(proposal).errors)
    assert "must not write NPC beliefs" in errors


def test_quest_proposal_rejects_empty_dynamic_completion() -> None:
    proposal = {
        "QuestID": "Q_Test",
        "Actions": [{"ActionType": "AddDynamicObjective", "ObjectiveID": "Obj_Test", "CompletionPredicateGroups": []}],
    }
    errors = "\n".join(contracts.validate_quest_proposal(proposal).errors)
    assert "at least one predicate group" in errors


def test_quest_proposal_allows_omitted_optional_predicate_groups() -> None:
    proposal = {
        "QuestID": "Q_Test",
        "QuestEpoch": 1,
        "SnapshotSeqID": 1,
        "Actions": [{"ActionType": "SatisfyObjective", "ObjectiveID": "Obj_Test"}],
    }
    assert contracts.validate_quest_proposal(proposal).errors == []


def test_cognitive_proposal_accepts_real_shape() -> None:
    snapshot = contracts.load_cognitive_snapshot(
        {
            "NPCID": "NPC_Test",
            "MemoryEntryIDs": ["Mem_001"],
            "LocalBeliefs": [{"Key": "Belief.Test", "Value": "Fact.Known"}],
            "AllowedTargets": ["NPC_Other"],
        }
    )
    proposal = {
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
        "relation_deltas": [{"target_id": "NPC_Other", "delta": -40}],
        "rumor_policy": "Withhold",
        "motive_boosts": {"InvestigateZone": 50},
        "bark_line": "I saw the ledger.",
        "greeting_brief": "We should talk.",
        "deal_terms": "Bring the ledger.",
    }
    assert contracts.validate_npc_proposal(proposal, snapshot).errors == []


@pytest.mark.parametrize(
    "mutate, needle",
    [
        (lambda p: p["belief_updates"][0].__setitem__("anchor_memory_id", "Mem_Fake"), "snapshot"),
        (lambda p: p["belief_updates"][0].__setitem__("key", "Truth.Leak"), "Belief."),
        (lambda p: p["belief_updates"][0].__setitem__("value", "NPC_Unknown"), "ungrounded"),
        (lambda p: p.__setitem__("rumor_policy", "Lie"), "rumor policy"),
        (lambda p: p["relation_deltas"][0].__setitem__("delta", 41), "[-40, 40]"),
        (lambda p: p.__setitem__("motive_boosts", {"Dance": 1}), "HTN"),
        (lambda p: p["motive_boosts"].__setitem__("TradeRun", 51), "[-50, 50]"),
        (lambda p: p.__setitem__("bark_line", "NPC_Test says hello"), "forbidden meta token"),
    ],
)
def test_cognitive_proposal_negative_cases_fail_closed(mutate, needle: str) -> None:
    snapshot = contracts.load_cognitive_snapshot(
        {
            "NPCID": "NPC_Test",
            "MemoryEntryIDs": ["Mem_001"],
            "LocalBeliefs": [{"Key": "Belief.Test", "Value": "Fact.Known"}],
            "AllowedTargets": ["NPC_Other"],
        }
    )
    proposal = {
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
        "relation_deltas": [{"target_id": "NPC_Other", "delta": -40}],
        "rumor_policy": "Withhold",
        "motive_boosts": {"InvestigateZone": 50},
        "bark_line": "I saw the ledger.",
    }
    mutate(proposal)
    errors = "\n".join(contracts.validate_npc_proposal(proposal, snapshot).errors)
    assert needle in errors


def test_blackriver_core_entities_and_quests_complete() -> None:
    pack = json.loads(
        (ROOT / "Content" / "Data" / "ContentPacks" / "BlackRiverTrade.json").read_text(
            encoding="utf-8"
        )
    )
    assert pack["PackID"] == "BlackRiverTrade"
    assert pack["StartingCoins"] == 80
    assert len(pack["NPCs"]) == 12
    assert len(pack["Props"]) == 10
    assert len(pack["Zones"]) == 5
    assert len(pack["Factions"]) == 4
    assert len(pack["SaveLandmarks"]) == 6

    quest_ids = [q["QuestID"] for q in pack["QuestFrames"]]
    assert quest_ids == [
        "Q1_TradeDispute",
        "Q2_HerbShortage",
        "Q3_SmugglerUndercurrent",
        "Q4_BlackRiverUpheaval",
    ]
    for truth_key in (
        "Truth.Herbs.Destroyed",
        "Truth.CaravanLedger.Destroyed",
        "Truth.BribeNote.Destroyed",
        "Truth.BlackMarketHerbs.Destroyed",
        "Truth.GateUnlocked.Gate_RiverBridge",
        "Truth.GateUnlocked.Gate_SmugglerPier",
    ):
        assert pack["WorldTruth"].get(truth_key) == "false"


def test_blackriver_interaction_rules_and_dialogue_coverage() -> None:
    pack = json.loads(
        (ROOT / "Content" / "Data" / "ContentPacks" / "BlackRiverTrade.json").read_text(
            encoding="utf-8"
        )
    )
    rules = {r["RuleID"]: r for r in pack["InteractionRules"]}
    expected_trades = {
        "Rule_Toma_BuyLockpick": ("NPC_InnkeeperToma", "Item_LockpickSet", 30),
        "Rule_Hale_BribeCharter": ("NPC_ClerkHale", "Item_TradeCharter", 50),
        "Rule_Maren_GrantSmuggleToken": ("NPC_DockBossMaren", "Item_SmuggleToken", 40),
    }
    for rule_id, (npc_id, reward_item, coin_cost) in expected_trades.items():
        assert rule_id in rules, f"missing InteractionRule {rule_id}"
        rule = rules[rule_id]
        assert rule["ActorNPCID"] == npc_id
        effects = rule["Effects"]
        assert any(
            e.get("EffectType") == "RemoveItem"
            and e.get("TargetID") == "Item_PlayerCoins"
            and e.get("IntValue") == coin_cost
            for e in effects
        ), rule_id
        assert any(
            e.get("EffectType") == "AddItem"
            and e.get("TargetID") == reward_item
            and e.get("IntValue") == 1
            for e in effects
        ), rule_id

    npc_ids = {n["NPCID"] for n in pack["NPCs"]}
    dialogue_speakers = {d["SpeakerID"] for d in pack["DialogueRules"] if d.get("SpeakerID")}
    assert npc_ids.issubset(dialogue_speakers), f"NPCs missing dialogue rules: {npc_ids - dialogue_speakers}"


def test_blackriver_validator_rejects_broken_cross_refs() -> None:
    pack = json.loads(
        (ROOT / "Content" / "Data" / "ContentPacks" / "BlackRiverTrade.json").read_text(
            encoding="utf-8"
        )
    )
    broken = copy.deepcopy(pack)
    broken["DialogueRules"][0]["SpeakerID"] = "NPC_NonExistentGhost"
    broken["QuestFrames"][0]["WatchedFacts"].append("Truth.NonExistentFlag")
    report = contracts.validate_content_pack(broken)
    assert not report.ok
    assert any("ContentPack.DialogueRules[0].SpeakerID" in err for err in report.errors)
    assert any("ContentPack.QuestFrames[0].WatchedFacts[" in err for err in report.errors)


def test_blackriver_validator_rejects_unknown_item_references() -> None:
    pack = json.loads(
        (ROOT / "Content" / "Data" / "ContentPacks" / "BlackRiverTrade.json").read_text(
            encoding="utf-8"
        )
    )
    broken = copy.deepcopy(pack)
    for rule in broken["InteractionRules"]:
        for effect in rule["Effects"]:
            if effect.get("EffectType") == "AddItem":
                effect["TargetID"] = "Item_NonExistentGhost"
    report = contracts.validate_content_pack(broken)
    assert not report.ok
    assert any("InteractionRules" in err and "unknown item" in err for err in report.errors)

    broken_quest = copy.deepcopy(pack)
    broken_quest["QuestFrames"][0]["KeyItemTags"] = ["Item_NonExistentGhost"]
    quest_report = contracts.validate_content_pack(broken_quest)
    assert not quest_report.ok
    assert any("KeyItemTags" in err and "unknown item" in err for err in quest_report.errors)
