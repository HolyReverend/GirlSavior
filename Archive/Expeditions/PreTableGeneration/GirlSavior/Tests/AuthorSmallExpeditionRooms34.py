"""Author and cold-read the Step 34 Liora catalog, shell and Table policy."""

import json
import os
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import AuthorLioraRouteVariety33 as baseline


ROOT = "/Game/Data/DataAssets/Expeditions/"
CATALOG = ROOT + "DA_ExpeditionAssembly_RescueLioraSmallRooms"
DEFINITION = ROOT + "DA_Expedition_RescueLiora"
MODULE_ROOT = "/Game/Blueprints/Expeditions/Rooms/"
BASELINE_ID = "SmallRooms34.Comparison.Baseline"
PILOT_ID = "SmallRooms34.Comparison.TwoTransitions"
TRANSITION_VARIANT = "Rescue.Liora.Variant.SmallTransition"
SLOT_PREFIX = "SmallRooms34.Transition."
LARGE = 12
SMALL = 6


def edge(first, second):
    return frozenset((first, second))


def cardinal(first, second):
    dx, dy = second[0] - first[0], second[1] - first[1]
    assert (dx == 0) != (dy == 0), (first, second)
    return ((dx > 0) - (dx < 0), (dy > 0) - (dy < 0))


def move(center, direction, steps):
    return (center[0] + direction[0] * steps, center[1] + direction[1] * steps)


def expand_geometry(paths, core_centers, pocket, host, full):
    primary, alternate = paths
    before_altar = edge(*primary[-3:-1])
    requested_edges = [edge(primary[index], primary[index + 1])
                       for index in ((1, 2, 3, 4) if full else (3,))]
    requested_edges.append(before_altar)
    if full:
        requested_edges.extend(edge(*path[6:8]) for path in paths)
    insertion_ids = {seam: f"{SLOT_PREFIX}{index + 1:02d}"
                     for index, seam in enumerate(requested_edges)}
    assert len(requested_edges) == len(insertion_ids)

    centers = {}
    expanded = []
    for path in (primary, alternate):
        point = core_centers[path[0]]
        centers[path[0]] = point
        physical_path = [path[0]]
        for first, second in zip(path, path[1:]):
            seam = edge(first, second)
            direction = cardinal(core_centers[first], core_centers[second])
            if seam in insertion_ids:
                connector = insertion_ids[seam]
                point = move(point, direction, (LARGE + SMALL) // 2)
                assert centers.setdefault(connector, point) == point, (connector, seam)
                physical_path.append(connector)
                point = move(point, direction, (LARGE + SMALL) // 2)
            else:
                point = move(point, direction, LARGE)
            assert centers.setdefault(second, point) == point, (second, seam)
            physical_path.append(second)
        expanded.append(physical_path)
    if pocket:
        centers[pocket] = move(centers[host], cardinal(core_centers[host], core_centers[pocket]), LARGE)

    def half_width(slot_id):
        return (SMALL if slot_id.startswith(SLOT_PREFIX) else LARGE) // 2

    placements = list(centers.items())
    for index, (first, a) in enumerate(placements):
        for second, b in placements[index + 1:]:
            clearance = half_width(first) + half_width(second)
            assert abs(a[0] - b[0]) >= clearance or abs(a[1] - b[1]) >= clearance, (first, second)
    dx = -36 - min(x for x, _ in centers.values())
    dy = -24 - min(y for _, y in centers.values())
    centers = {slot_id: (x + dx, y + dy) for slot_id, (x, y) in centers.items()}
    return centers, expanded, insertion_ids, insertion_ids[before_altar]


def make_shape(ue, core, shape_id, full, normal_departure):
    shape = core.copy()
    paths = [list(map(str, path)) for path in (core.primary_path, core.alternate_path)]
    core_centers = {str(slot.slot_id): (slot.grid_center.x, slot.grid_center.y) for slot in core.slots}
    pocket = str(core.pocket_slot_id)
    host = None
    if pocket != "None":
        link, = [link for link in core.links
                 if pocket in (str(link.first_slot_id), str(link.second_slot_id))]
        host, = edge(str(link.first_slot_id), str(link.second_slot_id)) - {pocket}
    centers, paths, insertions, anchor = expand_geometry(
        paths, core_centers, pocket if host else None, host, full)

    slots, links = [], []
    for slot in core.slots:
        placed = slot.copy()
        baseline.props(placed, grid_center=ue.IntPoint(*centers[str(slot.slot_id)]),
                       skip_entry_checkpoint=str(slot.role_id) == "QuietApproach")
        slots.append(placed)
    for slot_id in insertions.values():
        slots.append(ue.GirlSaviorExpeditionAssemblySlot(
            slot_id=slot_id, role_id="SmallTransition", grid_center=ue.IntPoint(*centers[slot_id]),
            maximum_footprint=ue.IntPoint(SMALL, SMALL), required_variant_id=TRANSITION_VARIANT,
            skip_entry_checkpoint=slot_id != anchor))
    for link in core.links:
        first, second = map(str, (link.first_slot_id, link.second_slot_id))
        inserted = insertions.get(edge(first, second))
        if inserted:
            head = link.copy()
            baseline.props(head, second_slot_id=inserted)
            links.append(head)
            links.append(ue.GirlSaviorExpeditionAssemblyLink(
                connection_id=f"SmallJoin.{inserted.rsplit('.', 1)[1]}", first_slot_id=inserted, second_slot_id=second))
        else:
            links.append(link)
    expansion = ue.GirlSaviorExpeditionSmallRoomExpansion
    baseline.props(shape, shape_id=shape_id, core_shape_id=str(core.shape_id), slots=slots, links=links,
                   primary_path=paths[0], alternate_path=paths[1], allow_new_departures=normal_departure,
                   small_room_expansion=expansion.FULL if full else expansion.TWO_TRANSITION_PILOT)
    return shape


def shape_signature(shape):
    return {**baseline.shape_signature(shape), "core": str(shape.core_shape_id),
            "expansion": str(shape.small_room_expansion), "normal_departures": shape.allow_new_departures,
            "visit_only": sorted(str(slot.slot_id) for slot in shape.slots if slot.skip_entry_checkpoint)}


def without_pocket(core):
    no_pocket = core.copy()
    pocket = str(core.pocket_slot_id)
    baseline.props(no_pocket, shape_id=BASELINE_ID, allow_new_departures=False, pocket_slot_id="None",
                   slots=[slot for slot in core.slots if str(slot.slot_id) != pocket],
                   links=[link for link in core.links
                          if pocket not in (str(link.first_slot_id), str(link.second_slot_id))])
    return no_pocket


def make_templates(ue, region):
    templates = []
    for kind in ("Straight", "Turn"):
        module = ue.EditorAssetLibrary.load_blueprint_class(MODULE_ROOT + "BP_RescueRoomSmall" + kind)
        assert module, kind
        defaults = ue.get_default_object(module)
        template_id = defaults.get_editor_property("template_id")
        footprint = defaults.get_editor_property("footprint_in_grid_steps")
        assert (footprint.x, footprint.y) == (SMALL, SMALL), template_id
        templates.append(ue.GirlSaviorExpeditionAssemblyTemplate(
            template_id=template_id, region_id=region, module_class=module, footprint_in_grid_steps=footprint,
            allowed_yaw_quarter_turns=defaults.get_editor_property("allowed_yaw_quarter_turns"),
            openings=defaults.get_editor_property("openings"),
            allowed_active_opening_sets=defaults.get_editor_property("allowed_active_opening_sets")))
    return templates


def bind_shell(ue, catalog, verify_only):
    editor = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    assert editor.load_level(baseline.SHELL)
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem).get_all_level_actors()
    route, = [actor for actor in actors if isinstance(actor, ue.GirlSaviorExpeditionRoute)]
    if not verify_only:
        route.modify()
        route.set_editor_property("generated_small_room_assembly_catalog", catalog)
        assert editor.save_current_level()
    assert route.get_editor_property("generated_small_room_assembly_catalog") == catalog
    assert route.get_editor_property("generated_puzzle_assembly_catalog").get_path_name().startswith(baseline.CATALOG + ".")


def run_editor():
    import unreal as ue

    mode = os.environ.get("GS_34_MODE", "Verify")
    assert mode in ("Save", "Verify"), mode
    verify_only = mode == "Verify"
    assets = ue.EditorAssetLibrary
    original = assets.load_asset(baseline.CATALOG)
    assert original and original.revision == 2, baseline.CATALOG
    assert not list(original.get_assembly_validation_errors())
    catalog = assets.load_asset(CATALOG) if assets.does_asset_exist(CATALOG) else None
    if not catalog and not verify_only:
        catalog = assets.duplicate_asset(baseline.CATALOG, CATALOG)
    assert catalog, CATALOG
    cores = [core.copy() for core in original.shapes]
    shapes = []
    for core in cores:
        core.allow_new_departures = False
        core_id = str(core.shape_id)
        if not core_id.startswith(baseline.PREFIX):
            continue
        shape_id = "SmallRooms34." + core_id.removeprefix(baseline.PREFIX)
        shapes.append(make_shape(ue, core, shape_id, full=True, normal_departure=True))
    assert len(shapes) == 10
    comparison = without_pocket(next(core for core in cores if str(core.shape_id).endswith("Path11.EastArc")))
    pilot = make_shape(ue, comparison, PILOT_ID, full=False, normal_departure=False)
    full_comparison = make_shape(ue, comparison, "SmallRooms34.Comparison.Full", full=True, normal_departure=False)
    assert (len(comparison.primary_path), len(comparison.slots)) == (11, 13)
    assert (len(pilot.primary_path), len(pilot.slots)) == (13, 15)
    assert (len(full_comparison.primary_path), len(full_comparison.slots)) == (17, 20)
    expected_shapes = cores + [comparison, pilot, full_comparison] + shapes
    templates = make_templates(ue, original.region_id)
    variant = ue.GirlSaviorExpeditionAssemblyVariant(
        variant_id=TRANSITION_VARIANT, family_id=TRANSITION_VARIANT,
        type=ue.GirlSaviorExpeditionRoomContentType.QUIET, template_ids=[row.template_id for row in templates],
        allowed_slot_roles=["SmallTransition"], usable_approaches=0, room_capacity=0, approach_capacity=0)

    if not verify_only:
        catalog.modify()
        baseline.props(catalog, revision=3, shapes=expected_shapes, templates=list(original.templates) + templates,
                       variants=list(original.variants) + [variant])
        errors = list(catalog.get_assembly_validation_errors())
        assert not errors, errors
        assert assets.save_loaded_asset(catalog, only_if_is_dirty=False)
    assert catalog.revision == 3
    errors = list(catalog.get_assembly_validation_errors())
    assert not errors, errors
    assert [shape_signature(shape) for shape in catalog.shapes] == [shape_signature(shape) for shape in expected_shapes]
    assert {str(row.template_id) for row in templates}.issubset({str(row.template_id) for row in catalog.templates})

    result = {"mode": mode, "catalog": catalog.get_path_name(), "legacy_catalog": original.get_path_name(),
              "templates": [str(row.template_id) for row in templates],
              "shapes": [shape_signature(shape) for shape in [comparison, pilot, full_comparison] + shapes]}
    baseline.update_nav_bounds(ue, result, catalog.shapes, catalog.standard.grid_step_cm, verify_only)
    bind_shell(ue, catalog, verify_only)

    definition = assets.load_asset(DEFINITION)
    policy = definition.get_editor_property("launch_policy")
    assert policy.policy == ue.GirlSaviorExpeditionLaunchPolicy.AUTHORED_TEACHING_THEN_GENERATED
    if not verify_only:
        policy.set_editor_property("assembly_catalog", catalog)
        definition.set_editor_property("launch_policy", policy)
        assert assets.save_loaded_asset(definition, only_if_is_dirty=False)
    assert definition.get_editor_property("launch_policy").assembly_catalog == catalog
    target = os.environ.get("GS_34_AUTHOR_RESULT")
    if target:
        Path(target).write_text(json.dumps(result, indent=2), encoding="utf-8")
    ue.log("GIRLSAVIOR_STEP34_LIORA_" + mode.upper())


def verify_offline():
    report = baseline.geometry_report()
    output = []
    passage_pairs = {}
    for row in report["routes"]:
        centers = {str(center): (center[0] * LARGE, center[1] * LARGE)
                   for path in row["paths"] for center in path}
        paths = [[str(center) for center in path] for path in row["paths"]]
        pocket = None
        if row["pocket"]:
            pocket = str(row["pocket"])
            centers[pocket] = tuple(value * LARGE for value in row["pocket"])
        physical, expanded, inserts, anchor = expand_geometry(paths, centers, pocket, paths[0][6], True)
        assert all(len(path) == (3 * row["length"] + 1) // 2 for path in expanded)
        assert len(physical) == (3 * len(centers) + 1) // 2
        assert anchor in inserts.values()
        for branch, path in enumerate(expanded):
            directions = [cardinal(physical[first], physical[second]) for first, second in zip(path, path[1:])]
            passage_pairs.setdefault((row["length"], branch), []).append(list(zip(directions, directions[1:])))
        output.append((row["id"], len(expanded[0]), len(physical)))
    variety = {}
    for (length, branch), family in passage_pairs.items():
        different_openings = len({tuple(pairs[:2]) for pairs in family})
        variable_rooms = sum(len(set(pairs)) > 1 for pairs in zip(*family))
        assert different_openings >= 2 and variable_rooms >= len(family[0]) - 1
        variety[f"{length}.{branch}"] = {"first_three_courses": different_openings, "variable_rooms": variable_rooms}
    print(json.dumps({"routes": output, "physical_variety": variety}, indent=2))


if __name__ == "__main__":
    if "--geometry" in sys.argv:
        verify_offline()
    else:
        run_editor()
