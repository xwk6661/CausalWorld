"""Generate /Game/UI/Widgets/WBP_CWLooting bound to UCWLootingWidget.

Run locally in UE 5.9 Editor (after compiling C++):
    UnrealEditor-Cmd.exe TheCovertWeb.uproject -run=pythonscript ^
        -script="Scripts/ui/generate_looting_wbp.py" -unattended -nosplash
"""

import json
import os
import unreal


ASSET_FOLDER = "/Game/UI/Widgets"
ASSET_NAME = "WBP_CWLooting"
ASSET_PATH = f"{ASSET_FOLDER}/{ASSET_NAME}"
PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
CATALOG_PATH = os.path.join(PROJECT_DIR, "ArtSource", "UI", "BlackRiver", "_catalog.json")

subsystem = unreal.get_editor_subsystem(unreal.WidgetBlueprintEditorSubsystem)
asset_library = unreal.EditorAssetLibrary

with open(CATALOG_PATH, "r", encoding="utf-8") as _f:
    _CATALOG_UV = {
        e["id"]: e["nine_slice"]["uv"]
        for e in json.load(_f).get("assets", [])
        if e.get("id") and e.get("nine_slice")
    }


def load_texture(path):
    texture = asset_library.load_asset(path)
    if texture is None:
        raise RuntimeError(f"Missing texture: {path}")
    return texture


def make_texture_brush(path, box=False, margin=0.25):
    texture = load_texture(path)
    brush = unreal.WidgetLibrary.make_brush_from_texture(texture, 0, 0)
    brush.set_editor_property("image_size", unreal.Vector2D(
        float(texture.blueprint_get_size_x()),
        float(texture.blueprint_get_size_y()),
    ))
    if box:
        uv = _CATALOG_UV.get(path.rsplit("/", 1)[-1])
        l, t, r, b = uv if uv else (margin, margin, margin, margin)
        brush.set_editor_property("draw_as", unreal.SlateBrushDrawType.BOX)
        brush.set_editor_property("margin", unreal.Margin(
            left=float(l), top=float(t), right=float(r), bottom=float(b)
        ))
    return brush


def flat_color(value):
    color = unreal.SlateColor()
    color.set_editor_property("specified_color", unreal.LinearColor(*value))
    return color


def set_font(widget, size):
    font = widget.get_editor_property("font")
    font.set_editor_property("size", float(size))
    widget.set_editor_property("font", font)


def set_anchors(slot, minimum, maximum, alignment, offsets):
    anchors = unreal.Anchors()
    anchors.set_editor_property("minimum", unreal.Vector2D(*minimum))
    anchors.set_editor_property("maximum", unreal.Vector2D(*maximum))
    slot.set_anchors(anchors)
    slot.set_alignment(unreal.Vector2D(*alignment))
    slot.set_offsets(unreal.Margin(
        left=offsets[0], top=offsets[1], right=offsets[2], bottom=offsets[3]
    ))


def set_pos_size(info, x, y, width, height):
    set_anchors(info.slot, (0.0, 0.0), (0.0, 0.0), (0.0, 0.0), (x, y, width, height))


def set_center_size(info, width, height):
    set_anchors(info.slot, (0.5, 0.5), (0.5, 0.5), (0.5, 0.5), (0.0, 0.0, width, height))


def set_fill(info):
    set_anchors(info.slot, (0.0, 0.0), (1.0, 1.0), (0.0, 0.0), (0.0, 0.0, 0.0, 0.0))


def style_text(widget, text, size, color, *, justify=None):
    widget.set_editor_property("text", text)
    set_font(widget, size)
    widget.set_color_and_opacity(flat_color(color))
    if justify is not None:
        widget.set_editor_property("justification", justify)


def add_button(bp_obj, parent_widget, name, label, x, y, w, h):
    btn = subsystem.create_and_add_widget(bp_obj, unreal.Button, name, parent_widget)
    set_pos_size(btn, x, y, w, h)
    btn.widget.set_editor_property("background_color", unreal.LinearColor(0.24, 0.19, 0.14, 0.92))
    txt = subsystem.create_and_add_widget(bp_obj, unreal.TextBlock, f"{name}Label", btn.widget)
    style_text(txt.widget, label, 12, (0.95, 0.93, 0.88, 1.0), justify=unreal.TextJustify.CENTER)
    return btn


def set_slot(slot, *, padding=None, fill=False, halign=None, valign=None):
    if padding is not None:
        slot.set_editor_property("padding", unreal.Margin(
            left=padding[0], top=padding[1], right=padding[2], bottom=padding[3]))
    if fill:
        size = unreal.SlateChildSize()
        size.set_editor_property("size_rule", unreal.SlateSizeRule.FILL)
        size.set_editor_property("value", 1.0)
        slot.set_editor_property("size", size)
    if halign is not None:
        slot.set_editor_property("horizontal_alignment", halign)
    if valign is not None:
        slot.set_editor_property("vertical_alignment", valign)


def add_row_button(bp_obj, list_widget, row_name, name_placeholder, action_placeholder):
    row_btn = subsystem.create_and_add_widget(bp_obj, unreal.Button, row_name, list_widget)
    row_btn.widget.set_editor_property("background_color", unreal.LinearColor(0.026, 0.036, 0.055, 0.94))
    set_slot(row_btn.slot, padding=(0.0, 0.0, 0.0, 6.0),
             halign=unreal.HorizontalAlignment.H_ALIGN_FILL)
    line = subsystem.create_and_add_widget(bp_obj, unreal.HorizontalBox, f"{row_name}Line", row_btn.widget)
    set_slot(line.slot, padding=(10.0, 4.0, 10.0, 4.0),
             halign=unreal.HorizontalAlignment.H_ALIGN_FILL,
             valign=unreal.VerticalAlignment.V_ALIGN_CENTER)
    name_txt = subsystem.create_and_add_widget(bp_obj, unreal.TextBlock, f"{row_name}Name", line.widget)
    set_slot(name_txt.slot, fill=True, valign=unreal.VerticalAlignment.V_ALIGN_CENTER)
    style_text(name_txt.widget, name_placeholder, 12, (0.84, 0.78, 0.66, 1.0))
    action_txt = subsystem.create_and_add_widget(bp_obj, unreal.TextBlock, f"{row_name}Action", line.widget)
    set_slot(action_txt.slot, valign=unreal.VerticalAlignment.V_ALIGN_CENTER)
    style_text(action_txt.widget, action_placeholder, 12, (0.84, 0.78, 0.66, 1.0))
    return row_btn


if asset_library.does_asset_exist(ASSET_PATH):
    asset_library.delete_asset(ASSET_PATH)

bp = subsystem.create_widget_blueprint(ASSET_FOLDER, ASSET_NAME, unreal.CWLootingWidget)
if bp is None:
    raise RuntimeError("Failed to create WBP_CWLooting")

root = subsystem.create_and_add_widget(bp, unreal.CanvasPanel, "LootingRoot")

# --- Looting Container ---
loot_panel = subsystem.create_and_add_widget(bp, unreal.CanvasPanel, "LootPanelContainer", root.widget)
set_center_size(loot_panel, 560.0, 460.0)
loot_bg = subsystem.create_and_add_widget(bp, unreal.Image, "LootBg", loot_panel.widget)
set_fill(loot_bg)
loot_bg.widget.set_brush(make_texture_brush("/Game/UI/Common/Chrome/UI_Panel_ModalGold", box=True, margin=0.25))

loot_title = subsystem.create_and_add_widget(bp, unreal.TextBlock, "LootTitleText", loot_panel.widget)
set_pos_size(loot_title, 28.0, 22.0, 504.0, 30.0)
style_text(loot_title.widget, "搜刮容器", 18, (0.95, 0.85, 0.56, 1.0))

loot_scroll = subsystem.create_and_add_widget(bp, unreal.ScrollBox, "LootScroll", loot_panel.widget)
set_pos_size(loot_scroll, 28.0, 68.0, 504.0, 316.0)
loot_list = subsystem.create_and_add_widget(bp, unreal.VerticalBox, "LootListBox", loot_scroll.widget)
for row_idx in range(8):
    add_row_button(bp, loot_list.widget, f"LootRow{row_idx}", "物品名称", "拾取")

loot_empty = subsystem.create_and_add_widget(bp, unreal.TextBlock, "LootEmptyText", loot_panel.widget)
set_pos_size(loot_empty, 28.0, 200.0, 504.0, 28.0)
style_text(loot_empty.widget, "容器为空", 13, (0.68, 0.66, 0.62, 1.0), justify=unreal.TextJustify.CENTER)

add_button(bp, loot_panel.widget, "LootTakeAllButton", "全部拿取 [R]", 90.0, 402.0, 170.0, 38.0)
add_button(bp, loot_panel.widget, "LootCloseButton", "关闭 [Esc]", 300.0, 402.0, 170.0, 38.0)

# --- Pickpocket Container ---
pp_panel = subsystem.create_and_add_widget(bp, unreal.CanvasPanel, "PickpocketPanelContainer", root.widget)
set_center_size(pp_panel, 600.0, 500.0)
pp_panel.widget.set_visibility(unreal.SlateVisibility.COLLAPSED)
pp_bg = subsystem.create_and_add_widget(bp, unreal.Image, "PickpocketBg", pp_panel.widget)
set_fill(pp_bg)
pp_bg.widget.set_brush(make_texture_brush("/Game/UI/Common/Chrome/UI_Panel_ModalBlue", box=True, margin=0.25))

pp_title = subsystem.create_and_add_widget(bp, unreal.TextBlock, "PickpocketTitleText", pp_panel.widget)
set_pos_size(pp_title, 28.0, 20.0, 544.0, 28.0)
style_text(pp_title.widget, "扒窃 / 栽赃", 18, (0.95, 0.85, 0.56, 1.0))

pp_stats = subsystem.create_and_add_widget(bp, unreal.TextBlock, "PickpocketStatsText", pp_panel.widget)
set_pos_size(pp_stats, 28.0, 52.0, 544.0, 22.0)
style_text(pp_stats.widget, "", 11, (0.76, 0.78, 0.82, 1.0))

add_button(bp, pp_panel.widget, "StealTabButton", "窃取", 28.0, 82.0, 140.0, 32.0)
add_button(bp, pp_panel.widget, "PlantTabButton", "栽赃", 180.0, 82.0, 140.0, 32.0)

pp_scroll = subsystem.create_and_add_widget(bp, unreal.ScrollBox, "PickpocketScroll", pp_panel.widget)
set_pos_size(pp_scroll, 28.0, 126.0, 544.0, 284.0)
pp_list = subsystem.create_and_add_widget(bp, unreal.VerticalBox, "PickpocketListBox", pp_scroll.widget)
for row_idx in range(6):
    add_row_button(bp, pp_list.widget, f"PickRow{row_idx}", "物品名称", "窃取 75%")

pp_empty = subsystem.create_and_add_widget(bp, unreal.TextBlock, "PickpocketEmptyText", pp_panel.widget)
set_pos_size(pp_empty, 28.0, 230.0, 544.0, 28.0)
style_text(pp_empty.widget, "没有可操作物品", 13, (0.68, 0.66, 0.62, 1.0), justify=unreal.TextJustify.CENTER)

pp_footer = subsystem.create_and_add_widget(bp, unreal.TextBlock, "PickpocketFooterText", pp_panel.widget)
set_pos_size(pp_footer, 28.0, 420.0, 544.0, 22.0)
style_text(pp_footer.widget, "", 11, (0.68, 0.66, 0.62, 1.0))

add_button(bp, pp_panel.widget, "PickpocketCloseButton", "关闭 [Esc]", 215.0, 448.0, 170.0, 36.0)

if not subsystem.compile_widget_blueprint(bp):
    raise RuntimeError("WBP_CWLooting compile failed")
if not asset_library.save_asset(ASSET_PATH):
    raise RuntimeError("WBP_CWLooting save failed")

print(f"[WBP] generated {ASSET_PATH}")
