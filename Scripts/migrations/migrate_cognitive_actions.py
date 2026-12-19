"""
UE5 编辑器幂等脚本（Phase 2）：一键生成 L2 认知动作目录资产
  - /Game/Data/AI/DT_CognitiveActions（10 项跨场景通用动作）
  - /Game/Data/AI/DA_CognitiveActions（关联上述 DataTable）
并自动注册到 Project Settings -> Game -> TheCovertWeb (Config/DefaultGame.ini)。

运行方式（UE5 编辑器 Python 控制台或命令行）：
  UnrealEditor-Cmd.exe TheCovertWeb.uproject -run=pythonscript -script="Scripts/migrations/migrate_cognitive_actions.py"
"""

import csv
import io
import os
import unreal

PKG_PATH = "/Game/Data/AI"
DT_NAME = "DT_CognitiveActions"
DA_NAME = "DA_CognitiveActions"

DEFAULT_ROWS = [
    ("MaintainRoutine", "MaintainRoutine", "维持日常工作或按兵不动，暂不采取激进举动", "HoldRoutine", "None", "()", "()", 50, "False", "False", "Pres.Routine.Hold", "CogFallback.MaintainRoutine"),
    ("InspectTarget", "InspectTarget", "亲自走近目标物件、容器或嫌疑人进行物理查验", "ApproachAndInspect", "Interactable", "()", "()", 70, "False", "False", "Pres.Inspect.Search", "CogFallback.InspectTarget"),
    ("ConfrontNPC", "ConfrontNPC", "走近目标当面质问或施压对峙（非暴力）", "ApproachAndEngageSocial", "LivingNonSelf", "()", "()", 85, "False", "False", "Pres.Social.Confront", "CogFallback.ConfrontNPC"),
    ("NegotiateBackroom", "NegotiateBackroom", "私下接触目标提出秘密交易、妥协或花钱/用职权消灾封口", "ApproachAndEngageSocial", "LivingNonSelf", "()", "()", 82, "True", "False", "Pres.Social.WhisperDeal", "CogFallback.NegotiateBackroom"),
    ("EvadeThreat", "EvadeThreat", "因畏惧或避险而迅速拉开距离、回避或撤离现场", "EvadeOrFlee", "LivingNonSelf", "()", "()", 88, "False", "False", "Pres.Evade.Flee", "CogFallback.EvadeThreat"),
    ("SpreadRumor", "SpreadRumor", "主动找在场其他角色传递消息、通风报信或散布风声", "ApproachAndRelay", "LivingNonSelf", "()", "()", 72, "False", "False", "Pres.Social.WhisperRumor", "CogFallback.SpreadRumor"),
    ("ReportToAuthority", "ReportToAuthority", "立刻前往向具备执法或领导权威的上级举报异常", "ApproachAndRelay", "AuthorityNPC", "()", '("Authority")', 75, "False", "False", "Pres.Social.Report", "CogFallback.ReportToAuthority"),
    ("LockOrGuardZone", "LockOrGuardZone", "接管并封锁关键区域或哨卡，严禁无关人员通行", "GuardOrLockZone", "Zone", '("EnforceLaw","CanLock")', "()", 65, "False", "False", "Pres.Guard.Lockdown", "CogFallback.LockOrGuardZone"),
    ("RevokeTrustAndAlert", "RevokeTrustAndAlert", "撤销对目标的信任并进入高度戒备状态", "HoldRoutine", "LivingNonSelf", "()", "()", 80, "False", "False", "Pres.Social.RejectAlert", "CogFallback.RevokeTrustAndAlert"),
    ("EngageHostile", "EngageHostile", "拔武器或直接动手展开敌对攻击（仅限关系<=-50或目击重罪）", "EngageHostile", "LivingNonSelf", "()", "()", 100, "False", "True", "Pres.Combat.Engage", "CogFallback.EngageHostile"),
]


def register_project_setting(section: str, key: str, value: str) -> None:
    repo_root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    config_path = os.path.join(repo_root, "Config", "DefaultGame.ini")
    with open(config_path, "r", encoding="utf-8", newline="") as config_file:
        content = config_file.read()
    newline = "\r\n" if "\r\n" in content else "\n"
    lines = content.splitlines()
    current_section = None
    section_index = None
    key_index = None
    for index, line in enumerate(lines):
        stripped = line.strip()
        if stripped.startswith("[") and stripped.endswith("]"):
            current_section = stripped[1:-1].strip()
            if current_section == section and section_index is None:
                section_index = index
            continue
        if current_section == section and "=" in line:
            existing_key, existing_value = line.split("=", 1)
            if existing_key.strip().lower() == key.lower():
                key_index = index
                if existing_value.strip():
                    unreal.log(f"[Phase2] Keeping existing CWProjectSettings.{key}.")
                    return
                break

    if key_index is not None:
        lines[key_index] = f"{key}={value}"
    elif section_index is not None:
        lines.insert(section_index + 1, f"{key}={value}")
    else:
        if lines and lines[-1].strip():
            lines.append("")
        lines.extend((f"[{section}]", f"{key}={value}"))

    with open(config_path, "w", encoding="utf-8", newline="") as config_file:
        config_file.write(newline.join(lines) + newline)


def build_csv_payload() -> str:
    buf = io.StringIO()
    writer = csv.writer(buf)
    writer.writerow([
        "---", "ActionID", "PromptSummary", "BehaviorPrimitive", "TargetType",
        "RequiredAnyCapabilities", "ForbiddenTags", "Priority",
        "bAllowsDealProposal", "bRequiresHostileThreshold",
        "PresentationTag", "FallbackBarkRuleKey"
    ])
    for row in DEFAULT_ROWS:
        writer.writerow(row)
    return buf.getvalue()


def main():
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    if not unreal.EditorAssetLibrary.does_directory_exist(PKG_PATH):
        unreal.EditorAssetLibrary.make_directory(PKG_PATH)

    dt_full = f"{PKG_PATH}/{DT_NAME}"
    dt = unreal.load_asset(dt_full)
    dt_created = dt is None
    if dt is None:
        dt_factory = unreal.DataTableFactory()
        dt_factory.struct = unreal.CWCognitiveActionDef.static_struct()
        dt = asset_tools.create_asset(DT_NAME, PKG_PATH, unreal.DataTable, dt_factory)
        if dt is None:
            raise RuntimeError(f"Failed to create {dt_full}")

    if dt_created or not dt.get_row_names():
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, build_csv_payload())
        unreal.EditorAssetLibrary.save_loaded_asset(dt)
    else:
        unreal.log(f"[Phase2] Keeping existing rows in {dt_full}.")

    da_full = f"{PKG_PATH}/{DA_NAME}"
    da = unreal.load_asset(da_full)
    da_created = da is None
    if da is None:
        da_factory = unreal.DataAssetFactory()
        da_factory.set_editor_property("data_asset_class", unreal.CWCognitiveActionCatalogDataAsset)
        da = asset_tools.create_asset(DA_NAME, PKG_PATH, unreal.CWCognitiveActionCatalogDataAsset, da_factory)
        if da is None:
            raise RuntimeError(f"Failed to create {da_full}")

    if da_created or not da.get_editor_property("action_table"):
        da.set_editor_property("action_table", dt)
        unreal.EditorAssetLibrary.save_loaded_asset(da)

    register_project_setting(
        "/Script/TheCovertWeb.CWProjectSettings",
        "CognitiveActionCatalog",
        f"{da_full}.{DA_NAME}",
    )
    unreal.log(f"[Phase2] Generated {dt_full} & {da_full} and registered to CWProjectSettings.")


if __name__ == "__main__":
    main()
