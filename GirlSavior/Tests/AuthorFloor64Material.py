"""Run UE Python with -WriteFloor64Material to create the floor-only lit finish and instance."""
from pathlib import Path
import unreal as ue

assets = ue.EditorAssetLibrary
graph = ue.MaterialEditingLibrary
props = ue.MaterialProperty
folder = "/Game/Art/Materials/Expeditions/Puzzles"
write = "-WriteFloor64Material" in ue.SystemLibrary.get_command_line()
source = Path(__file__).with_name("AbyssPuzzleSurface.ush").read_text(encoding="utf-8")
assert "float3 base = lerp" in source
code = source.split("float3 base = lerp", 1)[0] + """
// Alpha .05 masonry, .16 slab, .24 recess, .36 leather, .60 trim, 1 signal.
float scale = Kind < .1 ? Paving : Kind < .2 ? Slab : Kind < .29 ? Recess :
              Kind < .49 ? Leather : Trim;
float3 earth = lerp(float3(1,1,1), float3(.56,.48,.43), dirt*.61);
PuzzleRoughness = clamp(.94-.16*metal-.08*rub+.04*dirt,.72,1);
PuzzleMetallic = metal*.12;
PuzzleGlow = Palette * inlay * InlayBrightness;
return Palette * earth * tone * saturate(scale) * (1-inlay);
"""
defaults = {"Paving": .24, "Slab": .017, "Recess": .044, "Leather": .009,
            "Trim": .042, "InlayBrightness": 1.6}
outputs = {"return": props.MP_BASE_COLOR, "PuzzleRoughness": props.MP_ROUGHNESS,
           "PuzzleMetallic": props.MP_METALLIC, "PuzzleGlow": props.MP_EMISSIVE_COLOR}
def get_asset(name, cls, factory):
    path = f"{folder}/{name}"
    if assets.does_asset_exist(path):
        result = assets.load_asset(path)
    else:
        assert write, path
        result = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, cls, factory())
    assert isinstance(result, cls), path
    return result

material = get_asset("M_BetrayingFloor", ue.Material, ue.MaterialFactoryNew)
def node(cls, x, y, **settings):
    expr = graph.create_material_expression(material, cls, x, y)
    for key, value in settings.items():
        expr.set_editor_property(key, value)
    return expr

if write:
    material.modify()
    graph.delete_all_material_expressions(material)
    vertex = node(ue.MaterialExpressionVertexColor, -850, 150)
    sources = {
        "FaceCm": (node(ue.MaterialExpressionTextureCoordinate, -850, 0), ""),
        "Palette": (vertex, "RGB"), "Kind": (vertex, "A"),
        "Seed": (node(ue.MaterialExpressionScalarParameter, -850, 350, parameter_name="FinishSeed",
                      use_custom_primitive_data=True, primitive_data_index=0), ""),
    }
    for i, (name, value) in enumerate(defaults.items()):
        sources[name] = (node(ue.MaterialExpressionScalarParameter, -850, 550+170*i,
                              parameter_name=name, default_value=value, group="Floor"), "")
    pins = []
    for label in sources:
        pin = ue.CustomInput()
        pin.set_editor_property("input_name", label)
        pins.append(pin)
    surface = node(ue.MaterialExpressionCustom, -440, 0, inputs=pins,
                   output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3, code=code)
    extra = []
    for label in list(outputs)[1:]:
        pin = ue.CustomOutput()
        pin.set_editor_property("output_name", label)
        pin.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT3
                                if label == "PuzzleGlow" else ue.CustomMaterialOutputType.CMOT_FLOAT1)
        extra.append(pin)
    surface.set_editor_property("additional_outputs", extra)
    for label, (source_node, output) in sources.items():
        assert graph.connect_material_expressions(source_node, output, surface, label), label
    for label, prop in outputs.items():
        assert graph.connect_material_property(surface, label, prop), label
    spec = node(ue.MaterialExpressionConstant, -430, 600, r=0.)
    assert graph.connect_material_property(spec, "", props.MP_SPECULAR)
    graph.recompile_material(material)
    assert assets.save_loaded_asset(material, False)

instance = get_asset("MI_BetrayingFloor", ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew)
if write and not instance.get_editor_property("parent"):
    graph.set_material_instance_parent(instance, material)
    assert assets.save_loaded_asset(instance, False)
assert instance.get_editor_property("parent") == material
surface = graph.get_material_property_input_node(material, props.MP_BASE_COLOR)
assert surface.get_editor_property("code").strip() == code.strip()
for label, prop in outputs.items():
    assert graph.get_material_property_input_node(material, prop) == surface
    assert graph.get_material_property_input_node_output_name(material, prop) == label
assert graph.get_material_property_input_node(material, props.MP_SPECULAR).get_editor_property("r") == 0.
names = graph.get_material_expression_input_names(surface)
nodes = dict(zip(names, graph.get_inputs_for_material_expression(material, surface), strict=True))
pins = dict(zip(names, graph.get_input_node_output_names_for_material_expression(surface), strict=True))
assert nodes["Seed"].get_editor_property("use_custom_primitive_data")
assert nodes["Seed"].get_editor_property("primitive_data_index") == 0
assert nodes["FaceCm"].get_editor_property("coordinate_index") == 0
assert nodes["Palette"] == nodes["Kind"] and pins["Palette"] == "RGB" and pins["Kind"] == "A"
for name, value in defaults.items():
    assert abs(nodes[name].get_editor_property("default_value") - value) < 1.e-5
ue.log("GS64_FLOOR_MATERIAL_VERIFIED")
