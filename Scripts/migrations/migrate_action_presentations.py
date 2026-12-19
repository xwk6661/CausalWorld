"""
UE5 编辑器幂等脚本（Phase 3）：一键生成 L2 动作语义演出库骨架
  - /Game/Data/Characters/DT_ActionPresentations
  - /Game/Data/Characters/DA_ActionPresentations
并自动注册到 Project Settings -> Game -> TheCovertWeb (Config/DefaultGame.ini)。

美术/策划随后只需在编辑器中打开 DT_ActionPresentations，将制作好的 UAnimMontage
或 UAnimSequence 拖入对应行即可生效，无需修改 C++。
"""

import csv
import io
import os
import unreal

PKG_PATH = "/Game/Data/Characters"
DT_NAME = "DT_ActionPresentations"
DA_NAME = "DA_ActionPresentations"

DEFAULT_ROWS = [
    ("WhisperDeal_Default", "Pres.Social.WhisperDeal", "None", "None", "None", "True", 130.0, "True", 1.5),
    ("WhisperDeal_Coward", "Pres.Social.WhisperDeal", "Trait.Coward", "None", "None", "False", 95.0, "True", 2.0),
    ("Confront_Default", "Pres.Social.Confront", "None", "None", "None", "True", 160.0, "True", 1.5),
    ("Inspect_Default", "Pres.Inspect.Search", "None", "None", "None", "False", 110.0, "True", 1.5),
    ("Evade_Default", "Pres.Evade.Flee", "None", "None", "None", "False", 200.0, "False", 1.2),
    ("Report_Default", "Pres.Social.Report", "None", "None", "None", "True", 140.0, "True", 1.5),
    ("WhisperRumor_Default", "Pres.Social.WhisperRumor", "None", "None", "None", "True", 120.0, "True", 1.5),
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
                    unreal.log(f"[Phase3] Keeping existing CWProjectSettings.{key}.")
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
        "---", "PresentationTag", "ArchetypeOrTraitFilter",
        "StagingMontage", "FallbackSequence", "bUseUpperBodySlot",
        "PreferredDistance", "bFaceTarget", "FallbackDuration"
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
        dt_factory.struct = unreal.CWActionPresentationRow.static_struct()
        dt = asset_tools.create_asset(DT_NAME, PKG_PATH, unreal.DataTable, dt_factory)
        if dt is None:
            raise RuntimeError(f"Failed to create {dt_full}")

    if dt_created or not dt.get_row_names():
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, build_csv_payload())
        unreal.EditorAssetLibrary.save_loaded_asset(dt)
    else:
        unreal.log(f"[Phase3] Keeping existing rows in {dt_full}.")

    da_full = f"{PKG_PATH}/{DA_NAME}"
    da = unreal.load_asset(da_full)
    da_created = da is None
    if da is None:
        da_factory = unreal.DataAssetFactory()
        da_factory.set_editor_property("data_asset_class", unreal.CWActionPresentationDataAsset)
        da = asset_tools.create_asset(DA_NAME, PKG_PATH, unreal.CWActionPresentationDataAsset, da_factory)
        if da is None:
            raise RuntimeError(f"Failed to create {da_full}")

    if da_created or not da.get_editor_property("presentation_table"):
        da.set_editor_property("presentation_table", dt)
        unreal.EditorAssetLibrary.save_loaded_asset(da)

    register_project_setting(
        "/Script/TheCovertWeb.CWProjectSettings",
        "ActionPresentationLibrary",
        f"{da_full}.{DA_NAME}",
    )
    unreal.log(f"[Phase3] Generated {dt_full} & {da_full} and registered to CWProjectSettings.")


if __name__ == "__main__":
    main()
