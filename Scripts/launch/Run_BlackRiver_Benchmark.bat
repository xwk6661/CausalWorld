@echo off
chcp 65001 >nul
setlocal
for %%I in ("%~dp0..\..") do set "REPO_ROOT=%%~fI\"
echo ================================================================
echo   TheCovertWeb 黑河商路无头自动测试 (-aiwscenario=blackriver_trade)
echo ================================================================

call "%REPO_ROOT%Scripts\ResolveEngineRoot.bat"
if errorlevel 1 exit /b 1
set "ENGINE_CMD=%UE_ENGINE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
set "PROJECT_PATH=%REPO_ROOT%TheCovertWeb.uproject"

if not exist "%ENGINE_CMD%" (
    echo [ERROR] 未找到 UnrealEditor-Cmd.exe: %ENGINE_CMD%
    if "%~1"=="-pause" pause
    exit /b 1
)

"%ENGINE_CMD%" "%PROJECT_PATH%" -game -nullrhi -unattended -nosplash -aiwbench -aiwscenario=blackriver_trade
set "BENCH_EXIT=%ERRORLEVEL%"

if exist "%REPO_ROOT%Saved\TheCovertWeb\Regression_Summary_BlackRiver.json" (
    echo.
    echo --- Regression_Summary_BlackRiver.json ---
    type "%REPO_ROOT%Saved\TheCovertWeb\Regression_Summary_BlackRiver.json"
)

if "%~1"=="-pause" pause
exit /b %BENCH_EXIT%
