"""Clone or verify the initial fixed test expedition in Unreal Editor."""

import json
import os
from pathlib import Path
import traceback

import unreal


SOURCE_MAP = "/Game/Maps/TestMaps/RescueLiora"
SOURCE_MISSION = "/Game/Data/DataAssets/Expeditions/DA_Expedition_RescueLiora"
TEST_MAP = "/Game/DeveloperExpeditions/FixedTestExpedition"
TEST_MISSION = "/Game/DeveloperExpeditions/DA_Expedition_FixedTest"
TEST_ID = "Test.FixedExpedition"
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)


def only(actor_class):
    matches = [actor for actor in ACTORS.get_all_level_actors() if isinstance(actor, actor_class)]
    assert len(matches) == 1, (actor_class, [actor.get_actor_label() for actor in matches])
    return matches[0]


def inspect_route(map_path, expected_id):
    assert LEVELS.load_level(map_path), map_path
    route = only(unreal.GirlSaviorExpeditionRoute)
    encounter = only(unreal.GirlSaviorCombatEncounter)
    assert str(route.get_editor_property("mission_id")) == expected_id
    assert encounter.get_editor_property("expedition_route") == route

    def local_actor(actor):
        assert actor and actor.get_outer() == route.get_outer()
        return actor.get_actor_label()

    bindings = {}
    for property_name in ("early_extraction", "final_extraction", "rescue_portal"):
        bindings[property_name] = local_actor(route.get_editor_property(property_name))
    fixed_rescue = route.get_editor_property("fixed_rescue_route")
    layout = fixed_rescue.get_editor_property("layout")
    bindings["layout"] = local_actor(layout)
    final_gate = str(fixed_rescue.get_editor_property("final_gate_connection_id"))

    def opening(connection, side):
        side_ref = connection.get_editor_property(side)
        return (str(side_ref.get_editor_property("room_instance_id")), str(side_ref.get_editor_property("opening_id")))

    connections = {}
    for connection in layout.get_editor_property("connections"):
        connection_id = str(connection.get_editor_property("connection_id"))
        assert connection_id not in connections, connection_id
        connections[connection_id] = (
            opening(connection, "first"), opening(connection, "second"),
            str(connection.get_editor_property("insert_kind")),
            local_actor(connection.get_editor_property("insert_actor")))

    room_ids = sorted(str(room.get_editor_property("room_instance_id")) for room in layout.get_editor_property("rooms"))
    assert len(set(room_ids)) == len(room_ids) == len(connections) == 13
    assert final_gate in connections

    def asset_path(asset):
        return asset.get_path_name() if asset else None

    def vector(value):
        return (value.x, value.y, value.z)

    def slot_transform(transform):
        rotation = transform.get_editor_property("rotation")
        return (vector(transform.get_editor_property("translation")),
                (rotation.x, rotation.y, rotation.z, rotation.w),
                vector(transform.get_editor_property("scale3d")))

    def wave_room(room):
        entrances = room.get_editor_property("entrances")
        return (str(room.get_editor_property("room_id")),
                room.get_editor_property("allows_reinforcements"),
                asset_path(room.get_editor_property("profile")),
                [(str(entrance.get_editor_property("entrance_id")),
                  vector(entrance.get_editor_property("approach_direction")),
                  [slot_transform(slot) for slot in entrance.get_editor_property("slots")])
                 for entrance in entrances])

    waves = {
        "enabled": encounter.get_editor_property("waves_enabled"),
        "settings": asset_path(encounter.get_editor_property("wave_settings")),
        "active_rescue_profile": asset_path(route.get_editor_property("active_rescue_wave_profile")),
        "rooms": sorted(wave_room(room) for room in encounter.get_editor_property("rooms")),
        "enemy_classes": sorted((str(role), asset_path(enemy_class))
                                for role, enemy_class in encounter.get_editor_property("enemy_classes").items()),
        "placed_enemies": sorted(local_actor(enemy) for enemy in encounter.get_editor_property("placed_enemies")),
    }

    def describe(actor):
        location = actor.get_actor_location()
        rotation = actor.get_actor_rotation()
        scale = actor.get_actor_scale3d()
        return (actor.get_class().get_path_name(), actor.get_actor_label(),
                tuple(round(value, 3) for value in (location.x, location.y, location.z,
                                                    rotation.roll, rotation.pitch, rotation.yaw,
                                                    scale.x, scale.y, scale.z)))

    return {
        "actors": sorted(describe(actor) for actor in ACTORS.get_all_level_actors()
                         if actor.get_outer() == route.get_outer()),
        "room_ids": room_ids, "connections": connections, "final_gate": final_gate,
        "bindings": bindings, "waves": waves,
    }


def publish():
    assert not ASSETS.does_asset_exist(TEST_MAP) and not ASSETS.does_asset_exist(TEST_MISSION), (
        "Initial authoring requires unoccupied destinations. Use Verify for the existing clone.")
    assert LEVELS.new_level_from_template(TEST_MAP, SOURCE_MAP), TEST_MAP
    route = only(unreal.GirlSaviorExpeditionRoute)
    route.set_editor_property("mission_id", TEST_ID)
    assert LEVELS.save_current_level(), TEST_MAP
    assert LEVELS.load_level(SOURCE_MAP), SOURCE_MAP
    assert LEVELS.load_level(TEST_MAP), TEST_MAP
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    definition = ASSETS.duplicate_asset(SOURCE_MISSION, TEST_MISSION)
    assert definition, TEST_MISSION
    definition.set_editor_property("mission_id", TEST_ID)
    definition.set_editor_property("display_name", "Тестовая вылазка")
    definition.set_editor_property("description",
                                   "Авторский маршрут для проверок. Используются стартовое оружие и отдельный прогресс.")
    definition.set_editor_property("destination_map", world)
    assert ASSETS.save_loaded_asset(definition, only_if_is_dirty=False), TEST_MISSION


def run(_):
    unreal.unregister_slate_post_tick_callback(handle)
    mode = os.environ.get("GS_27_ASSET_MODE", "Verify")
    result = {"mode": mode, "map": TEST_MAP, "mission": TEST_MISSION}
    try:
        assert mode in ("Author", "Verify"), mode
        if mode == "Author":
            publish()
        assert ASSETS.does_asset_exist(TEST_MAP) and ASSETS.does_asset_exist(TEST_MISSION), "Missing test route packages"
        source = inspect_route(SOURCE_MAP, "Rescue.Liora")
        clone = inspect_route(TEST_MAP, TEST_ID)
        for field in source:
            assert source[field] == clone[field], field
        original = ASSETS.load_asset(SOURCE_MISSION)
        definition = ASSETS.load_asset(TEST_MISSION)
        assert definition and str(definition.get_editor_property("mission_id")) == TEST_ID
        assert definition.get_editor_property("destination_map").get_path_name().split(".")[0] == TEST_MAP
        for field in ("mode", "route_topology", "rescued_heroine_id", "rescue_charge_duration_seconds",
                      "combat_loot_profile"):
            assert original.get_editor_property(field) == definition.get_editor_property(field), field
        result.update(passed=True, matching_actors=len(clone["actors"]), room_ids=clone["room_ids"],
                      connections=clone["connections"], final_gate=clone["final_gate"],
                      bound_actors=clone["bindings"], waves=clone["waves"])
    except Exception:
        result.update(passed=False, error=traceback.format_exc())
        unreal.log_error(result["error"])
    output = Path(os.environ["GS_27_ASSET_REPORT"])
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(result, indent=2), encoding="utf-8")
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(run)
