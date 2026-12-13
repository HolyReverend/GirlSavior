"""Run in UE Editor with GS35_MODE=Modules, Catalogs, Activate or Verify."""
import json
import os
from pathlib import Path
import sys
import unreal as ue

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(1, str(Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())) / "Tests"))
import AuthorSmallExpeditionRoomModules34 as rooms
from AuthorLioraRouteVariety33 import props

MODE = os.environ.get("GS35_MODE", "Verify")
OUTPUT = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "MediumExpeditionRooms/35"
DATA = "/Game/Data/DataAssets/Expeditions/"
ASSETS = ue.EditorAssetLibrary
STANDARD = rooms.STANDARD_PATH + "1m"
ROOMS = ("End", "Straight", "Turn", "Junction", "SmallStraight", "SmallTurn")
MEDIUM = ("End", "Straight", "Junction")


def duplicate(source, path):
    asset = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else ASSETS.duplicate_asset(source, path)
    assert asset, path
    asset.modify()
    return asset


def modules():
    rooms.HALF_SPAN_CM = 900
    rooms.GRID_STEP_CM = 100
    if MODE == "Modules":
        standard = duplicate(rooms.STANDARD_PATH, STANDARD)
        props(standard, grid_step_cm=100)
        assert ASSETS.save_loaded_asset(standard, False)
    standard = ASSETS.load_asset(STANDARD)
    assert standard and standard.grid_step_cm == 100
    result = {}
    for name in (*ROOMS, *("Medium" + key for key in MEDIUM)):
        medium = name.startswith("Medium")
        source_path = rooms.ROOM_ROOT + name.removeprefix("Medium")
        path = rooms.ROOM_ROOT + "Metric" + name
        original = rooms.template_defaults(source_path)
        size = 18 if medium else 2 * original.footprint_in_grid_steps.x
        if MODE == "Modules":
            if medium:
                asset = rooms.save_module(ASSETS.load_asset(source_path), path, original, "Rescue.Room." + name)
            else:
                asset = duplicate(source_path, path)
                defaults = rooms.template_defaults(path)
                defaults.modify()
                props(defaults, footprint_in_grid_steps=ue.IntPoint(size, size))
            assert ASSETS.save_loaded_asset(asset, False)
        defaults = rooms.template_defaults(path)
        assert defaults.footprint_in_grid_steps == ue.IntPoint(size, size), path
        assert all(row.format_id == standard.format_id for row in defaults.openings)
        if medium:
            rooms.verify_components(ASSETS.load_asset(source_path), ASSETS.load_asset(path))
            result[name] = rooms.verify_spawn(defaults, standard)
        else:
            assert original.template_id == defaults.template_id
            result[name] = size
    result["joins"] = rooms.verify_chain(standard, (
        ("MetricStraight", 0, 0, 0, 1200), ("MetricMediumStraight", 2100, 0, 0, 900),
        ("MetricSmallStraight", 3600, 0, 0, 600)),
        ((1200, 0, 1, 0), (3000, 0, 1, 0)), ((0, 0, 2100, 0), (2100, 0, 3600, 0)))
    OUTPUT.mkdir(parents=True, exist_ok=True)
    (OUTPUT / (MODE + "Modules.json")).write_text(json.dumps(result, indent=2))
    return standard


standard = modules()
ue.log("GS35_MODULES_OK")


def anchor(x, y, z=0, yaw=0):
    return ue.Transform(location=ue.Vector(x, y, z), rotation=ue.Rotator(yaw=yaw))


def fit_hunt(shapes, variants, medium):
    # Keep one ordinary quiet variant when the budget excludes the puzzle.
    quiet = next(row for row in variants if str(row.variant_id).endswith(".Passage.Straight.Fixed"))
    props(quiet, template_ids=[*quiet.template_ids, medium.template_id])
    liora = ASSETS.load_asset(DATA + "DA_ExpeditionAssembly_RescueLioraPuzzles")
    blocker = next(row.copy() for row in liora.variants if str(row.variant_id).endswith(".CapriciousDoorI"))
    props(blocker, variant_id="Hunt.Stonebreaker.Variant.CapriciousDoorI",
          family_id="Hunt.Stonebreaker.Family.CapriciousDoor", allowed_slot_roles=["Passage"],
          template_ids=[medium.template_id, "Rescue.Room.Straight"], allowed_yaw_quarter_turns=[0],
          puzzle_id="Hunt.Stonebreaker.CapriciousDoor.Vase.I", puzzle_cache_id="Hunt.Stonebreaker.CapriciousDoor.Cache",
          puzzle_anchors=ue.GirlSaviorExpeditionPuzzleAnchors(
              primary_action=anchor(650, 400, 90), secondary_action=anchor(-180, 420, 90),
              cache=anchor(450, -430, 0, 90)))
    variants.append(blocker)
    pilots = 0
    for shape in list(shapes):
        if not str(shape.shape_id).endswith(".EastRun") or not shape.allow_new_departures:
            continue
        path = list(map(str, shape.primary_path))
        slots = list(shape.slots)
        by_id = {str(slot.slot_id): slot for slot in slots}
        candidate = by_id[path[-4]]
        assert str(candidate.role_id) == "Passage" and str(by_id[path[-3]].role_id) == "QuietApproach"
        assert candidate.required_variant_id == quiet.variant_id, candidate.required_variant_id
        gate, = [link for link in shape.links if link.first_slot_id == candidate.slot_id
                 and str(link.second_slot_id) == path[-3]]
        for size in (18, 24):
            control = shape.copy()
            control_slots = list(control.slots)
            for slot in control_slots:
                index = path.index(str(slot.slot_id))
                if index == len(path) - 4:
                    props(slot, required_variant_id=blocker.variant_id, maximum_footprint=ue.IntPoint(size, size),
                          allows_blocking_puzzle=True, puzzle_gate_connection_id=gate.connection_id)
                if index >= len(path) - 4:
                    shift = (24 - size) // (2 if index == len(path) - 4 else 1)
                    props(slot, grid_center=ue.IntPoint(slot.grid_center.x - shift, slot.grid_center.y))
            props(control, slots=control_slots, allow_new_departures=False,
                  shape_id=f"MediumRooms35.Comparison.Hunt{size}.Path{len(path)}")
            shapes.append(control)
        props(candidate, maximum_footprint=ue.IntPoint(18, 18), required_variant_id="None",
              allows_blocking_puzzle=True, puzzle_gate_connection_id=gate.connection_id)
        for index, key in enumerate(path[-4:]):
            slot = by_id[key]
            props(slot, grid_center=ue.IntPoint(slot.grid_center.x - (3 if index == 0 else 6), slot.grid_center.y))
        props(shape, slots=slots)
        pilots += 1
    assert pilots


def create_catalog(card, original, path):
    from MediumLioraLayouts35 import fit_liora, check_physical_layout
    catalog = duplicate(original.get_path_name(), path)
    shapes = [row.copy() for row in original.shapes]
    variants = [row.copy() for row in original.variants]
    for shape in shapes:
        slots = list(shape.slots)
        for slot in slots:
            props(slot, grid_center=ue.IntPoint(slot.grid_center.x * 2, slot.grid_center.y * 2),
                  maximum_footprint=ue.IntPoint(slot.maximum_footprint.x * 2, slot.maximum_footprint.y * 2))
        props(shape, slots=slots)
    templates = []
    medium = {}
    for key in ROOMS + tuple("Medium" + key for key in MEDIUM):
        module = ASSETS.load_blueprint_class(rooms.ROOM_ROOT + "Metric" + key)
        defaults = ue.get_default_object(module)
        if card == "HuntStonebreaker" and key not in ("End", "Turn", "Straight", "MediumStraight"):
            continue
        template = ue.GirlSaviorExpeditionAssemblyTemplate(
            template_id=defaults.template_id, region_id=original.region_id, module_class=module,
            footprint_in_grid_steps=defaults.footprint_in_grid_steps, openings=defaults.openings,
            allowed_yaw_quarter_turns=defaults.allowed_yaw_quarter_turns,
            allowed_active_opening_sets=defaults.allowed_active_opening_sets)
        templates.append(template)
        if key.startswith("Medium"):
            medium[key.removeprefix("Medium")] = template
    if card == "RescueLiora":
        fit_liora(ue, shapes, variants, medium)
        for variant in variants:
            if "MusicalPlates" in str(variant.variant_id):
                anchors = variant.puzzle_anchors
                props(anchors, primary_action=anchor(430, -255, 90, 90), secondary_action=anchor(430, 255, 90, 90),
                      display=anchor(250, -500))
                props(variant, puzzle_anchors=anchors)
    else:
        fit_hunt(shapes, variants, medium["Straight"])
    for shape in shapes:
        if shape.allow_new_departures or str(shape.shape_id).startswith("MediumRooms35.Comparison.Hunt"):
            check_physical_layout(shape)
    props(catalog, standard=standard, revision=original.revision + 1, templates=templates, shapes=shapes, variants=variants)
    errors = list(catalog.get_assembly_validation_errors())
    assert not errors, errors
    assert ASSETS.save_loaded_asset(catalog, False)
    return catalog


def connect(card, catalog):
    levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    assert levels.load_level("/Game/Maps/TestMaps/" + card + "Generated")
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem).get_all_level_actors()
    route, = [actor for actor in actors if isinstance(actor, ue.GirlSaviorExpeditionRoute)]
    nav, = [actor for actor in actors if isinstance(actor, ue.NavMeshBoundsVolume)]
    definition = ASSETS.load_asset(DATA + "DA_Expedition_" + card)
    if MODE == "Activate":
        route.modify()
        props(route, generated_medium_room_assembly_catalog=catalog)
        center, extent = nav.get_actor_bounds(False)
        if card == "RescueLiora" and center.y + extent.y < 13400:
            nav.modify()
            scale = nav.get_actor_scale3d()
            scale.y *= (13400 - center.y) / extent.y
            nav.set_actor_scale3d(scale)
        assert levels.save_current_level()
        policy = definition.launch_policy
        props(policy, assembly_catalog=catalog)
        definition.modify()
        props(definition, launch_policy=policy)
        assert ASSETS.save_loaded_asset(definition, False)
    assert route.get_editor_property("generated_medium_room_assembly_catalog") == catalog
    assert definition.launch_policy.assembly_catalog == catalog
    center, extent = nav.get_actor_bounds(False)
    for shape in catalog.shapes:
        if shape.allow_new_departures or str(shape.shape_id).startswith("MediumRooms35.Comparison.EastArcLargeJunctions") and not str(shape.shape_id).endswith(".Core"):
            for slot in shape.slots:
                for axis in ("x", "y"):
                    assert abs(getattr(slot.grid_center, axis) * 100 - getattr(center, axis)) + slot.maximum_footprint.x * 50 <= getattr(extent, axis) + 1, (shape.shape_id, slot.slot_id, center, extent)


if MODE in ("Catalogs", "Activate", "Verify"):
    report = {}
    for card in ("RescueLiora", "HuntStonebreaker"):
        base = DATA + "DA_ExpeditionAssembly_" + card
        original = ASSETS.load_asset(base + ("SmallRooms" if card == "RescueLiora" else ""))
        path = base + "MediumRooms"
        catalog = create_catalog(card, original, path) if MODE == "Catalogs" else ASSETS.load_asset(path)
        assert catalog and catalog.revision == original.revision + 1 and catalog.standard == standard
        errors = list(catalog.get_assembly_validation_errors())
        assert not errors, errors
        report[card] = {str(shape.shape_id): {str(slot.slot_id): [slot.grid_center.x, slot.grid_center.y,
                        slot.maximum_footprint.x] for slot in shape.slots} for shape in catalog.shapes if shape.allow_new_departures}
        if MODE != "Catalogs":
            connect(card, catalog)
    (OUTPUT / (MODE + "Layouts.json")).write_text(json.dumps(report, indent=2))
    ue.log("GS35_CATALOGS_OK")
