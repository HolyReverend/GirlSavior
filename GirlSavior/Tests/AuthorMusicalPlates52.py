"""Run with -WriteMusicalPlates52 once, then reopen without the flag to verify."""
import json
import sys
from pathlib import Path

import unreal as ue

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import AuthorRuntimeExpeditionReturns as tables

assets = ue.EditorAssetLibrary
root = "/Game/Data/DataAssets/Expeditions/Puzzles/DA_Puzzle_MusicalPlates_"
command = ue.SystemLibrary.get_command_line()
write = "-WriteMusicalPlates52" in command
inspect = "-InspectMusicalPlates52" in command
output = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "MusicalPlates52"
output.mkdir(parents=True, exist_ok=True)
snapshot = output / "OriginalRows.json"
symbol = ue.GirlSaviorMusicalPlateSymbol
sequence = [symbol.TRIANGLE, symbol.SQUARE, symbol.CIRCLE]
# Keep the former I and III layouts addressable for Continue.
pocket_ids = {2: "Runtime.Compact.MusicalPlatesII", 1: "Runtime.Compact.ChoirI", 3: "Runtime.Compact.ChoirIII"}


def definition():
    original = assets.load_asset(root + "I")
    if not assets.does_asset_exist(root + "II"):
        assert write
        middle = assets.duplicate_asset(root + "I", root + "II")
        middle.set_editor_property("tier", 2)
        middle.set_editor_property("sequence", sequence)
        middle.set_editor_property("first_phrase_length", 3)
        assert assets.save_loaded_asset(middle, False)
    middle = assets.load_asset(root + "II")
    assert middle.tier == 2 and list(middle.sequence) == sequence and middle.first_phrase_length == 3
    assert len(middle.note_sounds) == 4 and all(middle.note_sounds)
    assert len(set(note.get_path_name() for note in middle.note_sounds)) == 4
    assert list(middle.note_sounds) == list(original.note_sounds)
    for field in ("first_error_sound", "error_sound", "solve_sound"):
        assert getattr(middle, field) and getattr(middle, field) == getattr(original, field)
    for field, seconds in (("signal_seconds", .65), ("between_signals_seconds", .25), ("between_phrases_seconds", .5)):
        assert abs(getattr(middle, field) - seconds) < 1e-5
    return middle


def run():
    missions = tables.load_generated_missions()
    baseline = {}
    for key, (_, recipe) in missions.items():
        rows = [v for v in recipe.variants if str(v.variant_id) not in pocket_ids.values()]
        baseline[key] = [len(rows), tables.row_digest(rows), tables.row_digest(recipe.templates), recipe.revision]
        if inspect and key == "Rescue.Liora":
            for row in rows:
                if "MusicalPlates" in str(row.variant_id):
                    ue.log("GS52_LAYOUT " + row.export_text())
    if inspect:
        return
    if write:
        snapshot.write_text(json.dumps(baseline, indent=2), encoding="utf-8")
    elif snapshot.exists():
        saved = tables.mission_snapshot_keys(json.loads(snapshot.read_text(encoding="utf-8")))
        assert baseline == saved, "Existing catalog rows changed"
    middle = definition()
    pending = []
    for key, (owner, recipe) in missions.items():
        rows = list(recipe.variants)
        source, = [v for v in rows if str(v.variant_id) == "Runtime.Compact.MusicalPlatesI"]
        original_count = baseline[key][0]
        expected_rows = []
        for tier, variant_id in pocket_ids.items():
            expected = source.copy()
            expected.variant_id = variant_id
            expected.tier = tier
            expected.puzzle_definition = middle if tier == 2 else assets.load_asset(root + ("I" if tier == 1 else "III"))
            # The two-bank choir needs more room at the back. The niche follows the final symbol.
            layout = source.puzzle_anchors.copy()
            layout.keep_world_orientation = True
            layout.primary_action = ue.Transform(location=ue.Vector(0, 0, 90))
            layout.secondary_action = ue.Transform(location=ue.Vector(-225, -225, 90))
            display = (355, 340) if tier == 3 else (300, 300)
            cache = (-370, 340) if tier == 1 else (340, -370)
            layout.display = ue.Transform(location=ue.Vector(*display, 0), rotation=ue.Rotator(yaw=135))
            layout.cache = ue.Transform(location=ue.Vector(*cache, 0), rotation=ue.Rotator(yaw=-135))
            layout.plates = [ue.Transform(location=ue.Vector(x, y, 0), rotation=ue.Rotator(yaw=135)) for x, y in
                             ((235, 0), (0, -235), (-235, 0), (0, 235))]
            expected.puzzle_anchors = layout
            expected_rows.append(expected)
        assert tables.row_digest(rows[:original_count]) == baseline[key][1], key
        if write and tables.row_digest(rows[original_count:]) != tables.row_digest(expected_rows):
            owner.modify()
            recipe.modify()
            recipe.set_editor_property("variants", rows[:original_count] + expected_rows)
            pending.append(owner)
        assert tables.row_digest(list(recipe.variants)[original_count:]) == tables.row_digest(expected_rows), key
        assert tables.row_digest(list(recipe.variants)[:original_count]) == baseline[key][1], key
        errors = list(recipe.get_assembly_validation_errors())
        assert not errors, (key, errors)
        ue.log(f"GS52_CATALOG {key} choir_tiers=1,2,3 old_rows={original_count}")
    for owner in pending:
        assert assets.save_loaded_asset(owner, False)
    ue.log(f"GS52_ASSETS_OK catalogs={len(missions)} saved={len(pending)}")


run()
