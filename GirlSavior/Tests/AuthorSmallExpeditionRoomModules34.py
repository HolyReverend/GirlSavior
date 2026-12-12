"""Save or cold-verify the two Step 34 room modules in an isolated Unreal Editor.

Run with -ExecutePythonScript=<this file>. GS_34_MODULE_MODE is Save or Verify.
GS_34_MODULE_RESULT overrides the JSON evidence path.
"""

import json
import math
import os
from pathlib import Path

import unreal as ue


ROOM_ROOT = "/Game/Blueprints/Expeditions/Rooms/BP_RescueRoom"
STANDARD_PATH = "/Game/Data/DataAssets/Expeditions/DA_ExpeditionRoomConnectionStandard"
ROOMS = {"Straight": ("West", "East"), "Turn": ("West", "North")}
SIDE_AXES = {"West": (0, -1), "East": (0, 1), "North": (1, 1)}
GRID_STEP_CM = 200.0
HALF_SPAN_CM = 600.0
BASE_HALF_SPAN_CM = 1200.0
ASSETS = ue.EditorAssetLibrary
SUBOBJECTS = ue.get_engine_subsystem(ue.SubobjectDataSubsystem)
SUBOBJECT_DATA = ue.SubobjectDataBlueprintFunctionLibrary


def xyz(vector):
    return [vector.x, vector.y, vector.z]


def component_templates(blueprint):
    components = {}
    for handle in SUBOBJECTS.k2_gather_subobject_data_for_blueprint(blueprint):
        data = SUBOBJECT_DATA.get_data(handle)
        component = SUBOBJECT_DATA.get_object_for_blueprint(data, blueprint)
        if isinstance(component, ue.StaticMeshComponent):
            components[component.get_name()] = component
    assert components, blueprint.get_path_name()
    return components


def template_defaults(path):
    room_class = ASSETS.load_blueprint_class(path)
    assert room_class, path
    return ue.get_default_object(room_class)


def resized_geometry(component):
    """Keep aperture edges fixed and move perimeter edges to the requested half span."""
    mesh = component.get_editor_property("static_mesh")
    assert mesh and mesh.get_path_name() == "/Engine/BasicShapes/Cube.Cube", component.get_path_name()
    center = xyz(component.get_editor_property("relative_location"))
    scale = xyz(component.get_editor_property("relative_scale3d"))
    rotation = component.get_editor_property("relative_rotation")
    turns = round(rotation.yaw / 90)
    assert abs(rotation.yaw - 90 * turns) < 0.01 and abs(rotation.pitch) < 0.01 and abs(rotation.roll) < 0.01
    rotate_axes = (1, 0) if turns % 2 else (0, 1)
    for world_axis, scale_axis in enumerate(rotate_axes):
        half_cm = 50 * scale[scale_axis]
        edge_cm = [center[world_axis] - half_cm, center[world_axis] + half_cm]
        # The source jambs have one edge near the aperture and one near the perimeter.
        # Full walls and the floor have both edges at the perimeter.
        new_edges_cm = [
            edge - math.copysign(BASE_HALF_SPAN_CM - HALF_SPAN_CM, edge)
            if abs(edge) > HALF_SPAN_CM else edge
            for edge in edge_cm
        ]
        low, high = new_edges_cm
        assert high > low and low >= -HALF_SPAN_CM - 0.01 and high <= HALF_SPAN_CM + 0.01, (
            component.get_name(), edge_cm, new_edges_cm
        )
        center[world_axis] = (low + high) / 2
        scale[scale_axis] = (high - low) / 100
    return ue.Vector(*center), ue.Vector(*scale)


def resized_openings(source_defaults):
    openings = list(source_defaults.openings)
    for opening in openings:
        axis, sign = SIDE_AXES[str(opening.opening_id)]
        transform = opening.entry_transform_local
        marker_cm = xyz(transform.translation)
        marker_cm[axis] -= sign * (BASE_HALF_SPAN_CM - HALF_SPAN_CM)
        transform.set_editor_property("translation", ue.Vector(*marker_cm))
        opening.set_editor_property("entry_transform_local", transform)
    return openings


def save_module(source, destination, source_defaults, template_id):
    blueprint = ASSETS.load_asset(destination) if ASSETS.does_asset_exist(destination) else ASSETS.duplicate_asset(
        source.get_path_name(), destination
    )
    assert blueprint, destination
    source_components = component_templates(source)
    target_components = component_templates(blueprint)
    assert source_components.keys() == target_components.keys()
    blueprint.modify()
    for name, component in target_components.items():
        location, scale = resized_geometry(source_components[name])
        component.modify()
        component.set_editor_property("relative_location", location)
        component.set_editor_property("relative_scale3d", scale)
    ue.BlueprintEditorLibrary.compile_blueprint(blueprint)
    defaults = template_defaults(destination)
    defaults.modify()
    defaults.set_editor_property("template_id", ue.Name(template_id))
    defaults.set_editor_property("footprint_in_grid_steps", ue.IntPoint(int(HALF_SPAN_CM * 2 / GRID_STEP_CM), int(HALF_SPAN_CM * 2 / GRID_STEP_CM)))
    defaults.set_editor_property("openings", resized_openings(source_defaults))
    return blueprint


def assert_vector(actual, expected):
    assert all(abs(a - b) < 0.02 for a, b in zip(xyz(actual), xyz(expected))), (actual, expected)


def verify_components(source, blueprint):
    source_components = component_templates(source)
    target_components = component_templates(blueprint)
    assert source_components.keys() == target_components.keys()
    for name, component in target_components.items():
        source_component = source_components[name]
        location, scale = resized_geometry(source_component)
        assert_vector(component.get_editor_property("relative_location"), location)
        assert_vector(component.get_editor_property("relative_scale3d"), scale)
        assert component.get_editor_property("relative_rotation") == source_component.get_editor_property("relative_rotation")
        assert component.get_editor_property("static_mesh") == source_component.get_editor_property("static_mesh")
        assert component.get_material(0) == source_component.get_material(0)
        assert component.get_collision_enabled() == source_component.get_collision_enabled()
        assert component.get_collision_response_to_channel(ue.CollisionChannel.ECC_PAWN) == (
            source_component.get_collision_response_to_channel(ue.CollisionChannel.ECC_PAWN)
        )


def verify_spawn(defaults, standard):
    subsystem = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    world = ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world()
    hero = template_defaults("/Game/Blueprints/Combat/BP_CombatCharacter")
    capsule = hero.capsule_component
    radius = capsule.get_scaled_capsule_radius()
    half_height = capsule.get_scaled_capsule_half_height()
    profile = capsule.get_collision_profile_name()
    location = ue.Vector(100000, 100000, 0)
    actor = subsystem.spawn_actor_from_class(defaults.get_class(), location, ue.Rotator(), transient=True)
    assert actor
    try:
        assert_vector(actor.get_actor_scale3d(), ue.Vector(1, 1, 1))
        collision_bounds = {}
        components = {component.get_name(): component for component in actor.get_components_by_class(ue.StaticMeshComponent)}
        floor = components["Floor"]
        assert str(floor.get_collision_profile_name()) == "BlockAll"
        pawn_channel = ue.CollisionChannel.ECC_PAWN
        pawn_blocking_response = floor.get_collision_response_to_channel(pawn_channel)
        for component in components.values():
            if (component.get_collision_enabled() in (ue.CollisionEnabled.QUERY_ONLY, ue.CollisionEnabled.QUERY_AND_PHYSICS)
                    and component.get_collision_response_to_channel(pawn_channel) == pawn_blocking_response):
                center, extent, _ = ue.SystemLibrary.get_component_bounds(component)
                lower = xyz(center - location - extent)
                upper = xyz(center - location + extent)
                collision_bounds[component.get_name()] = (lower, upper)
        floor_min, floor_max = collision_bounds["Floor"]
        assert floor_min[:2] == [-HALF_SPAN_CM] * 2 and floor_max == [HALF_SPAN_CM, HALF_SPAN_CM, 0], collision_bounds
        structure = {name: bounds for name, bounds in collision_bounds.items() if name != "Floor"}
        for bounds in structure.values():
            assert all(abs(value) <= HALF_SPAN_CM + 0.02 for row in bounds for value in row[:2]), bounds

        openings = {}
        for opening in defaults.openings:
            name = str(opening.opening_id)
            normal, sign = SIDE_AXES[name]
            tangent = 1 - normal
            half_width = standard.clear_width_cm / 2
            landing_cm = (HALF_SPAN_CM - standard.landing_depth_cm, HALF_SPAN_CM)
            side_parts = []
            for part, (low, high) in structure.items():
                normal_bounds = sorted((sign * low[normal], sign * high[normal]))
                if normal_bounds[1] > landing_cm[0] + 0.02:
                    assert not (low[tangent] < half_width - 0.02 and high[tangent] > -half_width + 0.02
                                and low[2] < standard.clear_height_cm - 0.02 and high[2] > 0.02), (name, part, low, high)
                if abs(normal_bounds[1] - HALF_SPAN_CM) < 0.02:
                    side_parts.append((low[tangent], high[tangent], low[2], high[2]))
            assert any(abs(high + half_width) < 0.02 and low_z <= 0 < high_z
                       for low, high, low_z, high_z in side_parts), (name, side_parts)
            assert any(abs(low - half_width) < 0.02 and low_z <= 0 < high_z
                       for low, high, low_z, high_z in side_parts), (name, side_parts)
            assert any(low <= -half_width and high >= half_width and abs(low_z - standard.clear_height_cm) < 0.02
                       for low, high, low_z, high_z in side_parts), (name, side_parts)
            marker_cm = xyz(opening.entry_transform_local.translation)
            marker_depth = HALF_SPAN_CM - sign * marker_cm[normal]
            assert standard.insert_depth_per_side_cm < marker_depth <= standard.landing_depth_cm
            assert abs(marker_cm[tangent]) < 0.02 and abs(marker_cm[2] - half_height) < 0.02
            marker = ue.Vector(*marker_cm)
            threshold_cm = marker_cm.copy()
            threshold_cm[normal] = sign * HALF_SPAN_CM
            threshold = ue.Vector(*threshold_cm)
            lift = ue.Vector(0, 0, 2.5)
            marker_floor = location + marker - ue.Vector(0, 0, half_height)
            floor_hit = ue.SystemLibrary.line_trace_single_by_profile(
                world, marker_floor + ue.Vector(0, 0, 20), marker_floor - ue.Vector(0, 0, 20),
                profile, False, [], ue.DrawDebugTrace.NONE, True
            )
            assert floor_hit and abs(floor_hit.to_tuple()[5].z - location.z) < 0.02, (name, marker_cm)
            assert not ue.SystemLibrary.capsule_trace_single_by_profile(
                world, location + marker + lift, location + threshold + lift, radius, half_height,
                profile, False, [], ue.DrawDebugTrace.NONE, True
            ), (name, marker_cm, threshold_cm)
            openings[name] = {"marker_cm": marker_cm, "marker_depth_cm": marker_depth, "capsule_sweep_clear": True}
        return {"pawn_blocking_bounds_cm": collision_bounds, "openings": openings}
    finally:
        assert subsystem.destroy_actor(actor)


def verify_mixed_corner_chain(standard):
    """Prove the small corner between compatible modules in the Editor world."""
    placements = (
        ("Straight", 0, 0, 0, 1200),
        ("SmallTurn", 1800, 0, 0, 600),
        ("SmallStraight", 1800, 1200, 90, 600),
        ("Straight", 1800, 3000, 90, 1200),
    )
    seams = ((1200, 0, 1, 0), (1800, 600, 0, 1), (1800, 1800, 0, 1))

    return verify_chain(standard, placements, seams, ((1600, 0, 1800, 200), (1800, 1000, 1800, 1400)))


def verify_chain(standard, placements, seams, interior_segments):
    subsystem = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    world = ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world()
    capsule = template_defaults("/Game/Blueprints/Combat/BP_CombatCharacter").capsule_component
    radius = capsule.get_scaled_capsule_radius()
    half_height = capsule.get_scaled_capsule_half_height()
    profile = capsule.get_collision_profile_name()
    no_draw = ue.DrawDebugTrace.NONE
    origin = ue.Vector(100000, 100000, 0)
    actors = []
    floors = []

    def floor_support(point):
        offset = ue.Vector(0, 0, 20)
        hit = ue.SystemLibrary.line_trace_single_by_profile(
            world, origin + point + offset, origin + point - offset, profile, False, [], no_draw, True
        )
        assert hit and abs(hit.to_tuple()[5].z - origin.z) < 0.02 and hit.to_tuple()[7].z > 0.95, point

    def sweep_both_ways(first, second):
        lift = ue.Vector(0, 0, half_height + 2.5)
        for start, end in ((first, second), (second, first)):
            hit = ue.SystemLibrary.capsule_trace_single_by_profile(
                world, origin + start + lift, origin + end + lift, radius, half_height,
                profile, False, [], no_draw, True
            )
            assert not hit, (start, end, hit)

    try:
        for name, x, y, yaw, half_span in placements:
            actor_class = ASSETS.load_blueprint_class(f"{ROOM_ROOT}{name}")
            assert actor_class, name
            actor = subsystem.spawn_actor_from_class(
                actor_class, origin + ue.Vector(x, y, 0), ue.Rotator(yaw=yaw), transient=True
            )
            assert actor, name
            actors.append(actor)
            floor, = [mesh for mesh in actor.get_components_by_class(ue.StaticMeshComponent)
                      if mesh.get_name() == "Floor"]
            center, extent, _ = ue.SystemLibrary.get_component_bounds(floor)
            local_center = center - origin
            assert_vector(local_center + ue.Vector(0, 0, extent.z), ue.Vector(x, y, 0))
            assert abs(extent.x - half_span) < 0.02 and abs(extent.y - half_span) < 0.02
            for placed_floor in floors:
                # Interior overlap requires strictly positive overlap on both axes.
                other_x, other_y, other_half = placed_floor
                assert (abs(x - other_x) >= extent.x + other_half - 0.02
                        or abs(y - other_y) >= extent.y + other_half - 0.02), (name, placed_floor)
            floors.append((x, y, half_span))

        approaches = []
        for seam_x, seam_y, normal_x, normal_y in seams:
            threshold = ue.Vector(seam_x, seam_y, 0)
            normal = ue.Vector(normal_x, normal_y, 0)
            tangent = ue.Vector(-normal_y, normal_x, 0)
            depth = standard.landing_depth_cm
            # Keep each offset capsule inside the certified aperture and test both jamb approaches.
            lateral_cm = standard.clear_width_cm / 2 - radius - 5
            assert lateral_cm > 0
            for offset_cm in (-lateral_cm, 0, lateral_cm):
                crossing = threshold + tangent * offset_cm
                first, second = crossing - normal * depth, crossing + normal * depth
                for point in (first, crossing - normal * 5, crossing, crossing + normal * 5, second):
                    floor_support(point)
                sweep_both_ways(first, second)
            approaches.append({"threshold_cm": xyz(threshold), "swept_offsets_cm": [-lateral_cm, 0, lateral_cm]})

        for x1, y1, x2, y2 in interior_segments:
            first, second = ue.Vector(x1, y1, 0), ue.Vector(x2, y2, 0)
            floor_support((first + second) * 0.5)
            sweep_both_ways(first, second)
        return {
            "floor_bounds_xy_cm": [
                [[x - half_span, y - half_span], [x + half_span, y + half_span]]
                for x, y, half_span in floors
            ],
            "route_bounds_xy_cm": [
                [min(x - half_span for x, _, half_span in floors), min(y - half_span for _, y, half_span in floors)],
                [max(x + half_span for x, _, half_span in floors), max(y + half_span for _, y, half_span in floors)],
            ],
            "seams": approaches,
            "interior_two_way_capsule_sweeps": len(interior_segments),
        }
    finally:
        for actor in reversed(actors):
            assert subsystem.destroy_actor(actor)


def run():
    mode = os.environ.get("GS_34_MODULE_MODE", "Save")
    assert mode in ("Save", "Verify"), mode
    standard = ASSETS.load_asset(STANDARD_PATH)
    assert (standard.grid_step_cm, standard.clear_width_cm, standard.clear_height_cm, standard.landing_depth_cm) == (
        200, 340, 300, 400
    )
    result = {}
    for name, expected_sides in ROOMS.items():
        source_path = f"{ROOM_ROOT}{name}"
        destination = f"{ROOM_ROOT}Small{name}"
        template_id = f"Rescue.Room.Small{name}"
        source = ASSETS.load_asset(source_path)
        source_defaults = template_defaults(source_path)
        if mode == "Save":
            blueprint = save_module(source, destination, source_defaults, template_id)
        else:
            blueprint = ASSETS.load_asset(destination)
        assert blueprint, destination
        defaults = template_defaults(destination)
        assert str(defaults.template_id) == template_id
        assert (defaults.footprint_in_grid_steps.x, defaults.footprint_in_grid_steps.y) == (6, 6)
        assert list(defaults.allowed_yaw_quarter_turns) == [0, 1, 2, 3]
        assert tuple(str(item.opening_id) for item in defaults.openings) == expected_sides
        assert [tuple(str(side) for side in item.opening_ids) for item in defaults.allowed_active_opening_sets] == [
            expected_sides
        ]
        for saved, expected in zip(defaults.openings, resized_openings(source_defaults)):
            assert saved.format_id == standard.format_id
            assert saved.side == expected.side and saved.allowed_inserts == expected.allowed_inserts
            assert saved.allows_entry and saved.allows_exit
            assert_vector(saved.entry_transform_local.translation, expected.entry_transform_local.translation)
            assert saved.entry_transform_local.rotation == expected.entry_transform_local.rotation
        verify_components(source, blueprint)
        result[name] = {"asset": destination, "template_id": template_id, **verify_spawn(defaults, standard)}
        if mode == "Save":
            assert ASSETS.save_loaded_asset(blueprint, only_if_is_dirty=False), destination

    saved = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir()))
    report = Path(os.environ.get(
        "GS_34_MODULE_RESULT", str(saved / f"SmallExpeditionRooms/34/ModuleAuthoring/Modules{mode}.json")
    ))
    report.parent.mkdir(parents=True, exist_ok=True)
    evidence = {"mode": mode, "modules": result}
    if mode == "Verify":
        evidence["mixed_corner_chain"] = verify_mixed_corner_chain(standard)
    report.write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
    ue.log(f"GIRLSAVIOR_34_MODULES_{mode.upper()}_OK report={report}")


if __name__ == "__main__":
    run()
