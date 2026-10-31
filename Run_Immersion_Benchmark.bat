@echo off
setlocal
echo ================================================================
echo   CausalWorld Milestone-1.5 Three-Channel Routing ^& Negotiation Benchmark
echo   Executing 10 Test Suites under Headless Engine (-nullrhi)
echo ================================================================

set "ENGINE_CMD=D:\UnrealEngine\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
set "PROJECT_PATH=%~dp0CausalWorld.uproject"

if not exist "%ENGINE_CMD%" (
    echo [ERROR] UnrealEditor-Cmd.exe not found at %ENGINE_CMD%
    pause
    exit /b 1
)

"%ENGINE_CMD%" "%PROJECT_PATH%" -game -nullrhi -unattended -nosplash -aiwbench -aiwscenario=tes_features

echo.
echo ================================================================
echo   BENCHMARK RUN SUMMARY
echo ================================================================
if exist "%~dp0Saved\CausalWorld\Regression_Summary.json" (
    type "%~dp0Saved\CausalWorld\Regression_Summary.json"
) else if exist "%~dp0Saved\AIWorld\Regression_Summary.json" (
    type "%~dp0Saved\AIWorld\Regression_Summary.json"
) else (
    echo [ERROR] Regression_Summary.json was not generated!
)

echo.
if exist "%~dp0Saved\CausalWorld\SEAL_BENCHMARK_CERT.txt" (
    type "%~dp0Saved\CausalWorld\SEAL_BENCHMARK_CERT.txt"
) else if exist "%~dp0Saved\AIWorld\SEAL_BENCHMARK_CERT.txt" (
    type "%~dp0Saved\AIWorld\SEAL_BENCHMARK_CERT.txt"
)

echo ================================================================
if "%~1"=="-pause" (
    pause
)
exit /b 0
