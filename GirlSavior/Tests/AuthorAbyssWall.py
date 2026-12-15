"""Run in the UE editor Python commandlet with GS_WALL_MODE=Material or Verify."""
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
MODE = os.environ.get("GS_WALL_MODE", "Verify")
SOURCE = Path(__file__).with_name("AbyssWall.ush").read_text(encoding="utf-8")
# Confine the transition to the moving cut edge so warnings stay clear of screen-door noise.
MASK = """
float2 pixel = floor(Parameters.SvPosition.xy);
float threshold = frac(52.982 * frac(dot(pixel, float2(.06711056, .00583715))));
float remaining = 1.0 - saturate(Fade);
float cut = lerp(.050, 1.025, remaining * remaining);
return step(HeightFraction, cut + .040 * (threshold - .5));
"""
CONTROLS = {
    "01 Stone": [("ToneVariation", .40, 0, 1), ("BaseRoughness", .83, .4, 1), ("EdgeLight", .55, 0, 1.5)],
    "02 Weathering": [("Dirt", .85, 0, 2), ("Chipping", .9, 0, 2), ("Scuffing", 1, 0, 2),
                      ("Pitting", 1, 0, 2), ("PatternOffset", 0, 0, 1024)],
}
TINT = ue.LinearColor(.034, .029, .047, 1)
PANEL_MASK = """
float heightCm = PositionCm.z - CentreCm.z + 150.0;
float remaining = 1.0 - saturate(Fade);
float clipCm = 22.0 + 287.0 * remaining * remaining;
float2 pixel = floor(Parameters.SvPosition.xy);
float threshold = frac(52.982 * frac(dot(pixel, float2(.06711056, .00583715))));
return step(heightCm, clipCm + 12.0 * (threshold - .5));
"""


def asset(name, cls, factory):
    path = ROOT + "/" + name
    if ASSETS.does_asset_exist(path):
        result = ASSETS.load_asset(path)
    else:
        assert MODE in ("Material", "Panel")
        result = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, ROOT, cls, factory())
    assert isinstance(result, cls)
    return result


def build(parent):
    parent.modify()
    # Native room defaults load this graph during startup. Its expressions may already be rooted.
    stone = GRAPH.get_material_property_input_node(parent, PROPS.MP_BASE_COLOR)
    if stone:
        shadow = GRAPH.get_material_property_input_node(parent, PROPS.MP_OPACITY_MASK)
        coverage, _ = GRAPH.get_inputs_for_material_expression(parent, shadow)
        sources = dict(zip(GRAPH.get_material_expression_input_names(stone),
                           GRAPH.get_inputs_for_material_expression(parent, stone), strict=True))
        for expression, code in ((stone, SOURCE), (coverage, MASK)):
            expression.modify()
            expression.set_editor_property("code", code)
        sources["StoneTint"].modify()
        sources["StoneTint"].set_editor_property("default_value", TINT)
        for group, controls in CONTROLS.items():
            for name, default, low, high in controls:
                sources[name].modify()
                sources[name].set_editor_property("default_value", default)
        relief.install(parent, stone)
        GRAPH.recompile_material(parent)
        assert ASSETS.save_loaded_asset(parent, False)
        return
    parent.set_editor_property("blend_mode", ue.BlendMode.BLEND_MASKED)

    def node(cls, x, y, **settings):
        expression = GRAPH.create_material_expression(parent, cls, x, y)
        assert expression
        for key, value in settings.items():
            expression.set_editor_property(key, value)
        return expression

    def custom(x, y, code, sources, result_type, outputs=()):
        inputs = []
        for name in sources:
            pin = ue.CustomInput()
            pin.set_editor_property("input_name", name)
            inputs.append(pin)
        expression = node(ue.MaterialExpressionCustom, x, y, inputs=inputs, additional_outputs=list(outputs),
                          output_type=result_type, code=code)
        for name, (source, output) in sources.items():
            assert GRAPH.connect_material_expressions(source, output, expression, name), (name, output)
        return expression

    types = ue.CustomMaterialOutputType
    vertex = node(ue.MaterialExpressionVertexColor, -1050, 180)
    tint = node(ue.MaterialExpressionVectorParameter, -1050, -180, parameter_name="StoneTint",
                default_value=TINT, group="01 Stone")
    sources = {"FaceCm": (node(ue.MaterialExpressionTextureCoordinate, -1050, -350), ""),
               "Masks": (vertex, ""), "HeightFraction": (vertex, "A"), "StoneTint": (tint, "")}
    for group, controls in CONTROLS.items():
        for order, (name, default, low, high) in enumerate(controls, 1):
            sources[name] = (node(ue.MaterialExpressionScalarParameter, -1050, 450 + 160*(len(sources)-4),
                                  parameter_name=name, default_value=default, slider_min=low, slider_max=high,
                                  group=group, sort_priority=order), "")
    roughness = ue.CustomOutput()
    roughness.set_editor_property("output_name", "StoneRoughness")
    roughness.set_editor_property("output_type", types.CMOT_FLOAT1)
    stone = custom(-510, -170, SOURCE, sources, types.CMOT_FLOAT3, [roughness])
    assert GRAPH.connect_material_property(stone, "return", PROPS.MP_BASE_COLOR)
    assert GRAPH.connect_material_property(stone, "StoneRoughness", PROPS.MP_ROUGHNESS)
    assert GRAPH.connect_material_property(node(ue.MaterialExpressionConstant, -260, 145, r=.19), "", PROPS.MP_SPECULAR)
    fade = node(ue.MaterialExpressionScalarParameter, -840, 1950, parameter_name="ForegroundFade",
                default_value=0, use_custom_primitive_data=True, primitive_data_index=0)
    coverage = custom(-560, 750, MASK, {"Fade": (fade, ""), "HeightFraction": (vertex, "A")}, types.CMOT_FLOAT1)
    shadow = node(ue.MaterialExpressionShadowReplace, -270, 640)
    assert GRAPH.connect_material_expressions(coverage, "", shadow, "Default")
    assert GRAPH.connect_material_expressions(node(ue.MaterialExpressionConstant, -490, 1010, r=1), "", shadow, "Shadow")
    assert GRAPH.connect_material_property(shadow, "", PROPS.MP_OPACITY_MASK)
    relief.install(parent, stone)
    GRAPH.recompile_material(parent)
    assert ASSETS.save_loaded_asset(parent, False)


def verify(parent, instance):
    assert instance.get_editor_property("parent") == parent
    assert parent.get_editor_property("blend_mode") == ue.BlendMode.BLEND_MASKED
    stone = GRAPH.get_material_property_input_node(parent, PROPS.MP_BASE_COLOR)
    assert stone.get_editor_property("code").strip() == SOURCE.strip()
    relief.verify(parent, stone)
    assert GRAPH.get_material_property_input_node(parent, PROPS.MP_ROUGHNESS) == stone
    assert GRAPH.get_material_property_input_node_output_name(parent, PROPS.MP_ROUGHNESS) == "StoneRoughness"
    sources = dict(zip(GRAPH.get_material_expression_input_names(stone),
                       GRAPH.get_inputs_for_material_expression(parent, stone), strict=True))
    assert sources["HeightFraction"] == sources["Masks"]
    for group, controls in CONTROLS.items():
        for name, default, low, high in controls:
            assert str(sources[name].get_editor_property("parameter_name")) == name
            assert abs(sources[name].get_editor_property("default_value") - default) < .0001
    shadow = GRAPH.get_material_property_input_node(parent, PROPS.MP_OPACITY_MASK)
    assert isinstance(shadow, ue.MaterialExpressionShadowReplace)
    coverage, opaque = GRAPH.get_inputs_for_material_expression(parent, shadow)
    assert opaque.get_editor_property("r") == 1 and coverage.get_editor_property("code").strip() == MASK.strip()
    fade, height = GRAPH.get_inputs_for_material_expression(parent, coverage)
    assert fade.get_editor_property("use_custom_primitive_data") and fade.get_editor_property("primitive_data_index") == 0
    assert height == sources["Masks"]
    ue.log("Wall44 verified graph and instance " + instance.get_path_name())


def closed_panel_mask():
    # Keep the existing rectangular panel until the moving gate art pass.
    panel = asset("M_AbyssClosedPanel", ue.Material, ue.MaterialFactoryNew)
    shadow = GRAPH.get_material_property_input_node(panel, PROPS.MP_OPACITY_MASK)
    if MODE == "Panel" or (MODE == "Material" and not shadow):
        panel.modify()
        if not shadow:
            panel.set_editor_property("blend_mode", ue.BlendMode.BLEND_MASKED)
            def node(cls, x, y, **settings):
                result = GRAPH.create_material_expression(panel, cls, x, y)
                for key, value in settings.items():
                    result.set_editor_property(key, value)
                return result
            sources = {
                "PositionCm": node(ue.MaterialExpressionWorldPosition, -950, 100),
                "CentreCm": node(ue.MaterialExpressionObjectPositionWS, -950, 290),
                "Fade": node(ue.MaterialExpressionScalarParameter, -950, 490, parameter_name="ForegroundFade",
                             default_value=0, use_custom_primitive_data=True, primitive_data_index=0)}
            inputs = []
            for name in sources:
                pin = ue.CustomInput()
                pin.set_editor_property("input_name", name)
                inputs.append(pin)
            cut = node(ue.MaterialExpressionCustom, -600, 300, inputs=inputs, code=PANEL_MASK,
                       output_type=ue.CustomMaterialOutputType.CMOT_FLOAT1)
            for name, source in sources.items():
                assert GRAPH.connect_material_expressions(source, "", cut, name)
            shadow = node(ue.MaterialExpressionShadowReplace, -300, 310)
            assert GRAPH.connect_material_expressions(cut, "", shadow, "Default")
            assert GRAPH.connect_material_expressions(node(ue.MaterialExpressionConstant, -560, 610, r=1), "", shadow, "Shadow")
            assert GRAPH.connect_material_property(shadow, "", PROPS.MP_OPACITY_MASK)
            tint = node(ue.MaterialExpressionVectorParameter, -405, -200, parameter_name="PanelTint",
                        default_value=ue.LinearColor(.075, .047, .039, 1))
            assert GRAPH.connect_material_property(tint, "", PROPS.MP_BASE_COLOR)
            assert GRAPH.connect_material_property(node(ue.MaterialExpressionConstant, -360, 95, r=.83), "", PROPS.MP_ROUGHNESS)
        else:
            cut, _ = GRAPH.get_inputs_for_material_expression(panel, shadow)
            cut.modify()
            cut.set_editor_property("code", PANEL_MASK)
        GRAPH.recompile_material(panel)
        assert ASSETS.save_loaded_asset(panel, False)
    assert panel.get_editor_property("blend_mode") == ue.BlendMode.BLEND_MASKED
    assert isinstance(shadow, ue.MaterialExpressionShadowReplace)
    cut, opaque = GRAPH.get_inputs_for_material_expression(panel, shadow)
    assert opaque.get_editor_property("r") == 1 and cut.get_editor_property("code").strip() == PANEL_MASK.strip()
    _, _, fade = GRAPH.get_inputs_for_material_expression(panel, cut)
    assert fade.get_editor_property("use_custom_primitive_data") and fade.get_editor_property("primitive_data_index") == 0
    ue.log("Wall44 verified closed panel mask")
    instance = asset("MI_AbyssClosedPanel", ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew)
    if MODE != "Verify" and not instance.get_editor_property("parent"):
        GRAPH.set_material_instance_parent(instance, panel)
        GRAPH.update_material_instance(instance)
        assert ASSETS.save_loaded_asset(instance, False)
    assert instance.get_editor_property("parent") == panel
    return instance


assert MODE in ("Material", "Panel", "Verify")
panel_material = closed_panel_mask()
material = asset("M_AbyssWall", ue.Material, ue.MaterialFactoryNew)
if MODE == "Material":
    build(material)
wall = asset("MI_AbyssWall", ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew)
if MODE == "Material" and not wall.get_editor_property("parent"):
    GRAPH.set_material_instance_parent(wall, material)
    GRAPH.update_material_instance(wall)
    assert ASSETS.save_loaded_asset(wall, False)
verify(material, wall)
if MODE == "Verify":
    modules = set()
    for suffix in rooms.CARDS:
        catalog = ASSETS.load_asset(rooms.CATALOG_ROOT + suffix)
        assert catalog and not catalog.get_assembly_validation_errors(), suffix
        for row in catalog.templates:
            assert ue.get_default_object(row.module_class).get_editor_property("wall_material") == wall
            assert ue.get_default_object(row.module_class).get_editor_property("closed_panel_material") == panel_material
            modules.add(row.module_class.get_path_name())
    paths = [path for path in ASSETS.list_assets("/Game/Blueprints/Expeditions/Rooms")
             if path.startswith(rooms.rooms.ROOM_ROOT)]
    assert len(paths) == 16 and len(modules) == 10 and len(rooms.CARDS) == 7, (paths, modules)
    for path in paths:
        blueprint = ASSETS.load_asset(path)
        assert ue.get_default_object(blueprint.generated_class()).get_editor_property("wall_material") == wall
        parts = rooms.rooms.component_templates(blueprint)
        ue.log("Wall44 kit " + path + " " + str(sorted(parts)))
        visuals = [mesh for name, mesh in parts.items() if name.removesuffix("_GEN_VARIABLE").endswith("Visual")]
        assert visuals and all(mesh.get_material(0).get_name() == "M_PrototypeCameraFade" for mesh in visuals), path
    ue.log(f"Wall44 verified {len(rooms.CARDS)} catalogs, {len(modules)} referenced classes, {len(paths)} modules")
