[CmdletBinding()]
param()

$ErrorActionPreference = "Stop"
$env:PYTHONUTF8 = "1"
$env:PYTHONIOENCODING = "utf-8"
[Console]::OutputEncoding = [System.Text.UTF8Encoding]::new()
$ProjectRoot = Split-Path -Parent $PSScriptRoot
Push-Location $ProjectRoot
try {
    $commands = @(
        @("-m", "compileall", "-q", "Scripts", "Tests"),
        @("Scripts/audit/audit_content_policy.py"),
        @("Scripts/audit/validate_content_packs.py"),
        @("Scripts/audit/validate_content_packs.py", "--selftest"),
        @("Scripts/audit/audit_agent_context.py"),
        @("Scripts/audit/audit_scene_assets.py", "--strict"),
        @("-m", "pytest", "-c", "Scripts/pytest.ini", "-q", "Tests")
    )
    foreach ($arguments in $commands) {
        $display = "python " + ($arguments -join " ")
        Write-Host ">> $display"
        & python @arguments
        if ($LASTEXITCODE -ne 0) {
            throw "Command failed with exit code $LASTEXITCODE`: $display"
        }
    }
}
finally {
    Pop-Location
}
