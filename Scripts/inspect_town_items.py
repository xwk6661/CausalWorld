import unreal

def main():
    unreal.EditorLevelLibrary.load_level("/Game/World/Maps/L_Town")
    print("=== L_TOWN ITEMS AUDIT ===")
    for act in unreal.EditorLevelLibrary.get_all_level_actors():
        if isinstance(act, unreal.CWItemActor):
            loc = act.get_actor_location()
            iid = act.get_editor_property("ItemUniqueId")
            dname = act.get_editor_property("DisplayName")
            owner = act.get_editor_property("OriginalOwnerID")
            stolen = act.get_editor_property("bIsStolen")
            print(f"ITEM | Label={act.get_actor_label()} | Name={act.get_name()} | ID={iid} | Display={dname} | Owner={owner} | Stolen={stolen} | Loc=({loc.x:.0f}, {loc.y:.0f}, {loc.z:.0f})")
        elif isinstance(act, unreal.CWNPCCharacter):
            loc = act.get_actor_location()
            nid = act.get_editor_property("NPCID")
            print(f"NPC  | Label={act.get_actor_label()} | ID={nid} | Loc=({loc.x:.0f}, {loc.y:.0f}, {loc.z:.0f})")
        elif isinstance(act, unreal.CWInteractableActor):
            loc = act.get_actor_location()
            aid = act.get_editor_property("InteractableID")
            print(f"INT  | Label={act.get_actor_label()} | ID={aid} | Loc=({loc.x:.0f}, {loc.y:.0f}, {loc.z:.0f})")

if __name__ == "__main__":
    main()
