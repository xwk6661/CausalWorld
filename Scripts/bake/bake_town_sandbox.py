import math
import unreal

def rot(pitch=0.0, yaw=0.0, roll=0.0):
    """Explicit helper because unreal.Rotator positional args are (roll, pitch, yaw), unlike C++ FRotator(pitch, yaw, roll)."""
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)

def ensure_prop_material(name, color, roughness=0.7, metallic=0.0):
    pkg_path = "/Game/World/Environments/Materials/Props"
    asset_path = f"{pkg_path}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
        return unreal.EditorAssetLibrary.load_asset(asset_path)

    base_mat = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/BasicShapeMaterial")
    if not base_mat:
        base_mat = unreal.EditorAssetLibrary.load_asset("/Game/World/Environments/Materials/M_FlatCol")
    if not base_mat:
        return None

    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    factory = unreal.MaterialInstanceConstantFactoryNew()
    mi = asset_tools.create_asset(name, pkg_path, unreal.MaterialInstanceConstant, factory)
    if mi:
        mi.set_editor_property("parent", base_mat)
        unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(mi, "Color", color)
        unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(mi, "BaseColor", color)
        unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mi, "Roughness", roughness)
        unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mi, "Metallic", metallic)
        unreal.EditorAssetLibrary.save_asset(asset_path, only_if_is_dirty=False)
    return mi

def snap_to_ground(world, pos, offset_z=1.0, trace_up=400.0, trace_down=800.0):
    start = unreal.Vector(pos.x, pos.y, pos.z + trace_up)
    end = unreal.Vector(pos.x, pos.y, pos.z - trace_down)
    hit = unreal.SystemLibrary.line_trace_single(
        world, start, end,
        unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,
        False, [], unreal.DrawDebugTrace.NONE, True
    )
    if hit:
        impact = hit.to_tuple()[4]
        return unreal.Vector(pos.x, pos.y, impact.z + offset_z)
    return pos

def main():
    map_path = "/Game/World/Maps/L_Town"
    unreal.EditorLevelLibrary.load_level(map_path)
    world = unreal.EditorLevelLibrary.get_editor_world()

    # 1. Resolve PlayerStart
    spawn_origin = unreal.Vector(0.0, -3200.0, 100.0)
    spawn_rot = rot(0.0, 0.0, 0.0)
    for act in unreal.EditorLevelLibrary.get_all_level_actors():
        if isinstance(act, unreal.PlayerStart):
            spawn_origin = act.get_actor_location()
            spawn_rot = act.get_actor_rotation()
            break

    forward = spawn_rot.get_forward_vector()
    if forward.is_nearly_zero():
        forward = unreal.Vector(1.0, 0.0, 0.0)
    right = spawn_rot.get_right_vector()

    # 2. Clean up previously baked NPCs, Interactables, CWThematicProps, and ALL legacy/duplicate CWItemActors
    removed_count = 0

    for act in list(unreal.EditorLevelLibrary.get_all_level_actors()):
        if not act:
            continue
        if isinstance(act, unreal.CWNPCCharacter) or isinstance(act, unreal.CWInteractableActor) or isinstance(act, unreal.CWItemActor):
            unreal.EditorLevelLibrary.destroy_actor(act)
            removed_count += 1
            continue
        if act.actor_has_tag("CWThematicProp"):
            unreal.EditorLevelLibrary.destroy_actor(act)
            removed_count += 1
            continue

    # Clean up non-floor whitebox prototype meshes & AIWorldNPCActor
    for act in list(unreal.EditorLevelLibrary.get_all_level_actors()):
        if not act or isinstance(act, unreal.Character) or isinstance(act, unreal.CWItemActor) or isinstance(act, unreal.CWInteractableActor) or isinstance(act, unreal.PlayerStart):
            continue
        if act.actor_has_tag("CWThematicProp"):
            continue
        name = act.get_name()
        if "AIWorldNPCActor" in name:
            unreal.EditorLevelLibrary.destroy_actor(act)
            removed_count += 1
            continue
        if isinstance(act, unreal.StaticMeshActor):
            smc = act.static_mesh_component
            sm = smc.static_mesh if smc else None
            if sm:
                sm_name = sm.get_name()
                if any(k in sm_name for k in ("Cube", "Cylinder", "1M_Cube", "BasicShape", "Cone", "Sphere")):
                    origin, extent = act.get_actor_bounds(False)
                    is_floor = (extent.z <= 40.0 and (extent.x >= 900.0 or extent.y >= 900.0) and origin.z <= 40.0)
                    if not is_floor:
                        unreal.EditorLevelLibrary.destroy_actor(act)
                        removed_count += 1
                        continue

    print(f"[BakeTown] Cleaned up {removed_count} old/prototype actors.")

    # 3. Spawn 6 Town NPCs (note: C++ FRotator(Pitch, Yaw, Roll) -> rot(pitch, yaw, roll))
    def spawn_npc(npc_id, display_name, role_tag, dialogue_path, loc, npc_rot, color, smart_id, label):
        grounded = snap_to_ground(world, loc, offset_z=98.0)
        npc = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.CWNPCCharacter, grounded, npc_rot)
        if not npc:
            return None
        npc.set_actor_label(label)
        npc.set_folder_path("2_NPCs")
        npc.set_editor_property("NPCID", unreal.Name(npc_id))
        npc.set_editor_property("DisplayName", unreal.Text(display_name))
        npc.set_editor_property("DialogueScriptRelativePath", dialogue_path)
        npc.set_avatar_color(color)
        stats = npc.get_editor_property("SpecialStats")
        if stats:
            stats.set_editor_property("RoleName", unreal.Name(role_tag))
        smart = npc.get_editor_property("SmartObject")
        if smart:
            smart.set_editor_property("SmartObjectID", unreal.Name(smart_id))
        return npc

    pos_greg = unreal.Vector(160.0, -1900.0, 98.0)
    spawn_npc("Guard_Greg", "北门哨卡守卫·格雷格", "Faction.Guard",
              "Narrative/Dialogues/NorthGateGuard.dialogue",
              pos_greg, rot(0.0, -90.0, 0.0),
              unreal.LinearColor(0.12, 0.28, 0.65, 1.0), "SmartObject_Guard_Greg", "NPC_Guard_Greg")

    pos_hans = unreal.Vector(-160.0, -1900.0, 98.0)
    spawn_npc("Guard_Hans", "北门哨卡守卫·汉斯", "Faction.Guard",
              "Narrative/Dialogues/NorthGateGuard_Hans.dialogue",
              pos_hans, rot(0.0, -90.0, 0.0),
              unreal.LinearColor(0.18, 0.42, 0.58, 1.0), "SmartObject_Guard_Hans", "NPC_Guard_Hans")

    pos_kunesh = spawn_origin - forward * 350.0 - right * 1450.0
    npc_kunesh = spawn_npc("NPC_Kunesh", "老赖木工·库尼什", "Faction.Civilian",
                           "Narrative/Dialogues/Kunesh.dialogue",
                           pos_kunesh, rot(0.0, spawn_rot.yaw + 75.0, 0.0),
                           unreal.LinearColor(0.55, 0.38, 0.22, 1.0), "SmartObject_Kunesh", "NPC_Kunesh")

    pos_alena = spawn_origin - forward * 1500.0 - right * 800.0
    spawn_npc("NPC_Alena", "杂货商·阿廖娜", "Faction.Merchant",
              "Narrative/Dialogues/Alena.dialogue",
              pos_alena, rot(0.0, spawn_rot.yaw - 45.0, 0.0),
              unreal.LinearColor(0.85, 0.55, 0.15, 1.0), "SmartObject_Alena", "NPC_Alena")

    pos_radim = spawn_origin - forward * 1650.0 + right * 850.0
    npc_radim = spawn_npc("NPC_Radim", "治安官·拉迪姆", "Faction.Guard",
                          "Narrative/Dialogues/BailiffRadim.dialogue",
                          pos_radim, rot(0.0, spawn_rot.yaw + 180.0, 0.0),
                          unreal.LinearColor(0.68, 0.12, 0.18, 1.0), "SmartObject_Radim", "NPC_Radim")
    if npc_radim:
        npc_radim.set_editor_property("BaseNegotiationDifficulty", 75)

    pos_fritz = unreal.Vector(860.0, -2440.0, 98.0)
    spawn_npc("NPC_Fritz", "黑市掮客·弗里茨", "Faction.Outlaw",
              "Narrative/Dialogues/Fritz.dialogue",
              pos_fritz, rot(0.0, -40.0, 0.0),
              unreal.LinearColor(0.32, 0.15, 0.45, 1.0), "SmartObject_Fritz", "NPC_Fritz")

    # 4. Spawn Meaningful Ground Items
    def spawn_item(item_id, display_name, owner_id, loc, item_rot, label):
        grounded = snap_to_ground(world, loc, offset_z=15.0)
        item = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.CWItemActor, grounded, item_rot)
        if item:
            item.set_actor_label(label)
            item.set_folder_path("3_Items")
            item.set_editor_property("ItemUniqueId", unreal.Name(item_id))
            item.set_editor_property("DisplayName", unreal.Text(display_name))
            item.set_editor_property("OriginalOwnerID", unreal.Name(owner_id))
            item.set_editor_property("bIsStolen", False)

    spawn_item("Item_Bronze_Dagger", "古铜短剑", "Player", unreal.Vector(960.0, -2530.0, 15.0), rot(0.0, -30.0, 0.0), "Item_BronzeDagger_古铜短剑")
    spawn_item("Item_Potion_Health", "烈性草药膏", "Player", pos_alena + forward * 50.0 + right * 60.0, rot(0.0, 15.0, 0.0), "Item_PotionHealth_烈性草药膏")
    spawn_item("Item_Ration", "干粮便当", "Player", pos_alena + forward * 50.0 - right * 60.0, rot(0.0, -20.0, 0.0), "Item_Ration_干粮便当")
    if npc_kunesh:
        k_loc = npc_kunesh.get_actor_location()
        spawn_item("Item_Woodcutter_Axe", "木工伐木斧", "Town", k_loc + forward * 50.0 + right * 100.0, rot(0.0, 45.0, 0.0), "Item_WoodcutterAxe_木工伐木斧")
        spawn_item("Clue_Secret_Ledger", "木工库尼什的隐秘欠据账本", "NPC_Kunesh", k_loc + forward * 60.0 + right * 50.0, rot(0.0, 0.0, 0.0), "Clue_SecretLedger_欠据账本")
    if npc_radim:
        spawn_item("Item_PassagePermit", "治安官公堂通行手谕", "NPC_Radim", npc_radim.get_actor_location() + forward * 70.0 - right * 40.0, rot(0.0, 0.0, 0.0), "Item_PassagePermit_通行手谕")

    # 5. Spawn M1 Interactables
    chest_pos = snap_to_ground(world, unreal.Vector(960.0, -2380.0, 15.0), offset_z=1.0)
    chest = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.CWInteractableActor, chest_pos, rot(0.0, -45.0, 0.0))
    if chest:
        chest.set_actor_label("Container_AlleyChest_暗巷宝箱")
        chest.set_folder_path("4_Interactables")
        chest.set_editor_property("InteractableID", unreal.Name("Container_AlleyChest"))
        chest.set_editor_property("DisplayName", unreal.Text("暗巷宝箱"))
        chest.set_editor_property("InteractVerb", unreal.Text("开启"))
        chest.set_interactable_type(unreal.CWInteractableType.CHEST)
        chest.set_editor_property("ContainedItemID", unreal.Name("Item_Silver_Candlestick"))
        chest.set_editor_property("ContainedItemDisplayName", unreal.Text("失窃的纯银烛台"))
        chest.set_editor_property("ContainedItemCount", 1)
        chest.set_editor_property("ContainedItemWeight", 3.5)
        chest.set_editor_property("bContainedItemStolen", True)

    notice_pos = snap_to_ground(world, unreal.Vector(230.0, -2150.0, 15.0), offset_z=1.0)
    notice = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.CWInteractableActor, notice_pos, rot(0.0, -70.0, 0.0))
    if notice:
        notice.set_actor_label("Interactable_NoticeBoard_北门戒严告示牌")
        notice.set_folder_path("4_Interactables")
        notice.set_editor_property("InteractableID", unreal.Name("Interactable_NoticeBoard"))
        notice.set_editor_property("DisplayName", unreal.Text("北门戒严告示牌"))
        notice.set_editor_property("InteractVerb", unreal.Text("阅读"))
        notice.set_interactable_type(unreal.CWInteractableType.NOTICE_BOARD)
        notice.set_editor_property("DocumentContent", unreal.Text("【北门防卫军戒严通告】\n近日领主官邸遭窃，重要证物【纯银烛台】下落不明。\n全城实施一级宵禁，北门无通行手谕严禁出入！\n——守卫队长 格雷格"))

    gate_pos = snap_to_ground(world, unreal.Vector(0.0, -1700.0, 15.0), offset_z=1.0)
    gate = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.CWInteractableActor, gate_pos, rot(0.0, 90.0, 0.0))
    if gate:
        gate.set_actor_label("Actor_NorthGate_北门防卫大门")
        gate.set_folder_path("4_Interactables")
        gate.set_editor_property("InteractableID", unreal.Name("Actor_NorthGate"))
        gate.set_editor_property("DisplayName", unreal.Text("北门防卫大门"))
        gate.set_editor_property("InteractVerb", unreal.Text("推开"))
        gate.set_interactable_type(unreal.CWInteractableType.GATE)
        gate.set_editor_property("bIsLocked", True)
        gate.set_editor_property("RequiredKeyID", unreal.Name("Item_GateKey"))

    # 6. Spawn Thematic Props with persistent MaterialInstanceConstants
    cube_mesh = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cube")
    cyl_mesh = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cylinder")

    mats = {
        "stone_dark": ensure_prop_material("MI_Prop_StoneDark", unreal.LinearColor(0.24, 0.24, 0.26, 1.0), 0.85, 0.0),
        "iron": ensure_prop_material("MI_Prop_Iron", unreal.LinearColor(0.14, 0.14, 0.16, 1.0), 0.40, 0.85),
        "ember": ensure_prop_material("MI_Prop_Ember", unreal.LinearColor(1.0, 0.42, 0.05, 1.0), 0.15, 0.0),
        "wood_dark": ensure_prop_material("MI_Prop_WoodDark", unreal.LinearColor(0.26, 0.16, 0.09, 1.0), 0.78, 0.0),
        "wood_mid": ensure_prop_material("MI_Prop_WoodMid", unreal.LinearColor(0.38, 0.26, 0.15, 1.0), 0.75, 0.0),
        "steel": ensure_prop_material("MI_Prop_Steel", unreal.LinearColor(0.75, 0.75, 0.80, 1.0), 0.30, 0.90),
        "cloth_red": ensure_prop_material("MI_Prop_ClothRed", unreal.LinearColor(0.72, 0.24, 0.18, 1.0), 0.90, 0.0),
        "stone_light": ensure_prop_material("MI_Prop_StoneLight", unreal.LinearColor(0.44, 0.44, 0.46, 1.0), 0.85, 0.0),
    }

    prop_counter = [0]

    def spawn_prop(loc, prop_rot, prop_type):
        base_loc = snap_to_ground(world, loc, offset_z=1.0)
        prop_counter[0] += 1
        idx = prop_counter[0]

        def add_part(mesh, rel_loc, rel_rot, scale, mat_key, part_idx):
            rad = math.radians(prop_rot.yaw)
            c = math.cos(rad)
            s = math.sin(rad)
            rx = rel_loc.x * c - rel_loc.y * s
            ry = rel_loc.x * s + rel_loc.y * c
            world_loc = unreal.Vector(base_loc.x + rx, base_loc.y + ry, base_loc.z + rel_loc.z)
            world_rot = unreal.MathLibrary.compose_rotators(rel_rot, prop_rot)
            sma = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.StaticMeshActor, world_loc, world_rot)
            if not sma:
                return
            sma.set_actor_label(f"Prop_{idx:02d}_{prop_type}_{part_idx}")
            sma.set_folder_path("5_Props")
            sma.tags.append(unreal.Name("CWThematicProp"))
            if prop_type == "Barricade":
                sma.tags.append(unreal.Name("NorthGateBarrier"))
            sma.set_actor_scale3d(scale)
            smc = sma.static_mesh_component
            if smc:
                smc.set_static_mesh(mesh)
                if mats.get(mat_key):
                    smc.set_material(0, mats[mat_key])

        if prop_type == "Brazier":
            add_part(cyl_mesh, unreal.Vector(0, 0, 25), rot(0, 0, 0), unreal.Vector(0.50, 0.50, 0.50), "stone_dark", 1)
            add_part(cyl_mesh, unreal.Vector(0, 0, 55), rot(0, 0, 0), unreal.Vector(0.65, 0.65, 0.15), "iron", 2)
            add_part(cyl_mesh, unreal.Vector(0, 0, 62), rot(0, 0, 0), unreal.Vector(0.56, 0.56, 0.08), "ember", 3)
        elif prop_type == "WeaponRack":
            add_part(cube_mesh, unreal.Vector(0, -60, 75), rot(0, 0, 0), unreal.Vector(0.15, 0.15, 1.50), "wood_dark", 1)
            add_part(cube_mesh, unreal.Vector(0, 60, 75), rot(0, 0, 0), unreal.Vector(0.15, 0.15, 1.50), "wood_dark", 2)
            add_part(cube_mesh, unreal.Vector(0, 0, 120), rot(0, 0, 0), unreal.Vector(0.12, 1.35, 0.12), "wood_dark", 3)
            add_part(cube_mesh, unreal.Vector(0, 0, 5), rot(0, 0, 0), unreal.Vector(0.40, 1.45, 0.10), "wood_dark", 4)
            for si, sy in enumerate((-30, 0, 30), start=5):
                add_part(cyl_mesh, unreal.Vector(4, sy, 90), rot(6, 0, 0), unreal.Vector(0.05, 0.05, 1.80), "wood_mid", si)
                add_part(cube_mesh, unreal.Vector(10, sy, 175), rot(45, 0, 0), unreal.Vector(0.08, 0.08, 0.25), "steel", si + 3)
        elif prop_type == "Barricade":
            add_part(cyl_mesh, unreal.Vector(0, 0, 45), rot(35, 0, 0), unreal.Vector(0.16, 0.16, 1.40), "wood_dark", 1)
            add_part(cyl_mesh, unreal.Vector(0, 0, 45), rot(-35, 0, 0), unreal.Vector(0.16, 0.16, 1.40), "wood_dark", 2)
            add_part(cyl_mesh, unreal.Vector(0, 0, 45), rot(0, 0, 90), unreal.Vector(0.14, 0.14, 1.90), "wood_dark", 3)
        elif prop_type == "WineBarrel":
            add_part(cyl_mesh, unreal.Vector(0, 0, 42), rot(0, 0, 0), unreal.Vector(0.55, 0.55, 0.84), "wood_dark", 1)
            add_part(cyl_mesh, unreal.Vector(0, 0, 62), rot(0, 0, 0), unreal.Vector(0.57, 0.57, 0.06), "iron", 2)
            add_part(cyl_mesh, unreal.Vector(0, 0, 22), rot(0, 0, 0), unreal.Vector(0.57, 0.57, 0.06), "iron", 3)
        elif prop_type == "WoodCrate":
            add_part(cube_mesh, unreal.Vector(0, 0, 32), rot(0, 0, 0), unreal.Vector(0.70, 0.70, 0.64), "wood_mid", 1)
            add_part(cube_mesh, unreal.Vector(0, 0, 32), rot(0, 0, 0), unreal.Vector(0.72, 0.72, 0.10), "iron", 2)
        elif prop_type == "AlleyTable":
            add_part(cube_mesh, unreal.Vector(0, 0, 42), rot(0, 0, 0), unreal.Vector(0.75, 1.50, 0.08), "wood_mid", 1)
            for li, (lx, ly) in enumerate(((-25, -55), (-25, 55), (25, -55), (25, 55)), start=2):
                add_part(cube_mesh, unreal.Vector(lx, ly, 20), rot(0, 0, 0), unreal.Vector(0.12, 0.12, 0.40), "wood_dark", li)
        elif prop_type == "MarketStall":
            add_part(cube_mesh, unreal.Vector(0, 0, 42), rot(0, 0, 0), unreal.Vector(0.90, 2.20, 0.84), "wood_mid", 1)
            add_part(cube_mesh, unreal.Vector(0, 0, 165), rot(8, 0, 0), unreal.Vector(1.15, 2.30, 0.08), "cloth_red", 2)
            add_part(cyl_mesh, unreal.Vector(-35, -95, 100), rot(0, 0, 0), unreal.Vector(0.08, 0.08, 1.25), "wood_dark", 3)
            add_part(cyl_mesh, unreal.Vector(-35, 95, 100), rot(0, 0, 0), unreal.Vector(0.08, 0.08, 1.25), "wood_dark", 4)
        elif prop_type == "ChoppingStump":
            add_part(cyl_mesh, unreal.Vector(0, 0, 28), rot(0, 0, 0), unreal.Vector(0.60, 0.60, 0.56), "wood_dark", 1)
            add_part(cyl_mesh, unreal.Vector(45, -25, 12), rot(0, 0, 90), unreal.Vector(0.16, 0.16, 0.80), "wood_mid", 2)
            add_part(cyl_mesh, unreal.Vector(45, 25, 12), rot(0, 0, 90), unreal.Vector(0.16, 0.16, 0.80), "wood_mid", 3)
            add_part(cyl_mesh, unreal.Vector(45, 0, 32), rot(0, 0, 90), unreal.Vector(0.16, 0.16, 0.80), "wood_mid", 4)
        elif prop_type == "StoneMilestone":
            add_part(cube_mesh, unreal.Vector(0, 0, 40), rot(0, 0, 0), unreal.Vector(0.35, 0.35, 0.80), "stone_light", 1)
            add_part(cube_mesh, unreal.Vector(0, 0, 85), rot(45, 0, 0), unreal.Vector(0.30, 0.30, 0.10), "stone_dark", 2)

    # North Gate Checkpoint Props
    spawn_prop(unreal.Vector(-220, -1950, 15), rot(0, 0, 0), "Brazier")
    spawn_prop(unreal.Vector(220, -1950, 15), rot(0, 0, 0), "Brazier")
    spawn_prop(unreal.Vector(240, -1880, 15), rot(0, -90, 0), "WeaponRack")
    spawn_prop(unreal.Vector(-280, -2050, 15), rot(0, 25, 0), "Barricade")
    spawn_prop(unreal.Vector(280, -2150, 15), rot(0, -30, 0), "Barricade")

    # Road Milestones
    spawn_prop(unreal.Vector(-380, -2400, 15), rot(0, 0, 0), "StoneMilestone")
    spawn_prop(unreal.Vector(380, -2400, 15), rot(0, 0, 0), "StoneMilestone")

    # East Alley Black Market
    spawn_prop(unreal.Vector(1040, -2340, 15), rot(0, 0, 0), "WineBarrel")
    spawn_prop(unreal.Vector(1010, -2300, 15), rot(0, 0, 0), "WineBarrel")
    spawn_prop(unreal.Vector(1080, -2320, 15), rot(0, 0, 0), "WineBarrel")
    spawn_prop(unreal.Vector(980, -2480, 15), rot(0, 15, 0), "WoodCrate")
    spawn_prop(unreal.Vector(960, -2520, 15), rot(0, -10, 0), "WoodCrate")
    spawn_prop(unreal.Vector(1020, -2500, 15), rot(0, 35, 0), "WoodCrate")
    spawn_prop(unreal.Vector(890, -2390, 15), rot(0, -45, 0), "AlleyTable")

    # Southwest Market (Alena)
    spawn_prop(pos_alena + forward * 50.0, rot(0, -45, 0), "MarketStall")
    spawn_prop(pos_alena - right * 120.0, rot(0, 0, 0), "WineBarrel")
    spawn_prop(pos_alena + right * 120.0, rot(0, 0, 0), "WoodCrate")
    spawn_prop(pos_alena + right * 180.0, rot(0, 25, 0), "WoodCrate")

    # Northwest Woodshed (Kunesh)
    spawn_prop(pos_kunesh + forward * 50.0 + right * 120.0, rot(0, 0, 0), "ChoppingStump")
    spawn_prop(pos_kunesh - forward * 80.0 + right * 140.0, rot(0, 0, 0), "WoodCrate")
    spawn_prop(pos_kunesh - forward * 130.0 + right * 110.0, rot(0, 0, 0), "WineBarrel")

    unreal.EditorLevelLibrary.save_current_level()
    print("[BakeTown] Successfully baked all M1 sandbox actors into /Game/World/Maps/L_Town and saved!")

if __name__ == "__main__":
    main()
