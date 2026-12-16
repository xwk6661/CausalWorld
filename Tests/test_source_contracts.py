from __future__ import annotations

import re
from pathlib import Path

from Scripts import validate_content_packs as contracts


ROOT = Path(__file__).resolve().parents[1]


def source(path: str) -> str:
    return (ROOT / path).read_text(encoding="utf-8")


def code_without_comments(path: str) -> str:
    content = source(path)
    content = re.sub(r"/\*.*?\*/", "", content, flags=re.S)
    return re.sub(r"//.*", "", content)


def enum_values(path: str, enum_name: str) -> set[str]:
    text = source(path)
    match = re.search(
        rf"enum\s+class\s+{re.escape(enum_name)}\s*:\s*uint8\s*\{{(.*?)\}};",
        text,
        re.S,
    )
    assert match, f"{enum_name} not found in {path}"
    body = re.sub(r"/\*.*?\*/", "", match.group(1), flags=re.S)
    body = re.sub(r"//.*", "", body)
    return set(re.findall(r"^\s*([A-Za-z_]\w*)\s*(?:UMETA|,)", body, re.M))


def test_predicate_ops_match_cpp() -> None:
    assert contracts.PREDICATE_OPS == enum_values(
        "Source/CausalWorld/Public/Core/CWGameplayTypes.h", "ECWPredicateOp"
    )


def test_quest_actions_match_cpp() -> None:
    assert contracts.QUEST_ACTIONS == enum_values(
        "Source/CausalWorld/Public/Core/CWGameplayTypes.h", "ECWQuestMutationActionType"
    )


def test_cognitive_goals_match_cpp() -> None:
    assert contracts.COGNITIVE_GOALS == enum_values(
        "Source/CausalWorld/Public/AI/CWCognitiveTypes.h", "ECWCognitiveGoal"
    )


def test_rumor_policies_match_cpp() -> None:
    assert contracts.RUMOR_POLICIES == enum_values(
        "Source/CausalWorld/Public/AI/CWCognitiveTypes.h", "ECWRumorStrategy"
    )


def test_htn_tasks_match_cpp() -> None:
    cpp_values = enum_values("Source/CausalWorld/Public/AI/CWHTNTypes.h", "ECWHTNCompoundTask")
    assert cpp_values <= contracts.HTN_TASKS
    aliases = {"LockOrGuardZone", "Investigate", "ReportEvent", "ConfrontNPC"}
    assert contracts.HTN_TASKS - cpp_values == aliases


def test_zone_flags_match_cpp_whitelist() -> None:
    text = source("Source/CausalWorld/Private/Interaction/CWActionValidatorQuest.cpp")
    match = re.search(r"GValidZoneFlagKeys\[\].*?\{(.*?)\};", text, re.S)
    assert match, "zone flag whitelist not found"
    cpp_values = set(re.findall(r'TEXT\("([^"]+)"\)', match.group(1)))
    assert cpp_values == contracts.ZONE_FLAGS


def test_jump_policies_match_cpp() -> None:
    assert contracts.JUMP_POLICIES == enum_values(
        "Source/CausalWorld/Public/Core/CWGameplayTypes.h", "ECWJumpablePolicy"
    )


def test_line_limits_match_cpp() -> None:
    text = source("Source/CausalWorld/Private/Interaction/CWActionValidatorCognitive.cpp")
    assert "SanitizeCognitiveLine(Proposal.DealProposalTerms, 64" in text
    assert "SanitizeCognitiveLine(Proposal.BarkLine, 32" in text
    assert "SanitizeCognitiveLine(Proposal.GreetingBrief, 50" in text


def test_protocol_budget_constants_match_cpp() -> None:
    arbiter = source("Source/CausalWorld/Private/AI/CWQuestArbiterService.cpp")
    strategy = source("Source/CausalWorld/Private/AI/CWNPCStrategyServiceInternal.h")
    assert "ArbiterMaxTokens = 1536" in arbiter
    assert "MaxInFlightConcurrent = 2" in arbiter
    assert "MaxInFlightConcurrent = 4" in strategy
    assert "BaseSessionSoftBudgetCap = 24" in strategy
    assert "MaxCorrectionRetries = 1" in strategy
    assert "MaxReplayCacheEntries = 64" in strategy


def test_real_pipeline_shapes_are_present_in_cpp() -> None:
    cognitive = source("Source/CausalWorld/Private/Interaction/CWActionValidatorCognitive.cpp")
    for field in (
        "goal",
        "target_id",
        "evidence_tag",
        "belief_updates",
        "anchor_memory_id",
        "relation_deltas",
        "bark_line",
        "greeting_brief",
        "rumor_policy",
        "motive_boosts",
        "deal_terms",
    ):
        assert f'TEXT("{field}")' in cognitive
    quest = source("Source/CausalWorld/Private/Interaction/CWActionValidatorQuest.cpp")
    for field in (
        "QuestID",
        "QuestEpoch",
        "SnapshotSeqID",
        "Actions",
        "CrossQuestSignals",
        "VisibilityHooks",
        "FactsToCommit",
        "InvalidationPredicateGroups",
        "CompletionPredicateGroups",
    ):
        assert f'TEXT("{field}")' in quest


def test_world_state_authority_boundary_is_not_widened() -> None:
    state = code_without_comments("Source/CausalWorld/Public/Simulation/CWWorldState.h")
    match = re.search(r"class\s+CAUSALWORLD_API\s+UCWWorldState\b(.*?)\n\};", state, re.S)
    assert match, "UCWWorldState class not found"
    class_body = match.group(1)
    friends = set(re.findall(r"\bfriend\s+class\s+(\w+)\s*;", class_body))
    assert friends == {"UCWWorldSimulation", "UCWWorldStateSerializer"}

    private_pos = class_body.find("\nprivate:")
    assert private_pos >= 0, "the state ledger must be private"
    public_positions = [match.start() for match in re.finditer(r"\npublic:", class_body)]
    assert all(position < private_pos for position in public_positions), (
        "state storage must not be exposed by a public section after the ledger"
    )


def test_retired_subsystems_are_not_implemented() -> None:
    retired = {
        "CWCognitiveScheduler",
        "CWDeclarativeQuestSubsystem",
        "ECWOfferTray",
        "FCWTopicCard",
        "DialogueScriptRelativePath",
    }
    hits: list[str] = []
    for path in sorted((ROOT / "Source").rglob("*")):
        if path.suffix not in {".h", ".cpp", ".inl"}:
            continue
        content = source(path.relative_to(ROOT).as_posix())
        content = re.sub(r"/\*.*?\*/", "", content, flags=re.S)
        content = re.sub(r"//.*", "", content)
        for identifier in retired:
            if re.search(rf"\b{re.escape(identifier)}\b", content):
                hits.append(f"{path.relative_to(ROOT)}: {identifier}")
    assert hits == []


def test_protocol_failures_have_deterministic_fallbacks() -> None:
    strategy = code_without_comments(
        "Source/CausalWorld/Private/AI/CWNPCStrategyServicePipeline.cpp"
    )
    arbiter = code_without_comments("Source/CausalWorld/Private/AI/CWQuestArbiterService.cpp")
    assert strategy.count("EvaluateDeterministicUtilityPlan(Snapshot)") >= 4
    for mode_or_failure in ("DeterministicUtility", "bCircuitOpen", "!bHasApiKey"):
        assert mode_or_failure in strategy
    assert "DeterministicUtility" in arbiter
    assert "bCircuitOpen" in arbiter
    assert "!bHasApiKey" in arbiter
