"""UE 5.9 Python commandlet. GS_HEARTH_MODE=Write updates the graphs, default verifies."""
import os
from pathlib import Path
import unreal as ue

graph = ue.MaterialEditingLibrary
assets = ue.EditorAssetLibrary
props = ue.MaterialProperty
types = ue.CustomMaterialOutputType
folder = "/Game/Art/Materials/Expeditions/Campfire"
write = os.environ.get("GS_HEARTH_MODE") == "Write"


def make_graph(name, inputs, outputs):
    path = f"{folder}/M_Abyss{name}"
    code = Path(__file__).with_name(f"Abyss{name}.ush").read_text(encoding="utf-8")
    mat = assets.load_asset(path) if assets.does_asset_exist(path) else None
    if not mat and write:
        mat = ue.AssetToolsHelpers.get_asset_tools().create_asset(
            path.split("/")[-1], folder, ue.Material, ue.MaterialFactoryNew())
    assert isinstance(mat, ue.Material), path
    lit = name == "Hearth"
    blend = ue.BlendMode.BLEND_OPAQUE if lit else ue.BlendMode.BLEND_TRANSLUCENT
    shading = ue.MaterialShadingModel.MSM_DEFAULT_LIT if lit else ue.MaterialShadingModel.MSM_UNLIT
    surface = graph.get_material_property_input_node(mat, outputs["return"])

    def node(cls, x, y, **settings):
        expr = graph.create_material_expression(mat, cls, x, y)
        assert expr
        for key, value in settings.items():
            expr.set_editor_property(key, value)
        return expr

    if write:
        mat.modify()
        mat.set_editor_property("blend_mode", blend)
        mat.set_editor_property("shading_model", shading)
        mat.set_editor_property("two_sided", not lit)
        if not surface:
            pins = []
            for label in inputs:
                pin = ue.CustomInput()
                pin.set_editor_property("input_name", label)
                pins.append(pin)
            surface = node(ue.MaterialExpressionCustom, -440, 0, inputs=pins, output_type=types.CMOT_FLOAT3)
            for i, (label, index) in enumerate(inputs.items()):
                y = i * 195 - 300
                output = ""
                if index is not None:
                    source = node(ue.MaterialExpressionScalarParameter, -880, y, parameter_name=label,
                                  use_custom_primitive_data=True, primitive_data_index=index)
                elif label == "OffsetCm":
                    source = node(ue.MaterialExpressionSubtract, -880, y)
                    world = node(ue.MaterialExpressionWorldPosition, -1220, y-110)
                    centre = node(ue.MaterialExpressionObjectPositionWS, -1220, y+80)
                    assert graph.connect_material_expressions(world, "", source, "A")
                    assert graph.connect_material_expressions(centre, "", source, "B")
                elif label == "GameSeconds":
                    source = node(ue.MaterialExpressionTime, -880, y, ignore_pause=False)
                elif label == "Palette":
                    vertex = source = node(ue.MaterialExpressionVertexColor, -880, y)
                    output = "RGB"
                elif label == "Kind":
                    source, output = vertex, "A"
                else:
                    source = node(ue.MaterialExpressionTextureCoordinate, -880, y)
                assert graph.connect_material_expressions(source, output, surface, label), label
        if lit:
            specular = graph.get_material_property_input_node(mat, props.MP_SPECULAR)
            if not specular:
                specular = node(ue.MaterialExpressionConstant, -440, 340)
                assert graph.connect_material_property(specular, "", props.MP_SPECULAR)
            specular.modify()
            specular.set_editor_property("r", .055)
        surface.modify()
        extra = []
        for label in list(outputs)[1:]:
            pin = ue.CustomOutput()
            pin.set_editor_property("output_name", label)
            pin.set_editor_property("output_type", types.CMOT_FLOAT3 if label == "HearthGlow" else types.CMOT_FLOAT1)
            extra.append(pin)
        surface.set_editor_property("additional_outputs", extra)
        surface.set_editor_property("code", code)
        for label, prop in outputs.items():
            assert graph.connect_material_property(surface, label, prop), label
        graph.recompile_material(mat)
        assert assets.save_loaded_asset(mat, False)
    assert mat.get_editor_property("blend_mode") == blend
    assert mat.get_editor_property("shading_model") == shading
    assert mat.get_editor_property("two_sided") == (not lit)
    assert surface.get_editor_property("code").strip() == code.strip()
    for label, prop in outputs.items():
        assert graph.get_material_property_input_node(mat, prop) == surface
        assert graph.get_material_property_input_node_output_name(mat, prop) == label
    names = graph.get_material_expression_input_names(surface)
    nodes = dict(zip(names, graph.get_inputs_for_material_expression(mat, surface), strict=True))
    assert nodes.keys() == inputs.keys() and all(nodes.values())
    for label, index in inputs.items():
        if index is not None:
            assert nodes[label].get_editor_property("use_custom_primitive_data")
            assert nodes[label].get_editor_property("primitive_data_index") == index
    if lit:
        pins = dict(zip(names, graph.get_input_node_output_names_for_material_expression(surface), strict=True))
        assert nodes["Palette"] == nodes["Kind"] and pins["Palette"] == "RGB" and pins["Kind"] == "A"
    if name == "Flame":
        assert not nodes["GameSeconds"].get_editor_property("ignore_pause")
    ue.log(f"Step48 verified {path} source, parameters, outputs and render settings")


make_graph("Hearth", dict(FaceCm=None, Palette=None, Kind=None, Seed=0, Heat=1),
           {"return": props.MP_BASE_COLOR, "HearthRoughness": props.MP_ROUGHNESS,
            "HearthMetallic": props.MP_METALLIC, "HearthGlow": props.MP_EMISSIVE_COLOR})
make_graph("Flame", dict(OffsetCm=None, GameSeconds=None, Seed=0, Heat=1),
           {"return": props.MP_EMISSIVE_COLOR, "FlameOpacity": props.MP_OPACITY})
make_graph("Ward", dict(WardUV=None, LengthCm=0),
           {"return": props.MP_EMISSIVE_COLOR, "WardOpacity": props.MP_OPACITY})
