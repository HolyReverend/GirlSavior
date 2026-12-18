"""Unreal Python commandlet. Preserve the puzzle finish, adding a local height cut for Camp arches."""
import unreal as ue

assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
graph = ue.MaterialEditingLibrary
path = "/Game/Art/Materials/Camp/M_CampMasonry"
source = "/Game/Art/Materials/Expeditions/Puzzles/M_AbyssPuzzleSurface"
mat = assets.load_asset(path) if assets.does_asset_exist(path) else assets.duplicate_asset(source, path)
assert isinstance(mat, ue.Material)
mat.modify()
mat.set_editor_property("blend_mode", ue.BlendMode.BLEND_MASKED)
mask = ue.MaterialProperty.MP_OPACITY_MASK
shadow = graph.get_material_property_input_node(mat, mask)
if not shadow:
    def node(cls, x, y, **settings):
        expr = graph.create_material_expression(mat, cls, x, y)
        for key, value in settings.items():
            expr.set_editor_property(key, value)
        return expr

    sources = {
        "PositionCm": node(ue.MaterialExpressionWorldPosition, -950, 710),
        "BaseZ": node(ue.MaterialExpressionScalarParameter, -950, 930, parameter_name="CampBaseZ", default_value=0),
        "Fade": node(ue.MaterialExpressionScalarParameter, -950, 1150, parameter_name="ForegroundFade", default_value=0),
    }
    inputs = []
    for name in sources:
        pin = ue.CustomInput()
        pin.set_editor_property("input_name", name)
        inputs.append(pin)
    cut = node(ue.MaterialExpressionCustom, -600, 760, inputs=inputs,
               output_type=ue.CustomMaterialOutputType.CMOT_FLOAT1)
    for name, expr in sources.items():
        assert graph.connect_material_expressions(expr, "", cut, name)
    shadow = node(ue.MaterialExpressionShadowReplace, -300, 760)
    assert graph.connect_material_expressions(cut, "", shadow, "Default")
    assert graph.connect_material_expressions(node(ue.MaterialExpressionConstant, -520, 1080, r=1), "", shadow, "Shadow")
    assert graph.connect_material_property(shadow, "", mask)
else:
    cut, = [expr for expr in graph.get_inputs_for_material_expression(mat, shadow)
            if isinstance(expr, ue.MaterialExpressionCustom)]
cut.modify()
cut.set_editor_property("code", """
float2 pixel = floor(Parameters.SvPosition.xy);
float threshold = frac(52.982 * frac(dot(pixel, float2(.06711056, .00583715))));
float remaining = 1.0 - saturate(Fade);
float cutCm = 48.0 + 446.0 * remaining * remaining;
return step(PositionCm.z - BaseZ, cutCm + 12.0 * (threshold - .5));
""")
graph.recompile_material(mat)
assert assets.save_loaded_asset(mat, False)
assert graph.get_material_property_input_node(mat, mask) == shadow
ue.log("CAMP MASONRY PASS")
