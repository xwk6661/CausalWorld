@echo off
setlocal
set "ROOT_DIR=%~dp0.."
for %%I in ("%ROOT_DIR%") do set "ROOT_DIR=%%~fI"
cd /d "%ROOT_DIR%"
for /f "tokens=2 delims==" %%I in ('wmic os get localdatetime /value') do set dt=%%I
set ts=%dt:~8,6%
if exist "Binaries\Win64\UnrealEditor-CausalWorld.dll" (
    ren "Binaries\Win64\UnrealEditor-CausalWorld.dll" "UnrealEditor-CausalWorld_bak_%ts%.dll" 2>nul
)
if not defined UE_ENGINE_ROOT (
    if exist "D:\UnrealEngine\UE_5.6\Engine\Build\BatchFiles\Build.bat" (
        set "UE_ENGINE_ROOT=D:\UnrealEngine\UE_5.6"
    ) else if exist "F:\UnrealEngine\UE_5.6\Engine\Build\BatchFiles\Build.bat" (
        set "UE_ENGINE_ROOT=F:\UnrealEngine\UE_5.6"
    ) else (
        set "UE_ENGINE_ROOT=D:\UnrealEngine\UE_5.6"
    )
)
"%UE_ENGINE_ROOT%\Engine\Build\BatchFiles\Build.bat" CausalWorldEditor Win64 Development "%ROOT_DIR%\CausalWorld.uproject" -WaitMutex -NoHotReload
