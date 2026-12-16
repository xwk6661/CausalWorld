[CmdletBinding()]
param()

$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
Push-Location $ProjectRoot
try {
    python -m compileall -q Scripts Tests
    python Scripts/validate_content_packs.py
    python Scripts/validate_content_packs.py --selftest
    python Scripts/audit_agent_context.py | Out-Null
    python Scripts/audit_scene_assets.py --strict
    python -m pytest -q Tests
}
finally {
    Pop-Location
}
