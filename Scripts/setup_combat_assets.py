import unreal

def create_attack_data(name, attack_type, anim_seq, base_damage, poise_damage, stamina_cost, speed=1.0, is_kick=False, custom_sockets=None, hyper_armor=False, hit_start=0.35, hit_dur=0.14):
    atk = unreal.CWAttackData()
    atk.set_editor_property('attack_name', name)
    atk.set_editor_property('attack_type', attack_type)
    atk.set_editor_property('anim_sequence', anim_seq)
    atk.set_editor_property('base_damage', base_damage)
    atk.set_editor_property('poise_damage', poise_damage)
    atk.set_editor_property('stamina_cost', stamina_cost)
    atk.set_editor_property('attack_speed_multiplier', speed)
    atk.set_editor_property('is_kick_attack', is_kick)
    atk.set_editor_property('has_hyper_armor', hyper_armor)
    atk.set_editor_property('hit_window_start_ratio', hit_start)
    atk.set_editor_property('hit_window_duration', hit_dur)
    if custom_sockets:
        atk.set_editor_property('custom_trace_sockets', custom_sockets)
    return atk

def main():
    editor_lib = unreal.EditorAssetLibrary
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

    print(">>> 1. Locking root motion for spin/jump attacks to eliminate off-capsule drifting and snapping back...")
    anims_to_lock = [
        "/Game/Combat/Animations/GreatSword/MM_Great_Sword_High_Spin_Attack",
        "/Game/Combat/Animations/GreatSword/MM_Great_Sword_Jump_Attack",
        "/Game/Combat/Animations/Sword/MM_Standing_Melee_Attack_360_High",
        "/Game/Combat/Animations/Sword/MM_Stable_Sword_Inward_Slash"
    ]
    for anim_path in anims_to_lock:
        seq = editor_lib.load_asset(anim_path)
        if seq:
            seq.set_editor_property('force_root_lock', True)
            editor_lib.save_loaded_asset(seq)
            print(f"  [RootLock] Enabled force_root_lock on {anim_path}")
        else:
            print(f"  [WARNING] Could not load {anim_path}")

    cylinder_mesh = editor_lib.load_asset("/Engine/BasicShapes/Cylinder")

    # --- 2. Update DA_MannyCombat ---
    print(">>> 2. Updating DA_MannyCombat...")
    manny_da = editor_lib.load_asset("/Game/Combat/Data/DA_MannyCombat")
    if manny_da:
        unarmed_block = editor_lib.load_asset("/Game/Combat/Animations/Unarmed/MM_Blocking_2")
        unarmed_idle = editor_lib.load_asset("/Game/Combat/Animations/Unarmed/MM_Fighting_Idle")
        manny_da.set_editor_property('block_anim_sequence', unarmed_block)
        manny_da.set_editor_property('idle_anim_sequence', unarmed_idle)
        manny_da.set_editor_property('parry_anim_sequence', unarmed_idle)
        editor_lib.save_loaded_asset(manny_da)
        print("  Updated DA_MannyCombat with valid MM_ assets.")

    # --- 3. Update DA_SwordCombat ---
    print(">>> 3. Updating DA_SwordCombat...")
    sword_path = "/Game/Combat/Data/DA_SwordCombat"
    sword_da = editor_lib.load_asset(sword_path)
    if sword_da:
        sword_da.set_editor_property('weapon_id', 'Weapon_StraightSword')
        sword_da.set_editor_property('grip_style', unreal.CWWeaponGripStyle.ONE_HANDED)
        sword_da.set_editor_property('display_name', unreal.Text("单手骑士直剑"))
        sword_da.set_editor_property('description', unreal.Text("标准的单手骑士配剑，斩击与突刺兼备，出招迅捷轻灵。"))
        sword_da.set_editor_property('weapon_mesh', cylinder_mesh)
        sword_da.set_editor_property('attach_socket_name', 'hand_r')
        sword_da.set_editor_property('relative_scale', unreal.Vector(0.06, 0.06, 0.90))
        sword_da.set_editor_property('relative_location', unreal.Vector(0.0, 0.0, 45.0))
        sword_da.set_editor_property('relative_rotation', unreal.Rotator(0.0, 0.0, 0.0))
        sword_da.set_editor_property('block_damage_reduction', 0.70)
        sword_da.set_editor_property('block_stamina_cost_multiplier', 1.0)

        s_block = editor_lib.load_asset("/Game/Combat/Animations/Sword/MM_Sword_And_Shield_Block")
        s_idle = editor_lib.load_asset("/Game/Combat/Animations/Sword/MM_Sword_And_Shield_Idle_4")
        s_parry = editor_lib.load_asset("/Game/Combat/Animations/Sword/MM_Standing_Melee_Attack_Backhand")
        sword_da.set_editor_property('block_anim_sequence', s_block)
        sword_da.set_editor_property('idle_anim_sequence', s_idle)
        sword_da.set_editor_property('parry_anim_sequence', s_parry)

        sw_atk1 = editor_lib.load_asset("/Game/Combat/Animations/Sword/MM_Standing_Melee_Attack_Downward")
        sw_atk2 = editor_lib.load_asset("/Game/Combat/Animations/Sword/MM_Standing_Melee_Attack_Horizontal")
        sw_atk3 = editor_lib.load_asset("/Game/Combat/Animations/Sword/MM_Standing_Melee_Attack_Backhand")
        
        combos = [
            create_attack_data("Sword_Light_01", unreal.CWAttackType.LIGHT1, sw_atk1, 35.0, 40.0, 18.0, 1.15, hit_start=0.28, hit_dur=0.14),
            create_attack_data("Sword_Light_02", unreal.CWAttackType.LIGHT2, sw_atk2, 40.0, 45.0, 20.0, 1.15, hit_start=0.30, hit_dur=0.14),
            create_attack_data("Sword_Light_03", unreal.CWAttackType.LIGHT3, sw_atk3, 55.0, 65.0, 28.0, 1.10, hit_start=0.32, hit_dur=0.16)
        ]
        sword_da.set_editor_property('light_attack_combo', combos)

        sw_heavy = editor_lib.load_asset("/Game/Combat/Animations/Sword/MM_Stable_Sword_Inward_Slash")
        heavy_atk = create_attack_data("Sword_Heavy", unreal.CWAttackType.HEAVY_CHARGED, sw_heavy, 75.0, 95.0, 32.0, 1.05, hyper_armor=True, hit_start=0.40, hit_dur=0.18)
        sword_da.set_editor_property('heavy_attack', heavy_atk)

        sw_art = editor_lib.load_asset("/Game/Combat/Animations/Sword/MM_Standing_Melee_Attack_360_High")
        art_atk = create_attack_data("Sword_Art_SpinSlash", unreal.CWAttackType.WEAPON_ART, sw_art, 90.0, 110.0, 35.0, 1.15, hyper_armor=True, hit_start=0.35, hit_dur=0.22)
        sword_da.set_editor_property('weapon_art', art_atk)

        editor_lib.save_loaded_asset(sword_da)
        print("  Updated DA_SwordCombat with valid MM_ sequences & HitWindow timings.")

    # --- 4. Update DA_GreatSwordCombat ---
    print(">>> 4. Updating DA_GreatSwordCombat...")
    gs_path = "/Game/Combat/Data/DA_GreatSwordCombat"
    gs_da = editor_lib.load_asset(gs_path)
    if gs_da:
        gs_da.set_editor_property('weapon_id', 'Weapon_GreatSword')
        gs_da.set_editor_property('grip_style', unreal.CWWeaponGripStyle.TWO_HANDED)
        gs_da.set_editor_property('display_name', unreal.Text("双手巨剑"))
        gs_da.set_editor_property('description', unreal.Text("厚重霸道的双手重型巨剑，挥砍大开大合，破防削韧极强。"))
        gs_da.set_editor_property('weapon_mesh', cylinder_mesh)
        gs_da.set_editor_property('attach_socket_name', 'hand_r')
        gs_da.set_editor_property('relative_scale', unreal.Vector(0.10, 0.10, 1.40))
        gs_da.set_editor_property('relative_location', unreal.Vector(0.0, 0.0, 65.0))
        gs_da.set_editor_property('relative_rotation', unreal.Rotator(0.0, 0.0, 0.0))
        gs_da.set_editor_property('two_handed_poise_damage_multiplier', 1.40)
        gs_da.set_editor_property('two_handed_poise_defense_multiplier', 0.65)
        gs_da.set_editor_property('block_damage_reduction', 0.85)
        gs_da.set_editor_property('block_stamina_cost_multiplier', 0.70)

        gs_block = editor_lib.load_asset("/Game/Combat/Animations/GreatSword/MM_Great_Sword_Blocking")
        gs_idle = editor_lib.load_asset("/Game/Combat/Animations/GreatSword/MM_Great_Sword_Idle")
        gs_parry = editor_lib.load_asset("/Game/Combat/Animations/GreatSword/MM_Great_Sword_Slash")
        gs_da.set_editor_property('block_anim_sequence', gs_block)
        gs_da.set_editor_property('idle_anim_sequence', gs_idle)
        gs_da.set_editor_property('parry_anim_sequence', gs_parry)

        gs_atk1 = editor_lib.load_asset("/Game/Combat/Animations/GreatSword/MM_Great_Sword_Slash")
        gs_atk2 = editor_lib.load_asset("/Game/Combat/Animations/GreatSword/MM_Great_Sword_Slash_2")
        gs_atk3 = editor_lib.load_asset("/Game/Combat/Animations/GreatSword/MM_Great_Sword_Slash_3")

        combos_gs = [
            create_attack_data("GS_Slash_01", unreal.CWAttackType.LIGHT1, gs_atk1, 45.0, 60.0, 24.0, 1.05, hit_start=0.36, hit_dur=0.18),
            create_attack_data("GS_Slash_02", unreal.CWAttackType.LIGHT2, gs_atk2, 55.0, 70.0, 26.0, 1.05, hit_start=0.38, hit_dur=0.18),
            create_attack_data("GS_Slash_03", unreal.CWAttackType.LIGHT3, gs_atk3, 75.0, 95.0, 35.0, 1.00, hit_start=0.40, hit_dur=0.20)
        ]
        gs_da.set_editor_property('light_attack_combo', combos_gs)

        gs_heavy = editor_lib.load_asset("/Game/Combat/Animations/GreatSword/MM_Great_Sword_Jump_Attack")
        heavy_gs = create_attack_data("GS_Heavy_Jump", unreal.CWAttackType.HEAVY_CHARGED, gs_heavy, 90.0, 120.0, 40.0, 1.05, hyper_armor=True, hit_start=0.44, hit_dur=0.20)
        gs_da.set_editor_property('heavy_attack', heavy_gs)

        gs_art = editor_lib.load_asset("/Game/Combat/Animations/GreatSword/MM_Great_Sword_High_Spin_Attack")
        art_gs = create_attack_data("GS_Art_SpinAttack", unreal.CWAttackType.WEAPON_ART, gs_art, 110.0, 140.0, 45.0, 1.10, hyper_armor=True, hit_start=0.32, hit_dur=0.35)
        gs_da.set_editor_property('weapon_art', art_gs)

        editor_lib.save_loaded_asset(gs_da)
        print("  Updated DA_GreatSwordCombat with valid MM_ sequences & HitWindow timings.")

    # --- 5. Update DA_AxeCombat ---
    print(">>> 5. Updating DA_AxeCombat...")
    axe_path = "/Game/Combat/Data/DA_AxeCombat"
    axe_da = editor_lib.load_asset(axe_path)
    if axe_da:
        axe_idle = editor_lib.load_asset("/Game/Combat/Animations/GreatSword/MM_2hand_Idle")
        axe_block = editor_lib.load_asset("/Game/Combat/Animations/GreatSword/MM_Great_Sword_Blocking")
        axe_da.set_editor_property('idle_anim_sequence', axe_idle)
        axe_da.set_editor_property('block_anim_sequence', axe_block)
        editor_lib.save_loaded_asset(axe_da)
        print("  Updated DA_AxeCombat successfully.")

    print(">>> All combat Data Assets and Root Lock configurations successfully updated!")

if __name__ == '__main__':
    main()
