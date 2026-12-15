"""Create independent puzzle finishes with -WriteMirrors53. Read back without the flag."""
from pathlib import Path
import unreal as ue

assets = ue.EditorAssetLibrary
graph = ue.MaterialEditingLibrary
folder = "/Game/Art/Materials/Expeditions/Puzzles"
write = "-WriteMirrors53" in ue.SystemLibrary.get_command_line()
props = ue.MaterialProperty


def load_or_create(name, cls, factory):
    path = folder + "/" + name
    if assets.does_asset_exist(path):
        result = assets.load_asset(path)
    else:
        assert write, path
        result = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, cls, factory())
    assert isinstance(result, cls), name
    return result


def make_graph(glass):
    name = "MirrorSilver" if glass else "MirrorBeam"
    mat = load_or_create("M_" + name, ue.Material, ue.MaterialFactoryNew)
    code = Path(__file__).with_name(name + "53.ush").read_text(encoding="utf-8")
    expr = graph.get_material_property_input_node(mat, props.MP_EMISSIVE_COLOR)
    if write:
        mat.modify()

        def node(kind, y, **settings):
            item = graph.create_material_expression(mat, kind, -900, y)
            for key, value in settings.items():
                item.set_editor_property(key, value)
            return item

        if not expr:
            sources = {"Pane" if glass else "BeamUV": node(ue.MaterialExpressionTextureCoordinate, -380),
                       "Face": node(ue.MaterialExpressionPixelNormalWS, -230),
                       "Eye": node(ue.MaterialExpressionCameraVectorWS, -80)}
            if glass:
                sources["Polish"] = node(ue.MaterialExpressionScalarParameter, 100,
                                         parameter_name="Polish", default_value=1.)
                for prop, value, y in ((props.MP_ROUGHNESS, .16, 300), (props.MP_METALLIC, .78, 450),
                                       (props.MP_BASE_COLOR, .32, 600)):
                    assert graph.connect_material_property(node(ue.MaterialExpressionConstant, y, r=value), "", prop)
            else:
                mat.set_editor_property("blend_mode", ue.BlendMode.BLEND_ADDITIVE)
                mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
                sources["Axis"] = node(ue.MaterialExpressionVectorParameter, 100, parameter_name="Axis",
                                       default_value=ue.LinearColor(1, 0, 0, 1))
                sources["Tint"] = node(ue.MaterialExpressionVectorParameter, 320, parameter_name="Tint",
                                       default_value=ue.LinearColor(1, .52, .17, 1))
                sources["Focus"] = node(ue.MaterialExpressionScalarParameter, 530,
                                        parameter_name="Focus", default_value=1.)
                assert graph.connect_material_property(node(ue.MaterialExpressionConstant, 690, r=1.), "", props.MP_OPACITY)
            pins = []
            for key in sources:
                pin = ue.CustomInput()
                pin.set_editor_property("input_name", key)
                pins.append(pin)
            expr = graph.create_material_expression(mat, ue.MaterialExpressionCustom, -440, 0)
            expr.set_editor_property("inputs", pins)
            expr.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT3)
            for key, source in sources.items():
                assert graph.connect_material_expressions(source, "", expr, key), key
            assert graph.connect_material_property(expr, "", props.MP_EMISSIVE_COLOR)
        expr.modify()
        expr.set_editor_property("code", code)
        graph.recompile_material(mat)
        assert assets.save_loaded_asset(mat, False)
    assert expr.get_editor_property("code").strip() == code.strip()
    assert len(graph.get_inputs_for_material_expression(mat, expr)) == (4 if glass else 6)
    return mat


for suffix, parent in (("Silver", make_graph(True)), ("Beam", make_graph(False)),
                       ("Surface", assets.load_asset(folder + "/M_AbyssPuzzleSurface")),
                       ("Cue", assets.load_asset("/Game/Art/Materials/Expeditions/M_ExpeditionHearthWard"))):
    assert isinstance(parent, ue.Material)
    mi = load_or_create("MI_Mirror" + suffix, ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew)
    if write and not mi.get_editor_property("parent"):
        graph.set_material_instance_parent(mi, parent)
        assert assets.save_loaded_asset(mi, False)
    assert mi.get_editor_property("parent") == parent
    names = {str(v) for v in list(graph.get_vector_parameter_names(parent)) + list(graph.get_scalar_parameter_names(parent))}
    expected = {"Silver": {"Polish"}, "Beam": {"Tint", "Axis", "Focus"}, "Surface": {"FinishSeed"}, "Cue": {"Tint"}}
    assert expected[suffix] <= names, (suffix, names)
    ue.log("GS53_FINISH " + mi.get_path_name())
ue.log("GS53_FINISHES_OK")
