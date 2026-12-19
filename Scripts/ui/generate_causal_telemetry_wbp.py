import json
import os
import unreal


ASSET_FOLDER = "/Game/UI/Widgets"
ASSET_NAME = "WBP_CWCausalTelemetry"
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


def make_texture_brush(path, box=False, margin=0.25):
    texture = asset_library.load_asset(path)
    if texture is None:
        raise RuntimeError(f"Missing texture: {path}")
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


def slate_color(value):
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


def style_text(widget, text, size, color, *, wrap=True):
    widget.set_editor_property("text", text)
    set_font(widget, size)
    widget.set_color_and_opacity(slate_color(color))
    widget.set_editor_property("auto_wrap_text", wrap)


def add_vbox_text(parent, name, text, size, color, padding=(0.0, 0.0, 0.0, 2.0)):
    info = subsystem.create_and_add_widget(bp, unreal.TextBlock, name, parent)
    style_text(info.widget, text, size, color)
    if info.slot is not None:
        info.slot.set_editor_property("padding", unreal.Margin(
            left=padding[0], top=padding[1], right=padding[2], bottom=padding[3]
        ))
    return info


if asset_library.does_asset_exist(ASSET_PATH):
    asset_library.delete_asset(ASSET_PATH)

bp = subsystem.create_widget_blueprint(
    ASSET_FOLDER,
    ASSET_NAME,
    unreal.CWCausalTelemetryWidget,
)
if bp is None:
    raise RuntimeError("Failed to create WBP_CWCausalTelemetry")

root = subsystem.create_and_add_widget(bp, unreal.CanvasPanel, "TelemetryRootCanvas")
root.widget.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)

invalidation = subsystem.create_and_add_widget(
    bp, unreal.InvalidationBox, "RootInvalidationBox", root.widget
)
invalidation.widget.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
invalidation.widget.set_editor_property("can_cache", True)
set_anchors(
    invalidation.slot,
    (1.0, 0.0),
    (1.0, 1.0),
    (1.0, 0.0),
    (-16.0, 76.0, 560.0, 28.0),
)

border = subsystem.create_and_add_widget(
    bp, unreal.Border, "TelemetryPanelBorder", invalidation.widget
)
border.widget.set_editor_property("brush_color", unreal.LinearColor(0.025, 0.032, 0.055, 0.88))
border.widget.set_editor_property("padding", unreal.Margin(
    left=14.0, top=12.0, right=14.0, bottom=12.0
))

main = subsystem.create_and_add_widget(
    bp, unreal.VerticalBox, "TelemetryMainVBox", border.widget
)

add_vbox_text(
    main.widget,
    "HeaderTextBlock",
    "CAUSAL WORLD v4.1 R2 TELEMETRY [F8 / cw.Telemetry.Toggle]  (0-Tick Retained)",
    12,
    (0.98, 0.88, 0.48, 1.0),
    padding=(0.0, 0.0, 0.0, 6.0),
)
add_vbox_text(
    main.widget,
    "SecAsyncHeader",
    "[1] ASYNC PIPELINES (A+B), 4D GATE & BUDGET MONITOR",
    11,
    (0.92, 0.76, 0.32, 1.0),
    padding=(0.0, 6.0, 0.0, 2.0),
)
add_vbox_text(
    main.widget,
    "SyncMonitorTextBlock",
    "Sync/async telemetry summary...",
    10,
    (0.84, 0.90, 0.98, 1.0),
)
add_vbox_text(
    main.widget,
    "SecEpistemicHeader",
    "[2] EPISTEMIC DIFF (WorldTruth vs IsolatedNPCBeliefs)",
    11,
    (0.92, 0.76, 0.32, 1.0),
    padding=(0.0, 6.0, 0.0, 2.0),
)
add_vbox_text(
    main.widget,
    "EpistemicDiffTextBlock",
    "Epistemic diff summary...",
    10,
    (0.76, 0.92, 0.86, 1.0),
)
add_vbox_text(
    main.widget,
    "SecExecHeader",
    "[3] QUESTWEB GRAPH, DYNAMIC BRANCHES & NPC EXECUTION",
    11,
    (0.92, 0.76, 0.32, 1.0),
    padding=(0.0, 6.0, 0.0, 2.0),
)
add_vbox_text(
    main.widget,
    "ExecutionStateTextBlock",
    "QuestWeb and NPC execution summary...",
    10,
    (0.90, 0.86, 0.72, 1.0),
)
add_vbox_text(
    main.widget,
    "SecLogHeader",
    "[4] PROPOSAL, 4D-GATE & TRIPLE-GATE VERDICT LOG",
    11,
    (0.92, 0.76, 0.32, 1.0),
    padding=(0.0, 6.0, 0.0, 2.0),
)

log_size = subsystem.create_and_add_widget(
    bp, unreal.SizeBox, "ProposalLogSize", main.widget
)
log_size.widget.set_editor_property("height_override", 300.0)

log_scroll = subsystem.create_and_add_widget(
    bp, unreal.ScrollBox, "ProposalLogScrollBox", log_size.widget
)
log_scroll.widget.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)

rows = subsystem.create_and_add_widget(
    bp, unreal.VerticalBox, "LogRowsContainer", log_scroll.widget
)
rows.widget.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)

for index in range(10):
    row = subsystem.create_and_add_widget(
        bp, unreal.TextBlock, f"TelemetryLogRow_{index}", rows.widget
    )
    style_text(
        row.widget,
        f"[LOG {index}] proposal / gate verdict...",
        9,
        (0.75, 0.80, 0.86, 1.0),
    )
    if row.slot is not None:
        row.slot.set_editor_property("padding", unreal.Margin(
            left=0.0, top=1.5, right=0.0, bottom=1.5
        ))

if not subsystem.compile_widget_blueprint(bp):
    raise RuntimeError("WBP_CWCausalTelemetry compile failed")
if not asset_library.save_asset(ASSET_PATH):
    raise RuntimeError("WBP_CWCausalTelemetry save failed")

print(f"[WBP] generated {ASSET_PATH}")
