"""Bake /Game/Maps/L_BlackRiverTrade from ContentPacks/BlackRiverTrade.json.

The content pack stays the single source of truth for NPC / prop / player-start
coordinates; this script only authors the surrounding whitebox environment and
spawns static instances that the runtime Find-Or-Spawn pass will re-bind.
"""

import json
import math
import os

import unreal


MAP_PATH = "/Game/Maps/L_BlackRiverTrade"
PROJECT_ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
PACK_PATH = os.path.join(PROJECT_ROOT, "Content", "ContentPacks", "BlackRiverTrade.json")

CUBE = "/Engine/BasicShapes/Cube"
CYLINDER = "/Engine/BasicShapes/Cylinder"

INTERACTABLE_TYPES = {
    "Generic": "GENERIC",
    "Chest": "CHEST",
    "NoticeBoard": "NOTICE_BOARD",
    "Gate": "GATE",
    "Fireplace": "FIREPLACE",
    "Corpse": "CORPSE",
    "WoodDoor": "WOOD_DOOR",
    "VentHatch": "VENT_HATCH",
}


def rot(pitch=0.0, yaw=0.0, roll=0.0):
    return unreal.Rotator(float(roll), float(pitch), float(yaw))


def vec(values):
    return unreal.Vector(float(values[0]), float(values[1]), float(values[2]))


def load_pack():
    with open(PACK_PATH, "r", encoding="utf-8-sig") as handle:
        return json.load(handle)


def ensure_prop_material(mat_name, base_color, roughness=0.8, metallic=0.0):
    mat_path = f"/Game/Materials/{mat_name}"
    parent_mat = None
    for cand in (
        "/Game/Environments/Materials/M_FlatCol",
        "/Engine/BasicShapes/BasicShapeMaterial",
        "/Engine/EngineMaterials/DefaultMaterial",
    ):
        if unreal.EditorAssetLibrary.does_asset_exist(cand):
            parent_mat = unreal.EditorAssetLibrary.load_asset(cand)
            if parent_mat:
                break
    if not parent_mat:
        return None

    if unreal.EditorAssetLibrary.does_asset_exist(mat_path):
        mic = unreal.EditorAssetLibrary.load_asset(mat_path)
    else:
        if not unreal.EditorAssetLibrary.does_directory_exist("/Game/Materials"):
            unreal.EditorAssetLibrary.make_directory("/Game/Materials")
        mic = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            mat_name, "/Game/Materials", unreal.MaterialInstanceConstant,
            unreal.MaterialInstanceConstantFactoryNew())

    if mic:
        mic.set_editor_property("parent", parent_mat)
        unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(mic, "Color", base_color)
        unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(mic, "BaseColor", base_color)
        unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mic, "Roughness", roughness)
        unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mic, "Metallic", metallic)
        unreal.EditorAssetLibrary.save_asset(mat_path)
    return mic


def main():
    pack = load_pack()

    if not unreal.EditorAssetLibrary.does_directory_exist("/Game/Maps"):
        unreal.EditorAssetLibrary.make_directory("/Game/Maps")

    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        unreal.EditorLevelLibrary.load_level(MAP_PATH)
    else:
        unreal.EditorLevelLibrary.new_level(MAP_PATH)

    world = unreal.EditorLevelLibrary.get_editor_world()
    if not world:
        raise RuntimeError("Failed to get editor world")

    ws = world.get_world_settings()
    if ws:
        ws.set_editor_property("default_game_mode", unreal.CWGameModeBase.static_class())

    for actor in unreal.EditorLevelLibrary.get_all_level_actors():
        if actor and actor.get_class().get_name() not in ("WorldSettings", "Brush"):
            unreal.EditorLevelLibrary.destroy_actor(actor)

    cube_mesh = unreal.EditorAssetLibrary.load_asset(CUBE)
    cyl_mesh = unreal.EditorAssetLibrary.load_asset(CYLINDER)

    mats = {
        "dirt": ensure_prop_material("MI_BlackRiver_Mud", unreal.LinearColor(0.13, 0.105, 0.075, 1.0), 0.95),
        "dirt_dark": ensure_prop_material("MI_BlackRiver_MudDark", unreal.LinearColor(0.075, 0.06, 0.045, 1.0), 0.96),
        "road": ensure_prop_material("MI_BlackRiver_Road", unreal.LinearColor(0.18, 0.15, 0.105, 1.0), 0.94),
        "cobble": ensure_prop_material("MI_BlackRiver_Cobble", unreal.LinearColor(0.16, 0.155, 0.15, 1.0), 0.90),
        "stone": ensure_prop_material("MI_BlackRiver_Stone", unreal.LinearColor(0.19, 0.185, 0.175, 1.0), 0.88),
        "stone_dark": ensure_prop_material("MI_BlackRiver_StoneDark", unreal.LinearColor(0.10, 0.10, 0.11, 1.0), 0.88),
        "timber": ensure_prop_material("MI_BlackRiver_Timber", unreal.LinearColor(0.145, 0.088, 0.048, 1.0), 0.82),
        "timber_dark": ensure_prop_material("MI_BlackRiver_TimberDark", unreal.LinearColor(0.082, 0.048, 0.026, 1.0), 0.84),
        "canvas": ensure_prop_material("MI_BlackRiver_Canvas", unreal.LinearColor(0.44, 0.37, 0.24, 1.0), 0.90),
        "cloth_blue": ensure_prop_material("MI_BlackRiver_ClothBlue", unreal.LinearColor(0.065, 0.13, 0.36, 1.0), 0.88),
        "cloth_amber": ensure_prop_material("MI_BlackRiver_ClothAmber", unreal.LinearColor(0.42, 0.24, 0.055, 1.0), 0.88),
        "herb": ensure_prop_material("MI_BlackRiver_HerbGreen", unreal.LinearColor(0.10, 0.27, 0.10, 1.0), 0.92),
        "water": ensure_prop_material("MI_BlackRiver_Water", unreal.LinearColor(0.018, 0.085, 0.11, 1.0), 0.92, 0.0),
        "iron": ensure_prop_material("MI_BlackRiver_Iron", unreal.LinearColor(0.13, 0.14, 0.16, 1.0), 0.42, 0.85),
        "ember": ensure_prop_material("MI_BlackRiver_Ember", unreal.LinearColor(0.95, 0.34, 0.05, 1.0), 0.28),
        "thatch": ensure_prop_material("MI_BlackRiver_Thatch", unreal.LinearColor(0.27, 0.20, 0.075, 1.0), 0.94),
    }

    stats = {"boxes": 0, "npcs": 0, "props": 0}

    def spawn_box(folder, label, loc, scale, mat_key, yaw=0.0, pitch=0.0, roll=0.0,
                  mesh=None, collision=True, tags=None):
        sma = unreal.EditorLevelLibrary.spawn_actor_from_class(
            unreal.StaticMeshActor, vec(loc), rot(pitch, yaw, roll))
        if not sma:
            return None
        sma.set_actor_label(label)
        sma.set_folder_path(folder)
        sma.set_actor_scale3d(vec(scale))
        if tags:
            existing = list(sma.tags)
            for tag in tags:
                existing.append(unreal.Name(tag))
            sma.tags = existing
        smc = sma.static_mesh_component
        if smc:
            smc.set_static_mesh(mesh or cube_mesh)
            if mats.get(mat_key):
                smc.set_material(0, mats[mat_key])
            if not collision:
                smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        stats["boxes"] += 1
        return sma

    # =========================================================================
    # Ground / terrain / roads (all walkable tops at or above Z=0)
    # =========================================================================
    # Main ground is split into four slabs to leave a 2cm-deep dock basin at
    # X in [-800, 2000], Y in [-3300, -1300]. All walkable tops stay at Z=0.
    floor_tags = ["BlackRiverFloor"]
    spawn_box("1_Architecture", "BlackRiver_Ground_North", (0.0, 1200.0, -25.0),
              (72.0, 50.0, 0.5), "dirt", tags=floor_tags)
    spawn_box("1_Architecture", "BlackRiver_Ground_West", (-2200.0, -2300.0, -25.0),
              (28.0, 20.0, 0.5), "dirt", tags=floor_tags)
    spawn_box("1_Architecture", "BlackRiver_Ground_East", (2800.0, -2300.0, -25.0),
              (16.0, 20.0, 0.5), "dirt", tags=floor_tags)
    spawn_box("1_Architecture", "BlackRiver_Ground_South", (600.0, -3500.0, -25.0),
              (28.0, 4.0, 0.5), "dirt", tags=floor_tags)
    spawn_box("1_Architecture", "BlackRiver_Ground_Outer",
              (0.0, 100.0, -31.0), (74.0, 74.0, 0.5), "dirt_dark",
              tags=["BlackRiverFloor"])

    # River visual bands beyond the two gated exits (no collision, flush surface).
    spawn_box("1_Architecture", "River_North_Water", (0.0, 3250.0, -1.5), (74.0, 9.0, 0.06),
              "water", collision=False)
    spawn_box("1_Architecture", "River_South_Water", (0.0, -3050.0, -1.5), (74.0, 11.0, 0.06),
              "water", collision=False)

    # Roads: NS trunk, EW supply road, market-to-dock branch.
    spawn_box("1_Architecture", "Road_NS", (0.0, 600.0, 0.6), (3.4, 41.0, 0.012), "road")
    spawn_box("1_Architecture", "Road_EW", (50.0, 300.0, 0.8), (49.0, 3.4, 0.016), "road")
    spawn_box("1_Architecture", "Road_ToDock", (600.0, -1125.0, 1.0), (5.0, 4.5, 0.02), "road")

    # Zone plazas (slightly raised, no coplanar overlap with the roads).
    spawn_box("1_Architecture", "Plaza_Checkpoint", (0.0, 2200.0, 3.0), (13.0, 9.0, 0.06), "cobble")
    spawn_box("1_Architecture", "Plaza_CampYard", (2100.0, 300.0, 2.5), (13.0, 12.0, 0.05), "dirt_dark")
    spawn_box("1_Architecture", "Plaza_HerbalistYard", (-2100.0, 300.0, 2.5), (11.0, 11.0, 0.05), "herb")
    spawn_box("1_Architecture", "Plaza_Market", (0.0, 0.0, 2.0), (12.0, 11.0, 0.04), "cobble")
    spawn_box("1_Architecture", "Pier_DockDeck", (600.0, -1975.0, -7.0), (13.0, 12.5, 0.14), "timber")
    spawn_box("1_Architecture", "Dock_BasinWater", (600.0, -2300.0, -5.0), (28.0, 20.0, 0.06),
              "water", collision=False)

    # =========================================================================
    # North: Lord's checkpoint and river bridge
    # =========================================================================
    spawn_box("5_Props_Checkpoint", "Palisade_West", (-370.0, 2680.0, 160.0), (5.6, 0.3, 3.2), "timber_dark")
    spawn_box("5_Props_Checkpoint", "Palisade_East", (370.0, 2680.0, 160.0), (5.6, 0.3, 3.2), "timber_dark")
    spawn_box("5_Props_Checkpoint", "Bridge_GatePost_L", (-110.0, 2680.0, 180.0), (0.4, 0.4, 3.6), "stone")
    spawn_box("5_Props_Checkpoint", "Bridge_GatePost_R", (110.0, 2680.0, 180.0), (0.4, 0.4, 3.6), "stone")
    spawn_box("5_Props_Checkpoint", "Bridge_GateLintel", (0.0, 2680.0, 355.0), (2.8, 0.5, 0.5), "stone_dark")
    # Bridge deck spans the northern water band up to Gate_RiverBridge.
    spawn_box("5_Props_Checkpoint", "Bridge_Deck", (0.0, 2715.0, 6.0), (4.2, 2.2, 0.12), "timber")
    for rail_y in (2620.0, 2810.0):
        for rail_x in (-190.0, 190.0):
            spawn_box("5_Props_Checkpoint", f"Bridge_RailPost_{int(rail_x)}_{int(rail_y)}",
                      (rail_x, rail_y, 55.0), (0.16, 0.16, 1.1), "timber_dark")
    # Watchtower.
    for lx in (-80.0, 80.0):
        for ly in (-80.0, 80.0):
            spawn_box("5_Props_Checkpoint", f"Tower_Leg_{int(lx)}_{int(ly)}",
                      (520.0 + lx, 2380.0 + ly, 200.0), (0.28, 0.28, 4.0), "timber_dark")
    spawn_box("5_Props_Checkpoint", "Tower_Platform", (520.0, 2380.0, 405.0), (2.2, 2.2, 0.16), "timber")
    for lx in (-90.0, 90.0):
        for ly in (-90.0, 90.0):
            spawn_box("5_Props_Checkpoint", f"Tower_RoofPost_{int(lx)}_{int(ly)}",
                      (520.0 + lx, 2380.0 + ly, 475.0), (0.16, 0.16, 1.3), "timber_dark")
    spawn_box("5_Props_Checkpoint", "Tower_Roof", (520.0, 2380.0, 548.0), (2.7, 2.7, 0.14), "thatch")
    for i, bx in enumerate((-420.0, 420.0)):
        spawn_box("5_Props_Checkpoint", f"BannerPole_{i}", (bx, 2460.0, 220.0), (0.10, 0.10, 4.4), "timber_dark")
        spawn_box("5_Props_Checkpoint", f"BannerCloth_{i}", (bx + 33.0, 2460.0, 360.0),
                  (0.70, 0.04, 1.4), "cloth_blue", collision=False)
    spawn_box("5_Props_Checkpoint", "Checkpoint_Crate_A", (-260.0, 2330.0, 38.0), (1.1, 1.1, 0.76), "timber")
    spawn_box("5_Props_Checkpoint", "Checkpoint_Crate_B", (-140.0, 2350.0, 30.0), (0.9, 0.9, 0.6), "timber_dark")

    # =========================================================================
    # East: caravan camp
    # =========================================================================
    spawn_box("6_Props_Camp", "Fence_West_S", (1450.0, -190.0, 120.0), (0.24, 4.1, 2.4), "timber_dark")
    spawn_box("6_Props_Camp", "Fence_West_N", (1450.0, 790.0, 120.0), (0.24, 2.2, 2.4), "timber_dark")
    spawn_box("6_Props_Camp", "ArchPost_S", (1420.0, 190.0, 170.0), (0.4, 0.4, 3.4), "timber")
    spawn_box("6_Props_Camp", "ArchPost_N", (1420.0, 410.0, 170.0), (0.4, 0.4, 3.4), "timber")
    spawn_box("6_Props_Camp", "ArchLintel", (1420.0, 300.0, 360.0), (0.5, 3.0, 0.5), "timber_dark")
    spawn_box("6_Props_Camp", "ArchSign", (1420.0, 300.0, 300.0), (0.1, 1.4, 0.5), "cloth_amber", collision=False)

    for i, (tx, ty, yaw) in enumerate(((2050.0, 600.0, 12.0), (2350.0, 590.0, -18.0), (2520.0, 120.0, 35.0))):
        spawn_box("6_Props_Camp", f"Tent_Body_{i}", (tx, ty, 75.0), (3.0, 2.6, 1.5), "canvas", yaw=yaw)
        spawn_box("6_Props_Camp", f"Tent_RoofL_{i}", (tx, ty, 180.0), (3.2, 1.7, 0.12),
                  "canvas", yaw=yaw, pitch=28.0, collision=False)
        spawn_box("6_Props_Camp", f"Tent_RoofR_{i}", (tx, ty, 180.0), (3.2, 1.7, 0.12),
                  "canvas", yaw=yaw + 180.0, pitch=28.0, collision=False)

    spawn_box("6_Props_Camp", "Wagon_Bed", (1760.0, 520.0, 95.0), (2.9, 1.5, 0.9), "timber")
    spawn_box("6_Props_Camp", "Wagon_Canopy", (1760.0, 520.0, 210.0), (2.5, 1.4, 0.10), "canvas", collision=False)
    for wx in (1660.0, 1860.0):
        for wy in (410.0, 630.0):
            wheel = spawn_box("6_Props_Camp", f"Wagon_Wheel_{int(wx)}_{int(wy)}",
                              (wx, wy, 55.0), (0.9, 0.9, 0.12), "timber_dark", mesh=cyl_mesh)
            if wheel:
                wheel.set_actor_rotation(rot(0.0, 0.0, 90.0), False)

    for i, (cx, cy, cz, sx, sy, sz) in enumerate((
        (2410.0, 440.0, 45.0, 1.3, 1.1, 0.9),
        (2450.0, 330.0, 32.0, 1.0, 1.0, 0.64),
        (1980.0, 740.0, 55.0, 1.5, 1.2, 1.1),
    )):
        spawn_box("6_Props_Camp", f"CargoStack_{i}", (cx, cy, cz), (sx, sy, sz), "timber")

    # Brazier ring around the auto-spawned Prop_CampBrazier.
    for i in range(8):
        ang = i * 45.0
        rad = math.radians(ang)
        spawn_box("6_Props_Camp", f"BrazierStone_{i}",
                  (1950.0 + math.cos(rad) * 95.0, 160.0 + math.sin(rad) * 95.0, 16.0),
                  (0.34, 0.34, 0.32), "stone_dark")
    for i, off in enumerate(((-28.0, 0.0), (0.0, 28.0), (28.0, 0.0))):
        spawn_box("6_Props_Camp", f"BrazierLog_{i}", (1950.0 + off[0], 160.0 + off[1], 22.0),
                  (0.9, 0.18, 0.18), "timber_dark", yaw=45.0 * i)

    # =========================================================================
    # West: herbalist shed
    # =========================================================================
    for i, (px, py) in enumerate(((-2260.0, 140.0), (-1940.0, 140.0), (-2260.0, 460.0), (-1940.0, 460.0))):
        spawn_box("7_Props_Herbalist", f"Shed_Post_{i}", (px, py, 150.0), (0.24, 0.24, 3.0), "timber")
    spawn_box("7_Props_Herbalist", "Shed_Roof", (-2100.0, 300.0, 310.0), (3.6, 3.8, 0.14),
              "thatch", pitch=6.0, collision=False)
    spawn_box("7_Props_Herbalist", "Shed_BackWall", (-2100.0, 150.0, 130.0), (3.4, 0.18, 2.6), "timber_dark")
    spawn_box("7_Props_Herbalist", "Shed_Shelf", (-2260.0, 300.0, 120.0), (0.5, 1.8, 0.14), "timber")
    for i, (bx, by) in enumerate(((-2340.0, 540.0), (-2180.0, 540.0))):
        spawn_box("7_Props_Herbalist", f"SickBed_{i}", (bx, by, 45.0), (1.7, 0.9, 0.45), "canvas")
    for i, (gx, gy) in enumerate(((-2450.0, 60.0), (-1780.0, 60.0))):
        spawn_box("7_Props_Herbalist", f"HerbPlot_{i}", (gx, gy, 2.0), (2.0, 1.6, 0.04), "herb")
    spawn_box("7_Props_Herbalist", "DryingRack_A", (-2100.0, 360.0, 110.0), (2.4, 0.12, 0.12), "timber")
    spawn_box("7_Props_Herbalist", "DryingRack_B", (-2100.0, 460.0, 110.0), (2.4, 0.12, 0.12), "timber")
    for i, hx in enumerate((-2200.0, -2100.0, -2000.0)):
        spawn_box("7_Props_Herbalist", f"HerbBundle_{i}", (hx, 410.0, 82.0), (0.22, 0.22, 0.55), "herb", collision=False)
    spawn_box("7_Props_Herbalist", "BottleShelf", (-1930.0, 300.0, 150.0), (0.4, 1.6, 0.12), "timber")
    for i in range(4):
        spawn_box("7_Props_Herbalist", f"Bottle_{i}", (-1930.0, 230.0 + i * 45.0, 175.0),
                  (0.16, 0.16, 0.34), "herb")

    # =========================================================================
    # Center: crossroad market / inn
    # =========================================================================
    spawn_box("8_Props_Market", "Inn_Wall_N", (-350.0, 470.0, 150.0), (5.0, 0.3, 3.0), "timber")
    spawn_box("8_Props_Market", "Inn_Wall_S_A", (-470.0, -160.0, 150.0), (2.6, 0.3, 3.0), "timber")
    spawn_box("8_Props_Market", "Inn_Wall_S_B", (-230.0, -160.0, 150.0), (2.0, 0.3, 3.0), "timber")
    spawn_box("8_Props_Market", "Inn_Wall_W", (-590.0, 155.0, 150.0), (0.3, 6.2, 3.0), "timber")
    spawn_box("8_Props_Market", "Inn_DoorLintel", (-350.0, -160.0, 290.0), (0.9, 0.3, 1.0), "timber_dark")
    spawn_box("8_Props_Market", "Inn_Roof", (-350.0, 155.0, 330.0), (5.8, 7.0, 0.16), "thatch", collision=False)
    spawn_box("8_Props_Market", "Inn_CounterLedge", (-120.0, 170.0, 60.0), (1.8, 0.8, 0.12), "timber")

    for i, (sx, sy) in enumerate(((360.0, 170.0), (360.0, -180.0))):
        for j, (ox, oy) in enumerate(((-90.0, -90.0), (90.0, -90.0), (-90.0, 90.0), (90.0, 90.0))):
            spawn_box("8_Props_Market", f"Stall{i}_Post{j}", (sx + ox, sy + oy, 120.0),
                      (0.16, 0.16, 2.4), "timber")
        spawn_box("8_Props_Market", f"Stall{i}_Canopy", (sx, sy, 250.0), (2.4, 2.4, 0.10),
                  "cloth_amber" if i == 0 else "cloth_blue", collision=False)
        spawn_box("8_Props_Market", f"Stall{i}_Table", (sx, sy, 42.0), (1.7, 1.0, 0.16), "timber")

    spawn_box("8_Props_Market", "Well_Base", (250.0, -260.0, 42.0), (1.5, 1.5, 0.85), "stone", mesh=cyl_mesh)
    spawn_box("8_Props_Market", "Well_PostL", (185.0, -260.0, 120.0), (0.16, 0.16, 2.0), "timber_dark")
    spawn_box("8_Props_Market", "Well_PostR", (315.0, -260.0, 120.0), (0.16, 0.16, 2.0), "timber_dark")
    spawn_box("8_Props_Market", "Well_Roof", (250.0, -260.0, 235.0), (1.8, 1.4, 0.12), "thatch", collision=False)

    spawn_box("8_Props_Market", "Signpost_Mast", (0.0, 0.0, 150.0), (0.16, 0.16, 3.0), "timber_dark")
    for i, yaw in enumerate((0.0, 90.0, 180.0, 270.0)):
        spawn_box("8_Props_Market", f"Signpost_Arm_{i}", (0.0, 0.0, 250.0), (1.4, 0.10, 0.22),
                  "timber", yaw=yaw, collision=False)
    spawn_box("8_Props_Market", "NoticePlatform", (-120.0, -220.0, 3.0), (1.4, 0.8, 0.06), "stone")

    # =========================================================================
    # South: smuggler dock
    # =========================================================================
    for i, py in enumerate((-1650.0, -1950.0, -2250.0, -2550.0)):
        for px in (150.0, 1050.0):
            spawn_box("9_Props_Dock", f"PierPost_{i}_{int(px)}", (px, py, 90.0), (0.28, 0.28, 1.8), "timber_dark")
    for px in (150.0, 1050.0):
        spawn_box("9_Props_Dock", f"Pier_EdgeBeam_{int(px)}", (px, -1975.0, 9.0), (0.18, 12.5, 0.18), "timber_dark")
    spawn_box("9_Props_Dock", "Pier_Walkway", (600.0, -1975.0, 2.0), (0.6, 12.5, 0.04), "timber")
    for i, by in enumerate((-1720.0, -1960.0, -2380.0)):
        for j, bx in enumerate((900.0, 980.0)):
            spawn_box("9_Props_Dock", f"Barrel_{i}_{j}", (bx, by, 42.0), (0.55, 0.55, 0.9),
                      "timber", mesh=cyl_mesh)
    spawn_box("9_Props_Dock", "SmuggleWarehouse", (980.0, -2230.0, 110.0), (3.0, 2.4, 2.2), "timber_dark")
    spawn_box("9_Props_Dock", "SmuggleWarehouse_Roof", (980.0, -2230.0, 235.0), (3.4, 2.8, 0.14),
              "thatch", collision=False)
    spawn_box("9_Props_Dock", "Crane_Mast", (230.0, -2300.0, 210.0), (0.24, 0.24, 4.2), "timber_dark")
    spawn_box("9_Props_Dock", "Crane_Boom", (360.0, -2300.0, 395.0), (3.0, 0.20, 0.20), "timber")
    spawn_box("9_Props_Dock", "Crane_Rope", (500.0, -2300.0, 300.0), (0.06, 0.06, 1.8), "cloth_amber", collision=False)
    spawn_box("9_Props_Dock", "Pier_GatePost_L", (500.0, -2620.0, 170.0), (0.4, 0.4, 3.4), "timber_dark")
    spawn_box("9_Props_Dock", "Pier_GatePost_R", (700.0, -2620.0, 170.0), (0.4, 0.4, 3.4), "timber_dark")
    spawn_box("9_Props_Dock", "Pier_GateLintel", (600.0, -2620.0, 355.0), (2.4, 0.5, 0.5), "timber_dark")
    spawn_box("9_Props_Dock", "Dock_LanternPost", (300.0, -2100.0, 120.0), (0.14, 0.14, 2.4), "timber_dark")

    # =========================================================================
    # Atmosphere: sun, sky, fog, warm functional point lights
    # =========================================================================
    dir_light = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.DirectionalLight, unreal.Vector(0.0, 0.0, 1200.0), rot(-50.0, 28.0, 0.0))
    if dir_light:
        dir_light.set_actor_label("Sun_BlackRiver")
        lc = dir_light.light_component
        if lc:
            lc.set_intensity(2.0)
            lc.set_light_color(unreal.LinearColor(0.92, 0.90, 0.84, 1.0))

    sky_light = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.SkyLight, unreal.Vector(0.0, 0.0, 600.0), rot())
    if sky_light and sky_light.light_component:
        sky_light.light_component.set_intensity(0.85)
    unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), rot())
    fog = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.ExponentialHeightFog, unreal.Vector(0.0, 0.0, 100.0), rot())
    if fog and fog.component:
        fog.component.set_fog_density(0.012)

    for label, lx, ly, lz, color, intensity in (
        ("Light_Checkpoint", 0.0, 2200.0, 360.0, unreal.LinearColor(1.0, 0.72, 0.38, 1.0), 8.0),
        ("Light_Bridge", 0.0, 2750.0, 320.0, unreal.LinearColor(0.95, 0.68, 0.32, 1.0), 7.0),
        ("Light_Camp", 2050.0, 300.0, 280.0, unreal.LinearColor(1.0, 0.56, 0.20, 1.0), 8.0),
        ("Light_Herbalist", -2100.0, 300.0, 270.0, unreal.LinearColor(0.56, 0.92, 0.62, 1.0), 5.0),
        ("Light_Market", 0.0, 0.0, 320.0, unreal.LinearColor(1.0, 0.80, 0.48, 1.0), 7.0),
        ("Light_Dock", 600.0, -2100.0, 250.0, unreal.LinearColor(0.95, 0.62, 0.24, 1.0), 6.0),
    ):
        pl = unreal.EditorLevelLibrary.spawn_actor_from_class(
            unreal.PointLight, unreal.Vector(lx, ly, lz), rot())
        if pl:
            pl.set_actor_label(label)
            pl.set_folder_path("0_Lighting")
            plc = pl.point_light_component
            if plc:
                plc.set_intensity(intensity)
                plc.set_light_color(color)
                plc.set_attenuation_radius(950.0)

    # =========================================================================
    # PlayerStart / static NPCs / static props from the content pack
    # =========================================================================
    ps_spec = pack["PlayerStart"]
    ps = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.PlayerStart, vec(ps_spec["Location"]), rot(0.0, ps_spec["Yaw"], 0.0))
    if ps:
        ps.set_actor_label("PlayerStart_BlackRiver")
        ps.set_folder_path("2_NPCs")

    for spec in pack.get("NPCs", []):
        npc = unreal.EditorLevelLibrary.spawn_actor_from_class(
            unreal.CWNPCCharacter, vec(spec["Location"]), rot(0.0, spec.get("Yaw", 0.0), 0.0))
        if not npc:
            continue
        npc.set_actor_label(f"{spec['NPCID']}_{spec['DisplayName']}")
        npc.set_folder_path("2_NPCs")
        npc.set_editor_property("NPCID", unreal.Name(spec["NPCID"]))
        npc.set_editor_property("DisplayName", unreal.Text(spec["DisplayName"]))
        stats_comp = npc.get_editor_property("SpecialStats")
        if stats_comp:
            stats_comp.set_editor_property("RoleName", unreal.Name(spec.get("Faction", "")))
        stats["npcs"] += 1

    for spec in pack.get("Props", []):
        prop = unreal.EditorLevelLibrary.spawn_actor_from_class(
            unreal.CWInteractableActor, vec(spec["Location"]), rot(0.0, spec.get("Yaw", 0.0), 0.0))
        if not prop:
            continue
        prop.set_actor_label(f"{spec['PropID']}_{spec['DisplayName']}")
        prop.set_folder_path("3_Interactables")
        prop.set_editor_property("InteractableID", unreal.Name(spec["PropID"]))
        prop.set_editor_property("DisplayName", unreal.Text(spec["DisplayName"]))
        prop.set_editor_property("InteractVerb", unreal.Text(spec.get("InteractVerb", "查看")))
        type_name = INTERACTABLE_TYPES.get(spec.get("Type", "Generic"), "GENERIC")
        prop.set_interactable_type(getattr(unreal.CWInteractableType, type_name, unreal.CWInteractableType.GENERIC))
        stats["props"] += 1

    nav = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.NavMeshBoundsVolume, unreal.Vector(0.0, 100.0, 200.0), rot())
    if nav:
        nav.set_actor_label("NavMeshBounds_BlackRiver")
        nav.set_actor_scale3d(unreal.Vector(38.0, 38.0, 6.0))

    unreal.EditorLevelLibrary.save_current_level()
    print(f"[BakeBlackRiver] Boxes={stats['boxes']} NPCs={stats['npcs']} Props={stats['props']} -> {MAP_PATH}")


if __name__ == "__main__":
    main()
