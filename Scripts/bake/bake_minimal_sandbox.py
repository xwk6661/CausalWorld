"""
TheCovertWeb · 数据驱动最小接入示例烘焙脚本

用途：
    生成一张"只有地面 + 出生点 + 灯光"的空关卡 /Game/World/Maps/L_MinimalSandbox。
    关卡内不放置任何 NPC / 道具 —— 这些全部由 Content/Data/SceneDefs/MinimalSandbox.json
    在运行时经 UCWSceneSetupSubsystem::SetupFromDefinition 装配。

调用：
    UnrealEditor-Cmd.exe <ProjectRoot>/TheCovertWeb.uproject -run=pythonscript
        -script="<ProjectRoot>/Scripts/bake/bake_minimal_sandbox.py" -unattended -nosplash

注意：
    本脚本 MUST NOT 携带 -nullrhi（材质/资产初始化需要 RHI）。
"""

import unreal

MAP_PATH = "/Game/World/Maps/L_MinimalSandbox"
FLOOR_TAG = "MinimalFloor"


def rot(pitch=0.0, yaw=0.0, roll=0.0):
    return unreal.Rotator(float(roll), float(pitch), float(yaw))


def log(msg):
    unreal.log(f"[MinimalBake] {msg}")


def clear_level():
    for actor in unreal.EditorLevelLibrary.get_all_level_actors():
        if isinstance(actor, (unreal.WorldSettings, unreal.Brush)):
            continue
        try:
            unreal.EditorLevelLibrary.destroy_actor(actor)
        except Exception as exc:  # noqa: BLE001
            unreal.log_warning(f"[MinimalBake] 清理 Actor 失败 {actor}: {exc}")


def spawn_floor():
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.StaticMeshActor, unreal.Vector(0.0, 0.0, -25.0), rot())
    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    comp = actor.static_mesh_component
    comp.set_editor_property("static_mesh", cube)
    comp.set_mobility(unreal.ComponentMobility.STATIC)
    actor.set_actor_scale3d(unreal.Vector(30.0, 30.0, 0.5))
    actor.set_actor_label("Minimal_Floor")
    actor.set_editor_property("tags", [FLOOR_TAG])
    log("地面已生成：60m x 60m，Tag=MinimalFloor")
    return actor


def spawn_lighting():
    unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.DirectionalLight, unreal.Vector(0.0, 0.0, 1200.0), rot(-45.0, -30.0, 0.0))
    unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.SkyLight, unreal.Vector(0.0, 0.0, 600.0), rot())
    unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.SkyAtmosphere, unreal.Vector(0.0, 0.0, 0.0), rot())
    unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.ExponentialHeightFog, unreal.Vector(0.0, 0.0, 100.0), rot())
    log("灯光 / 大气 / 雾已生成")


def spawn_player_start():
    start = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.PlayerStart, unreal.Vector(0.0, -900.0, 100.0), rot(0.0, 90.0, 0.0))
    start.set_actor_label("Minimal_PlayerStart")
    log("出生点已生成：(0, -900, 100)，朝向 +Y")
    return start


def main():
    if not unreal.EditorAssetLibrary.does_directory_exist("/Game/World/Maps"):
        unreal.EditorAssetLibrary.make_directory("/Game/World/Maps")

    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        log(f"载入已有关卡 {MAP_PATH}")
        unreal.EditorLevelLibrary.load_level(MAP_PATH)
        clear_level()
    else:
        log(f"新建关卡 {MAP_PATH}")
        unreal.EditorLevelLibrary.new_level(MAP_PATH)

    spawn_floor()
    spawn_lighting()
    spawn_player_start()

    unreal.EditorLevelLibrary.save_current_level()
    unreal.EditorAssetLibrary.save_asset(MAP_PATH)
    log("关卡已保存。NPC / 道具将在运行时由 MinimalSandbox.json 装配。")


main()
