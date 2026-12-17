"""UE 5.9 Python commandlet. Supply -WriteRunawayKey to create the Hunt variant, omit for readback."""
import math
from pathlib import Path
import random
import struct
import sys
import wave

import unreal as ue

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import AuthorRuntimeExpeditionReturns as tables

WRITE = "-WriteRunawayKey" in ue.SystemLibrary.get_command_line()
DATA = "/Game/Data/DataAssets/Expeditions"
ASSETS = ue.EditorAssetLibrary
TOOLS = ue.AssetToolsHelpers.get_asset_tools()
KEY_ID = "Hunt.Stonebreaker.Variant.RunawayKeyI"


def cue(name, sob):
    folder = "/Game/Audio/Expeditions/Puzzles"
    path = f"{folder}/{name}"
    if not ASSETS.does_asset_exist(path):
        assert WRITE, path
        root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "RunawayKey49"
        root.mkdir(parents=True, exist_ok=True)
        source = root / f"{name}.wav"
        # Short double intake at rest and a longer descending breath at the lock.
        rng = random.Random(4901 if sob else 4902)
        samples = bytearray()
        rate = 44100
        phase = low = high = 0.
        duration = .46 if sob else .73
        for i in range(round(rate * duration)):
            t = i / rate
            x = t / duration
            noise = rng.uniform(-1, 1)
            low += .027 * (noise - low)
            high += .24 * (noise - high)
            if sob:
                amp = sum(a * math.exp(-((t - onset) / width)**2)
                          for onset, width, a in ((.078, .041, .72), (.235, .084, 1.)))
                pitch = 410 + 123 * math.sin(35 * t) - 200 * t
            else:
                amp = min(1., x * 12) * (1 - x)**1.5
                pitch = 309 - 131 * x + 23 * math.sin(7 * x)
            phase += math.tau * pitch / rate
            timbre = math.sin(phase) + .28 * math.sin(2 * phase + .6) + .09 * math.sin(3 * phase)
            value = amp * ((.37 if sob else .25) * timbre + (.41 if sob else .85) * (high - low))
            samples.extend(struct.pack("<h", round(23000 * max(-1, min(1, value)))))
        with wave.open(str(source), "wb") as stream:
            stream.setparams((1, 2, rate, 0, "NONE", "not compressed"))
            stream.writeframes(samples)
        task = ue.AssetImportTask()
        for key, value in dict(filename=str(source), destination_path=folder, destination_name=name,
                               automated=True, save=True).items():
            task.set_editor_property(key, value)
        TOOLS.import_asset_tasks([task])
    result = ASSETS.load_asset(path)
    assert result and isinstance(result, ue.SoundWave), path
    return result


rest = cue("SW_RunawayKey_Sob", True)
release = cue("SW_RunawayKey_Sigh", False)
folder = DATA + "/Puzzles"
cache_path = folder + "/DA_LootCache_RunawayKey"
if not ASSETS.does_asset_exist(cache_path):
    assert WRITE
    cache = ASSETS.duplicate_asset(folder + "/DA_LootCache_CapriciousDoor", cache_path)
    cache.set_editor_property("display_name", ue.Text("Сундук сбежавшего ключа"))
    assert ASSETS.save_loaded_asset(cache)
cache = ASSETS.load_asset(cache_path)
assert str(cache.get_editor_property("display_name")) == "Сундук сбежавшего ключа"
assert cache.get_editor_property("chest_style") == ue.GirlSaviorChestStyle.PUZZLE
name = "DA_Puzzle_RunawayKey_I"
if not ASSETS.does_asset_exist(f"{folder}/{name}"):
    assert WRITE
    factory = ue.DataAssetFactory()
    factory.set_editor_property("data_asset_class", ue.GirlSaviorExpeditionPuzzleDefinition.static_class())
    definition = TOOLS.create_asset(name, folder, ue.DataAsset, factory)
    for field, value in dict(runaway_key=True, rest_sound=rest, solve_sound=release).items():
        definition.set_editor_property(field, value)
    assert ASSETS.save_loaded_asset(definition)
definition = ASSETS.load_asset(f"{folder}/{name}")
assert definition.get_editor_property("runaway_key")
assert definition.get_editor_property("rest_sound") == rest and definition.get_editor_property("solve_sound") == release
owner, catalog = tables.load_generated_missions()["Hunt.Stonebreaker"]
variants = list(catalog.variants)
prior = [v.export_text() for v in variants]
if not any(str(v.variant_id) == KEY_ID for v in variants):
    assert WRITE
    row = next(v for v in variants if str(v.variant_id) == "Hunt.Stonebreaker.Variant.CapriciousDoorI").copy()
    row.variant_id = KEY_ID
    row.family_id = "RunawayKey"
    row.puzzle_id = "Hunt.Stonebreaker.RunawayKey.I"
    row.puzzle_cache_id = "Hunt.Stonebreaker.RunawayKey.Cache"
    row.puzzle_definition = definition
    row.template_ids = ["Rescue.Room.MediumStraight"]
    anchors = row.puzzle_anchors.copy()
    anchors.primary_action = ue.Transform(location=ue.Vector(740, 255, 90))
    anchors.secondary_action = ue.Transform(location=ue.Vector(525, 335, 90))
    row.puzzle_anchors = anchors
    variants.append(row)
    owner.modify()
    catalog.modify()
    catalog.set_editor_property("variants", variants)
    assert [v.export_text() for v in catalog.variants][:len(prior)] == prior
    errors = list(catalog.get_assembly_validation_errors())
    assert not errors, errors
    assert ASSETS.save_loaded_asset(owner, False), owner.get_path_name()
key, = [v for v in catalog.variants if str(v.variant_id) == KEY_ID]
assert key.puzzle_definition == definition and str(key.family_id) == "RunawayKey"
assert list(key.allowed_yaw_quarter_turns) == [0] and str(key.template_ids[0]) == "Rescue.Room.MediumStraight"
errors = list(catalog.get_assembly_validation_errors())
assert not errors, errors
ue.log(f"RUNAWAY_KEY_DATA_PASS {catalog.get_name()} rows={len(catalog.variants)} write={WRITE} {key.export_text()}")
