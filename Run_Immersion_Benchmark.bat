@echo off
chcp 65001 >nul
setlocal
echo ================================================================
echo   CausalWorld 全量无头自动化回归测试 (10 场景: Step 1/2/3 + WP-05~WP-10)
echo   1. Step 1 基线 14 套基准回归 (-aiwscenario=tes_features)
echo   2. Step 2 黑盐修道院内容包与任务中枢 (-aiwscenario=step2_mirehaven)
echo   3. Step 3 异步认知与四维门禁 Suites A/B/C (-aiwscenario=step3_cognitive)
echo   4. WP-05 管线A/四维门禁/值级锚定 (-aiwscenario=wp05_questweb)
echo   5. WP-06 三层记忆/封闭谓词/存档往返 (-aiwscenario=wp06_memory)
echo   6. WP-07 确定性 HTN/五维效用/计划栈 (-aiwscenario=wp07_htn)
echo   7. WP-08 管线B 零泄露 + A/B 对照 (-aiwscenario=wp08_strategy_ab)
echo   8. WP-09 空间分区/距离降频/40-NPC 72h 压测 (-aiwscenario=wp09_stress)
echo   9. WP-10 场景文案数据驱动/权威判定单入口 (-aiwscenario=wp10_i18n)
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

echo [1/9] 正在执行 Step 1 (14 套回归)...
"%ENGINE_CMD%" "%PROJECT_PATH%" -game -nullrhi -unattended -nosplash -aiwbench -aiwscenario=tes_features
set "STEP1_EXIT=%ERRORLEVEL%"

echo.
echo [2/9] 正在执行 Step 2 (内容包 + 动态任务中枢)...
"%ENGINE_CMD%" "%PROJECT_PATH%" -game -nullrhi -unattended -nosplash -aiwbench -aiwscenario=step2_mirehaven
set "STEP2_EXIT=%ERRORLEVEL%"

echo.
echo [3/9] 正在执行 Step 3 (Suites A/B/C 认知与门禁重构回归)...
"%ENGINE_CMD%" "%PROJECT_PATH%" -game -nullrhi -unattended -nosplash -aiwbench -aiwscenario=step3_cognitive
set "STEP3_EXIT=%ERRORLEVEL%"

echo.
echo [4/9] 正在执行 WP-05 (Pipeline A / 4D Gate / 黑河商路极限破局回归)...
"%ENGINE_CMD%" "%PROJECT_PATH%" -game -nullrhi -unattended -nosplash -aiwbench -aiwscenario=wp05_questweb
set "WP05_EXIT=%ERRORLEVEL%"

echo.
echo [5/9] 正在执行 WP-06 (三层记忆 / 72h 防挤出检索 / 封闭谓词 / 存档往返)...
"%ENGINE_CMD%" "%PROJECT_PATH%" -game -nullrhi -unattended -nosplash -aiwbench -aiwscenario=wp06_memory
set "WP06_EXIT=%ERRORLEVEL%"

echo.
echo [6/9] 正在执行 WP-07 (48h 确定性 HTN / 五维效用 / GuardZone / 计划栈双向闭环)...
"%ENGINE_CMD%" "%PROJECT_PATH%" -game -nullrhi -unattended -nosplash -aiwbench -aiwscenario=wp07_htn
set "WP07_EXIT=%ERRORLEVEL%"

echo.
echo [7/9] 正在执行 WP-08 (Pipeline B 社交策略零泄露验证 + A/B 对照基准)...
"%ENGINE_CMD%" "%PROJECT_PATH%" -game -nullrhi -unattended -nosplash -aiwbench -aiwscenario=wp08_strategy_ab
set "WP08_EXIT=%ERRORLEVEL%"

echo.
echo [8/9] 正在执行 WP-09 (空间分区 / 距离降频 / 40-NPC 72h 压测 / 软预算优先弃策)...
"%ENGINE_CMD%" "%PROJECT_PATH%" -game -nullrhi -unattended -nosplash -aiwbench -aiwscenario=wp09_stress
set "WP09_EXIT=%ERRORLEVEL%"
echo.
echo [9/9] 正在执行 WP-10 (内容包文案/SaveLandmarks/权威判定单入口 数据驱动回归)...
"%ENGINE_CMD%" "%PROJECT_PATH%" -game -nullrhi -unattended -nosplash -aiwbench -aiwscenario=wp10_i18n
set "WP10_EXIT=%ERRORLEVEL%"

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
echo.
echo ================================================================
echo   WP-05 SUMMARY
echo ================================================================
if exist "%~dp0Saved\CausalWorld\Regression_Summary_WP05.json" (
    type "%~dp0Saved\CausalWorld\Regression_Summary_WP05.json"
)
echo.
echo ================================================================
echo   WP-06 SUMMARY
echo ================================================================
if exist "%~dp0Saved\CausalWorld\Regression_Summary_WP06.json" (
    type "%~dp0Saved\CausalWorld\Regression_Summary_WP06.json"
)
echo.
echo ================================================================
echo   WP-07 SUMMARY
echo ================================================================
if exist "%~dp0Saved\CausalWorld\Regression_Summary_WP07.json" (
    type "%~dp0Saved\CausalWorld\Regression_Summary_WP07.json"
)
echo.
echo ================================================================
echo   WP-08 SUMMARY & A/B REPORT
echo ================================================================
if exist "%~dp0Saved\CausalWorld\Regression_Summary_WP08.json" (
    type "%~dp0Saved\CausalWorld\Regression_Summary_WP08.json"
)
if exist "%~dp0Saved\CausalWorld\Regression_Summary_WP08_AB.json" (
    type "%~dp0Saved\CausalWorld\Regression_Summary_WP08_AB.json"
)
echo.
echo ================================================================
echo   WP-09 SUMMARY & STRESS METRICS
echo ================================================================
if exist "%~dp0Saved\CausalWorld\Regression_Summary_WP09.json" (
    type "%~dp0Saved\CausalWorld\Regression_Summary_WP09.json"
)
if exist "%~dp0Saved\CausalWorld\Regression_Summary_WP09_Metrics.json" (
    type "%~dp0Saved\CausalWorld\Regression_Summary_WP09_Metrics.json"
)
echo.
echo ================================================================
echo   WP-10 SUMMARY
echo ================================================================
if exist "%~dp0Saved\CausalWorld\Regression_Summary_WP10.json" (
    type "%~dp0Saved\CausalWorld\Regression_Summary_WP10.json"
)
echo.
echo ================================================================
echo   ARCHIVE: 归档回归报告到 docs\B_工程规约\regression-archives
echo ================================================================
set "ARCHIVE_DIR=%~dp0docs\B_工程规约\regression-archives"
if not exist "%ARCHIVE_DIR%" mkdir "%ARCHIVE_DIR%"
set "STAMP="
for /f %%i in ('powershell -NoProfile -Command "Get-Date -Format yyyyMMdd"') do set "STAMP=%%i"
if not defined STAMP set "STAMP=manual"
for %%F in ("%~dp0Saved\CausalWorld\Regression_Summary*.json") do (
    copy /y "%%~fF" "%ARCHIVE_DIR%\%%~nF_%STAMP%.json" >nul
)
echo   [ARCHIVE] 已归档至 %ARCHIVE_DIR% (日期后缀 %STAMP%)
echo ================================================================

if "%~1"=="-pause" (
    pause
)
if %STEP1_EXIT% NEQ 0 exit /b %STEP1_EXIT%
if %STEP2_EXIT% NEQ 0 exit /b %STEP2_EXIT%
if %STEP3_EXIT% NEQ 0 exit /b %STEP3_EXIT%
if %WP05_EXIT% NEQ 0 exit /b %WP05_EXIT%
if %WP06_EXIT% NEQ 0 exit /b %WP06_EXIT%
if %WP07_EXIT% NEQ 0 exit /b %WP07_EXIT%
if %WP08_EXIT% NEQ 0 exit /b %WP08_EXIT%
if %WP09_EXIT% NEQ 0 exit /b %WP09_EXIT%
exit /b 0
