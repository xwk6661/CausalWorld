#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
TheCovertWeb · 《黑河商路》2D 素材切图管线
========================================

把 `_source/art/TheCovertWeb/2D` 的 16 张 AI 合图，按**实际使用需求**拆成可直接
接入 HUD 的单件素材 + 九宫格组合件，并输出：

  ArtSource/UI/BlackRiver/          原始切图（PNG，带 Alpha）
      Factions/ POI/ Items/ Portraits/ Documents/ Status/ Attributes/
      Emotions/ Quests/ Landmarks/ Logo/ Chrome/ Controls/ Map/ HUD/
      Textures/                     35 张无缝材质（供材质实例绑定）
      Composites/                   组合/九宫格成品件（肖像框、槽位+稀有度叉等）
  ArtSource/UI/BlackRiver/_catalog.json   机器可读清单（ID→路径→挂载点→九宫格边距）
  ArtSource/UI/BlackRiver/_CATALOG.md     人读清单
  ArtSource/UI/BlackRiver/_Preview/       1280x720 合成预览（验证九宫格与搭色）

处理链：
  1) 等分网格裁切（网格按实测像素定，非文档标称）；
  2) 连通域抠底（从格边泛洪，保留被边框包住的深色面板内腔）；
  3) 1px 去黑边 + 紧致裁剪 + 透明留白；
  4) 二次拆分（滚动条轨/滑块、上下箭头、分段格满/空）；
  5) 输出目标尺寸 + 九宫格边距自动探测。

用法：python Scripts/ui/slice_blackriver_ui.py
"""

from __future__ import annotations

import json
import os
import shutil
import sys
from dataclasses import dataclass, field
from typing import Dict, List, Optional, Tuple

import numpy as np
from PIL import Image

# --------------------------------------------------------------------------------------
# 路径
# --------------------------------------------------------------------------------------
SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(SCRIPT_DIR))
SRC_DIR = os.path.abspath(os.path.join(PROJECT, "..", "DevAsset", "_source", "art", "TheCovertWeb", "2D"))
OUT_ROOT = os.path.join(PROJECT, "ArtSource", "UI", "BlackRiver")
PREVIEW_DIR = os.path.join(OUT_ROOT, "_Preview")

BLACK = (0, 0, 0)
OBSIDIAN = (11, 16, 24)  # #0B1018 头像底色


# --------------------------------------------------------------------------------------
# 素材定义
# --------------------------------------------------------------------------------------
@dataclass
class Cell:
    """一个格位 = 一个素材（或一组待二次拆分的素材）。"""
    asset_id: str
    folder: str
    note: str = ""            # 中文名
    mount: str = ""           # 引擎挂载点
    out_size: Optional[int] = None   # 单边目标像素（keep_aspect 时为最长边）
    split: str = ""           # "", "components", "rail_thumb"
    split_ids: Tuple[str, ...] = ()  # 二次拆分后的 ID（按拆分顺序）
    margin: Optional[Tuple[float, float, float, float]] = None  # 九宫格边距覆盖（UV 比例）
    scale_hint: str = ""      # 设计可读尺寸备注
    keep_aspect: bool = False


def C(aid, folder, note="", mount="", out_size=None, split="", hint="",
      keep_aspect=True, split_ids=(), margin=None):
    return Cell(asset_id=aid, folder=folder, note=note, mount=mount, out_size=out_size,
                split=split, split_ids=split_ids, margin=margin, scale_hint=hint,
                keep_aspect=keep_aspect)


@dataclass
class Sheet:
    """一张合图 = 等分网格。"""
    key: str
    glob_prefix: str
    prefer: Optional[str] = None   # 文件名里优先包含的标记（A/B/subset）
    rows: int = 0
    cols: int = 0
    bg: Tuple[int, int, int] = BLACK
    bg_tol: int = 18
    cells: List[Optional[Cell]] = field(default_factory=list)   # 行优先，None = 空格
    single: bool = False           # 整图作为一个素材（Logo）
    tile: bool = False             # 无缝贴图模式（不做抠底，内缩切割线）
    inset: int = 3                 # tile 模式向内裁掉的像素
    cell_pad: float = 0.04         # 抠图后额外透明留白（相对短边）


# ---- 2D-01 派系纹章 + 罗盘花 + 6 POI ------------------------------------------------
SH_2D01 = Sheet(
    key="2D-01", glob_prefix="Sheet 2D-01", prefer="[AB]", rows=2, cols=6,
    cells=[
        C("UI_Fac_Lordship", "Factions", "领主商站守备队纹章", "对话阵营徽章 26×26 / 档案纹章", 128, hint="26–68"),
        C("UI_Fac_Caravan", "Factions", "黑河行商盟纹章", "对话阵营徽章 26×26", 128, hint="26–68"),
        C("UI_Fac_Herbalist", "Factions", "河湾药师会纹章", "对话阵营徽章 26×26", 128, hint="26–68"),
        C("UI_Fac_RiverGuild", "Factions", "黑水渡帮纹章", "对话阵营徽章 26×26", 128, hint="26–68"),
        C("UI_Fac_Neutral", "Factions", "中立行旅徽章", "主角标识 / 场景实体徽章", 128, hint="26–68"),
        C("UI_Compass_Rose", "Factions", "通用罗盘花", "罗盘中心装饰件（预留）", 128, hint="64–128"),
        C("POI_LordCheckpoint", "POI", "北岸领主哨卡", "罗盘 POI 标记", 128, hint="24–32"),
        C("POI_CaravanCamp", "POI", "黑河商队营地", "罗盘 POI 标记", 128, hint="24–32"),
        C("POI_HerbalistShed", "POI", "河湾药师棚", "罗盘 POI 标记", 128, hint="24–32"),
        C("POI_RiverDock", "POI", "黑水暗渡码头", "罗盘 POI 标记", 128, hint="24–32"),
        C("POI_CrossroadMarket", "POI", "河湾中转驿集", "罗盘 POI 标记", 128, hint="24–32"),
        C("POI_RiverBridge", "POI", "黑河吊桥", "罗盘 POI 标记", 128, hint="24–32"),
    ])

# ---- 2D-02 背包物品 ----------------------------------------------------------------
SH_2D02 = Sheet(
    key="2D-02", glob_prefix="Sheet 2D-02", prefer="[AB]", rows=3, cols=4,
    cells=[
        C("Item_PlayerCoins", "Items", "行省银币", "库存槽 52×52 / 检视 78×78", 256),
        C("Item_TradeCharter", "Items", "领主商路特许状", "同上", 256),
        C("Item_SmuggledHerbs", "Items", "走私清热草药箱", "同上", 256),
        C("Item_CaravanLedger", "Items", "黑河税关暗账", "同上", 256),
        C("Item_FeverRemedy", "Items", "急症退热合剂", "同上", 256),
        C("Item_BlackMarketHerbs", "Items", "灰市替代草药包", "同上", 256),
        C("Item_TaxSealCopy", "Items", "税关副印鉴", "同上", 256),
        C("Item_SmuggleToken", "Items", "黑水暗渡铜牌", "同上", 256),
        C("Item_DockBribeNote", "Items", "渡帮行贿密信", "同上", 256),
        C("Item_LockpickSet", "Items", "精钢开锁工具", "同上", 256),
        C("Item_CaravanManifest", "Items", "商队货单", "同上", 256),
        C("UI_Icon_EmptyPouch", "Items", "通用空钱袋", "行囊空状态 / 容器占位", 256),
    ])

# ---- 2D-03 文书羊皮纸 --------------------------------------------------------------
SH_2D03 = Sheet(
    key="2D-03", glob_prefix="Sheet 2D-03", prefer="[AB]", rows=2, cols=2,
    cells=[
        C("Doc_BoardDecree", "Documents", "黑河封锁告示", "告示牌贴花 + 阅读器底图", 1024, keep_aspect=True),
        C("Doc_CaravanLedger", "Documents", "黑河税关暗账", "文书阅读器底图 740×500", 1024, keep_aspect=True),
        C("Doc_DockBribeNote", "Documents", "渡帮行贿密信", "文书阅读器底图", 1024, keep_aspect=True),
        C("Doc_CaravanManifest", "Documents", "商队货单", "文书阅读器底图", 1024, keep_aspect=True),
    ])

# ---- 2D-04 角色头像（A 版，留白更足） -------------------------------------------------
SH_2D04 = Sheet(
    key="2D-04", glob_prefix="Sheet 2D-04", prefer=" A [AB]", rows=3, cols=5,
    bg=OBSIDIAN, bg_tol=14,
    cells=[
        C("Portrait_NPC_CaptainVance", "Portraits", "守备队长·万斯", "对话头像 + 档案", 256),
        C("Portrait_NPC_GuardBram", "Portraits", "哨卡巡兵·布拉姆", "对话头像", 256),
        C("Portrait_NPC_ClerkHale", "Portraits", "税关书吏·黑尔", "对话头像", 256),
        C("Portrait_NPC_MerchantOrin", "Portraits", "行商执事·奥林", "对话头像", 256),
        C("Portrait_NPC_SmugglerRolf", "Portraits", "渡口暗桩·罗尔夫", "对话头像", 256),
        C("Portrait_NPC_CaravanPorter", "Portraits", "商队脚夫·托比", "对话头像", 256),
        C("Portrait_NPC_CaravanGuard", "Portraits", "商队护卫·加雷斯", "对话头像", 256),
        C("Portrait_NPC_InnkeeperToma", "Portraits", "驿栈掌柜·托马", "对话头像", 256),
        C("Portrait_NPC_HerbalistSera", "Portraits", "草药师·塞拉", "对话头像", 256),
        C("Portrait_NPC_ApprenticeLina", "Portraits", "药棚学徒·莉娜", "对话头像", 256),
        C("Portrait_NPC_DockBossMaren", "Portraits", "渡帮头目·玛伦", "对话头像", 256),
        C("Portrait_NPC_DockLookout", "Portraits", "码头望风·克鲁", "对话头像", 256),
        C("Portrait_Player", "Portraits", "主角·黑河行旅", "档案 68×68 肖像框", 256),
        None, None,
    ])

# ---- 2D-06 生存状态 / 潜行 / 交互 --------------------------------------------------
SH_2D06 = Sheet(
    key="2D-06", glob_prefix="Sheet 2D-06", prefer="[AB]", rows=4, cols=4,
    cells=[
        C("UI_Vital_HP", "Status", "生命值", "战斗条标签 / 档案生存条", 128, hint="20–32"),
        C("UI_Vital_AP", "Status", "行动力", "同上", 128, hint="20–32"),
        C("UI_Vital_Stamina", "Status", "精力值", "同上", 128, hint="20–32"),
        C("UI_Vital_Poise", "Status", "架势韧性", "同上", 128, hint="20–32"),
        C("UI_Vital_Carry", "Status", "行囊负重", "档案生存条", 128, hint="20–32"),
        C("UI_Wanted_Bounty", "Status", "通缉悬赏", "通缉框", 128, hint="20–32"),
        C("UI_Reputation", "Status", "地区声誉", "声誉框", 128, hint="20–32"),
        C("UI_Stolen", "Status", "赃物标记", "行囊赃物角标 20×18", 128, hint="20–32"),
        C("UI_Stealth_Hidden", "Status", "完全隐蔽", "潜行徽章", 128, hint="20–32"),
        C("UI_Stealth_Caution", "Status", "警觉察知", "潜行徽章", 128, hint="20–32"),
        C("UI_Stealth_Detected", "Status", "暴露曝光", "潜行徽章", 128, hint="20–32"),
        C("UI_Sight_Safe", "Status", "视线盲区", "视线徽章", 128, hint="20–32"),
        C("UI_Sight_Warn", "Status", "视线警示", "视线徽章", 128, hint="20–32"),
        C("UI_LockOn", "Status", "锁定标记", "锁定菱形", 128, hint="32"),
        C("UI_Key_E", "Status", "交互键帽 E", "交互提示 [E] 前缀", 128, hint="32"),
        C("UI_Notify", "Status", "通知铃", "通知条图标位", 128, hint="20–32"),
    ])

# ---- 2D-07 SPECIAL 属性 + 技能 -----------------------------------------------------
SH_2D07 = Sheet(
    key="2D-07", glob_prefix="Sheet 2D-07", prefer="[AB]", rows=4, cols=4,
    cells=[
        C("UI_Attr_Strength", "Attributes", "力量", "SPECIAL 方章 34×34", 128),
        C("UI_Attr_Perception", "Attributes", "感知", "同上", 128),
        C("UI_Attr_Endurance", "Attributes", "耐力", "同上", 128),
        C("UI_Attr_Charisma", "Attributes", "魅力", "同上", 128),
        C("UI_Attr_Intelligence", "Attributes", "智力", "同上", 128),
        C("UI_Attr_Agility", "Attributes", "敏捷", "同上", 128),
        C("UI_Attr_Luck", "Attributes", "幸运", "同上", 128),
        None,
        C("UI_Skill_Speech", "Attributes", "口才", "技能卡图标位", 128),
        C("UI_Skill_Barter", "Attributes", "议价", "技能卡图标位", 128),
        C("UI_Skill_Sneak", "Attributes", "潜行", "技能卡图标位", 128),
        C("UI_Skill_Lockpick", "Attributes", "开锁", "技能卡图标位", 128),
        C("UI_Skill_Sleight", "Attributes", "妙手", "技能卡图标位", 128),
        C("UI_Skill_Melee", "Attributes", "近战", "技能卡图标位", 128),
        C("UI_Skill_Observation", "Attributes", "侦测", "技能卡图标位", 128),
        None,
    ])

# ---- 2D-08 情绪 + 任务 -------------------------------------------------------------
SH_2D08 = Sheet(
    key="2D-08", glob_prefix="Sheet 2D-08", prefer="[AB]", rows=3, cols=4,
    cells=[
        C("UI_Emo_Calm", "Emotions", "神色平静", "对话头部情绪位", 96),
        C("UI_Emo_Rage", "Emotions", "怒火中烧", "同上", 96),
        C("UI_Emo_Alert", "Emotions", "严加戒备", "同上", 96),
        C("UI_Emo_Suspicious", "Emotions", "心存疑虑", "同上", 96),
        C("UI_Emo_Panic", "Emotions", "惊慌动摇", "同上", 96),
        C("UI_Emo_Greed", "Emotions", "贪婪试探", "同上", 96),
        C("UI_Emo_Fearful", "Emotions", "神情惶恐", "同上", 96),
        C("UI_Emo_Cooperative", "Emotions", "愿意配合", "同上", 96),
        C("UI_Quest_Q1_TradeDispute", "Quests", "商路风波", "任务摘要条", 96),
        C("UI_Quest_Q2_HerbShortage", "Quests", "药材短缺", "任务摘要条", 96),
        C("UI_Quest_Q3_SmugglerUndercurrent", "Quests", "黑水暗流", "任务摘要条", 96),
        C("UI_Quest_Q4_BlackRiverUpheaval", "Quests", "黑河变局", "任务摘要条", 96),
    ])

# ---- 2D-10 存档地标徽章 ------------------------------------------------------------
SH_2D10 = Sheet(
    key="2D-10", glob_prefix="Sheet 2D-10", prefer="[AB]", rows=2, cols=3,
    cells=[
        C("UI_Save_LordCheckpoint", "Landmarks", "北岸领主哨卡", "存档槽卡区域徽章", 192, hint="48"),
        C("UI_Save_CaravanCamp", "Landmarks", "黑河商队营地", "同上", 192, hint="48"),
        C("UI_Save_HerbalistShed", "Landmarks", "河湾药师棚", "同上", 192, hint="48"),
        C("UI_Save_RiverDock", "Landmarks", "黑水暗渡码头", "同上", 192, hint="48"),
        C("UI_Save_CrossroadMarket", "Landmarks", "河湾中转驿集", "同上", 192, hint="48"),
        C("UI_Save_SouthFerry", "Landmarks", "南岸入站渡口", "出生点地标徽章", 192, hint="48"),
    ])

# ---- 2D-11 窗口框架 / 容器 ---------------------------------------------------------
SH_2D11 = Sheet(
    key="2D-11", glob_prefix="Sheet 2D-11", prefer="[subset]", rows=2, cols=4, cell_pad=0.0,
    cells=[
        C("UI_Panel_ModalGold", "Chrome", "主模态窗九宫格框体", "6 大模态窗底板", 512, hint="9-slice"),
        C("UI_Panel_ModalBlue", "Chrome", "读档模态窗框体", "读档进度窗", 512, hint="9-slice"),
        C("UI_Panel_SubContainer", "Chrome", "内嵌子面板底板", "左右栏/气泡/特质框", 512, hint="9-slice"),
        C("UI_Panel_SideCard", "Chrome", "侧边信息卡底板", "局势卡/图例/指南", 512, hint="9-slice"),
        C("UI_Panel_HeaderBanner", "Chrome", "顶部标题横幅", "模态窗标题栏 H=42", 512, hint="9-slice"),
        C("UI_Panel_DocFrame", "Chrome", "文书阅读器木铜外框", "套于羊皮纸外围", 512, hint="9-slice 中空"),
        C("UI_Frame_Portrait", "Chrome", "角色肖像金边托框", "档案 68×68 / 对话头像", 256, hint="9-slice"),
        C("UI_Divider_Gold", "Chrome", "横向金色分隔饰条", "各面板横分隔线（按比例缩放，不拉伸）", 512, hint="固定比例"),
    ])

# ---- 2D-12 槽位 / 对话卡 / 列表行 / 警示框 ------------------------------------------
SH_2D12 = Sheet(
    key="2D-12", glob_prefix="Sheet 2D-12", prefer="[compiled-fullbatch]", rows=2, cols=4, cell_pad=0.0,
    cells=[
        C("UI_Slot_Empty", "Chrome", "行囊空格位暗格", "行囊 5×4 空格", 128, hint="1:1"),
        C("UI_Slot_Filled", "Chrome", "行囊有物槽位底板", "行囊有物槽（可按稀有度着色）", 128, hint="1:1"),
        C("UI_Slot_Selected", "Chrome", "行囊选中金框槽位", "选中态 + 检视大图标框", 128, hint="1:1"),
        C("UI_Card_DialogueNormal", "Chrome", "对话选项卡片·常态", "对话选项 H=44", 256, hint="9-slice"),
        C("UI_Card_DialogueHover", "Chrome", "对话选项卡片·悬停", "对话选项悬停态", 256, hint="9-slice"),
        C("UI_Row_ListCard", "Chrome", "通用列表行 / 存档卡", "搜刮行/扒窃行/存档卡/属性卡", 256, hint="9-slice"),
        C("UI_Box_AlertRed", "Chrome", "警示 / 通缉红框", "通缉框 / 扒窃风险条", 256, hint="9-slice"),
        C("UI_Box_InfoCyan", "Chrome", "声誉 / 参数青框", "声誉框 / 参数格", 256, hint="9-slice"),
    ])

# ---- 2D-13 按钮 / 页签 / 标签 / 滚动条 ---------------------------------------------
SH_2D13 = Sheet(
    key="2D-13", glob_prefix="Sheet 2D-13", prefer="[subset]", rows=3, cols=4, cell_pad=0.0,
    cells=[
        C("UI_Btn_PrimaryNormal", "Controls", "主功能按钮·常态", "暂停菜单 / 通用按钮", 256, hint="9-slice"),
        C("UI_Btn_PrimaryHover", "Controls", "主功能按钮·悬停", "同上悬停态", 256, hint="9-slice"),
        C("UI_Btn_ActionPositive", "Controls", "正向执行按钮", "使用 / 塞入 / 加点", 256, hint="9-slice"),
        C("UI_Btn_DangerNormal", "Controls", "危险按钮·常态", "关闭 / 丢弃 / 删除", 256, hint="9-slice"),
        C("UI_Btn_DangerHover", "Controls", "危险按钮·悬停", "同上悬停态", 256, hint="9-slice"),
        C("UI_Tab_NavActive", "Controls", "导航页签·激活", "行囊 / 档案主页签", 256, hint="9-slice"),
        C("UI_Tab_NavInactive", "Controls", "导航页签·未激活", "同上未激活", 256, hint="9-slice"),
        C("UI_Tab_FilterSelected", "Controls", "分类筛选·选中", "行囊 5 分类筛选", 256, hint="9-slice"),
        C("UI_Pill_Tag", "Controls", "语义胶囊标签", "对话右侧标签 / 堆叠角标", 256, hint="9-slice"),
        C("UI_Badge_HotkeySquare", "Controls", "数字热键方章", "对话选项 [1–4] 序号框", 128, hint="1:1"),
        C("UI_Scroll", "Controls", "滚动条（轨+滑块）", "对话记录滚动条", 0, split="rail_thumb",
          split_ids=("UI_Scroll_Track", "UI_Scroll_Thumb")),
        C("UI_ScrollArrow", "Controls", "滚动上下箭头", "对话记录上下钮", 0, split="components",
          split_ids=("UI_Scroll_ArrowUp", "UI_Scroll_ArrowDown")),
    ])

# ---- 2D-13b 地图界面组件（独立风格，备用） ------------------------------------------
SH_2D13B = Sheet(
    key="2D-13b", glob_prefix="Sheet 2D-13", prefer="[45-B]", rows=2, cols=5, cell_pad=0.0,
    cells=[
        C("UI_Map_FrameSlot", "Map", "地图飘窗框", "地图界面（未立项，预留）", 256),
        C("UI_Map_GridIcon", "Map", "地图网格图标", "同上", 256),
        C("UI_Map_TitleTab", "Map", "地图标题签", "同上", 256),
        C("UI_Map_TitleUnderline", "Map", "地图标题底线", "同上", 256),
        C("UI_Map_LegendCard", "Map", "地图图例卡", "同上", 256),
        C("UI_Map_RouteArrow", "Map", "路线指引箭头", "同上", 256),
        C("UI_Map_PlayerRing", "Map", "玩家定位环", "同上", 256),
        C("UI_Map_ZoomIn", "Map", "放大按钮", "同上", 256),
        C("UI_Map_ZoomOut", "Map", "缩小按钮", "同上", 256),
        C("UI_Map_NorthArrow", "Map", "指北箭头", "同上", 256),
    ])

# ---- 2D-14 常驻 HUD ----------------------------------------------------------------
SH_2D14 = Sheet(
    key="2D-14", glob_prefix="Sheet 2D-14", prefer="[compiled-complete]", rows=3, cols=4, cell_pad=0.0,
    cells=[
        C("UI_Compass_Track", "HUD", "罗盘横条底槽", "顶部罗盘 420×32", 512, hint="9-slice",
          margin=(0.06, 0.16, 0.06, 0.16)),
        C("UI_Compass_Pointer", "HUD", "罗盘中心指针", "罗盘中心", 128),
        C("UI_Bar_TrackFrame", "HUD", "状态条底槽", "全部进度条底槽", 512, hint="9-slice",
          margin=(0.05, 0.10, 0.05, 0.10)),
        C("UI_Bar_FillSegment", "HUD", "进度条填充条", "填充层（运行时着色）", 512, hint="9-slice",
          margin=(0.06, 0.0, 0.06, 0.0)),
        C("UI_Pip", "HUD", "SPECIAL 分段格（满/空）", "档案 10 格分段计量", 0, split="components",
          split_ids=("UI_Pip_SpecialFull", "UI_Pip_SpecialEmpty")),
        C("UI_Prompt_FloatingBar", "HUD", "交互浮窗底板", "世界空间提示条", 256, hint="9-slice",
          margin=(0.12, 0.16, 0.12, 0.16)),
        C("UI_Prompt_DiamondAnchor", "HUD", "交互目标菱形锚点", "提示菱形锚点", 128),
        C("UI_Toast_Notification", "HUD", "系统通知条底板", "顶部通知横幅", 512, hint="9-slice",
          margin=(0.04, 0.10, 0.04, 0.10)),
        C("UI_Crosshair_Reticle", "HUD", "屏幕准星", "屏幕中心", 128),
        C("UI_QuestObj_Active", "HUD", "目标·进行中", "任务图谱/摘要条", 128, hint="20–32"),
        C("UI_QuestObj_Completed", "HUD", "目标·已完成", "同上", 128, hint="20–32"),
        C("UI_QuestObj_Invalidated", "HUD", "目标·前提破坏", "同上", 128, hint="20–32"),
    ])

# ---- 2D-05 无缝材质 ----------------------------------------------------------------
MI_LIST = [
    ("Mud", "河岸泥土"), ("MudDark", "踩踏湿泥"), ("MudWet", "浸水滩泥"), ("Sand", "河沙"),
    ("Grass", "河湾草甸"), ("GrassDark", "荫处深草"), ("GrassLight", "浅草甸"),
    ("Road", "夯土商道"), ("RoadDark", "车辙深道"), ("Cobble", "鹅卵石板"),
    ("Stone", "领主灰石"), ("StoneLight", "浅灰石面"), ("StoneDark", "烟熏玄武岩"),
    ("Plaster", "驿栈灰泥墙"), ("Rock", "河岸灰岩"), ("RockDark", "暗礁岩"),
    ("Timber", "暖色橡木板"), ("TimberDark", "浸水深木"), ("WoodPale", "浅色木板"),
    ("Canvas", "粗帆布"), ("ClothBlue", "领主钴蓝毛布"), ("ClothAmber", "商盟琥珀织布"),
    ("ClothRed", "砖红布"), ("ClothGreen", "药师绿布"), ("HerbGreen", "药圃绿叶湿土"),
    ("Leaf", "阔叶绿"), ("LeafDark", "深叶"), ("LeafLight", "浅叶"),
    ("Water", "黑河深水"), ("WaterShallow", "浅滩水"), ("WaterFoam", "浪花"),
    ("Iron", "氧化铆钉黑铁"), ("Ember", "炽热炭火余烬"), ("Thatch", "风化茅草"),
    ("Rope", "麻绳"),
]
SH_2D05 = Sheet(
    key="2D-05", glob_prefix="Sheet 2D-05", prefer="[compiled-fullbatch]", rows=6, cols=6,
    tile=True, inset=3,
    cells=[C("T_BlackRiver_" + n, "Textures", zh, "MI_BlackRiver_" + n, 512) for n, zh in MI_LIST] + [None],
)

SHEETS = [SH_2D01, SH_2D02, SH_2D03, SH_2D04, SH_2D05, SH_2D06, SH_2D07,
          SH_2D08, SH_2D10, SH_2D11, SH_2D12, SH_2D13, SH_2D13B, SH_2D14]

LOGO = Sheet(key="2D-09", glob_prefix="Sheet 2D-09", prefer="[AB]", single=True, bg=OBSIDIAN, bg_tol=16)


# --------------------------------------------------------------------------------------
# 图像工具
# --------------------------------------------------------------------------------------
def find_source(prefix: str, prefer: Optional[str]) -> str:
    cands = [f for f in os.listdir(SRC_DIR) if f.startswith(prefix)]
    if not cands:
        raise FileNotFoundError(prefix)
    if prefer:
        narrowed = [f for f in cands if prefer in f]
        if narrowed:
            cands = narrowed
    if len(cands) > 1:
        cands.sort(key=lambda f: os.path.getsize(os.path.join(SRC_DIR, f)), reverse=True)
    return os.path.join(SRC_DIR, cands[0])


def flood_background(rgb: np.ndarray, bg: Tuple[int, int, int], tol: int) -> np.ndarray:
    """从四条格边泛洪，返回背景掩码（True=背景）。被边框包住的深色内腔不会被吃。"""
    diff = np.abs(rgb.astype(np.int16) - np.array(bg, dtype=np.int16)).max(axis=2)
    candidate = diff <= tol
    h, w = candidate.shape
    seed = np.zeros_like(candidate)
    seed[0, :] = candidate[0, :]
    seed[-1, :] = candidate[-1, :]
    seed[:, 0] = candidate[:, 0]
    seed[:, -1] = candidate[:, -1]
    if not seed.any():
        # 底色与格边不符：退化为全局色键
        return candidate
    prev = 0
    while True:
        grown = seed.copy()
        grown[1:, :] |= seed[:-1, :]
        grown[:-1, :] |= seed[1:, :]
        grown[:, 1:] |= seed[:, :-1]
        grown[:, :-1] |= seed[:, 1:]
        grown &= candidate
        cur = int(grown.sum())
        if cur == prev:
            break
        seed, prev = grown, cur
    return seed


def strip_dark_fringe(rgb: np.ndarray, alpha: np.ndarray) -> np.ndarray:
    """1px 去黑边：紧邻透明且极暗的像素划为透明。"""
    if alpha.size == 0:
        return alpha
    trans = alpha == 0
    near = np.zeros_like(trans)
    near[1:, :] |= trans[:-1, :]
    near[:-1, :] |= trans[1:, :]
    near[:, 1:] |= trans[:, :-1]
    near[:, :-1] |= trans[:, 1:]
    dark = rgb.max(axis=2) <= 30
    return np.where(near & dark, 0, alpha)


def keep_dominant(alpha: np.ndarray, ratio: float = 0.25) -> np.ndarray:
    """只保留面积占主导的连通域，剔掉被格线切进来的相邻格残片。"""
    mask = alpha > 8
    h, w = mask.shape
    if not mask.any():
        return alpha
    seen = np.zeros_like(mask)
    comps = []
    for y0 in range(h):
        row = mask[y0]
        if not row.any():
            continue
        for x0 in np.nonzero(row)[0]:
            if seen[y0, x0]:
                continue
            stack = [(y0, x0)]
            seen[y0, x0] = True
            pixels = []
            while stack:
                cy, cx = stack.pop()
                pixels.append((cy, cx))
                for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    ny, nx = cy + dy, cx + dx
                    if 0 <= ny < h and 0 <= nx < w and mask[ny, nx] and not seen[ny, nx]:
                        seen[ny, nx] = True
                        stack.append((ny, nx))
            if len(pixels) >= 60:
                comps.append(pixels)
    if not comps:
        return alpha
    biggest = max(len(c) for c in comps)
    keep = np.zeros_like(mask)
    for pixels in comps:
        if len(pixels) >= biggest * ratio:
            ys = np.fromiter((p[0] for p in pixels), dtype=np.int32, count=len(pixels))
            xs = np.fromiter((p[1] for p in pixels), dtype=np.int32, count=len(pixels))
            keep[ys, xs] = True
    return np.where(keep, alpha, 0).astype(np.uint8)


def keep_dominant(alpha: np.ndarray, ratio: float = 0.25) -> np.ndarray:
    """只保留面积占主导的连通域，剔掉被格线切进来的相邻格残片。"""
    mask = alpha > 8
    h, w = mask.shape
    if not mask.any():
        return alpha
    seen = np.zeros_like(mask)
    comps = []
    for y0 in range(h):
        row = mask[y0]
        if not row.any():
            continue
        for x0 in np.nonzero(row)[0]:
            if seen[y0, x0]:
                continue
            stack = [(y0, x0)]
            seen[y0, x0] = True
            pixels = []
            while stack:
                cy, cx = stack.pop()
                pixels.append((cy, cx))
                for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    ny, nx = cy + dy, cx + dx
                    if 0 <= ny < h and 0 <= nx < w and mask[ny, nx] and not seen[ny, nx]:
                        seen[ny, nx] = True
                        stack.append((ny, nx))
            if len(pixels) >= 60:
                comps.append(pixels)
    if not comps:
        return alpha
    biggest = max(len(c) for c in comps)
    keep = np.zeros_like(mask)
    for pixels in comps:
        if len(pixels) >= biggest * ratio:
            ys = np.fromiter((p[0] for p in pixels), dtype=np.int32, count=len(pixels))
            xs = np.fromiter((p[1] for p in pixels), dtype=np.int32, count=len(pixels))
            keep[ys, xs] = True
    return np.where(keep, alpha, 0).astype(np.uint8)


def alpha_bbox(alpha: np.ndarray) -> Optional[Tuple[int, int, int, int]]:
    ys, xs = np.nonzero(alpha)
    if xs.size == 0:
        return None
    return int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1


def to_rgba(rgb: np.ndarray, alpha: np.ndarray) -> Image.Image:
    out = np.dstack([rgb, alpha]).astype(np.uint8)
    return Image.fromarray(out, mode="RGBA")


def pad_square(img: Image.Image, pad_ratio: float) -> Image.Image:
    w, h = img.size
    side = int(max(w, h) * (1.0 + pad_ratio * 2.0))
    canvas = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    canvas.paste(img, ((side - w) // 2, (side - h) // 2), img)
    return canvas


def resize_max(img: Image.Image, target: Optional[int], keep_aspect: bool) -> Image.Image:
    if not target:
        return img
    w, h = img.size
    if keep_aspect:
        scale = target / float(max(w, h))
        if scale < 1.0:
            return img.resize((max(1, int(round(w * scale))), max(1, int(round(h * scale)))), Image.LANCZOS)
        return img
    return img.resize((target, target), Image.LANCZOS)


def nine_slice_margin(img: Image.Image) -> Tuple[int, int, int, int]:
    """九宫格边距：按短边的固定比例取对称边距（合图组件均为对称斜切角）。

    AI 合图的边线粗细/斜切角尺寸与画布比例高度相关，逐边"向内数线"容易被
    斜切角干扰而给出不对称结果；对称比例边距在 9-slice 下更稳，也便于引擎侧
    与 UMG 的 Margin 对照。
    """
    h, w = img.size[1], img.size[0]
    m = int(round(min(h, w) * 0.105))
    m = max(8, min(48, m))
    if h <= 2 * m or w <= 2 * m:
        m = max(4, min(h, w) // 5)
    return (m, m, m, m)


# --------------------------------------------------------------------------------------
# 九宫格绘制（与 C++ 侧 CWUIKit::DrawBrush9 保持同一算法）
# --------------------------------------------------------------------------------------
def draw_nine_slice(dst: Image.Image, src: Image.Image, box: Tuple[int, int, int, int],
                    margin: Tuple[int, int, int, int], tint: Optional[Tuple[int, int, int, int]] = None) -> None:
    """九宫格绘制：边距按源图像素换算 UV，再乘目标尺寸（与 C++ DrawUIKitBrush 一致）。"""
    x, y, w, h = box
    ml, mt, mr, mb = margin
    sw, sh = src.size
    if w <= 0 or h <= 0 or sw == 0 or sh == 0:
        return
    # 角块统一缩放（与 C++ DrawUIKitBrush 一致）：斜切角不被拉歪
    s = min(w / sw, h / sh)
    s = max(0.02, min(s, 2.0))
    if ml + mr > 0:
        s = min(s, 0.9 * w / (ml + mr))
    if mt + mb > 0:
        s = min(s, 0.9 * h / (mt + mb))
    uv_l, uv_t, uv_r, uv_b = ml / sw, mt / sh, mr / sw, mb / sh
    if uv_l + uv_r >= 1.0 or uv_t + uv_b >= 1.0:
        dst.alpha_composite(src.resize((max(1, w), max(1, h)), Image.LANCZOS), (x, y))
        return

    dl, dt, dr, db = int(round(ml * s)), int(round(mt * s)), int(round(mr * s)), int(round(mb * s))
    xs = [0, ml, sw - mr, sw]
    ys = [0, mt, sh - mb, sh]
    dx = [0, dl, w - dr, w]
    dy = [0, dt, h - db, h]
    for r in range(3):
        for c in range(3):
            sw_i, sh_i = xs[c + 1] - xs[c], ys[r + 1] - ys[r]
            dw_i, dh_i = dx[c + 1] - dx[c], dy[r + 1] - dy[r]
            if sw_i <= 0 or sh_i <= 0 or dw_i <= 0 or dh_i <= 0:
                continue
            piece = src.crop((xs[c], ys[r], xs[c + 1], ys[r + 1]))
            if piece.size != (dw_i, dh_i):
                piece = piece.resize((dw_i, dh_i), Image.NEAREST if (r == 1 and c == 1) else Image.LANCZOS)
            if tint:
                t = piece.split()
                solid = Image.new("RGBA", piece.size, tint)
                solid.putalpha(t[3])
                piece = Image.alpha_composite(solid, Image.new("RGBA", piece.size, (0, 0, 0, 0)))
                piece = Image.composite(solid, piece, t[3])
                piece.putalpha(t[3])
            dst.alpha_composite(piece, (x + dx[c], y + dy[r]))


# --------------------------------------------------------------------------------------
# 主流程：切图
# --------------------------------------------------------------------------------------
CATALOG: List[Dict] = []


def emit(cell: Cell, img: Image.Image, sheet_key: str, cell_index: int) -> None:
    folder = os.path.join(OUT_ROOT, cell.folder)
    os.makedirs(folder, exist_ok=True)
    path = os.path.join(folder, cell.asset_id + ".png")
    img.save(path)

    margin = (0, 0, 0, 0)
    if cell.margin:
        w_, h_ = img.size
        margin = (int(round(cell.margin[0] * w_)), int(round(cell.margin[1] * h_)),
                  int(round(cell.margin[2] * w_)), int(round(cell.margin[3] * h_)))
    elif cell.folder in ("Chrome", "Controls", "HUD"):
        margin = nine_slice_margin(img)

    CATALOG.append({
        "id": cell.asset_id,
        "file": os.path.relpath(path, OUT_ROOT).replace("\\", "/"),
        "folder": cell.folder,
        "note": cell.note,
        "mount": cell.mount,
        "sheet": sheet_key,
        "cell": cell_index,
        "size": [img.size[0], img.size[1]],
        "nine_slice": None if margin == (0, 0, 0, 0) else {
            "px": list(margin),
            "uv": [round(margin[0] / img.size[0], 4), round(margin[1] / img.size[1], 4),
                   round(margin[2] / img.size[0], 4), round(margin[3] / img.size[1], 4)],
        },
        "scale_hint": cell.scale_hint,
        "engine_path": "/Game/UI/BlackRiver/%s/%s" % (cell.folder, cell.asset_id),
    })


def slice_cell(cell_img: Image.Image, bg, tol, pad_ratio) -> Optional[Image.Image]:
    rgb = np.array(cell_img.convert("RGB"))
    bgmask = flood_background(rgb, bg, tol)
    alpha = np.where(bgmask, 0, 255).astype(np.uint8)
    alpha = strip_dark_fringe(rgb, alpha)
    alpha = keep_dominant(alpha)
    bb = alpha_bbox(alpha)
    if bb is None:
        return None
    x0, y0, x1, y1 = bb
    if x1 - x0 < 4 or y1 - y0 < 4:
        return None
    sub_rgb = rgb[y0:y1, x0:x1]
    sub_a = alpha[y0:y1, x0:x1]
    img = to_rgba(sub_rgb, sub_a)
    return pad_square(img, pad_ratio) if pad_ratio > 0 else img


def split_components(img: Image.Image) -> List[Image.Image]:
    """按 Alpha 连通域拆件（用于箭头上下两枚、分段格满/空两件）。"""
    a = np.array(img)[:, :, 3] > 8
    h, w = a.shape
    seen = np.zeros_like(a)
    comps = []
    for y in range(h):
        for x in range(w):
            if not a[y, x] or seen[y, x]:
                continue
            stack = [(y, x)]
            seen[y, x] = True
            pts = []
            while stack:
                cy, cx = stack.pop()
                pts.append((cy, cx))
                for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    ny, nx = cy + dy, cx + dx
                    if 0 <= ny < h and 0 <= nx < w and a[ny, nx] and not seen[ny, nx]:
                        seen[ny, nx] = True
                        stack.append((ny, nx))
            if len(pts) > 200:
                ys = [p[0] for p in pts]
                xs = [p[1] for p in pts]
                comps.append((min(xs), min(ys), max(xs) + 1, max(ys) + 1))
    comps.sort(key=lambda b: (b[1] // max(1, h // 4), b[0]))
    out = []
    for b in comps:
        out.append(img.crop(b))
    return out


def split_rail_thumb(img: Image.Image) -> Tuple[Image.Image, Image.Image]:
    """把"轨+滑块"一格拆成轨道与滑块两张（轨道内滑块位置用轨道色补平）。"""
    arr = np.array(img).astype(np.int16)
    rgb, alpha = arr[:, :, :3], arr[:, :, 3]
    r, g, b = rgb[:, :, 0], rgb[:, :, 1], rgb[:, :, 2]
    # 金色滑块：R 高、B 明显低于 R、饱和度较高
    gold = (alpha > 96) & (r > 140) & (r - b > 60) & (g > 100)
    keep = alpha > 96
    if gold.sum() < 50 or keep.sum() < 200:
        return img, img
    # 滑块 bbox
    ys, xs = np.nonzero(gold)
    thumb_box = (xs.min(), ys.min(), xs.max() + 1, ys.max() + 1)
    thumb = img.crop(thumb_box)

    # 轨道：金色像素替换为轨道主色（取非金像素中位数）
    track_rgb = rgb.copy()
    non_gold = keep & ~gold
    if non_gold.sum() > 0:
        med = np.median(rgb[non_gold], axis=0)
        track_rgb[gold] = med
    track = to_rgba(track_rgb.astype(np.uint8), np.where(keep, 255, 0).astype(np.uint8))
    return track, thumb


def process_sheet(sheet: Sheet) -> None:
    path = find_source(sheet.glob_prefix, sheet.prefer)
    src = Image.open(path).convert("RGB")
    W, H = src.size
    print("  [%s] %s  %dx%d" % (sheet.key, os.path.basename(path), W, H))

    cw, ch = W / sheet.cols, H / sheet.rows
    idx = 0
    for r in range(sheet.rows):
        for c in range(sheet.cols):
            cell_def = sheet.cells[idx] if idx < len(sheet.cells) else None
            idx += 1
            if cell_def is None:
                continue
            box = (int(round(c * cw)), int(round(r * ch)), int(round((c + 1) * cw)), int(round((r + 1) * ch)))
            crop = src.crop(box)

            if sheet.tile:
                inset = sheet.inset
                crop = crop.crop((inset, inset, crop.width - inset, crop.height - inset))
                img = crop.convert("RGBA")
                img = img.resize((cell_def.out_size, cell_def.out_size), Image.LANCZOS)
                emit(cell_def, img, sheet.key, idx - 1)
                continue

            sliced = slice_cell(crop, sheet.bg, sheet.bg_tol, sheet.cell_pad)
            if sliced is None:
                print("     ! 空格位跳过: %s" % (cell_def.asset_id or cell_def.note))
                continue

            if cell_def.split == "components":
                parts = split_components(sliced)
                ids = list(cell_def.split_ids) or ["%s_A" % cell_def.asset_id, "%s_B" % cell_def.asset_id]
                for i, part in enumerate(parts[:len(ids)]):
                    sub = Cell(asset_id=ids[i], folder=cell_def.folder,
                               note="%s·%d" % (cell_def.note, i + 1), mount=cell_def.mount,
                               out_size=cell_def.out_size)
                    part = pad_square(part, 0.02)
                    part = resize_max(part, cell_def.out_size, True)
                    emit(sub, part, sheet.key, idx - 1)
            elif cell_def.split == "rail_thumb":
                track, thumb = split_rail_thumb(sliced)
                ids = list(cell_def.split_ids) or ["UI_Scroll_Track", "UI_Scroll_Thumb"]
                emit(Cell(asset_id=ids[0], folder=cell_def.folder, note="滚动条轨道",
                          mount="对话记录滚动条槽", out_size=128),
                     resize_max(track, 128, True), sheet.key, idx - 1)
                emit(Cell(asset_id=ids[1], folder=cell_def.folder, note="滚动条滑块",
                          mount="对话记录滚动条滑块", out_size=128),
                     resize_max(thumb, 128, True), sheet.key, idx - 1)
            else:
                img = resize_max(sliced, cell_def.out_size, cell_def.keep_aspect)
                emit(cell_def, img, sheet.key, idx - 1)


def process_logo() -> None:
    path = find_source(LOGO.glob_prefix, LOGO.prefer)
    src = Image.open(path).convert("RGB")
    print("  [%s] %s  %dx%d" % (LOGO.key, os.path.basename(path), src.size[0], src.size[1]))
    rgb = np.array(src)
    bgmask = flood_background(rgb, LOGO.bg, LOGO.bg_tol)
    alpha = strip_dark_fringe(rgb, np.where(bgmask, 0, 255).astype(np.uint8))

    # 整图版（保留深底，供主菜单/封面）
    full = src.convert("RGBA")
    folder = os.path.join(OUT_ROOT, "Logo")
    os.makedirs(folder, exist_ok=True)
    full.save(os.path.join(folder, "UI_Logo_BlackRiver_Full.png"))
    CATALOG.append({
        "id": "UI_Logo_BlackRiver_Full", "file": "Logo/UI_Logo_BlackRiver_Full.png", "folder": "Logo",
        "note": "《黑河商路》主视觉 Logo（深底整图）", "mount": "主菜单 / 启动画面 / 封面",
        "sheet": "2D-09", "cell": 0, "size": [full.size[0], full.size[1]], "nine_slice": None,
        "scale_hint": "1920×1080", "engine_path": "/Game/UI/BlackRiver/Logo/UI_Logo_BlackRiver_Full",
    })

    bb = alpha_bbox(alpha)
    if bb:
        x0, y0, x1, y1 = bb
        crest = to_rgba(rgb[y0:y1, x0:x1], alpha[y0:y1, x0:x1])
        crest = pad_square(crest, 0.03).resize((1024, 1024), Image.LANCZOS)
        crest.save(os.path.join(folder, "UI_Logo_BlackRiver_Crest.png"))
        CATALOG.append({
            "id": "UI_Logo_BlackRiver_Crest", "file": "Logo/UI_Logo_BlackRiver_Crest.png", "folder": "Logo",
            "note": "纹章本体（抠底 1:1）", "mount": "小尺寸复用 / 水印",
            "sheet": "2D-09", "cell": 0, "size": [1024, 1024], "nine_slice": None,
            "scale_hint": "64–512", "engine_path": "/Game/UI/BlackRiver/Logo/UI_Logo_BlackRiver_Crest",
        })


# --------------------------------------------------------------------------------------
# 组合件（Composites）：把"按业务必须成对使用"的部件预合成，减少 HUD 侧拼装
# --------------------------------------------------------------------------------------
def build_composites() -> None:
    folder = os.path.join(OUT_ROOT, "Composites")
    os.makedirs(folder, exist_ok=True)

    idx = {a["id"]: os.path.join(OUT_ROOT, a["file"]) for a in CATALOG}

    def load(aid) -> Optional[Image.Image]:
        p = idx.get(aid)
        return Image.open(p).convert("RGBA") if p and os.path.exists(p) else None

    # 1) 肖像托框 + 深底：档案与对话头像共用（68×68 / 96×96 两档由引擎缩放）
    frame = load("UI_Frame_Portrait")
    if frame:
        m = nine_slice_margin(frame)
        canvas = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
        draw_nine_slice(canvas, frame, (0, 0, 256, 256), m)
        inner = Image.new("RGBA", (192, 192), (11, 16, 24, 255))
        canvas.alpha_composite(inner, (32, 32))
        canvas.save(os.path.join(folder, "CMP_PortraitFrame_256.png"))
        CATALOG.append({
            "id": "CMP_PortraitFrame_256", "file": "Composites/CMP_PortraitFrame_256.png",
            "folder": "Composites", "note": "肖像托框 + 黑曜石内腔（直接垫在头像下）",
            "mount": "档案肖像 / 对话头像", "sheet": "composite", "cell": -1,
            "size": [256, 256], "nine_slice": None, "scale_hint": "68–96",
            "engine_path": "/Game/UI/BlackRiver/Composites/CMP_PortraitFrame_256",
        })

    # 2) 槽位 + 稀有度色叉：4 档稀有度预合成（金/蓝/绿/灰），引擎也可 Tint
    slot = load("UI_Slot_Filled")
    if slot:
        for rarity, color in (("Common", (150, 156, 164)), ("Uncommon", (66, 168, 96)),
                              ("Rare", (60, 132, 220)), ("KeyItem", (214, 172, 60))):
            canvas = slot.copy()
            px = canvas.load()
            w, h = canvas.size
            for yy in range(h):
                for xx in range(w):
                    r, g, b, a = px[xx, yy]
                    if a > 0 and (r + g + b) / 3.0 > 110 and abs(r - g) < 24 and abs(g - b) < 24:
                        px[xx, yy] = (color[0], color[1], color[2], a)
            canvas.save(os.path.join(folder, "CMP_Slot_%s.png" % rarity))
            CATALOG.append({
                "id": "CMP_Slot_%s" % rarity, "file": "Composites/CMP_Slot_%s.png" % rarity,
                "folder": "Composites", "note": "行囊槽位·%s 色框" % rarity, "mount": "行囊槽位",
                "sheet": "composite", "cell": -1, "size": [canvas.size[0], canvas.size[1]],
                "nine_slice": None, "scale_hint": "52–104",
                "engine_path": "/Game/UI/BlackRiver/Composites/CMP_Slot_%s" % rarity,
            })


# --------------------------------------------------------------------------------------
# 合成预览：验证九宫格边距与搭色（1280×720）
# --------------------------------------------------------------------------------------
def build_previews() -> None:
    """用真实切片按 1280×720 合成几屏，验证九宫格边距与搭色（不依赖引擎）。"""
    os.makedirs(PREVIEW_DIR, exist_ok=True)
    idx = {a["id"]: a for a in CATALOG}

    def spr(aid):
        a = idx.get(aid)
        return Image.open(os.path.join(OUT_ROOT, a["file"])).convert("RGBA") if a else None

    def marg(aid):
        a = idx.get(aid)
        return tuple(a["nine_slice"]["px"]) if a and a.get("nine_slice") else (0, 0, 0, 0)

    def panel(dst, aid, box, tint=None):
        im = spr(aid)
        if im:
            draw_nine_slice(dst, im, box, marg(aid), tint)

    def icon(dst, aid, x, y, s):
        im = spr(aid)
        if im:
            dst.alpha_composite(im.resize((s, s), Image.LANCZOS), (int(x), int(y)))

    def icon_fit(dst, aid, x, y, w, h):
        im = spr(aid)
        if im:
            dst.alpha_composite(im.resize((w, h), Image.LANCZOS), (int(x), int(y)))

    BG = (7, 10, 16, 255)

    # ---------- 1) 探索 HUD ----------
    c = Image.new("RGBA", (1280, 720), BG)
    panel(c, "UI_Compass_Track", (430, 20, 420, 34))
    for i, pid in enumerate(["POI_LordCheckpoint", "POI_CaravanCamp", "POI_HerbalistShed",
                             "POI_RiverDock", "POI_CrossroadMarket", "POI_RiverBridge"]):
        icon(c, pid, 452 + i * 68, 24, 26)
    icon(c, "UI_Compass_Pointer", 619, 52, 22)
    icon(c, "UI_Crosshair_Reticle", 616, 336, 48)
    panel(c, "UI_Prompt_FloatingBar", (560, 396, 176, 34))
    icon(c, "UI_Prompt_DiamondAnchor", 629, 360, 22)
    icon(c, "UI_Key_E", 566, 400, 22)
    for i, (aid, tint, ratio) in enumerate([("UI_Vital_HP", (196, 48, 44), 0.62),
                                            ("UI_Vital_AP", (74, 170, 92), 0.78),
                                            ("UI_Vital_Poise", (216, 176, 76), 0.35)]):
        y = 560 + i * 30
        panel(c, "UI_Bar_TrackFrame", (240, y, 260, 18))
        fill = spr("UI_Bar_FillSegment")
        if fill:
            fw = int(258 * ratio)
            piece = fill.resize((fw, 14), Image.LANCZOS)
            solid = Image.new("RGBA", piece.size, tint + (255,))
            solid.putalpha(piece.split()[3])
            c.alpha_composite(solid, (241, y + 2))
        icon(c, aid, 210, y - 2, 22)
    panel(c, "UI_Toast_Notification", (440, 96, 400, 36))
    icon(c, "UI_Notify", 450, 104, 22)
    icon(c, "UI_Stealth_Hidden", 1200, 40, 26)
    c.save(os.path.join(PREVIEW_DIR, "Preview_01_HUD.png"))

    # ---------- 2) 对话模态窗 ----------
    c = Image.new("RGBA", (1280, 720), BG)
    panel(c, "UI_Panel_ModalGold", (150, 260, 980, 428))
    panel(c, "UI_Panel_HeaderBanner", (150, 260, 980, 46))
    icon_fit(c, "CMP_PortraitFrame_256", 164, 250, 60, 60)
    icon_fit(c, "Portrait_NPC_CaptainVance", 172, 258, 44, 44)
    icon(c, "UI_Fac_Lordship", 232, 270, 26)
    icon(c, "UI_Emo_Alert", 1006, 272, 24)
    for i, aid in enumerate(["UI_Card_DialogueHover", "UI_Card_DialogueNormal", "UI_Card_DialogueNormal"]):
        y = 382 + i * 56
        panel(c, aid, (176, y, 780, 44))
        icon(c, "UI_Badge_HotkeySquare", 184, y + 7, 30)
        icon(c, ["UI_Skill_Speech", "UI_Skill_Barter", "UI_Skill_Sneak"][i], 224, y + 10, 24)
    panel(c, "UI_Btn_DangerNormal", (1024, 266, 92, 34))
    panel(c, "UI_Panel_SubContainer", (176, 320, 780, 46))
    icon_fit(c, "UI_Divider_Gold", 440, 340, 300, 32)
    panel(c, "UI_Scroll_Track", (966, 382, 12, 150))
    panel(c, "UI_Scroll_Thumb", (966, 400, 12, 44))
    c.save(os.path.join(PREVIEW_DIR, "Preview_02_Dialogue.png"))

    # ---------- 3) 行囊 ----------
    c = Image.new("RGBA", (1280, 720), BG)
    panel(c, "UI_Panel_ModalGold", (170, 90, 940, 540))
    panel(c, "UI_Panel_HeaderBanner", (170, 90, 940, 44))
    panel(c, "UI_Tab_NavActive", (186, 96, 116, 32))
    panel(c, "UI_Tab_NavInactive", (306, 96, 116, 32))
    items = ["Item_PlayerCoins", "Item_TradeCharter", "Item_SmuggledHerbs", "Item_CaravanLedger",
             "Item_FeverRemedy", "Item_BlackMarketHerbs", "Item_TaxSealCopy", "Item_SmuggleToken",
             "Item_DockBribeNote", "Item_LockpickSet", "Item_CaravanManifest", "UI_Icon_EmptyPouch"]
    slot_of = [("CMP_Slot_KeyItem", 0), ("CMP_Slot_KeyItem", 1), ("CMP_Slot_KeyItem", 2),
               ("CMP_Slot_KeyItem", 3), ("CMP_Slot_KeyItem", 4), ("CMP_Slot_KeyItem", 5),
               ("CMP_Slot_KeyItem", 6), ("CMP_Slot_KeyItem", 7), ("CMP_Slot_KeyItem", 8),
               ("CMP_Slot_Uncommon", 9), ("CMP_Slot_Common", 10), ("CMP_Slot_Common", 11)]
    for i in range(20):
        col, rowi = i % 5, i // 5
        x, y = 196 + col * 112, 160 + rowi * 108
        if i == 3:
            icon(c, "UI_Slot_Selected", x, y, 104)
        elif i < 12:
            icon(c, slot_of[i][0], x, y, 104)
        else:
            icon(c, "UI_Slot_Empty", x, y, 104)
        if i < 12:
            icon(c, items[i], x + 13, y + 13, 78)
    icon(c, "UI_Stolen", 286, 246, 24)
    panel(c, "UI_Panel_DocFrame", (820, 160, 270, 360))
    icon_fit(c, "Doc_CaravanLedger", 836, 178, 238, 324)
    panel(c, "UI_Row_ListCard", (196, 570, 600, 40))
    panel(c, "UI_Box_AlertRed", (820, 530, 270, 40))
    c.save(os.path.join(PREVIEW_DIR, "Preview_03_Inventory.png"))

    # ---------- 4) 角色档案 ----------
    c = Image.new("RGBA", (1280, 720), BG)
    panel(c, "UI_Panel_ModalGold", (300, 70, 680, 580))
    icon_fit(c, "CMP_PortraitFrame_256", 332, 102, 112, 112)
    icon_fit(c, "Portrait_Player", 346, 116, 84, 84)
    for i, aid in enumerate(["UI_Attr_Strength", "UI_Attr_Perception", "UI_Attr_Endurance",
                             "UI_Attr_Charisma", "UI_Attr_Intelligence", "UI_Attr_Agility", "UI_Attr_Luck"]):
        icon(c, aid, 470, 108 + i * 42, 34)
        for k in range(min(7, i + 2)):
            icon_fit(c, "UI_Pip_SpecialFull", 516 + k * 13, 118 + i * 42, 10, 16)
        for k in range(min(7, i + 2), 10):
            icon_fit(c, "UI_Pip_SpecialEmpty", 516 + k * 13, 118 + i * 42, 10, 16)
    for i, aid in enumerate(["UI_Skill_Speech", "UI_Skill_Barter", "UI_Skill_Sneak", "UI_Skill_Lockpick",
                             "UI_Skill_Sleight", "UI_Skill_Melee", "UI_Skill_Observation"]):
        y = 110 + i * 62
        panel(c, "UI_Row_ListCard", (700, y, 250, 52))
        icon(c, aid, 712, y + 9, 34)
    panel(c, "UI_Box_AlertRed", (340, 232, 260, 44))
    icon(c, "UI_Wanted_Bounty", 350, 243, 24)
    panel(c, "UI_Box_InfoCyan", (340, 286, 260, 44))
    icon(c, "UI_Reputation", 350, 297, 24)
    c.save(os.path.join(PREVIEW_DIR, "Preview_04_CharacterSheet.png"))

    # ---------- 5) 任务图谱 ----------
    c = Image.new("RGBA", (1280, 720), BG)
    panel(c, "UI_Panel_SideCard", (300, 120, 640, 420))
    for i, (q, st) in enumerate([("UI_Quest_Q1_TradeDispute", "UI_QuestObj_Active"),
                                 ("UI_Quest_Q2_HerbShortage", "UI_QuestObj_Completed"),
                                 ("UI_Quest_Q3_SmugglerUndercurrent", "UI_QuestObj_Invalidated"),
                                 ("UI_Quest_Q4_BlackRiverUpheaval", "UI_QuestObj_Active")]):
        y = 150 + i * 84
        panel(c, "UI_Row_ListCard", (320, y, 600, 62))
        icon(c, q, 334, y + 13, 36)
        icon(c, st, 876, y + 19, 24)
    c.save(os.path.join(PREVIEW_DIR, "Preview_05_QuestLog.png"))

    # ---------- 6) 存档浏览器 ----------
    c = Image.new("RGBA", (1280, 720), BG)
    panel(c, "UI_Panel_ModalGold", (250, 100, 780, 480))
    for i, aid in enumerate(["UI_Save_LordCheckpoint", "UI_Save_CaravanCamp", "UI_Save_HerbalistShed",
                             "UI_Save_RiverDock", "UI_Save_CrossroadMarket", "UI_Save_SouthFerry"]):
        y = 130 + i * 72
        panel(c, "UI_Row_ListCard", (280, y, 720, 60))
        icon(c, aid, 292, y + 6, 48)
        panel(c, "UI_Pill_Tag", (860, y + 18, 110, 24))
    c.save(os.path.join(PREVIEW_DIR, "Preview_06_SaveBrowser.png"))

    # ---------- 7) 图标接触表 ----------
    thumbs = [a for a in CATALOG if a["folder"] in
              ("Factions", "POI", "Items", "Status", "Attributes", "Emotions", "Quests", "Landmarks", "HUD")]
    cell = 96
    cols = 12
    c = Image.new("RGBA", (cols * cell, max(1, (len(thumbs) + cols - 1) // cols) * cell), BG)
    for i, a in enumerate(thumbs):
        im = Image.open(os.path.join(OUT_ROOT, a["file"])).convert("RGBA")
        im.thumbnail((cell - 12, cell - 12), Image.LANCZOS)
        c.alpha_composite(im, ((i % cols) * cell + (cell - im.width) // 2,
                               (i // cols) * cell + (cell - im.height) // 2))
    c.save(os.path.join(PREVIEW_DIR, "Preview_07_ContactSheet.png"))

    # ---------- 8) 框架件接触表（透明棋盘） ----------
    frames = [a for a in CATALOG if a["folder"] in ("Chrome", "Controls", "HUD", "Composites", "Map")]
    cw, chh = 300, 180
    cols = 6
    c = Image.new("RGBA", (cols * cw, max(1, (len(frames) + cols - 1) // cols) * chh), (30, 34, 42, 255))
    for y in range(c.size[1]):
        for x in range(c.size[0]):
            if ((x // 16) + (y // 16)) % 2 == 0:
                c.putpixel((x, y), (44, 48, 56, 255))
    for i, a in enumerate(frames):
        im = Image.open(os.path.join(OUT_ROOT, a["file"])).convert("RGBA")
        im.thumbnail((cw - 16, chh - 16), Image.LANCZOS)
        c.alpha_composite(im, ((i % cols) * cw + 8, (i // cols) * chh + 8))
    c.save(os.path.join(PREVIEW_DIR, "Preview_08_Frames.png"))


# --------------------------------------------------------------------------------------
# 清单输出
# --------------------------------------------------------------------------------------
def write_catalog() -> None:
    CATALOG.sort(key=lambda a: (a["folder"], a["id"]))
    with open(os.path.join(OUT_ROOT, "_catalog.json"), "w", encoding="utf-8") as f:
        json.dump({"generated_by": "Scripts/ui/slice_blackriver_ui.py",
                   "source": os.path.relpath(SRC_DIR, PROJECT).replace("\\", "/"),
                   "count": len(CATALOG), "assets": CATALOG}, f, ensure_ascii=False, indent=2)

    lines = ["# 《黑河商路》2D 素材清单（切图产物）", "",
             "> 由 `Scripts/ui/slice_blackriver_ui.py` 自动生成，勿手改。共 **%d** 件。" % len(CATALOG), ""]
    folders: Dict[str, List[Dict]] = {}
    for a in CATALOG:
        folders.setdefault(a["folder"], []).append(a)
    for folder in sorted(folders):
        lines.append("## %s（%d 件）" % (folder, len(folders[folder])))
        lines.append("")
        lines.append("| 素材 ID | 中文名 | 尺寸 | 九宫格(px) | 挂载点 |")
        lines.append("| :--- | :--- | :--- | :--- | :--- |")
        for a in folders[folder]:
            m = a["nine_slice"]["px"] if a.get("nine_slice") else "—"
            lines.append("| `%s` | %s | %dx%d | %s | %s |" % (
                a["id"], a["note"], a["size"][0], a["size"][1], m, a["mount"]))
        lines.append("")
    with open(os.path.join(OUT_ROOT, "_CATALOG.md"), "w", encoding="utf-8") as f:
        f.write("\n".join(lines))


def load_existing_catalog() -> int:
    """源合图被上游 DevAsset 归档后，仍可基于已有切图重出预览/清单。"""
    path = os.path.join(OUT_ROOT, "_catalog.json")
    if not os.path.exists(path):
        return 0
    with open(path, "r", encoding="utf-8") as f:
        data = json.load(f)
    CATALOG.clear()
    CATALOG.extend(data.get("assets", []))
    return len(CATALOG)


def main() -> int:
    previews_only = "--previews-only" in sys.argv
    if previews_only:
        n = load_existing_catalog()
        print("仅重出预览（沿用现有 %d 件切图）" % n)
        build_previews()
        return 0

    if not os.path.isdir(SRC_DIR):
        print("源目录不存在: %s" % SRC_DIR)
        print("（可用 --previews-only 基于既有切图重出预览）")
        return 1
    if os.path.isdir(OUT_ROOT):
        shutil.rmtree(OUT_ROOT)
    for f in ("Factions", "POI", "Items", "Portraits", "Documents", "Status", "Attributes",
              "Emotions", "Quests", "Landmarks", "Logo", "Chrome", "Controls", "Map", "HUD",
              "Textures", "Composites"):
        os.makedirs(os.path.join(OUT_ROOT, f), exist_ok=True)

    print("切图输出 → %s" % OUT_ROOT)
    for sheet in SHEETS:
        process_sheet(sheet)
    process_logo()
    build_composites()
    write_catalog()
    print("清单：_catalog.json / _CATALOG.md（%d 件）" % len(CATALOG))

    try:
        build_previews()
        print("预览：%s" % PREVIEW_DIR)
    except Exception as exc:  # 预览失败不影响切图产物
        print("预览生成失败（不影响切图）: %r" % (exc,))
    return 0


if __name__ == "__main__":
    sys.exit(main())
