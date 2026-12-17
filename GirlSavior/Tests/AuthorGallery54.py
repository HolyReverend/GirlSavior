"""Run once with -WriteGallery54, then in a fresh commandlet without it."""
import json
import sys
from pathlib import Path

import unreal as ue

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import AuthorRuntimeExpeditionReturns as tables

assets = ue.EditorAssetLibrary
write = "-WriteGallery54" in ue.SystemLibrary.get_command_line()
mirror_bases = ("Runtime.MagicMirrors", "Runtime.Transit.MagicMirrors")
mirror_role = "MagicMirrors"
gallery_role = "MagicShootingGallery"
tiers = ((1, ""), (2, "II"), (3, "III"))
added_ids = {base.replace(mirror_role, gallery_role) + suffix for base in mirror_bases for _, suffix in tiers}
snapshot = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "Gallery54" / "OriginalRows.json"


def run():
    missions = tables.load_generated_missions()
    baseline = {}
    for key, (_, recipe) in missions.items():
        original = [row for row in recipe.variants if str(row.variant_id) not in added_ids]
        baseline[key] = [len(original), tables.row_digest(original), tables.row_digest(recipe.templates), recipe.revision]

    if snapshot.exists():
        saved = tables.mission_snapshot_keys(json.loads(snapshot.read_text(encoding="utf-8")))
        assert baseline == saved, "Existing catalog rows changed"
    else:
        assert write, "Run the write commandlet before readback"
        assert not any(str(row.variant_id) in added_ids for _, recipe in missions.values() for row in recipe.variants)

    pending = []
    for key, (owner, recipe) in missions.items():
        rows = list(recipe.variants)
        original = [row for row in rows if str(row.variant_id) not in added_ids]
        expected = []
        for base in mirror_bases:
            for tier, suffix in tiers:
                source, = [row for row in original if str(row.variant_id) == base + suffix]
                assert source.tier == tier and [str(role) for role in source.allowed_slot_roles] == [mirror_role], (key, base, tier)
                variant = source.copy()
                variant.variant_id = base.replace(mirror_role, gallery_role) + suffix
                variant.allowed_slot_roles = [gallery_role]
                expected.append(variant)
        desired = original + expected
        if write and tables.row_digest(rows) != tables.row_digest(desired):
            owner.modify()
            recipe.modify()
            recipe.set_editor_property("variants", desired)
            pending.append(owner)
        assert tables.row_digest(recipe.variants) == tables.row_digest(desired), key
        errors = list(recipe.get_assembly_validation_errors())
        assert not errors, (key, errors)
        ue.log(f"GS54_CATALOG {key} gallery=I,II,III spur=3 transit=3 preserved_rows={len(original)}")

    if write and not snapshot.exists():
        snapshot.parent.mkdir(parents=True, exist_ok=True)
        snapshot.write_text(json.dumps(baseline, indent=2) + "\n", encoding="utf-8")
    for owner in pending:
        assert assets.save_loaded_asset(owner, False), owner.get_path_name()
    ue.log(f"GS54_ASSETS_OK catalogs={len(missions)} saved={len(pending)}")


run()
