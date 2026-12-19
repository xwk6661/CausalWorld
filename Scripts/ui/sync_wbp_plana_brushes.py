"""Synchronize Plan A v1.1 / SkyUI Addon texture sizes & nine-slice UV margins across all WBPs.

Run headless in UE 5.9:
    UnrealEditor-Cmd.exe TheCovertWeb.uproject -run=pythonscript ^
        -script="Scripts/ui/sync_wbp_plana_brushes.py" -nullrhi -unattended -nosplash -nop4
"""

import json
import os
import unreal


WBP_PATHS = [
    "/Game/UI/Widgets/WBP_CWHUDRoot",
    "/Game/UI/Widgets/WBP_CWDialoguePanel",
    "/Game/UI/Widgets/WBP_CWDialogueChoice",
    "/Game/UI/Widgets/WBP_CWOverheadBark",
    "/Game/UI/Widgets/WBP_CWInventoryScreen",
    "/Game/UI/Widgets/WBP_CWInventorySlot",
    "/Game/UI/Widgets/WBP_CWDocumentReader",
    "/Game/UI/Widgets/WBP_CWCausalTelemetry",
    "/Game/UI/Widgets/WBP_CWQuestLog",
    "/Game/UI/Widgets/WBP_CWPauseMenu",
    "/Game/UI/Widgets/WBP_CWLooting",
    "/Game/UI/Widgets/WBP_CWCharacterSheet",
]

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
CATALOG_PATH = os.path.join(PROJECT_DIR, "ArtSource", "UI", "BlackRiver", "_catalog.json")


def load_catalog():
    with open(CATALOG_PATH, "r", encoding="utf-8") as handle:
        data = json.load(handle)
    return {
        entry["id"]: entry
        for entry in data.get("assets", [])
        if entry.get("id")
    }


def update_brush(brush, catalog):
    if brush is None:
        return False, brush
    res = brush.get_editor_property("resource_object")
    if res is None or not isinstance(res, unreal.Texture2D):
        return False, brush

    asset_id = str(res.get_name())
    entry = catalog.get(asset_id)
    if entry is None:
        return False, brush

    tex_w = float(res.blueprint_get_size_x())
    tex_h = float(res.blueprint_get_size_y())
    changed = False

    cur_size = brush.get_editor_property("image_size")
    cur_w, cur_h = float(cur_size.x), float(cur_size.y)
    # Only reset image_size when it is uninitialized or larger than the new Plan A texture;
    # preserve intentional downscaled corner caps (e.g. 7px poise bar tracks).
    if cur_w <= 0.5 or cur_h <= 0.5 or cur_w > tex_w + 0.5 or cur_h > tex_h + 0.5:
        if abs(cur_w - tex_w) > 0.5 or abs(cur_h - tex_h) > 0.5:
            brush.set_editor_property("image_size", unreal.Vector2D(tex_w, tex_h))
            changed = True

    nine = entry.get("nine_slice")
    draw_as = brush.get_editor_property("draw_as")
    if nine and draw_as == unreal.SlateBrushDrawType.BOX:
        uv = nine["uv"]
        cur_m = brush.get_editor_property("margin")
        if (
            abs(float(cur_m.left) - float(uv[0])) > 1e-4
            or abs(float(cur_m.top) - float(uv[1])) > 1e-4
            or abs(float(cur_m.right) - float(uv[2])) > 1e-4
            or abs(float(cur_m.bottom) - float(uv[3])) > 1e-4
        ):
            brush.set_editor_property("margin", unreal.Margin(
                left=float(uv[0]), top=float(uv[1]), right=float(uv[2]), bottom=float(uv[3])
            ))
            changed = True

    return changed, brush


def sync_all():
    catalog = load_catalog()
    subsystem = unreal.get_editor_subsystem(unreal.WidgetBlueprintEditorSubsystem)
    asset_library = unreal.EditorAssetLibrary

    summary = []
    for path in WBP_PATHS:
        bp = asset_library.load_asset(path)
        if bp is None:
            raise RuntimeError(f"Missing WBP asset: {path}")

        info = subsystem.get_widgets(bp)
        widgets = info.widgets if hasattr(info, "widgets") else []
        updated_brushes = 0

        for winfo in widgets:
            widget = winfo.widget if hasattr(winfo, "widget") else winfo
            if widget is None:
                continue

            if isinstance(widget, unreal.Image):
                brush = widget.get_editor_property("brush")
                changed, brush = update_brush(brush, catalog)
                if changed:
                    widget.set_brush(brush)
                    updated_brushes += 1
            elif isinstance(widget, unreal.Border):
                brush = widget.get_editor_property("background")
                changed, brush = update_brush(brush, catalog)
                if changed:
                    widget.set_editor_property("background", brush)
                    updated_brushes += 1
            elif isinstance(widget, unreal.Button):
                style = widget.get_editor_property("widget_style")
                style_changed = False
                for prop in ("normal", "hovered", "pressed", "disabled"):
                    brush = style.get_editor_property(prop)
                    changed, brush = update_brush(brush, catalog)
                    if changed:
                        style.set_editor_property(prop, brush)
                        style_changed = True
                        updated_brushes += 1
                if style_changed:
                    widget.set_editor_property("widget_style", style)

        if not subsystem.compile_widget_blueprint(bp):
            raise RuntimeError(f"WBP compile failed: {path}")

        if updated_brushes > 0:
            if not asset_library.save_asset(path):
                raise RuntimeError(f"WBP save failed: {path}")

        unreal.log(f"[WBP-Sync] {path}: updated_brushes={updated_brushes}, compiled=True")
        summary.append({"path": path, "updated_brushes": updated_brushes})

    return summary


if __name__ == "__main__":
    sync_all()
