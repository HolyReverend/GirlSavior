"""Author Step 36 in Unreal with GS36_MODE=Catalogs, Activate, or Verify.

Verify is read-only for assets and maps. Use --offline with regular Python for
geometry checks against the existing scripts' source models.
"""
from collections import defaultdict
from itertools import combinations, product
import json
import os
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))

from AuthorGeneratedResourceGathering29 import template_id, set_props
from AuthorSharedRouteVariety33 import (
    authored_file_hash, read_nav_bounds, route_centers, shape_paths,
)


DATA = "/Game/Data/DataAssets/Expeditions/"
MODULES = "/Game/Blueprints/Expeditions/Rooms/BP_RescueRoomMetric"
SHELLS = "/Game/Maps/TestMaps/"
STEMS = {
    "Starting": "ResourceGathering",
    "Borderland": "ResourceGatheringBorderland",
    "Shotgun": "SupplyVault",
    "AssaultRifle": "AbandonedGuardroom",
    "Hunt": "HuntStonebreaker",
    "Reconnaissance": "ReconnaissanceBorderland",
}
ASSEMBLY = DATA + "DA_ExpeditionAssembly_"
STANDARD = DATA + "DA_ExpeditionRoomConnectionStandard1m"
FORMATION_REF = "generated_room_formation_assembly_catalog"
OLD_REFS = ("generated_assembly_catalog",)
PREFIX = "RoomFormation36."
SMALL_VARIANT = PREFIX + "SmallTransition"
NAV_MARGIN_CM = 500
EAST = (1, 0)
METRIC_MODULES = {
    "End": 24, "Straight": 24, "Turn": 24, "Junction": 24,
    "SmallStraight": 12, "SmallTurn": 12, "MediumJunction": 18,
    "MediumStraight": 18,
}


def rounded_count(count):
    return (3 * count + 1) // 2


def edges(path):
    return tuple(zip(path, path[1:]))


def seam(pair):
    return frozenset(pair)


def direction(first, second):
    dx, dy = second[0] - first[0], second[1] - first[1]
    assert (dx == 0) != (dy == 0), (first, second)
    return ((dx > 0) - (dx < 0), (dy > 0) - (dy < 0))


def advance(center, heading, distance):
    return tuple(value + step * distance for value, step in zip(center, heading))


def protected_seams(card, primary):
    if card in ("Shotgun", "AssaultRifle"):
        return set(map(seam, edges(primary[:3])))
    if card == "Hunt":
        return set(map(seam, edges(primary[-4:])))
    return set()


def place_paths(paths, centers, sizes, inserts):
    placement, physical = {}, []
    for path in paths:
        point = centers[path[0]]
        placement[path[0]] = point
        course = [path[0]]
        for first, second in edges(path):
            heading = direction(centers[first], centers[second])
            key = seam((first, second))
            if key in inserts:
                point = advance(point, heading, sizes[first] // 2 + 6)
                placement[key] = point
                course.append(key)
                point = advance(point, heading, 6 + sizes[second] // 2)
            else:
                point = advance(point, heading, (sizes[first] + sizes[second]) // 2)
            if placement.setdefault(second, point) != point:
                return None
            course.append(second)
        physical.append(course)
    footprints = {room: sizes[room] if room in sizes else 12 for room in placement}
    for first, second in combinations(placement, 2):
        half_sum = (footprints[first] + footprints[second]) // 2
        if all(abs(a - b) < half_sum for a, b in zip(placement[first], placement[second])):
            return None
    return placement, physical


def fit(card, paths, centers, sizes, eligible, checkpoint_seams):
    primary = paths[0]
    primary_edges = tuple(map(seam, edges(primary)))
    allowed = eligible - protected_seams(card, primary)
    assert direction(centers[primary[0]], centers[primary[1]]) == EAST, (card, primary)
    alternate_edges = tuple(map(seam, edges(paths[1]))) if len(paths) == 2 else ()
    shared = [key for key in primary_edges if not alternate_edges or key in alternate_edges]
    branch_a = [key for key in primary_edges if key not in shared]
    branch_b = [key for key in alternate_edges if key not in shared]
    core_path, core_total = len(primary), len(sizes)
    assert (not branch_a and core_total == core_path) or (
        len(branch_a) == len(branch_b) == core_total - core_path + 1)
    per_branch = rounded_count(core_total) - rounded_count(core_path) - (core_total - core_path)
    common_count = rounded_count(core_path) - core_path - per_branch
    # Prefer preserving the first two seams when the room-count budget permits.
    ranked_shared = [key for key in shared if key not in primary_edges[:2]] + shared[:2]
    choices = [
        combinations([key for key in pool if key in allowed], count)
        for pool, count in ((ranked_shared, common_count), (branch_a, per_branch), (branch_b, per_branch))
    ]
    for common, first, second in product(*choices):
        checkpoint = next((key for key in checkpoint_seams if key in common), None)
        if checkpoint is None:
            continue
        selected = frozenset(common + first + second)
        result = place_paths(paths, centers, sizes, selected)
        if result is None:
            continue
        placement, physical = result
        assert all(len(path) == rounded_count(core_path) for path in physical)
        assert len(placement) == rounded_count(core_total) <= 32
        return placement, physical, selected, checkpoint
    return None


def junctions(paths):
    if len(paths) == 1:
        return ()
    aligned = list(zip(*paths))
    first = next(index for index, (a, b) in enumerate(aligned) if a != b)
    merge = next(index for index, (a, b) in enumerate(aligned[first:], first) if a == b)
    return paths[0][first - 1], paths[0][merge]


def approach_seams(primary, roles, objective_slots):
    early = next(index for index, room in enumerate(primary) if roles[room] == "EarlyExit")
    # Prefer post-retreat quiet travel without sharing a room with a reward or battle.
    safe = {"EarlyExit", "Fork", "Merge", "Passage", "QuietApproach", "Travel", "Traverse"}
    pairs = [
        (index, seam(pair)) for index, pair in enumerate(edges(primary))
        if all(roles[room] in safe and (room not in objective_slots or roles[room] == "EarlyExit")
               for room in pair)
    ]
    return [key for _, key in sorted(pairs, key=lambda row: (row[0] < early, abs(row[0] - early)))]


def path_signature(placement, path):
    return tuple(direction(placement[first], placement[second]) for first, second in edges(path))


def layout_evidence(placement, paths):
    start = placement[paths[0][0]]
    return {
        "path": len(paths[0]),
        "total": len(placement),
        "directions": [path_signature(placement, path) for path in paths],
        "relative_centers_m": [
            [tuple(value - origin for value, origin in zip(placement[room], start)) for room in path]
            for path in paths
        ],
    }


def variety_evidence(rows):
    by_length = defaultdict(list)
    for row in rows.values():
        by_length[row["base_path"]].append(row)
    result = {}
    for length, choices in sorted(by_length.items()):
        branches = []
        for index in range(len(choices[0]["directions"])):
            signatures = [tuple(row["directions"][index]) for row in choices]
            centers = [tuple(row["relative_centers_m"][index]) for row in choices]
            assert len(set(centers)) >= 2, (length, index, "missing geometry variety")
            variants = [position for position, values in enumerate(zip(*signatures), 1)
                        if len(set(values)) > 1]
            branches.append({
                "distinct_geometry_count": len(set(centers)),
                "medium_layout_count": sum(bool(row["medium_slots"]) for row in choices),
                "first_changed_outgoing_opening_room": min(variants, default=None),
                "first_changed_center_room": next(
                    position for position, values in enumerate(zip(*centers), 1) if len(set(values)) > 1),
            })
        result[length] = branches
    return result


def load_metric_templates(ue, region, standard):
    result = {}
    for name, size in METRIC_MODULES.items():
        path = MODULES + name
        module = ue.EditorAssetLibrary.load_blueprint_class(path)
        assert module, path
        defaults = ue.get_default_object(module)
        assert str(defaults.template_id) == template_id(name), path
        assert defaults.footprint_in_grid_steps == ue.IntPoint(size, size), path
        assert defaults.allowed_yaw_quarter_turns and defaults.allowed_active_opening_sets, path
        assert all(opening.format_id == standard.format_id for opening in defaults.openings), path
        result[template_id(name)] = ue.GirlSaviorExpeditionAssemblyTemplate(
            template_id=defaults.template_id, region_id=region, module_class=module,
            footprint_in_grid_steps=defaults.footprint_in_grid_steps, openings=defaults.openings,
            allowed_yaw_quarter_turns=defaults.allowed_yaw_quarter_turns,
            allowed_active_opening_sets=defaults.allowed_active_opening_sets)
    return result


def placed_openings(ue, template, variant, required):
    """Check that the actual templates support all active directions and inserts."""
    sides = {ue.GirlSaviorRoomSide.EAST: 0, ue.GirlSaviorRoomSide.NORTH: 1,
             ue.GirlSaviorRoomSide.WEST: 2, ue.GirlSaviorRoomSide.SOUTH: 3}
    headings = ((1, 0), (0, 1), (-1, 0), (0, -1))
    by_id = {str(opening.opening_id): opening for opening in template.openings}
    variant_sets = {frozenset(map(str, row.opening_ids)) for row in variant.active_opening_sets}
    for turn, active in product(template.allowed_yaw_quarter_turns, template.allowed_active_opening_sets):
        if variant_sets and frozenset(map(str, active.opening_ids)) not in variant_sets:
            continue
        openings = [by_id[str(key)] for key in active.opening_ids]
        actual = {headings[(sides[row.side] + turn) % 4]: row for row in openings}
        if actual.keys() == required.keys() and all(
            insert in actual[heading].allowed_inserts and actual[heading].allows_entry
            and actual[heading].allows_exit for heading, insert in required.items()
        ):
            yield turn


def compile_shape(ue, card, base, grid_cm, variants, templates):
    paths = shape_paths(base)
    assert str(base.core_shape_id) == "None" and str(base.pocket_slot_id) == "None", base.shape_id
    by_id = {str(slot.slot_id): slot.copy() for slot in base.slots}
    roles = {key: str(slot.role_id) for key, slot in by_id.items()}
    center = {key: tuple(value * grid_cm // 100 for value in (slot.grid_center.x, slot.grid_center.y))
              for key, slot in by_id.items()}
    sizes = {key: slot.maximum_footprint.x * grid_cm // 100 for key, slot in by_id.items()}
    assert all(value in (18, 24) for value in sizes.values()), (base.shape_id, sizes)
    assert all(slot.maximum_footprint.x == slot.maximum_footprint.y for slot in by_id.values())
    link_by_seam = {seam(map(str, (link.first_slot_id, link.second_slot_id))): link for link in base.links}
    reserved = {str(slot.puzzle_gate_connection_id) for slot in by_id.values()}
    eligible = {key for key, link in link_by_seam.items()
                if link.insert_kind == ue.GirlSaviorRoomInsert.ARCH and str(link.connection_id) not in reserved}
    checkpoints = approach_seams(paths[0], roles, {
        key for key, slot in by_id.items() if str(slot.objective_id) != "None"})
    compact = {}
    compact_options = [()]
    if card in ("Starting", "Borderland"):
        fork, merge = junctions(paths)
        assert roles[fork] == "Fork" and roles[merge] == "Merge"
        compact = {fork: "MediumJunction", merge: "MediumJunction"}
        cache, = (key for key, role in roles.items() if role == "ResourceCache")
        if list(map(str, variants[str(by_id[cache].required_variant_id)].template_ids)) == [template_id("Straight")]:
            compact[cache] = "MediumStraight"
            compact_options.insert(0, (cache,))
        compact_options[:0] = [tuple(compact)]
        if cache in compact:
            compact_options.insert(1, (fork, merge))
    if card in ("Shotgun", "AssaultRifle"):
        cache = str(base.optional_supply_room_id)
        if cache in by_id and list(map(str, variants[str(by_id[cache].required_variant_id)].template_ids)) == [template_id("Straight")]:
            compact[cache] = "MediumStraight"
            compact_options.insert(0, (cache,))
    if card == "Reconnaissance":
        compact = {key: "MediumStraight" for key, slot in by_id.items()
                   if roles[key] == "ReconLandmark"
                   and list(map(str, variants[str(slot.required_variant_id)].template_ids)) == [template_id("Straight")]}
        if compact:
            compact_options.insert(0, tuple(compact))
        if len(compact) == 2:
            compact_options[1:1] = [(key,) for key in compact]
    for compact_slots in compact_options:
        trial_sizes = sizes | dict.fromkeys(compact_slots, 18)
        result = fit(card, paths, center, trial_sizes, eligible, checkpoints)
        if result is not None:
            break
    assert result is not None, (card, str(base.shape_id), "no complete fit", checkpoints)
    placement, physical, selected, checkpoint = result
    for key in compact_slots:
        original_id = str(by_id[key].required_variant_id)
        original = variants[original_id]
        assert not original.wave_profile and not original.active_rescue_wave_profile
        medium_id = PREFIX + original_id
        if medium_id not in variants:
            row = original.copy()
            set_props(row, variant_id=medium_id, template_ids=[template_id(compact[key])])
            variants[medium_id] = row
        set_props(by_id[key], required_variant_id=medium_id)

    # Core centers describe the saved ordering. Only physical rows are placed.
    for key, slot in by_id.items():
        size = trial_sizes[key]
        set_props(slot, maximum_footprint=ue.IntPoint(size, size), grid_center=ue.IntPoint(*center[key]))
    core = base.copy()
    set_props(core, slots=list(by_id.values()), allow_new_departures=False)
    placed = {}
    for key, slot in by_id.items():
        placed[key] = slot.copy()
        set_props(placed[key], grid_center=ue.IntPoint(*placement[key]))

    insertion_ids, links = {}, []
    for key, link in link_by_seam.items():
        if key not in selected:
            links.append(link.copy())
            continue
        slot_id = PREFIX + str(link.connection_id)
        insertion_ids[key] = slot_id
        placed[key] = ue.GirlSaviorExpeditionAssemblySlot(
            slot_id=slot_id, role_id="SmallTransition", grid_center=ue.IntPoint(*placement[key]),
            maximum_footprint=ue.IntPoint(12, 12), required_variant_id=SMALL_VARIANT,
            skip_entry_checkpoint=key != checkpoint)
        first = link.copy()
        set_props(first, second_slot_id=slot_id)
        links.extend((first, ue.GirlSaviorExpeditionAssemblyLink(
            connection_id=slot_id + ".Tail", first_slot_id=slot_id, second_slot_id=link.second_slot_id)))

    shape = base.copy()
    physical_ids = [[insertion_ids.get(key, key) for key in path] for path in physical]
    set_props(shape, shape_id=PREFIX + str(core.shape_id), core_shape_id=core.shape_id,
              slots=list(placed.values()), links=links, primary_path=physical_ids[0],
              alternate_path=physical_ids[1] if len(paths) == 2 else [],
              small_room_expansion=ue.GirlSaviorExpeditionSmallRoomExpansion.FULL,
              small_transition_checkpoint_slot_id=insertion_ids[checkpoint])
    verify_openings(ue, shape, variants, templates)
    evidence = layout_evidence(placement, physical)
    evidence.update({"base_path": len(paths[0]), "checkpoint": insertion_ids[checkpoint],
                     "medium_slots": [key for key, size in trial_sizes.items() if size == 18]})
    return core, shape, evidence


def verify_openings(ue, shape, variants, templates):
    slots = {str(slot.slot_id): slot for slot in shape.slots}
    centers = {key: (slot.grid_center.x, slot.grid_center.y) for key, slot in slots.items()}
    required = {key: {} for key in slots}
    for link in shape.links:
        first, second = str(link.first_slot_id), str(link.second_slot_id)
        heading = direction(centers[first], centers[second])
        assert centers[second] == advance(centers[first], heading, (
            slots[first].maximum_footprint.x + slots[second].maximum_footprint.x) // 2)
        for key, side in ((first, heading), (second, tuple(-value for value in heading))):
            assert side not in required[key], (shape.shape_id, key, side)
            required[key][side] = link.insert_kind
    for key, slot in slots.items():
        fixed = str(slot.required_variant_id)
        candidates = [variants[fixed]] if fixed != "None" else [
            variant for variant in variants.values() if slot.role_id in variant.allowed_slot_roles]
        assert any(
            turn in variant.allowed_yaw_quarter_turns or not variant.allowed_yaw_quarter_turns
            for variant in candidates for template_key in map(str, variant.template_ids)
            if (template := templates[template_key]).footprint_in_grid_steps == slot.maximum_footprint
            for turn in placed_openings(ue, template, variant, required[key])
        ), (str(shape.shape_id), key, fixed, required[key])


def compile_catalog(ue, card, original, standard):
    templates = load_metric_templates(ue, original.region_id, standard)
    assert set(str(row.template_id) for row in original.templates) <= templates.keys(), original.get_path_name()
    variants = {str(row.variant_id): row.copy() for row in original.variants}
    variants[SMALL_VARIANT] = ue.GirlSaviorExpeditionAssemblyVariant(
        variant_id=SMALL_VARIANT, family_id=SMALL_VARIANT,
        type=ue.GirlSaviorExpeditionRoomContentType.QUIET, tier=1,
        allowed_slot_roles=["SmallTransition"], template_ids=[template_id("SmallStraight")])
    grid_cm = int(original.standard.grid_step_cm)
    shapes, report = [], {}
    for base in original.shapes:
        if not base.allow_new_departures:
            continue
        core, physical, evidence = compile_shape(ue, card, base, grid_cm, variants, templates)
        shapes.extend((core, physical))
        report[str(physical.shape_id)] = evidence
    assert {row.path_length for row in shapes if row.allow_new_departures} == {9, 10, 11, 12}
    assert any(row["medium_slots"] for row in report.values()), card
    return shapes, variants, templates, {"layouts": report, "variety": variety_evidence(report)}


def verify_saved_rows(catalog, property_name, expected):
    saved = catalog.get_editor_property(property_name)
    assert len(saved) == len(expected), (catalog.get_path_name(), property_name)
    for index, (saved_row, expected_row) in enumerate(zip(saved, expected)):
        assert saved_row.export_text() == expected_row.export_text(), (catalog.get_path_name(), property_name, index)


def nav_requirements(catalogs):
    rooms = [(slot, source.standard.grid_step_cm) for source in catalogs for shape in source.shapes
             for slot in shape.slots]
    return tuple(
        (min((getattr(slot.grid_center, axis) - getattr(slot.maximum_footprint, axis) / 2) * grid
             for slot, grid in rooms) - NAV_MARGIN_CM,
         max((getattr(slot.grid_center, axis) + getattr(slot.maximum_footprint, axis) / 2) * grid
             for slot, grid in rooms) + NAV_MARGIN_CM)
        for axis in ("x", "y")
    )


def covered_by_nav(current, required):
    return all(old[0] <= needed[0] + 1 and old[1] >= needed[1] - 1 for old, needed in zip(current, required))


def wire_shell(ue, mode, stem, definition, catalog, legacy):
    levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    shell_path = SHELLS + stem + "Generated"
    assert catalog.destination_map.get_path_name() == shell_path + "." + stem + "Generated", shell_path
    assert levels.load_level(shell_path), shell_path
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem).get_all_level_actors()
    route, = [actor for actor in actors if isinstance(actor, ue.GirlSaviorExpeditionRoute)]
    nav, = [actor for actor in actors if isinstance(actor, ue.NavMeshBoundsVolume)]
    assert str(route.mission_id) == str(catalog.mission_id), shell_path
    old_refs = OLD_REFS + (("generated_medium_room_assembly_catalog",) if stem == "HuntStonebreaker" else ())
    for property_name, previous in zip(old_refs, legacy):
        assert route.get_editor_property(property_name) == previous, (shell_path, property_name)

    bounds, _, extent = read_nav_bounds(nav)
    required = nav_requirements((catalog, *legacy))
    if mode == "Activate":
        if route.get_editor_property(FORMATION_REF) != catalog:
            route.modify()
            set_props(route, **{FORMATION_REF: catalog})
        if not covered_by_nav(bounds, required):
            target = [(min(old[0], new[0]), max(old[1], new[1])) for old, new in zip(bounds, required)]
            nav.modify()
            scale, location = nav.get_actor_scale3d(), nav.get_actor_location()
            assert extent.x > 0 and extent.y > 0, shell_path
            nav.set_actor_location(ue.Vector(
                (target[0][0] + target[0][1]) / 2, (target[1][0] + target[1][1]) / 2,
                location.z), False, True)
            nav.set_actor_scale3d(ue.Vector(
                scale.x * (target[0][1] - target[0][0]) / (2 * extent.x),
                scale.y * (target[1][1] - target[1][0]) / (2 * extent.y), scale.z))
        assert levels.save_current_level(), shell_path
        policy = definition.launch_policy
        assert policy.policy == ue.GirlSaviorExpeditionLaunchPolicy.GENERATED
        if policy.assembly_catalog != catalog:
            assert policy.assembly_catalog in legacy, definition.get_path_name()
            definition.modify()
            set_props(policy, assembly_catalog=catalog)
            set_props(definition, launch_policy=policy)
            assert ue.EditorAssetLibrary.save_loaded_asset(definition, False), definition.get_path_name()
    assert route.get_editor_property(FORMATION_REF) == catalog
    assert definition.launch_policy.assembly_catalog == catalog
    bounds, _, _ = read_nav_bounds(nav)
    assert covered_by_nav(bounds, required), (shell_path, bounds, required)
    return bounds


def run_editor():
    import unreal as ue

    mode = os.environ.get("GS36_MODE", "Verify")
    assert mode in ("Catalogs", "Activate", "Verify"), mode
    assets = ue.EditorAssetLibrary
    standard = assets.load_asset(STANDARD)
    assert standard and standard.grid_step_cm == 100
    output = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "ExpeditionRoomFormation/36"
    reports = {}
    pending = []
    for card, stem in STEMS.items():
        source_path = ASSEMBLY + stem
        legacy = [assets.load_asset(source_path)]
        if card == "Hunt":
            legacy.append(assets.load_asset(source_path + "MediumRooms"))
        assert all(legacy), source_path
        original = legacy[-1]
        shapes, variants, templates, report = compile_catalog(ue, card, original, standard)
        destination = source_path + "RoomFormation"
        catalog = assets.load_asset(destination) if assets.does_asset_exist(destination) else None
        if mode == "Catalogs":
            catalog = catalog or assets.duplicate_asset(original.get_path_name(), destination)
            assert catalog, destination
            catalog.modify()
            set_props(catalog, standard=standard, revision=original.revision + 1, shapes=shapes,
                      variants=list(variants.values()), templates=list(templates.values()))
        assert catalog and catalog.revision == original.revision + 1 and catalog.standard == standard, destination
        errors = list(catalog.get_assembly_validation_errors())
        assert not errors, (destination, errors)
        verify_saved_rows(catalog, "shapes", shapes)
        verify_saved_rows(catalog, "variants", list(variants.values()))
        verify_saved_rows(catalog, "templates", list(templates.values()))
        definition = assets.load_asset(DATA + "DA_Expedition_" + stem)
        assert definition and catalog.fallback_definition == definition, destination
        fallback_map = definition.destination_map.get_path_name().split(".")[0]
        report.update({"catalog": catalog.get_path_name(), "revision": catalog.revision,
                       "fallback": fallback_map, "fallback_sha256": authored_file_hash(ue, fallback_map)})
        pending.append((stem, definition, catalog, legacy, report))
        reports[stem] = report

    for stem, definition, catalog, legacy, report in pending:
        if mode == "Catalogs":
            assert assets.save_loaded_asset(catalog, False), catalog.get_path_name()
        else:
            report["navigation_bounds_cm"] = wire_shell(ue, mode, stem, definition, catalog, legacy)
        assert authored_file_hash(ue, report["fallback"]) == report["fallback_sha256"], report["fallback"]

    output.mkdir(parents=True, exist_ok=True)
    (output / (mode + "Layouts.json")).write_text(json.dumps(reports, indent=2), encoding="utf-8")
    ue.log("GS36_" + mode.upper() + "_OK")


def offline_check():
    from AuthorGeneratedResourceGathering29 import geometry as gathering_geometry, slot_role
    from AuthorGeneratedWeaponSearches30 import geometry as weapon_geometry, ROLES as weapon_roles
    from AuthorGeneratedHunt31 import geometry as hunt_geometry
    from AuthorGeneratedReconnaissance32 import geometry as recon_geometry

    reports = {}
    for card in STEMS:
        rows = {}
        for length in range(9, 13):
            if card in ("Starting", "Borderland"):
                source, paths = gathering_geometry(length, 1)
                roles = {room: slot_role(room) for room in source}
                objective_room = "SharedCache"
                gated = seam(("SharedCache", "Final"))
            else:
                geometry = (hunt_geometry if card == "Hunt" else recon_geometry if card == "Reconnaissance"
                            else weapon_geometry)
                source, path, *_ = geometry(length, False)
                paths = [path]
                roles = {room: "Passage" if room.startswith("Passage") else weapon_roles.get(room, room)
                         for room in source}
                objective_room = ("HuntTarget" if card == "Hunt" else "Second" if card == "Reconnaissance"
                                  else "WeaponFind")
                gated = seam(("RequiredEncounter", "WeaponFind")) if card in ("Shotgun", "AssaultRifle") else seam(
                    (objective_room, "FinalExit"))
            centers_by_section = route_centers(card, paths, source[paths[0][0]])
            for name, cells in centers_by_section.items():
                sizes = dict.fromkeys(source, 24)
                eligible = set().union(*(set(map(seam, edges(path))) for path in paths)) - {gated}
                if card == "Hunt" and name == "EastRun":
                    sizes[paths[0][-4]] = 18
                for room in junctions(paths):
                    sizes[room] = 18
                objectives = {objective_room}
                if card == "Reconnaissance":
                    roles.update(First="ReconLandmark", Second="ReconLandmark")
                    objectives.add("First")
                    for room in objectives:
                        index = paths[0].index(room)
                        incoming = direction(cells[paths[0][index - 1]], cells[room])
                        outgoing = direction(cells[room], cells[paths[0][index + 1]])
                        if incoming == outgoing:
                            sizes[room] = 18
                checkpoints = approach_seams(paths[0], roles, objectives)
                fitted = fit(card, paths, {key: (x * 24, y * 24) for key, (x, y) in cells.items()},
                             sizes, eligible, checkpoints)
                if fitted is None and junctions(paths):
                    sizes = dict.fromkeys(source, 24)
                    fitted = fit(card, paths, {key: (x * 24, y * 24) for key, (x, y) in cells.items()},
                                 sizes, eligible, checkpoints)
                assert fitted, (card, name, length)
                placement, physical, _, _ = fitted
                rows[f"{length}.{name}"] = layout_evidence(placement, physical) | {
                    "base_path": length, "medium_slots": [key for key, size in sizes.items() if size == 18]}
        reports[card] = variety_evidence(rows)
    print(json.dumps(reports, indent=2))


if __name__ == "__main__":
    if "--offline" in sys.argv:
        offline_check()
    else:
        run_editor()
