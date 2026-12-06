"""Author or verify the two fixed Step 20 maps in a dedicated Unreal Editor.

Run with -ExecutePythonScript. GS_RECONNAISSANCE_MODE selects author or verify.
GS_RECONNAISSANCE_RESULT selects the JSON evidence file.
"""

import json
import math
import os
from pathlib import Path
import time
import traceback

import unreal


MAP_ROOT = '/Game/Maps/TestMaps'
DATA_ROOT = '/Game/Data/DataAssets/Expeditions'
TEMPLATE = f'{MAP_ROOT}/RescueLiora'
GATHERING_SOURCE = f'{MAP_ROOT}/ResourceGathering'
SURVEY_MAP = f'{MAP_ROOT}/ReconnaissanceBorderland'
GATHERING_MAP = f'{MAP_ROOT}/ResourceGatheringBorderland'
SURVEY_DEFINITION = f'{DATA_ROOT}/DA_Expedition_ReconnaissanceBorderland'
GATHERING_DEFINITION = f'{DATA_ROOT}/DA_Expedition_ResourceGatheringBorderland'
SURVEY_ID = 'Reconnaissance.Borderland'
GATHERING_ID = 'ResourceGathering.Borderland'
ROOM_CELLS = {'Start': (-3, 0), 'Approach': (-2, 0), 'EarlyHub': (-1, 0),
              'LandmarkOne': (0, 0), 'Traverse': (0, 1), 'LandmarkTwo': (1, 1), 'Final': (2, 1)}
LINKS = list(zip(ROOM_CELLS, list(ROOM_CELLS)[1:]))
GATE_LINK = LINKS[-1]
LANDMARK_ROOMS = {'First': 'LandmarkOne', 'Second': 'LandmarkTwo'}
SPAN = 2400
AXES = ((1, 0), (0, 1), (-1, 0), (0, -1))
SIDES = ('East', 'North', 'West', 'South')
TEMPLATES = {'End': (0,), 'Straight': (0, 2), 'Turn': (1, 2)}

ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
NAV = unreal.NavigationSystemV1
V = unreal.Vector

MODE = os.environ.get('GS_RECONNAISSANCE_MODE', 'verify')
RESULT = Path(os.environ.get('GS_RECONNAISSANCE_RESULT', str(Path(unreal.Paths.project_saved_dir())
    / 'RegionsAndReconnaissance/20C/AuthorResult.json')))
REPORT = {'mode': MODE, 'survey_map': SURVEY_MAP, 'gathering_map': GATHERING_MAP}


def props(obj, **values):
    for key, value in values.items():
        obj.set_editor_property(key, value)


def asset(path):
    result = ASSETS.load_asset(path)
    assert result, path
    return result


def bp(path):
    result = ASSETS.load_blueprint_class(path)
    assert result, path
    return result


def level(path):
    assert LEVELS.load_level(path, unreal.LevelEditorUnsavedChangesPolicy.DISCARD), path
    world = EDITOR.get_editor_world()
    assert world.get_path_name() == f"{path}.{path.rsplit('/', 1)[-1]}", path
    return world


def from_template(path, template):
    if ASSETS.does_asset_exist(path):
        return level(path)
    assert LEVELS.new_level_from_template(path, template), path
    world = EDITOR.get_editor_world()
    assert world.get_path_name() == f"{path}.{path.rsplit('/', 1)[-1]}", path
    return world


def only(cls):
    found = [actor for actor in ACTORS.get_all_level_actors() if isinstance(actor, cls)]
    assert len(found) == 1, (cls, [actor.get_actor_label() for actor in found])
    return found[0]


def spawn(cls, label, position, yaw=0):
    actor = ACTORS.spawn_actor_from_class(cls, position, unreal.Rotator(yaw=yaw))
    assert actor, label
    actor.set_actor_label(label)
    actor.set_folder_path('Reconnaissance')
    return actor


def rid(suffix):
    return f'{SURVEY_ID}.{suffix}'


def pos(room):
    x, y = ROOM_CELLS[room]
    return V(x * SPAN, y * SPAN, 0)


def side(first, second):
    x, y = ROOM_CELLS[first]
    nx, ny = ROOM_CELLS[second]
    return AXES.index((nx - x, ny - y))


def fit(sides):
    for name, defaults in TEMPLATES.items():
        for turns in range(4):
            if {(index + turns) % 4 for index in defaults} == sides:
                return name, turns
    raise ValueError(f'No room module for openings {sides}')


def move_group(anchor, companions, position):
    delta = position - anchor.get_actor_location()
    for actor, target in [(item, item.get_actor_location() + delta) for item in (anchor, *companions)]:
        actor.set_actor_location(target, False, False)


def shape(label, mesh, point, size, material, yaw=0):
    actor = spawn(unreal.StaticMeshActor, label, point, yaw)
    component = actor.static_mesh_component
    assert component.set_static_mesh(asset(f'/Engine/BasicShapes/{mesh}')), label
    actor.set_actor_scale3d(V(*(length / 100 for length in size)))
    component.set_material(0, material)
    component.set_collision_profile_name('NoCollision')
    props(component, can_ever_affect_navigation=False, cast_shadow=False)
    return actor


def make_wave_entrances(open_sides):
    result = []
    for axis, (x, y) in enumerate(AXES):
        if axis in open_sides:
            continue
        yaw = (axis * 90 + 180) % 360
        slots = [unreal.Transform(location=V(x * 930 - y * offset, y * 930 + x * offset, 88),
                                  rotation=unreal.Rotator(yaw=yaw))
                 for offset in (-325, -195, -65, 65, 195, 325)]
        result.append(unreal.GirlSaviorWaveEntrance(entrance_id=f'{SIDES[axis]}Bank',
            approach_direction=V(-x, -y, 0), slots=slots))
    return result


def build_survey_world():
    world = from_template(SURVEY_MAP, TEMPLATE)
    placed_actors = ACTORS.get_all_level_actors()
    labels = {actor.get_actor_label(): actor for actor in placed_actors}
    encounter = only(unreal.GirlSaviorCombatEncounter)
    route = only(unreal.GirlSaviorExpeditionRoute)
    recast = only(unreal.RecastNavMesh)
    keep_labels = ('SupplyVault_Directional', 'SupplyVault_SkyFill', 'SupplyVault_FixedExposure',
                   'SupplyVault_PlayerStart', 'SupplyVault_SafePocket', 'SupplyVault_NavBounds',
                   'SupplyVault_SafeNavExclusion', 'SupplyVault_SafeProjectilePanel', 'SupplyVault_EarlyExitMark',
                   'SupplyVault_EarlyExitLight', 'SupplyVault_FinalExitMark', 'SupplyVault_FinalExitLight')
    keep = {encounter, route, only(unreal.GirlSaviorCombatFeedbackPresenter), recast,
            route.early_extraction, route.final_extraction, *(labels[name] for name in keep_labels)}
    props(encounter, rooms=[], placed_enemies=[], placed_targets=[], waves_enabled=True)
    assert encounter.wave_settings
    props(route, mission_id=SURVEY_ID, rescue_portal=None, active_rescue_wave_profile=None,
          campfire=None, upgrade_catalog=None, generated_assembly_catalog=None,
          fixed_rescue_route=unreal.GirlSaviorFixedRescueRouteBindings(),
          fixed_resource_gathering_route=unreal.GirlSaviorFixedResourceGatheringRouteBindings(),
          fixed_reconnaissance_route=unreal.GirlSaviorFixedReconnaissanceRouteBindings(),
          loot_caches=[], checkpoint_landmarks={},
          navigation_cue_class=bp('/Game/Blueprints/Expeditions/Navigation/BP_ExpeditionNavigationCue'))
    for actor in sorted(placed_actors, key=lambda item: item.get_attach_parent_actor() is None):
        if actor not in keep and not isinstance(actor, (unreal.WorldSettings, unreal.LevelScriptActor)):
            assert ACTORS.destroy_actor(actor), actor.get_name()

    move_group(labels['SupplyVault_SafePocket'], [labels[name] for name in ('SupplyVault_PlayerStart',
        'SupplyVault_SafeNavExclusion', 'SupplyVault_SafeProjectilePanel')], pos('Start') + V(-805, 0, 100))
    nav_bounds = labels['SupplyVault_NavBounds']
    _, bounds_extent = nav_bounds.get_actor_bounds(False)
    scale = nav_bounds.get_actor_scale3d()
    nav_bounds.set_actor_scale3d(V(scale.x * 7500 / bounds_extent.x, scale.y * 3750 / bounds_extent.y,
                                  scale.z * 420 / bounds_extent.z))
    nav_bounds.set_actor_location(V(-1200, 1200, 40), False, False)
    props(recast, runtime_generation=unreal.RuntimeGenerationType.DYNAMIC)
    for room, point, name in [('EarlyHub', route.early_extraction, 'Early'), ('Final', route.final_extraction, 'Final')]:
        move_group(point, [labels[f'SupplyVault_{name}ExitMark'], labels[f'SupplyVault_{name}ExitLight']],
                   pos(room) + V(270, 320, 90))
        props(point, source_id=rid(f'Exit.{name}'))

    open_sides = {name: set() for name in ROOM_CELLS}
    for first, second in LINKS:
        open_sides[first].add(side(first, second))
        open_sides[second].add(side(second, first))
    modules, rooms, orientations = {}, {}, {}
    classes = {name: bp(f'/Game/Blueprints/Expeditions/Rooms/BP_RescueRoom{name}') for name in TEMPLATES}
    wave_profiles = {'Approach': 'IntroPursuer', 'Traverse': 'RepeatShooter'}
    for name, sides in open_sides.items():
        template, turns = fit(sides)
        module = spawn(classes[template], f'{name} Module', pos(name), turns * 90)
        combat = spawn(unreal.GirlSaviorCombatRoom, f'{name} Combat bounds', pos(name))
        combat.volume.set_box_extent(V(1199, 1199, 320), False)
        camera = spawn(unreal.GirlSaviorCameraRoomBounds, f'{name} Camera bounds', pos(name))
        camera.membership_box.set_box_extent(V(1199, 1199, 360), False)
        props(module, room_instance_id=rid(name), combat_room=combat)
        props(combat, room_id=rid(name), allows_reinforcements=name in wave_profiles)
        if name in wave_profiles:
            profile = asset(f'/Game/Data/DataAssets/Combat/DA_WaveProfile_Rescue{wave_profiles[name]}')
            props(combat, profile=profile, entrances=make_wave_entrances(sides))
        modules[name], rooms[name], orientations[name] = module, combat, turns

    connections, neighbors = [], {room: [] for room in ROOM_CELLS}
    for first, second in LINKS:
        final_gate = (first, second) == GATE_LINK
        key = rid('Gate.Final' if final_gate else f'Join.{first}.{second}')
        angle = side(first, second) * 90
        midpoint = (pos(first) + pos(second)) * 0.5
        if final_gate:
            insert = spawn(unreal.GirlSaviorCombatDoor, key, midpoint + V(0, 0, 150), angle)
            props(insert, starts_open=False)
            insert.bounds.set_box_extent(V(20, 170, 150), False)
            insert.set_open(False)
            props(insert.visual, component_tags=['CameraFade'], disallow_nanite=True)
            insert.visual.set_material(0, asset('/Game/Art/Materials/M_PrototypeCameraFade'))
            insert.visual.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA_OCCLUSION,
                                                            unreal.CollisionResponseType.ECR_OVERLAP)
        else:
            insert = spawn(unreal.TargetPoint, key, midpoint, angle)
            props(insert.root_component, mobility=unreal.ComponentMobility.STATIC)
        first_ref = unreal.GirlSaviorRoomOpeningRef(room_instance_id=rid(first),
            opening_id=SIDES[(side(first, second) - orientations[first]) % 4])
        second_ref = unreal.GirlSaviorRoomOpeningRef(room_instance_id=rid(second),
            opening_id=SIDES[(side(second, first) - orientations[second]) % 4])
        connections.append(unreal.GirlSaviorRoomConnection(connection_id=key, first=first_ref, second=second_ref,
            insert_kind=unreal.GirlSaviorRoomInsert.GATE if final_gate else unreal.GirlSaviorRoomInsert.ARCH,
            insert_actor=insert))
        neighbors[first].append(unreal.GirlSaviorRoomLink(room=rooms[second], door=insert if final_gate else None))
        neighbors[second].append(unreal.GirlSaviorRoomLink(room=rooms[first], door=insert if final_gate else None))
    for name, combat in rooms.items():
        props(combat, neighbors=neighbors[name])
    layout = spawn(unreal.GirlSaviorRoomConnectionLayout, 'Reconnaissance Layout', pos('LandmarkOne'))
    props(layout, standard=asset(f'{DATA_ROOT}/DA_ExpeditionRoomConnectionStandard'), rooms=list(modules.values()),
          connections=connections, wall_caps=[])

    landmarks, resume_markers = place_landmarks(route.early_extraction.get_actor_location())
    bindings = unreal.GirlSaviorFixedReconnaissanceRouteBindings()
    props(bindings, layout=layout, early_hub_room_id=rid('EarlyHub'), first_landmark_room_id=rid('LandmarkOne'),
          second_landmark_room_id=rid('LandmarkTwo'), final_gate_connection_id=rid('Gate.Final'),
          first_landmark=landmarks['First'], second_landmark=landmarks['Second'])
    props(route, fixed_reconnaissance_route=bindings, checkpoint_landmarks=resume_markers)
    props(encounter, rooms=list(rooms.values()))
    encounter.first_room_volume.set_relative_location(pos('Start') + V(-405, 0, 100), False, False)
    encounter.exit_volume.set_relative_location(pos('Final') + V(920, 680, 100), False, False)
    assert not (errors := list(layout.get_layout_validation_errors())), errors
    assert LEVELS.save_current_level(), SURVEY_MAP
    return world


def place_landmarks(early_exit_location):
    stone = asset('/Engine/BasicShapes/BasicShapeMaterial')
    signal = asset('/Game/Art/Materials/Expeditions/M_RescueBranchCue')
    landmarks, resume_markers = {}, {}
    for (name, room), note in zip(LANDMARK_ROOMS.items(), ('Triangle', 'Star')):
        anchor = pos(room) + V(-180, 90, 90)
        identity = rid(f'Marker.{name}')
        point = spawn(unreal.GirlSaviorExpeditionInteractionPoint, f'{name} Survey Point', anchor)
        props(point, source_id=identity, interaction_kind=unreal.GirlSaviorExpeditionInteractionKind.RECONNAISSANCE_LANDMARK)
        point.interaction_volume.set_box_extent(V(105, 90, 90), False)
        landmarks[name] = point
        resume_markers[identity] = unreal.Transform(location=anchor + V(-220, 0, 0))
        prop = anchor + V(40, 130, -90)
        if name == 'First':
            shape('Survey Pillar Base', 'Cylinder', prop + V(0, 0, 17), (160, 160, 34), stone)
            shape('Survey Pillar Shaft', 'Cylinder', prop + V(0, 0, 127), (77, 77, 185), stone)
            checked = shape('First Survey Confirmation', 'Cube', prop + V(0, 0, 226), (62, 62, 30), signal, 45)
        else:
            shape('Survey Stand Base', 'Cube', prop + V(0, 0, 16), (173, 125, 32), stone)
            shape('Survey Stand Top', 'Cube', prop + V(0, 0, 62), (141, 93, 52), stone)
            checked = shape('Second Survey Confirmation', 'Cylinder', prop + V(0, 0, 95), (92, 92, 15), signal)
        checked.set_actor_hidden_in_game(True)
        props(point, surveyed_marker=checked,
              landmark_activation_sound=asset(f'/Game/Audio/Expeditions/Puzzles/SW_Plate{note}'))
        shape(f'{name} Survey Approach Mark', 'Cube', anchor - V(20, 0, 85), (104, 35, 7), signal)
    retreat = pos('EarlyHub') + V(495, 60, 5)
    toward_exit = early_exit_location - retreat
    yaw_to_exit = math.atan2(toward_exit.y, toward_exit.x)
    sideways = V(-math.sin(yaw_to_exit), math.cos(yaw_to_exit), 0)
    for wing, offset, yaw in (('Left', -32, 45), ('Right', 32, -45)):
        shape(f'Early Exit Chevron {wing}', 'Cube', retreat + sideways * offset, (92, 20, 7), signal,
              math.degrees(yaw_to_exit) + yaw)
    return landmarks, resume_markers


def publish():
    gathering_world = from_template(GATHERING_MAP, GATHERING_SOURCE)
    props(only(unreal.GirlSaviorExpeditionRoute), mission_id=GATHERING_ID)
    assert LEVELS.save_current_level(), GATHERING_MAP
    gathering_source = f'{DATA_ROOT}/DA_Expedition_ResourceGathering'
    gathering = asset(GATHERING_DEFINITION) if ASSETS.does_asset_exist(GATHERING_DEFINITION) else (
        ASSETS.duplicate_asset(gathering_source, GATHERING_DEFINITION))
    assert gathering, GATHERING_DEFINITION
    gathering.modify()
    props(gathering, mission_id=GATHERING_ID, region_id='Abyss.Borderland', destination_map=gathering_world)
    assert ASSETS.save_loaded_asset(gathering, False), GATHERING_DEFINITION

    survey_world = level(SURVEY_MAP)
    if ASSETS.does_asset_exist(SURVEY_DEFINITION):
        survey = asset(SURVEY_DEFINITION)
    else:
        factory = unreal.DataAssetFactory()
        props(factory, data_asset_class=unreal.GirlSaviorExpeditionDefinition.static_class())
        survey = unreal.AssetToolsHelpers.get_asset_tools().create_asset(SURVEY_DEFINITION.rsplit('/', 1)[-1],
            DATA_ROOT, unreal.GirlSaviorExpeditionDefinition.static_class(), factory)
    assert survey, SURVEY_DEFINITION
    survey.modify()
    proof = unreal.GirlSaviorReconnaissanceSpec()
    props(proof, target_region_id='Abyss.Borderland', objective_id=rid('Survey'), first_landmark_id=rid('Marker.First'),
          second_landmark_id=rid('Marker.Second'), map_find_instance_id=rid('Map'))
    steps = [unreal.GirlSaviorExpeditionRoomStep(room_id=rid(room), rule=unreal.GirlSaviorExpeditionRoomRule.PASS_THROUGH)
             for room in ROOM_CELLS]
    props(survey, mode=unreal.GirlSaviorExpeditionMode.RECONNAISSANCE,
          route_topology=unreal.GirlSaviorExpeditionRouteTopology.LINEAR, mission_id=SURVEY_ID,
          region_id='Abyss.Start', display_name='Разведка Пограничья',
          description='Активируйте два ориентира и вынесите карту.', location_icon=gathering.location_icon,
          enemy_roles=[unreal.GirlSaviorEnemyRole.PURSUER, unreal.GirlSaviorEnemyRole.SHOOTER],
          destination_map=survey_world, rooms=steps, combat_loot_profile=gathering.combat_loot_profile, reconnaissance=proof)
    assert ASSETS.save_loaded_asset(survey, False), SURVEY_DEFINITION

    catalog = asset(f'{DATA_ROOT}/DA_ExpeditionCatalog')
    entries = [item for item in catalog.expeditions if item not in (survey, gathering)]
    catalog.modify()
    props(catalog, expeditions=[*entries, survey, gathering])
    assert ASSETS.save_loaded_asset(catalog, False), catalog.get_path_name()


def wait(seconds):
    until = time.monotonic() + seconds
    while time.monotonic() < until:
        yield


def verify_traversal(world, route, gate):
    capsule = unreal.get_default_object(bp('/Game/Blueprints/Combat/BP_CombatCharacter')).capsule_component
    radius = capsule.get_scaled_capsule_radius()
    half_height = capsule.get_scaled_capsule_half_height()
    profile = capsule.get_collision_profile_name()
    lift = V(0, 0, half_height + 2.5)

    def sweep(first, second):
        return unreal.SystemLibrary.capsule_trace_single_by_profile(world, first + lift, second + lift,
            radius, half_height, profile, False, [], unreal.DrawDebugTrace.NONE, True)

    def seam(first, second):
        center = (pos(first) + pos(second)) * 0.5
        step = (pos(second) - pos(first)) * (400 / SPAN)
        return center - step, center + step

    def path(first, second):
        endpoints = [NAV.project_point_to_navigation(world, point, None, None, V(55, 55, 153))
                     for point in (first, second)]
        if not all(endpoints) or any((projected.x - original.x) ** 2 + (projected.y - original.y) ** 2 > 55 ** 2
                                     for projected, original in zip(endpoints, (first, second))):
            return False
        result = NAV.find_path_to_location_synchronously(world, *endpoints)
        return bool(result and result.is_valid() and not result.is_partial())

    def check_seams(opened):
        for first, second in LINKS:
            a, b = seam(first, second)
            for point in (a, (a + b) * 0.5, b):
                floor = unreal.SystemLibrary.line_trace_single_by_profile(world, point + V(0, 0, 20),
                    point - V(0, 0, 20), profile, False, [gate], unreal.DrawDebugTrace.NONE, True)
                assert floor and floor.to_tuple()[7].z > 0.95 and abs(floor.to_tuple()[5].z - point.z) <= 2, (
                    first, second, 'floor')
            for start, finish in ((a, b), (b, a)):
                hit = sweep(start, finish)
                blocked = not opened and (first, second) == GATE_LINK
                assert (hit and hit.to_tuple()[9] == gate) if blocked else not hit, (first, second, opened, hit)

    def wait_nav(opened):
        until, next_build = time.monotonic() + 55, 0
        while time.monotonic() < until:
            locked = NAV.is_navigation_being_built_or_locked(world)
            failures = [f'{first}/{second}' for first, second in LINKS if any(path(a, b) != (opened or (first, second) != GATE_LINK)
                for a, b in (seam(first, second), seam(second, first)))]
            if not failures and not locked:
                return
            if not opened and not locked and time.monotonic() >= next_build:
                unreal.SystemLibrary.execute_console_command(world, 'BUILDPATHS')
                next_build = time.monotonic() + 8
            yield from wait(0.35)
        raise AssertionError(f'Navigation open={opened}, failed seams: {failures}')

    check_seams(False)
    yield from wait_nav(False)
    fixed = route.get_editor_property('fixed_reconnaissance_route')
    first = fixed.get_editor_property('first_landmark')
    second = fixed.get_editor_property('second_landmark')
    markers = route.get_editor_property('checkpoint_landmarks')
    for point in (first, second):
        resume = markers[point.source_id].translation
        assert not sweep(V(resume.x, resume.y, 0), V(resume.x, resume.y, 0)), point.source_id
        for target in (resume, point.get_actor_location()):
            early = route.early_extraction.get_actor_location()
            assert path(target, early) and path(early, target), point.source_id
        assert not path(point.get_actor_location(), route.final_extraction.get_actor_location()), point.source_id
    try:
        gate.set_open(True)
        check_seams(True)
        yield from wait_nav(True)
        assert path(second.get_actor_location(), route.final_extraction.get_actor_location())
    finally:
        gate.set_open(False)
    yield from wait_nav(False)
    REPORT.update(capsule=[radius, half_height], ordinary_seams=len(LINKS) - 1,
                  retreat_from=list(LANDMARK_ROOMS), gate_states=['closed', 'open', 'closed'])


def run():
    assert MODE in ('author', 'verify'), MODE
    if MODE == 'author':
        build_survey_world()
        publish()
    world = level(SURVEY_MAP)
    route = only(unreal.GirlSaviorExpeditionRoute)
    layout = only(unreal.GirlSaviorRoomConnectionLayout)
    gate = only(unreal.GirlSaviorCombatDoor)
    assert str(route.mission_id) == SURVEY_ID
    assert not (errors := list(layout.get_layout_validation_errors())), errors
    assert not gate.is_open()
    assert [str(room.room_id) for room in only(unreal.GirlSaviorCombatEncounter).rooms] == [rid(key) for key in ROOM_CELLS]
    arrows = [actor for actor in ACTORS.get_all_level_actors() if actor.get_actor_label().startswith('Early Exit Chevron')]
    assert len(arrows) == 2, arrows
    arrow_center = (arrows[0].get_actor_location() + arrows[1].get_actor_location()) * 0.5
    arrow_direction = arrows[0].get_actor_forward_vector() + arrows[1].get_actor_forward_vector()
    exit_direction = route.early_extraction.get_actor_location() - arrow_center
    assert arrow_direction.x * exit_direction.x + arrow_direction.y * exit_direction.y > 0, 'retreat arrow points away from exit'
    fixed = route.get_editor_property('fixed_reconnaissance_route')
    for field in ('first_landmark', 'second_landmark'):
        point = fixed.get_editor_property(field)
        assert point.get_editor_property('landmark_activation_sound'), point.source_id
        marker = point.get_editor_property('surveyed_marker')
        assert marker and marker.static_mesh_component.get_collision_profile_name() == 'NoCollision', point.source_id
    yield from verify_traversal(world, route, gate)
    if MODE == 'author':
        assert LEVELS.save_current_level(), SURVEY_MAP

    duplicate_world = level(GATHERING_MAP)
    duplicate_route = only(unreal.GirlSaviorExpeditionRoute)
    duplicate_layout = only(unreal.GirlSaviorRoomConnectionLayout)
    assert str(duplicate_route.mission_id) == GATHERING_ID
    assert duplicate_route.get_editor_property('fixed_resource_gathering_route').get_editor_property('layout') == duplicate_layout
    assert not (errors := list(duplicate_layout.get_layout_validation_errors())), errors
    local = [*duplicate_route.loot_caches, duplicate_route.early_extraction, duplicate_route.final_extraction,
             *duplicate_layout.rooms, *(connection.insert_actor for connection in duplicate_layout.connections)]
    assert all(actor.get_path_name().startswith(duplicate_world.get_path_name() + ':') for actor in local)
    camp = asset('/Game/Data/DataAssets/Camp/DA_CampPrototype')
    survey, gathering = asset(SURVEY_DEFINITION), asset(GATHERING_DEFINITION)
    assert list(camp.expedition_catalog.expeditions)[-2:] == [survey, gathering]
    for mission, path, region in ((survey, SURVEY_MAP, 'Abyss.Start'), (gathering, GATHERING_MAP, 'Abyss.Borderland')):
        assert str(mission.region_id) == region and mission.destination_map.get_path_name().split('.')[0] == path
    REPORT.update(rooms=list(ROOM_CELLS), local_gathering_actors=len(local), early_sign_toward_exit=True,
                  catalog=camp.expedition_catalog.get_path_name())


def tick(_):
    try:
        next(job)
        return
    except StopIteration:
        REPORT['passed'] = True
    except Exception:
        REPORT.update(passed=False, error=traceback.format_exc())
        unreal.log_error(REPORT['error'])
    unreal.unregister_slate_post_tick_callback(handle)
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)
    RESULT.parent.mkdir(parents=True, exist_ok=True)
    RESULT.write_text(json.dumps(REPORT, indent=2), encoding='utf-8')
    unreal.log(f'RECONNAISSANCE_20C passed={REPORT["passed"]} result={RESULT}')
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
job = run()
handle = unreal.register_slate_post_tick_callback(tick)
