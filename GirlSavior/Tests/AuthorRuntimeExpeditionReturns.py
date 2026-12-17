"""GS_RETURN_MODE=Save adds missing rows. Verify reads back. VerifySaved also checks the last Save's original rows."""
import hashlib
import json
import os
from pathlib import Path
import sys

import unreal as ue

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import AuthorSmallExpeditionRoomModules34 as rooms


MODE = os.environ.get("GS_RETURN_MODE", "Verify")
OUTPUT = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "RuntimeExpeditionReturns"
EXPEDITION_CATALOG = "/Game/Data/DataAssets/Expeditions/DA_ExpeditionCatalog"
VARIANTS = {
    "Runtime.Return.Early": ("EarlyExit", ("SmallStraight", "SmallTurn")),
    "Runtime.Return.Final": ("FinalExit", ("SmallEnd",)),
    "Runtime.QuietPassage": ("QuietPassage", ("Straight", "Turn")),
}
METRIC = rooms.ROOM_ROOT + "Metric"
ASSETS = ue.EditorAssetLibrary


def generation_recipe(card):
    assert card, "Missing expedition card"
    recipe = card.get_editor_property("launch_policy").generation
    assert recipe and recipe.get_outer() == card, card.get_path_name()
    return recipe


def load_generated_missions():
    roster = ASSETS.load_asset(EXPEDITION_CATALOG)
    assert roster, EXPEDITION_CATALOG
    missions = {}
    for card in roster.get_editor_property("expeditions"):
        mission_id = str(card.get_editor_property("mission_id"))
        assert mission_id not in missions, mission_id
        missions[mission_id] = (card, generation_recipe(card))
    assert len(missions) == 7, list(missions)
    return missions


# Existing readback reports were keyed by the old recipe asset suffix.
LEGACY_SNAPSHOT_KEYS = {
    "RescueLioraEncounterRebalancePacing": "Rescue.Liora",
    "ReconnaissanceBorderlandEncounterRebalance": "Reconnaissance.Borderland",
    "ResourceGatheringEncounterRebalancePacing": "ResourceGathering.Weapon",
    "ResourceGatheringBorderlandEncounterRebalance": "ResourceGathering.Borderland",
    "SupplyVaultEncounterRebalance": "WeaponSearch.Shotgun",
    "AbandonedGuardroomEncounterRebalance": "WeaponSearch.AssaultRifle",
    "HuntStonebreakerEncounterRebalance": "Hunt.Stonebreaker",
}


def mission_snapshot_keys(snapshot):
    return {LEGACY_SNAPSHOT_KEYS.get(key, key): rows for key, rows in snapshot.items()}


def verify_end(standard):
    source = ASSETS.load_asset(METRIC + "End")
    original = rooms.template_defaults(METRIC + "End")
    destination = METRIC + "SmallEnd"
    rooms.GRID_STEP_CM = standard.grid_step_cm
    if MODE == "Save" and not ASSETS.does_asset_exist(destination):
        blueprint = rooms.save_module(source, destination, original, "Rescue.Room.SmallEnd")
        assert ASSETS.save_loaded_asset(blueprint, False)
    defaults = rooms.template_defaults(destination)
    assert str(defaults.template_id) == "Rescue.Room.SmallEnd"
    assert defaults.footprint_in_grid_steps == ue.IntPoint(12, 12)
    assert list(defaults.allowed_yaw_quarter_turns) == list(original.allowed_yaw_quarter_turns)
    assert row_digest(defaults.allowed_active_opening_sets) == row_digest(original.allowed_active_opening_sets)
    opening, = defaults.openings
    assert str(opening.opening_id) == "East" and opening.format_id == standard.format_id
    assert opening.allows_entry and opening.allows_exit
    assert all(kind in opening.allowed_inserts for kind in (ue.GirlSaviorRoomInsert.GATE, ue.GirlSaviorRoomInsert.ARCH))
    rooms.verify_components(source, ASSETS.load_asset(destination))
    result = rooms.verify_spawn(defaults, standard)
    result["joins"] = {}
    for turn in defaults.allowed_yaw_quarter_turns:
        x, y = ((1, 0), (0, 1), (-1, 0), (0, -1))[turn]
        result["joins"][str(turn)] = rooms.verify_chain(
            standard, (("MetricSmallEnd", 0, 0, turn * 90, 600),
                       ("MetricStraight", x * 1800, y * 1800, turn * 90, 1200)),
            ((x * 600, y * 600, x, y),), ((0, 0, x * 1800, y * 1800),))
    return result


def row_digest(rows):
    return hashlib.sha256("\n".join(row.export_text() for row in rows).encode()).hexdigest()


def append_missing(rows, key, expected, added):
    matches = [row for row in rows if getattr(row, key) == getattr(expected, key)]
    if not matches and MODE == "Save":
        rows.append(expected)
        added.append(str(getattr(expected, key)))
    else:
        assert len(matches) == 1, (key, getattr(expected, key))
        assert matches[0].export_text() == expected.export_text(), (matches[0].export_text(), expected.export_text())


def prepare_catalog(mission_id, card, catalog, standard):
    assert catalog.standard == standard, mission_id
    templates, variants = list(catalog.templates), list(catalog.variants)
    added = []
    for variant_id, (role, names) in VARIANTS.items():
        ids = []
        for name in names:
            module = ASSETS.load_blueprint_class(METRIC + name)
            defaults = ue.get_default_object(module)
            size = 12 if name.startswith("Small") else 24
            assert defaults.footprint_in_grid_steps == ue.IntPoint(size, size)
            template = ue.GirlSaviorExpeditionAssemblyTemplate(
                template_id=defaults.template_id, region_id=catalog.region_id, module_class=module,
                footprint_in_grid_steps=defaults.footprint_in_grid_steps, openings=defaults.openings,
                allowed_yaw_quarter_turns=defaults.allowed_yaw_quarter_turns,
                allowed_active_opening_sets=defaults.allowed_active_opening_sets)
            append_missing(templates, "template_id", template, added)
            ids.append(defaults.template_id)
        # A wave-free quiet room uses Authored with empty profiles, like the existing small transitions.
        variant = ue.GirlSaviorExpeditionAssemblyVariant(
            variant_id=variant_id, family_id=variant_id, type=ue.GirlSaviorExpeditionRoomContentType.QUIET,
            allowed_slot_roles=[role], template_ids=ids, room_capacity=0, approach_capacity=0)
        append_missing(variants, "variant_id", variant, added)
    old_rows = {}
    for key in ("templates", "variants"):
        rows = list(getattr(catalog, key))
        old_rows[key] = (len(rows), row_digest(rows))
    if added:
        card.modify()
        catalog.modify()
        catalog.set_editor_property("templates", templates)
        catalog.set_editor_property("variants", variants)
    errors = list(catalog.get_assembly_validation_errors())
    assert not errors, (mission_id, errors)
    for key, (count, digest) in old_rows.items():
        assert row_digest(list(getattr(catalog, key))[:count]) == digest, (mission_id, key)
    return dict(added=added, revision=catalog.revision, original_rows=old_rows,
                templates=[str(row.template_id) for row in templates], variants=len(variants))


def run():
    assert MODE in ("Save", "Verify", "VerifySaved")
    standard = ASSETS.load_asset(rooms.STANDARD_PATH + "1m")
    assert standard and standard.grid_step_cm == 100
    evidence = dict(end=verify_end(standard), variants=VARIANTS, catalogs={})
    if MODE == "VerifySaved":
        saved = json.loads((OUTPUT / "Save.json").read_text(encoding="utf-8"))
        saved_catalogs = mission_snapshot_keys(saved["catalogs"])
        assert saved["end"] == json.loads(json.dumps(evidence["end"]))
    pending = []
    for mission_id, (card, catalog) in load_generated_missions().items():
        report = prepare_catalog(mission_id, card, catalog, standard)
        if MODE == "VerifySaved":
            baseline = saved_catalogs[mission_id]
            assert catalog.revision == baseline["revision"]
            for key in ("templates", "variants"):
                count, digest = baseline["original_rows"][key]
                assert row_digest(list(getattr(catalog, key))[:count]) == digest, (mission_id, key)
            report["preserved_original_rows"] = True
        evidence["catalogs"][mission_id] = report
        if report["added"]:
            pending.append(card)
    for card in pending:
        assert ASSETS.save_loaded_asset(card, False), card.get_path_name()
    OUTPUT.mkdir(parents=True, exist_ok=True)
    (OUTPUT / (MODE + ".json")).write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
    ue.log(f"GS_RUNTIME_RETURNS_{MODE.upper()}_OK saved_catalogs={len(pending)}")


if __name__ == "__main__":
    run()
