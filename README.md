# CausalWorld

Unreal Engine 5.9 C++ single-player prototype. Use the repository batch files to launch playable
scenes, visual probes, and headless benchmarks.

## Validate

```powershell
python Scripts/validate_content_packs.py
python Scripts/audit_scene_assets.py --strict
python -m pytest -q
```

`Scripts/ci.ps1` and `.github/workflows/validate.yml` run this executable contract suite.

## Sources

- Behavior and types: `Source/CausalWorld/`
- Content and acceptance fixtures: `Content/`, `Tests/`
- Parser and protocol specification: `Scripts/validate_content_packs.py`
- Non-mechanical judgment calls: [AGENTS.md](AGENTS.md)
- Context audit and blind scorecard: [docs/AGENT_CONTEXT_AUDIT.md](docs/AGENT_CONTEXT_AUDIT.md)
