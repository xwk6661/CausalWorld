@echo off
chcp 65001 >nul
setlocal
echo ================================================================
echo   CausalWorld 全量无头自动化回归测试 (Step 1 + Step 2 + Step 3)
echo   1. Step 1 基线 14 套基准回归 (-aiwscenario=tes_features)
echo   2. Step 2 黑盐修道院与 7-Slot TC-01~TC-15 (-aiwscenario=step2_mirehaven)
echo   3. Step 3 异步认知与三层门禁 Suites A/B/C (-aiwscenario=step3_cognitive)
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
    if "%~1"=="-pause" pause
    exit /b 1
)

echo [1/3] 正在执行 Step 1 (14 套回归)...
"%ENGINE_CMD%" "%PROJECT_PATH%" -game -nullrhi -unattended -nosplash -aiwbench -aiwscenario=tes_features
set "STEP1_EXIT=%ERRORLEVEL%"

echo.
echo [2/3] 正在执行 Step 2 (黑盐修道院 TC-01~TC-15)...
"%ENGINE_CMD%" "%PROJECT_PATH%" -game -nullrhi -unattended -nosplash -aiwbench -aiwscenario=step2_mirehaven
set "STEP2_EXIT=%ERRORLEVEL%"

echo.
echo [3/3] 正在执行 Step 3 (Suites A/B/C 认知与门禁重构回归)...
"%ENGINE_CMD%" "%PROJECT_PATH%" -game -nullrhi -unattended -nosplash -aiwbench -aiwscenario=step3_cognitive
set "STEP3_EXIT=%ERRORLEVEL%"

echo.
echo ================================================================
echo   STEP 1 SUMMARY
echo ================================================================
if exist "%~dp0Saved\CausalWorld\Regression_Summary.json" (
    type "%~dp0Saved\CausalWorld\Regression_Summary.json"
)
echo.
echo ================================================================
echo   STEP 2 SUMMARY
echo ================================================================
if exist "%~dp0Saved\CausalWorld\Regression_Summary_Step2.json" (
    type "%~dp0Saved\CausalWorld\Regression_Summary_Step2.json"
)
echo.
echo ================================================================
echo   STEP 3 SUMMARY
echo ================================================================
if exist "%~dp0Saved\CausalWorld\Regression_Summary_Step3.json" (
    type "%~dp0Saved\CausalWorld\Regression_Summary_Step3.json"
)
echo ================================================================

if "%~1"=="-pause" (
    pause
)
if %STEP1_EXIT% NEQ 0 exit /b %STEP1_EXIT%
if %STEP2_EXIT% NEQ 0 exit /b %STEP2_EXIT%
if %STEP3_EXIT% NEQ 0 exit /b %STEP3_EXIT%
exit /b 0
