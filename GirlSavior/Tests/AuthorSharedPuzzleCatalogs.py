"""Use -WriteSharedPuzzleCatalogs to append Step 69 rows, then reopen without it to verify."""
import sys
from pathlib import Path

import unreal as ue

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import AuthorRuntimeExpeditionReturns as tables


HUNT = "Hunt.Stonebreaker"
MEDIUM_STRAIGHT = "Rescue.Room.MediumStraight"
BLOCKERS = ("CapriciousDoor", "RunawayKey")
SIDE_ROLES = {
    "SpurPuzzle": {"Rescue.Room.MediumEnd", "Rescue.Room.End"},
    "ThreeChests": {"Rescue.Room.End"},
    "MagicMirrors": {"Rescue.Room.End"},
    "MagicShootingGallery": {"Rescue.Room.End"},
}


def names(values):
    return {str(value) for value in values}


def prepare(mission_id, recipe, hunt_rows):
    rows = list(recipe.variants)
    original_digest = tables.row_digest(rows)
    templates = {str(row.template_id): row for row in recipe.templates}
    medium = templates[MEDIUM_STRAIGHT]
    assert medium.region_id == recipe.region_id, mission_id
    expected_ids = []
    added = []
    for family, source in zip(BLOCKERS, hunt_rows):
        assert source.tier == 1 and source.puzzle_role == ue.GirlSaviorExpeditionPuzzleRole.BLOCKING
        assert MEDIUM_STRAIGHT in names(source.template_ids), source.export_text()
        assert "Passage" in names(source.allowed_slot_roles), source.export_text()
        row = source.copy()
        if mission_id != HUNT:
            row.variant_id = f"{mission_id}.Runtime.Variant.{family}I"
            row.puzzle_id = f"{mission_id}.Runtime.{family}.I"
            row.puzzle_cache_id = f"{mission_id}.Runtime.{family}.Cache"
            row.template_ids = [MEDIUM_STRAIGHT]
            tables.append_missing(rows, "variant_id", row, added)
        expected_ids.append(str(row.variant_id))
    assert len(names(row.variant_id for row in rows)) == len(rows), mission_id

    terminals = {}
    for role, allowed_templates in SIDE_ROLES.items():
        candidates = [
            row for row in rows
            if role in names(row.allowed_slot_roles)
            and names(row.template_ids) & allowed_templates & templates.keys()
            and (role != "SpurPuzzle" or row.puzzle_role == ue.GirlSaviorExpeditionPuzzleRole.SIDE)
        ]
        expected_tiers = {1} if role == "ThreeChests" else {1, 2, 3}
        assert {row.tier for row in candidates} >= expected_tiers, (mission_id, role)
        terminals[role] = sorted(names(row.variant_id for row in candidates))

    profiles = {"table": recipe.table_settings}
    if mission_id.startswith("WeaponSearch."):
        profiles["replay"] = recipe.replay_settings
    for profile, settings in profiles.items():
        assert 1 <= settings.minimum_rooms < 30 <= settings.maximum_rooms <= 50, (mission_id, profile)

    ue.log(f"GS69_CATALOG {mission_id} region={recipe.region_id} profiles={list(profiles)} "
           f"gate_rows={expected_ids} terminal_rows={terminals} added={added}")
    return rows, original_digest, bool(added)


def run():
    write = "-WriteSharedPuzzleCatalogs" in ue.SystemLibrary.get_command_line().split()
    tables.MODE = "Save" if write else "Verify"
    missions = tables.load_generated_missions()
    hunt_variants = {str(row.variant_id): row for row in missions[HUNT][1].variants}
    hunt_rows = [hunt_variants[f"{HUNT}.Variant.{family}I"] for family in BLOCKERS]
    pending = []
    for mission_id, (owner, recipe) in missions.items():
        rows, original_digest, changed = prepare(mission_id, recipe, hunt_rows)
        if changed:
            original_count = len(recipe.variants)
            owner.modify()
            recipe.modify()
            recipe.set_editor_property("variants", rows)
            assert tables.row_digest(list(recipe.variants)[:original_count]) == original_digest, mission_id
            assert tables.row_digest(recipe.variants) == tables.row_digest(rows), mission_id
            pending.append(owner)
        errors = list(recipe.get_assembly_validation_errors())
        assert not errors, (mission_id, errors)
    for owner in pending:
        assert tables.ASSETS.save_loaded_asset(owner, False), owner.get_path_name()
    ue.log(f"GS69_CATALOGS_OK catalogs={len(missions)} saved={len(pending)} write={write}")


if __name__ == "__main__":
    run()
