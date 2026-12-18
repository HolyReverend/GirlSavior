"""Run UE Python commandlet with -WriteBoulderWake68 to install the local dust and rut finish."""
from pathlib import Path
import unreal as ue

assets = ue.EditorAssetLibrary
graph = ue.MaterialEditingLibrary
props = ue.MaterialProperty
folder = "/Game/Art/Materials/Expeditions/Traps"
write = "-WriteBoulderWake68" in ue.SystemLibrary.get_command_line()


def fetch(name, cls, factory):
    path = folder + "/" + name
    if assets.does_asset_exist(path):
        result = assets.load_asset(path)
    else:
        assert write, path
        result = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, cls, factory())
    assert isinstance(result, cls), name
    return result


mat = fetch("M_BoulderWake", ue.Material, ue.MaterialFactoryNew)
code = Path(__file__).with_name("BoulderWake.ush").read_text(encoding="utf-8")
tip = graph.get_material_property_input_node(mat, props.MP_EMISSIVE_COLOR)
if write:
    mat.modify()
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("blend_mode", ue.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)

    def node(kind, x, y, **settings):
        item = graph.create_material_expression(mat, kind, x, y)
        for key, value in settings.items():
            item.set_editor_property(key, value)
        return item

    if not tip:
        vertex = node(ue.MaterialExpressionVertexColor, -1050, 0)
        sources = {"UV": (node(ue.MaterialExpressionTextureCoordinate, -1050, -180), ""),
                   "Tint": (vertex, "RGB"),
                   "Age": (node(ue.MaterialExpressionScalarParameter, -1050, 260, parameter_name="Age",
                                default_value=0.), "")}
        pins = []
        for key in sources:
            pin = ue.CustomInput()
            pin.set_editor_property("input_name", key)
            pins.append(pin)
        expr = node(ue.MaterialExpressionCustom, -650, 0, inputs=pins, code=code,
                    output_type=ue.CustomMaterialOutputType.CMOT_FLOAT4)
        for key, (source, output) in sources.items():
            assert graph.connect_material_expressions(source, output, expr, key), key
        for y, prop, rgb in [(0, props.MP_EMISSIVE_COLOR, True), (200, props.MP_OPACITY, False)]:
            mask = node(ue.MaterialExpressionComponentMask, -315, y, r=rgb, g=rgb, b=rgb, a=not rgb)
            assert graph.connect_material_expressions(expr, "", mask, "")
            assert graph.connect_material_property(mask, "", prop)
    else:
        expr = graph.get_inputs_for_material_expression(mat, tip)[0]
        expr.modify()
        expr.set_editor_property("code", code)
    graph.recompile_material(mat)
    assert assets.save_loaded_asset(mat, False)
tip = graph.get_material_property_input_node(mat, props.MP_EMISSIVE_COLOR)
expr = graph.get_inputs_for_material_expression(mat, tip)[0]
assert mat.get_editor_property("two_sided") and mat.get_editor_property("blend_mode") == ue.BlendMode.BLEND_TRANSLUCENT
assert expr.get_editor_property("code").strip() == code.strip()
opacity = graph.get_material_property_input_node(mat, props.MP_OPACITY)
assert opacity.get_editor_property("a") and graph.get_inputs_for_material_expression(mat, opacity)[0] == expr
assert "Age" in {str(n) for n in graph.get_scalar_parameter_names(mat)}
mi = fetch("MI_BoulderWake", ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew)
if write and not mi.get_editor_property("parent"):
    graph.set_material_instance_parent(mi, mat)
    assert assets.save_loaded_asset(mi, False)
assert mi.get_editor_property("parent") == mat
ue.log("GS68_BOULDER_WAKE_VERIFIED")
