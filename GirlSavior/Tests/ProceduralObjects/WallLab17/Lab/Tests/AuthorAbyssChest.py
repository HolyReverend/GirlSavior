"""Run in the UE 5.9 Python commandlet. GS_CHEST_MODE = Material, Styles or Verify (default)."""
import os
from pathlib import Path
import sys
import unreal as ue

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import AbyssSurfaceRelief as relief

ASSETS = ue.EditorAssetLibrary
GRAPH = ue.MaterialEditingLibrary
PROPS = ue.MaterialProperty
ROOT = "/Game/Art/Materials/Expeditions/Loot"
MODE = os.environ.get("GS_CHEST_MODE", "Verify")
SOURCE = Path(__file__).with_name("AbyssChest.ush").read_text(encoding="utf-8")
TINTS = {"TimberTint": (.079, .032, .027), "BronzeTint": (.255, .124, .053),
         "IronTint": (.052, .043, .057), "PaintTint": (.43, .202, .065)}
CONTROLS = {"Wear": 1., "Dust": .93, "Tooling": .92}


def asset(name, cls, factory):
    path = ROOT + "/" + name
    if ASSETS.does_asset_exist(path):
        result = ASSETS.load_asset(path)
    else:
        assert MODE == "Material"
        result = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, ROOT, cls, factory())
    assert isinstance(result, cls)
    return result


def inputs_of(parent, node):
    return dict(zip(GRAPH.get_material_expression_input_names(node),
                    GRAPH.get_inputs_for_material_expression(parent, node), strict=True))


def build(parent):
    parent.modify()
    surface = GRAPH.get_material_property_input_node(parent, PROPS.MP_BASE_COLOR)
    if surface:
        surface.modify()
        surface.set_editor_property("code", SOURCE)
        for name, expr in inputs_of(parent, surface).items():
            if name in TINTS or name in CONTROLS:
                expr.modify()
                expr.set_editor_property("default_value", ue.LinearColor(*TINTS[name], 1)
                                         if name in TINTS else CONTROLS[name])
    else:
        def node(cls, y, **settings):
            result = GRAPH.create_material_expression(parent, cls, -1200, y)
            assert result
            for key, value in settings.items():
                result.set_editor_property(key, value)
            return result

        vertex = node(ue.MaterialExpressionVertexColor, -100)
        sources = {"FaceCm": (node(ue.MaterialExpressionTextureCoordinate, -460), ""),
                   "LidCm": (node(ue.MaterialExpressionTextureCoordinate, -280, coordinate_index=1), ""),
                   "Masks": (vertex, ""), "Shade": (vertex, "A")}
        for i, (name, rgb) in enumerate(TINTS.items()):
            sources[name] = (node(ue.MaterialExpressionVectorParameter, 120+220*i, parameter_name=name,
                                  default_value=ue.LinearColor(*rgb, 1), group="01 Palette"), "")
        for i, (name, value) in enumerate(CONTROLS.items()):
            sources[name] = (node(ue.MaterialExpressionScalarParameter, 1050+170*i, parameter_name=name,
                                  default_value=value, slider_min=0, slider_max=2, group="02 Finish"), "")
        for index, name in enumerate(("Seed", "Style")):
            sources[name] = (node(ue.MaterialExpressionScalarParameter, 1600+175*index,
                                  parameter_name=name, default_value=0, use_custom_primitive_data=True,
                                  primitive_data_index=index), "")
        types = ue.CustomMaterialOutputType
        inputs, outputs = [], []
        for name in sources:
            pin = ue.CustomInput()
            pin.set_editor_property("input_name", name)
            inputs.append(pin)
        for name in ("ChestRoughness", "ChestMetallic"):
            pin = ue.CustomOutput()
            pin.set_editor_property("output_name", name)
            pin.set_editor_property("output_type", types.CMOT_FLOAT1)
            outputs.append(pin)
        surface = GRAPH.create_material_expression(parent, ue.MaterialExpressionCustom, -540, 0)
        surface.set_editor_property("inputs", inputs)
        surface.set_editor_property("additional_outputs", outputs)
        surface.set_editor_property("output_type", types.CMOT_FLOAT3)
        surface.set_editor_property("code", SOURCE)
        for name, (source, output) in sources.items():
            assert GRAPH.connect_material_expressions(source, output, surface, name), name
        assert GRAPH.connect_material_property(surface, "return", PROPS.MP_BASE_COLOR)
        assert GRAPH.connect_material_property(surface, "ChestRoughness", PROPS.MP_ROUGHNESS)
        assert GRAPH.connect_material_property(surface, "ChestMetallic", PROPS.MP_METALLIC)
    if not GRAPH.get_material_property_input_node(parent, PROPS.MP_SPECULAR):
        sheen = GRAPH.create_material_expression(parent, ue.MaterialExpressionConstant, -350, 430)
        sheen.set_editor_property("r", .14)
        assert GRAPH.connect_material_property(sheen, "", PROPS.MP_SPECULAR)
    relief.install(parent, surface)
    GRAPH.recompile_material(parent)
    assert ASSETS.save_loaded_asset(parent, False)


parent = asset("M_AbyssChest", ue.Material, ue.MaterialFactoryNew)
if MODE == "Material":
    build(parent)
instance = asset("MI_AbyssChest", ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew)
if MODE == "Material" and not instance.get_editor_property("parent"):
    GRAPH.set_material_instance_parent(instance, parent)
    GRAPH.update_material_instance(instance)
    assert ASSETS.save_loaded_asset(instance, False)
assert instance.get_editor_property("parent") == parent
assert parent.get_editor_property("blend_mode") == ue.BlendMode.BLEND_OPAQUE
assert parent.get_editor_property("shading_model") == ue.MaterialShadingModel.MSM_DEFAULT_LIT
assert abs(GRAPH.get_material_property_input_node(parent, PROPS.MP_SPECULAR).get_editor_property("r") - .14) < .001
surface = GRAPH.get_material_property_input_node(parent, PROPS.MP_BASE_COLOR)
assert surface.get_editor_property("code").strip() == SOURCE.strip()
relief.verify(parent, surface)
for prop, output in [(PROPS.MP_BASE_COLOR, "return"), (PROPS.MP_ROUGHNESS, "ChestRoughness"),
                     (PROPS.MP_METALLIC, "ChestMetallic")]:
    assert GRAPH.get_material_property_input_node(parent, prop) == surface
    actual = GRAPH.get_material_property_input_node_output_name(parent, prop)
    assert actual == output, (actual, output)
inputs = inputs_of(parent, surface)
pins = dict(zip(GRAPH.get_material_expression_input_names(surface),
                GRAPH.get_input_node_output_names_for_material_expression(surface), strict=True))
assert isinstance(inputs["Masks"], ue.MaterialExpressionVertexColor) and inputs["Masks"] == inputs["Shade"]
assert pins["Masks"] == "RGB" and pins["Shade"] == "A", pins
assert inputs["FaceCm"].get_editor_property("coordinate_index") == 0
for name, rgb in TINTS.items():
    c = inputs[name].get_editor_property("default_value")
    assert all(abs(a-b) < .0001 for a, b in zip((c.r, c.g, c.b), rgb)), name
for name, value in CONTROLS.items():
    assert abs(inputs[name].get_editor_property("default_value") - value) < .0001
for index, name in enumerate(("Seed", "Style")):
    assert inputs[name].get_editor_property("use_custom_primitive_data")
    assert inputs[name].get_editor_property("primitive_data_index") == index
assert inputs["LidCm"].get_editor_property("coordinate_index") == 1
ue.log("Chest46 verified procedural finish, palette, masks, UVs and instance")

if MODE in ("Styles", "Verify"):
    families = {
        "SUPPLY": ("ResourceGatheringEarly", "HuntStonebreakerSupply", "Construction", "RescueRiskBranch"),
        "EXPEDITION": ("ResourceGatheringShared", "ResourceGatheringFinal"),
        "FINAL": ("Final", "HuntStonebreakerFinal", "SupplyVaultTraining"),
        "PUZZLE": ("CapriciousDoor", "MusicalPlates"),
    }
    for style, names in families.items():
        folder = "Puzzles" if style == "PUZZLE" else "Loot"
        for name in names:
            path = f"/Game/Data/DataAssets/Expeditions/{folder}/DA_LootCache_{name}"
            definition = ASSETS.load_asset(path)
            assert definition, path
            value = getattr(ue.GirlSaviorChestStyle, style)
            if MODE == "Styles" and definition.get_editor_property("chest_style") != value:
                definition.set_editor_property("chest_style", value)
                assert ASSETS.save_loaded_asset(definition, False)
            assert definition.get_editor_property("chest_style") == value, path
            ue.log(f"Chest46 {name} {style} awards={definition.get_editor_property('fixed_awards')}"
                   f" extra={definition.get_editor_property('supplemental_awards')}"
                   f" pool={definition.get_editor_property('random_material_pool')}")
    bp = ASSETS.load_asset("/Game/Blueprints/Expeditions/Loot/BP_ExpeditionLootCache")
    assert ue.get_default_object(bp.generated_class()).get_editor_property("chest_material") == instance
    ue.log("Chest46 verified eleven definitions and Blueprint material")
