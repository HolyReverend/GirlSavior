"""UE 5.9 commandlet. Supply -WriteFootprint to create or refresh the footprint material."""
from pathlib import Path
import unreal as ue

graph = ue.MaterialEditingLibrary
assets = ue.EditorAssetLibrary
props = ue.MaterialProperty
folder = "/Game/Art/Materials/Expeditions/Puzzles"
name = "M_CapriciousFootprint"
path = f"{folder}/{name}"
code = Path(__file__).with_name("CapriciousFootprint.ush").read_text(encoding="utf-8")
write = "-WriteFootprint" in ue.SystemLibrary.get_command_line()
mat = assets.load_asset(path) if assets.does_asset_exist(path) else None
if not mat and write:
    mat = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
assert isinstance(mat, ue.Material), path
color = graph.get_material_property_input_node(mat, props.MP_EMISSIVE_COLOR)
params = {"Visibility": 1., "Correct": 0., "Failure": 0., "Emphasis": 0., "Success": 0.}
outputs = {"return": props.MP_EMISSIVE_COLOR, "PrintOpacity": props.MP_OPACITY}

if write:
    mat.modify()
    mat.set_editor_property("blend_mode", ue.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
    if not color:
        vertex = graph.create_material_expression(mat, ue.MaterialExpressionVertexColor, -900, -380)
        sources = {"Palette": (vertex, "RGB"), "Kind": (vertex, "A")}
        for index, (label, value) in enumerate(params.items()):
            scalar = graph.create_material_expression(mat, ue.MaterialExpressionScalarParameter, -900, index*190-160)
            scalar.set_editor_property("parameter_name", label)
            scalar.set_editor_property("default_value", value)
            sources[label] = (scalar, "")
        color = graph.create_material_expression(mat, ue.MaterialExpressionCustom, -440, 0)
        pins = []
        for label in sources:
            pin = ue.CustomInput()
            pin.set_editor_property("input_name", label)
            pins.append(pin)
        color.set_editor_property("inputs", pins)
        color.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT3)
        for label, (node, output) in sources.items():
            assert graph.connect_material_expressions(node, output, color, label), label
    color.modify()
    if "Success" not in graph.get_material_expression_input_names(color):
        pins = list(color.get_editor_property("inputs"))
        pin = ue.CustomInput()
        pin.set_editor_property("input_name", "Success")
        color.set_editor_property("inputs", pins + [pin])
        scalar = graph.create_material_expression(mat, ue.MaterialExpressionScalarParameter, -900, 600)
        scalar.set_editor_property("parameter_name", "Success")
        scalar.set_editor_property("default_value", 0.)
        assert graph.connect_material_expressions(scalar, "", color, "Success")
    opacity = ue.CustomOutput()
    opacity.set_editor_property("output_name", "PrintOpacity")
    opacity.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT1)
    color.set_editor_property("additional_outputs", [opacity])
    color.set_editor_property("code", code)
    for label, prop in outputs.items():
        assert graph.connect_material_property(color, label, prop), label
    graph.recompile_material(mat)
    assert assets.save_loaded_asset(mat, False)

assert mat.get_editor_property("blend_mode") == ue.BlendMode.BLEND_TRANSLUCENT
assert mat.get_editor_property("shading_model") == ue.MaterialShadingModel.MSM_UNLIT
assert color.get_editor_property("code").strip() == code.strip()
for label, prop in outputs.items():
    assert graph.get_material_property_input_node(mat, prop) == color
    assert graph.get_material_property_input_node_output_name(mat, prop) == label
names = graph.get_material_expression_input_names(color)
nodes = dict(zip(names, graph.get_inputs_for_material_expression(mat, color), strict=True))
pins = dict(zip(names, graph.get_input_node_output_names_for_material_expression(color), strict=True))
assert nodes["Palette"] == nodes["Kind"] and pins["Palette"] == "RGB" and pins["Kind"] == "A"
for label, value in params.items():
    assert str(nodes[label].get_editor_property("parameter_name")) == label
    assert nodes[label].get_editor_property("default_value") == value
ue.log(f"Step50 verified {path} source, parameters, vertex palette, opacity and render settings")
