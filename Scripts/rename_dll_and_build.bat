@echo off
setlocal
set "ROOT_DIR=%~dp0.."
for %%I in ("%ROOT_DIR%") do set "ROOT_DIR=%%~fI"
cd /d "%ROOT_DIR%"
for /f "tokens=2 delims==" %%I in ('wmic os get localdatetime /value') do set dt=%%I
set ts=%dt:~8,6%
if exist "Binaries\Win64\UnrealEditor-TheCovertWeb.dll" (
    ren "Binaries\Win64\UnrealEditor-TheCovertWeb.dll" "UnrealEditor-TheCovertWeb_bak_%ts%.dll" 2>nul
)
call "%~dp0ResolveEngineRoot.bat"
if errorlevel 1 exit /b 1
"%UE_ENGINE_ROOT%\Engine\Build\BatchFiles\Build.bat" TheCovertWebEditor Win64 Development "%ROOT_DIR%\TheCovertWeb.uproject" -WaitMutex -NoHotReload
