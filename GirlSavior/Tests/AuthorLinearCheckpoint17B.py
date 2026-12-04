"""Verify linear checkpoint markers, or author them with GIRLSAVIOR_WRITE_LINEAR_CHECKPOINT17B=1.

Set GIRLSAVIOR_LINEAR_CHECKPOINT_MAP to limit the run to one map in MAPS.
"""

import json
import os

import unreal


MAPS = {
    "SupplyVault": ("WeaponSearch.Shotgun", ("Supply.Entry", "Supply.Storage", "Supply.Cache"), 4650.0),
    "AbandonedGuardroom": ("WeaponSearch.AssaultRifle", ("Guard.Entry", "Guard.Hall", "Guard.Armory"), 4650.0),
    "HuntStonebreaker": ("Hunt.Stonebreaker", tuple(f"Hunt.Stonebreaker.{room}" for room in (
        "Entry", "Approach", "Refuge", "Arena", "Exit")), 7650.0),
    "ExpeditionSettlementTrial": ("Playtest.ExpeditionSettlement", ("Supply.Entry", "Supply.Storage", "Supply.Cache"), 4650.0),
}
SETTLEMENT_TRIAL_DEFINITION = "/Game/Data/DataAssets/Expeditions/DA_Expedition_SettlementTrial"
CORRIDOR_X_CM = 0.0
MARKER_HEIGHT_CM = 95.0
ENTRY_DEPTH_CM = 360.0
TOLERANCE_CM = 0.1


def get(obj, name):
    return obj.get_editor_property(name)


def only_actor(actors, actor_class, map_name):
    found = [actor for actor in actors if isinstance(actor, actor_class)]
    assert len(found) == 1, f"{map_name}: expected one {actor_class.__name__}, got {len(found)}"
    return found[0]


def point(vector):
    return [round(vector.x, 3), round(vector.y, 3), round(vector.z, 3)]


def describe_transform(transform):
    rotation = unreal.MathLibrary.transform_rotation(transform, unreal.Rotator())
    return {"position": point(transform.translation), "yaw": round(rotation.yaw, 3)}


def contains(room, location):
    volume = get(room, "volume")
    local = unreal.MathLibrary.inverse_transform_location(volume.get_world_transform(), location)
    extent = volume.get_unscaled_box_extent()
    return all(abs(offset) < limit for offset, limit in zip(
        (local.x, local.y, local.z), (extent.x, extent.y, extent.z)))


def corridor_marker(y_cm, inward):
    return unreal.Transform(location=unreal.Vector(CORRIDOR_X_CM, y_cm, MARKER_HEIGHT_CM),
                            rotation=unreal.Rotator(yaw=90.0 * inward))


def same_transform(first, second):
    return first.is_near_equal(second, TOLERANCE_CM, 0.0001, 0.0001)


def inspect_settlement_trial_definition(map_path, mission_id, room_ids):
    definition = unreal.load_asset(SETTLEMENT_TRIAL_DEFINITION)
    assert definition is not None, f"Could not load {SETTLEMENT_TRIAL_DEFINITION}"
    assert str(get(definition, "mission_id")) == mission_id, "Settlement Trial mission changed"
    assert get(definition, "mode") == unreal.GirlSaviorExpeditionMode.COMBAT_CLEAR, "Settlement Trial mode changed"
    assert get(definition, "route_topology") == unreal.GirlSaviorExpeditionRouteTopology.LINEAR, "Settlement Trial topology changed"
    destination = get(definition, "destination_map")
    destination_path = destination.get_path_name() if isinstance(destination, unreal.Object) else str(destination)
    assert destination_path.split(".", 1)[0] == map_path, f"Settlement Trial destination changed: {destination_path}"
    room_rules = tuple((str(get(room, "room_id")), get(room, "rule")) for room in get(definition, "rooms"))
    rule = unreal.GirlSaviorExpeditionRoomRule
    assert room_rules == tuple(zip(room_ids, (rule.PASS_THROUGH, rule.DEFEAT_PLACED_ENEMIES, rule.PASS_THROUGH))), (
        f"Settlement Trial room order or rules changed: {room_rules}")
    unreal.log(f"GIRLSAVIOR_SETTLEMENT_TRIAL_DEFINITION {mission_id} {destination_path} {room_rules}")


def inspect_map(levels, actors, editor, map_name):
    path = f"/Game/Maps/TestMaps/{map_name}"
    assert levels.load_level(path), f"Could not load {path} without discarding changes"
    assert editor.get_editor_world().get_path_name().split(".", 1)[0] == path, path
    all_actors = actors.get_all_level_actors()
    route = only_actor(all_actors, unreal.GirlSaviorExpeditionRoute, map_name)
    player_start = only_actor(all_actors, unreal.PlayerStart, map_name)
    mission_id, room_ids, objective_y_cm = MAPS[map_name]
    assert str(get(route, "mission_id")) == mission_id, f"{map_name}: unexpected mission"
    if map_name == "ExpeditionSettlementTrial":
        inspect_settlement_trial_definition(path, mission_id, room_ids)

    room_actors = [actor for actor in all_actors if isinstance(actor, unreal.GirlSaviorCombatRoom)]
    rooms = {str(get(room, "room_id")): room for room in room_actors}
    assert len(room_actors) == len(room_ids) and rooms.keys() == set(room_ids), f"{map_name}: unexpected room roster"
    links_by_room = {}
    for index, room_id in enumerate(room_ids):
        room = rooms[room_id]
        links = list(get(room, "neighbors"))
        expected_neighbors = room_ids[max(0, index - 1):index] + room_ids[index + 1:index + 2]
        neighbors = [get(link, "room") for link in links]
        assert len(neighbors) == len(expected_neighbors) and all(rooms[key] in neighbors for key in expected_neighbors), (
            f"{map_name}: {room_id} has unexpected or duplicate neighbors")
        links_by_room[room_id] = {str(get(neighbor, "room_id")): link for neighbor, link in zip(neighbors, links)}

    endpoints = {}
    for index, (south_id, north_id) in enumerate(zip(room_ids, room_ids[1:])):
        south, north = rooms[south_id], rooms[north_id]
        south_center = get(south, "volume").get_world_location()
        north_center = get(north, "volume").get_world_location()
        assert (abs(south_center.x - CORRIDOR_X_CM) < TOLERANCE_CM
                and abs(north_center.x - CORRIDOR_X_CM) < TOLERANCE_CM
                and north_center.y - south_center.y > 2 * ENTRY_DEPTH_CM), (
            f"{map_name}: {south_id} and {north_id} are not on the audited corridor")
        midpoint_y_cm = (south_center.y + north_center.y) * 0.5
        door = get(links_by_room[south_id][north_id], "door")
        reciprocal_door = get(links_by_room[north_id][south_id], "door")
        assert door == reciprocal_door and bool(door) == (index == len(room_ids) - 2), (
            f"{map_name}: {south_id} and {north_id} have mismatched shared doors")
        if door:
            location = door.get_actor_location()
            assert abs(location.x - CORRIDOR_X_CM) < TOLERANCE_CM and abs(location.y - midpoint_y_cm) < TOLERANCE_CM, (
                f"{map_name}: {door.get_name()} is off the audited seam")

        connection_id = f"{south_id}.To.{north_id.rsplit('.', 1)[-1]}"
        for room_id, neighbor_id, inward in ((south_id, north_id, -1), (north_id, south_id, 1)):
            opening_id = f"{room_id}.From.{neighbor_id.rsplit('.', 1)[-1]}"
            marker = corridor_marker(midpoint_y_cm + inward * ENTRY_DEPTH_CM, inward)
            assert contains(rooms[room_id], marker.translation) and not contains(rooms[neighbor_id], marker.translation), (
                f"{map_name}: {opening_id} is outside its receiving side")
            endpoints[(room_id, neighbor_id)] = (opening_id, connection_id, marker)

    start = player_start.get_actor_transform()
    assert contains(rooms[room_ids[0]], start.translation), f"{map_name}: PlayerStart is outside the entry room"
    final_extraction = get(route, "final_extraction")
    assert final_extraction, f"{map_name}: missing final extraction"
    exit_location = final_extraction.get_actor_location()
    assert abs(exit_location.x - CORRIDOR_X_CM) < TOLERANCE_CM and exit_location.y > objective_y_cm, (
        f"{map_name}: final extraction is no longer ahead of the objective marker")
    objective = corridor_marker(objective_y_cm, 1)
    objective_room_id = room_ids[-2] if map_name == "HuntStonebreaker" else room_ids[-1]
    assert contains(rooms[objective_room_id], objective.translation), f"{map_name}: objective marker room mismatch"
    return route, rooms, endpoints, {"Start": start, "ObjectiveComplete": objective}


def process_map(levels, actors, editor, map_name, mode):
    route, rooms, endpoints, landmarks = inspect_map(levels, actors, editor, map_name)
    changed = False
    evidence = {"map": map_name, "mode": mode, "endpoints": [], "landmarks": {}, "enemy_ids": []}
    for room_id, room in rooms.items():
        links = list(get(room, "neighbors"))
        changed_links = False
        for index, link in enumerate(links):
            neighbor_id = str(get(get(link, "room"), "room_id"))
            opening_id, connection_id, marker = endpoints[(room_id, neighbor_id)]
            actual_opening = str(get(link, "checkpoint_opening_id"))
            actual_connection = str(get(link, "checkpoint_connection_id"))
            actual_marker = get(link, "checkpoint_entry_marker")
            matches = (actual_opening == opening_id and actual_connection == connection_id
                       and same_transform(actual_marker, marker))
            if mode == "verify":
                assert matches, f"{map_name}: incorrect saved endpoint {opening_id}"
                evidence["endpoints"].append({"room": room_id, "neighbor": neighbor_id, "opening": actual_opening,
                                              "connection": actual_connection, **describe_transform(actual_marker)})
            elif mode == "write" and not matches:
                updated = link.copy()
                updated.set_editor_property("checkpoint_opening_id", unreal.Name(opening_id))
                updated.set_editor_property("checkpoint_connection_id", unreal.Name(connection_id))
                updated.set_editor_property("checkpoint_entry_marker", marker)
                links[index] = updated
                changed_links = True
        if changed_links:
            room.set_editor_property("neighbors", links)
            changed = True

    stored_landmarks = dict(get(route, "checkpoint_landmarks").items())
    landmark_keys = {str(key): key for key in stored_landmarks}
    changed_landmarks = False
    for name, marker in landmarks.items():
        actual = stored_landmarks.get(landmark_keys.get(name))
        matches = actual is not None and same_transform(actual, marker)
        if mode == "verify":
            assert matches, f"{map_name}: incorrect saved landmark {name}"
            evidence["landmarks"][name] = describe_transform(actual)
        elif mode == "write" and not matches:
            stored_landmarks[landmark_keys.get(name, unreal.Name(name))] = marker
            changed_landmarks = True
    if changed_landmarks:
        route.set_editor_property("checkpoint_landmarks", stored_landmarks)
        changed = True

    encounter = only_actor(actors.get_all_level_actors(), unreal.GirlSaviorCombatEncounter, map_name)
    enemy_ids = set()
    for enemy in get(encounter, "placed_enemies"):
        owner_rooms = [room_id for room_id, room in rooms.items() if contains(room, enemy.get_actor_location())]
        assert len(owner_rooms) == 1, f"{map_name}: placed enemy is not in exactly one room"
        prefix = f"CheckpointEnemy.{owner_rooms[0]}."
        tags = list(get(enemy, "tags"))
        checkpoint_tags = [str(tag) for tag in tags if str(tag).startswith("CheckpointEnemy.")]
        assert len(checkpoint_tags) <= 1, f"{map_name}: enemy has multiple checkpoint IDs"
        source_id = checkpoint_tags[0] if checkpoint_tags else prefix + enemy.get_name()
        assert source_id.startswith(prefix) and source_id not in enemy_ids, f"{map_name}: invalid or duplicate {source_id}"
        enemy_ids.add(source_id)
        if mode == "verify":
            assert checkpoint_tags, f"{map_name}: missing saved enemy ID {source_id}"
            evidence["enemy_ids"].append(source_id)
        elif mode == "write" and not checkpoint_tags:
            enemy.set_editor_property("tags", tags + [unreal.Name(source_id)])
            changed = True
    if mode == "write" and changed:
        assert levels.save_current_level(), f"{map_name}: current level save failed"
    if mode != "preflight":
        evidence["saved"] = mode == "write" and changed
        unreal.log(f"GIRLSAVIOR_LINEAR_CHECKPOINT17B {json.dumps(evidence, sort_keys=True)}")


def main():
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    assert not levels.is_in_play_in_editor(), "End PIE before loading maps"
    write_flag = os.environ.get("GIRLSAVIOR_WRITE_LINEAR_CHECKPOINT17B", "0")
    assert write_flag in ("0", "1"), "GIRLSAVIOR_WRITE_LINEAR_CHECKPOINT17B must be 0 or 1"
    selected_map = os.environ.get("GIRLSAVIOR_LINEAR_CHECKPOINT_MAP")
    assert selected_map is None or selected_map in MAPS, f"Unknown linear checkpoint map: {selected_map}"
    map_names = (selected_map,) if selected_map else MAPS
    if write_flag == "1":
        for mode in ("preflight", "write"):
            for map_name in map_names:
                process_map(levels, actors, editor, map_name, mode)
    for map_name in map_names:
        process_map(levels, actors, editor, map_name, "verify")
    unreal.log("GIRLSAVIOR_LINEAR_CHECKPOINT17B_VERIFIED")


if __name__ == "__main__":
    main()
