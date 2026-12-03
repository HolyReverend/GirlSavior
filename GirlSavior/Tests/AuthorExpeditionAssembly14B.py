"""Author and check Step 14B assets in a ticking Unreal Editor.

Run with -ExecutePythonScript=<absolute path>. GS_14B_VERIFY_ONLY=1 checks
existing packages. GS_14B_QUIT_EDITOR=1 is for a dedicated process.
"""

import hashlib
import itertools
import json
import math
import os
from pathlib import Path
import time
import traceback

import unreal


MAP_ROOT = "/Game/Maps/TestMaps"
SOURCE_MAP = f"{MAP_ROOT}/RescueLiora"
SHELL_MAP = f"{MAP_ROOT}/RescueLioraGenerated"
RELOAD_MAP = "/Game/Maps/Demo"
DATA_ROOT = "/Game/Data/DataAssets/Expeditions"
CATALOG_NAME = "DA_ExpeditionAssembly_RescueLiora"
CATALOG_PATH = f"{DATA_ROOT}/{CATALOG_NAME}"
STANDARD_PATH = f"{DATA_ROOT}/DA_ExpeditionRoomConnectionStandard"
FALLBACK_PATH = f"{DATA_ROOT}/DA_Expedition_RescueLiora"
MODULE_ROOT = "/Game/Blueprints/Expeditions/Rooms"
WAVE_ROOT = "/Game/Data/DataAssets/Combat"
MISSION, OBJECTIVE, REGION = "Rescue.Liora", "Liora", "Abyss"
GRID_STEP, ROOM_CELLS = 200, 12
ROOM_SPAN = GRID_STEP * ROOM_CELLS
DIRECTIONS = ("East", "North", "West", "South")
AXES = ((1, 0), (0, 1), (-1, 0), (0, -1))
TEMPLATES = {
    "End": ("East",),
    "Straight": ("West", "East"),
    "Turn": ("West", "North"),
    "Junction": ("West", "North", "East"),
}
START, EARLY, FORK = "Supply.Entry", f"{MISSION}.EarlyExit", f"{MISSION}.Fork"
APPROACH, ARENA, FINAL = f"{MISSION}.Approach", "Supply.Storage", "Supply.Cache"
POCKET = f"{MISSION}.Pocket"
FINAL_GATE = f"{MISSION}.Connection.FinalGate"
HOLDING_CENTER = (-10800, -4800, 0)
VERIFY_ONLY = os.environ.get("GS_14B_VERIFY_ONLY") == "1"
QUIT_EDITOR = os.environ.get("GS_14B_QUIT_EDITOR") == "1"

ASSETS = unreal.EditorAssetLibrary
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
NAV = unreal.NavigationSystemV1
V = unreal.Vector
RESULT = Path(os.environ.get("GS_14B_RESULT", str(
    Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))
    / "ExpeditionRoomSelection/14B/AuthorResult.json"
)))
REPORT = {"engine": unreal.SystemLibrary.get_engine_version(), "verify_only": VERIFY_ONLY, "maps": {}}


class Shape:
    def __init__(self, path_length):
        self.path_length = path_length
        self.shape_id = f"{MISSION}.Path{path_length}"
        self.map_path = f"{MAP_ROOT}/RescueLioraGenerated{path_length}Fixture"
        self.cells = {}
        self.slots = []
        self.links = []
        prefix = [
            self.slot(START, "Start", -3, -2),
            self.slot(f"{MISSION}.IntroPursuer", "TeachPursuer", -2, -2, teaching_threat_id="Pursuer"),
            self.slot(f"{MISSION}.IntroShooter", "TeachShooter", -1, -2, teaching_threat_id="Shooter"),
            self.slot(f"{MISSION}.IntroCharger", "TeachCharger", -1, -1, teaching_threat_id="Charger"),
            self.slot(EARLY, "EarlyExit", -2, -1),
            self.slot(FORK, "Fork", -2, 0),
        ]
        quiet = [
            self.slot(f"{MISSION}.QuietShooter", "RepeatShooter", -2, 1),
            self.slot(f"{MISSION}.QuietCharger", "RepeatCharger", -1, 1),
        ]
        risk = [
            self.slot(f"{MISSION}.RiskShooter", "RepeatShooter", -1, 0, risk_branch=True),
            self.slot(f"{MISSION}.RiskCharger", "RepeatCharger", 0, 0, risk_branch=True),
        ]
        common = []
        approach_x = 0
        if path_length == 12:
            common.append(self.slot(f"{MISSION}.SharedVariable", "Variable", 0, 1, late_stage=True))
            approach_x = 1
        common.extend([
            self.slot(APPROACH, "QuietApproach", approach_x, 1),
            self.slot(ARENA, "RescueArena", approach_x + 1, 1, objective_id=OBJECTIVE),
            self.slot(FINAL, "FinalExit", approach_x + 2, 1),
        ])
        self.paths = [prefix + quiet + common, prefix + risk + common]
        assert all(len(path) == path_length for path in self.paths)
        main_edges = dict.fromkeys(edge for path in self.paths for edge in zip(path, path[1:]))
        for first, second in main_edges:
            self.link(first, second)
        self.witness_rooms = tuple(self.cells)
        self.witness_links = tuple(self.links)
        self.slot(POCKET, "Pocket", -2, 2)
        self.link(quiet[0], POCKET)

    def slot(self, slot_id, role_id, x, y, **details):
        assert (x, y) not in self.cells.values()
        self.cells[slot_id] = (x, y)
        row = dict(slot_id=slot_id, role_id=role_id, grid_center=unreal.IntPoint(x * ROOM_CELLS, y * ROOM_CELLS),
                   maximum_footprint=unreal.IntPoint(ROOM_CELLS, ROOM_CELLS), **details)
        if role_id not in ("Variable", "Pocket"):
            row["required_variant_id"] = f"{MISSION}.Variant.{role_id}"
        self.slots.append(row)
        return slot_id

    def link(self, first, second):
        self.sides(first, second)
        gated = (first, second) == (ARENA, FINAL)
        connection_id = FINAL_GATE if gated else f"{MISSION}.Connection.{suffix(first)}To{suffix(second)}"
        self.links.append(dict(connection_id=connection_id, first_slot_id=first, second_slot_id=second,
                               insert_kind=unreal.GirlSaviorRoomInsert.GATE if gated else unreal.GirlSaviorRoomInsert.ARCH))

    def sides(self, first, second):
        ax, ay = self.cells[first]
        bx, by = self.cells[second]
        axis = AXES.index((bx - ax, by - ay))
        return DIRECTIONS[axis], DIRECTIONS[(axis + 2) % 4]

    def position(self, slot_id, offset=(0, 0, 0)):
        x, y = self.cells[slot_id]
        return V(x * ROOM_SPAN + offset[0], y * ROOM_SPAN + offset[1], offset[2])

    def catalog_record(self):
        return unreal.GirlSaviorExpeditionAssemblyShape(
            shape_id=self.shape_id, path_length=self.path_length, pocket_slot_id=POCKET,
            slots=[unreal.GirlSaviorExpeditionAssemblySlot(**row) for row in self.slots],
            links=[unreal.GirlSaviorExpeditionAssemblyLink(**row) for row in self.links],
            primary_path=self.paths[0], alternate_path=self.paths[1],
        )


def suffix(room_id):
    return room_id.rsplit(".", 1)[-1]


def set_props(asset, **properties):
    for name, value in properties.items():
        asset.set_editor_property(name, value)


def load_asset(path):
    asset = ASSETS.load_asset(path)
    assert asset, path
    return asset


def load_world(package):
    assert LEVELS.load_level(package, unreal.LevelEditorUnsavedChangesPolicy.DISCARD), package
    world = EDITOR.get_editor_world()
    assert world.get_path_name() == f"{package}.{suffix(package.rsplit('/', 1)[-1])}"
    return world


def spawn(cls, label, position, yaw=0):
    actor = ACTORS.spawn_actor_from_class(cls, position, unreal.Rotator(yaw=yaw))
    assert actor, label
    actor.set_actor_label(label)
    return actor


def by_type(cls):
    matches = [actor for actor in ACTORS.get_all_level_actors() if isinstance(actor, cls)]
    assert len(matches) == 1, (cls, [actor.get_actor_label() for actor in matches])
    return matches[0]


def wait(seconds):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        yield


def move(actor, position):
    actor.set_actor_location(position, False, False)
    assert (actor.get_actor_location() - position).length() < 0.1, actor.get_actor_label()


def move_group(anchor, companions, position):
    delta = position - anchor.get_actor_location()
    destinations = [(actor, actor.get_actor_location() + delta) for actor in [anchor, *companions]]
    for actor, destination in destinations:
        move(actor, destination)


def template_id(key):
    return f"Rescue.Room.{key}"


def load_templates():
    classes = {}
    records = []
    for key, sides in TEMPLATES.items():
        module_class = ASSETS.load_blueprint_class(f"{MODULE_ROOT}/BP_RescueRoom{key}")
        assert module_class, key
        defaults = unreal.get_default_object(module_class)
        assert isinstance(defaults, unreal.GirlSaviorExpeditionRoomModule), key
        assert str(defaults.template_id) == template_id(key), key
        assert (defaults.footprint_in_grid_steps.x, defaults.footprint_in_grid_steps.y) == (ROOM_CELLS, ROOM_CELLS)
        assert list(defaults.allowed_yaw_quarter_turns) == [0, 1, 2, 3], key
        assert tuple(str(opening.opening_id) for opening in defaults.openings) == sides, key
        assert [tuple(str(name) for name in item.opening_ids) for item in defaults.allowed_active_opening_sets] == [sides]
        classes[key] = module_class
        records.append(unreal.GirlSaviorExpeditionAssemblyTemplate(
            template_id=template_id(key), region_id=REGION, module_class=module_class,
            footprint_in_grid_steps=defaults.footprint_in_grid_steps,
            allowed_yaw_quarter_turns=defaults.allowed_yaw_quarter_turns,
            openings=defaults.openings, allowed_active_opening_sets=defaults.allowed_active_opening_sets,
        ))
    return classes, records


def fit_template(sides):
    for key, openings in TEMPLATES.items():
        for turns in range(4):
            if {DIRECTIONS[(DIRECTIONS.index(side) + turns) % 4] for side in openings} == sides:
                return key, turns
    raise ValueError(f"No approved active opening set for {sorted(sides)}")


def opening_id(world_side, turns):
    return DIRECTIONS[(DIRECTIONS.index(world_side) - turns) % 4]


def wave_profile(name):
    return load_asset(f"{WAVE_ROOT}/DA_WaveProfile_Rescue{name}")


ROLE_PROFILES = {
    "TeachPursuer": "IntroPursuer", "TeachShooter": "IntroShooter", "TeachCharger": "IntroCharger",
    "RepeatShooter": "RepeatShooter", "RepeatCharger": "RepeatCharger",
    "EarlyExit": "Quiet", "Fork": "Quiet", "QuietApproach": "Quiet",
    "RescueArena": "Quiet", "FinalExit": "Quiet", "Variable": "RepeatShooter",
}


def catalog_variants():
    content = unreal.GirlSaviorExpeditionRoomContentType
    mode = unreal.GirlSaviorExpeditionWaveMode
    specs = [
        ("Start", "Start", ("End",), None, mode.AUTHORED, ()),
        ("TeachPursuer", "TeachPursuer", ("Straight",), "IntroPursuer", mode.AUTHORED, ()),
        ("TeachShooter", "TeachShooter", ("Turn",), "IntroShooter", mode.AUTHORED, ("Pursuer",)),
        ("TeachCharger", "TeachCharger", ("Turn",), "IntroCharger", mode.AUTHORED, ("Pursuer", "Shooter")),
        ("EarlyExit", "EarlyExit", ("Turn",), "Quiet", mode.QUIET, ()),
        ("Fork", "Fork", ("Junction",), "Quiet", mode.QUIET, ()),
        ("RepeatShooter", "RepeatShooter", ("Turn", "Straight", "Junction"), "RepeatShooter", mode.ORDINARY, ("Pursuer", "Shooter")),
        ("RepeatCharger", "RepeatCharger", ("Turn", "Straight"), "RepeatCharger", mode.ORDINARY, ("Pursuer", "Charger")),
        ("QuietApproach", "QuietApproach", ("Straight", "Junction"), "Quiet", mode.QUIET, ()),
        ("RescueArena", "RescueArena", ("Straight",), "Quiet", mode.AUTHORED, ()),
        ("FinalExit", "FinalExit", ("End",), "Quiet", mode.QUIET, ()),
        ("VariableQuiet", "Variable", ("Junction",), "Quiet", mode.QUIET, ()),
        ("VariableShooter", "Variable", ("Junction",), "RepeatShooter", mode.ORDINARY, ("Pursuer", "Shooter")),
        ("PocketQuiet", "Pocket", ("End",), None, mode.AUTHORED, ()),
    ]
    variants = []
    for name, role, keys, profile, wave_mode, known in specs:
        ordinary = wave_mode == mode.ORDINARY or role.startswith("Teach")
        # Two banks occupy closed walls. Starters and refuges have no reinforcement banks.
        has_waves = profile is not None
        rescue_settings = {
            "active_rescue_wave_profile": wave_profile("FixedActive"),
            "closed_gate_approaches": 2,
        } if role == "RescueArena" else {}
        variants.append(unreal.GirlSaviorExpeditionAssemblyVariant(
            variant_id=f"{MISSION}.Variant.{name}", family_id=f"{MISSION}.Family.{role}",
            type=content.ORDINARY if ordinary else content.QUIET, tier=1,
            template_ids=[template_id(key) for key in keys], allowed_slot_roles=[role],
            required_known_threat_ids=list(known), pursuing_threat_ids=["Pursuer"] if has_waves else [],
            usable_approaches=2 if has_waves else 0, minimum_usable_approaches=1 if has_waves else 0,
            room_capacity=8 if has_waves else 0, approach_capacity=4 if has_waves else 0,
            wave_profile=wave_profile(profile) if profile else None, wave_mode=wave_mode, **rescue_settings,
        ))
    return variants


def save_catalog(shell_world, shapes, templates):
    if ASSETS.does_asset_exist(CATALOG_PATH):
        catalog = load_asset(CATALOG_PATH)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.GirlSaviorExpeditionAssemblyCatalog.static_class())
        catalog = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            CATALOG_NAME, DATA_ROOT, unreal.DataAsset, factory)
    assert isinstance(catalog, unreal.GirlSaviorExpeditionAssemblyCatalog), CATALOG_PATH
    catalog.modify()
    set_props(catalog, mission_id=MISSION, objective_id=OBJECTIVE, region_id=REGION, revision=1,
              standard=load_asset(STANDARD_PATH), destination_map=shell_world,
              fallback_definition=load_asset(FALLBACK_PATH), shapes=[shape.catalog_record() for shape in shapes],
              templates=templates, variants=catalog_variants())
    validate_catalog(catalog, shapes)
    assert ASSETS.save_loaded_asset(catalog, False), CATALOG_PATH


def validate_catalog(catalog, shapes):
    errors = list(catalog.get_assembly_validation_errors())
    assert not errors, errors
    assert str(catalog.mission_id) == MISSION and str(catalog.objective_id) == OBJECTIVE
    assert str(catalog.region_id) == REGION and catalog.revision == 1
    assert sorted(shape.path_length for shape in catalog.shapes) == [shape.path_length for shape in shapes]
    REPORT["catalog"] = {"path": catalog.get_path_name(), "validation_errors": errors,
                         "shape_ids": [str(shape.shape_id) for shape in catalog.shapes],
                         "template_ids": [str(module.template_id) for module in catalog.templates],
                         "variant_ids": [str(variant.variant_id) for variant in catalog.variants]}


def setup_route_copy(package, center):
    if ASSETS.does_asset_exist(package):
        world = load_world(package)
    else:
        assert LEVELS.new_level_from_template(package, SOURCE_MAP), package
        world = EDITOR.get_editor_world()
        assert world.get_path_name() == f"{package}.{package.rsplit('/', 1)[-1]}", world.get_path_name()
    labels = {actor.get_actor_label(): actor for actor in ACTORS.get_all_level_actors()}
    encounter = by_type(unreal.GirlSaviorCombatEncounter)
    route = by_type(unreal.GirlSaviorExpeditionRoute)
    presenter = by_type(unreal.GirlSaviorCombatFeedbackPresenter)
    keep_labels = [
        "SupplyVault_Directional", "SupplyVault_SkyFill", "SupplyVault_FixedExposure",
        "SupplyVault_PlayerStart", "SupplyVault_SafePocket", "SupplyVault_NavBounds",
        "SupplyVault_SafeNavExclusion", "SupplyVault_SafeProjectilePanel",
        "SupplyVault_EarlyExitMark", "SupplyVault_EarlyExitLight",
        "SupplyVault_FinalExitMark", "SupplyVault_FinalExitLight",
    ]
    kept = {labels[label] for label in keep_labels}
    kept.update([encounter, route, presenter, by_type(unreal.RecastNavMesh),
                 route.rescue_portal, route.early_extraction, route.final_extraction,
                 route.campfire, route.campfire.boundary, *route.campfire.egress_anchors, *route.loot_caches])
    cue_actors = {
        label: actor for label, actor in labels.items()
        if label.startswith("Rescue.Liora.Cue.") and package != SHELL_MAP
    }
    if package != SHELL_MAP:
        assert any("QuietRing" in label for label in cue_actors)
        assert any("RiskChest" in label for label in cue_actors)
    kept.update(cue_actors.values())
    fixed = route.get_editor_property("fixed_rescue_route")
    set_props(fixed, layout=None, entry_room_id="", early_exit_room_id="", fork_room_id="",
              quiet_branch_room_id="", risk_branch_room_id="", approach_room_id="", final_gate_connection_id="")
    set_props(route, fixed_rescue_route=fixed)
    set_props(encounter, rooms=[], placed_enemies=[], placed_targets=[], waves_enabled=False)
    discarded = [actor for actor in labels.values() if actor not in kept and not isinstance(actor, unreal.WorldSettings)]
    for actor in sorted(discarded, key=lambda actor: actor.get_attach_parent_actor() is None):
        label = actor.get_actor_label()
        assert ACTORS.destroy_actor(actor), label

    move_group(labels["SupplyVault_SafePocket"],
               [labels[name] for name in ("SupplyVault_PlayerStart", "SupplyVault_SafeNavExclusion",
                                          "SupplyVault_SafeProjectilePanel")], center + V(-805, 0, 100))
    nav_bounds = labels["SupplyVault_NavBounds"]
    _, bounds_extent = nav_bounds.get_actor_bounds(False)
    scale = nav_bounds.get_actor_scale3d()
    assert min(bounds_extent.x, bounds_extent.y, bounds_extent.z) > 0, bounds_extent
    nav_bounds.set_actor_scale3d(V(scale.x * 8550 / bounds_extent.x, scale.y * 6150 / bounds_extent.y,
                                  scale.z * 420 / bounds_extent.z))
    move(nav_bounds, V(0, 0, 40))
    set_props(by_type(unreal.RecastNavMesh), runtime_generation=unreal.RuntimeGenerationType.DYNAMIC)
    return world, labels, encounter, route, cue_actors


def spawn_box(label, position, dimensions, for_cover=False):
    actor = spawn(unreal.StaticMeshActor, label, position)
    mesh = actor.static_mesh_component
    assert mesh.set_static_mesh(load_asset("/Engine/BasicShapes/Cube")), label
    actor.set_actor_scale3d(V(*(length / 100 for length in dimensions)))
    mesh.set_collision_profile_name("BlockAll")
    mesh.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA_OCCLUSION,
                                           unreal.CollisionResponseType.ECR_IGNORE)
    if for_cover:
        for name in ("ECC_PAWN", "ECC_PROTOTYPE_PROJECTILE", "ECC_ENEMY_PROJECTILE", "ECC_COMBAT_OCCLUDER"):
            mesh.set_collision_response_to_channel(getattr(unreal.CollisionChannel, name),
                                                   unreal.CollisionResponseType.ECR_BLOCK)
    return actor


def place_camera(room_id, position):
    camera = spawn(unreal.GirlSaviorCameraRoomBounds, f"{room_id} Camera bounds", position)
    camera.membership_box.set_box_extent(V(1199, 1199, 360), False)
    return camera


def create_shell():
    world, labels, encounter, route, _ = setup_route_copy(SHELL_MAP, V(*HOLDING_CENTER))
    holding = V(*HOLDING_CENTER)
    spawn_box("Generated expedition holding floor", holding + V(0, 0, -20), (2400, 2400, 40))
    for side, (x, y) in zip(DIRECTIONS, AXES):
        sizes = (40, 2400, 350) if x else (2400, 40, 350)
        spawn_box(f"Generated expedition holding wall {side}", holding + V(x * 1180, y * 1180, 175), sizes)
    place_camera("Expedition Holding", holding)
    # Keep authored payload references at a staging depth until generated placement binds them.
    move_payloads(labels, route, V(0, 0, -4000), V(0, 0, -6000),
                  V(0, 0, -8000), V(0, 0, -10000), f"{MISSION}.RiskCharger")
    encounter.first_room_volume.set_relative_location(V(0, 0, -12000), False, False)
    encounter.exit_volume.set_relative_location(V(0, 0, -12000), False, False)
    assert LEVELS.save_current_level(), SHELL_MAP
    return world


def make_entrances(sides, at_early_exit):
    offsets = ([-875, -745, -615, -485], [485, 615, 745, 875])
    closed = [side for side in DIRECTIONS if side not in sides]
    banks = [(closed[min(index, len(closed) - 1)], bank) for index, bank in enumerate(offsets)]
    if at_early_exit:
        banks = [("West", [-885, -755, -625, -495]), ("South", [125, 255, 385, 515])]
    result = []
    for index, (side, bank) in enumerate(banks):
        axis = DIRECTIONS.index(side)
        nx, ny = AXES[axis]
        slots = [unreal.Transform(location=V(nx * 930 - ny * offset, ny * 930 + nx * offset, 88),
                                  rotation=unreal.Rotator(yaw=(axis * 90 + 180) % 360))
                 for offset in bank]
        result.append(unreal.GirlSaviorWaveEntrance(
            entrance_id=f"{side}Bank{index + 1}", approach_direction=V(-nx, -ny, 0), slots=slots))
    return result


def move_payloads(labels, route, early, arena, final, risk, risk_room_id):
    move_group(route.early_extraction, [labels[name] for name in ("SupplyVault_EarlyExitMark", "SupplyVault_EarlyExitLight")],
               early + V(260, 335, 90))
    move_group(route.final_extraction, [labels[name] for name in ("SupplyVault_FinalExitMark", "SupplyVault_FinalExitLight")],
               final + V(180, 0, 90))
    move(route.rescue_portal, arena + V(0, 0, 95))
    move_group(route.campfire, [route.campfire.boundary, *route.campfire.egress_anchors], early + V(630, -620, 90))
    cache_placements = {
        "Liora Construction Cache": (EARLY, early + V(-540, -635, 0)),
        "Liora Final Cache": (FINAL, final + V(405, -620, 0)),
        "Liora Risk Branch Cache": (risk_room_id, risk + V(570, -510, 0)),
    }
    assert {cache.get_actor_label() for cache in route.loot_caches} == set(cache_placements)
    for cache in route.loot_caches:
        room_id, position = cache_placements[cache.get_actor_label()]
        set_props(cache, required_room_id=room_id)
        move(cache, position)


def move_cues(shape, cues):
    new_fork = shape.position(FORK)
    new_merge = shape.position(shape.paths[0][8])
    old_merge = V(ROOM_SPAN, ROOM_SPAN, 0)
    for label, actor in cues.items():
        position = actor.get_actor_location()
        if "ReturnApproach" in label:
            move(actor, new_merge + (position - old_merge))
        elif "ReturnFork" in label:
            move(actor, new_fork + V(-position.y, position.x, position.z))
            rotation = actor.get_actor_rotation()
            rotation.yaw += 90
            actor.set_actor_rotation(rotation, False)
        else:
            move(actor, new_fork + position)


def attach_in_place(actor, parent):
    keep = unreal.AttachmentRule.KEEP_WORLD
    assert actor.attach_to_actor(parent, "", keep, keep, keep, False), actor.get_actor_label()


def build_witness(shape, classes):
    _, labels, encounter, route, cues = setup_route_copy(shape.map_path, shape.position(START))
    sides = {room_id: set() for room_id in shape.witness_rooms}
    for link in shape.witness_links:
        first, second = link["first_slot_id"], link["second_slot_id"]
        first_side, second_side = shape.sides(first, second)
        sides[first].add(first_side)
        sides[second].add(second_side)

    modules, rooms, orientations = {}, {}, {}
    roles = {slot["slot_id"]: slot["role_id"] for slot in shape.slots}
    for room_id, openings in sides.items():
        key, turns = fit_template(openings)
        orientations[room_id] = turns
        position = shape.position(room_id)
        module = spawn(classes[key], f"{room_id} Module", position, turns * 90)
        combat = spawn(unreal.GirlSaviorCombatRoom, f"{room_id} Combat bounds", position)
        combat.volume.set_box_extent(V(1199, 1199, 320), False)
        place_camera(room_id, position)
        set_props(module, room_instance_id=room_id, combat_room=combat)
        assert str(module.template_id) == template_id(key), room_id
        profile = ROLE_PROFILES.get(roles[room_id])
        set_props(combat, room_id=room_id, profile=wave_profile(profile) if profile else None,
                  allows_reinforcements=bool(profile),
                  entrances=make_entrances(openings, room_id == EARLY) if profile else [])
        for opening in module.openings:
            local = opening.entry_transform_local
            marker = spawn(unreal.TargetPoint, f"{room_id} Entry {opening.opening_id}",
                           module.get_actor_transform().transform_location(local.translation),
                           local.rotation.rotator().yaw + turns * 90)
            attach_in_place(marker, module)
        if roles[room_id] in ("TeachShooter", "RepeatShooter", "RescueArena"):
            for index, (x, y) in enumerate(((-380, -360), (400, 365))):
                cover = spawn_box(f"{room_id} Cover {index + 1}", position + V(x, y, 65), (250, 160, 130), True)
                attach_in_place(cover, module)
        modules[room_id], rooms[room_id] = module, combat

    connections = []
    neighbors = {room_id: [] for room_id in rooms}
    for link in shape.witness_links:
        first, second = link["first_slot_id"], link["second_slot_id"]
        first_side, second_side = shape.sides(first, second)
        angle = DIRECTIONS.index(first_side) * 90
        center = (shape.position(first) + shape.position(second)) * 0.5
        is_gate = link["connection_id"] == FINAL_GATE
        if is_gate:
            insert = spawn(unreal.GirlSaviorCombatDoor, FINAL_GATE, center + V(0, 0, 150), angle)
            set_props(insert, starts_open=False)
            insert.bounds.set_box_extent(V(20, 170, 150), False)
            insert.set_open(False)
            insert.visual.set_material(0, load_asset("/Game/Art/Materials/M_PrototypeCameraFade"))
            insert.visual.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA_OCCLUSION,
                                                             unreal.CollisionResponseType.ECR_OVERLAP)
            set_props(insert.visual, component_tags=["CameraFade"], disallow_nanite=True)
        else:
            insert = spawn(unreal.TargetPoint, link["connection_id"], center, angle)
            set_props(insert.root_component, mobility=unreal.ComponentMobility.STATIC)
        first_ref = unreal.GirlSaviorRoomOpeningRef(room_instance_id=first,
                                                    opening_id=opening_id(first_side, orientations[first]))
        second_ref = unreal.GirlSaviorRoomOpeningRef(room_instance_id=second,
                                                     opening_id=opening_id(second_side, orientations[second]))
        connections.append(unreal.GirlSaviorRoomConnection(
            connection_id=link["connection_id"], first=first_ref, second=second_ref,
            insert_kind=link["insert_kind"], insert_actor=insert))
        door = insert if is_gate else None
        neighbors[first].append(unreal.GirlSaviorRoomLink(room=rooms[second], door=door))
        neighbors[second].append(unreal.GirlSaviorRoomLink(room=rooms[first], door=door))
    for room_id, combat in rooms.items():
        set_props(combat, neighbors=neighbors[room_id])
    layout = spawn(unreal.GirlSaviorRoomConnectionLayout, "Generated Rescue Layout", shape.position(FORK))
    set_props(layout, standard=load_asset(STANDARD_PATH), rooms=list(modules.values()),
              connections=connections, wall_caps=[])
    set_props(encounter, rooms=list(rooms.values()))
    encounter.first_room_volume.set_relative_location(shape.position(START, (-405, 0, 100)), False, False)
    encounter.exit_volume.set_relative_location(shape.position(FINAL, (950, 730, 100)), False, False)
    risk_room = f"{MISSION}.RiskCharger"
    move_payloads(labels, route, shape.position(EARLY), shape.position(ARENA), shape.position(FINAL),
                  shape.position(risk_room), risk_room)
    move_cues(shape, cues)
    read_witness(shape)
    assert LEVELS.save_current_level(), shape.map_path


def read_route():
    route = by_type(unreal.GirlSaviorExpeditionRoute)
    encounter = by_type(unreal.GirlSaviorCombatEncounter)
    assert encounter.expedition_route == route and str(route.mission_id) == MISSION
    assert route.rescue_portal and route.early_extraction and route.final_extraction and route.campfire
    assert route.active_rescue_wave_profile and encounter.wave_settings
    assert route.get_editor_property("upgrade_catalog")
    assert not route.get_editor_property("fixed_rescue_route").get_editor_property("layout")
    by_type(unreal.GirlSaviorCombatFeedbackPresenter)
    return route, encounter


def read_shell(world):
    _, encounter = read_route()
    assert not encounter.rooms and not encounter.waves_enabled
    assert not any(isinstance(actor, unreal.GirlSaviorExpeditionRoomModule) for actor in ACTORS.get_all_level_actors())
    holding = by_type(unreal.PlayerStart).get_actor_location()
    assert (holding - V(*HOLDING_CENTER)).length() < 1200
    labels = {actor.get_actor_label(): actor for actor in ACTORS.get_all_level_actors()}
    assert labels["Generated expedition holding floor"].get_actor_enable_collision()
    assert all(labels[f"Generated expedition holding wall {side}"].get_actor_enable_collision()
               for side in DIRECTIONS)
    ward = labels["SupplyVault_SafePocket"]
    assert ward == encounter.safe_area and ward.starts_active and contains(ward.safe_volume, holding)
    camera = by_type(unreal.GirlSaviorCameraRoomBounds)
    assert (camera.get_actor_location() - V(*HOLDING_CENTER)).length() < 0.1
    assert by_type(unreal.RecastNavMesh).get_editor_property("runtime_generation") == unreal.RuntimeGenerationType.DYNAMIC
    nav = by_type(unreal.NavMeshBoundsVolume)
    center, extent = nav.get_actor_bounds(False)
    assert extent.x >= 8549 and extent.y >= 6149, (center, extent)
    REPORT["maps"][SHELL_MAP] = {"world": world.get_path_name(), "rooms": 0, "holding_spawn_cm": vector(holding),
                                  "navigation_extent_cm": vector(extent)}


def read_witness(shape):
    route, encounter = read_route()
    layout = by_type(unreal.GirlSaviorRoomConnectionLayout)
    gate = by_type(unreal.GirlSaviorCombatDoor)
    errors = list(layout.get_layout_validation_errors())
    assert not errors, (shape.map_path, errors)
    assert layout.standard == load_asset(STANDARD_PATH)
    modules = {str(room.room_instance_id): room for room in layout.rooms}
    connections = {str(link.connection_id): link for link in layout.connections}
    assert len(modules) == len(layout.rooms) and set(modules) == set(shape.witness_rooms)
    assert len(connections) == len(layout.connections) and set(connections) == {
        link["connection_id"] for link in shape.witness_links
    }
    for link in shape.witness_links:
        saved = connections[link["connection_id"]]
        assert (str(saved.first.room_instance_id), str(saved.second.room_instance_id)) == (
            link["first_slot_id"], link["second_slot_id"]), link
    assert len(encounter.rooms) == len(modules)
    assert all(room.combat_room in encounter.rooms and str(room.combat_room.room_id) == room_id
               for room_id, room in modules.items())
    for room_id, room in modules.items():
        assert (room.get_actor_location() - shape.position(room_id)).length() < 0.1, room_id
        assert room.template_id == unreal.get_default_object(room.get_class()).template_id, room_id
    gate_link = connections[FINAL_GATE]
    assert gate_link.insert_actor == gate and not gate.starts_open and not gate.is_open()
    assert (str(gate_link.first.room_instance_id), str(gate_link.second.room_instance_id)) == (ARENA, FINAL)
    for actor, room_id in ((route.early_extraction, EARLY), (route.campfire, EARLY),
                           (route.rescue_portal, ARENA), (route.final_extraction, FINAL)):
        position = actor.interaction_volume.get_world_location()
        assert contains(modules[room_id].combat_room.volume, position), (room_id, actor.get_actor_label(), position)
    start = by_type(unreal.PlayerStart).get_actor_location()
    assert contains(modules[START].combat_room.volume, start) and contains(encounter.safe_area.safe_volume, start)
    caches = {str(cache.required_room_id): cache for cache in route.loot_caches}
    assert set(caches) == {EARLY, FINAL, f"{MISSION}.RiskCharger"}
    for room_id, cache in caches.items():
        assert cache.cache_definition and cache.requires_objective == (room_id == FINAL), room_id
        assert contains(modules[room_id].combat_room.volume, cache.get_actor_location()), room_id
    REPORT["maps"][shape.map_path] = {"route_id": str(route.mission_id), "rooms": len(modules),
                                        "connections": len(connections), "paths": shape.paths,
                                        "gate_endpoints": [ARENA, FINAL], "validation_errors": errors}
    return route, layout, gate


def vector(value):
    return [round(value.x, 3), round(value.y, 3), round(value.z, 3)]


def contains(volume, point):
    local = unreal.MathLibrary.inverse_transform_location(volume.get_world_transform(), point)
    return all(abs(offset) <= extent + 0.1 for offset, extent in zip(
        vector(local), vector(volume.get_unscaled_box_extent())))


def nav_path(world, first, second):
    points = [NAV.project_point_to_navigation(world, point, None, None, V(55, 55, 150))
              for point in (first, second)]
    if any(point is None or math.hypot(point.x - source.x, point.y - source.y) > 50
           for point, source in zip(points, (first, second))):
        return None
    path = NAV.find_path_to_location_synchronously(world, *points)
    return list(path.path_points) if path and path.is_valid() and not path.is_partial() else []


def seam_points(shape, first, second):
    start, end = shape.position(first), shape.position(second)
    center = (start + end) * 0.5
    outward = (end - start) / ROOM_SPAN
    return center - outward * 400, center + outward * 400


def navigation_seam_failures(world, seams, expected_open):
    failures = []
    for connection_id, first, second, a, b in seams:
        for origin, target, start, end in ((first, second, a, b), (second, first, b, a)):
            path = nav_path(world, start, end)
            if path is None:
                reason = "endpoint projection failed"
            elif bool(path) != expected_open:
                reason = "no complete path" if expected_open else "closed gate has a complete path"
            else:
                continue
            failures.append({"connection_id": connection_id, "from": origin, "to": target, "reason": reason})
    return failures


def await_navigation(world, check_failures, description, map_result, rebuild=False):
    deadline = time.monotonic() + 40
    retry = 0
    while time.monotonic() < deadline:
        if not NAV.is_navigation_being_built_or_locked(world):
            if not check_failures():
                return
            if rebuild and time.monotonic() >= retry:
                unreal.SystemLibrary.execute_console_command(world, "BUILDPATHS")
                retry = time.monotonic() + 7
        yield from wait(0.35)
    failure = {
        "phase": description,
        "navigation_locked": NAV.is_navigation_being_built_or_locked(world),
        "seams": check_failures(),
    }
    map_result["navigation_readiness_failure"] = failure
    raise AssertionError(f"Navigation did not reach {description}: {failure}")


def verify_physical(world, shape, route, layout, gate):
    hero_class = ASSETS.load_blueprint_class("/Game/Blueprints/Combat/BP_CombatCharacter")
    capsule = unreal.get_default_object(hero_class).capsule_component
    radius = capsule.get_scaled_capsule_radius()
    half_height = capsule.get_scaled_capsule_half_height()
    offset = V(0, 0, half_height + 2.5)
    profile = capsule.get_collision_profile_name()
    no_draw = unreal.DrawDebugTrace.NONE

    def sweep(first, second):
        return unreal.SystemLibrary.capsule_trace_single_by_profile(
            world, first + offset, second + offset, radius, half_height, profile, False, [], no_draw, True)

    def floor_support(point):
        hit = unreal.SystemLibrary.line_trace_single_by_profile(
            world, point + V(0, 0, 20), point - V(0, 0, 20), profile, False, [gate], no_draw, True)
        return bool(hit and hit.to_tuple()[7].z > 0.95 and abs(hit.to_tuple()[5].z - point.z) <= 2)

    open_seams, gate_seams = [], []
    edges = [frozenset((link["first_slot_id"], link["second_slot_id"])) for link in shape.witness_links]
    for link in layout.connections:
        first, second = (str(ref.room_instance_id) for ref in (link.first, link.second))
        a, b = seam_points(shape, first, second)
        seam = (str(link.connection_id), first, second, a, b)
        (gate_seams if link.insert_actor == gate else open_seams).append(seam)
        assert all(floor_support(position) for position in (a, (a + b) * 0.5, b)), (first, second, "floor")
        for start, end in ((a, b), (b, a)):
            hit = sweep(start, end)
            if link.insert_actor == gate:
                assert hit and hit.to_tuple()[9] == gate, (first, second, "closed gate")
            else:
                assert not hit, (first, second, hit)

    sealed = []
    for first, second in itertools.combinations(shape.witness_rooms, 2):
        a, b = shape.cells[first], shape.cells[second]
        if abs(a[0] - b[0]) + abs(a[1] - b[1]) == 1 and frozenset((first, second)) not in edges:
            left, right = seam_points(shape, first, second)
            assert sweep(left, right) and sweep(right, left), (first, second, "sealed contact")
            sealed.append([first, second])

    assert len(gate_seams) == 1
    map_result = REPORT["maps"][shape.map_path]
    yield from await_navigation(
        world, lambda: (navigation_seam_failures(world, open_seams, True)
                        + navigation_seam_failures(world, gate_seams, False)),
        "closed gate and all ordinary seams", map_result, rebuild=True)
    for path in shape.paths:
        retreat = list(reversed(path[path.index(EARLY):path.index(ARENA) + 1]))
        waypoints = [point for edge in zip(retreat, retreat[1:]) for point in seam_points(shape, *edge)]
        waypoints.append(route.early_extraction.get_actor_location())
        assert all(nav_path(world, a, b) for a, b in zip(waypoints, waypoints[1:])), retreat
        ingress = path[:path.index(ARENA) + 1]
        entry_waypoints = [point for edge in zip(ingress, ingress[1:]) for point in seam_points(shape, *edge)]
        assert all(nav_path(world, a, b) for a, b in zip(entry_waypoints, entry_waypoints[1:])), ingress

    arena = next(module.combat_room for module in layout.rooms if str(module.room_instance_id) == ARENA)
    approach = seam_points(shape, APPROACH, ARENA)[1]
    spawn_points = [arena.get_actor_transform().transform_location(slot.translation)
                    for entrance in arena.entrances for slot in entrance.slots]
    supported = [point for point in spawn_points if floor_support(point - V(0, 0, half_height))
                 and not sweep(point - V(0, 0, half_height), point - V(0, 0, half_height - 1))
                 and nav_path(world, point, approach)]
    assert supported, (shape.map_path, "closed-gate arena reinforcement")

    try:
        gate.set_open(True)
        _, _, _, gate_a, gate_b = gate_seams[0]
        assert not sweep(gate_a, gate_b) and not sweep(gate_b, gate_a), (shape.map_path, "open gate collision")
        yield from await_navigation(world, lambda: navigation_seam_failures(world, gate_seams, True),
                                    "open gate", map_result)
        assert nav_path(world, shape.position(ARENA), route.final_extraction.get_actor_location()), "final exit unreachable"
    finally:
        gate.set_open(False)
    yield from await_navigation(world, lambda: navigation_seam_failures(world, gate_seams, False),
                                "reclosed gate", map_result)
    map_result.update(sealed_contacts=sealed, ingress_paths=2, closed_gate_retreat_paths=2,
                      supported_arena_spawn_points=len(supported), open_gate_paths=2,
                      ordinary_seam_paths=2 * len(open_seams))


def has_actor_label(label):
    return any(actor.get_actor_label() == label for actor in ACTORS.get_all_level_actors())


def fallback_hashes():
    content = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))
    paths = [(SOURCE_MAP, ".umap"), (FALLBACK_PATH, ".uasset")]
    paths.extend((f"{MODULE_ROOT}/BP_RescueRoom{key}", ".uasset") for key in TEMPLATES)
    return {package: hashlib.sha256((content / (package.removeprefix("/Game/") + extension))
                                    .read_bytes()).hexdigest() for package, extension in paths}


def run():
    assert not LEVELS.is_in_play_in_editor(), "Stop PIE before running this authoring script"
    dirty = unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
    assert not dirty, f"Start from a saved editor world: {[package.get_name() for package in dirty]}"
    shapes = [Shape(11), Shape(12)]
    classes, templates = load_templates()
    original_hashes = fallback_hashes()
    if not VERIFY_ONLY:
        shell = load_world(SHELL_MAP) if ASSETS.does_asset_exist(SHELL_MAP) else None
        if not shell or not has_actor_label("Generated expedition holding floor"):
            shell = create_shell()
        save_catalog(shell, shapes, templates)
        for shape in shapes:
            witness = load_world(shape.map_path) if ASSETS.does_asset_exist(shape.map_path) else None
            if not witness or not has_actor_label("Generated Rescue Layout"):
                build_witness(shape, classes)

    load_world(RELOAD_MAP)
    yield from wait(0.5)
    read_shell(load_world(SHELL_MAP))
    validate_catalog(load_asset(CATALOG_PATH), shapes)
    for shape in shapes:
        world = load_world(shape.map_path)
        yield from wait(1)
        route, layout, gate = read_witness(shape)
        yield from verify_physical(world, shape, route, layout, gate)
        load_world(RELOAD_MAP)
        yield from wait(0.5)
        load_world(shape.map_path)
        assert not by_type(unreal.GirlSaviorCombatDoor).is_open()
        REPORT["maps"][shape.map_path]["cold_gate_closed"] = True
    load_world(RELOAD_MAP)
    assert fallback_hashes() == original_hashes, "The canonical fallback or its room templates changed on disk"
    REPORT["unchanged_fallback_sha256"] = original_hashes


def tick(_):
    try:
        next(job)
        return
    except StopIteration:
        REPORT["passed"] = True
    except Exception:
        REPORT.update(passed=False, error=traceback.format_exc())
        unreal.log_error(REPORT["error"])
    unreal.unregister_slate_post_tick_callback(handle)
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)
    RESULT.parent.mkdir(parents=True, exist_ok=True)
    RESULT.write_text(json.dumps(REPORT, indent=2), encoding="utf-8")
    unreal.log(f"EXPEDITION_ASSEMBLY_14B passed={REPORT['passed']} result={RESULT}")
    if QUIT_EDITOR:
        unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
job = run()
handle = unreal.register_slate_post_tick_callback(tick)
