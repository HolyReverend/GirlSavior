"""Publish the separate puzzle catalog and reopen it with the generated rescue shell."""

import os
import traceback

import unreal


ROOT = "/Game/Data/DataAssets/Expeditions"
BASELINE = f"{ROOT}/DA_ExpeditionAssembly_RescueLiora"
PUZZLE_CATALOG = f"{ROOT}/DA_ExpeditionAssembly_RescueLioraPuzzles"
PUZZLES = f"{ROOT}/Puzzles"
SHELL = "/Game/Maps/TestMaps/RescueLioraGenerated"
SIDE_MAP = "/Game/Maps/TestMaps/RescueLioraPuzzleSide"
GATE_VARIANT = "Rescue.Liora.Variant.CapriciousDoorI"
ASSETS = unreal.EditorAssetLibrary
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)


def props(asset, **values):
    for key, value in values.items():
        asset.set_editor_property(key, value)


def one(cls):
    matches = [actor for actor in ACTORS.get_all_level_actors() if isinstance(actor, cls)]
    assert len(matches) == 1, (cls, len(matches))
    return matches[0]


def anchor(x, y, z, yaw=0):
    return unreal.Transform(location=unreal.Vector(x, y, z), rotation=unreal.Rotator(yaw=yaw))


def variant(name, family, role, tier, template, allowed_yaws, definition, puzzle_id, anchors):
    return unreal.GirlSaviorExpeditionAssemblyVariant(
        variant_id=f"Rescue.Liora.Variant.{name}", family_id=f"Rescue.Liora.Family.{family}",
        type=unreal.GirlSaviorExpeditionRoomContentType.PUZZLE, tier=tier,
        template_ids=[f"Rescue.Room.{template}"], allowed_slot_roles=["Variable" if role == "BLOCKING" else "Pocket"],
        allowed_yaw_quarter_turns=allowed_yaws, wave_mode=unreal.GirlSaviorExpeditionWaveMode.AUTHORED,
        room_capacity=0, approach_capacity=0, puzzle_role=getattr(unreal.GirlSaviorExpeditionPuzzleRole, role),
        puzzle_definition=ASSETS.load_asset(f"{PUZZLES}/{definition}"), puzzle_id=puzzle_id,
        puzzle_cache_id=f"{puzzle_id.removesuffix('.Vase.I')}.Cache", puzzle_anchors=anchors)


def with_east_quiet_branch(shape):
    approach_x = 0 if shape.path_length == 12 else -1
    centers = {
        "Rescue.Liora.QuietShooter": (-1, 0), "Rescue.Liora.QuietCharger": (-1, 1),
        "Rescue.Liora.RiskShooter": (-2, 1), "Rescue.Liora.RiskCharger": (-2, 2),
        "Rescue.Liora.Pocket": (0, 0), "Rescue.Liora.SharedVariable": (-1, 2),
        "Rescue.Liora.Approach": (approach_x, 2),
        "Supply.Storage": (approach_x + 1, 2), "Supply.Cache": (approach_x + 2, 2),
    }
    alternate = shape.copy()
    slots = list(alternate.slots)
    for slot in slots:
        center = centers.get(str(slot.slot_id))
        if center is not None:
            props(slot, grid_center=unreal.IntPoint(center[0] * 12, center[1] * 12))
    props(alternate, shape_id=f"{shape.shape_id}.EastQuiet", slots=slots)
    return alternate


def configure_catalog(catalog, baseline):
    shapes = list(baseline.shapes)
    for shape in shapes:
        rows = list(shape.slots)
        pocket = next(row for row in rows if str(row.slot_id) == str(shape.pocket_slot_id))
        props(pocket, allows_side_puzzle=True)
        if shape.path_length == 12:
            variable = next(row for row in rows if str(row.role_id) == "Variable")
            opening = next(link for link in shape.links
                           if str(link.first_slot_id) == str(variable.slot_id) and str(link.second_slot_id).endswith(".Approach"))
            props(variable, allows_blocking_puzzle=True, requires_blocking_puzzle=True,
                  puzzle_gate_connection_id=opening.connection_id)
        props(shape, slots=rows)
    # The long junction keeps yaw 180 in both shapes. The pockets face west or south.
    gate_anchors = unreal.GirlSaviorExpeditionPuzzleAnchors(
        primary_action=anchor(-930, 0, 90, 180), secondary_action=anchor(-460, -390, 90, -105),
        cache=anchor(-795, 420, 0, 180))
    plates_anchors = unreal.GirlSaviorExpeditionPuzzleAnchors(
        primary_action=anchor(400, 0, 90, 90), secondary_action=anchor(400, 225, 90, 90),
        display=anchor(485, 0, 0, 225), cache=anchor(-510, 720, 0, 90),
        plates=[anchor(-y, x, 0, 225) for x, y in ((-225, -125), (225, -125), (-225, 225), (225, 225))])
    puzzle_variants = [
        variant("CapriciousDoorI", "CapriciousDoor", "BLOCKING", 1, "Junction", [2], "DA_Puzzle_CapriciousDoor_Vase_I",
                "Rescue.Liora.CapriciousDoor.Vase.I", gate_anchors),
        variant("MusicalPlatesI", "MusicalPlates", "SIDE", 1, "End", [2, 3], "DA_Puzzle_MusicalPlates_I",
                "Rescue.Liora.MusicalPlates", plates_anchors),
        variant("MusicalPlatesIII", "MusicalPlates", "SIDE", 3, "End", [2, 3], "DA_Puzzle_MusicalPlates_III",
                "Rescue.Liora.MusicalPlates", plates_anchors),
    ]
    alternate_shapes = [with_east_quiet_branch(shape) for shape in shapes]
    props(catalog, revision=2, shapes=[*shapes, *alternate_shapes], variants=[*baseline.variants, *puzzle_variants],
          blocking_puzzle_fallback_definition=ASSETS.load_asset(f"{PUZZLES}/DA_Expedition_RescueLioraPuzzleGate"),
          blocking_puzzle_fallback_variant_id=GATE_VARIANT)
    errors = list(catalog.get_assembly_validation_errors())
    assert not errors, errors


def verify_saved_shapes(catalog, baseline):
    expected_names = {str(shape.shape_id) for shape in baseline.shapes}
    saved_shapes = {str(shape.shape_id): shape for shape in catalog.shapes}
    assert set(saved_shapes) == expected_names | {f"{name}.EastQuiet" for name in expected_names}
    assert catalog.revision == 2
    for original in baseline.shapes:
        saved = saved_shapes[str(original.shape_id)]
        alternate = saved_shapes[f"{original.shape_id}.EastQuiet"]
        centers = lambda shape: {str(slot.slot_id): (slot.grid_center.x, slot.grid_center.y) for slot in shape.slots}
        assert centers(original) == centers(saved)
        assert centers(with_east_quiet_branch(saved)) == centers(alternate)
        assert list(saved.primary_path) == list(alternate.primary_path)
        assert list(saved.alternate_path) == list(alternate.alternate_path)
    assert not list(catalog.get_assembly_validation_errors())
    unreal.log("GIRLSAVIOR_28_RESCUE_SHAPES_VERIFIED revision=2 shapes=4")


def run_catalog_only(mode):
    baseline = ASSETS.load_asset(BASELINE)
    catalog = ASSETS.load_asset(PUZZLE_CATALOG)
    assert baseline and catalog and baseline.revision == 1
    if mode == "Save":
        configure_catalog(catalog, baseline)
        assert ASSETS.save_loaded_asset(catalog)
    else:
        assert mode == "Verify"
    verify_saved_shapes(catalog, baseline)


def run():
    assert not LEVELS.is_in_play_in_editor()
    baseline = ASSETS.load_asset(BASELINE)
    assert baseline and baseline.revision == 1
    catalog = ASSETS.load_asset(PUZZLE_CATALOG) if ASSETS.does_asset_exist(PUZZLE_CATALOG) else ASSETS.duplicate_asset(BASELINE, PUZZLE_CATALOG)
    assert catalog
    configure_catalog(catalog, baseline)
    assert ASSETS.save_loaded_asset(catalog)
    assert LEVELS.load_level(SHELL)
    route = one(unreal.GirlSaviorExpeditionRoute)
    assert route.get_editor_property("generated_assembly_catalog") == baseline
    props(route, generated_puzzle_assembly_catalog=catalog)
    assert LEVELS.save_current_level()
    assert LEVELS.load_level(SIDE_MAP)
    plates = one(unreal.GirlSaviorMusicalPlates)
    plates.get_editor_property("hint_point").visual_mesh.set_static_mesh(None)
    assert LEVELS.save_current_level()
    assert LEVELS.load_level(SHELL)
    route = one(unreal.GirlSaviorExpeditionRoute)
    assert route.get_editor_property("generated_assembly_catalog") == baseline
    assert route.get_editor_property("generated_puzzle_assembly_catalog") == catalog
    assert not catalog.get_assembly_validation_errors() and not baseline.get_assembly_validation_errors()
    assert not list(one(unreal.GirlSaviorCombatEncounter).get_editor_property("rooms"))
    verify_saved_shapes(catalog, baseline)
    unreal.log("GIRLSAVIOR_15D_CATALOG_OK revisions=1,2 lengths=11,12 shapes=4 variants=3 fallback=GateI")


def tick(_):
    try:
        run()
    except Exception:
        unreal.log_error(traceback.format_exc())
    unreal.unregister_slate_post_tick_callback(handle)
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)
    unreal.SystemLibrary.quit_editor()


catalog_mode = os.environ.get("GS_28_ROUTE_VARIETY")
if catalog_mode:
    run_catalog_only(catalog_mode)
else:
    handle = unreal.register_slate_post_tick_callback(tick)
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
