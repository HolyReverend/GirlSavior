"""Publish the separate puzzle catalog and reopen it with the generated rescue shell."""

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


def variant(name, family, role, tier, template, yaw, definition, puzzle_id, anchors):
    return unreal.GirlSaviorExpeditionAssemblyVariant(
        variant_id=f"Rescue.Liora.Variant.{name}", family_id=f"Rescue.Liora.Family.{family}",
        type=unreal.GirlSaviorExpeditionRoomContentType.PUZZLE, tier=tier,
        template_ids=[f"Rescue.Room.{template}"], allowed_slot_roles=["Variable" if role == "BLOCKING" else "Pocket"],
        allowed_yaw_quarter_turns=[yaw], wave_mode=unreal.GirlSaviorExpeditionWaveMode.AUTHORED,
        room_capacity=0, approach_capacity=0, puzzle_role=getattr(unreal.GirlSaviorExpeditionPuzzleRole, role),
        puzzle_definition=ASSETS.load_asset(f"{PUZZLES}/{definition}"), puzzle_id=puzzle_id,
        puzzle_cache_id=f"{puzzle_id.removesuffix('.Vase.I')}.Cache", puzzle_anchors=anchors)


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
    # The long junction takes its three connected ports at yaw 180. The short pocket opens south at yaw 270.
    gate_anchors = unreal.GirlSaviorExpeditionPuzzleAnchors(
        primary_action=anchor(-930, 0, 90, 180), secondary_action=anchor(-460, -390, 90, -105),
        cache=anchor(-795, 420, 0, 180))
    plates_anchors = unreal.GirlSaviorExpeditionPuzzleAnchors(
        primary_action=anchor(400, 0, 90, 90), secondary_action=anchor(400, 225, 90, 90),
        display=anchor(485, 0, 0, 225), cache=anchor(-510, 720, 0, 90),
        plates=[anchor(-y, x, 0, 225) for x, y in ((-225, -125), (225, -125), (-225, 225), (225, 225))])
    puzzle_variants = [
        variant("CapriciousDoorI", "CapriciousDoor", "BLOCKING", 1, "Junction", 2, "DA_Puzzle_CapriciousDoor_Vase_I",
                "Rescue.Liora.CapriciousDoor.Vase.I", gate_anchors),
        variant("MusicalPlatesI", "MusicalPlates", "SIDE", 1, "End", 3, "DA_Puzzle_MusicalPlates_I",
                "Rescue.Liora.MusicalPlates", plates_anchors),
        variant("MusicalPlatesIII", "MusicalPlates", "SIDE", 3, "End", 3, "DA_Puzzle_MusicalPlates_III",
                "Rescue.Liora.MusicalPlates", plates_anchors),
    ]
    props(catalog, revision=2, shapes=shapes, variants=[*baseline.variants, *puzzle_variants],
          blocking_puzzle_fallback_definition=ASSETS.load_asset(f"{PUZZLES}/DA_Expedition_RescueLioraPuzzleGate"),
          blocking_puzzle_fallback_variant_id=GATE_VARIANT)
    errors = list(catalog.get_assembly_validation_errors())
    assert not errors, errors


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
    unreal.log("GIRLSAVIOR_15D_CATALOG_OK revisions=1,2 shapes=11,12 variants=3 fallback=GateI")


def tick(_):
    try:
        run()
    except Exception:
        unreal.log_error(traceback.format_exc())
    unreal.unregister_slate_post_tick_callback(handle)
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(tick)
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
