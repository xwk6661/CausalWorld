@echo off
setlocal
echo ================================================================
echo   CausalWorld Milestone-1.5 三通道交互分流与三区段临界博弈可玩切片
echo   启动独立窗口化体验 (1280x720)
echo ================================================================
echo 操作指南:
echo   [W/A/S/D] 移动控制
echo   [鼠标]    第三人称环顾视口
echo   [鼠标左键] 挥击近战武器 (白模圆柱斩击)
echo   [E]       准星拾取道具 / 对准守卫开启对话博弈
echo   [1/2/3]   对话模式下选择交涉方案:
echo             [1] 通道一 (日常交涉: 0 模型开销)
echo             [2] 通道二 (威慑施压: SPECIAL 数值检定)
echo             [3] 通道三 (凭证出示: 三区段临界博弈)
echo   [R]       丢弃抛掷物品 (Chaos 0.6s 自适应休眠)
echo   [Tab/I]   开启角色与随身背包面板
echo   [罗盘]    顶部 420px 8 航向罗盘与北门哨卡 POI 实时导航
echo ================================================================

set "ENGINE_CMD=D:\UnrealEngine\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
set "PROJECT_PATH=%~dp0CausalWorld.uproject"

if not exist "%ENGINE_CMD%" (
    echo [ERROR] UnrealEditor-Cmd.exe not found at %ENGINE_CMD%
    pause
    exit /b 1
)

"%ENGINE_CMD%" "%PROJECT_PATH%" -game -windowed -ResX=1280 -ResY=720 -log
