# Agent Judgment Calls

Executable code, generated artifacts, and tests are the repository's contracts.

- Add prose only for judgment that the code cannot express. If a rule recurs, encode it as a
  parser check, type, validator rule, or test and remove the prose.
- Do not present a document as evidence of capability. Evidence is an implementation path plus
  an executable check.
- If behavior and prose disagree, decide which behavior is intended, fix the executable
  contract, and delete or regenerate the text.
- Keep changes narrow and preserve unrelated contracts, data, and user work.
- Prefer clear causality and maintainable tests over feature count.
- Work directly on the active shared/main branch (`master`); do not create `ai/*` side branches such as `ai/cw-standardization-refactor`.
