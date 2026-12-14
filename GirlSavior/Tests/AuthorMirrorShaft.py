"""UE 5.9 Python commandlet. Set GS_PUZZLE_SURFACE=Write to update the mirror shaft."""
import os
from pathlib import Path
import unreal as ue

graph = ue.MaterialEditingLibrary
assets = ue.EditorAssetLibrary
folder = "/Game/Art/Materials/Expeditions/Puzzles"
name = "M_AbyssMirrorShaft"
path = f"{folder}/{name}"
code = Path(__file__).with_name("AbyssMirrorShaft.ush").read_text(encoding="utf-8")
write = os.environ.get("GS_PUZZLE_SURFACE") == "Write"
material = assets.load_asset(path) if assets.does_asset_exist(path) else None
if not material and write:
    material = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
assert isinstance(material, ue.Material), path

emission = ue.MaterialProperty.MP_EMISSIVE_COLOR
shaft = graph.get_material_property_input_node(material, emission)
if write:
    material.modify()
    material.set_editor_property("blend_mode", ue.BlendMode.BLEND_ADDITIVE)
    material.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("two_sided", False)
    if not shaft:
        def node(cls, y, **settings):
            expr = graph.create_material_expression(material, cls, -900, y)
            for key, value in settings.items():
                expr.set_editor_property(key, value)
            return expr

        inputs = {
            "BeamUV": (node(ue.MaterialExpressionTextureCoordinate, -380), ""),
            "Miss": (node(ue.MaterialExpressionVertexColor, -220), "A"),
            "Radial": (node(ue.MaterialExpressionPixelNormalWS, 20), ""),
            "ViewDir": (node(ue.MaterialExpressionCameraVectorWS, 160), ""),
            "AlongY": (node(ue.MaterialExpressionScalarParameter, 300, parameter_name="AlongY",
                            use_custom_primitive_data=True, primitive_data_index=0), ""),
        }
        pins = []
        for label in inputs:
            pin = ue.CustomInput()
            pin.set_editor_property("input_name", label)
            pins.append(pin)
        shaft = graph.create_material_expression(material, ue.MaterialExpressionCustom, -440, 0)
        shaft.set_editor_property("inputs", pins)
        shaft.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT3)
        for label, (source, output) in inputs.items():
            assert graph.connect_material_expressions(source, output, shaft, label), label
        assert graph.connect_material_property(shaft, "", emission)
        opacity = node(ue.MaterialExpressionConstant, 520, r=1.)
        assert graph.connect_material_property(opacity, "", ue.MaterialProperty.MP_OPACITY)
    shaft.modify()
    shaft.set_editor_property("code", code)
    graph.recompile_material(material)
    assert assets.save_loaded_asset(material, False)

assert material.get_editor_property("blend_mode") == ue.BlendMode.BLEND_ADDITIVE
assert material.get_editor_property("shading_model") == ue.MaterialShadingModel.MSM_UNLIT
assert shaft.get_editor_property("code").strip() == code.strip()
names = graph.get_material_expression_input_names(shaft)
nodes = dict(zip(names, graph.get_inputs_for_material_expression(material, shaft), strict=True))
outputs = dict(zip(names, graph.get_input_node_output_names_for_material_expression(shaft), strict=True))
assert isinstance(nodes["Radial"], ue.MaterialExpressionPixelNormalWS)
assert isinstance(nodes["ViewDir"], ue.MaterialExpressionCameraVectorWS)
assert nodes["BeamUV"].get_editor_property("coordinate_index") == 0
assert nodes["AlongY"].get_editor_property("use_custom_primitive_data")
assert nodes["AlongY"].get_editor_property("primitive_data_index") == 0
assert outputs["Miss"] == "A"
ue.log("Step47 verified additive mirror shaft, path fade and camera-relative falloff")
