"""Generate /Game/UI/Widgets/WBP_CWCharacterSheet bound to UCWCharacterSheetPanelWidget.

Run locally in UE 5.9 Editor (after compiling C++):
    UnrealEditor-Cmd.exe CausalWorld.uproject -run=pythonscript ^
        -script="Scripts/ui/generate_character_sheet_wbp.py" -unattended -nosplash
"""

import unreal


ASSET_FOLDER = "/Game/UI/Widgets"
ASSET_NAME = "WBP_CWCharacterSheet"
ASSET_PATH = f"{ASSET_FOLDER}/{ASSET_NAME}"

subsystem = unreal.get_editor_subsystem(unreal.WidgetBlueprintEditorSubsystem)
asset_library = unreal.EditorAssetLibrary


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
        brush.set_editor_property("draw_as", unreal.SlateBrushDrawType.BOX)
        brush.set_editor_property("margin", unreal.Margin(
            left=margin, top=margin, right=margin, bottom=margin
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


def add_value_row(bp_obj, list_widget, row_name, label_placeholder):
    row = subsystem.create_and_add_widget(bp_obj, unreal.HorizontalBox, row_name, list_widget)
    set_slot(row.slot, padding=(0.0, 0.0, 0.0, 6.0),
             halign=unreal.HorizontalAlignment.H_ALIGN_FILL,
             valign=unreal.VerticalAlignment.V_ALIGN_CENTER)
    label = subsystem.create_and_add_widget(bp_obj, unreal.TextBlock, f"{row_name}Label", row.widget)
    set_slot(label.slot, fill=True, valign=unreal.VerticalAlignment.V_ALIGN_CENTER)
    style_text(label.widget, label_placeholder, 12, (0.84, 0.78, 0.66, 1.0))
    plus_box = subsystem.create_and_add_widget(bp_obj, unreal.SizeBox, f"{row_name}PlusBox", row.widget)
    set_slot(plus_box.slot, valign=unreal.VerticalAlignment.V_ALIGN_CENTER)
    plus_box.widget.set_width_override(34.0)
    plus_box.widget.set_height_override(24.0)
    plus_btn = subsystem.create_and_add_widget(bp_obj, unreal.Button, f"{row_name}Plus", plus_box.widget)
    plus_btn.widget.set_editor_property("background_color", unreal.LinearColor(0.24, 0.44, 0.24, 0.92))
    plus_txt = subsystem.create_and_add_widget(bp_obj, unreal.TextBlock, f"{row_name}PlusLabel", plus_btn.widget)
    style_text(plus_txt.widget, " + ", 12, (1.0, 1.0, 1.0, 1.0), justify=unreal.TextJustify.CENTER)
    return row


if asset_library.does_asset_exist(ASSET_PATH):
    asset_library.delete_asset(ASSET_PATH)

bp = subsystem.create_widget_blueprint(ASSET_FOLDER, ASSET_NAME, unreal.CWCharacterSheetPanelWidget)
if bp is None:
    raise RuntimeError("Failed to create WBP_CWCharacterSheet")

root = subsystem.create_and_add_widget(bp, unreal.CanvasPanel, "CharacterSheetRoot")

scrim = subsystem.create_and_add_widget(bp, unreal.Image, "Scrim", root.widget)
set_fill(scrim)
scrim.widget.set_brush(make_texture_brush("/Engine/EngineResources/WhiteSquareTexture"))
scrim.widget.set_color_and_opacity(unreal.LinearColor(0.0, 0.0, 0.0, 0.62))

panel = subsystem.create_and_add_widget(bp, unreal.CanvasPanel, "SheetPanel", root.widget)
set_center_size(panel, 920.0, 580.0)

panel_bg = subsystem.create_and_add_widget(bp, unreal.Image, "SheetBg", panel.widget)
set_fill(panel_bg)
panel_bg.widget.set_brush(make_texture_brush("/Game/UI/Common/Chrome/UI_Panel_ModalGold", box=True, margin=0.25))

name_txt = subsystem.create_and_add_widget(bp, unreal.TextBlock, "NameText", panel.widget)
set_pos_size(name_txt, 32.0, 24.0, 320.0, 32.0)
style_text(name_txt.widget, "角色姓名", 20, (0.95, 0.85, 0.56, 1.0))

class_txt = subsystem.create_and_add_widget(bp, unreal.TextBlock, "ClassText", panel.widget)
set_pos_size(class_txt, 32.0, 58.0, 320.0, 22.0)
style_text(class_txt.widget, "", 12, (0.74, 0.72, 0.68, 1.0))

level_txt = subsystem.create_and_add_widget(bp, unreal.TextBlock, "LevelText", panel.widget)
set_pos_size(level_txt, 380.0, 28.0, 180.0, 26.0)
style_text(level_txt.widget, "Lv.1", 14, (0.95, 0.93, 0.88, 1.0))

coins_txt = subsystem.create_and_add_widget(bp, unreal.TextBlock, "CoinsText", panel.widget)
set_pos_size(coins_txt, 560.0, 28.0, 160.0, 26.0)
style_text(coins_txt.widget, "0", 14, (0.95, 0.85, 0.56, 1.0))

add_button(bp, panel.widget, "InventoryTabButton", "切换背包 [I]", 730.0, 22.0, 156.0, 34.0)

attr_scroll = subsystem.create_and_add_widget(bp, unreal.ScrollBox, "AttributeScroll", panel.widget)
set_pos_size(attr_scroll, 32.0, 96.0, 270.0, 390.0)
attr_list = subsystem.create_and_add_widget(bp, unreal.VerticalBox, "AttributeListBox", attr_scroll.widget)
for row_idx in range(7):
    add_value_row(bp, attr_list.widget, f"StatRow{row_idx}", f"属性 {row_idx + 1}   5")

skill_scroll = subsystem.create_and_add_widget(bp, unreal.ScrollBox, "SkillScroll", panel.widget)
set_pos_size(skill_scroll, 322.0, 96.0, 270.0, 390.0)
skill_list = subsystem.create_and_add_widget(bp, unreal.VerticalBox, "SkillListBox", skill_scroll.widget)
for row_idx in range(7):
    add_value_row(bp, skill_list.widget, f"SkillRow{row_idx}", f"技能 {row_idx + 1}   0")

rep_title = subsystem.create_and_add_widget(bp, unreal.TextBlock, "ReputationTitleText", panel.widget)
set_pos_size(rep_title, 616.0, 96.0, 272.0, 28.0)
style_text(rep_title.widget, "声望状态", 14, (0.95, 0.85, 0.56, 1.0))

rep_body = subsystem.create_and_add_widget(bp, unreal.TextBlock, "ReputationBodyText", panel.widget)
set_pos_size(rep_body, 616.0, 132.0, 272.0, 160.0)
style_text(rep_body.widget, "", 12, (0.85, 0.83, 0.78, 1.0), wrap=True)

trait_txt = subsystem.create_and_add_widget(bp, unreal.TextBlock, "TraitText", panel.widget)
set_pos_size(trait_txt, 616.0, 310.0, 272.0, 120.0)
style_text(trait_txt.widget, "", 12, (0.78, 0.86, 0.92, 1.0), wrap=True)

footer_txt = subsystem.create_and_add_widget(bp, unreal.TextBlock, "FooterText", panel.widget)
set_pos_size(footer_txt, 32.0, 514.0, 680.0, 24.0)
style_text(footer_txt.widget, "[K / Esc] 关闭角色档案", 11, (0.68, 0.66, 0.62, 1.0))

add_button(bp, panel.widget, "CloseButton", "关闭 [Esc]", 730.0, 512.0, 156.0, 36.0)

if not subsystem.compile_widget_blueprint(bp):
    raise RuntimeError("WBP_CWCharacterSheet compile failed")
if not asset_library.save_asset(ASSET_PATH):
    raise RuntimeError("WBP_CWCharacterSheet save failed")

print(f"[WBP] generated {ASSET_PATH}")
