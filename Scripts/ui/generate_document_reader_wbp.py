import json
import os
import unreal


ASSET_FOLDER = "/Game/UI/Widgets"
ASSET_NAME = "WBP_CWDocumentReader"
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


if asset_library.does_asset_exist(ASSET_PATH):
    asset_library.delete_asset(ASSET_PATH)

bp = subsystem.create_widget_blueprint(
    ASSET_FOLDER,
    ASSET_NAME,
    unreal.CWDocumentReaderWidget,
)
if bp is None:
    raise RuntimeError("Failed to create WBP_CWDocumentReader")

root = subsystem.create_and_add_widget(bp, unreal.CanvasPanel, "DocumentRoot")

scrim = subsystem.create_and_add_widget(bp, unreal.Image, "Scrim", root.widget)
set_fill(scrim)
scrim.widget.set_brush(make_texture_brush("/Engine/EngineResources/WhiteSquareTexture"))
scrim.widget.set_color_and_opacity(unreal.LinearColor(0.0, 0.0, 0.0, 0.62))

panel = subsystem.create_and_add_widget(bp, unreal.CanvasPanel, "DocumentPanel", root.widget)
set_center_size(panel, 740.0, 500.0)

frame = subsystem.create_and_add_widget(bp, unreal.Image, "Frame", panel.widget)
set_pos_size(frame, 0.0, 0.0, 740.0, 500.0)
frame.widget.set_brush(make_texture_brush(
    "/Game/UI/Common/Chrome/UI_Panel_DocFrame", box=True, margin=0.25
))

parchment = subsystem.create_and_add_widget(bp, unreal.Image, "ParchmentImage", panel.widget)
set_pos_size(parchment, 26.0, 26.0, 688.0, 448.0)
parchment.widget.set_brush(make_texture_brush(
    "/Game/UI/Common/Chrome/UI_Panel_SubContainer", box=True, margin=0.25
))

title = subsystem.create_and_add_widget(bp, unreal.TextBlock, "TitleText", panel.widget)
set_pos_size(title, 28.0, 20.0, 520.0, 32.0)
style_text(title.widget, "文书标题", 22, (0.28, 0.12, 0.05, 1.0))

threat = subsystem.create_and_add_widget(bp, unreal.TextBlock, "ThreatText", panel.widget)
set_pos_size(threat, 382.0, 26.0, 330.0, 20.0)
style_text(threat.widget, "⚠ 附近存在敌对威胁，请留意自身安全", 11, (0.75, 0.10, 0.10, 1.0), justify=unreal.TextJustify.RIGHT)
threat.widget.set_visibility(unreal.SlateVisibility.COLLAPSED)

scroll = subsystem.create_and_add_widget(bp, unreal.ScrollBox, "DocumentScroll", panel.widget)
set_pos_size(scroll, 32.0, 68.0, 676.0, 374.0)
scroll.widget.set_editor_property("scroll_bar_visibility", unreal.SlateVisibility.COLLAPSED)

body = subsystem.create_and_add_widget(bp, unreal.TextBlock, "BodyText", scroll.widget)
style_text(body.widget, "文书正文。", 13, (0.18, 0.12, 0.07, 1.0), wrap=True)

close = subsystem.create_and_add_widget(bp, unreal.Button, "CloseButton", panel.widget)
set_pos_size(close, 280.0, 442.0, 180.0, 38.0)
close.widget.set_editor_property("background_color", unreal.LinearColor(0.38, 0.24, 0.12, 0.90))

close_text = subsystem.create_and_add_widget(bp, unreal.TextBlock, "CloseButtonText", close.widget)
style_text(close_text.widget, "✕ 关闭阅读 [Esc]", 12, (0.96, 0.94, 0.88, 1.0), justify=unreal.TextJustify.CENTER)

if not subsystem.compile_widget_blueprint(bp):
    raise RuntimeError("WBP_CWDocumentReader compile failed")
if not asset_library.save_asset(ASSET_PATH):
    raise RuntimeError("WBP_CWDocumentReader save failed")

print(f"[WBP] generated {ASSET_PATH}")
