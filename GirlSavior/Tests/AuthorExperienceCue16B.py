"""Author and verify the hero level-up material and sound used by the combat presenter."""

import math
import os
from pathlib import Path
import struct
import wave

import unreal


ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
MATERIALS = unreal.MaterialEditingLibrary
PRESENTER = "/Game/Blueprints/Combat/BP_CombatFeedbackPresenter"
MATERIAL_DIR = "/Game/Art/Materials/Combat"
MATERIAL_NAME = "M_HeroLevelUpSweep"
AUDIO_DIR = "/Game/Audio/Combat"
AUDIO_NAME = "SW_HeroLevelUp"


def build_material(existing=None):
    material = existing or TOOLS.create_asset(MATERIAL_NAME, MATERIAL_DIR, unreal.Material, unreal.MaterialFactoryNew())
    assert material
    if existing:
        MATERIALS.delete_all_material_expressions(material)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    MATERIALS.set_material_usage(material, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)

    def expression(kind, x, y, **properties):
        node = MATERIALS.create_material_expression(material, kind, x, y)
        assert node
        for key, value in properties.items():
            node.set_editor_property(key, value)
        return node

    normal = expression(unreal.MaterialExpressionVertexNormalWS, -850, -320)
    separation = expression(unreal.MaterialExpressionScalarParameter, -850, -220,
                            parameter_name="SurfaceSeparationCm", default_value=1.5)
    lift = expression(unreal.MaterialExpressionMultiply, -600, -280)
    assert MATERIALS.connect_material_expressions(normal, "", lift, "A")
    assert MATERIALS.connect_material_expressions(separation, "", lift, "B")
    assert MATERIALS.connect_material_property(lift, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)

    position = expression(unreal.MaterialExpressionWorldPosition, -850, 100)
    center = expression(unreal.MaterialExpressionObjectPositionWS, -850, 260)
    offset = expression(unreal.MaterialExpressionSubtract, -620, 135)
    height = expression(unreal.MaterialExpressionComponentMask, -450, 160, r=False, g=False, b=True, a=False)
    radius = expression(unreal.MaterialExpressionObjectRadius, -450, 270)
    progress = expression(unreal.MaterialExpressionScalarParameter, -450, 385,
                          parameter_name="SweepProgress", default_value=0.0)
    tint = expression(unreal.MaterialExpressionConstant3Vector, -200, -55,
                      constant=unreal.LinearColor(1.65, 0.79, 0.18, 1.0))
    inputs = []
    for name in ("Height", "Radius", "Progress"):
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        inputs.append(pin)
    band = expression(unreal.MaterialExpressionCustom, -180, 130, inputs=inputs,
                      description="Ascending band and eased fade",
                      code="float h = 0.5 + 0.5 * Height / max(Radius, 1.0);\n"
                           "float center = lerp(-0.02, 1.02, Progress);\n"
                           "float band = 1.0 - smoothstep(0.068, 0.22, abs(h - center));\n"
                           "return 0.90 * band * smoothstep(0.0, 0.10, Progress)"
                           " * (1.0 - smoothstep(0.78, 1.0, Progress));")
    for source, target, name in ((position, offset, "A"), (center, offset, "B"), (offset, height, "Input"),
                                 (height, band, "Height"), (radius, band, "Radius"), (progress, band, "Progress")):
        assert MATERIALS.connect_material_expressions(source, "", target, name), name
    assert MATERIALS.connect_material_property(tint, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert MATERIALS.connect_material_property(band, "", unreal.MaterialProperty.MP_OPACITY)
    MATERIALS.recompile_material(material)
    assert ASSETS.save_loaded_asset(material)
    return material


def build_sound():
    folder = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))
    source = folder / "HeroWeaponProgression" / "16B" / f"{AUDIO_NAME}.wav"
    source.parent.mkdir(parents=True, exist_ok=True)
    samples = bytearray()
    rate = 44100
    duration = 0.36
    for index in range(round(duration * rate)):
        time = index / rate
        chord = 0.0
        for frequency, onset in ((392.0, 0.0), (493.88, 0.018), (587.33, 0.035)):
            note_time = max(0.0, time - onset)
            attack = min(1.0, note_time / 0.014)
            fade = max(0.0, min(1.0, (duration - time) / 0.09))
            tone = math.sin(math.tau * frequency * note_time)
            overtone = 0.13 * math.sin(math.tau * 2 * frequency * note_time)
            chord += attack * fade * math.exp(-note_time * 7.0) * (tone + overtone)
        samples.extend(struct.pack("<h", round(2700 * chord)))
    with wave.open(str(source), "wb") as stream:
        stream.setparams((1, 2, rate, 0, "NONE", "not compressed"))
        stream.writeframes(samples)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", str(source))
    task.set_editor_property("destination_path", AUDIO_DIR)
    task.set_editor_property("destination_name", AUDIO_NAME)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    TOOLS.import_asset_tasks([task])
    sound = ASSETS.load_asset(f"{AUDIO_DIR}/{AUDIO_NAME}")
    assert sound
    sound.set_editor_property("priority", 0.65)
    assert ASSETS.save_loaded_asset(sound)
    return sound


def asset(folder, name):
    path = f"{folder}/{name}"
    return ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else None


blueprint = ASSETS.load_asset(PRESENTER)
defaults = unreal.get_default_object(ASSETS.load_blueprint_class(PRESENTER))
overlay = asset(MATERIAL_DIR, MATERIAL_NAME)
sound = asset(AUDIO_DIR, AUDIO_NAME)
if os.environ.get("GIRLSAVIOR_16B_READBACK_ONLY") != "1":
    if not overlay or overlay.get_editor_property("blend_mode") != unreal.BlendMode.BLEND_TRANSLUCENT:
        overlay = build_material(overlay)
    sound = sound or build_sound()
    defaults.set_editor_property("hero_level_up_overlay", overlay)
    defaults.set_editor_property("hero_level_up_sound", sound)
    assert ASSETS.save_loaded_asset(blueprint)
assert overlay and sound
assert defaults.get_editor_property("hero_level_up_overlay") == overlay
assert defaults.get_editor_property("hero_level_up_sound") == sound
assert sound.get_editor_property("duration") > 0.30
assert overlay.get_editor_property("blend_mode") == unreal.BlendMode.BLEND_TRANSLUCENT
unreal.log("GIRLSAVIOR_16B_CUE_ASSETS_VERIFIED")
