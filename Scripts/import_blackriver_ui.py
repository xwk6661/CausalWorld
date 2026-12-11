# -*- coding: utf-8 -*-
"""CausalWorld · 《黑河商路》2D 素材导入（UE 5.6 编辑器 Python）

读取 `ArtSource/UI/BlackRiver/_catalog.json`，把切好的 PNG 逐件导入为
`/Game/UI/BlackRiver/<Folder>/<ID>`，并按用途配置纹理参数：

  * UI 类（图标/头像/框体/控件/HUD/文书）：TextureGroup=UI、无 Mip、TC_EDITOR
    （等价 Uncompressed RGBA，即 UI 常用口径）、sRGB、NeverStream；
  * 地表材质类（Textures/）：TextureGroup=World、TC_DEFAULT、保留 Mip。

用法（无头，不需开界面）：
  UnrealEditor-Cmd.exe CausalWorld.uproject -run=pythonscript \
      -script="Scripts/import_blackriver_ui.py" -nullrhi -unattended -nosplash
"""

import json
import os

import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
OUT_ROOT = os.path.join(PROJECT_DIR, "ArtSource", "UI", "BlackRiver")
CATALOG_PATH = os.path.join(OUT_ROOT, "_catalog.json")
DEST_ROOT = "/Game/UI/BlackRiver"

TEXTURE_FOLDER_DEST = {
    "Textures": "/Game/Materials/Textures/BlackRiver",
}


def log(msg):
    unreal.log("[CWUI] " + str(msg))


def _set(tex, name, value):
    try:
        tex.set_editor_property(name, value)
    except Exception as exc:
        log("   [warn] %s.%s = %s 失败: %r" % (tex.get_name(), name, value, exc))


def apply_settings(asset_path, is_surface):
    tex = unreal.load_asset(asset_path)
    if tex is None:
        log("!! 加载失败 %s" % asset_path)
        return False
    if is_surface:
        _set(tex, "lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
        _set(tex, "compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
        _set(tex, "srgb", True)
    else:
        # UI 口径：Uncompressed RGBA + 无 Mip + 不流送（等价 UserInterface2D 用法）
        _set(tex, "lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        _set(tex, "compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        _set(tex, "mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        _set(tex, "srgb", True)
        _set(tex, "never_stream", True)
        _set(tex, "filter", unreal.TextureFilter.TF_BILINEAR)
    unreal.EditorAssetLibrary.save_loaded_asset(tex, only_if_is_dirty=False)
    return True


def import_all():
    with open(CATALOG_PATH, "r", encoding="utf-8") as f:
        catalog = json.load(f)

    assets = catalog["assets"]
    log("清单 %d 件，开始导入" % len(assets))

    by_folder = {}
    for a in assets:
        by_folder.setdefault(a["folder"], []).append(a)

    total_ok, total_fail = 0, 0
    for folder, items in sorted(by_folder.items()):
        dest = TEXTURE_FOLDER_DEST.get(folder, "%s/%s" % (DEST_ROOT, folder))
        is_surface = folder == "Textures"

        tasks = []
        for a in items:
            src = os.path.join(OUT_ROOT, a["file"])
            if not os.path.exists(src):
                log("!! 源文件缺失 %s" % src)
                total_fail += 1
                continue
            task = unreal.AssetImportTask()
            task.set_editor_property("filename", src)
            task.set_editor_property("destination_path", dest)
            task.set_editor_property("destination_name", a["id"])
            task.set_editor_property("automated", True)
            task.set_editor_property("replace_existing", True)
            task.set_editor_property("save", True)
            task.set_editor_property("async_", False)
            tasks.append((task, a))

        tools = unreal.AssetToolsHelpers.get_asset_tools()
        # 分批 40 件，避免单次任务过大
        for start in range(0, len(tasks), 40):
            chunk = tasks[start:start + 40]
            tools.import_asset_tasks([t for t, _ in chunk])
            for _, a in chunk:
                path = "%s/%s" % (dest, a["id"])
                if apply_settings(path, is_surface):
                    total_ok += 1
                else:
                    total_fail += 1
            log("%s: %d/%d" % (folder, min(start + 40, len(tasks)), len(tasks)))

    log("导入完成 成功=%d 失败=%d" % (total_ok, total_fail))
    return total_ok, total_fail


if __name__ == "__main__":
    import_all()
