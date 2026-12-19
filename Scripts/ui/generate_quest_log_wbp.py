"""Generate /Game/UI/Widgets/WBP_CWQuestLog bound to UCWQuestLogWidget.

Run locally in UE 5.9 Editor (after compiling C++):
    UnrealEditor-Cmd.exe TheCovertWeb.uproject -run=pythonscript ^
        -script="Scripts/ui/generate_quest_log_wbp.py" -unattended -nosplash
"""

import json
import os
import unreal


ASSET_FOLDER = "/Game/UI/Widgets"
ASSET_NAME = "WBP_CWQuestLog"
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


def style_text(widget, text, size, color, *, wrap=False, justify=None):
    widget.set_editor_property("text", text)
    set_font(widget, size)
    widget.set_color_and_opacity(flat_color(color))
    if wrap:
        widget.set_editor_property("auto_wrap_text", True)
    if justify is not None:
        widget.set_editor_property("justification", justify)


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


def add_quest_card(bp_obj, list_widget, card_idx):
    card_name = f"QuestCard{card_idx}"
    card = subsystem.create_and_add_widget(bp_obj, unreal.Border, card_name, list_widget)
    set_slot(card.slot, padding=(0.0, 0.0, 0.0, 8.0),
             halign=unreal.HorizontalAlignment.H_ALIGN_FILL)
    card.widget.set_editor_property("brush_color", unreal.LinearColor(0.026, 0.036, 0.055, 0.94))
    card.widget.set_editor_property("padding", unreal.Margin(
        left=12.0, top=8.0, right=12.0, bottom=8.0))

    body = subsystem.create_and_add_widget(bp_obj, unreal.VerticalBox, f"{card_name}Body", card.widget)
    header = subsystem.create_and_add_widget(bp_obj, unreal.HorizontalBox, f"{card_name}Header", body.widget)
    set_slot(header.slot, halign=unreal.HorizontalAlignment.H_ALIGN_FILL)

    title = subsystem.create_and_add_widget(bp_obj, unreal.TextBlock, f"{card_name}Title", header.widget)
    set_slot(title.slot, fill=True, valign=unreal.VerticalAlignment.V_ALIGN_CENTER)
    style_text(title.widget, f"任务标题 {card_idx + 1}", 13, (0.80, 0.63, 0.28, 1.0))

    lifecycle = subsystem.create_and_add_widget(bp_obj, unreal.TextBlock, f"{card_name}Lifecycle", header.widget)
    set_slot(lifecycle.slot, valign=unreal.VerticalAlignment.V_ALIGN_CENTER)
    style_text(lifecycle.widget, "进行中", 11, (0.42, 0.48, 0.56, 1.0))

    epoch = subsystem.create_and_add_widget(bp_obj, unreal.TextBlock, f"{card_name}Epoch", body.widget)
    set_slot(epoch.slot, padding=(0.0, 2.0, 0.0, 2.0),
             halign=unreal.HorizontalAlignment.H_ALIGN_FILL)
    style_text(epoch.widget, "Epoch 1", 11, (0.22, 0.26, 0.33, 0.95))

    for obj_idx in range(4):
        obj = subsystem.create_and_add_widget(
            bp_obj, unreal.TextBlock, f"{card_name}Obj{obj_idx}", body.widget)
        set_slot(obj.slot, padding=(12.0, 3.0, 0.0, 0.0),
                 halign=unreal.HorizontalAlignment.H_ALIGN_FILL)
        style_text(obj.widget, f"○ 目标 {obj_idx + 1}", 12, (0.84, 0.78, 0.66, 1.0), wrap=True)
    return card


if asset_library.does_asset_exist(ASSET_PATH):
    asset_library.delete_asset(ASSET_PATH)

bp = subsystem.create_widget_blueprint(
    ASSET_FOLDER,
    ASSET_NAME,
    unreal.CWQuestLogWidget,
)
if bp is None:
    raise RuntimeError("Failed to create WBP_CWQuestLog")

root = subsystem.create_and_add_widget(bp, unreal.CanvasPanel, "QuestLogRoot")

scrim = subsystem.create_and_add_widget(bp, unreal.Image, "Scrim", root.widget)
set_fill(scrim)
scrim.widget.set_brush(make_texture_brush("/Engine/EngineResources/WhiteSquareTexture"))
scrim.widget.set_color_and_opacity(unreal.LinearColor(0.0, 0.0, 0.0, 0.62))

panel = subsystem.create_and_add_widget(bp, unreal.CanvasPanel, "QuestLogPanel", root.widget)
set_center_size(panel, 780.0, 540.0)

panel_bg = subsystem.create_and_add_widget(bp, unreal.Image, "PanelBgImage", panel.widget)
set_fill(panel_bg)
panel_bg.widget.set_brush(make_texture_brush(
    "/Game/UI/Common/Chrome/UI_Panel_ModalGold", box=True, margin=0.25
))

header_bg = subsystem.create_and_add_widget(bp, unreal.Image, "HeaderBgImage", panel.widget)
set_pos_size(header_bg, 24.0, 24.0, 732.0, 50.0)
header_bg.widget.set_brush(make_texture_brush(
    "/Game/UI/Common/Chrome/UI_Panel_HeaderBanner", box=True, margin=0.25
))

title = subsystem.create_and_add_widget(bp, unreal.TextBlock, "TitleText", panel.widget)
set_pos_size(title, 38.0, 34.0, 380.0, 30.0)
style_text(title.widget, "因果任务图谱", 22, (0.95, 0.85, 0.56, 1.0))

subtitle = subsystem.create_and_add_widget(bp, unreal.TextBlock, "SubtitleText", panel.widget)
set_pos_size(subtitle, 420.0, 40.0, 320.0, 22.0)
style_text(subtitle.widget, "Dynamic Quest Web", 11, (0.68, 0.66, 0.62, 1.0), justify=unreal.TextJustify.RIGHT)

scroll = subsystem.create_and_add_widget(bp, unreal.ScrollBox, "QuestListScroll", panel.widget)
set_pos_size(scroll, 36.0, 90.0, 708.0, 392.0)
scroll.widget.set_editor_property("scroll_bar_visibility", unreal.SlateVisibility.VISIBLE)

quest_list = subsystem.create_and_add_widget(bp, unreal.VerticalBox, "QuestListBox", scroll.widget)
for card_idx in range(12):
    add_quest_card(bp, quest_list.widget, card_idx)

empty = subsystem.create_and_add_widget(bp, unreal.TextBlock, "EmptyText", panel.widget)
set_pos_size(empty, 48.0, 240.0, 684.0, 30.0)
style_text(empty.widget, "当前没有可追踪的任务。", 13, (0.68, 0.66, 0.62, 1.0), justify=unreal.TextJustify.CENTER)
empty.widget.set_visibility(unreal.SlateVisibility.COLLAPSED)

footer = subsystem.create_and_add_widget(bp, unreal.TextBlock, "FooterText", panel.widget)
set_pos_size(footer, 36.0, 496.0, 708.0, 24.0)
style_text(footer.widget, "[J / Esc] 关闭任务日志", 11, (0.68, 0.66, 0.62, 1.0), justify=unreal.TextJustify.CENTER)

if not subsystem.compile_widget_blueprint(bp):
    raise RuntimeError("WBP_CWQuestLog compile failed")
if not asset_library.save_asset(ASSET_PATH):
    raise RuntimeError("WBP_CWQuestLog save failed")

print(f"[WBP] generated {ASSET_PATH}")
