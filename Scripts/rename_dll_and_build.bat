@echo off
setlocal
cd /d "E:\llmUsage\CausalWorld"
for /f "tokens=2 delims==" %%I in ('wmic os get localdatetime /value') do set dt=%%I
set ts=%dt:~8,6%
if exist "Binaries\Win64\UnrealEditor-CausalWorld.dll" (
    ren "Binaries\Win64\UnrealEditor-CausalWorld.dll" "UnrealEditor-CausalWorld_bak_%ts%.dll" 2>nul
)
"D:\UnrealEngine\UE_5.6\Engine\Build\BatchFiles\Build.bat" CausalWorldEditor Win64 Development "E:\llmUsage\CausalWorld\CausalWorld.uproject" -WaitMutex
