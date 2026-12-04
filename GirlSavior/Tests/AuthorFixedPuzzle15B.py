"""Author and reopen the optional Capricious Door route on a copy of the fixed rescue."""

import math
from pathlib import Path
import random
import struct
import time
import traceback
import wave

import unreal


V = unreal.Vector
SOURCE = "/Game/Maps/TestMaps/RescueLiora"
TARGET = "/Game/Maps/TestMaps/RescueLioraPuzzleGate"
DATA = "/Game/Data/DataAssets/Expeditions/Puzzles"
MISSION = "/Game/Data/DataAssets/Expeditions/DA_Expedition_RescueLiora"
MERGE = "Rescue.Liora.Approach"
QUIET = "Rescue.Liora.PostPuzzleApproach"
ARENA = "Supply.Storage"
FINAL = "Supply.Cache"
GATE = "Rescue.Liora.Connection.PuzzleGate"
PREFIX = "Rescue.Liora.CapriciousDoor"
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
ASSETS = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def props(obj, **settings):
    for key, value in settings.items():
        obj.set_editor_property(key, value)


def one(cls):
    found = [actor for actor in ACTORS.get_all_level_actors() if isinstance(actor, cls)]
    assert len(found) == 1, (cls, [actor.get_actor_label() for actor in found])
    return found[0]


def spawn(cls, label, position):
    actor = ACTORS.spawn_actor_from_class(cls, position, unreal.Rotator())
    assert actor, label
    actor.set_actor_label(label)
    return actor


def data_asset(name, cls):
    path = f"{DATA}/{name}"
    if ASSETS.does_asset_exist(path):
        return ASSETS.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls.static_class())
    return TOOLS.create_asset(name, DATA, unreal.DataAsset, factory)


def puzzle_class():
    folder = "/Game/Blueprints/Expeditions/Puzzles"
    name = "BP_Puzzle_CapriciousDoor"
    path = f"{folder}/{name}"
    if not ASSETS.does_asset_exist(path):
        factory = unreal.BlueprintFactory()
        factory.set_editor_property("parent_class", unreal.GirlSaviorExpeditionPuzzle)
        obj = TOOLS.create_asset(name, folder, unreal.Blueprint, factory)
        assert obj and ASSETS.save_loaded_asset(obj)
    return ASSETS.load_blueprint_class(path)


def solve_sound():
    folder = "/Game/Audio/Expeditions/Puzzles"
    name = "SW_CapriciousDoorCough"
    asset_path = f"{folder}/{name}"
    if ASSETS.does_asset_exist(asset_path):
        return ASSETS.load_asset(asset_path)
    source_dir = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "ExpeditionPuzzles" / "15B"
    source_dir.mkdir(parents=True, exist_ok=True)
    source = source_dir / f"{name}.wav"
    sample_rate = 44100
    generator = random.Random(15)
    samples = bytearray()
    low, high = 0.0, 0.0
    for index in range(int(sample_rate * 0.46)):
        sec = index / sample_rate
        noise = generator.uniform(-1, 1)
        low += 0.024 * (noise - low)
        high += 0.14 * (noise - high)
        blend = 2.4 * (high - low) + 0.23 * math.sin(math.tau * (92 * sec - 22 * sec * sec))
        envelope = 0.0
        for start, weight in ((0.025, 1.0), (0.18, 0.65)):
            elapsed = sec - start
            if elapsed > 0:
                envelope += weight * min(1.0, elapsed / 0.013) * math.exp(-elapsed / 0.054)
        samples += struct.pack("<h", round(14000 * min(1.0, max(-1.0, blend * envelope))))
    with wave.open(str(source), "wb") as stream:
        stream.setparams((1, 2, sample_rate, 0, "NONE", "not compressed"))
        stream.writeframes(samples)
    task = unreal.AssetImportTask()
    props(task, filename=str(source), destination_path=folder, destination_name=name, automated=True, save=True)
    TOOLS.import_asset_tasks([task])
    sound = ASSETS.load_asset(asset_path)
    assert sound, asset_path
    return sound


def move(actor, destination):
    actor.set_actor_location(destination, False, False)
    assert (actor.get_actor_location() - destination).length() < 0.1, actor.get_actor_label()


def quiet_geometry(center, module, floor_material):
    cube = ASSETS.load_asset("/Engine/BasicShapes/Cube")
    fade = ASSETS.load_asset("/Game/Art/Materials/M_PrototypeCameraFade")
    boxes = [("Floor", (0, 0, -20), (2400, 2400, 40))]
    for sign, side in ((-1, "West"), (1, "East")):
        boxes += [(f"{side}Lintel", (1180 * sign, 0, 325), (40, 340, 50))]
        for offset in (-675, 675):
            boxes.append((f"{side}Jamb{offset}", (1180 * sign, offset, 175), (40, 1010, 350)))
    for sign, side in ((-1, "South"), (1, "North")):
        boxes.append((f"{side}Wall", (0, 1180 * sign, 175), (2400, 40, 350)))
    for name, local, size in boxes:
        actor = spawn(unreal.StaticMeshActor, f"{QUIET} {name}", center + V(*local))
        mesh = actor.static_mesh_component
        assert mesh.set_static_mesh(cube)
        actor.set_actor_scale3d(V(*(value / 100 for value in size)))
        mesh.set_collision_profile_name("BlockAll")
        floor = name == "Floor"
        mesh.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA_OCCLUSION,
            unreal.CollisionResponseType.ECR_IGNORE if floor else unreal.CollisionResponseType.ECR_OVERLAP)
        if floor and floor_material:
            mesh.set_material(0, floor_material)
        if not floor and fade:
            mesh.set_material(0, fade)
            props(mesh, component_tags=["CameraFade"], disallow_nanite=True)
        keep = unreal.AttachmentRule.KEEP_WORLD
        assert actor.attach_to_actor(module, "", keep, keep, keep, False)


def add_quiet_room(layout, encounter, room_by_id, module_by_id):
    merge = room_by_id[MERGE]
    center = module_by_id[ARENA].get_actor_location()
    original_arch = next(connection for connection in layout.connections
                         if {str(connection.first.room_instance_id), str(connection.second.room_instance_id)} == {MERGE, ARENA})
    shift = V(2400, 0, 0)
    cutoff_x = center.x - 1200
    moving = [(actor, actor.get_actor_location() + shift) for actor in ACTORS.get_all_level_actors()
              if actor.get_actor_location().x >= cutoff_x and not actor.get_attach_parent_actor()
              and actor != original_arch.insert_actor]
    for actor, location in moving:
        move(actor, location)
    assert (module_by_id[ARENA].get_actor_location() - center - shift).length() < 0.1
    assert (room_by_id[ARENA].get_actor_location() - center - shift).length() < 0.1
    assert all(actor.get_actor_location().x > cutoff_x for actor in moving_actor_payloads())

    module = spawn(ASSETS.load_blueprint_class("/Game/Blueprints/Expeditions/Rooms/BP_RescueRoomStraight"), QUIET + " Module", center)
    room = spawn(unreal.GirlSaviorCombatRoom, QUIET + " Combat bounds", center)
    camera = spawn(unreal.GirlSaviorCameraRoomBounds, QUIET + " Camera bounds", center)
    room.volume.set_box_extent(V(1199, 1199, 320), False)
    camera.membership_box.set_box_extent(V(1199, 1199, 360), False)
    props(module, room_instance_id=QUIET, combat_room=room)
    props(room, room_id=QUIET, allows_reinforcements=True, profile=merge.profile, entrances=list(merge.entrances))
    props(merge, allows_reinforcements=False, profile=None, entrances=[])
    floor = next((item for item in module_by_id[ARENA].get_attached_actors()
                  if isinstance(item, unreal.StaticMeshActor) and item.get_actor_label().endswith("Floor")), None)
    quiet_geometry(center, module, floor.static_mesh_component.get_material(0) if floor else None)

    gate = spawn(unreal.GirlSaviorCombatDoor, GATE, center + V(-1200, 0, 150))
    props(gate, starts_open=False)
    gate.bounds.set_box_extent(V(20, 170, 150), False)
    gate.set_open(False)
    gate.visual.set_material(0, ASSETS.load_asset("/Game/Art/Materials/M_PrototypeCameraFade"))
    gate.visual.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA_OCCLUSION, unreal.CollisionResponseType.ECR_OVERLAP)
    props(gate.visual, component_tags=["CameraFade"], disallow_nanite=True)
    arch = spawn(unreal.TargetPoint, "Rescue.Liora.Connection.PostPuzzleToStorage", center + V(1200, 0, 0))
    endpoints = {str(ref.room_instance_id): ref for ref in (original_arch.first, original_arch.second)}
    west = unreal.GirlSaviorRoomOpeningRef(room_instance_id=QUIET, opening_id="West")
    east = unreal.GirlSaviorRoomOpeningRef(room_instance_id=QUIET, opening_id="East")
    connections = [connection for connection in layout.connections if connection.connection_id != original_arch.connection_id]
    connections.append(unreal.GirlSaviorRoomConnection(connection_id=GATE, first=endpoints[MERGE], second=west,
                        insert_kind=unreal.GirlSaviorRoomInsert.GATE, insert_actor=gate))
    connections.append(unreal.GirlSaviorRoomConnection(connection_id="Rescue.Liora.Connection.PostPuzzleToStorage",
                        first=east, second=endpoints[ARENA], insert_kind=unreal.GirlSaviorRoomInsert.ARCH, insert_actor=arch))
    props(layout, rooms=[*layout.rooms, module], connections=connections)
    props(merge, neighbors=[link for link in merge.neighbors if link.room != room_by_id[ARENA]]
          + [unreal.GirlSaviorRoomLink(room=room, door=gate)])
    props(room_by_id[ARENA], neighbors=[link for link in room_by_id[ARENA].neighbors if link.room != merge]
          + [unreal.GirlSaviorRoomLink(room=room)])
    props(room, neighbors=[unreal.GirlSaviorRoomLink(room=merge, door=gate), unreal.GirlSaviorRoomLink(room=room_by_id[ARENA])])
    props(encounter, rooms=[*encounter.rooms, room])
    assert ACTORS.destroy_actor(original_arch.insert_actor)
    return gate


def moving_actor_payloads():
    route = one(unreal.GirlSaviorExpeditionRoute)
    return (route.rescue_portal, route.final_extraction,
            next(cache for cache in route.loot_caches if str(cache.required_room_id) == FINAL))


def wire_puzzle(route, layout, encounter, gate):
    definition = data_asset("DA_Puzzle_CapriciousDoor_Vase_I", unreal.GirlSaviorExpeditionPuzzleDefinition)
    cache_data = data_asset("DA_LootCache_CapriciousDoor", unreal.GirlSaviorLootCacheDefinition)
    props(cache_data, display_name=unreal.Text("Сундук Капризной двери"))
    assert ASSETS.save_loaded_asset(definition) and ASSETS.save_loaded_asset(cache_data)
    position = next(module.get_actor_location() for module in layout.rooms if str(module.room_instance_id) == MERGE)
    point_class = unreal.GirlSaviorPuzzleInteractionPoint
    request = spawn(point_class, "Прочесть просьбу Капризной двери", position + V(930, 0, 90))
    vase = spawn(point_class, "Ваза с трещиной", position + V(460, 390, 90))
    props(request, source_id="CapriciousDoor.Request", marked_vase=False)
    props(vase, source_id="CapriciousDoor.Vase", marked_vase=True)
    cache = spawn(ASSETS.load_blueprint_class("/Game/Blueprints/Expeditions/Loot/BP_ExpeditionLootCache"),
                  "Сундук Капризной двери", position + V(795, -420, 0))
    props(cache, source_id=f"{PREFIX}.Cache", cache_id=f"{PREFIX}.Cache", required_room_id=MERGE,
          requires_objective=False, cache_definition=cache_data)
    puzzle = spawn(puzzle_class(), "Капризная дверь", position)
    props(puzzle, puzzle_id=f"{PREFIX}.Vase.I", room_id=MERGE, gate_connection_id=GATE,
          request_point=request, vase_point=vase, reward_cache=cache, definition=definition)
    bindings = route.get_editor_property("fixed_rescue_route")
    props(bindings, puzzle_gate_connection_id=GATE, post_puzzle_approach_room_id=QUIET)
    props(route, fixed_rescue_route=bindings, fixed_puzzle=puzzle, loot_caches=[*route.loot_caches, cache])
    nav = next(actor for actor in ACTORS.get_all_level_actors() if isinstance(actor, unreal.NavMeshBoundsVolume))
    center, extent = nav.get_actor_bounds(False)
    scale = nav.get_actor_scale3d()
    nav.set_actor_scale3d(V(scale.x * (extent.x + 1200) / extent.x, scale.y, scale.z))
    move(nav, center + V(1200, 0, 0))
    encounter.exit_volume.set_relative_location(encounter.exit_volume.relative_location + V(2400, 0, 0), False, False)


def validate_map():
    layout, route, encounter = (one(cls) for cls in (unreal.GirlSaviorRoomConnectionLayout,
                unreal.GirlSaviorExpeditionRoute, unreal.GirlSaviorCombatEncounter))
    errors = list(layout.get_layout_validation_errors())
    assert not errors, errors
    assert len(layout.rooms) == len(layout.connections) == len(encounter.rooms) == 14
    puzzle = route.get_editor_property("fixed_puzzle")
    assert puzzle and puzzle.request_point and puzzle.vase_point and puzzle.reward_cache
    room = next(module.combat_room for module in layout.rooms if str(module.room_instance_id) == MERGE)
    assert not room.allows_reinforcements and not room.profile and not room.entrances
    gates = {str(link.connection_id): link.insert_actor for link in layout.connections
             if link.insert_kind == unreal.GirlSaviorRoomInsert.GATE}
    assert set(gates) == {GATE, "Rescue.Liora.Connection.FinalGate"}, list(gates)
    assert all(not gate.starts_open for gate in gates.values())
    return gates


def can_walk(world, start, end):
    nav = unreal.NavigationSystemV1
    extent = V(55, 55, 150)
    start = nav.project_point_to_navigation(world, start, None, None, extent)
    end = nav.project_point_to_navigation(world, end, None, None, extent)
    if start is None or end is None:
        return False
    path = nav.find_path_to_location_synchronously(world, start, end)
    return bool(path and path.is_valid() and not path.is_partial())


def wait_for_path(world, source, destination, expected, rebuild=False):
    deadline = time.monotonic() + 55
    retry = 0
    while time.monotonic() < deadline:
        if can_walk(world, source, destination) == expected and not unreal.NavigationSystemV1.is_navigation_being_built_or_locked(world):
            return
        if rebuild and time.monotonic() >= retry:
            unreal.SystemLibrary.execute_console_command(world, "BUILDPATHS")
            retry = time.monotonic() + 5
        yield
    raise AssertionError(f"Expected walkable={expected} from {source} to {destination}")


def run():
    assert not LEVELS.is_in_play_in_editor()
    if ASSETS.does_asset_exist(TARGET):
        assert LEVELS.load_level(TARGET)
    else:
        assert LEVELS.new_level_from_template(TARGET, SOURCE)
    world = EDITOR.get_editor_world()
    route = one(unreal.GirlSaviorExpeditionRoute)
    if not route.get_editor_property("fixed_puzzle"):
        layout = one(unreal.GirlSaviorRoomConnectionLayout)
        encounter = one(unreal.GirlSaviorCombatEncounter)
        modules = {str(module.room_instance_id): module for module in layout.rooms}
        gate = add_quiet_room(layout, encounter, {key: module.combat_room for key, module in modules.items()}, modules)
        wire_puzzle(route, layout, encounter, gate)
    gates = validate_map()
    puzzle = route.get_editor_property("fixed_puzzle")
    # Turn the crack toward the fixed top-down camera and the shared approach floor.
    puzzle.vase_point.set_actor_rotation(unreal.Rotator(yaw=75), False)
    props(puzzle.definition, solve_sound=solve_sound())
    assert ASSETS.save_loaded_asset(puzzle.definition)
    source, destination = V(3120, 2400, 75), V(4080, 2400, 75)
    for door in gates.values():
        door.set_open(True)
    yield from wait_for_path(world, source, destination, True, rebuild=True)
    for door in gates.values():
        door.set_open(False)
    yield from wait_for_path(world, source, destination, False)
    for start in (V(0, 2400, 50), V(2400, 0, 50)):
        yield from wait_for_path(world, start, V(-4800, -2400, 50), True)
    assert LEVELS.save_current_level()
    assert LEVELS.load_level("/Game/Maps/Demo") and LEVELS.load_level(TARGET)
    gates = validate_map()
    assert all(not gate.is_open() for gate in gates.values())
    puzzle = one(unreal.GirlSaviorExpeditionRoute).get_editor_property("fixed_puzzle")
    assert puzzle.definition.solve_sound and abs(puzzle.vase_point.get_actor_rotation().yaw - 75) < 0.1
    world = EDITOR.get_editor_world()
    yield from wait_for_path(world, source, destination, False)
    fixture_path = f"{DATA}/DA_Expedition_RescueLioraPuzzleGate"
    fixture = ASSETS.load_asset(fixture_path) if ASSETS.does_asset_exist(fixture_path) else ASSETS.duplicate_asset(MISSION, fixture_path)
    assert fixture
    source_rows = list(ASSETS.load_asset(MISSION).rooms)
    source_rows.append(unreal.GirlSaviorExpeditionRoomStep(room_id=QUIET, rule=unreal.GirlSaviorExpeditionRoomRule.PASS_THROUGH))
    props(fixture, destination_map=world, rooms=source_rows)
    assert ASSETS.save_loaded_asset(fixture)
    unreal.log("GIRLSAVIOR_15B_MAP_OK rooms=14 links=14 puzzle_gate_closed=1 both_retreats=1")


job = run()


def tick(_):
    try:
        next(job)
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
