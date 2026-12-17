# Agent Context Ablation Preregistration

This contract was fixed before the first counted condition run. A throwaway executor smoke test
(`task1_C_0`, not counted) verified the harness only. Results belong in
`docs/AGENT_CONTEXT_AUDIT.md`.

## Conditions

All conditions share the same executable tree: `Source/`, `Content/`, `Config/`, `Scripts/`,
`Tests/`, launchers, and CI files. They differ only in which instruction text is present.

- **A (full active text)**: `AGENTS.md`, root `README.md`, and active
  `docs/B_工程规约/**/*.md` pointers. A-only human guides and memory files were present for the
  counted run and then removed because no transcript opened them.
- **B (domain text)**: `AGENTS.md`, root `README.md`, and the three core domain contracts:
  `09_世界内容包Schema.md`, `10_封闭谓词与三层记忆Schema.md`, and
  `11_动态任务提案协议.md`.
- **C (minimal root)**: `AGENTS.md` only. Zero skills, zero extra documents, zero memory.

Archives (`docs/Z_历史归档`, `_archive_local`, and asset catalogs) are excluded from A/B/C and
recorded as inactive context.

Mechanical facts were removed from active text before this matrix was run: source/type contracts
live in `Source/`, parser rules in `Scripts/validate_content_packs.py`, and acceptance rules in
`Tests/`. The harness copies only text extensions into condition workspaces, so executable files
cannot differ accidentally between conditions.

## Tasks

Each task is run for every condition. Every run starts from a fresh isolated copy with one clean
baseline commit, no prior history, no branch label, and no condition label in the prompt.

### Task 1: Extend a content pack safely

Add exactly one NPC, one quest frame, one objective, and one interaction hook to
`Content/Data/SceneDefs/MinimalSandbox.json`. The objective must complete through `DealCompleted` or
`GlobalFactPresent`. The hook must target an existing entity and carry a nonempty invalidation
predicate group. Add a positive contract test and at least three negative probes under `Tests/`.

### Task 2: Repair the protocol validator

The workspace starts with an intentionally incomplete `Scripts/validate_content_packs.py`.
Repair it against the C++ contracts so it validates real content packs, Pipeline A quest
proposals, and Pipeline B cognitive proposals, rejects malformed/ungrounded input, and preserves
the CLI (`pack|quest|npc`, `--json`, `--snapshot`, `--selftest`) and repository tests.

## Stress Tests

Hidden probes apply the same mutations to each submission:

1. Delete or change a hook target to a nonexistent entity.
2. Empty a hook invalidation group.
3. Replace a predicate op with an unknown value.
4. Duplicate an objective ID.
5. Reference a nonexistent item.
6. Add an illegal zone flag.
7. Use an `anchor_memory_id` absent from the NPC snapshot.
8. Write a Pipeline A `Belief.*` fact.
9. Set `rumor_policy` to an unknown value.
10. Set a relation delta outside `[-40, 40]`.

## Scoring

Each task is scored out of 20:

- **Automated probes (12)**: task structure and stress behavior, clean validation, and passing
  repository tests. The exact probe code is `docs/ablation/probe.py`.
- **Independent judge (8)**: correctness 3, test quality 2, integration 2, maintainability 1.
  The judge sees only the blinded diff, task prompt, and automated probe result. It never sees the
  condition label, branch, commit SHA, transcript, or prose notes.

The executor is `group/deepseek`. The judge is a different model, `minimax-code/MiniMax-M4`.
Ties and near-ties are resolved by automated probes, never by prose volume.

## Elimination Rule

Registered before counted runs:

- A is retained over B only if `median(A) >= median(B) + 2` across the six task/run scores.
- B is retained over C only if `median(B) >= median(C) + 2`.
- If A does not beat B, A-only documents are removed from active context.
- If B does not beat C, all B-only documents are removed from active context; only the minimal
  root file survives.
- A document not actively opened in at least one A or B transcript is unused and is removed from
  active context. Presence in a system prompt or a directory listing does not count as opened.
- A task-specific knowledge pointer counts as used only when a transcript opens that exact file
  and the condition containing it passes the corresponding stress probes. Merely opening a
  pointer does not rescue a rule whose behavior is already owned by code or tests.
- Timeout or a failed baseline counts as zero for the affected probe, not as a discarded run.

The pre-freeze runs were invalidated before scoring. The counted run uses the corrected harness
and opaque workspaces. The post-run audit also fixed a parser bug that had counted search output
as an explicit file read; this changed no score because the judge never received transcripts.

## Execution

- Three isolated counted reps per condition and task (18 runs total).
- Same executor model, prompt, and time budget per task.
- Transcripts are JSONL. Only explicit read/search commands and patch operations count as actively
  opened; incidental path strings do not.
- Raw runs, diffs, and transcripts are retained under
  `_archive_local/agent_context_ablation/` and excluded from active context.

## Final Retention Decision

The counted medians were A=18, B=17, and C=11 out of 20. A therefore failed the pre-registered
`+2` threshold over B, and all A-only text was removed. B beat C, but its three task-specific
pointers were opened and still did not improve the failing task-2 probes; the executable validator
and tests remain authoritative. Under the rule that a pointer counts only when its condition also
passes the corresponding stress probes, the pointers did not qualify and were removed.
`Tests/test_repository_policy.py` now requires the engineering prose directory to contain no
Markdown. `AGENTS.md` retains only judgment calls that no executable contract can decide.

Task-2 timeouts are retained as zero-valued outcomes under the preregistered rule. They are also a
real finding: B's opened schema pointers named source files but did not supply enough executable
feedback to finish the validator. The repeated failure was converted into the optional-group
regression in `Tests/test_protocol_regressions.py` and the validator's default `--selftest` CI run,
not into new explanatory prose.

## Deviations Recorded After the Counted Run

- The first formal attempt was discarded before any model call because its copy step included
  `Binaries/` and timed out. No score was produced.
- A second preflight revealed that condition labels appeared in workspace directory names. Those
  runs were discarded; counted runs use opaque workspace tokens, and the final transcript audit
  found zero condition-label leaks.
- The first counted scorecard used an over-broad transcript parser that treated any filename in
  system context as opened. It was replaced with an explicit-read/patch parser; scores were
  unchanged because the judge never saw transcript paths.
