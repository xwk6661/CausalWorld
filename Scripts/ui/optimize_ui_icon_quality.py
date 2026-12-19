# -*- coding: utf-8 -*-
r"""TheCovertWeb · UI 图标清晰度优化（UE 5.6 编辑器 Python）

优化策略（仅调整导入参数，不改动源 PNG 像素）：
  1. 全部 UI 纹理统一 TEXTUREGROUP_UI / TC_EDITOR_ICON（无损 RGBA）/ sRGB / NeverStream / TF_BILINEAR。
  2. 图标类素材（无九宫格配置：属性、技能、状态、物品、立绘、POI、情感、阵营、地标、任务徽记…）
     启用 TMGS_SIMPLE_AVERAGE 生成 mip 链：
     Canvas 在 128px 源图缩绘到 14~78px 时若无 mip 会逐像素点采样，产生边缘锯齿与移动闪烁；
     有 mip 后由硬件选择合适层级，小尺寸下更平滑稳定。
  3. 九宫格素材（面板/边框/按钮/条槽）保持 TMGS_NO_MIPMAPS：它们按边距拉伸、常近似 1:1 绘制，
     生成 mip 反而会软化金边与角饰。

用法：
  "%UE_ENGINE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<PROJECT>\TheCovertWeb.uproject" ^
      -run=pythonscript -script="<此脚本>" -nullrhi -unattended -nosplash
"""

import json
import os

import unreal

DEST_ROOTS = ("/Game/UI/Common", "/Game/UI/BlackRiver")
PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
CATALOG_PATH = os.path.join(PROJECT_DIR, "ArtSource", "UI", "BlackRiver", "_catalog.json")
EXCLUDED_FOLDERS = {"Textures"}


def log(msg):
    unreal.log("[CWUI-icon] " + str(msg))


def _set(tex, name, value):
    try:
        tex.set_editor_property(name, value)
    except Exception as exc:  # noqa: BLE001
        log("   [warn] %s.%s 失败: %r" % (tex.get_name(), name, exc))


def optimize():
    with open(CATALOG_PATH, "r", encoding="utf-8") as handle:
        catalog = json.load(handle)

    nine_slice_ids = {a["id"] for a in catalog["assets"] if a.get("nine_slice")}
    folder_of = {a["id"]: a["folder"] for a in catalog["assets"]}

    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    assets = []
    for root in DEST_ROOTS:
        assets.extend(registry.get_assets_by_path(root, recursive=True))

    mip_enabled, mip_disabled, skipped = 0, 0, 0
    for data in assets:
        asset_id = str(data.asset_name)
        path = str(data.package_name)
        folder = folder_of.get(asset_id, path.split("/")[-2])
        if folder in EXCLUDED_FOLDERS:
            skipped += 1
            continue

        tex = unreal.load_asset(path)
        if not tex or not isinstance(tex, unreal.Texture2D):
            skipped += 1
            continue

        _set(tex, "lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        _set(tex, "compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        _set(tex, "srgb", True)
        _set(tex, "never_stream", True)
        _set(tex, "filter", unreal.TextureFilter.TF_BILINEAR)

        if asset_id in nine_slice_ids:
            _set(tex, "mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
            mip_disabled += 1
        else:
            _set(tex, "mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
            mip_enabled += 1

        unreal.EditorAssetLibrary.save_loaded_asset(tex, only_if_is_dirty=False)

    log("优化结束：启用 mip %d 件 / 保持无 mip %d 件 / 跳过 %d 件" % (mip_enabled, mip_disabled, skipped))


if __name__ == "__main__":
    optimize()
