"""Reopen the saved puzzle witnesses and verify their collision, routes and catalogs."""

import time
import traceback

import unreal


MAPS = "/Game/Maps/TestMaps"
DATA = "/Game/Data/DataAssets/Expeditions"
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
NAV = unreal.NavigationSystemV1
V = unreal.Vector


def load_map(name):
    assert LEVELS.load_level(f"{MAPS}/{name}", unreal.LevelEditorUnsavedChangesPolicy.DISCARD)
    return EDITOR.get_editor_world()


def one(cls):
    found = [actor for actor in ACTORS.get_all_level_actors() if isinstance(actor, cls)]
    assert len(found) == 1, (cls, len(found))
    return found[0]


def find_gate(layout, connection_id):
    row = next(link for link in layout.connections if link.connection_id == connection_id)
    assert row.insert_kind == unreal.GirlSaviorRoomInsert.GATE
    gate = row.insert_actor
    assert isinstance(gate, unreal.GirlSaviorCombatDoor) and not gate.is_open()
    return gate


def same_room(actor, room):
    local = unreal.MathLibrary.inverse_transform_location(room.get_actor_transform(), actor.get_actor_location())
    extent = room.volume.get_unscaled_box_extent()
    return abs(local.x) <= extent.x and abs(local.y) <= extent.y and abs(local.z) <= extent.z


def can_walk(world, start, end):
    extent = V(55, 55, 150)
    start = NAV.project_point_to_navigation(world, start, None, None, extent)
    end = NAV.project_point_to_navigation(world, end, None, None, extent)
    if start is None or end is None:
        return False
    path = NAV.find_path_to_location_synchronously(world, start, end)
    return bool(path and path.is_valid() and not path.is_partial())


def await_routes(world, pairs):
    deadline = time.monotonic() + 40
    next_build = time.monotonic() + 3
    while time.monotonic() < deadline:
        if not NAV.is_navigation_being_built_or_locked(world):
            if all(can_walk(world, start, end) == expected for start, end, expected in pairs):
                return
        if time.monotonic() >= next_build:
            unreal.SystemLibrary.execute_console_command(world, "BUILDPATHS")
            next_build = time.monotonic() + 5
        yield
    raise AssertionError(f"Navigation disagreement: {[(a, b, expected) for a, b, expected in pairs if can_walk(world, a, b) != expected]}")


def manifest_rooms():
    layout = one(unreal.GirlSaviorRoomConnectionLayout)
    assert not list(layout.get_layout_validation_errors())
    rooms = {str(module.room_instance_id): module.combat_room for module in layout.rooms}
    assert len(rooms) == len(layout.rooms) == len(layout.connections) == 14
    return layout, rooms


def no_local_waves(room):
    assert not room.allows_reinforcements and not room.profile and not room.entrances


def run():
    world = load_map("RescueLioraPuzzleGate")
    layout, rooms = manifest_rooms()
    route = one(unreal.GirlSaviorExpeditionRoute)
    bindings = route.get_editor_property("fixed_rescue_route")
    puzzle_gate_id = bindings.get_editor_property("puzzle_gate_connection_id")
    gate = find_gate(layout, puzzle_gate_id)
    final_gate = find_gate(layout, bindings.get_editor_property("final_gate_connection_id"))
    puzzle = route.get_editor_property("fixed_puzzle")
    puzzle_room = rooms[str(puzzle.room_id)]
    no_local_waves(puzzle_room)
    assert puzzle.gate_connection_id == puzzle_gate_id and gate != final_gate
    assert puzzle.vase_point.marked_vase and not puzzle.request_point.marked_vase
    assert puzzle.request_point.source_id != puzzle.vase_point.source_id
    assert all(same_room(actor, puzzle_room) for actor in (puzzle.request_point, puzzle.vase_point, puzzle.reward_cache))
    assert puzzle.reward_cache.required_room_id == puzzle.room_id and not puzzle.reward_cache.requires_objective
    collision = unreal.CollisionChannel
    channels = [collision.ECC_PAWN, collision.ECC_PROTOTYPE_PROJECTILE, collision.ECC_ENEMY_PROJECTILE, collision.ECC_COMBAT_OCCLUDER]
    for channel in channels:
        assert gate.bounds.get_collision_response_to_channel(channel) == unreal.CollisionResponseType.ECR_BLOCK
    assert gate.bounds.get_collision_enabled() == unreal.CollisionEnabled.QUERY_ONLY
    early_exit = rooms[str(bindings.get_editor_property("early_exit_room_id"))].get_actor_location() + V(0, 0, 75)
    retreat = [(rooms[str(room_id)].get_actor_location() + V(0, 0, 75), early_exit, True)
               for room_id in (bindings.get_editor_property("quiet_branch_room_id"), bindings.get_editor_property("risk_branch_room_id"))]
    center = gate.get_actor_location()
    front, back = V(center.x - 480, center.y, 75), V(center.x + 480, center.y, 75)
    yield from await_routes(world, [*retreat, (front, back, False), (back, front, False)])
    gate.set_open(True)
    assert gate.bounds.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION and not final_gate.is_open()
    yield from await_routes(world, [(front, back, True), (back, front, True)])
    gate.set_open(False)
    unreal.log("15E_SAVED_GATE_OK rooms=14 retreat_branches=2 closed_routes=0 open_routes=2 projectile_channels=2 objective_gate_closed=1")

    world = load_map("RescueLioraPuzzleSide")
    layout, rooms = manifest_rooms()
    route = one(unreal.GirlSaviorExpeditionRoute)
    bindings = route.get_editor_property("fixed_rescue_route")
    final_gate = find_gate(layout, bindings.get_editor_property("final_gate_connection_id"))
    puzzle = route.get_editor_property("fixed_side_puzzle")
    pocket = rooms[str(bindings.get_editor_property("puzzle_pocket_room_id"))]
    host = rooms[str(bindings.get_editor_property("quiet_branch_room_id"))]
    no_local_waves(pocket)
    assert len(pocket.neighbors) == 1 and pocket.neighbors[0].room == host and not pocket.neighbors[0].door
    assert len(puzzle.plates) == 4 and len({str(plate.symbol) for plate in puzzle.plates}) == 4
    assert len({str(puzzle.show_point.source_id), str(puzzle.hint_point.source_id)}) == 2
    assert all(same_room(actor, pocket) for actor in [*puzzle.plates, puzzle.reward_cache, puzzle.show_point, puzzle.hint_point])
    assert same_room(route.get_editor_property("side_puzzle_entrance_preview"), host) and not final_gate.is_open()
    hub = pocket.get_actor_location() + V(0, 0, 75)
    targets = [host.get_actor_location(), puzzle.show_point.get_actor_location(), puzzle.hint_point.get_actor_location(),
               puzzle.reward_cache.get_actor_location(), *[plate.get_actor_location() for plate in puzzle.plates]]
    yield from await_routes(world, [(hub, target, True) for target in targets] + [(target, hub, True) for target in targets])
    unreal.log("15E_SAVED_SIDE_OK rooms=14 leaf_return=1 plates=4 reach_checks=16 objective_gate_closed=1")

    load_map("RescueLioraGenerated")
    route = one(unreal.GirlSaviorExpeditionRoute)
    for suffix, revision, binding in (("", 1, "generated_assembly_catalog"),
                                      ("Puzzles", 2, "generated_puzzle_assembly_catalog")):
        catalog = unreal.EditorAssetLibrary.load_asset(f"{DATA}/DA_ExpeditionAssembly_RescueLiora{suffix}")
        assert catalog and catalog.revision == revision and route.get_editor_property(binding) == catalog
        assert not list(catalog.get_assembly_validation_errors())
        assert {shape.path_length for shape in catalog.shapes} == {11, 12}
        if revision == 2:
            assert {str(variant.puzzle_id) for variant in catalog.variants if str(variant.puzzle_id) != "None"} == {
                "Rescue.Liora.MusicalPlates", "Rescue.Liora.CapriciousDoor.Vase.I"}
    unreal.log("15E_SAVED_CONTENT_PASS catalogs=2 shapes=11,12 fixed=2")


check = run()


def tick(_):
    try:
        next(check)
        return
    except StopIteration:
        pass
    except Exception:
        unreal.log_error(traceback.format_exc())
    unreal.unregister_slate_post_tick_callback(handle)
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(tick)
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
