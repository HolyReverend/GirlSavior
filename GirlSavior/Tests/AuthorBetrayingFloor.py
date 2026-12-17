"""Append the five floor layouts without replacing legacy identities or reauthoring maps."""
import sys
from pathlib import Path
import unreal as ue

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import AuthorRuntimeExpeditionReturns as returns


def prepare(owner, catalog):
    variants = list(catalog.variants)
    original_count = len(variants)
    legacy = next(row for row in variants if str(row.variant_id) == "Runtime.BetrayingFloor")
    for tier, suffix, module in [(1, "I", "Straight"), (2, "II", "Turn"), (3, "III", "Straight")]:
        for trial in ([False, True] if tier < 3 else [False]):
            row = legacy.copy()
            row.variant_id = f"Runtime.BetrayingFloor.{suffix}" + (".Trial" if trial else "")
            row.tier = tier
            row.template_ids = ["Rescue.Room." + module]
            if tier == 3:
                encounter = next(item for item in variants if item.finite_encounter)
                row.type = ue.GirlSaviorExpeditionRoomContentType.ORDINARY
                row.set_editor_property("finite_encounter", True)
                row.wave_mode = encounter.wave_mode
                row.wave_profile = encounter.wave_profile
                row.required_known_threat_ids = ["Pursuer"]
                row.room_capacity = row.approach_capacity = 4
                row.usable_approaches = row.minimum_usable_approaches = 2
            existing = next((v for v in variants if v.variant_id == row.variant_id), None)
            if existing:
                assert existing.export_text() == row.export_text(), row.variant_id
            else:
                assert returns.MODE == "Save", row.variant_id
                variants.append(row)
    if len(variants) != original_count:
        owner.modify()
        catalog.modify()
        catalog.set_editor_property("variants", variants)
        return True
    return False


missions = returns.load_generated_missions()
pending = [owner for owner, catalog in missions.values() if prepare(owner, catalog)]
for owner in pending:
    assert returns.ASSETS.save_loaded_asset(owner, False), owner.get_path_name()
ue.log(f"FLOOR64_{returns.MODE}_OK missions={len(missions)} saved={len(pending)}")
