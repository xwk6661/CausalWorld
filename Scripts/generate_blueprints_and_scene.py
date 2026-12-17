import unreal

def log(msg):
    print(f"[BlueprintGen] {msg}")

def create_blueprint_asset(parent_class, dest_path, asset_name):
    full_path = f"{dest_path}/{asset_name}"
    if unreal.EditorAssetLibrary.does_asset_exist(full_path):
        log(f"Blueprint already exists: {full_path}")
        return unreal.EditorAssetLibrary.load_asset(full_path)
    
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent_class)
    
    bp_asset = asset_tools.create_asset(asset_name, dest_path, unreal.Blueprint, factory)
    unreal.EditorAssetLibrary.save_asset(full_path)
    log(f"Successfully created Blueprint: {full_path}")
    return bp_asset

def main():
    log("Starting Blueprint generation...")
    
    dest_path = "/Game/Gameplay"
    if not unreal.EditorAssetLibrary.does_directory_exist(dest_path):
        unreal.EditorAssetLibrary.make_directory(dest_path)
        
    # 1. Create Core Gameplay Blueprints
    bp_char = create_blueprint_asset(unreal.AIWorldCharacter, dest_path, "BP_AIWorldCharacter")
    bp_guard = create_blueprint_asset(unreal.AIWorldNPCCharacter, dest_path, "BP_AIWorldNPC_Guard")
    bp_dagger = create_blueprint_asset(unreal.AIWorldItemActor, dest_path, "BP_AIWorldItem_Dagger")
    bp_ration = create_blueprint_asset(unreal.AIWorldItemActor, dest_path, "BP_AIWorldItem_Ration")
    bp_gamemode = create_blueprint_asset(unreal.AIWorldGameModeBase, dest_path, "BP_AIWorldGameMode")
    bp_hud = create_blueprint_asset(unreal.AIWorldHUD, dest_path, "BP_AIWorldHUD")
    
    # 2. Configure BP_AIWorldGameMode defaults if possible
    if bp_gamemode:
        try:
            gen_class = bp_gamemode.generated_class()
            cdo = unreal.get_default_object(gen_class)
            if cdo:
                if bp_char:
                    cdo.set_editor_property("default_pawn_class", bp_char.generated_class())
                if bp_hud:
                    cdo.set_editor_property("hud_class", bp_hud.generated_class())
            unreal.EditorAssetLibrary.save_asset(f"{dest_path}/BP_AIWorldGameMode")
        except Exception as e:
            log(f"Warning setting game mode defaults: {e}")
        
    # 3. Open Level L_Town and place instances
    map_path = "/Game/World/Maps/L_Town"
    if unreal.EditorAssetLibrary.does_asset_exist(map_path):
        unreal.EditorLevelLibrary.load_level(map_path)
        
        # Check if guard already placed
        actors = unreal.EditorLevelLibrary.get_all_level_actors()
        has_guard = False
        has_items = False
        for a in actors:
            if isinstance(a, unreal.AIWorldNPCCharacter):
                has_guard = True
            elif isinstance(a, unreal.AIWorldItemActor):
                has_items = True
                
        # Resolve PlayerStart or origin
        player_start_loc = unreal.Vector(0.0, 0.0, 100.0)
        for a in actors:
            if isinstance(a, unreal.PlayerStart):
                player_start_loc = a.get_actor_location()
                break
                
        # Spawn BP_AIWorldNPC_Guard at North Gate checkpoint
        if not has_guard and bp_guard:
            guard_class = bp_guard.generated_class()
            guard_loc = player_start_loc + unreal.Vector(350.0, 0.0, 0.0)
            guard_rot = unreal.Rotator(0.0, 180.0, 0.0)
            guard_actor = unreal.EditorLevelLibrary.spawn_actor_from_class(guard_class, guard_loc, guard_rot)
            if guard_actor:
                guard_actor.set_actor_label("BP_AIWorldNPC_Guard_NorthGate")
                log(f"Spawned Guard in level: {guard_actor.get_actor_label()} at {guard_loc}")
                
        # Spawn Dagger item in front of player
        if not has_items and bp_dagger:
            dagger_class = bp_dagger.generated_class()
            dagger_loc = player_start_loc + unreal.Vector(180.0, 0.0, 0.0)
            dagger_actor = unreal.EditorLevelLibrary.spawn_actor_from_class(dagger_class, dagger_loc, unreal.Rotator(0.0, 0.0, 0.0))
            if dagger_actor:
                dagger_actor.set_actor_label("BP_Item_Bronze_Dagger")
                dagger_actor.set_editor_property("item_unique_id", "Item_Bronze_Dagger")
                dagger_actor.set_editor_property("display_name", unreal.Text("古铜短剑"))
                log(f"Spawned Item in level: {dagger_actor.get_actor_label()} at {dagger_loc}")
                
        # Save level
        unreal.EditorLevelLibrary.save_current_level()
        log("Successfully saved L_Town with placed instances!")

if __name__ == "__main__":
    main()
