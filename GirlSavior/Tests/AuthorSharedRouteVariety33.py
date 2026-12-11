"""Extend or reread the six non-Liora route catalogs for Step 33."""

import hashlib
import json
import os
import sys
from pathlib import Path


sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))

from AuthorGeneratedHunt31 import HuntAuthoring
from AuthorGeneratedReconnaissance32 import ReconnaissanceAuthoring
from AuthorGeneratedResourceGathering29 import GRID_CELLS, GatheringAuthoring, template_for, template_id
from AuthorGeneratedWeaponSearches30 import WeaponAuthoring


SHAPE_PREFIX = "RouteVariety33."
EAST = (1, 0)
NORTH = (0, 1)
SOUTH = (0, -1)
ROOM_SIZE_CM = 2400
NAV_MARGIN_CM = 500
CARDS = ("Starting", "Borderland", "Shotgun", "AssaultRifle", "Hunt", "Reconnaissance")


def new_sections(edge_count, card):
    final_section = (NORTH, NORTH) if card == "Hunt" else (EAST,)
    middle_edge_count = edge_count - len(final_section)
    if card == "Hunt":
        choices = (
            ("NorthStairs", (EAST, NORTH)),
            ("EastStairs", (EAST, EAST, NORTH, EAST, NORTH)),
            ("NorthRise", (EAST, NORTH, NORTH, EAST, NORTH)),
            ("EastRun", (EAST,)),
        )
    else:
        choices = (
            ("NorthStairs", (EAST, NORTH)),
            ("SouthStairs", (EAST, SOUTH)),
            ("NorthRise", (EAST, NORTH, NORTH, EAST)),
            ("EastRun", (EAST,)),
        )
    sections = {}
    for name, pattern in choices:
        middle = tuple(pattern[index % len(pattern)] for index in range(middle_edge_count))
        if card == "Hunt" and name == "NorthRise":
            middle = middle[:-1] + (NORTH,)
        sections[name] = middle + final_section
    return sections


def advance(centers, path, steps, start):
    assert len(steps) + 1 == len(path)
    position = start
    for index, slot_id in enumerate(path):
        assert centers.get(slot_id, position) == position, slot_id
        centers[slot_id] = position
        if index < len(steps):
            dx, dy = steps[index]
            position = (position[0] + dx, position[1] + dy)


def route_centers(card, paths, start):
    if len(paths) == 1:
        centers_by_section = {}
        for name, steps in new_sections(len(paths[0]) - 1, card).items():
            centers = {}
            advance(centers, paths[0], steps, start)
            centers_by_section[name] = centers
        return centers_by_section

    primary, alternate = paths
    fork_index = next(index for index, pair in enumerate(zip(primary, alternate)) if pair[0] != pair[1]) - 1
    merge_index = next(
        index for index in range(fork_index + 2, len(primary)) if primary[index] == alternate[index]
    )
    long_branch_run = merge_index - fork_index - 1
    assert len(primary) - merge_index == 3, primary
    sections = (
        ("NorthStairs", NORTH, (EAST, NORTH), (NORTH, EAST), EAST),
        ("SouthStairs", SOUTH, (EAST, SOUTH), (SOUTH, EAST), EAST),
        ("NorthRise", NORTH, (EAST, NORTH, NORTH, EAST), (EAST, NORTH), NORTH),
        ("EastRun", SOUTH, (EAST,), (EAST, EAST), EAST),
    )
    centers_by_section = {}
    for name, vertical, approach, suffix, long_direction in sections:
        prefix = tuple(approach[index % len(approach)] for index in range(fork_index))
        short_direction = vertical if long_direction == EAST else EAST
        long_steps = (long_direction,) * long_branch_run
        centers = {}
        advance(centers, primary, prefix + (short_direction,) + long_steps + suffix, start)
        advance(centers, alternate, prefix + long_steps + (short_direction,) + suffix, start)
        centers_by_section[name] = centers
    return centers_by_section


def direction_pairs(centers, path):
    route = [centers[slot] for slot in path]
    steps = [(b[0] - a[0], b[1] - a[1]) for a, b in zip(route, route[1:])]
    assert steps[0] == EAST, steps
    assert all(abs(dx) + abs(dy) == 1 for dx, dy in steps), steps
    return tuple(((-incoming[0], -incoming[1]), outgoing) for incoming, outgoing in zip(steps, steps[1:]))


def verify_geometry(card, paths, centers_by_section):
    length = len(paths[0])
    assert len({tuple(sorted(centers.items())) for centers in centers_by_section.values()}) == len(centers_by_section)
    for name, centers in centers_by_section.items():
        assert len(set(centers.values())) == len(centers), (card, length, name)
    results = []
    for path in paths:
        pair_rows = [direction_pairs(centers, path) for centers in centers_by_section.values()]
        pair_positions = [index + 2 for index, values in enumerate(zip(*pair_rows)) if len(set(values)) > 1]
        center_rows = [
            [(centers[slot][0] - centers[path[0]][0], centers[slot][1] - centers[path[0]][1]) for slot in path]
            for centers in centers_by_section.values()
        ]
        shifted_centers = [index + 1 for index, values in enumerate(zip(*center_rows)) if len(set(values)) > 1]
        assert len(pair_positions) >= length - 3, (card, length, path, pair_positions)
        assert len({pairs[:2] for pairs in pair_rows}) >= 2, (card, length, path, "early divergence")
        assert any(
            first[0] == second[0] and first[1:] != second[1:]
            for index, first in enumerate(pair_rows) for second in pair_rows[index + 1:]
        ), (card, length, path, "shared opening with later passage variation")
        results.append({"path": path, "variable_passage_positions": pair_positions, "shifted_centers": shifted_centers})
    return results


def slot_openings(shape, centers):
    openings = {slot: set() for slot in centers}
    for link in shape.links:
        first, second = str(link.first_slot_id), str(link.second_slot_id)
        dx = centers[second][0] - centers[first][0]
        dy = centers[second][1] - centers[first][1]
        assert abs(dx) + abs(dy) == 1, (shape.shape_id, link.connection_id, first, second)
        openings[first].add((dx, dy))
        openings[second].add((-dx, -dy))
    return openings


def clone_shape(ue, card, legacy, name, centers, variants, variants_by_family_and_template):
    shape = legacy.copy()
    shape.set_editor_property("shape_id", f"{SHAPE_PREFIX}{legacy.shape_id}.{name}")
    shape.set_editor_property("allow_new_departures", True)
    if card in ("Shotgun", "AssaultRifle"):
        supply_slot = next(slot for slot in centers if slot.endswith(".Passage2"))
        shape.set_editor_property("optional_supply_room_id", supply_slot)
    openings = slot_openings(shape, centers)
    slots = list(shape.slots)
    for slot in slots:
        slot_id = str(slot.slot_id)
        x, y = centers[slot_id]
        slot.set_editor_property("grid_center", ue.IntPoint(x * GRID_CELLS, y * GRID_CELLS))
        baseline = variants[str(slot.required_variant_id)]
        template = template_id(template_for(openings[slot_id]))
        if list(map(str, baseline.template_ids)) != [template]:
            family_template = (str(baseline.family_id), template)
            compatible = variants_by_family_and_template.get(family_template)
            if not compatible:
                compatible = baseline.copy()
                compatible.set_editor_property("variant_id", f"{SHAPE_PREFIX}{baseline.variant_id}.{template}")
                compatible.set_editor_property("template_ids", [template])
                variants[str(compatible.variant_id)] = compatible
                variants_by_family_and_template[family_template] = compatible
            slot.set_editor_property("required_variant_id", compatible.variant_id)
    shape.set_editor_property("slots", slots)
    return shape


def layout_geometry(shape):
    return {
        str(slot.slot_id): (slot.grid_center.x // GRID_CELLS, slot.grid_center.y // GRID_CELLS)
        for slot in shape.slots
    }


def shape_paths(shape):
    return [list(map(str, path)) for path in (shape.primary_path, shape.alternate_path) if path]


def layout_rows(card, ue, legacy, variants):
    variants_by_family_and_template = {
        (str(variant.family_id), str(variant.template_ids[0])): variant
        for variant in variants.values() if len(variant.template_ids) == 1
    }
    by_length = {}
    for shape in legacy:
        by_length.setdefault(shape.path_length, []).append(shape)
    all_shapes, evidence = {}, {}
    for length, choices in sorted(by_length.items()):
        baseline = choices[0]
        paths = shape_paths(baseline)
        start = layout_geometry(baseline)[paths[0][0]]
        sections = route_centers(card, paths, start)
        evidence[length] = verify_geometry(card, paths, sections)
        for index, (name, centers) in enumerate(sections.items()):
            source = choices[index % len(choices)]
            assert shape_paths(source) == paths, (card, length)
            shape = clone_shape(ue, card, source, name, centers, variants, variants_by_family_and_template)
            all_shapes[str(shape.shape_id)] = shape
    return all_shapes, evidence


def nav_requirements(shapes):
    centers = [point for shape in shapes for point in layout_geometry(shape).values()]
    margin = ROOM_SIZE_CM / 2 + NAV_MARGIN_CM
    return tuple(
        (min(point[axis] for point in centers) * ROOM_SIZE_CM - margin,
         max(point[axis] for point in centers) * ROOM_SIZE_CM + margin)
        for axis in range(2)
    )


def read_nav_bounds(nav):
    center, extent = nav.get_actor_bounds(False)
    return (
        ((center.x - extent.x, center.x + extent.x), (center.y - extent.y, center.y + extent.y)),
        center, extent,
    )


def verify_nav(authoring, mode, shapes):
    nav = authoring.only_actor(authoring.ue.NavMeshBoundsVolume)
    required = nav_requirements(shapes)
    current, _, extent = read_nav_bounds(nav)
    if mode == "Author":
        target = [(min(old[0], new[0]), max(old[1], new[1])) for old, new in zip(current, required)]
        if target != list(current):
            nav.modify()
            old_scale = nav.get_actor_scale3d()
            vector = authoring.vector
            nav.set_actor_location(vector(
                (target[0][0] + target[0][1]) / 2, (target[1][0] + target[1][1]) / 2,
                nav.get_actor_location().z), False, True)
            nav.set_actor_scale3d(vector(
                old_scale.x * (target[0][1] - target[0][0]) / (2 * extent.x),
                old_scale.y * (target[1][1] - target[1][0]) / (2 * extent.y), old_scale.z))
            assert authoring.levels.save_current_level(), authoring.shell_map
    current, _, _ = read_nav_bounds(nav)
    assert all(old[0] <= new[0] + 1 and old[1] >= new[1] - 1 for old, new in zip(current, required)), (
        authoring.shell_map, current, required)
    return current


def authored_file_hash(ue, map_path):
    relative = map_path.removeprefix("/Game/") + ".umap"
    path = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_content_dir())) / relative
    return hashlib.sha256(path.read_bytes()).hexdigest()


def shape_signature(shape):
    return (
        shape.path_length, bool(shape.allow_new_departures), str(shape.optional_supply_room_id),
        shape_paths(shape), layout_geometry(shape),
        [(str(slot.slot_id), str(slot.role_id), str(slot.required_variant_id), str(slot.objective_id))
         for slot in shape.slots],
        [(str(link.connection_id), str(link.first_slot_id), str(link.second_slot_id), str(link.insert_kind))
         for link in shape.links],
    )


def run_card(card, authoring, mode):
    ue = authoring.ue
    catalog = authoring.load_asset(authoring.catalog_path)
    definition = authoring.load_asset(authoring.definition_path)
    assert definition.launch_policy.policy == ue.GirlSaviorExpeditionLaunchPolicy.GENERATED
    assert definition.launch_policy.assembly_catalog == catalog and catalog.fallback_definition == definition
    assert definition.destination_map.get_path_name() == authoring.map_object_path(authoring.source_map)
    assert catalog.destination_map.get_path_name() == authoring.map_object_path(authoring.shell_map)
    shell = authoring.load_level(authoring.shell_map)
    assert shell.get_path_name() == authoring.map_object_path(authoring.shell_map)
    route = authoring.only_actor(ue.GirlSaviorExpeditionRoute)
    assert route.get_editor_property("generated_assembly_catalog") == catalog
    revision = catalog.revision
    source_hash = authored_file_hash(ue, authoring.source_map)
    legacy = [shape.copy() for shape in catalog.shapes if not str(shape.shape_id).startswith(SHAPE_PREFIX)]
    assert legacy, card
    variants = {str(variant.variant_id): variant for variant in catalog.variants}
    additions, evidence = layout_rows(card, ue, legacy, variants)
    for shape in legacy:
        shape.set_editor_property("allow_new_departures", False)
    expected = {str(shape.shape_id): shape_signature(shape) for shape in [*legacy, *additions.values()]}
    if mode == "Author":
        catalog.modify()
        catalog.set_editor_property("shapes", [*legacy, *additions.values()])
        catalog.set_editor_property("variants", list(variants.values()))
    assert catalog.revision == revision
    assert {str(shape.shape_id): shape_signature(shape) for shape in catalog.shapes} == expected
    errors = list(catalog.get_assembly_validation_errors())
    assert not errors, (card, errors)
    nav_bounds = verify_nav(authoring, mode, list(catalog.shapes))
    if mode == "Author":
        assert authoring.assets.save_loaded_asset(catalog, False), authoring.catalog_path
    assert authored_file_hash(ue, authoring.source_map) == source_hash
    return {
        "card": card, "catalog": catalog.get_path_name(), "catalog_revision": revision,
        "shell": authoring.shell_map, "fallback": authoring.source_map, "fallback_sha256": source_hash,
        "nav_bounds_cm": nav_bounds, "legacy_shape_ids": [str(shape.shape_id) for shape in legacy],
        "shape_ids": list(additions), "evidence": evidence,
    }


def make_authoring(card):
    if card in ("Starting", "Borderland"):
        return GatheringAuthoring(card)
    if card in ("Shotgun", "AssaultRifle"):
        return WeaponAuthoring(card)
    if card == "Hunt":
        return HuntAuthoring()
    assert card == "Reconnaissance", card
    return ReconnaissanceAuthoring()


def geometry_check():
    from AuthorGeneratedHunt31 import geometry as hunt_geometry
    from AuthorGeneratedReconnaissance32 import geometry as survey_geometry
    from AuthorGeneratedResourceGathering29 import geometry as gathering_geometry
    from AuthorGeneratedWeaponSearches30 import geometry as weapon_geometry

    results = {}
    for card in CARDS:
        results[card] = {}
        for length in range(9, 13):
            if card in ("Starting", "Borderland"):
                baseline, paths = gathering_geometry(length, 1)
            else:
                factory = {"Shotgun": weapon_geometry, "AssaultRifle": weapon_geometry,
                           "Hunt": hunt_geometry, "Reconnaissance": survey_geometry}[card]
                baseline, path, _, _ = factory(length, False)
                paths = [path]
            sections = route_centers(card, paths, baseline[paths[0][0]])
            results[card][length] = verify_geometry(card, paths, sections)
    print(json.dumps(results, indent=2))


def main():
    if "--geometry-check" in sys.argv:
        geometry_check()
        return
    selected = os.environ.get("GS_STEP33_SHARED_CARD", "All")
    mode = os.environ.get("GS_STEP33_SHARED_MODE", "Verify")
    assert selected in (*CARDS, "All") and mode in ("Author", "Verify"), (selected, mode)
    cards = CARDS if selected == "All" else (selected,)
    results = [run_card(card, make_authoring(card), mode) for card in cards]
    result = {"mode": mode, "catalogs": results}
    if output := os.environ.get("GS_STEP33_SHARED_RESULT"):
        path = Path(output)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps(result, indent=2), encoding="utf-8")
    import unreal

    unreal.log(f"GIRLSAVIOR_STEP33_SHARED_{mode.upper()}_PASS {len(results)}")
    if os.environ.get("GS_STEP33_SHARED_QUIT_EDITOR") == "1":
        unreal.SystemLibrary.quit_editor()


if __name__ == "__main__":
    main()
