"""Generate modular /Game/UI/Widgets/WBP_CWHUDRoot composed of 7 functional HUD sub-WBPs
plus 6 WBP_CWOverheadBark instances.

Run order (after C++ compile):
    1. Scripts/ui/generate_ui_components_wbp.py
    2. Scripts/ui/generate_hud_subwidgets_wbp.py
    3. Scripts/ui/generate_hud_root_wbp.py
"""

import os
import sys
import unreal

_THIS_DIR = os.path.dirname(os.path.abspath(__file__))
if _THIS_DIR not in sys.path:
    sys.path.insert(0, _THIS_DIR)

import wbp_style_common as st

ASSET_FOLDER = "/Game/UI/Widgets"
ASSET_NAME = "WBP_CWHUDRoot"
BARK_WBP_PATH = "/Game/UI/Widgets/WBP_CWOverheadBark"

HUD_SUBWIDGETS = [
    ("CompassWidget", "/Game/UI/Widgets/HUD/WBP_CWHUDCompass"),
    ("CenterReticleWidget", "/Game/UI/Widgets/HUD/WBP_CWHUDCenterReticle"),
    ("InteractionPromptWidget", "/Game/UI/Widgets/HUD/WBP_CWHUDInteractionPrompt"),
    ("SituationWidget", "/Game/UI/Widgets/HUD/WBP_CWHUDSituation"),
    ("VitalsWidget", "/Game/UI/Widgets/HUD/WBP_CWHUDVitals"),
    ("CombatOverlayWidget", "/Game/UI/Widgets/HUD/WBP_CWHUDCombatOverlay"),
]
NOTIFICATION_SUBWIDGET = ("NotificationStackWidget", "/Game/UI/Widgets/HUD/WBP_CWHUDNotificationStack")


def load_wbp_class(asset_path):
    bp = st.get_asset_lib().load_asset(asset_path)
    if bp is None:
        raise RuntimeError(f"Missing sub-WBP asset: {asset_path}")
    return bp.generated_class()


def generate():
    sub = st.get_subsystem()
    bp, path = st.recreate_wbp(ASSET_FOLDER, ASSET_NAME, unreal.CWHUDRootWidget)

    root = sub.create_and_add_widget(bp, unreal.CanvasPanel, "HUDRootCanvas")
    root.widget.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)

    hud_layer = sub.create_and_add_widget(bp, unreal.CanvasPanel, "HUDLayer", root.widget)
    st.set_fill(hud_layer)
    hud_layer.widget.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)

    modal_layer = sub.create_and_add_widget(bp, unreal.CanvasPanel, "ModalLayer", root.widget)
    st.set_fill(modal_layer)
    modal_layer.widget.set_visibility(unreal.SlateVisibility.COLLAPSED)

    notify_layer = sub.create_and_add_widget(bp, unreal.CanvasPanel, "NotificationLayer", root.widget)
    st.set_fill(notify_layer)
    notify_layer.widget.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)

    for widget_name, asset_path in HUD_SUBWIDGETS:
        child = sub.create_and_add_widget(bp, load_wbp_class(asset_path), widget_name, hud_layer.widget)
        st.set_fill(child)
        child.widget.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)

    bark_cls = load_wbp_class(BARK_WBP_PATH)
    for i in range(6):
        bark = sub.create_and_add_widget(bp, bark_cls, f"OverheadBark_{i}", hud_layer.widget)
        st.set_canvas_slot(bark, (0.0, 0.0), (0.0, 0.0), (0.5, 1.0), (960.0, 360.0), auto_size=True)
        bark.widget.set_visibility(unreal.SlateVisibility.COLLAPSED)

    n_name, n_path = NOTIFICATION_SUBWIDGET
    notify_stack = sub.create_and_add_widget(bp, load_wbp_class(n_path), n_name, notify_layer.widget)
    st.set_fill(notify_stack)
    notify_stack.widget.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)

    return st.compile_and_save(bp, path)


if __name__ == "__main__":
    print("[WBP] generated", generate())
