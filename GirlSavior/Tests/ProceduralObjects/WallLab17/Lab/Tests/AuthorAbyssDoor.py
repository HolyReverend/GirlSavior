"""UE 5.9 Python commandlet. Set GS_DOOR_MODE=Material to author, otherwise verify on reload."""
import os
from pathlib import Path
import sys
import unreal as ue

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import AuthorRuntimeExpeditionReturns as rooms
import AbyssSurfaceRelief as relief

ASSETS = ue.EditorAssetLibrary
GRAPH = ue.MaterialEditingLibrary
PROPS = ue.MaterialProperty
ROOT = "/Game/Art/Materials/Expeditions"
AUTHOR = os.environ.get("GS_DOOR_MODE", "Verify") == "Material"
SOURCE = Path(__file__).with_name("AbyssDoor.ush").read_text(encoding="utf-8")
TRAVEL = """
// The final 30 cm lie inside the jamb. No moving triangle spans this entire pocket.
float shift = min(max(0, 200 - Motion.x), TravelCm);
return float3(0, Motion.y * shift, 0);
"""
# Clip the parked edge on both passes. Only camera coverage depends on the foreground cut.
PARK = "return 1 - step(173.9, TravelCm) * abs(Motion.y);"
MASK = """
float2 pixel = floor(Parameters.SvPosition.xy);
float threshold = frac(52.982 * frac(dot(pixel, float2(.06711056, .00583715))));
float remaining = 1 - saturate(Fade);
float cut = .089 + .94 * remaining * remaining;
return Presence * step(HeightFraction, cut + .033 * (threshold - .5));
"""
TINTS = {"StoneTint": (.034,.029,.047), "TimberTint": (.035,.014,.014),
         "IronTint": (.024,.022,.031), "BronzeTint": (.135,.075,.035)}
CONTROLS = {"ToneVariation": .42, "BaseRoughness": .84, "EdgeLight": .66,
            "Dirt": .91, "Pitting": 1., "Scuffing": 1., "Chipping": .94,
            "Engraving": 1., "PatternOffset": 0.}


def asset(name, cls, factory):
    path = ROOT + "/" + name
    if ASSETS.does_asset_exist(path):
        result = ASSETS.load_asset(path)
    else:
        assert AUTHOR
        result = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, ROOT, cls, factory())
    assert isinstance(result, cls)
    return result


def expressions(parent):
    surface = GRAPH.get_material_property_input_node(parent, PROPS.MP_BASE_COLOR)
    shadow = GRAPH.get_material_property_input_node(parent, PROPS.MP_OPACITY_MASK)
    assert isinstance(shadow, ue.MaterialExpressionShadowReplace)
    mask, presence = GRAPH.get_inputs_for_material_expression(parent, shadow)
    transform = GRAPH.get_material_property_input_node(parent, PROPS.MP_WORLD_POSITION_OFFSET)
    assert transform.get_editor_property("transform_source_type") == ue.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL
    assert transform.get_editor_property("transform_type") == ue.MaterialVectorCoordTransform.TRANSFORM_WORLD
    travel, = GRAPH.get_inputs_for_material_expression(parent, transform)
    return [(surface, SOURCE), (travel, TRAVEL), (presence, PARK), (mask, MASK)]


def build(parent):
    parent.modify()
    if GRAPH.get_material_property_input_node(parent, PROPS.MP_BASE_COLOR):
        nodes = expressions(parent)
        for expression, code in nodes:
            expression.modify()
            expression.set_editor_property("code", code)
        for parameter in GRAPH.get_inputs_for_material_expression(parent, nodes[0][0]):
            if isinstance(parameter, ue.MaterialExpressionVectorParameter):
                name = str(parameter.get_editor_property("parameter_name"))
                parameter.modify()
                parameter.set_editor_property("default_value", ue.LinearColor(*TINTS[name], 1))
            elif isinstance(parameter, ue.MaterialExpressionScalarParameter):
                name = str(parameter.get_editor_property("parameter_name"))
                if name in CONTROLS:
                    parameter.modify()
                    parameter.set_editor_property("default_value", CONTROLS[name])
        relief.install(parent, nodes[0][0])
        GRAPH.recompile_material(parent)
        assert ASSETS.save_loaded_asset(parent, False)
        return
    parent.set_editor_property("blend_mode", ue.BlendMode.BLEND_MASKED)

    def node(cls, x, y, **settings):
        result = GRAPH.create_material_expression(parent, cls, x, y)
        assert result
        for key, value in settings.items():
            result.set_editor_property(key, value)
        return result

    types = ue.CustomMaterialOutputType

    def custom(x, y, code, sources, result_type, extra=()):
        inputs, outputs = [], []
        for name in sources:
            pin = ue.CustomInput()
            pin.set_editor_property("input_name", name)
            inputs.append(pin)
        for name in extra:
            pin = ue.CustomOutput()
            pin.set_editor_property("output_name", name)
            pin.set_editor_property("output_type", types.CMOT_FLOAT1)
            outputs.append(pin)
        result = node(ue.MaterialExpressionCustom, x, y, inputs=inputs, additional_outputs=outputs,
                      output_type=result_type, code=code)
        for name, (source, output) in sources.items():
            assert GRAPH.connect_material_expressions(source, output, result, name), name
        return result

    vertex = node(ue.MaterialExpressionVertexColor, -1500, 0)
    sources = {"FaceCm": (node(ue.MaterialExpressionTextureCoordinate, -1500, -180), ""),
               "Masks": (vertex, ""), "HeightFraction": (vertex, "A")}
    for i, (name, rgb) in enumerate(TINTS.items()):
        sources[name] = (node(ue.MaterialExpressionVectorParameter, -1500, 220 + 220*i,
                              parameter_name=name, default_value=ue.LinearColor(*rgb, 1), group="01 Palette"), "")
    for i, (name, value) in enumerate(CONTROLS.items()):
        sources[name] = (node(ue.MaterialExpressionScalarParameter, -1500, 1180 + 150*i,
                              default_value=value, parameter_name=name, slider_min=0,
                              slider_max=1024 if name == "PatternOffset" else 2, group="02 Finish"), "")

    def primitive(name, index):
        return node(ue.MaterialExpressionScalarParameter, -1020, 1300+index*175, parameter_name=name,
                    default_value=0, use_custom_primitive_data=True, primitive_data_index=index)

    sources["Pattern"] = (primitive("Pattern", 2), "")
    surface = custom(-660, -190, SOURCE, sources, types.CMOT_FLOAT3, ("GateRoughness", "GateMetallic"))
    assert GRAPH.connect_material_property(surface, "return", PROPS.MP_BASE_COLOR)
    assert GRAPH.connect_material_property(surface, "GateRoughness", PROPS.MP_ROUGHNESS)
    assert GRAPH.connect_material_property(surface, "GateMetallic", PROPS.MP_METALLIC)
    motion = node(ue.MaterialExpressionTextureCoordinate, -1060, 1050, coordinate_index=1)
    movement = {"Motion": (motion, ""), "TravelCm": (primitive("TravelCm", 1), "")}
    travel = custom(-660, 1120, TRAVEL, movement, types.CMOT_FLOAT3)
    transform = node(ue.MaterialExpressionTransform, -300, 1120,
                     transform_source_type=ue.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
    assert GRAPH.connect_material_expressions(travel, "", transform, "")
    assert GRAPH.connect_material_property(transform, "", PROPS.MP_WORLD_POSITION_OFFSET)
    presence = custom(-715, 880, PARK, movement, types.CMOT_FLOAT1)
    mask = custom(-620, 575, MASK, {"Fade": (primitive("ForegroundFade", 0), ""),
                                   "HeightFraction": (vertex, "A"), "Presence": (presence, "")}, types.CMOT_FLOAT1)
    shadow = node(ue.MaterialExpressionShadowReplace, -280, 620)
    assert GRAPH.connect_material_expressions(mask, "", shadow, "Default")
    assert GRAPH.connect_material_expressions(presence, "", shadow, "Shadow")
    assert GRAPH.connect_material_property(shadow, "", PROPS.MP_OPACITY_MASK)
    relief.install(parent, surface)
    GRAPH.recompile_material(parent)
    assert ASSETS.save_loaded_asset(parent, False)


parent = asset("M_AbyssDoor", ue.Material, ue.MaterialFactoryNew)
if AUTHOR:
    build(parent)
instance = asset("MI_AbyssDoor", ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew)
if AUTHOR and not instance.get_editor_property("parent"):
    GRAPH.set_material_instance_parent(instance, parent)
    GRAPH.update_material_instance(instance)
    assert ASSETS.save_loaded_asset(instance, False)
assert instance.get_editor_property("parent") == parent
assert parent.get_editor_property("blend_mode") == ue.BlendMode.BLEND_MASKED
for expression, code in expressions(parent):
    assert expression.get_editor_property("code").strip() == code.strip()
for prop, output in [(PROPS.MP_ROUGHNESS, "GateRoughness"), (PROPS.MP_METALLIC, "GateMetallic")]:
    assert GRAPH.get_material_property_input_node_output_name(parent, prop) == output
surface, travel, presence, mask = [entry[0] for entry in expressions(parent)]
relief.verify(parent, surface)
inputs = dict(zip(GRAPH.get_material_expression_input_names(surface),
                  GRAPH.get_inputs_for_material_expression(parent, surface), strict=True))
for name, rgb in TINTS.items():
    actual = inputs[name].get_editor_property("default_value")
    assert all(abs(a - b) < .0001 for a, b in zip((actual.r, actual.g, actual.b), rgb)), name
for name, value in CONTROLS.items():
    assert abs(inputs[name].get_editor_property("default_value") - value) < .0001, name
for index, (expression, position) in enumerate([(mask, 0), (travel, 1), (surface, -1)]):
    param = GRAPH.get_inputs_for_material_expression(parent, expression)[position]
    assert param.get_editor_property("use_custom_primitive_data")
    assert param.get_editor_property("primitive_data_index") == index
ue.log("Door45 verified surface, shadow, motion and instance")
if not AUTHOR:
    modules = set()
    for suffix in rooms.CARDS:
        catalog = ASSETS.load_asset(rooms.CATALOG_ROOT + suffix)
        assert catalog and not catalog.get_assembly_validation_errors(), suffix
        for row in catalog.templates:
            modules.add(row.module_class.get_path_name())
    paths = [path for path in ASSETS.list_assets("/Game/Blueprints/Expeditions/Rooms")
             if path.startswith(rooms.rooms.ROOM_ROOT)]
    assert len(paths) == 16 and len(modules) == 10 and len(rooms.CARDS) == 7
    for path in paths:
        defaults = ue.get_default_object(ASSETS.load_asset(path).generated_class())
        assert defaults.get_editor_property("gate_material") == instance, path
        assert defaults.get_editor_property("closed_panel_material").get_name() == "MI_AbyssClosedPanel"
        modules.discard(defaults.get_class().get_path_name())
    assert not modules, modules
    ue.log("Door45 verified 7 catalogs, 10 referenced classes and 16 module defaults")
