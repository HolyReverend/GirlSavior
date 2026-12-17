"""Run in UE Editor Python. GS_FLOOR_MODE is Material, Bind or Verify (default)."""
import os
from pathlib import Path
import sys

import unreal as ue

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import AuthorRuntimeExpeditionReturns as rooms

MODE = os.environ.get("GS_FLOOR_MODE", "Verify")
ASSETS = ue.EditorAssetLibrary
GRAPH = ue.MaterialEditingLibrary
DIRECTORY = "/Game/Art/Materials/Expeditions"
NAME = "M_AbyssFloor"
INSTANCE = "MI_AbyssFloor"
# Name, default, slider range. Use identical perimeter settings on both sides of a join.
CONTROLS = {
    "01 Stone": [("Relief", 1, 0, 2), ("BaseRoughness", 0.82, 0.45, 0.98),
                 ("ToneVariation", 0.19, 0, 0.6), ("BrushContrast", 0.45, 0, 0.8)],
    "02 Masonry": [("SlabLengthCm", 152, 60, 300), ("SlabWidthCm", 100, 40, 200),
                    ("RowOffset", 0.5, 0, 1), ("CornerRadiusCm", 7, 0, 16),
                    ("JointWidthCm", 2, 0.5, 8), ("JointBrightness", 0.25, 0.05, 0.8)],
    "03 Wear": [("WearAmount", 0.96, 0, 1), ("Chipping", 1, 0, 2), ("Pitting", 1, 0, 2),
                ("Dirt", 1, 0, 2), ("Scuffing", 1, 0, 2), ("PatternOffset", 0, 0, 1024)],
    "04 Edging": [("BorderWidthCm", 37, 18, 70), ("BorderLengthCm", 43, 20, 100),
                  ("BorderBrightness", 1.10, 0.5, 1.6), ("SillBrightness", 1.29, 0.5, 1.8),
                  ("ContactDarkening", 0.52, 0, 1)],
}
SOURCE = Path(__file__).with_name("AbyssFloor.ush").read_text(encoding="utf-8")
OUTPUTS = {"return": ue.MaterialProperty.MP_BASE_COLOR, "StoneNormal": ue.MaterialProperty.MP_NORMAL,
           "StoneRoughness": ue.MaterialProperty.MP_ROUGHNESS}


def author_material(material):
    if not material:
        material = ue.AssetToolsHelpers.get_asset_tools().create_asset(
            NAME, DIRECTORY, ue.Material, ue.MaterialFactoryNew())
    assert material
    material.modify()
    GRAPH.delete_all_material_expressions(material)
    material.set_editor_property("tangent_space_normal", False)

    def node(kind, x, y, **properties):
        result = GRAPH.create_material_expression(material, kind, x, y)
        assert result
        for key, value in properties.items():
            result.set_editor_property(key, value)
        return result

    sources = {
        "PositionCm": node(ue.MaterialExpressionWorldPosition, -970, -460),
        "CentreCm": node(ue.MaterialExpressionObjectPositionWS, -970, -300),
    }
    for index, name, default in ((0, "RoomSize", (1200, 1200, 170)), (4, "Route", (1, 0, 0))):
        sources[name] = node(ue.MaterialExpressionVectorParameter, -970, -140 + index * 64,
                             parameter_name=name, default_value=ue.LinearColor(*default, 0),
                             use_custom_primitive_data=True, primitive_data_index=index, group="Room assembly")
    sources["StoneTint"] = node(ue.MaterialExpressionVectorParameter, -970, 370,
                                parameter_name="StoneTint", default_value=ue.LinearColor(0.054, 0.049, 0.069, 1),
                                group="01 Stone")
    sources["WallInsetCm"] = node(ue.MaterialExpressionConstant, -970, 610, r=40)
    for group, settings in CONTROLS.items():
        for order, (name, value, low, high) in enumerate(settings, 1):
            sources[name] = node(ue.MaterialExpressionScalarParameter, -970, 750 + 155*(len(sources)-6),
                                 parameter_name=name, default_value=value, slider_min=low, slider_max=high,
                                 group=group, sort_priority=order)
    inputs = []
    for name in sources:
        pin = ue.CustomInput()
        pin.set_editor_property("input_name", name)
        inputs.append(pin)
    outputs = []
    types = ue.CustomMaterialOutputType
    for name, kind in (("StoneNormal", types.CMOT_FLOAT3), ("StoneRoughness", types.CMOT_FLOAT1)):
        pin = ue.CustomOutput()
        pin.set_editor_property("output_name", name)
        pin.set_editor_property("output_type", kind)
        outputs.append(pin)
    shader = node(ue.MaterialExpressionCustom, -400, 0, inputs=inputs, additional_outputs=outputs,
                  output_type=types.CMOT_FLOAT3, description="Abyss masonry (world cm)", code=SOURCE)
    for name, source in sources.items():
        assert GRAPH.connect_material_expressions(source, "", shader, name), name
    for output, prop in OUTPUTS.items():
        assert GRAPH.connect_material_property(shader, output, prop), output
    specular = node(ue.MaterialExpressionScalarParameter, -390, 510,
                    parameter_name="StoneSpecular", default_value=0.22, group="01 Stone", slider_min=0, slider_max=1)
    assert GRAPH.connect_material_property(specular, "", ue.MaterialProperty.MP_SPECULAR)
    GRAPH.recompile_material(material)
    assert ASSETS.save_loaded_asset(material, False)
    return material


def verify_graph(material):
    assert material and not material.get_editor_property("tangent_space_normal")
    shader = GRAPH.get_material_property_input_node(material, ue.MaterialProperty.MP_BASE_COLOR)
    assert isinstance(shader, ue.MaterialExpressionCustom)
    assert shader.get_editor_property("code").strip() == SOURCE.strip()
    sources = dict(zip(GRAPH.get_material_expression_input_names(shader),
                       GRAPH.get_inputs_for_material_expression(material, shader), strict=True))
    assert isinstance(sources["PositionCm"], ue.MaterialExpressionWorldPosition)
    assert isinstance(sources["CentreCm"], ue.MaterialExpressionObjectPositionWS)
    for name, index in (("RoomSize", 0), ("Route", 4)):
        parameter = sources[name]
        assert parameter.get_editor_property("use_custom_primitive_data")
        assert parameter.get_editor_property("primitive_data_index") == index
    for name in ("StoneTint", "RoomSize", "Route"):
        assert str(sources[name].get_editor_property("parameter_name")) == name
    assert sources["WallInsetCm"].get_editor_property("r") == 40
    for group, settings in CONTROLS.items():
        for name, value, low, high in settings:
            source = sources[name]
            assert str(source.get_editor_property("group")) == group
            assert str(source.get_editor_property("parameter_name")) == name
            assert abs(source.get_editor_property("default_value") - value) < 0.0001
    assert sources["WearAmount"].get_editor_property("default_value") > 0
    assert sources["Relief"].get_editor_property("default_value") > 0
    specular = GRAPH.get_material_property_input_node(material, ue.MaterialProperty.MP_SPECULAR)
    assert str(specular.get_editor_property("parameter_name")) == "StoneSpecular"
    for output, prop in OUTPUTS.items():
        assert GRAPH.get_material_property_input_node(material, prop) == shader
        assert GRAPH.get_material_property_input_node_output_name(material, prop) == output, output
    ue.log("Floor43 graph verified " + material.get_path_name())


def load_floor_instance(parent):
    path = DIRECTORY + "/" + INSTANCE
    if ASSETS.does_asset_exist(path):
        instance = ASSETS.load_asset(path)
    else:
        assert MODE == "Bind"
        instance = ue.AssetToolsHelpers.get_asset_tools().create_asset(
            INSTANCE, DIRECTORY, ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew())
        GRAPH.set_material_instance_parent(instance, parent)
        GRAPH.update_material_instance(instance)
        assert ASSETS.save_loaded_asset(instance, False)
    assert isinstance(instance, ue.MaterialInstanceConstant) and instance.get_editor_property("parent") == parent
    ue.log("Floor43 instance verified " + instance.get_path_name())
    return instance


def bind_modules(material):
    paths = [path.split(".")[0] for path in ASSETS.list_assets("/Game/Blueprints/Expeditions/Rooms")
             if path.startswith(rooms.rooms.ROOM_ROOT)]
    assert len(paths) == 16, paths
    checked = set()
    for suffix in rooms.CARDS:
        catalog = ASSETS.load_asset(rooms.CATALOG_ROOT + suffix)
        assert catalog and not catalog.get_assembly_validation_errors(), suffix
        for row in catalog.templates:
            module = row.module_class
            assert module and module.get_path_name().split(".")[0] in paths, (suffix, module)
            checked.add(module.get_path_name().split(".")[0])
    for path in sorted(paths):
        blueprint = ASSETS.load_asset(path)
        parts = {key.removesuffix("_GEN_VARIABLE"): value
                 for key, value in rooms.rooms.component_templates(blueprint).items()}
        floor = parts["Floor"]
        scale = floor.get_editor_property("relative_scale3d")
        centre = floor.get_editor_property("relative_location")
        assert scale.x == scale.y and scale.x in (12, 18, 24)
        assert centre.x == centre.y == 0 and abs(centre.z + 50*scale.z) < 0.01
        walls = [mesh for key, mesh in parts.items() if "WallCollision" in key or "Jamb" in key and "Collision" in key]
        assert walls, path
        for wall in walls:
            size = wall.get_editor_property("relative_scale3d")
            position = wall.get_editor_property("relative_location")
            inner_face = max(abs(position.x), abs(position.y)) - 50*min(size.x, size.y)
            assert abs(inner_face - (scale.x*50 - 40)) < 0.01, wall
            assert abs(min(size.x, size.y)*100 - 40) < 0.01, wall
        if MODE == "Bind" and floor.get_material(0) != material:
            assert floor.get_material(0).get_name() in ("WorldGridMaterial", NAME), path
            blueprint.modify()
            floor.modify()
            floor.set_material(0, material)
            ue.BlueprintEditorLibrary.compile_blueprint(blueprint)
            assert ASSETS.save_loaded_asset(blueprint, False)
        assert floor.get_material(0) == material, path
        ue.log("Floor43 slot verified " + path)
    ue.log(f"Floor43 verified {len(rooms.CARDS)} catalogs, {len(checked)} referenced classes, {len(paths)} modules")


assert MODE in ("Material", "Bind", "Verify")
path = DIRECTORY + "/" + NAME
asset = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else None
if MODE == "Material":
    asset = author_material(asset)
verify_graph(asset)
if MODE != "Material":
    bind_modules(load_floor_instance(asset))
