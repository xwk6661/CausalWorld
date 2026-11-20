import unreal
import os

print("=== Starting Batch Mixamo Import and Retarget ===")

# Define source files and destinations
CANDIDATES = [
    # Category, Source FBX, Target YBot Dir, Target Manny Dir, Base Name
    ("Crouch", r"E:\llmUsage\Mixamo\data\animations\02-combat\Crouch_Idle_3.fbx", 
     "/Game/_ThirdParty/MixamoRetarget/Anims_YBot/Crouch", "/Game/Combat/Animations/Crouch", "Crouch_Idle_3"),
    ("Crouch", r"E:\llmUsage\Mixamo\data\animations\02-combat\Crouch_Walking.fbx", 
     "/Game/_ThirdParty/MixamoRetarget/Anims_YBot/Crouch", "/Game/Combat/Animations/Crouch", "Crouch_Walking"),
    ("Crouch", r"E:\llmUsage\Mixamo\data\animations\02-combat\Crouched_Walking_2.fbx", 
     "/Game/_ThirdParty/MixamoRetarget/Anims_YBot/Crouch", "/Game/Combat/Animations/Crouch", "Crouched_Walking_2"),
    ("Crouch", r"E:\llmUsage\Mixamo\data\animations\02-combat\Crouch_Walking_Backwards.fbx", 
     "/Game/_ThirdParty/MixamoRetarget/Anims_YBot/Crouch", "/Game/Combat/Animations/Crouch", "Crouch_Walking_Backwards"),
    ("Crouch", r"E:\llmUsage\Mixamo\data\animations\02-combat\Crouch_Walk_Strafe_Left.fbx", 
     "/Game/_ThirdParty/MixamoRetarget/Anims_YBot/Crouch", "/Game/Combat/Animations/Crouch", "Crouch_Walk_Strafe_Left"),
    ("Crouch", r"E:\llmUsage\Mixamo\data\animations\02-combat\Crouch_Walk_Strafe_Right.fbx", 
     "/Game/_ThirdParty/MixamoRetarget/Anims_YBot/Crouch", "/Game/Combat/Animations/Crouch", "Crouch_Walk_Strafe_Right"),
    ("Crouch", r"E:\llmUsage\Mixamo\data\animations\04-locomotion\Sneak_Walk.fbx", 
     "/Game/_ThirdParty/MixamoRetarget/Anims_YBot/Crouch", "/Game/Combat/Animations/Crouch", "Sneak_Walk"),
    ("Crouch", r"E:\llmUsage\Mixamo\data\animations\04-locomotion\Sneak_Walk_2.fbx", 
     "/Game/_ThirdParty/MixamoRetarget/Anims_YBot/Crouch", "/Game/Combat/Animations/Crouch", "Sneak_Walk_2"),
    
    # 1-Handed Sword
    ("Sword", r"E:\llmUsage\Mixamo\data\animations\02-combat\Sword_And_Shield_Walk.fbx", 
     "/Game/_ThirdParty/MixamoRetarget/Anims_YBot/Sword", "/Game/Combat/Animations/Sword", "Sword_And_Shield_Walk"),
    ("Sword", r"E:\llmUsage\Mixamo\data\animations\02-combat\Sword_And_Shield_Walk_2.fbx", 
     "/Game/_ThirdParty/MixamoRetarget/Anims_YBot/Sword", "/Game/Combat/Animations/Sword", "Sword_And_Shield_Walk_2"),
    ("Sword", r"E:\llmUsage\Mixamo\data\animations\02-combat\Sword_And_Shield_Run.fbx", 
     "/Game/_ThirdParty/MixamoRetarget/Anims_YBot/Sword", "/Game/Combat/Animations/Sword", "Sword_And_Shield_Run"),
    
    # 2-Handed GreatSword
    ("GreatSword", r"E:\llmUsage\Mixamo\data\animations\02-combat\Great_Sword_Walk.fbx", 
     "/Game/_ThirdParty/MixamoRetarget/Anims_YBot/GreatSword", "/Game/Combat/Animations/GreatSword", "Great_Sword_Walk"),
    ("GreatSword", r"E:\llmUsage\Mixamo\data\animations\02-combat\Great_Sword_Walk_2.fbx", 
     "/Game/_ThirdParty/MixamoRetarget/Anims_YBot/GreatSword", "/Game/Combat/Animations/GreatSword", "Great_Sword_Walk_2"),
    ("GreatSword", r"E:\llmUsage\Mixamo\data\animations\02-combat\Great_Sword_Run.fbx", 
     "/Game/_ThirdParty/MixamoRetarget/Anims_YBot/GreatSword", "/Game/Combat/Animations/GreatSword", "Great_Sword_Run"),
]

# 1. Load common assets
skeleton_ybot = unreal.load_asset("/Game/_ThirdParty/MixamoRetarget/Source_YBot/SK_YBot")
retargeter = unreal.load_asset("/Game/_ThirdParty/MixamoRetarget/Retargeters/IRT_YBotToManny")
source_mesh = unreal.load_asset("/Game/_ThirdParty/MixamoRetarget/Source_YBot/SKM_YBot")
target_mesh = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
asset_registry = unreal.AssetRegistryHelpers.get_asset_registry()

# Ensure destination folders exist
for cat, fbx, ybot_dir, manny_dir, name in CANDIDATES:
    if not unreal.EditorAssetLibrary.does_directory_exist(ybot_dir):
        unreal.EditorAssetLibrary.make_directory(ybot_dir)
    if not unreal.EditorAssetLibrary.does_directory_exist(manny_dir):
        unreal.EditorAssetLibrary.make_directory(manny_dir)

# 2. Import FBX files to YBot folder
tasks = []
for cat, fbx_file, ybot_dir, manny_dir, name in CANDIDATES:
    options = unreal.FbxImportUI()
    options.set_editor_property("automated_import_should_detect_type", False)
    options.set_editor_property("import_animations", True)
    options.set_editor_property("import_mesh", False)
    options.set_editor_property("import_materials", False)
    options.set_editor_property("import_textures", False)
    options.set_editor_property("skeleton", skeleton_ybot)
    options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", fbx_file)
    task.set_editor_property("destination_path", ybot_dir)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", options)
    tasks.append(task)

print(f"Importing {len(tasks)} FBX animations...")
asset_tools.import_asset_tasks(tasks)
print("FBX Import complete.")

# 3. Retarget each animation onto Manny
retargeted_assets = []
for cat, fbx_file, ybot_dir, manny_dir, name in CANDIDATES:
    source_asset_path = f"{ybot_dir}/{name}.{name}"
    source_asset_data = asset_registry.get_asset_by_object_path(source_asset_path)
    if not source_asset_data.is_valid():
        print(f"Warning: Source asset not found: {source_asset_path}")
        continue

    print(f"Retargeting {name}...")
    res = unreal.IKRetargetBatchOperation.duplicate_and_retarget(
        [source_asset_data],
        source_mesh,
        target_mesh,
        retargeter,
        search="",
        replace="",
        prefix="MM_",
        suffix="",
        include_referenced_assets=False
    )

    for r in res:
        created_pkg = str(r.package_name)
        created_name = str(r.asset_name)
        target_pkg = f"{manny_dir}/{created_name}"
        print(f"  Generated {created_pkg} -> Moving to {target_pkg}")
        
        # If created in /Game root, move to manny_dir
        if created_pkg != target_pkg:
            if unreal.EditorAssetLibrary.does_asset_exist(target_pkg):
                unreal.EditorAssetLibrary.delete_asset(target_pkg)
            unreal.EditorAssetLibrary.rename_asset(created_pkg, target_pkg)
        
        # Load and configure animation properties
        loaded_anim = unreal.load_asset(target_pkg)
        if loaded_anim:
            try:
                # Force root lock to ensure in-place locomotion feel
                loaded_anim.set_editor_property("force_root_lock", True)
                loaded_anim.set_editor_property("enable_root_motion", False)
            except Exception as e:
                print(f"  Note: root property set: {e}")
            unreal.EditorAssetLibrary.save_loaded_asset(loaded_anim)
            print(f"  Saved retargeted asset: {target_pkg}")
            retargeted_assets.append(target_pkg)

print(f"=== Successfully retargeted and saved {len(retargeted_assets)} animations! ===")

import os
os._exit(0)
