@echo off
setlocal
echo ================================================================
echo   CausalWorld P1 Core Framework ^& Three-Channel Routing Benchmark
echo   Executing 14 Test Suites under Headless Engine (-nullrhi)
echo ================================================================

if not defined UE_ENGINE_ROOT (
    if exist "D:\UnrealEngine\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" (
        set "UE_ENGINE_ROOT=D:\UnrealEngine\UE_5.6"
    ) else if exist "F:\UnrealEngine\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" (
        set "UE_ENGINE_ROOT=F:\UnrealEngine\UE_5.6"
    ) else (
        set "UE_ENGINE_ROOT=D:\UnrealEngine\UE_5.6"
    )
)
set "ENGINE_CMD=%UE_ENGINE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
set "PROJECT_PATH=%~dp0CausalWorld.uproject"

if not exist "%ENGINE_CMD%" (
    echo [ERROR] UnrealEditor-Cmd.exe not found at %ENGINE_CMD%
    if "%~1"=="-pause" (
        pause
    )
    exit /b 1
)

"%ENGINE_CMD%" "%PROJECT_PATH%" -game -nullrhi -unattended -nosplash -aiwbench -aiwscenario=tes_features
set "BENCH_EXIT=%ERRORLEVEL%"

echo.
echo ================================================================
echo   BENCHMARK RUN SUMMARY
echo ================================================================
if exist "%~dp0Saved\CausalWorld\Regression_Summary.json" (
    type "%~dp0Saved\CausalWorld\Regression_Summary.json"
) else (
    echo [ERROR] Regression_Summary.json was not generated!
)

echo.
if exist "%~dp0Saved\CausalWorld\SEAL_BENCHMARK_CERT.txt" (
    type "%~dp0Saved\CausalWorld\SEAL_BENCHMARK_CERT.txt"
)

echo ================================================================
if "%~1"=="-pause" (
    pause
)
exit /b %BENCH_EXIT%
