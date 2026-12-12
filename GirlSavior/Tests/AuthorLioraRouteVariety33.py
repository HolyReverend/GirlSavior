"""Append the Step 33 Liora layouts from approved route sections.

Run with Unreal -ExecutePythonScript=<absolute path>. Set
GS_33_LIORA_MODE=Verify for read-only validation in a fresh Editor process.
Run with ordinary Python and --geometry for the offline section checks.
"""

import json
import os
from pathlib import Path
import sys


CATALOG = "/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLioraPuzzles"
SHELL = "/Game/Maps/TestMaps/RescueLioraGenerated"
PREFIX = "RouteVariety33.Liora."
TURN_VARIANT = PREFIX + "Variant.TeachPursuerCorner"
EAST_PUZZLE_VARIANT = PREFIX + "Variant.CapriciousDoorEast"
WEST_PUZZLE_VARIANT = PREFIX + "Variant.CapriciousDoorWest"
BASE_PURSUER = "Rescue.Liora.Variant.TeachPursuer"
BASE_PUZZLE = "Rescue.Liora.Variant.CapriciousDoorI"
GRID_CELLS = 12
ROOM_CM = 2400
AXES = {"E": (1, 0), "N": (0, 1), "W": (-1, 0), "S": (0, -1)}
OPPOSITE = dict(zip("ENWS", "WSEN"))
SECTIONS = (
    ("EastArc", "EENEN", "NEE", "EEN", "EE", "N"),
    ("SouthDetour", "EESES", "ESS", "SSE", "EE", "E"),
    ("FirstFightTurn", "ENENW", "NWW", "WWN", "WW", "E"),
    ("WestMerge", "EENEN", "WWN", "NWW", "WW", ""),
    ("SouthObjectiveApproach", "ESESE", "NNE", "ENN", "NN", ""),
)


def put(section, start=(0, 0)):
    cells = [start]
    for direction in section:
        x, y = cells[-1]
        dx, dy = AXES[direction]
        cells.append((x + dx, y + dy))
    return cells


def passage_pairs(directions):
    return [OPPOSITE[entry] + exit_side for entry, exit_side in zip(directions, directions[1:])]


def compose(length, section):
    name, opening, quiet, risk, tail, pocket = section
    if length == 12:
        # The extra seam leads out of the blocking junction to the quiet approach.
        tail = tail[0] + tail
        pocket = ""
    shared_prefix = put(opening)
    quiet_branch = put(quiet, shared_prefix[-1])
    risk_branch = put(risk, shared_prefix[-1])
    assert quiet_branch[-1] == risk_branch[-1] and quiet_branch[1] != risk_branch[1]
    common_tail = put(tail, quiet_branch[-1])
    quiet_path = shared_prefix + quiet_branch[1:-1] + common_tail
    risk_path = shared_prefix + risk_branch[1:-1] + common_tail
    pocket_cell = put(pocket, quiet_branch[1])[-1] if pocket else None
    occupied = quiet_path + risk_branch[1:-1] + ([pocket_cell] if pocket_cell else [])
    assert len(quiet_path) == len(risk_path) == length and len(set(occupied)) == len(occupied), name

    # Keep the new rooms clear of the holding room and retain the original +X first seam.
    dx = -3 - min(x for x, _ in occupied)
    dy = -2 - min(y for _, y in occupied)
    translate = lambda cell: (cell[0] + dx, cell[1] + dy)
    puzzle_variant = None
    if length == 12:
        sides = {OPPOSITE[quiet[-1]], OPPOSITE[risk[-1]], tail[0]}
        axes = "ENWS"
        yaw = next(turn for turn in range(4)
                   if {axes[(axes.index(side) + turn) % 4] for side in "WNE"} == sides)
        local_gate_side = axes[(axes.index(tail[0]) - yaw) % 4]
        assert local_gate_side in "EW", (name, local_gate_side)
        puzzle_variant = WEST_PUZZLE_VARIANT if local_gate_side == "W" else EAST_PUZZLE_VARIANT
    return {
        "id": f"{PREFIX}Path{length}.{name}", "length": length,
        "opening": opening, "branches": [quiet, risk], "tail": tail,
        "passage_pairs": [passage_pairs(opening + branch + tail) for branch in (quiet, risk)],
        "paths": [[translate(cell) for cell in path] for path in (quiet_path, risk_path)],
        "pocket": translate(pocket_cell) if pocket_cell else None,
        "corner_pursuer": opening[1] != opening[0], "puzzle_variant": puzzle_variant,
    }


def geometry_report():
    rows = [compose(length, section) for length in (11, 12) for section in SECTIONS]
    coverage = {}
    for length in (11, 12):
        family = [row for row in rows if row["length"] == length]
        variable = [sum(len(set(pairs)) >= 2 for pairs in zip(*(row["passage_pairs"][branch] for row in family)))
                    for branch in (0, 1)]
        assert all(count >= length - 3 for count in variable), (length, variable)
        assert len({row["passage_pairs"][0][0] for row in family}) >= 2
        a, b = family[0], family[3]
        assert a["opening"] == b["opening"]
        assert all(a["passage_pairs"][i][4:] != b["passage_pairs"][i][4:] for i in (0, 1))
        coverage[length] = variable
    return {"routes": rows, "variable_intermediate_positions_by_length": coverage}


def props(record, **values):
    for name, value in values.items():
        record.set_editor_property(name, value)


def make_shape(ue, bases, row):
    shape = bases[row["length"]].copy()
    centers = dict(zip(map(str, shape.primary_path), row["paths"][0]))
    for slot_id, center in zip(map(str, shape.alternate_path), row["paths"][1]):
        assert slot_id not in centers or centers[slot_id] == center, slot_id
        centers[slot_id] = center
    pocket_id = str(shape.pocket_slot_id)
    if row["pocket"]:
        centers[pocket_id] = row["pocket"]

    slots = []
    for slot in shape.slots:
        slot_id = str(slot.slot_id)
        if slot_id == pocket_id and not row["pocket"]:
            continue
        x, y = centers[slot_id]
        props(slot, grid_center=ue.IntPoint(x * GRID_CELLS, y * GRID_CELLS))
        if str(slot.role_id) == "TeachPursuer" and row["corner_pursuer"]:
            props(slot, required_variant_id=TURN_VARIANT)
        if str(slot.role_id) == "Variable" and row["puzzle_variant"]:
            assert slot.requires_blocking_puzzle and str(slot.puzzle_gate_connection_id) != "None"
            props(slot, required_variant_id=row["puzzle_variant"])
        slots.append(slot)
    links = [link for link in shape.links
             if row["pocket"] or pocket_id not in (str(link.first_slot_id), str(link.second_slot_id))]
    props(shape, shape_id=row["id"], slots=slots, links=links, allow_new_departures=True,
          pocket_slot_id=pocket_id if row["pocket"] else "None")
    return shape


def make_variants(ue, variants):
    pursuer = variants[BASE_PURSUER].copy()
    props(pursuer, variant_id=TURN_VARIANT, template_ids=["Rescue.Room.Turn"])
    west = variants[BASE_PUZZLE].copy()
    props(west, variant_id=WEST_PUZZLE_VARIANT, allowed_yaw_quarter_turns=[2])
    east = variants[BASE_PUZZLE].copy()

    def anchor(x, y, z, yaw):
        return ue.Transform(location=ue.Vector(x, y, z), rotation=ue.Rotator(yaw=yaw))

    # Reflect the local west-gate setup across the Y axis. The other branch entrance stays open.
    reflected = ue.GirlSaviorExpeditionPuzzleAnchors(
        primary_action=anchor(930, 0, 90, 0), secondary_action=anchor(460, -390, 90, -75),
        cache=anchor(795, 420, 0, 0))
    props(east, variant_id=EAST_PUZZLE_VARIANT, allowed_yaw_quarter_turns=[0, 1, 2], puzzle_anchors=reflected)
    return [pursuer, west, east]


def shape_signature(shape):
    return {
        "id": str(shape.shape_id), "length": shape.path_length,
        "paths": [list(map(str, path)) for path in (shape.primary_path, shape.alternate_path)],
        "pocket": str(shape.pocket_slot_id),
        "slots": [(str(slot.slot_id), str(slot.role_id), slot.grid_center.x, slot.grid_center.y,
                   str(slot.required_variant_id), str(slot.puzzle_gate_connection_id)) for slot in shape.slots],
        "links": [(str(link.first_slot_id), str(link.second_slot_id), str(link.connection_id), str(link.insert_kind))
                  for link in shape.links],
    }


def variant_signature(variant):
    return (str(variant.variant_id), tuple(map(str, variant.template_ids)), tuple(variant.allowed_yaw_quarter_turns),
            str(variant.puzzle_id), str(variant.puzzle_cache_id), str(variant.wave_profile))


def update_nav_bounds(ue, result, shapes, grid_step_cm, verify_only):
    levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    assert not levels.is_in_play_in_editor()
    assert levels.load_level(SHELL)
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem).get_all_level_actors()
    nav, = [actor for actor in actors if isinstance(actor, ue.NavMeshBoundsVolume)]
    route, = [actor for actor in actors if isinstance(actor, ue.GirlSaviorExpeditionRoute)]
    assert route.get_editor_property("generated_puzzle_assembly_catalog").get_path_name().startswith(f"{CATALOG}.")
    holding, = [actor for actor in actors if actor.get_actor_label() == "Generated expedition holding floor"]
    hold_center, hold_half = holding.get_actor_bounds(False)
    slots = [slot for shape in shapes for slot in shape.slots]
    margin_cm = 75

    def room_bounds(axis):
        centers = [getattr(slot.grid_center, axis) * grid_step_cm for slot in slots]
        half_sizes = [getattr(slot.maximum_footprint, axis) * grid_step_cm / 2 for slot in slots]
        return (min(center - half for center, half in zip(centers, half_sizes)),
                max(center + half for center, half in zip(centers, half_sizes)))

    axes = "xy"
    footprint = [room_bounds(axis) for axis in axes]
    required = [(low - margin_cm, high + margin_cm) for low, high in footprint]

    def axis_intervals(center, half):
        return [(getattr(center, axis) - getattr(half, axis), getattr(center, axis) + getattr(half, axis))
                for axis in axes]

    def covers(center, half):
        return all(low <= need_low and high >= need_high
                   for (low, high), (need_low, need_high) in zip(axis_intervals(center, half), required))

    center, half = nav.get_actor_bounds(False)
    if not covers(center, half) and not verify_only:
        # Cover every saved placement, including the end of the longer southern approach.
        target = [(min(low, need_low), max(high, need_high))
                  for (low, high), (need_low, need_high) in zip(axis_intervals(center, half), required)]
        target_center = [(low + high) / 2 for low, high in target]
        target_width = [high - low for low, high in target]
        scale = nav.get_actor_scale3d()
        assert min(half.x, half.y, half.z) > 0
        nav.modify()
        nav.set_actor_scale3d(ue.Vector(scale.x * target_width[0] / (2 * half.x),
                                      scale.y * target_width[1] / (2 * half.y), scale.z))
        location = nav.get_actor_location()
        assert nav.set_actor_location(ue.Vector(location.x + target_center[0] - center.x,
                                              location.y + target_center[1] - center.y, location.z), False, False)
        assert levels.save_current_level()
        center, half = nav.get_actor_bounds(False)
    assert covers(center, half), (center, half)
    assert hold_center.x + hold_half.x < footprint[0][0], (hold_center, hold_half)
    result["navigation_bounds_cm"] = {"center": [center.x, center.y, center.z],
                                      "half_extent": [half.x, half.y, half.z],
                                      "required_xy": required}


def run_editor():
    import unreal as ue

    mode = os.environ.get("GS_33_LIORA_MODE", "Save")
    assert mode in ("Save", "Verify"), mode
    verify_only = mode == "Verify"
    result = geometry_report()
    assets = ue.EditorAssetLibrary
    catalog = assets.load_asset(CATALOG)
    assert catalog and catalog.revision == 2, CATALOG
    assert not list(catalog.get_assembly_validation_errors())
    previous_shapes = [shape for shape in catalog.shapes if not str(shape.shape_id).startswith(PREFIX)]
    previous_variants = [variant for variant in catalog.variants if not str(variant.variant_id).startswith(PREFIX)]
    bases = {length: next(shape for shape in previous_shapes if str(shape.shape_id) == f"Rescue.Liora.Path{length}")
             for length in (11, 12)}
    shapes = [make_shape(ue, bases, row) for row in result["routes"]]
    variants = make_variants(ue, {str(variant.variant_id): variant for variant in previous_variants})
    old_shape_signatures = [shape_signature(shape) for shape in previous_shapes]
    old_variant_signatures = [variant_signature(variant) for variant in previous_variants]
    new_shape_signatures = [shape_signature(shape) for shape in shapes]
    new_variant_ids = [str(variant.variant_id) for variant in variants]

    if not verify_only:
        catalog.modify()
        for shape in previous_shapes:
            props(shape, allow_new_departures=False)
        props(catalog, shapes=previous_shapes + shapes, variants=previous_variants + variants)
        errors = list(catalog.get_assembly_validation_errors())
        assert not errors, errors

    update_nav_bounds(ue, result, previous_shapes + shapes, catalog.standard.grid_step_cm, verify_only)
    if not verify_only:
        assert assets.save_loaded_asset(catalog), CATALOG

    readback = assets.load_asset(CATALOG)
    assert readback.revision == 2
    errors = list(readback.get_assembly_validation_errors())
    assert not errors, errors
    saved_shapes = list(readback.shapes)
    saved_variants = list(readback.variants)
    assert [shape_signature(shape) for shape in saved_shapes] == old_shape_signatures + new_shape_signatures
    assert [shape.allow_new_departures for shape in saved_shapes] == [False] * len(previous_shapes) + [True] * len(shapes)
    assert [variant_signature(variant) for variant in saved_variants[:len(previous_variants)]] == old_variant_signatures
    assert [variant_signature(variant) for variant in saved_variants[len(previous_variants):]] == [
        variant_signature(variant) for variant in variants]
    result.update(mode=mode, catalog=CATALOG, shell=SHELL, revision=readback.revision, authored_shapes=new_shape_signatures,
                  legacy_shape_ids=[entry["id"] for entry in old_shape_signatures], authored_variant_ids=new_variant_ids,
                  validation_errors=errors)
    saved = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir()))
    report_path = Path(os.environ.get("GS_33_LIORA_RESULT", str(saved / f"ExpeditionRouteVariety/33/Liora{mode}.json")))
    report_path.parent.mkdir(parents=True, exist_ok=True)
    report_path.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    ue.log(f"GIRLSAVIOR_33_LIORA_{mode.upper()}_OK shapes={len(shapes)} report={report_path}")


if __name__ == "__main__":
    if "--geometry" in sys.argv:
        print(json.dumps(geometry_report(), indent=2))
    else:
        run_editor()
