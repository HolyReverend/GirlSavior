"""Run once with -WriteMirrors53, then in a fresh commandlet without it."""
import json
import sys
from pathlib import Path

import unreal as ue

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import AuthorRuntimeExpeditionReturns as tables

assets = ue.EditorAssetLibrary
write = "-WriteMirrors53" in ue.SystemLibrary.get_command_line()
bases = ("Runtime.MagicMirrors", "Runtime.Transit.MagicMirrors")
added_ids = {base + suffix for base in bases for suffix in ("II", "III")}
snapshot = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "Mirrors53" / "OriginalRows.json"


def run():
    cards = {key: assets.load_asset(tables.CATALOG_ROOT + key) for key in tables.CARDS}
    baseline = {}
    for key, card in cards.items():
        assert card, key
        original = [row for row in card.variants if str(row.variant_id) not in added_ids]
        baseline[key] = [len(original), tables.row_digest(original), tables.row_digest(card.templates), card.revision]

    if snapshot.exists():
        assert baseline == json.loads(snapshot.read_text(encoding="utf-8")), "Existing catalog rows changed"
    else:
        assert write, "Run the write commandlet before readback"
        assert not any(str(row.variant_id) in added_ids for card in cards.values() for row in card.variants)

    pending = []
    for key, card in cards.items():
        rows = list(card.variants)
        original = [row for row in rows if str(row.variant_id) not in added_ids]
        expected = []
        for base in bases:
            source, = [row for row in original if str(row.variant_id) == base]
            assert source.tier == 1, (key, base)
            for tier, suffix in ((2, "II"), (3, "III")):
                variant = source.copy()
                variant.variant_id = base + suffix
                variant.tier = tier
                expected.append(variant)
        desired = original + expected
        if write and tables.row_digest(rows) != tables.row_digest(desired):
            card.modify()
            card.set_editor_property("variants", desired)
            pending.append(card)
        assert tables.row_digest(card.variants) == tables.row_digest(desired), key
        errors = list(card.get_assembly_validation_errors())
        assert not errors, (key, errors)
        ue.log(f"GS53_CATALOG {key} mirrors=I,II,III spur=3 transit=3 preserved_rows={len(original)}")

    if write and not snapshot.exists():
        snapshot.parent.mkdir(parents=True, exist_ok=True)
        snapshot.write_text(json.dumps(baseline, indent=2) + "\n", encoding="utf-8")
    for card in pending:
        assert assets.save_loaded_asset(card, False), card.get_path_name()
    ue.log(f"GS53_ASSETS_OK catalogs={len(cards)} saved={len(pending)}")


run()
