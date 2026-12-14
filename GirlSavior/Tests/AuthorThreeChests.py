"""UE 5.9 Python commandlet. Supply -WriteThreeChests to author assets, omit for readback."""

import math
from pathlib import Path
import random
import struct
import wave


SAMPLE_RATE = 44100
WAVE_FOLDER = "/Game/Audio/Expeditions/Puzzles"
DATA_FOLDER = "/Game/Data/DataAssets/Expeditions/Puzzles"
DATA_NAME = "DA_ThreeChestsSounds"


def contact(age_seconds, attack_seconds, decay_seconds):
    if age_seconds <= 0.0:
        return 0.0
    return min(age_seconds / attack_seconds, 1.0) * math.exp(-age_seconds / decay_seconds)


def boot_slap(time_seconds, noise):
    # Soft leather hits first. The wooden chest answers with a low, hollow
    # knock and a small heel bounce, all within the same one-shot.
    leather = contact(time_seconds, 0.002, 0.019) * (0.50 * noise + 0.35 * math.sin(math.tau * 95 * time_seconds))
    wood_age = time_seconds - 0.004
    wood = contact(wood_age, 0.0015, 0.041) * (
        0.53 * math.sin(math.tau * 146 * wood_age)
        + 0.23 * math.sin(math.tau * 284 * wood_age)
        + 0.12 * math.sin(math.tau * 589 * wood_age)
    )
    heel_age = time_seconds - 0.058
    heel = 0.25 * contact(heel_age, 0.003, 0.024) * (
        math.sin(math.tau * 185 * heel_age) + 0.35 * noise
    )
    return leather + wood + heel


def mimic_squeak(time_seconds, noise):
    # A rising startled voice that falls away as the mimic loses its nerve.
    age = time_seconds - 0.012
    if age <= 0:
        return 0.0
    bend = 0.025
    phase = math.tau * (1360 * age - 720 * bend * (1 - math.exp(-age / bend)) - 1430 * age**2)
    phase += 0.42 * math.sin(math.tau * 24 * age)
    voice = math.sin(phase) + 0.24 * math.sin(2 * phase + 0.4) + 0.09 * math.sin(3 * phase)
    flutter = 0.85 + 0.15 * math.cos(math.tau * 19 * age)
    throat = contact(time_seconds, 0.006, 0.015) * 0.17 * noise
    return throat + 0.64 * contact(age, 0.014, 0.085) * flutter * (voice + 0.12 * noise)


def brass_click(time_seconds, noise):
    # Small dry spring motion before the catch seats. The short metallic
    # partials keep it distinct from the wood impact without a long ring.
    spring = contact(time_seconds, 0.0007, 0.0045) * (
        0.48 * noise + 0.34 * math.sin(math.tau * 1075 * time_seconds)
    )
    catch_age = time_seconds - 0.013
    catch = contact(catch_age, 0.0009, 0.012) * (
        0.53 * math.sin(math.tau * 1950 * catch_age)
        + 0.20 * math.sin(math.tau * 3271 * catch_age)
        + 0.10 * math.sin(math.tau * 4321 * catch_age)
        + 0.32 * noise
    )
    return spring + catch


CUES = (
    ("slap", 0.252, 0.56, 5101, boot_slap),
    ("squeak", 0.310, 0.45, 5102, mimic_squeak),
    ("click", 0.106, 0.46, 5103, brass_click),
)


def write_wave(source, duration_seconds, peak_level, seed, synthesize):
    random_source = random.Random(seed)
    sample_count = round(duration_seconds * SAMPLE_RATE)
    last_sample_seconds = (sample_count - 1) / SAMPLE_RATE
    bass = treble = 0.0
    samples = []
    for frame in range(sample_count):
        time_seconds = frame / SAMPLE_RATE
        noise = random_source.uniform(-1.0, 1.0)
        bass += 0.07 * (noise - bass)
        treble += 0.65 * (noise - treble)
        tail = min(1.0, (last_sample_seconds - time_seconds) / 0.025)
        samples.append(synthesize(time_seconds, treble - bass) * tail**2)
    peak = max(map(abs, samples))
    assert math.isfinite(peak) and peak > 0.0, source
    pcm = bytearray()
    for sample in samples:
        pcm.extend(struct.pack("<h", round(sample * (32767 * peak_level / peak))))
    with wave.open(str(source), "wb") as stream:
        stream.setparams((1, 2, SAMPLE_RATE, 0, "NONE", "not compressed"))
        stream.writeframes(pcm)


def load_wave(ue, assets, tools, source_root, write, cue):
    field, duration_seconds, peak_level, seed, synthesize = cue
    name = f"SW_ThreeChests_{field.capitalize()}"
    path = f"{WAVE_FOLDER}/{name}"
    if not assets.does_asset_exist(path):
        assert write, f"Missing {path}. Run with -WriteThreeChests first."
        source_root.mkdir(parents=True, exist_ok=True)
        source = source_root / f"{name}.wav"
        write_wave(source, duration_seconds, peak_level, seed, synthesize)
        task = ue.AssetImportTask()
        for key, value in dict(
            filename=str(source), destination_path=WAVE_FOLDER, destination_name=name,
            automated=True, save=True,
        ).items():
            task.set_editor_property(key, value)
        tools.import_asset_tasks([task])
    sound = assets.load_asset(path)
    assert isinstance(sound, ue.SoundWave), path
    assert sound.get_editor_property("num_channels") == 1, path
    assert not sound.get_editor_property("looping"), path
    assert abs(sound.get_editor_property("duration") - duration_seconds) < 0.002, path
    return sound


def main():
    import unreal as ue

    write = "-writethreechests" in ue.SystemLibrary.get_command_line().lower().split()
    assets = ue.EditorAssetLibrary
    tools = ue.AssetToolsHelpers.get_asset_tools()
    source_root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "ThreeChests51" / "Audio"
    sounds = {cue[0]: load_wave(ue, assets, tools, source_root, write, cue) for cue in CUES}

    native_type = ue.GirlSaviorThreeChestsSounds
    data_path = f"{DATA_FOLDER}/{DATA_NAME}"
    if assets.does_asset_exist(data_path):
        definition = assets.load_asset(data_path)
    else:
        assert write, f"Missing {data_path}. Run with -WriteThreeChests first."
        factory = ue.DataAssetFactory()
        factory.set_editor_property("data_asset_class", native_type.static_class())
        definition = tools.create_asset(DATA_NAME, DATA_FOLDER, ue.DataAsset, factory)
        assert isinstance(definition, native_type), data_path
        for field, sound in sounds.items():
            definition.set_editor_property(field, sound)
        assert assets.save_loaded_asset(definition), data_path

    assert isinstance(definition, native_type), data_path
    for field, sound in sounds.items():
        assert definition.get_editor_property(field) == sound, f"{data_path}.{field}"
    ue.log(f"THREE_CHESTS_AUDIO_PASS write={write} data={data_path} waves=3")


if __name__ == "__main__":
    main()
