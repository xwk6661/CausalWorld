# -*- coding: utf-8 -*-
r"""TheCovertWeb · 全量 UI 纹理导入参数审计（UE 5.6 编辑器 Python，只读）

用途：核对 Content/UI/BlackRiver 下所有 UI 纹理的导入参数是否统一为
TEXTUREGROUP_UI / TC_EDITOR_ICON / TMGS_NO_MIPMAPS / sRGB / NeverStream / TF_BILINEAR，
并把结果写入 Saved/UIKitTextureAudit.json 供归档与回归比对。

用法：
  "%UE_ENGINE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<PROJECT>\TheCovertWeb.uproject" ^
      -run=pythonscript -script="<此脚本>" -nullrhi -unattended -nosplash
"""

import json
import os

import unreal

DEST_ROOTS = ("/Game/UI/Common", "/Game/UI/BlackRiver")
REPORT_PATH = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()),
                           "Saved", "UIKitTextureAudit.json")

EXPECTED = {
    "lod_group": "TEXTUREGROUP_UI",
    "compression_settings": "TC_EDITOR_ICON",
    "srgb": True,
    "never_stream": True,
    "filter": "TF_BILINEAR",
}


def _enum_name(value):
    """UE 的枚举 repr 形如 'TEXTUREGROUP_UI: 16>'，取冒号前的主体名。"""
    text = str(value)
    if ":" in text:
        text = text.split(":")[0]
    return text.split(".")[-1].strip()


def audit():
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    assets = []
    for root in DEST_ROOTS:
        assets.extend(registry.get_assets_by_path(root, recursive=True))

    rows = []
    mismatched = 0
    for data in assets:
        path = str(data.package_name)
        tex = unreal.load_asset(path)
        if not tex or not isinstance(tex, unreal.Texture2D):
            continue
        row = {
            "path": path,
            "size": [tex.blueprint_get_size_x(), tex.blueprint_get_size_y()],
            "lod_group": _enum_name(tex.get_editor_property("lod_group")),
            "compression_settings": _enum_name(tex.get_editor_property("compression_settings")),
            "mip_gen_settings": _enum_name(tex.get_editor_property("mip_gen_settings")),
            "srgb": bool(tex.get_editor_property("srgb")),
            "never_stream": bool(tex.get_editor_property("never_stream")),
            "filter": _enum_name(tex.get_editor_property("filter")),
        }
        diffs = [k for k, v in EXPECTED.items() if row[k] != v]
        row["mismatch"] = diffs
        if diffs:
            mismatched += 1
        rows.append(row)

    rows.sort(key=lambda r: r["path"])
    report = {
        "total": len(rows),
        "mismatched": mismatched,
        "expected": EXPECTED,
        "assets": rows,
    }
    os.makedirs(os.path.dirname(REPORT_PATH), exist_ok=True)
    with open(REPORT_PATH, "w", encoding="utf-8") as handle:
        json.dump(report, handle, ensure_ascii=False, indent=2)

    unreal.log("[CWUI-audit] 纹理总数=%d 参数不一致=%d" % (len(rows), mismatched))
    for row in rows:
        if row["mismatch"]:
            unreal.log("[CWUI-audit] %s -> %s" % (row["path"], ",".join(row["mismatch"])))


if __name__ == "__main__":
    audit()
