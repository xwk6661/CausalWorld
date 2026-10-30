@echo off
setlocal
echo ================================================================
echo   AI-WORLD Milestone-1.0 Playable Immersion Exploration Slice
echo   Starting Standalone Windowed Mode (1280x720)
echo ================================================================
echo Controls:
echo   [W/A/S/D] Movement
echo   [Mouse]   Third-person over-the-shoulder look
echo   [E]       Pick up item (400cm ray / 50cm magnetic soft snap)
echo   [R]       Drop test item (Chaos physics tumbling + 0.6s sleep)
echo   [Compass] Top 420px 8-heading compass with cardinal & POI markers
echo ================================================================

set "ENGINE_CMD=D:\UnrealEngine\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
set "PROJECT_PATH=%~dp0AIWorld.uproject"

if not exist "%ENGINE_CMD%" (
    echo [ERROR] UnrealEditor-Cmd.exe not found at %ENGINE_CMD%
    pause
    exit /b 1
)

"%ENGINE_CMD%" "%PROJECT_PATH%" -game -windowed -ResX=1280 -ResY=720 -log
