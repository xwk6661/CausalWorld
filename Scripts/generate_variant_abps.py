import unreal

editor_lib = unreal.EditorAssetLibrary

def create_variant_abp(dest_path, blend_space_path):
    print(f">>> Creating {dest_path} with {blend_space_path}...")
    src_path = "/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"
    
    # If it exists, load it; if not, duplicate from ABP_Unarmed
    if not editor_lib.does_asset_exist(dest_path):
        copied = editor_lib.duplicate_asset(src_path, dest_path)
        if not copied:
            print(f"Failed to duplicate {src_path} to {dest_path}")
            return False
        print(f"Duplicated {src_path} -> {dest_path}")
    
    abp = editor_lib.load_asset(dest_path)
    if not abp:
        print(f"Failed to load {dest_path}")
        return False
        
    bs_asset = editor_lib.load_asset(blend_space_path)
    if not bs_asset:
        print(f"Failed to load blend space {blend_space_path}")
        return False

    nodes = abp.get_nodes_of_class(unreal.AnimGraphNode_BlendSpacePlayer)
    if not nodes:
        print(f"No BlendSpacePlayer node found in {dest_path}")
        return False

    bs_node = nodes[0]
    node_struct = bs_node.get_editor_property("node")
    old_bs = node_struct.get_editor_property("blend_space")
    print(f"  Old BS: {old_bs}")
    
    node_struct.set_editor_property("blend_space", bs_asset)
    bs_node.set_editor_property("node", node_struct)
    
    saved = editor_lib.save_loaded_asset(abp)
    print(f"  Saved {dest_path}: {saved}")
    return saved

def main():
    create_variant_abp("/Game/Combat/Animations/Sword/ABP_Sword", "/Game/Combat/Animations/Sword/BS_Sword_Locomotion")
    create_variant_abp("/Game/Combat/Animations/GreatSword/ABP_GreatSword", "/Game/Combat/Animations/GreatSword/BS_GreatSword_Locomotion")
    create_variant_abp("/Game/Combat/Animations/Crouch/ABP_Crouch", "/Game/Combat/Animations/Crouch/BS_Crouch_Locomotion")

if __name__ == "__main__":
    main()
