"""Install shallow relief on Abyss surfaces without replacing rooted expressions."""
import unreal as ue

graph = ue.MaterialEditingLibrary
normal = ue.MaterialProperty.MP_NORMAL
types = ue.CustomMaterialOutputType
height_pin = "ReliefHeightCm"
code = """
// The projected face UVs and the mesh tangent can point in different directions.
// Solve for the height slope in the rendered tangent frame, including gate motion.
float3 positionCm = GetTranslatedWorldPosition(Parameters);
float3 dx = ddx(positionCm);
float3 dy = ddy(positionCm);
float2 tx = float2(dot(dx, Parameters.TangentToWorld[0]), dot(dx, Parameters.TangentToWorld[1]));
float2 ty = float2(dot(dy, Parameters.TangentToWorld[0]), dot(dy, Parameters.TangentToWorld[1]));
float det = tx.x * ty.y - tx.y * ty.x;
float2 slope = ddx(HeightCm) * float2(ty.y, -ty.x) + ddy(HeightCm) * float2(-tx.y, tx.x);
slope *= sign(det) / max(abs(det), 0.0001);
return normalize(float3(-clamp(slope * Relief, -0.35, 0.35), 1.0));
"""


def install(parent, surface):
    outputs = list(surface.get_editor_property("additional_outputs"))
    if not any(str(pin.get_editor_property("output_name")) == height_pin for pin in outputs):
        height = ue.CustomOutput()
        height.set_editor_property("output_name", height_pin)
        height.set_editor_property("output_type", types.CMOT_FLOAT1)
        surface.set_editor_property("additional_outputs", outputs + [height])

    relief = graph.get_material_property_input_node(parent, normal)
    if not relief:
        strength = graph.create_material_expression(parent, ue.MaterialExpressionScalarParameter, -690, -540)
        strength.set_editor_property("parameter_name", "SurfaceRelief")
        strength.set_editor_property("default_value", 1.0)
        strength.set_editor_property("slider_max", 2.0)
        strength.set_editor_property("group", "03 Relief")
        relief = graph.create_material_expression(parent, ue.MaterialExpressionCustom, -285, -490)
        pins = []
        for name in ("HeightCm", "Relief"):
            pin = ue.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        relief.set_editor_property("inputs", pins)
        relief.set_editor_property("output_type", types.CMOT_FLOAT3)
        assert graph.connect_material_expressions(strength, "", relief, "Relief")
        assert graph.connect_material_property(relief, "", normal)
    else:
        assert isinstance(relief, ue.MaterialExpressionCustom)
        assert list(graph.get_material_expression_input_names(relief)) == ["HeightCm", "Relief"]
    relief.modify()
    assert graph.connect_material_expressions(surface, height_pin, relief, "HeightCm")
    relief.set_editor_property("code", code)


def verify(parent, surface):
    assert parent.get_editor_property("tangent_space_normal")
    relief = graph.get_material_property_input_node(parent, normal)
    assert isinstance(relief, ue.MaterialExpressionCustom)
    source, strength = graph.get_inputs_for_material_expression(parent, relief)
    assert source == surface and str(strength.get_editor_property("parameter_name")) == "SurfaceRelief"
    assert list(graph.get_material_expression_input_names(relief)) == ["HeightCm", "Relief"]
    assert graph.get_input_node_output_names_for_material_expression(relief)[0] == height_pin
    assert any(str(pin.get_editor_property("output_name")) == height_pin
               for pin in surface.get_editor_property("additional_outputs"))
    assert relief.get_editor_property("code").strip() == code.strip()
