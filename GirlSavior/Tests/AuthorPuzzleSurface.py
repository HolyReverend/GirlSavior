"""UE 5.9 Python commandlet. Set GS_PUZZLE_SURFACE=Write to author the runtime material."""
import os
from pathlib import Path
import unreal as ue

graph = ue.MaterialEditingLibrary
assets = ue.EditorAssetLibrary
props = ue.MaterialProperty
folder = "/Game/Art/Materials/Expeditions/Puzzles"
name = "M_AbyssPuzzleSurface"
path = f"{folder}/{name}"
code = Path(__file__).with_name("AbyssPuzzleSurface.ush").read_text(encoding="utf-8")
write = os.environ.get("GS_PUZZLE_SURFACE") == "Write"
material = assets.load_asset(path) if assets.does_asset_exist(path) else None
if not material and write:
    material = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
assert isinstance(material, ue.Material), path

outputs = {"return": props.MP_BASE_COLOR, "PuzzleRoughness": props.MP_ROUGHNESS,
           "PuzzleMetallic": props.MP_METALLIC, "PuzzleGlow": props.MP_EMISSIVE_COLOR}
surface = graph.get_material_property_input_node(material, props.MP_BASE_COLOR)
if write:
    material.modify()
    if not surface:
        def node(cls, x, y, **settings):
            expr = graph.create_material_expression(material, cls, x, y)
            for key, value in settings.items():
                expr.set_editor_property(key, value)
            return expr

        vertex = node(ue.MaterialExpressionVertexColor, -850, 160)
        sources = {
            "FaceCm": (node(ue.MaterialExpressionTextureCoordinate, -850, 0), ""),
            "Palette": (vertex, "RGB"), "Kind": (vertex, "A"),
            "Seed": (node(ue.MaterialExpressionScalarParameter, -850, 380, parameter_name="FinishSeed",
                          use_custom_primitive_data=True, primitive_data_index=0), ""),
        }
        inputs = []
        for label in sources:
            pin = ue.CustomInput()
            pin.set_editor_property("input_name", label)
            inputs.append(pin)
        surface = node(ue.MaterialExpressionCustom, -440, 0, inputs=inputs,
                       output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3, code=code)
        for label, (source, output) in sources.items():
            assert graph.connect_material_expressions(source, output, surface, label), label
        specular = node(ue.MaterialExpressionConstant, -430, 280, r=.23)
        assert graph.connect_material_property(specular, "", props.MP_SPECULAR)
    surface.modify()
    extra = []
    for label in list(outputs)[1:]:
        pin = ue.CustomOutput()
        pin.set_editor_property("output_name", label)
        pin.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT3
                                if label == "PuzzleGlow" else ue.CustomMaterialOutputType.CMOT_FLOAT1)
        extra.append(pin)
    surface.set_editor_property("additional_outputs", extra)
    surface.set_editor_property("code", code)
    for label, prop in outputs.items():
        assert graph.connect_material_property(surface, label, prop), label
    graph.recompile_material(material)
    assert assets.save_loaded_asset(material, False)

assert material.get_editor_property("blend_mode") == ue.BlendMode.BLEND_OPAQUE
assert material.get_editor_property("shading_model") == ue.MaterialShadingModel.MSM_DEFAULT_LIT
assert surface.get_editor_property("code").strip() == code.strip()
for label, prop in outputs.items():
    assert graph.get_material_property_input_node(material, prop) == surface
    assert graph.get_material_property_input_node_output_name(material, prop) == label
names = graph.get_material_expression_input_names(surface)
nodes = dict(zip(names, graph.get_inputs_for_material_expression(material, surface), strict=True))
pins = dict(zip(names, graph.get_input_node_output_names_for_material_expression(surface), strict=True))
assert nodes["Seed"].get_editor_property("use_custom_primitive_data")
assert nodes["Seed"].get_editor_property("primitive_data_index") == 0
assert nodes["FaceCm"].get_editor_property("coordinate_index") == 0
assert nodes["Palette"] == nodes["Kind"] and pins["Palette"] == "RGB" and pins["Kind"] == "A"
ue.log("Step47 verified material source, lit finish, optical emission, vertex palette, UV and seed")
