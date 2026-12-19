# -*- coding: utf-8 -*-
"""TheCovertWeb · 《黑河商路》2D 素材导入（UE 5.6 编辑器 Python，支持增量哈希跳过）

读取 `ArtSource/UI/BlackRiver/_catalog.json`，把切好的 PNG 逐件导入为
`/Game/UI/BlackRiver/<Folder>/<ID>`，并按用途配置纹理参数：

  * UI 类（图标/头像/框体/控件/HUD/文书）：TextureGroup=UI、无 Mip、TC_EDITOR_ICON
    （等价 Uncompressed RGBA，即 UI 常用口径）、sRGB、NeverStream；
  * 地表材质类（Textures/）：TextureGroup=World、TC_DEFAULT、保留 Mip。

增量策略：
  默认比对 PNG 的 SHA-256 与 `Saved/uikit_import_hashes.json`（及目标 uasset 是否存在），
  仅导入新增或发生变更的素材，避免误重写未改动资产导致无意义二进制 diff。
  如需全量强制重导，可设置环境变量 `CW_UI_FORCE_IMPORT=1` 或传 `--force`。

用法（无头，不需开界面）：
  UnrealEditor-Cmd.exe TheCovertWeb.uproject -run=pythonscript ^
      -script="Scripts/ui/import_blackriver_ui.py" -nullrhi -unattended -nosplash
"""

import hashlib
import json
import os
import sys

import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
OUT_ROOT = os.path.join(PROJECT_DIR, "ArtSource", "UI", "BlackRiver")
CATALOG_PATH = os.path.join(OUT_ROOT, "_catalog.json")
HASH_MANIFEST_PATH = os.path.join(PROJECT_DIR, "Saved", "uikit_import_hashes.json")
DEST_ROOT = "/Game/UI/BlackRiver"
COMMON_ROOT = "/Game/UI/Common"
COMMON_FOLDERS = {"Chrome", "Controls", "Composites", "Attributes", "Emotions", "HUD", "Status"}

TEXTURE_FOLDER_DEST = {
    "Textures": "/Game/World/Materials/Textures/BlackRiver",
}


def resolve_dest_folder(folder):
    if folder in TEXTURE_FOLDER_DEST:
        return TEXTURE_FOLDER_DEST[folder]
    if folder in COMMON_FOLDERS:
        return "%s/%s" % (COMMON_ROOT, folder)
    return "%s/%s" % (DEST_ROOT, folder)


def log(msg):
    unreal.log("[CWUI] " + str(msg))


def _sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def _load_hashes():
    if not os.path.exists(HASH_MANIFEST_PATH):
        return {}
    try:
        with open(HASH_MANIFEST_PATH, "r", encoding="utf-8") as f:
            return json.load(f)
    except Exception:
        return {}


def _save_hashes(data):
    os.makedirs(os.path.dirname(HASH_MANIFEST_PATH), exist_ok=True)
    with open(HASH_MANIFEST_PATH, "w", encoding="utf-8") as f:
        json.dump(data, f, indent=2, sort_keys=True)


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


def import_all(force=False, ui_only=False):
    with open(CATALOG_PATH, "r", encoding="utf-8") as f:
        catalog = json.load(f)

    assets = catalog["assets"]
    prev_hashes = {} if force else _load_hashes()
    new_hashes = dict(prev_hashes)
    log("清单 %d 件，开始%s导入" % (len(assets), "全量" if force else "增量"))

    by_folder = {}
    for a in assets:
        if ui_only and a["folder"] == "Textures":
            continue
        by_folder.setdefault(a["folder"], []).append(a)

    total_ok, total_skip, total_fail = 0, 0, 0
    for folder, items in sorted(by_folder.items()):
        dest = resolve_dest_folder(folder)
        is_surface = folder == "Textures"

        tasks = []
        for a in items:
            src = os.path.join(OUT_ROOT, a["file"])
            if not os.path.exists(src):
                log("!! 源文件缺失 %s" % src)
                total_fail += 1
                continue

            asset_path = "%s/%s" % (dest, a["id"])
            digest = _sha256(src)
            if (not force
                    and prev_hashes.get(a["file"]) == digest
                    and unreal.EditorAssetLibrary.does_asset_exist(asset_path)):
                total_skip += 1
                continue

            task = unreal.AssetImportTask()
            task.set_editor_property("filename", src)
            task.set_editor_property("destination_path", dest)
            task.set_editor_property("destination_name", a["id"])
            task.set_editor_property("automated", True)
            task.set_editor_property("replace_existing", True)
            task.set_editor_property("save", True)
            task.set_editor_property("async_", False)
            tasks.append((task, a, digest))

        if not tasks:
            continue

        tools = unreal.AssetToolsHelpers.get_asset_tools()
        # 分批 40 件，避免单次任务过大
        for start in range(0, len(tasks), 40):
            chunk = tasks[start:start + 40]
            tools.import_asset_tasks([t for t, _, _ in chunk])
            for _, a, digest in chunk:
                path = "%s/%s" % (dest, a["id"])
                if apply_settings(path, is_surface):
                    new_hashes[a["file"]] = digest
                    total_ok += 1
                else:
                    total_fail += 1
            log("%s: %d/%d" % (folder, min(start + 40, len(tasks)), len(tasks)))

    _save_hashes(new_hashes)
    log("导入完成 成功=%d 跳过=%d 失败=%d" % (total_ok, total_skip, total_fail))
    return total_ok, total_fail


if __name__ == "__main__":
    force_flag = ("--force" in sys.argv) or (os.environ.get("CW_UI_FORCE_IMPORT") == "1")
    ui_only_flag = ("--ui-only" in sys.argv) or (os.environ.get("CW_UI_ONLY") == "1")
    import_all(force=force_flag, ui_only=ui_only_flag)
