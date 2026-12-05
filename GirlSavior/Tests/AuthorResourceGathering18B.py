"""Author the Resource Gathering map and validate the saved physical route.

Run in a dedicated ticking Editor with -ExecutePythonScript. Set
GS_GATHERING_VERIFY_ONLY=1 for cold readback, GS_GATHERING_RESULT to a report
path and GS_GATHERING_QUIT=1 to close the dedicated process.
"""

import itertools
import json
import os
from pathlib import Path
import time
import traceback

import unreal


MAP = '/Game/Maps/TestMaps/ResourceGathering'
TEMPLATE = '/Game/Maps/TestMaps/RescueLiora'
DATA = '/Game/Data/DataAssets/Expeditions'
MISSION_PATH = f'{DATA}/DA_Expedition_ResourceGathering'
MISSION_ID = 'ResourceGathering.Weapon'
PREFIX = 'ResourceGathering'
ROOM_CELLS = {
    'Entry': (-3, 0), 'Approach': (-2, 0), 'EarlyHub': (-1, 0), 'Fork': (0, 0),
    'Quiet': (0, 1), 'Risk': (1, 0), 'Merge': (1, 1), 'SharedCache': (2, 1), 'Final': (3, 1),
}
LINKS = [('Entry', 'Approach'), ('Approach', 'EarlyHub'), ('EarlyHub', 'Fork'),
         ('Fork', 'Quiet'), ('Fork', 'Risk'), ('Quiet', 'Merge'), ('Risk', 'Merge'),
         ('Merge', 'SharedCache'), ('SharedCache', 'Final')]
GATE_LINK = LINKS[-1]
SPAN = 2400
AXES = ((1, 0), (0, 1), (-1, 0), (0, -1))
SIDES = ('East', 'North', 'West', 'South')
TEMPLATES = {'End': (0,), 'Straight': (0, 2), 'Turn': (1, 2), 'Junction': (0, 1, 2)}
ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
NAV = unreal.NavigationSystemV1
V = unreal.Vector
RESULT = Path(os.environ.get('GS_GATHERING_RESULT', str(Path(unreal.Paths.project_saved_dir())
    / 'ResourceGathering/18B/AuthorResult.json')))
VERIFY_ONLY = os.environ.get('GS_GATHERING_VERIFY_ONLY') == '1'
REPORT = {'map': MAP, 'verify_only': VERIFY_ONLY}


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


def save_data(path, cls, **values):
    if ASSETS.does_asset_exist(path):
        data = asset(path)
    else:
        factory = unreal.DataAssetFactory()
        props(factory, data_asset_class=cls.static_class())
        folder, name = path.rsplit('/', 1)
        data = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, cls.static_class(), factory)
    assert isinstance(data, cls), path
    data.modify()
    props(data, **values)
    assert ASSETS.save_loaded_asset(data, False), path
    return data


def spawn(cls, label, position, yaw=0):
    actor = ACTORS.spawn_actor_from_class(cls, position, unreal.Rotator(yaw=yaw))
    assert actor, label
    actor.set_actor_label(label)
    actor.set_folder_path('Resource Gathering')
    return actor


def only(cls):
    found = [actor for actor in ACTORS.get_all_level_actors() if isinstance(actor, cls)]
    assert len(found) == 1, (cls, [actor.get_actor_label() for actor in found])
    return found[0]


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
    raise ValueError(f'No module for openings {sides}')


def rid(room):
    return f'{PREFIX}.{room}'


def award(material, count):
    return unreal.GirlSaviorMaterialAward(material_id=material, count=count)


def open_level(path):
    assert LEVELS.load_level(path, unreal.LevelEditorUnsavedChangesPolicy.DISCARD), path
    world = EDITOR.get_editor_world()
    assert world.get_path_name() == f"{path}.{path.rsplit('/', 1)[-1]}"
    return world


def make_rewards():
    shard, core = 'TwilightAlloyShard', 'HardenedCore'
    loot = f'{DATA}/Loot'
    source = asset(f'{loot}/DA_LootCache_Final')
    groups = {
        'Early': ('Ящик припасов', [award(shard, 2), award('BuildingMaterials', 4)], []),
        'Shared': ('Сундук экспедиции', [award(shard, 4), award(core, 1)], []),
        'Final': ('Финальный сундук', [award(shard, 4), award(core, 1)], list(source.random_material_pool)),
    }
    assert len(groups['Final'][2]) == 9
    return {key: save_data(f'{loot}/DA_LootCache_ResourceGathering{key}', unreal.GirlSaviorLootCacheDefinition,
                          display_name=title, fixed_awards=awards, random_material_pool=pool)
            for key, (title, awards, pool) in groups.items()}


def place_floor_sign(label, mesh, point, size, material):
    sign = spawn(unreal.StaticMeshActor, label, point)
    component = sign.static_mesh_component
    assert component.set_static_mesh(asset(f'/Engine/BasicShapes/{mesh}')), label
    sign.set_actor_scale3d(V(*(length / 100 for length in size)))
    component.set_material(0, material)
    component.set_collision_profile_name('NoCollision')
    props(component, can_ever_affect_navigation=False, cast_shadow=False)
    return sign


def build_level(rewards):
    if ASSETS.does_asset_exist(MAP):
        world = open_level(MAP)
    else:
        assert LEVELS.new_level_from_template(MAP, TEMPLATE), MAP
        world = EDITOR.get_editor_world()
        assert world.get_path_name() == MAP + '.ResourceGathering'
    labels = {actor.get_actor_label(): actor for actor in ACTORS.get_all_level_actors()}
    encounter = only(unreal.GirlSaviorCombatEncounter)
    route = only(unreal.GirlSaviorExpeditionRoute)
    presenter = only(unreal.GirlSaviorCombatFeedbackPresenter)
    recast = only(unreal.RecastNavMesh)
    keep_labels = ('SupplyVault_Directional', 'SupplyVault_SkyFill', 'SupplyVault_FixedExposure',
                   'SupplyVault_PlayerStart', 'SupplyVault_SafePocket', 'SupplyVault_NavBounds',
                   'SupplyVault_SafeNavExclusion', 'SupplyVault_SafeProjectilePanel', 'SupplyVault_EarlyExitMark',
                   'SupplyVault_EarlyExitLight', 'SupplyVault_FinalExitMark', 'SupplyVault_FinalExitLight')
    keep = {encounter, route, presenter, recast, route.early_extraction, route.final_extraction,
            *(labels[name] for name in keep_labels)}
    props(encounter, rooms=[], placed_enemies=[], placed_targets=[], waves_enabled=False, wave_settings=None)
    props(route, mission_id=MISSION_ID, rescue_portal=None, active_rescue_wave_profile=None, campfire=None,
          upgrade_catalog=None, fixed_rescue_route=unreal.GirlSaviorFixedRescueRouteBindings(), loot_caches=[],
          navigation_cue_class=bp('/Game/Blueprints/Expeditions/Navigation/BP_ExpeditionNavigationCue'))
    for actor in sorted(labels.values(), key=lambda item: item.get_attach_parent_actor() is None):
        if actor not in keep and not isinstance(actor, (unreal.WorldSettings, unreal.LevelScriptActor)):
            assert ACTORS.destroy_actor(actor), actor.get_name()

    def move_group(anchor, companions, position):
        delta = position - anchor.get_actor_location()
        for actor, target in [(item, item.get_actor_location() + delta) for item in (anchor, *companions)]:
            actor.set_actor_location(target, False, False)

    move_group(labels['SupplyVault_SafePocket'], [labels[name] for name in ('SupplyVault_PlayerStart',
        'SupplyVault_SafeNavExclusion', 'SupplyVault_SafeProjectilePanel')], pos('Entry') + V(-805, 0, 100))
    nav_bounds = labels['SupplyVault_NavBounds']
    _, bounds_extent = nav_bounds.get_actor_bounds(False)
    scale = nav_bounds.get_actor_scale3d()
    nav_bounds.set_actor_scale3d(V(scale.x * 8650 / bounds_extent.x, scale.y * 3750 / bounds_extent.y,
                                  scale.z * 420 / bounds_extent.z))
    nav_bounds.set_actor_location(V(0, 1200, 40), False, False)
    props(recast, runtime_generation=unreal.RuntimeGenerationType.DYNAMIC)
    for room, point, label in [('EarlyHub', route.early_extraction, 'Early'), ('Final', route.final_extraction, 'Final')]:
        move_group(point, [labels[f'SupplyVault_{label}ExitMark'], labels[f'SupplyVault_{label}ExitLight']],
                   pos(room) + V(270, 320, 90))
        props(point, source_id=rid(f'Exit.{label}'))

    open_sides = {name: set() for name in ROOM_CELLS}
    for first, second in LINKS:
        open_sides[first].add(side(first, second))
        open_sides[second].add(side(second, first))
    modules, rooms, orientations = {}, {}, {}
    module_classes = {name: bp(f'/Game/Blueprints/Expeditions/Rooms/BP_RescueRoom{name}') for name in TEMPLATES}
    for room, sides in open_sides.items():
        name, turns = fit(sides)
        module = spawn(module_classes[name], f'{room} Module', pos(room), turns * 90)
        combat = spawn(unreal.GirlSaviorCombatRoom, f'{room} Combat bounds', pos(room))
        combat.volume.set_box_extent(V(1199, 1199, 320), False)
        camera = spawn(unreal.GirlSaviorCameraRoomBounds, f'{room} Camera bounds', pos(room))
        camera.membership_box.set_box_extent(V(1199, 1199, 360), False)
        props(module, room_instance_id=rid(room), combat_room=combat)
        props(combat, room_id=rid(room), allows_reinforcements=False)
        modules[room], rooms[room], orientations[room] = module, combat, turns

    connections, neighbors = [], {room: [] for room in ROOM_CELLS}
    for first, second in LINKS:
        is_gate = (first, second) == GATE_LINK
        key = rid('Gate.Final' if is_gate else f'Join.{first}.{second}')
        angle = side(first, second) * 90
        midpoint = (pos(first) + pos(second)) * 0.5
        if is_gate:
            gate = spawn(unreal.GirlSaviorCombatDoor, key, midpoint + V(0, 0, 150), angle)
            props(gate, starts_open=False)
            gate.bounds.set_box_extent(V(20, 170, 150), False)
            gate.set_open(False)
            props(gate.visual, component_tags=['CameraFade'], disallow_nanite=True)
            gate.visual.set_material(0, asset('/Game/Art/Materials/M_PrototypeCameraFade'))
            gate.visual.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA_OCCLUSION,
                                                          unreal.CollisionResponseType.ECR_OVERLAP)
            insert = gate
        else:
            insert = spawn(unreal.TargetPoint, key, midpoint, angle)
            props(insert.root_component, mobility=unreal.ComponentMobility.STATIC)
        first_ref = unreal.GirlSaviorRoomOpeningRef(room_instance_id=rid(first),
            opening_id=SIDES[(side(first, second) - orientations[first]) % 4])
        second_ref = unreal.GirlSaviorRoomOpeningRef(room_instance_id=rid(second),
            opening_id=SIDES[(side(second, first) - orientations[second]) % 4])
        connections.append(unreal.GirlSaviorRoomConnection(connection_id=key, first=first_ref, second=second_ref,
            insert_kind=unreal.GirlSaviorRoomInsert.GATE if is_gate else unreal.GirlSaviorRoomInsert.ARCH,
            insert_actor=insert))
        neighbors[first].append(unreal.GirlSaviorRoomLink(room=rooms[second], door=insert if is_gate else None))
        neighbors[second].append(unreal.GirlSaviorRoomLink(room=rooms[first], door=insert if is_gate else None))
    for room, combat in rooms.items():
        props(combat, neighbors=neighbors[room])
    layout = spawn(unreal.GirlSaviorRoomConnectionLayout, 'Resource Gathering Layout', pos('Fork'))
    props(layout, standard=asset(f'{DATA}/DA_ExpeditionRoomConnectionStandard'), rooms=list(modules.values()),
          connections=connections, wall_caps=[])
    bindings = unreal.GirlSaviorFixedResourceGatheringRouteBindings()
    props(bindings, layout=layout, entry_room_id=rid('Entry'),
        early_hub_room_id=rid('EarlyHub'), fork_room_id=rid('Fork'), quiet_branch_room_id=rid('Quiet'),
        risk_branch_room_id=rid('Risk'), merge_room_id=rid('Merge'), shared_cache_room_id=rid('SharedCache'),
        final_room_id=rid('Final'), final_gate_connection_id=rid('Gate.Final'))

    caches = []
    marker = asset('/Game/Art/Materials/M_PrototypeCameraBoundary')
    cache_class = bp('/Game/Blueprints/Expeditions/Loot/BP_ExpeditionLootCache')
    for index, (key, room) in enumerate((('Early', 'EarlyHub'), ('Shared', 'SharedCache'), ('Final', 'Final')), 1):
        location = pos(room) + V(-285, -375, 0)
        cache = spawn(cache_class, f'{key} Cache', location)
        identity = rid(f'Cache.{key}')
        props(cache, source_id=identity, cache_id=identity, required_room_id=rid(room),
              cache_definition=rewards[key], requires_objective=key == 'Final')
        caches.append(cache)
        for bar in range(index if key != 'Final' else 1):
            shape = 'Cube' if key != 'Final' else 'Cylinder'
            place_floor_sign(f'{key} Cache Symbol {bar + 1}', shape, location + V(-55, -28 + bar * 50, 5),
                             (115, 28, 8) if shape == 'Cube' else (95, 95, 8), marker)
    for name, anchor, offset, shape in [('Quiet', 'Fork', V(0, 680, 6), 'Cylinder'),
                                        ('Risk', 'Fork', V(680, 0, 6), 'Cube')]:
        place_floor_sign(f'{name} Branch Sign', shape, pos(anchor) + offset, (155, 155, 8), marker)

    enemies = []
    for room, roles in [('Approach', [('Pursuer', -250, -360), ('Shooter', 450, 390)]),
                        ('Risk', [('Pursuer', -280, -300), ('Pursuer', 370, -100), ('Shooter', 410, 410)])]:
        bounds = spawn(unreal.TriggerBox, f'{room} Enemy Bounds', pos(room) + V(0, 0, 100))
        bounds.get_component_by_class(unreal.BoxComponent).set_box_extent(V(1199, 1199, 250), False)
        for slot, (role, x, y) in enumerate(roles, 1):
            enemy = spawn(bp(f'/Game/Blueprints/Combat/BP_Enemy{role}'), f'{room} {role} {slot}', pos(room) + V(x, y, 90))
            props(enemy, encounter=encounter, fixture_room_bounds=bounds,
                  tags=[*enemy.tags, f'CheckpointEnemy.{rid(room)}.{slot}'])
            enemies.append(enemy)
    props(route, fixed_resource_gathering_route=bindings, loot_caches=caches)
    props(encounter, rooms=list(rooms.values()), placed_enemies=enemies)
    encounter.first_room_volume.set_relative_location(pos('Entry') + V(-405, 0, 100), False, False)
    encounter.exit_volume.set_relative_location(pos('Final') + V(920, 680, 100), False, False)
    assert not (errors := list(layout.get_layout_validation_errors())), errors
    assert LEVELS.save_current_level(), MAP
    return world


def publish_definition():
    profile = asset(f'{DATA}/Loot/DA_CombatLoot_Weapon')
    icon = asset(f'{DATA}/DA_Expedition_HuntStonebreaker').location_icon
    settings = unreal.GirlSaviorResourceGatheringSpec()
    props(settings, objective_id=rid('OpenMarkedCaches'),
        early_target_cache_id=rid('Cache.Early'), shared_target_cache_id=rid('Cache.Shared'),
        objective_awards=[award('HardenedCore', 1), award('BuildingMaterials', 6), award('MountingAssembly', 1)])
    steps = [unreal.GirlSaviorExpeditionRoomStep(room_id=rid(room), rule=unreal.GirlSaviorExpeditionRoomRule.REWARD_ROOM
            if room == 'Final' else unreal.GirlSaviorExpeditionRoomRule.PASS_THROUGH) for room in ROOM_CELLS]
    mission = save_data(MISSION_PATH, unreal.GirlSaviorExpeditionDefinition,
        mode=unreal.GirlSaviorExpeditionMode.RESOURCE_GATHERING,
        route_topology=unreal.GirlSaviorExpeditionRouteTopology.FIXED_TWO_BRANCH_RESOURCE_GATHERING,
        mission_id=MISSION_ID, display_name='Сбор ресурсов', description='Откройте два отмеченных тайника.', location_icon=icon,
        enemy_roles=[unreal.GirlSaviorEnemyRole.PURSUER, unreal.GirlSaviorEnemyRole.SHOOTER],
        destination_map=asset(MAP), rooms=steps,
        combat_loot_profile=profile, resource_gathering=settings)
    catalog = asset(f'{DATA}/DA_ExpeditionCatalog')
    if mission not in list(catalog.expeditions):
        catalog.modify()
        props(catalog, expeditions=[*catalog.expeditions, mission])
        assert ASSETS.save_loaded_asset(catalog, False)


def wait(seconds):
    until = time.monotonic() + seconds
    while time.monotonic() < until:
        yield


def physical_checks(world, gate):
    hero = unreal.get_default_object(bp('/Game/Blueprints/Combat/BP_CombatCharacter')).capsule_component
    radius = hero.get_scaled_capsule_radius()
    half_height = hero.get_scaled_capsule_half_height()
    profile = hero.get_collision_profile_name()
    lift = V(0, 0, half_height + 2.5)
    no_draw = unreal.DrawDebugTrace.NONE

    def sweep(first, second):
        return unreal.SystemLibrary.capsule_trace_single_by_profile(world, first + lift, second + lift,
            radius, half_height, profile, False, [], no_draw, True)

    def seam(first, second):
        center = (pos(first) + pos(second)) * 0.5
        step = (pos(second) - pos(first)) * (400 / SPAN)
        return (center - step, center + step)

    for first, second in LINKS:
        a, b = seam(first, second)
        for point in (a, (a + b) * 0.5, b):
            hit = unreal.SystemLibrary.line_trace_single_by_profile(world, point + V(0, 0, 20), point - V(0, 0, 20),
                profile, False, [gate], no_draw, True)
            assert hit and hit.to_tuple()[7].z > 0.95 and abs(hit.to_tuple()[5].z - point.z) <= 2, (first, second, 'floor')
        for start, finish in ((a, b), (b, a)):
            hit = sweep(start, finish)
            assert (hit and hit.to_tuple()[9] == gate) if (first, second) == GATE_LINK else not hit, (first, second, hit)
    sealed = 0
    for first, second in itertools.combinations(ROOM_CELLS, 2):
        if (pos(first) - pos(second)).length() == SPAN and (first, second) not in LINKS and (second, first) not in LINKS:
            a, b = seam(first, second)
            assert sweep(a, b) and sweep(b, a), (first, second, 'sealed')
            sealed += 1

    def path(first, second):
        endpoints = [NAV.project_point_to_navigation(world, point, None, None, V(55, 55, 150)) for point in (first, second)]
        if not all(endpoints) or any((projected.x - original.x) ** 2 + (projected.y - original.y) ** 2 > 55 ** 2
                                     for projected, original in zip(endpoints, (first, second))):
            return None
        result = NAV.find_path_to_location_synchronously(world, *endpoints)
        # A complete path through the other branch cannot prove the tested seam.
        return bool(result and result.is_valid() and not result.is_partial()
                    and result.get_path_length() <= (endpoints[1] - endpoints[0]).length() + 550)

    def wait_nav(opened):
        until, next_build = time.monotonic() + 50, 0
        while time.monotonic() < until:
            failures = [f'{first}/{second}' for first, second in LINKS if any(path(a, b) != (opened or (first, second) != GATE_LINK)
                for a, b in (seam(first, second), seam(second, first)))]
            if not failures and not NAV.is_navigation_being_built_or_locked(world):
                return
            if not opened and not NAV.is_navigation_being_built_or_locked(world) and time.monotonic() >= next_build:
                unreal.SystemLibrary.execute_console_command(world, 'BUILDPATHS')
                next_build = time.monotonic() + 8
            yield from wait(0.35)
        raise AssertionError(f'Navigation open={opened}, failed seams: {failures}')

    yield from wait_nav(False)
    route = only(unreal.GirlSaviorExpeditionRoute)
    shared = next(cache for cache in route.loot_caches if str(cache.cache_id) == rid('Cache.Shared'))
    target_volume = shared.interaction_volume
    target = target_volume.get_world_location() + V(0, target_volume.get_scaled_box_extent().y * 0.45, 0)
    branch_edges = {branch: [('Fork', branch), (branch, 'Merge')] for branch in ('Quiet', 'Risk')}
    for branch, edges in branch_edges.items():
        itinerary = [('EarlyHub', 'Fork'), *edges, ('Merge', 'SharedCache')]
        waypoints = [point for edge in itinerary for point in seam(*edge)]
        waypoints.insert(0, route.early_extraction.get_actor_location())
        waypoints.append(target)
        assert all(path(a, b) and path(b, a) for a, b in zip(waypoints, waypoints[1:])), branch
    try:
        gate.set_open(True)
        a, b = seam(*GATE_LINK)
        assert not sweep(a, b) and not sweep(b, a), 'open gate blocks capsule'
        yield from wait_nav(True)
        assert path(target, route.final_extraction.get_actor_location())
    finally:
        gate.set_open(False)
    yield from wait_nav(False)
    REPORT.update(capsule=[radius, half_height], ordinary_seams=len(LINKS) - 1, sealed_contacts=sealed,
                  ingress_branches=list(branch_edges), retreat_branches=list(branch_edges), gate_states=['closed', 'open', 'closed'])


def run():
    if not VERIFY_ONLY:
        build_level(make_rewards())
        publish_definition()
    world = open_level(MAP)
    route = only(unreal.GirlSaviorExpeditionRoute)
    layout = only(unreal.GirlSaviorRoomConnectionLayout)
    gate = only(unreal.GirlSaviorCombatDoor)
    assert str(route.mission_id) == MISSION_ID
    assert not (errors := list(layout.get_layout_validation_errors())), errors
    assert not gate.is_open()
    camp = asset('/Game/Data/DataAssets/Camp/DA_CampPrototype')
    catalog = camp.expedition_catalog
    mission = asset(MISSION_PATH)
    assert catalog.expeditions[-1] == mission and str(mission.mission_id) == MISSION_ID
    assert mission.destination_map.get_path_name() == MAP + '.ResourceGathering'
    yield from physical_checks(world, gate)
    if not VERIFY_ONLY:
        assert LEVELS.save_current_level(), MAP
    open_level('/Game/Maps/Demo')
    open_level(MAP)
    assert not only(unreal.GirlSaviorCombatDoor).is_open(), 'saved gate reopened'
    REPORT.update(mission=mission.get_path_name(), catalog=catalog.get_path_name(), rooms=list(ROOM_CELLS), cold_gate_closed=True)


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
    unreal.log(f'RESOURCE_GATHERING_18B passed={REPORT["passed"]} result={RESULT}')
    if os.environ.get('GS_GATHERING_QUIT') == '1':
        unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
job = run()
handle = unreal.register_slate_post_tick_callback(tick)
