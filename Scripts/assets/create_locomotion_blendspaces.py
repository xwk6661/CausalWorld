import unreal

source_bs = unreal.load_asset("/Game/Characters/Mannequins/Anims/Unarmed/BS_Idle_Walk_Run")
print("Loaded base blendspace:", source_bs)

def create_locomotion_bs(target_path, idle_anim_path, walk_anim_path, run_anim_path, walk2_anim_path=None):
    if unreal.EditorAssetLibrary.does_asset_exist(target_path):
        unreal.EditorAssetLibrary.delete_asset(target_path)
    
    # Duplicate base BS
    dup_bs = unreal.EditorAssetLibrary.duplicate_asset(
        "/Game/Characters/Mannequins/Anims/Unarmed/BS_Idle_Walk_Run",
        target_path
    )
    if not dup_bs:
        print(f"Failed to duplicate to {target_path}")
        return
    
    idle_anim = unreal.load_asset(idle_anim_path)
    walk_anim = unreal.load_asset(walk_anim_path)
    run_anim = unreal.load_asset(run_anim_path)
    walk2_anim = unreal.load_asset(walk2_anim_path) if walk2_anim_path else walk_anim
    
    samples = dup_bs.get_editor_property("sample_data")
    for s in samples:
        val = s.get_editor_property("sample_value")
        speed = val.y
        if speed <= 1.0:
            s.set_editor_property("animation", idle_anim)
        elif speed <= 350.0:
            # Walk speed range
            s.set_editor_property("animation", walk_anim)
        else:
            # Run / Jog speed range
            s.set_editor_property("animation", run_anim)
            
    dup_bs.set_editor_property("sample_data", samples)
    unreal.EditorAssetLibrary.save_loaded_asset(dup_bs)
    print(f"Created and saved BlendSpace: {target_path}")

# 1. Sword BlendSpace
create_locomotion_bs(
    "/Game/Combat/Animations/Sword/BS_Sword_Locomotion",
    "/Game/Combat/Animations/Sword/MM_Sword_And_Shield_Idle_4",
    "/Game/Combat/Animations/Sword/MM_Sword_And_Shield_Walk",
    "/Game/Combat/Animations/Sword/MM_Sword_And_Shield_Run",
    "/Game/Combat/Animations/Sword/MM_Sword_And_Shield_Walk_2"
)

# 2. GreatSword BlendSpace
create_locomotion_bs(
    "/Game/Combat/Animations/GreatSword/BS_GreatSword_Locomotion",
    "/Game/Combat/Animations/GreatSword/MM_Great_Sword_Idle",
    "/Game/Combat/Animations/GreatSword/MM_Great_Sword_Walk",
    "/Game/Combat/Animations/GreatSword/MM_Great_Sword_Run",
    "/Game/Combat/Animations/GreatSword/MM_Great_Sword_Walk_2"
)

# 3. Crouch BlendSpace
if unreal.EditorAssetLibrary.does_asset_exist("/Game/Combat/Animations/Crouch/BS_Crouch_Locomotion"):
    unreal.EditorAssetLibrary.delete_asset("/Game/Combat/Animations/Crouch/BS_Crouch_Locomotion")

crouch_bs = unreal.EditorAssetLibrary.duplicate_asset(
    "/Game/Characters/Mannequins/Anims/Unarmed/BS_Idle_Walk_Run",
    "/Game/Combat/Animations/Crouch/BS_Crouch_Locomotion"
)

crouch_idle = unreal.load_asset("/Game/Combat/Animations/Crouch/MM_Crouch_Idle_3")
crouch_walk = unreal.load_asset("/Game/Combat/Animations/Crouch/MM_Crouch_Walking")
crouch_bwd = unreal.load_asset("/Game/Combat/Animations/Crouch/MM_Crouch_Walking_Backwards")
crouch_left = unreal.load_asset("/Game/Combat/Animations/Crouch/MM_Crouch_Walk_Strafe_Left")
crouch_right = unreal.load_asset("/Game/Combat/Animations/Crouch/MM_Crouch_Walk_Strafe_Right")
sneak_walk = unreal.load_asset("/Game/Combat/Animations/Crouch/MM_Sneak_Walk")

samples = crouch_bs.get_editor_property("sample_data")
for s in samples:
    val = s.get_editor_property("sample_value")
    direction = val.x
    speed = val.y
    if speed <= 1.0:
        s.set_editor_property("animation", crouch_idle)
    elif speed <= 350.0:
        # Directional mapping for crouch walk
        if -45.0 <= direction <= 45.0:
            s.set_editor_property("animation", crouch_walk)
        elif direction > 45.0 and direction <= 135.0:
            s.set_editor_property("animation", crouch_right)
        elif direction < -45.0 and direction >= -135.0:
            s.set_editor_property("animation", crouch_left)
        else:
            s.set_editor_property("animation", crouch_bwd)
    else:
        # Sneak walk faster tier
        s.set_editor_property("animation", sneak_walk)

crouch_bs.set_editor_property("sample_data", samples)
unreal.EditorAssetLibrary.save_loaded_asset(crouch_bs)
print("Created and saved Crouch BlendSpace: /Game/Combat/Animations/Crouch/BS_Crouch_Locomotion")
