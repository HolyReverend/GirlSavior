"""Fit Step 35 Liora departures on the 100 cm connection grid."""

from AuthorLioraRouteVariety33 import props


LARGE_METERS = 24
MEDIUM_METERS = 18
PILOT_ID = "MediumRooms35.Path11.EastArc"
CONTROL_ID = "MediumRooms35.Comparison.EastArcLargeJunctions"
MEDIUM_ROLES = {"Fork", "QuietApproach"}
POCKET_VARIANTS = {
    "Rescue.Liora.Variant.PocketQuiet",
    "Rescue.Liora.Variant.MusicalPlatesI",
    "Rescue.Liora.Variant.MusicalPlatesIII",
}


def room_centers(shape):
    return {str(slot.slot_id): (slot.grid_center.x, slot.grid_center.y) for slot in shape.slots}


def pocket_center(shape, centers, side_meters):
    pocket_id = str(shape.pocket_slot_id)
    pair, = [(str(link.first_slot_id), str(link.second_slot_id)) for link in shape.links
             if pocket_id in (str(link.first_slot_id), str(link.second_slot_id))]
    host_id, = set(pair) - {pocket_id}
    host_x, host_y = centers[host_id]
    pocket_x, pocket_y = centers[pocket_id]
    dx, dy = pocket_x - host_x, pocket_y - host_y
    assert (dx == 0) != (dy == 0), (str(shape.shape_id), pair)
    distance = (LARGE_METERS + side_meters) // 2
    return (host_x + distance * ((dx > 0) - (dx < 0)),
            host_y + distance * ((dy > 0) - (dy < 0)))


def fit_east_arc(shape, junction_meters):
    primary, alternate = [list(map(str, path)) for path in (shape.primary_path, shape.alternate_path)]
    assert len(primary) == len(alternate) == 17
    centers = room_centers(shape)
    # The first nine physical rooms retain the approved EastArc teaching approach.
    fork_x, approach_y = centers[primary[8]]
    fork_y = approach_y + (12 + junction_meters) // 2
    branch_offset = (LARGE_METERS + junction_meters) // 2
    merge_y = fork_y + 36
    centers[primary[9]] = (fork_x, fork_y)
    for path, direction in ((primary, -1), (alternate, 1)):
        branch_x = fork_x + direction * branch_offset
        for slot_id, y in zip(path[10:13], (fork_y, fork_y + 18, merge_y)):
            centers[slot_id] = (branch_x, y)
    centers[primary[13]] = (fork_x, merge_y)
    anchor_y = merge_y + (junction_meters + 12) // 2
    for slot_id, y in zip(primary[14:], (anchor_y, anchor_y + 18, anchor_y + 42)):
        centers[slot_id] = (fork_x, y)
    pocket_id = str(shape.pocket_slot_id)
    assert pocket_id != "None"
    centers[pocket_id] = (fork_x - branch_offset - (LARGE_METERS + MEDIUM_METERS) // 2, fork_y)
    return centers


def apply_fit(ue, shape, centers, medium_junctions, quiet_loop=False):
    pocket_id = str(shape.pocket_slot_id)
    slots = list(shape.slots)
    for slot in slots:
        slot_id = str(slot.slot_id)
        props(slot, grid_center=ue.IntPoint(*centers[slot_id]))
        if (medium_junctions or quiet_loop) and str(slot.role_id) in MEDIUM_ROLES:
            props(slot, required_variant_id=f"Rescue.Liora.Variant.WaveFree{slot.role_id}")
        if slot_id == pocket_id or (medium_junctions and str(slot.role_id) in MEDIUM_ROLES):
            props(slot, maximum_footprint=ue.IntPoint(MEDIUM_METERS, MEDIUM_METERS))
    props(shape, slots=slots)


def check_physical_layout(shape):
    centers = room_centers(shape)
    radii = {}
    for slot in shape.slots:
        width = slot.maximum_footprint.x
        assert width == slot.maximum_footprint.y and width in (12, MEDIUM_METERS, LARGE_METERS)
        radii[str(slot.slot_id)] = width // 2
    room_ids = list(centers)
    for index, first in enumerate(room_ids):
        ax, ay = centers[first]
        for second in room_ids[index + 1:]:
            bx, by = centers[second]
            spacing = radii[first] + radii[second]
            assert abs(ax - bx) >= spacing or abs(ay - by) >= spacing, (first, second)
    for link in shape.links:
        first, second = map(str, (link.first_slot_id, link.second_slot_id))
        ax, ay = centers[first]
        bx, by = centers[second]
        spacing = radii[first] + radii[second]
        assert (abs(ax - bx), abs(ay - by)) in ((spacing, 0), (0, spacing)), (first, second)


def fit_liora(ue, shapes, variants, templates):
    """Append fitted rows and route normal short-pocket departures to their compact copies."""
    by_id = {str(shape.shape_id): shape for shape in shapes}
    matched_variants = set()
    for variant in list(variants):
        variant_id = str(variant.variant_id)
        if variant_id in POCKET_VARIANTS:
            template = templates["End"]
        elif variant_id in ("Rescue.Liora.Variant.Fork", "Rescue.Liora.Variant.QuietApproach"):
            template = templates["Junction"]
            role = variant_id.rsplit(".", 1)[1]
            # A copied soft reference can retain the original profile path after assigning None.
            variant = ue.GirlSaviorExpeditionAssemblyVariant(
                variant_id=f"Rescue.Liora.Variant.WaveFree{role}", family_id=variant.family_id,
                type=variant.type, tier=variant.tier, allowed_slot_roles=[role],
                template_ids=["Rescue.Room.Junction"], wave_mode=ue.GirlSaviorExpeditionWaveMode.AUTHORED,
                room_capacity=0, approach_capacity=0)
            variants.append(variant)
        else:
            continue
        assert template.footprint_in_grid_steps.x == MEDIUM_METERS
        props(variant, template_ids=[*variant.template_ids, template.template_id])
        if template == templates["Junction"]:
            assert ",WaveProfile=None," in variant.export_text() and variant.wave_profile is None
        matched_variants.add(variant_id)
    assert len(matched_variants) == len(POCKET_VARIANTS) + len(MEDIUM_ROLES), matched_variants

    for original in list(shapes):
        original_id = str(original.shape_id)
        if not original.allow_new_departures or original.path_length != 11 or str(original.pocket_slot_id) == "None":
            continue
        assert original_id.startswith("SmallRooms34."), original_id
        compact_id = "MediumRooms35." + original_id.removeprefix("SmallRooms34.")
        core_source = by_id[str(original.core_shape_id)]
        original.allow_new_departures = False
        compact = original.copy()
        compact.allow_new_departures = True
        is_pilot = compact_id == PILOT_ID

        # Core rows supply the expansion's topology and content contract. The
        # symmetric compact loop depends on the physical Step 34 transitions.
        core = core_source.copy()
        core_centers = room_centers(core)
        core_centers[str(core.pocket_slot_id)] = pocket_center(core, core_centers, MEDIUM_METERS)
        apply_fit(ue, core, core_centers, medium_junctions=is_pilot)
        props(core, shape_id=compact_id + ".Core", allow_new_departures=False)
        shapes.append(core)
        props(compact, shape_id=compact_id, core_shape_id=str(core.shape_id))
        centers = room_centers(compact)
        centers[str(compact.pocket_slot_id)] = pocket_center(compact, centers, MEDIUM_METERS)
        if is_pilot:
            centers = fit_east_arc(compact, MEDIUM_METERS)
        apply_fit(ue, compact, centers, medium_junctions=is_pilot)
        check_physical_layout(compact)
        shapes.append(compact)

        if is_pilot:
            control_core = core.copy()
            control_slots = list(control_core.slots)
            for slot in control_slots:
                if str(slot.role_id) in MEDIUM_ROLES:
                    props(slot, maximum_footprint=ue.IntPoint(LARGE_METERS, LARGE_METERS))
            props(control_core, shape_id=CONTROL_ID + ".Core", slots=control_slots)
            shapes.append(control_core)
            control = original.copy()
            props(control, shape_id=CONTROL_ID, core_shape_id=str(control_core.shape_id))
            apply_fit(ue, control, fit_east_arc(control, LARGE_METERS), medium_junctions=False, quiet_loop=True)
            check_physical_layout(control)
            shapes.append(control)

    assert sum(str(shape.shape_id) == PILOT_ID for shape in shapes) == 1
    assert sum(str(shape.shape_id) == CONTROL_ID for shape in shapes) == 1
