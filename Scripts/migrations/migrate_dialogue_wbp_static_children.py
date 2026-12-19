"""Move runtime-created dialogue children into WBP_CWDialoguePanel's designer tree.

Idempotent migration for existing assets (no from-scratch panel generator exists):
  * adds 4 nested WBP_CWDialogueChoice instances to ChoicesContainer (ChoiceSlot0..3);
  * adds 6 DialogueHistoryEntry_0..5 TextBlocks to HistoryListContainer.
Existing widgets are preserved; the blueprint is compiled and saved only when changed.

Run locally in UE 5.9 commandlet (editor closed):
    UnrealEditor-Cmd.exe TheCovertWeb.uproject -run=pythonscript ^
        -script="Scripts/migrations/migrate_dialogue_wbp_static_children.py" -unattended -nosplash
"""

import unreal


PANEL_PATH = "/Game/UI/Widgets/WBP_CWDialoguePanel"
CHOICE_CLASS_PATH = "/Game/UI/Widgets/WBP_CWDialogueChoice"
CHOICE_NAMES = [f"ChoiceSlot{i}" for i in range(4)]
HISTORY_NAMES = [f"DialogueHistoryEntry_{i}" for i in range(6)]

subsystem = unreal.get_editor_subsystem(unreal.WidgetBlueprintEditorSubsystem)
asset_library = unreal.EditorAssetLibrary


def flat_color(value):
    color = unreal.SlateColor()
    color.set_editor_property("specified_color", unreal.LinearColor(*value))
    return color


def set_font(widget, size):
    font = widget.get_editor_property("font")
    font.set_editor_property("size", float(size))
    widget.set_editor_property("font", font)


def style_text(widget, text, size, color, *, wrap=False):
    widget.set_editor_property("text", text)
    set_font(widget, size)
    widget.set_color_and_opacity(flat_color(color))
    if wrap:
        widget.set_editor_property("auto_wrap_text", True)


def set_vslot_padding(slot, padding):
    if slot is not None:
        slot.set_editor_property("padding", unreal.Margin(
            left=padding[0], top=padding[1], right=padding[2], bottom=padding[3]))


def widget_map(panel_bp):
    tree = subsystem.get_widgets(panel_bp)
    return {str(item.widget_name): item.widget for item in tree.widgets}


def main():
    panel_bp = asset_library.load_asset(PANEL_PATH)
    if panel_bp is None:
        raise RuntimeError(f"Missing {PANEL_PATH}")
    widgets = widget_map(panel_bp)
    choices_container = widgets.get("ChoicesContainer")
    history_container = widgets.get("HistoryListContainer")
    if choices_container is None or history_container is None:
        raise RuntimeError("WBP_CWDialoguePanel missing ChoicesContainer or HistoryListContainer")

    choice_class = asset_library.load_blueprint_class(CHOICE_CLASS_PATH)
    if choice_class is None:
        raise RuntimeError(f"Missing {CHOICE_CLASS_PATH}")

    added = []
    for name in CHOICE_NAMES:
        if name in widgets:
            continue
        info = subsystem.create_and_add_widget(panel_bp, choice_class, name, choices_container)
        if info is None or info.widget is None:
            raise RuntimeError(f"Failed to add {name}")
        set_vslot_padding(info.slot, (0.0, 0.0, 0.0, 6.0))
        info.widget.set_visibility(unreal.SlateVisibility.VISIBLE)
        added.append(name)

    for index, name in enumerate(HISTORY_NAMES):
        if name in widgets:
            continue
        info = subsystem.create_and_add_widget(panel_bp, unreal.TextBlock, name, history_container)
        if info is None or info.widget is None:
            raise RuntimeError(f"Failed to add {name}")
        style_text(info.widget, f"对话历史条目 {index + 1}", 12, (0.86, 0.86, 0.86, 1.0), wrap=True)
        info.widget.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
        set_vslot_padding(info.slot, (0.0, 2.0, 0.0, 6.0))
        added.append(name)

    if added:
        if not subsystem.compile_widget_blueprint(panel_bp):
            raise RuntimeError("WBP_CWDialoguePanel compile failed")
        if not asset_library.save_asset(PANEL_PATH):
            raise RuntimeError("WBP_CWDialoguePanel save failed")
        print(f"[WBP] dialogue designer children added: {added}")
    else:
        print("[WBP] dialogue designer children already present; nothing to do")


main()
