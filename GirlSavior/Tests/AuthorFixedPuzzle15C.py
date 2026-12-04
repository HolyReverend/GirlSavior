"""Author the shared side-puzzle witness and its two Musical Plates layouts."""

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
TARGET = "/Game/Maps/TestMaps/RescueLioraPuzzleSide"
DATA = "/Game/Data/DataAssets/Expeditions/Puzzles"
MISSION = "/Game/Data/DataAssets/Expeditions/DA_Expedition_RescueLiora"
HOST = "Rescue.Liora.QuietBranch"
POCKET = "Rescue.Liora.PlatePocket"
PUZZLE = "Rescue.Liora.MusicalPlates"
PLATE_OFFSETS = [(-225, -125, 0), (225, -125, 0), (-225, 225, 0), (225, 225, 0)]
DISPLAY_OFFSET = (0, -485, 0)
SHOW_OFFSET = (0, -400, 90)
HINT_OFFSET = (225, -400, 90)
CUE_MATERIAL = "/Game/Art/Materials/Expeditions/M_ExpeditionHearthWard"
AUDIO = "/Game/Audio/Expeditions/Puzzles"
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


def spawn(cls, label, position, yaw=0):
    actor = ACTORS.spawn_actor_from_class(cls, position, unreal.Rotator(yaw=yaw))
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
    directory = "/Game/Blueprints/Expeditions/Puzzles"
    name = "BP_Puzzle_MusicalPlates"
    path = f"{directory}/{name}"
    if not ASSETS.does_asset_exist(path):
        factory = unreal.BlueprintFactory()
        props(factory, parent_class=unreal.GirlSaviorMusicalPlates)
        asset = TOOLS.create_asset(name, directory, unreal.Blueprint, factory)
        assert asset and ASSETS.save_loaded_asset(asset)
    return ASSETS.load_blueprint_class(path)


def sound_asset(name, frequencies, seconds, decay, noise_mix):
    path = f"{AUDIO}/{name}"
    if ASSETS.does_asset_exist(path):
        return ASSETS.load_asset(path)
    source_dir = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "ExpeditionPuzzles" / "15C"
    source_dir.mkdir(parents=True, exist_ok=True)
    source = source_dir / f"{name}.wav"
    rate = 44100
    generator = random.Random(153)
    data = bytearray()
    filtered_noise = 0.0
    for index in range(int(rate * seconds)):
        time_sec = index / rate
        filtered_noise += 0.07 * (generator.uniform(-1, 1) - filtered_noise)
        tones = sum(math.sin(math.tau * freq * time_sec) + 0.18 * math.sin(math.tau * freq * 2.71 * time_sec)
                    for freq in frequencies) / len(frequencies)
        envelope = min(time_sec / 0.009, 1.0, (seconds - time_sec) / 0.02) * math.exp(-time_sec / decay)
        data.extend(struct.pack("<h", round(8500 * envelope * (tones * (1 - noise_mix) + 2.5 * noise_mix * filtered_noise))))
    with wave.open(str(source), "wb") as stream:
        stream.setparams((1, 2, rate, 0, "NONE", "not compressed"))
        stream.writeframes(data)
    task = unreal.AssetImportTask()
    props(task, filename=str(source), destination_path=AUDIO, destination_name=name, automated=True, save=True)
    TOOLS.import_asset_tasks([task])
    sound = ASSETS.load_asset(path)
    assert sound, path
    return sound


def author_definitions():
    symbol = unreal.GirlSaviorMusicalPlateSymbol
    notes = [sound_asset(f"SW_Plate{name}", (pitch,), 0.23, 0.065, 0.18)
             for name, pitch in (("Circle", 294), ("Triangle", 349), ("Square", 392), ("Star", 440))]
    sigh = sound_asset("SW_PlatesFirstMiss", (115, 129), 0.45, 0.18, 0.70)
    error = sound_asset("SW_PlatesMiss", (108,), 0.19, 0.050, 0.55)
    solve = sound_asset("SW_PlatesSolved", (294, 370, 440), 0.58, 0.18, 0.04)
    attenuation_path = f"{AUDIO}/ATT_MusicalPlates"
    if ASSETS.does_asset_exist(attenuation_path):
        attenuation = ASSETS.load_asset(attenuation_path)
    else:
        attenuation = TOOLS.create_asset("ATT_MusicalPlates", AUDIO, unreal.SoundAttenuation,
                                         unreal.SoundAttenuationFactory())
    settings = attenuation.get_editor_property("attenuation")
    # Sound is evaluated from the fixed camera, above and behind the hero.
    props(settings, spatialize=True, attenuation_shape_extents=V(1850, 0, 0), falloff_distance=1150.0)
    props(attenuation, attenuation=settings)
    assert ASSETS.save_loaded_asset(attenuation)
    for sound in [*notes, sigh, error, solve]:
        props(sound, attenuation_settings=attenuation)
        assert ASSETS.save_loaded_asset(sound)
    for suffix, tier, sequence, phrase in (
            ("I", 1, [symbol.CIRCLE, symbol.STAR], 2),
            ("III", 3, [symbol.SQUARE, symbol.STAR, symbol.TRIANGLE, symbol.SQUARE, symbol.STAR, symbol.CIRCLE], 3)):
        definition = data_asset(f"DA_Puzzle_MusicalPlates_{suffix}", unreal.GirlSaviorMusicalPlatesDefinition)
        props(definition, tier=tier, sequence=sequence, first_phrase_length=phrase,
              signal_seconds=0.65, between_signals_seconds=0.25, between_phrases_seconds=0.5,
              note_sounds=notes, first_error_sound=sigh, error_sound=error, solve_sound=solve)
        assert ASSETS.save_loaded_asset(definition)


def prepare_cue_material():
    material = ASSETS.load_asset(CUE_MATERIAL)
    usage = unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES
    unreal.MaterialEditingLibrary.set_material_usage(material, usage)
    assert material.get_editor_property("used_with_instanced_static_meshes")
    assert ASSETS.save_loaded_asset(material)


def connect_room(layout, encounter):
    old_module = next(module for module in layout.rooms if str(module.room_instance_id) == HOST)
    center = old_module.get_actor_location()
    host_room = old_module.combat_room
    modules = "/Game/Blueprints/Expeditions/Rooms/"
    host_module = spawn(ASSETS.load_blueprint_class(modules + "BP_RescueRoomJunction"), HOST + " Pocket Junction", center, 270)
    props(host_module, room_instance_id=HOST, combat_room=host_room)
    keep = unreal.AttachmentRule.KEEP_WORLD
    for actor in old_module.get_attached_actors():
        assert actor.attach_to_actor(host_module, "", keep, keep, keep, False)

    pocket_center = center + V(0, 2400, 0)
    pocket_module = spawn(ASSETS.load_blueprint_class(modules + "BP_RescueRoomEnd"), POCKET + " Module", pocket_center, -90)
    room = spawn(unreal.GirlSaviorCombatRoom, POCKET + " Combat bounds", pocket_center)
    camera = spawn(unreal.GirlSaviorCameraRoomBounds, POCKET + " Camera bounds", pocket_center)
    room.volume.set_box_extent(V(1199, 1199, 320), False)
    camera.membership_box.set_box_extent(V(1199, 1199, 360), False)
    props(room, room_id=POCKET, allows_reinforcements=False, profile=None, entrances=[],
          neighbors=[unreal.GirlSaviorRoomLink(room=host_room)])
    props(host_room, neighbors=[*host_room.neighbors, unreal.GirlSaviorRoomLink(room=room)])
    props(pocket_module, room_instance_id=POCKET, combat_room=room)

    def endpoint(room_id, opening_id):
        return unreal.GirlSaviorRoomOpeningRef(room_instance_id=room_id, opening_id=opening_id)

    host_local_side = {"Rescue.Liora.Fork": "East", "Rescue.Liora.Approach": "North"}
    pairs = list(layout.connections)
    for pair in pairs:
        if str(pair.first.room_instance_id) == HOST:
            props(pair, first=endpoint(HOST, host_local_side[str(pair.second.room_instance_id)]))
        elif str(pair.second.room_instance_id) == HOST:
            props(pair, second=endpoint(HOST, host_local_side[str(pair.first.room_instance_id)]))
    connection_id = "Rescue.Liora.Connection.MusicalPlatesPocket"
    arch = spawn(unreal.TargetPoint, connection_id, center + V(0, 1200, 0), 90)
    pairs.append(unreal.GirlSaviorRoomConnection(connection_id=connection_id, first=endpoint(HOST, "West"),
                 second=endpoint(POCKET, "East"), insert_kind=unreal.GirlSaviorRoomInsert.ARCH, insert_actor=arch))
    props(layout, rooms=[host_module if module == old_module else module for module in layout.rooms] + [pocket_module], connections=pairs)
    assert ACTORS.destroy_actor(old_module)
    props(encounter, rooms=[*encounter.rooms, room])

    nav = one(unreal.NavMeshBoundsVolume)
    nav_center, extent = nav.get_actor_bounds(False)
    scale = nav.get_actor_scale3d()
    nav.set_actor_scale3d(V(scale.x, scale.y * (extent.y + 1200) / extent.y, scale.z))
    nav.set_actor_location(nav_center + V(0, 1200, 0), False, False)
    return center, pocket_center


def wire_puzzle(route, approach, pocket):
    symbol = unreal.GirlSaviorMusicalPlateSymbol
    plate_positions = zip((symbol.CIRCLE, symbol.TRIANGLE, symbol.SQUARE, symbol.STAR), PLATE_OFFSETS)
    plates = []
    for index, (shape, local) in enumerate(plate_positions):
        plate = spawn(unreal.GirlSaviorMusicalPlate, f"Musical plate {index + 1}", pocket + V(*local), 135)
        props(plate, symbol=shape)
        plates.append(plate)
    display = spawn(unreal.GirlSaviorMusicalPlatesDisplay, "Musical Plates resonator", pocket + V(*DISPLAY_OFFSET), 135)
    preview = spawn(unreal.GirlSaviorMusicalPlatesDisplay, "Optional puzzle preview", approach + V(0, 740, 0), 135)
    props(preview, entrance_preview_tier=1)
    show = spawn(unreal.GirlSaviorExpeditionInteractionPoint, "Показать порядок", pocket + V(*SHOW_OFFSET))
    hint = spawn(unreal.GirlSaviorExpeditionInteractionPoint, "Показать подсказку", pocket + V(*HINT_OFFSET))
    for actor, source_id in ((show, "MusicalPlates.Show"), (hint, "MusicalPlates.Hint")):
        props(actor, source_id=source_id, interaction_kind=unreal.GirlSaviorExpeditionInteractionKind.PUZZLE_ACTION)
    cache_data = data_asset("DA_LootCache_MusicalPlates", unreal.GirlSaviorLootCacheDefinition)
    props(cache_data, display_name=unreal.Text("Сундук Музыкальных плит"))
    assert ASSETS.save_loaded_asset(cache_data)
    cache = spawn(ASSETS.load_blueprint_class("/Game/Blueprints/Expeditions/Loot/BP_ExpeditionLootCache"),
                  "Сундук Музыкальных плит", pocket + V(720, 510, 0))
    props(cache, source_id=PUZZLE + ".Cache", cache_id=PUZZLE + ".Cache", required_room_id=POCKET,
          requires_objective=False, cache_definition=cache_data)
    puzzle = spawn(puzzle_class(), "Музыкальные плиты", pocket)
    props(puzzle, puzzle_id=PUZZLE, room_id=POCKET, plates=plates, display=display,
          show_point=show, hint_point=hint, reward_cache=cache)
    bindings = route.get_editor_property("fixed_rescue_route")
    props(bindings, puzzle_pocket_room_id=POCKET)
    props(route, fixed_rescue_route=bindings, fixed_side_puzzle=puzzle, side_puzzle_entrance_preview=preview,
          loot_caches=[*route.loot_caches, cache])


def validate_map():
    layout = one(unreal.GirlSaviorRoomConnectionLayout)
    encounter = one(unreal.GirlSaviorCombatEncounter)
    route = one(unreal.GirlSaviorExpeditionRoute)
    errors = list(layout.get_layout_validation_errors())
    assert not errors, errors
    assert len(layout.rooms) == len(layout.connections) == len(encounter.rooms) == 14
    assert not one(unreal.GirlSaviorCombatDoor).is_open()
    puzzle = route.get_editor_property("fixed_side_puzzle")
    assert puzzle and puzzle.show_point and puzzle.hint_point and puzzle.reward_cache and puzzle.display
    assert len(puzzle.plates) == 4 and len({str(plate.symbol) for plate in puzzle.plates}) == 4
    room = next(module.combat_room for module in layout.rooms if str(module.room_instance_id) == POCKET)
    assert not room.allows_reinforcements and not room.profile and not room.entrances
    assert len(room.neighbors) == 1 and str(room.neighbors[0].room.room_id) == HOST and not room.neighbors[0].door


def path_exists(world, start, end):
    nav = unreal.NavigationSystemV1
    extent = V(55, 55, 150)
    first = nav.project_point_to_navigation(world, start, None, None, extent)
    second = nav.project_point_to_navigation(world, end, None, None, extent)
    if first is None or second is None:
        return False
    path = nav.find_path_to_location_synchronously(world, first, second)
    return bool(path and path.is_valid() and not path.is_partial())


def await_paths(world, rebuild=False):
    puzzle = one(unreal.GirlSaviorMusicalPlates)
    center = puzzle.get_actor_location()
    bypass = [(center, plate.get_actor_location()) for plate in puzzle.plates]
    for first, second in bypass:
        for plate in puzzle.plates:
            location = plate.get_actor_location()
            delta = second - first
            alpha = max(0, min(1, ((location.x - first.x) * delta.x + (location.y - first.y) * delta.y)
                               / (delta.x ** 2 + delta.y ** 2)))
            if math.hypot(location.x - second.x, location.y - second.y) > 0.1:
                assert math.hypot(location.x - first.x - alpha * delta.x,
                                  location.y - first.y - alpha * delta.y) > 82.0
    links = [(V(0, 3110, 75), V(0, 4500, 75)), (V(0, 4500, 75), V(0, 3110, 75)),
             (V(0, 0, 75), V(2400, 2400, 75)), (V(2400, 2400, 75), V(-4800, -2400, 75)), *bypass]
    deadline = time.monotonic() + 55
    retry = 0
    while time.monotonic() < deadline:
        if all(path_exists(world, first, second) for first, second in links) and not unreal.NavigationSystemV1.is_navigation_being_built_or_locked(world):
            return
        if rebuild and time.monotonic() >= retry:
            unreal.SystemLibrary.execute_console_command(world, "BUILDPATHS")
            retry = time.monotonic() + 5
        yield
    missing = [(first, second) for first, second in links if not path_exists(world, first, second)]
    raise AssertionError(f"Missing walking routes: {missing}")


def run():
    assert not LEVELS.is_in_play_in_editor()
    prepare_cue_material()
    author_definitions()
    if ASSETS.does_asset_exist(TARGET):
        assert LEVELS.load_level(TARGET)
    else:
        assert LEVELS.new_level_from_template(TARGET, SOURCE)
    world = EDITOR.get_editor_world()
    route = one(unreal.GirlSaviorExpeditionRoute)
    if not route.get_editor_property("fixed_side_puzzle"):
        layout = one(unreal.GirlSaviorRoomConnectionLayout)
        encounter = one(unreal.GirlSaviorCombatEncounter)
        approach, pocket = connect_room(layout, encounter)
        wire_puzzle(route, approach, pocket)
        validate_map()
        # A map duplicated from a template can retain the editor's async navigation lock.
        assert LEVELS.save_current_level()
        assert LEVELS.load_level("/Game/Maps/Demo") and LEVELS.load_level(TARGET)
        world = EDITOR.get_editor_world()
    puzzle = one(unreal.GirlSaviorMusicalPlates)
    center = puzzle.get_actor_location()
    for actor, offset in [*zip(puzzle.plates, PLATE_OFFSETS), (puzzle.display, DISPLAY_OFFSET),
                          (puzzle.show_point, SHOW_OFFSET), (puzzle.hint_point, HINT_OFFSET)]:
        actor.set_actor_location(center + V(*offset), False, False)
    validate_map()
    final_gate = one(unreal.GirlSaviorCombatDoor)
    final_gate.set_open(True)
    yield from await_paths(world, rebuild=True)
    final_gate.set_open(False)
    yield from await_paths(world)
    assert LEVELS.save_current_level()
    assert LEVELS.load_level("/Game/Maps/Demo") and LEVELS.load_level(TARGET)
    validate_map()
    world = EDITOR.get_editor_world()
    yield from await_paths(world)
    path = f"{DATA}/DA_Expedition_RescueLioraPuzzleSide"
    fixture = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else ASSETS.duplicate_asset(MISSION, path)
    rows = list(ASSETS.load_asset(MISSION).rooms)
    rows.append(unreal.GirlSaviorExpeditionRoomStep(room_id=POCKET, rule=unreal.GirlSaviorExpeditionRoomRule.PASS_THROUGH))
    props(fixture, destination_map=world, rooms=rows)
    assert ASSETS.save_loaded_asset(fixture)
    unreal.log("GIRLSAVIOR_15C_MAP_OK rooms=14 links=14 pocket_return=1 main_route=1 final_gate_closed=1")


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
