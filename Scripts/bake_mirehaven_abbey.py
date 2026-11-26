import unreal
import math


def rot(pitch=0.0, yaw=0.0, roll=0.0):
    return unreal.Rotator(float(roll), float(pitch), float(yaw))


def ensure_prop_material(mat_name, base_color, roughness=0.78, metallic=0.0):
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
        asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
        factory = unreal.MaterialInstanceConstantFactoryNew()
        if not unreal.EditorAssetLibrary.does_directory_exist("/Game/Materials"):
            unreal.EditorAssetLibrary.make_directory("/Game/Materials")
        mic = asset_tools.create_asset(mat_name, "/Game/Materials", unreal.MaterialInstanceConstant, factory)

    if mic:
        mic.set_editor_property("parent", parent_mat)
        unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(mic, "Color", base_color)
        unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(mic, "BaseColor", base_color)
        unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mic, "Roughness", roughness)
        unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mic, "Metallic", metallic)
        unreal.EditorAssetLibrary.save_asset(mat_path)
    return mic


def main():
    map_path = "/Game/Maps/L_MirehavenAbbey"
    if not unreal.EditorAssetLibrary.does_directory_exist("/Game/Maps"):
        unreal.EditorAssetLibrary.make_directory("/Game/Maps")

    if unreal.EditorAssetLibrary.does_asset_exist(map_path):
        unreal.EditorLevelLibrary.load_level(map_path)
    else:
        unreal.EditorLevelLibrary.new_level(map_path)

    world = unreal.EditorLevelLibrary.get_editor_world()
    if not world:
        raise RuntimeError("Failed to get editor world")

    ws = world.get_world_settings()
    if ws:
        ws.set_editor_property("default_game_mode", unreal.CWGameModeBase.static_class())

    for actor in unreal.EditorLevelLibrary.get_all_level_actors():
        if actor and actor.get_class().get_name() not in ("WorldSettings", "Brush"):
            unreal.EditorLevelLibrary.destroy_actor(actor)

    cube_mesh = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cube")
    cyl_mesh = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cylinder")

    mats = {
        "stone_floor": ensure_prop_material("MI_Abbey_StoneFloor", unreal.LinearColor(0.13, 0.14, 0.16, 1.0), 0.90, 0.0),
        "courtyard_dirt": ensure_prop_material("MI_Abbey_YardGround", unreal.LinearColor(0.16, 0.14, 0.11, 1.0), 0.94, 0.0),
        "stone_wall": ensure_prop_material("MI_Abbey_StoneWall", unreal.LinearColor(0.22, 0.22, 0.24, 1.0), 0.88, 0.0),
        "stone_dark": ensure_prop_material("MI_Abbey_StoneDark", unreal.LinearColor(0.12, 0.12, 0.14, 1.0), 0.90, 0.0),
        "wood_dark": ensure_prop_material("MI_Abbey_WoodDark", unreal.LinearColor(0.20, 0.12, 0.07, 1.0), 0.80, 0.0),
        "wood_mid": ensure_prop_material("MI_Abbey_WoodMid", unreal.LinearColor(0.36, 0.23, 0.12, 1.0), 0.76, 0.0),
        "cloth_red": ensure_prop_material("MI_Abbey_CrimsonCloth", unreal.LinearColor(0.45, 0.10, 0.10, 1.0), 0.88, 0.0),
        "hay": ensure_prop_material("MI_Abbey_HayStraw", unreal.LinearColor(0.66, 0.54, 0.20, 1.0), 0.92, 0.0),
        "iron": ensure_prop_material("MI_Abbey_Iron", unreal.LinearColor(0.14, 0.15, 0.17, 1.0), 0.40, 0.85),
        "ember": ensure_prop_material("MI_Abbey_Ember", unreal.LinearColor(0.95, 0.36, 0.04, 1.0), 0.25, 0.0),
        "glass_green": ensure_prop_material("MI_Abbey_PotionGreen", unreal.LinearColor(0.16, 0.65, 0.32, 1.0), 0.20, 0.1),
    }

    # Atmospheric Lighting (Balanced intensity without overexposure/bloom blowout)
    dir_light = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.DirectionalLight, unreal.Vector(0, 0, 600), rot(-48.0, 32.0, 0.0)
    )
    if dir_light:
        dir_light.set_actor_label("Sun_MirehavenDusk")
        lc = dir_light.light_component
        if lc:
            lc.set_intensity(2.2)
            lc.set_light_color(unreal.LinearColor(0.86, 0.88, 0.95, 1.0))

    sky_light = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 500), rot())
    if sky_light and sky_light.light_component:
        sky_light.light_component.set_intensity(0.65)
    unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), rot())
    fog = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 100), rot())
    if fog and fog.component:
        fog.component.set_fog_density(0.018)

    # PlayerStart in Zone A West Entrance looking East down the Great Hall nave (+X)
    ps = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-120.0, 0.0, 96.0), rot(0, 0, 0))
    if ps:
        ps.set_actor_label("PlayerStart_Mirehaven")

    def spawn_box(folder, label, loc, scale, mat_key, yaw_deg=0.0, mesh=None, collision=True):
        m = mesh or cube_mesh
        sma = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.StaticMeshActor, loc, rot(0, yaw_deg, 0))
        if not sma:
            return None
        sma.set_actor_label(label)
        sma.set_folder_path(folder)
        sma.set_actor_scale3d(scale)
        smc = sma.static_mesh_component
        if smc:
            smc.set_static_mesh(m)
            if mats.get(mat_key):
                smc.set_material(0, mats[mat_key])
            if not collision:
                smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        return sma

    # =========================================================================
    # 1. Floors & Zoning Surfaces (Top Surface exactly Z=0)
    # =========================================================================
    # Stone Abbey Foundation covering West GreatHall (-350..620) & Cellar (620..1260, Y=-660..-40)
    spawn_box("1_Architecture", "Mirehaven_Floor_AbbeyStone", unreal.Vector(420.0, -40.0, -25.0), unreal.Vector(22.0, 16.0, 0.5), "stone_floor")
    # Dirt / cobblestone Yard covering Stable & Study Yard (620..1500, Y=-660..700)
    spawn_box("1_Architecture", "Mirehaven_Floor_OuterGround", unreal.Vector(1050.0, 20.0, -25.5), unreal.Vector(18.0, 18.0, 0.5), "courtyard_dirt")
    # Nave carpet runner down Great Hall center
    spawn_box("1_Architecture", "Hall_AltarCarpet", unreal.Vector(190.0, 0.0, 0.6), unreal.Vector(5.4, 1.4, 0.015), "cloth_red", collision=False)
    # Stone Altar Dais
    spawn_box("1_Architecture", "Hall_AltarDais", unreal.Vector(500.0, 0.0, 12.0), unreal.Vector(1.3, 2.8, 0.24), "stone_dark")

    # =========================================================================
    # 2. Compound Masonry Walls & Door-Framed Partition Openings (Height ~340cm)
    # =========================================================================
    # Outer perimeter walls
    spawn_box("1_Architecture", "Wall_Outer_West", unreal.Vector(-300.0, 0.0, 170.0), unreal.Vector(0.5, 13.8, 3.4), "stone_wall")
    spawn_box("1_Architecture", "Wall_Outer_South_Hall", unreal.Vector(450.0, -640.0, 170.0), unreal.Vector(16.0, 0.5, 3.4), "stone_wall")
    spawn_box("1_Architecture", "Wall_Outer_North_Hall", unreal.Vector(450.0, 640.0, 170.0), unreal.Vector(16.0, 0.5, 3.4), "stone_wall")
    # East wall segments framing Gate_CellarVent (1180, -440) and Gate_StableExit (1380, 260)
    spawn_box("1_Architecture", "Wall_Cellar_East_Top", unreal.Vector(1180.0, -575.0, 170.0), unreal.Vector(0.5, 1.4, 3.4), "stone_wall")
    spawn_box("1_Architecture", "Wall_Cellar_East_Bot", unreal.Vector(1180.0, -255.0, 170.0), unreal.Vector(0.5, 2.4, 3.4), "stone_wall")
    spawn_box("1_Architecture", "Wall_Cellar_VentHeader", unreal.Vector(1180.0, -440.0, 228.0), unreal.Vector(0.5, 1.4, 2.25), "stone_wall")

    spawn_box("1_Architecture", "Wall_Yard_East_South", unreal.Vector(1380.0, 70.0, 170.0), unreal.Vector(0.5, 2.4, 3.4), "stone_wall")
    spawn_box("1_Architecture", "Wall_Yard_East_North", unreal.Vector(1380.0, 495.0, 170.0), unreal.Vector(0.5, 3.1, 3.4), "stone_wall")
    spawn_box("1_Architecture", "Wall_Yard_GateHeader", unreal.Vector(1380.0, 260.0, 292.0), unreal.Vector(0.5, 1.65, 0.96), "stone_wall")

    # Great Hall East Spine Wall (X=600) with 3 clean openings:
    # - South passage archway at Y=-260 (walkable open arch into Apothecary Cellar)
    # - Center-East alcove Doorway at Y=160 (Gate_BellTowerSecret)
    # - North passage archway at Y=380 (walkable open arch into Stable Yard)
    spawn_box("1_Architecture", "Wall_Spine_S1", unreal.Vector(600.0, -490.0, 170.0), unreal.Vector(0.5, 3.0, 3.4), "stone_wall")
    spawn_box("1_Architecture", "Wall_Spine_Mid", unreal.Vector(600.0, -45.0, 170.0), unreal.Vector(0.5, 2.6, 3.4), "stone_wall")
    spawn_box("1_Architecture", "Wall_Spine_BetweenBellAndYard", unreal.Vector(600.0, 270.0, 170.0), unreal.Vector(0.5, 0.7, 3.4), "stone_wall")
    spawn_box("1_Architecture", "Wall_Spine_BellHeader", unreal.Vector(600.0, 160.0, 292.0), unreal.Vector(0.5, 1.65, 0.96), "stone_wall")
    spawn_box("1_Architecture", "Wall_Spine_N1", unreal.Vector(600.0, 555.0, 170.0), unreal.Vector(0.5, 1.8, 3.4), "stone_wall")
    # Arch lintels over open walkable doorways (Y=-260 & Y=380)
    spawn_box("1_Architecture", "ArchLintel_Cellar", unreal.Vector(600.0, -260.0, 300.0), unreal.Vector(0.55, 1.9, 0.8), "stone_dark")
    spawn_box("1_Architecture", "ArchLintel_Yard", unreal.Vector(600.0, 380.0, 300.0), unreal.Vector(0.55, 1.9, 0.8), "stone_dark")

    # Divider Wall separating Zone B (Apothecary Cellar, Y<-80) and Zone C (Stable Yard, Y>40)
    spawn_box("1_Architecture", "Wall_Divider_CellarYard", unreal.Vector(900.0, -60.0, 170.0), unreal.Vector(6.0, 0.45, 3.4), "stone_wall")

    # Abbot's Study Partition Walls inside North-East corner (X=1040..1380, Y=410..640) framing Gate_StudyDoor at (1040, 510)
    spawn_box("1_Architecture", "Wall_Study_West_S", unreal.Vector(1040.0, 420.0, 170.0), unreal.Vector(0.4, 0.35, 3.4), "stone_wall")
    spawn_box("1_Architecture", "Wall_Study_West_N", unreal.Vector(1040.0, 610.0, 170.0), unreal.Vector(0.4, 0.55, 3.4), "stone_wall")
    spawn_box("1_Architecture", "Wall_Study_DoorHeader", unreal.Vector(1040.0, 510.0, 292.0), unreal.Vector(0.4, 1.65, 0.96), "stone_wall")
    spawn_box("1_Architecture", "Wall_Study_South", unreal.Vector(1210.0, 410.0, 170.0), unreal.Vector(3.4, 0.4, 3.4), "stone_wall")

    # =========================================================================
    # 3. Zone Thematic Furniture & Architectural Columns (Readable & Grounded!)
    # =========================================================================
    # Zone A: Great Hall stone pillars, pews & braziers
    for px in (-40.0, 180.0, 390.0):
        for py in (-210.0, 210.0):
            spawn_box("4_Props_GreatHall", f"Pillar_{int(px)}_{int(py)}", unreal.Vector(px, py, 180.0), unreal.Vector(0.55, 0.55, 3.6), "stone_dark", mesh=cyl_mesh)
    # Church Pews flanking central carpet (not blocking player center path!)
    for pewx in (20.0, 160.0):
        spawn_box("4_Props_GreatHall", f"Pew_S_{int(pewx)}", unreal.Vector(pewx, -135.0, 24.0), unreal.Vector(0.55, 1.15, 0.48), "wood_dark")
        spawn_box("4_Props_GreatHall", f"Pew_Back_S_{int(pewx)}", unreal.Vector(pewx - 22.0, -135.0, 52.0), unreal.Vector(0.08, 1.15, 0.52), "wood_mid")
    # Altar table + warm candle glow
    spawn_box("4_Props_GreatHall", "Hall_AltarTable", unreal.Vector(500.0, 0.0, 62.0), unreal.Vector(0.75, 1.85, 0.85), "wood_dark")
    spawn_box("4_Props_GreatHall", "Hall_Brazier_L", unreal.Vector(420.0, -110.0, 38.0), unreal.Vector(0.45, 0.45, 0.76), "iron", mesh=cyl_mesh)
    spawn_box("4_Props_GreatHall", "Hall_Brazier_L_Ember", unreal.Vector(420.0, -110.0, 78.0), unreal.Vector(0.36, 0.36, 0.12), "ember", mesh=cyl_mesh, collision=False)

    # Zone B: Apothecary Cellar (Herb table, green alchemy bottles, smuggled wine barrels)
    spawn_box("4_Props_Cellar", "Nera_Worktable", unreal.Vector(840.0, -255.0, 42.0), unreal.Vector(0.85, 1.75, 0.84), "wood_mid")
    spawn_box("4_Props_Cellar", "Nera_HerbVial_1", unreal.Vector(835.0, -290.0, 96.0), unreal.Vector(0.12, 0.12, 0.28), "glass_green", mesh=cyl_mesh, collision=False)
    spawn_box("4_Props_Cellar", "Nera_HerbVial_2", unreal.Vector(845.0, -220.0, 94.0), unreal.Vector(0.10, 0.10, 0.24), "glass_green", mesh=cyl_mesh, collision=False)
    spawn_box("4_Props_Cellar", "Nera_HerbVial_3", unreal.Vector(825.0, -250.0, 92.0), unreal.Vector(0.14, 0.14, 0.20), "ember", mesh=cyl_mesh, collision=False)
    for bi, (bx, by) in enumerate(((730.0, -540.0), (810.0, -540.0), (890.0, -540.0), (760.0, -470.0))):
        spawn_box("4_Props_Cellar", f"Cellar_WineBarrel_{bi}", unreal.Vector(bx, by, 42.0), unreal.Vector(0.55, 0.55, 0.84), "wood_dark", mesh=cyl_mesh)

    # Zone C: Stable Yard (Hay bales, hitching rail, caravan crates) + Abbot's Study (Desk & Bookshelf)
    for hi, (hx, hy) in enumerate(((880.0, 355.0), (960.0, 355.0), (920.0, 355.0))):
        hz = 28.0 if hi < 2 else 74.0
        spawn_box("4_Props_Stable", f"Stable_HayBale_{hi}", unreal.Vector(hx, hy, hz), unreal.Vector(0.75, 0.65, 0.56), "hay", yaw_deg=12.0 * hi)
    spawn_box("4_Props_Stable", "Stable_HitchingPost_L", unreal.Vector(820.0, 140.0, 55.0), unreal.Vector(0.14, 0.14, 1.1), "wood_dark", mesh=cyl_mesh)
    spawn_box("4_Props_Stable", "Stable_HitchingPost_R", unreal.Vector(1020.0, 140.0, 55.0), unreal.Vector(0.14, 0.14, 1.1), "wood_dark", mesh=cyl_mesh)
    spawn_box("4_Props_Stable", "Stable_HitchingRail", unreal.Vector(920.0, 140.0, 95.0), unreal.Vector(2.2, 0.10, 0.10), "wood_mid")

    spawn_box("4_Props_Study", "Abbot_StudyDesk", unreal.Vector(1230.0, 550.0, 42.0), unreal.Vector(0.95, 1.50, 0.84), "wood_dark")
    spawn_box("4_Props_Study", "Abbot_Bookshelf", unreal.Vector(1335.0, 535.0, 110.0), unreal.Vector(0.45, 1.80, 2.20), "wood_mid")

    # =========================================================================
    # 4. NavMeshBoundsVolume spanning entire compound
    # =========================================================================
    nav = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(560.0, 0.0, 150.0), rot())
    if nav:
        nav.set_actor_label("NavMeshBounds_Mirehaven")
        nav.set_actor_scale3d(unreal.Vector(20.0, 16.0, 4.0))

    # =========================================================================
    # 5. 4 Prototype NPCs positioned coherently inside their functional stations
    # =========================================================================
    def spawn_npc(npc_id, disp, faction, loc, yaw_deg):
        npc = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.CWNPCCharacter, loc, rot(0, yaw_deg, 0))
        if npc:
            npc.set_actor_label(f"{npc_id}_{disp}")
            npc.set_folder_path("2_NPCs")
            npc.set_editor_property("NPCID", unreal.Name(npc_id))
            npc.set_editor_property("DisplayName", unreal.Text(disp))
            npc.set_editor_property("DialogueScriptRelativePath", "")
            stats = npc.get_editor_property("SpecialStats")
            if stats:
                stats.set_editor_property("RoleName", unreal.Name(faction))
        return npc

    spawn_npc("NPC_InquisitorVael", "裁判官·维尔", "Faction.Guard", unreal.Vector(340.0, -70.0, 96.0), 175.0)
    spawn_npc("NPC_AbbotCorvus", "修道院长·科沃斯", "Faction.Official", unreal.Vector(420.0, 165.0, 96.0), -160.0)
    spawn_npc("NPC_ApothecaryNera", "草药商·涅拉", "Faction.Merchant", unreal.Vector(840.0, -345.0, 96.0), 150.0)
    spawn_npc("NPC_CaravanMasterDorn", "商队领队·多恩", "Faction.Outlaw", unreal.Vector(960.0, 240.0, 96.0), -145.0)

    # =========================================================================
    # 6. Dedicated Semantic & Scale-Accurate Interactable Props
    # =========================================================================
    def spawn_prop(prop_id, disp, verb, ptype, loc, yaw_deg=0.0):
        a = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.CWInteractableActor, loc, rot(0, yaw_deg, 0))
        if a:
            a.set_actor_label(f"{prop_id}_{disp}")
            a.set_folder_path("3_Interactables")
            a.set_editor_property("InteractableID", unreal.Name(prop_id))
            a.set_editor_property("DisplayName", unreal.Text(disp))
            a.set_editor_property("InteractVerb", unreal.Text(verb))
            a.set_interactable_type(ptype)
        return a

    # Subtle Warm Torch PointLights (Unitless intensity 6~10, zero white blowout)
    for l_label, lx, ly, lz, lcol, lint in (
        ("Light_HallAltar", 430.0, 0.0, 220.0, unreal.LinearColor(1.0, 0.74, 0.42, 1.0), 8.5),
        ("Light_Hearth", 440.0, 255.0, 145.0, unreal.LinearColor(1.0, 0.48, 0.16, 1.0), 9.0),
        ("Light_Cellar", 840.0, -280.0, 220.0, unreal.LinearColor(0.62, 0.92, 0.70, 1.0), 7.5),
        ("Light_Study", 1220.0, 520.0, 220.0, unreal.LinearColor(1.0, 0.80, 0.48, 1.0), 7.0),
    ):
        pl = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.PointLight, unreal.Vector(lx, ly, lz), rot())
        if pl:
            pl.set_actor_label(l_label)
            pl.set_folder_path("0_Lighting")
            plc = pl.point_light_component
            if plc:
                plc.set_intensity(lint)
                plc.set_light_color(lcol)
                plc.set_attenuation_radius(580.0)

    for beam_x in (-100.0, 140.0, 380.0):
        spawn_box("1_Architecture", f"RoofBeam_{int(beam_x)}", unreal.Vector(beam_x, 0.0, 355.0), unreal.Vector(0.32, 13.0, 0.28), "wood_dark", collision=False)

    board = spawn_prop("Board_QuarantineDecree", "修道院疫病封锁告示", "阅读", unreal.CWInteractableType.NOTICE_BOARD, unreal.Vector(75.0, -145.0, 0.0), -145.0)
    if board:
        board.set_editor_property("DocumentContent", unreal.Text("【圣座封锁令】过境信使暴毙于修道院堂前。裁判官维尔下令全面封锁大门，在查明死因与王室密匣下落前，任何人不得擅离！"))

    corpse = spawn_prop("Corpse_Messenger", "暴毙信使的尸体", "勘验", unreal.CWInteractableType.CORPSE, unreal.Vector(195.0, 45.0, 0.0), 18.0)
    if corpse:
        corpse.set_editor_property("ContainedItemID", unreal.Name("Item_SedativeVial"))
        corpse.set_editor_property("ContainedItemDisplayName", unreal.Text("半瓶安神药水"))
        corpse.set_editor_property("bContainedItemStolen", False)
        corpse.set_editor_property("ContainedItemOwnerID", unreal.Name("Corpse_Messenger"))

    spawn_prop("Prop_HearthFireplace", "修道院大堂壁炉", "投入销毁", unreal.CWInteractableType.FIREPLACE, unreal.Vector(460.0, 315.0, 0.0), -90.0)

    decoy = spawn_prop("Chest_DecoyCrate", "杂物贮藏木箱", "搜寻", unreal.CWInteractableType.CHEST, unreal.Vector(-180.0, 260.0, 0.0), -30.0)
    if decoy:
        decoy.set_editor_property("ContainedItemID", unreal.Name("Item_BlankDecoyBox"))
        decoy.set_editor_property("ContainedItemDisplayName", unreal.Text("上锁的空铁匣"))
        decoy.set_editor_property("bContainedItemStolen", False)
        decoy.set_editor_property("ContainedItemOwnerID", unreal.Name("Player"))

    ledger = spawn_prop("Chest_CellarLedger", "地窖藏酒暗箱", "开启", unreal.CWInteractableType.CHEST, unreal.Vector(1030.0, -490.0, 0.0), 90.0)
    if ledger:
        ledger.set_editor_property("ContainedItemID", unreal.Name("Item_CellarLedger"))
        ledger.set_editor_property("ContainedItemDisplayName", unreal.Text("修道院地窖私酒账本"))
        ledger.set_editor_property("bContainedItemStolen", True)
        ledger.set_editor_property("ContainedItemOwnerID", unreal.Name("NPC_AbbotCorvus"))

    dorn_crate = spawn_prop("Chest_DornSupplyCrate", "商队货车药箱", "开启", unreal.CWInteractableType.CHEST, unreal.Vector(1110.0, 195.0, 0.0), -110.0)
    if dorn_crate:
        dorn_crate.set_editor_property("ContainedItemID", unreal.Name("Item_AconiteResidue"))
        dorn_crate.set_editor_property("ContainedItemDisplayName", unreal.Text("乌头碱毒液残渣"))
        dorn_crate.set_editor_property("bContainedItemStolen", True)
        dorn_crate.set_editor_property("ContainedItemOwnerID", unreal.Name("NPC_CaravanMasterDorn"))

    study_box = spawn_prop("Chest_AbbotStudyBox", "院长书房保险铁柜", "开启", unreal.CWInteractableType.CHEST, unreal.Vector(1265.0, 475.0, 0.0), -90.0)
    if study_box:
        study_box.set_editor_property("bIsLocked", True)
        study_box.set_editor_property("RequiredKeyID", unreal.Name("Item_StudyKey"))
        study_box.set_editor_property("ContainedItemID", unreal.Name("Item_CipherBox"))
        study_box.set_editor_property("ContainedItemDisplayName", unreal.Text("王室加密铁匣"))
        study_box.set_editor_property("bContainedItemStolen", True)
        study_box.set_editor_property("ContainedItemOwnerID", unreal.Name("NPC_AbbotCorvus"))

    # Doors and Vent strictly fitted into masonry partition openings!
    for gid, gdisp, gkey, ptype, gx, gy, gyaw, crouch in (
        ("Gate_BellTowerSecret", "钟楼暗道木门", "Item_BellTowerKey", unreal.CWInteractableType.WOOD_DOOR, 600.0, 160.0, 0.0, False),
        ("Gate_StudyDoor", "院长书房门", "Item_StudyKey", unreal.CWInteractableType.WOOD_DOOR, 1040.0, 510.0, 0.0, False),
        ("Gate_CellarVent", "地窖潜行铁栅", "Item_LockpickSet", unreal.CWInteractableType.VENT_HATCH, 1180.0, -440.0, 0.0, True),
        ("Gate_StableExit", "马厩后院木门", "Item_StableKey", unreal.CWInteractableType.WOOD_DOOR, 1380.0, 260.0, 0.0, False),
    ):
        g = spawn_prop(gid, gdisp, "开启", ptype, unreal.Vector(gx, gy, 0.0), gyaw)
        if g:
            g.set_editor_property("bIsLocked", True)
            g.set_editor_property("RequiredKeyID", unreal.Name(gkey))
            if crouch:
                g.set_editor_property("bRequireStealthCrouch", True)

    unreal.EditorLevelLibrary.save_current_level()
    print("[BakeMirehaven] Successfully baked architectural & grounded Step 2 /Game/Maps/L_MirehavenAbbey!")


if __name__ == "__main__":
    main()
