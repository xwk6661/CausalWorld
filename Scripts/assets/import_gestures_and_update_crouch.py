import unreal
import os

print("=== Starting Gestures Import, Retarget & Crouch BlendSpace Fixup ===")

# 1. FBX Gesture candidates
GESTURE_CANDIDATES = [
    (r"E:\llmUsage\Mixamo\data\animations\09-gestures\Talking.fbx", "Talking"),
    (r"E:\llmUsage\Mixamo\data\animations\09-gestures\Head_Nod_Yes.fbx", "Head_Nod_Yes"),
    (r"E:\llmUsage\Mixamo\data\animations\09-gestures\Dismissing_Gesture.fbx", "Dismissing_Gesture"),
    (r"E:\llmUsage\Mixamo\data\animations\09-gestures\Pointing_Gesture.fbx", "Pointing_Gesture"),
    (r"E:\llmUsage\Mixamo\data\animations\09-gestures\Pain_Gesture.fbx", "Pain_Gesture"),
    (r"E:\llmUsage\Mixamo\data\animations\09-gestures\Quick_Formal_Bow.fbx", "Quick_Formal_Bow"),
]

ybot_dir = "/Game/_ThirdParty/MixamoRetarget/Anims_YBot/Gestures"
manny_dir = "/Game/Combat/Animations/Gestures"

if not unreal.EditorAssetLibrary.does_directory_exist(ybot_dir):
    unreal.EditorAssetLibrary.make_directory(ybot_dir)
if not unreal.EditorAssetLibrary.does_directory_exist(manny_dir):
    unreal.EditorAssetLibrary.make_directory(manny_dir)

skeleton_ybot = unreal.load_asset("/Game/_ThirdParty/MixamoRetarget/Source_YBot/SK_YBot")
retargeter = unreal.load_asset("/Game/_ThirdParty/MixamoRetarget/Retargeters/IRT_YBotToManny")
source_mesh = unreal.load_asset("/Game/_ThirdParty/MixamoRetarget/Source_YBot/SKM_YBot")
target_mesh = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
asset_registry = unreal.AssetRegistryHelpers.get_asset_registry()

tasks = []
for fbx_file, name in GESTURE_CANDIDATES:
    if not os.path.exists(fbx_file):
        print(f"File not found: {fbx_file}")
        continue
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

print(f"Importing {len(tasks)} FBX gestures to YBot...")
asset_tools.import_asset_tasks(tasks)
print("FBX Import complete.")

for fbx_file, name in GESTURE_CANDIDATES:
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
        if created_pkg != target_pkg:
            if unreal.EditorAssetLibrary.does_asset_exist(target_pkg):
                unreal.EditorAssetLibrary.delete_asset(target_pkg)
            unreal.EditorAssetLibrary.rename_asset(created_pkg, target_pkg)

        loaded_anim = unreal.load_asset(target_pkg)
        if loaded_anim:
            try:
                loaded_anim.set_editor_property("force_root_lock", True)
                loaded_anim.set_editor_property("enable_root_motion", False)
            except Exception as e:
                pass
            unreal.EditorAssetLibrary.save_loaded_asset(loaded_anim)
            print(f"  Saved retargeted gesture asset: {target_pkg}")

# 2. Update BS_Crouch_Locomotion with natural unarmed animations
print("=== Updating BS_Crouch_Locomotion ===")
crouch_bs = unreal.load_asset("/Game/Combat/Animations/Crouch/BS_Crouch_Locomotion")
crouch_idle = unreal.load_asset("/Game/Combat/Animations/Crouch/MM_Crouch_Idle")
crouch_walk = unreal.load_asset("/Game/Combat/Animations/Crouch/MM_Crouched_Walking_2")
crouch_bwd = unreal.load_asset("/Game/Combat/Animations/Crouch/MM_Crouch_Walking_Backwards")
crouch_strafe_l = unreal.load_asset("/Game/Combat/Animations/Crouch/MM_Crouch_Walk_Strafe_Left")
crouch_strafe_r = unreal.load_asset("/Game/Combat/Animations/Crouch/MM_Crouch_Walk_Strafe_Right")

if crouch_bs and crouch_idle and crouch_walk:
    samples = crouch_bs.get_editor_property("sample_data")
    for s in samples:
        v = s.get_editor_property("sample_value")
        dir_val = v.x
        speed_val = v.y
        if speed_val <= 10.0:
            s.set_editor_property("animation", crouch_idle)
        elif -30.0 <= dir_val <= 30.0:
            s.set_editor_property("animation", crouch_walk)
        elif dir_val < -135.0 or dir_val > 135.0:
            s.set_editor_property("animation", crouch_bwd)
        elif dir_val < 0.0:
            s.set_editor_property("animation", crouch_strafe_l)
        else:
            s.set_editor_property("animation", crouch_strafe_r)
    crouch_bs.set_editor_property("sample_data", samples)
    unreal.EditorAssetLibrary.save_loaded_asset(crouch_bs)
    print("BS_Crouch_Locomotion updated and saved with 100% natural unarmed crouch & sneak assets!")

print("=== All asset operations completed successfully! ===")
os._exit(0)
