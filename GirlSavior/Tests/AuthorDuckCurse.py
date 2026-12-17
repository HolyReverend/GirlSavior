"""GS_RETURN_MODE=Save adds DuckCurse rows. Verify checks the saved catalogs."""
import sys
from pathlib import Path
import unreal as ue

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import AuthorRuntimeExpeditionReturns as returns


def prepare(owner, catalog):
    variants = list(catalog.variants)
    original_count = len(variants)
    for suffix in ("I", "I.Trial"):
        source = next(row for row in variants if str(row.variant_id) == f"Runtime.BetrayingFloor.{suffix}")
        row = source.copy()
        row.variant_id = f"Runtime.DuckCurse.{suffix}"
        row.allowed_slot_roles = ["DuckCurse"]
        existing = next((v for v in variants if v.variant_id == row.variant_id), None)
        if existing:
            assert existing.export_text() == row.export_text(), row.variant_id
        else:
            assert returns.MODE == "Save", row.variant_id
            variants.append(row)
    if len(variants) == original_count:
        return False
    owner.modify()
    catalog.modify()
    catalog.set_editor_property("variants", variants)
    return True


assert returns.MODE in ("Save", "Verify"), returns.MODE
missions = returns.load_generated_missions()
assert len(missions) == 7
pending = [owner for owner, catalog in missions.values() if prepare(owner, catalog)]
for owner in pending:
    assert returns.ASSETS.save_loaded_asset(owner, False), owner.get_path_name()
ue.log(f"DUCK67_{returns.MODE}_OK missions={len(missions)} saved={len(pending)}")
