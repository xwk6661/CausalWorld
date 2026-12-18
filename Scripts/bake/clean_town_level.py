import unreal

def main():
    map_path = "/Game/World/Maps/L_Town"
    if not unreal.EditorAssetLibrary.does_asset_exist(map_path):
        print(f"Level {map_path} does not exist!")
        return

    unreal.EditorLevelLibrary.load_level(map_path)
    actors = unreal.EditorLevelLibrary.get_all_level_actors()
    destroyed_count = 0

    for a in actors:
        if isinstance(a, unreal.AIWorldNPCCharacter):
            name = a.get_name()
            label = a.get_actor_label()
            print(f"Removing duplicate/legacy NPC actor from level: {name} ({label})")
            unreal.EditorLevelLibrary.destroy_actor(a)
            destroyed_count += 1
        elif "NPC" in a.get_name() or "Guard" in a.get_name():
            # Check if it's a character
            if isinstance(a, unreal.Character):
                print(f"Removing character actor from level: {a.get_name()}")
                unreal.EditorLevelLibrary.destroy_actor(a)
                destroyed_count += 1

    unreal.EditorLevelLibrary.save_current_level()
    print(f"=== CLEANUP COMPLETED: Destroyed {destroyed_count} legacy NPC instances. Saved {map_path} successfully! ===")

if __name__ == "__main__":
    main()
