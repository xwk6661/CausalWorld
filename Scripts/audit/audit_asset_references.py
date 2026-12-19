# -*- coding: utf-8 -*-
r"""TheCovertWeb · 素材引用体检（只读）

对指定目录下的资产查询「谁在引用它」，用于判断某个资产是否仍被项目使用。
输出 Saved/AssetReferenceReport.json。

用法：
  UnrealEditor-Cmd.exe <PROJECT>.uproject -run=pythonscript -script="<本脚本>" -nullrhi -unattended -nosplash
"""

import json
import os

import unreal

TARGET_ROOTS = [
    "/Game/World/Materials/Textures/BlackRiver",
    "/Game/UI/BlackRiver",
]
REPORT_PATH = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()),
                           "Saved", "AssetReferenceReport.json")


def main():
    library = unreal.EditorAssetLibrary
    registry = unreal.AssetRegistryHelpers.get_asset_registry()

    report = {}
    for root in TARGET_ROOTS:
        rows = {}
        assets = registry.get_assets_by_path(root, recursive=True)
        for data in assets:
            path = str(data.package_name)
            try:
                # AssetRegistry 直查（5.6 中 EditorAssetLibrary 的签名不接受关键字参数）
                package_name = str(data.package_name)
                refs = registry.get_referencers(package_name, unreal.AssetRegistryDependencyOptions())
                refs = [str(r) for r in refs]
                if not refs:
                    refs = [str(r) for r in library.find_package_referencers_for_asset(path)]
            except Exception as exc:  # noqa: BLE001
                rows[path] = {"error": repr(exc)}
                continue
            refs = sorted(set(refs))
            rows[path] = {"count": len(refs), "referencers": refs[:12]}
        report[root] = rows

    os.makedirs(os.path.dirname(REPORT_PATH), exist_ok=True)
    with open(REPORT_PATH, "w", encoding="utf-8") as handle:
        json.dump(report, handle, ensure_ascii=False, indent=2)

    for root, rows in report.items():
        unused = [p for p, v in rows.items() if v.get("count", 0) == 0]
        unreal.log("[CWUI-ref] %s 资产=%d 无引用=%d" % (root, len(rows), len(unused)))
        for p in unused[:20]:
            unreal.log("[CWUI-ref]   无引用: %s" % p)


if __name__ == "__main__":
    main()
