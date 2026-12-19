# -*- coding: utf-8 -*-
"""TheCovertWeb · 把 2D-05 无缝贴图绑定到 35 个黑河白盒材质实例（UE 5.6 编辑器 Python）

背景
----
`Scripts/bake/bake_blackriver_trade.py` 为 L_BlackRiverTrade 创建了 35 个
`MI_BlackRiver_*`，父材质是平涂 `M_FlatCol`（参数：`Base Color` 向量 /
`Metallic` / `Roughness`）。本脚本新建一个**贴图化父材质**
`M_BlackRiver_Textured`（新增 `BaseTexture` + `UVTiling` + `TintColor`，
并保留同名 `Metallic` / `Roughness` 参数，使既有实例覆盖值仍然生效），
然后把这 35 个实例的父材质切过去并逐一如上贴图。

安全性
----
* 只改**材质实例的父材质引用与贴图参数**，不触碰关卡、不重烘焙几何；
* `MODE = "revert"` 可一键回退到 `M_FlatCol`（视觉回到原平涂白盒）；
* 原材质 `M_FlatCol` 不被修改。

用法（无头）：
  UnrealEditor-Cmd.exe TheCovertWeb.uproject -run=pythonscript \
      -script="Scripts/bake/bind_blackriver_materials.py" -nullrhi -unattended -nosplash
"""

import json
import os

import unreal

# "bind" = 贴上无缝贴图；"revert" = 回退平涂父材质
MODE = "bind"

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
CATALOG = os.path.join(PROJECT_DIR, "ArtSource", "UI", "BlackRiver", "_catalog.json")
PARENT_DIR = "/Game/World/Environments/Materials"     # 父材质所在
MI_DIR = "/Game/World/Materials"                      # 35 个材质实例所在
FLAT_PARENT = PARENT_DIR + "/M_FlatCol"
TEXTURED_PARENT = PARENT_DIR + "/M_BlackRiver_Textured"
TEX_DIR = "/Game/World/Materials/Textures/BlackRiver"

MEL = unreal.MaterialEditingLibrary


def log(msg):
    unreal.log("[CWMat] %s" % msg)


def ensure_textured_parent():
    existing = unreal.load_asset(TEXTURED_PARENT)
    if existing:
        return existing

    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat = tools.create_asset("M_BlackRiver_Textured", PARENT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    if not mat:
        log("!! 无法创建 M_BlackRiver_Textured")
        return None

    # UV：TextureCoordinate * UVTiling
    uv = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -980, -40)
    tiling = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -980, 120)
    tiling.set_editor_property("parameter_name", "UVTiling")
    tiling.set_editor_property("default_value", 1.0)
    uv_mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -800, 40)
    MEL.connect_material_expressions(uv, "", uv_mul, "A")
    MEL.connect_material_expressions(tiling, "", uv_mul, "B")

    # 贴图采样（参数化，供逐实例换图）
    tex = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -600, -60)
    tex.set_editor_property("parameter_name", "BaseTexture")
    MEL.connect_material_expressions(uv_mul, "", tex, "UVs")

    # 着色：贴图 × TintColor（默认白，等于直接用贴图本色）
    tint = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -600, 200)
    tint.set_editor_property("parameter_name", "TintColor")
    tint.set_editor_property("default_value", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    col_mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -360, 60)
    MEL.connect_material_expressions(tex, "RGB", col_mul, "A")
    MEL.connect_material_expressions(tint, "", col_mul, "B")
    MEL.connect_material_property(col_mul, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # 保留原平涂材质的同名标量参数，实例覆盖值继续生效
    rough = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -360, 320)
    rough.set_editor_property("parameter_name", "Roughness")
    rough.set_editor_property("default_value", 0.9)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    metal = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -360, 460)
    metal.set_editor_property("parameter_name", "Metallic")
    metal.set_editor_property("default_value", 0.0)
    MEL.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)

    MEL.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat, only_if_is_dirty=False)
    log("已创建贴图化父材质 M_BlackRiver_Textured")
    return mat


def material_names():
    with open(CATALOG, "r", encoding="utf-8") as f:
        catalog = json.load(f)
    names = []
    for a in catalog["assets"]:
        if a["folder"] != "Textures":
            continue
        # T_BlackRiver_Water -> Water
        names.append(a["id"][len("T_BlackRiver_"):])
    return sorted(names)


def write_report(data, filename):
    try:
        with open(os.path.join(PROJECT_DIR, "Saved", filename), "w", encoding="utf-8") as f:
            json.dump(data, f, ensure_ascii=False, indent=2)
    except Exception as exc:
        unreal.log_warning("[CWMat] 报告写入失败: %r" % (exc,))


def bind():
    parent = ensure_textured_parent()
    if not parent:
        return 1
    ok, fail = 0, 0
    bound, missing = [], []
    for name in material_names():
        mi_path = "%s/MI_BlackRiver_%s" % (MI_DIR, name)
        tex_path = "%s/T_BlackRiver_%s" % (TEX_DIR, name)
        mi = unreal.load_asset(mi_path)
        tex = unreal.load_asset(tex_path)
        if not mi or not tex:
            log("!! 缺失：%s / %s" % (mi_path, tex_path))
            missing.append(name)
            fail += 1
            continue
        mi.set_editor_property("parent", parent)
        MEL.set_material_instance_texture_parameter_value(mi, "BaseTexture", tex)
        MEL.update_material_instance(mi)
        unreal.EditorAssetLibrary.save_loaded_asset(mi, only_if_is_dirty=False)
        bound.append(name)
        ok += 1
    log("贴图绑定完成 成功=%d 失败=%d" % (ok, fail))
    write_report({"mode": MODE, "parent": TEXTURED_PARENT, "ok": ok, "fail": fail,
                  "bound": bound, "missing": missing}, "blackriver_material_bind_report.json")
    return 0 if fail == 0 else 1


def revert():
    flat = unreal.load_asset(FLAT_PARENT)
    if not flat:
        log("!! 找不到 M_FlatCol")
        return 1
    ok = 0
    for name in material_names():
        mi = unreal.load_asset("%s/MI_BlackRiver_%s" % (MI_DIR, name))
        if not mi:
            continue
        mi.set_editor_property("parent", flat)
        MEL.update_material_instance(mi)
        unreal.EditorAssetLibrary.save_loaded_asset(mi, only_if_is_dirty=False)
        ok += 1
    log("已回退 %d 个实例到 M_FlatCol" % ok)
    write_report({"mode": "revert", "parent": FLAT_PARENT, "ok": ok}, "blackriver_material_bind_report.json")
    return 0


if __name__ == "__main__":
    if MODE == "revert":
        revert()
    else:
        bind()
