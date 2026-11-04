import unreal

def main():
    map_path = "/Game/Maps/L_Town"
    unreal.EditorLevelLibrary.load_level(map_path)
    actors = unreal.EditorLevelLibrary.get_all_level_actors()
    for a in actors:
        if isinstance(a, unreal.AIWorldNPCCharacter):
            print(f"=== NPC: {a.get_name()} ({a.get_actor_label()}) ===")
            print(f"Loc: {a.get_actor_location()}")
            print(f"NPCID: {a.get_editor_property('npcid')}")
            print(f"DisplayName: {a.get_editor_property('display_name')}")
            print(f"Dialogue: {a.get_editor_property('dialogue_script_relative_path')}")

if __name__ == "__main__":
    main()
