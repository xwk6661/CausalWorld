"""Audit pitched-roof slope orientation in L_BlackRiverTrade.

spawn_roof() names the two slabs ``*_SlopeS`` / ``*_SlopeN`` and rotates them
with roll ``-angle`` / ``+angle``. A reversed slab produces the old bowl-shaped
roof, so this probe fails if any named slope has the wrong roll sign.
"""

import os

import unreal


MAP_PATH = "/Game/World/Maps/L_BlackRiverTrade"
unreal.EditorLevelLibrary.load_level(MAP_PATH)

slopes = []
for actor in unreal.EditorLevelLibrary.get_all_level_actors():
    if not isinstance(actor, unreal.StaticMeshActor):
        continue
    label = str(actor.get_actor_label())
    if label.endswith("_SlopeS"):
        side = "S"
    elif label.endswith("_SlopeN"):
        side = "N"
    else:
        continue
    rotation = actor.get_actor_rotation()
    slopes.append((label, side, rotation.roll, rotation.pitch, rotation.yaw))

violations = []
for label, side, roll, pitch, yaw in slopes:
    expected_negative = side == "S"
    wrong_sign = (roll >= -0.1) if expected_negative else (roll <= 0.1)
    if wrong_sign:
        violations.append((label, side, roll, pitch, yaw))

groups = set()
for label, _, _, _, _ in slopes:
    groups.add(label.rsplit("_Slope", 1)[0])

lines = [
    f"roof_groups={len(groups)}",
    f"roof_slope_actors={len(slopes)}",
    f"roof_slope_sign_violations={len(violations)}",
]
for label, side, roll, pitch, yaw in sorted(slopes):
    lines.append(f"{label:<46} side={side} roll={roll:8.3f} pitch={pitch:6.2f} yaw={yaw:6.2f}")
for label, side, roll, pitch, yaw in violations:
    lines.append(f"VIOLATION {label} side={side} roll={roll:.3f} pitch={pitch:.2f} yaw={yaw:.2f}")

path = os.path.join(unreal.Paths.project_saved_dir(), "blackriver_roof_report.txt")
open(path, "w", encoding="utf-8").write("\n".join(lines))
print("written", path)
