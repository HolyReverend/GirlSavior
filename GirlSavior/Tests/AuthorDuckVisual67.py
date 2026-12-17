import unreal as ue

graph = ue.MaterialEditingLibrary
assets = ue.EditorAssetLibrary
props = ue.MaterialProperty
folder = "/Game/Art/Materials/Expeditions/Puzzles"
name = "M_DuckCurse"
path = f"{folder}/{name}"
code = """
float2 p = FaceCm + float2(fmod(Seed,271),fmod(Seed*7,359));
float2 tile = abs(frac(p/13.)-.5);
float variant = fmod(Seed,3);
float groove = variant < 1 ? tile.x+tile.y-.38 : variant < 2 ? max(tile.x,tile.y)-.32 : tile.x-.7*tile.y-.10;
float tooling = step(.49,Kind)*(1-step(.72,Kind))*(1-smoothstep(.03,.095,abs(groove)));
float grain = sin(p.x*.62+sin(p.y*.93))*cos(p.y*.47+sin(p.x*.19));
float shade = .21 + .79*saturate(dot(Face,normalize(float3(-.25,-.36,.9))));
float edge = pow(1-saturate(dot(Face,Eye)),3);
float cue = step(.995,Kind);
float patch = sin(.084*p.x+sin(.112*p.y))*sin(.054*p.y+.2*sin(.33*p.x));
float wear = 1 + .087*grain + .105*patch - .35*tooling;
// Compensate for the expedition camera exposure. Keep a warm inlay against deeper recesses.
float plumage = step(.90,Kind);
float metal = step(.49,Kind)*(1-plumage);
float level = lerp(.113,.17,metal);
level = lerp(level,.195,plumage);
float3 bounce = lerp(float3(.82,.78,.85),float3(1,.87,.72),shade);
float3 diffuse = Palette * level * bounce * shade * wear * (1-.42*edge);
float3 enamel = Palette * float3(.46,.305,.22);
return lerp(diffuse,enamel,cue);
"""
write = "-WriteDuckVisual67" in ue.SystemLibrary.get_command_line()
material = assets.load_asset(path) if assets.does_asset_exist(path) else None
if not material and write:
    material = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
assert isinstance(material, ue.Material), path

surface = graph.get_material_property_input_node(material, props.MP_EMISSIVE_COLOR)
if write:
    material.modify()
    material.set_editor_property("shading_model",ue.MaterialShadingModel.MSM_UNLIT)
    if not surface:
        def node(cls, x, y, **settings):
            expr = graph.create_material_expression(material, cls, x, y)
            for key, value in settings.items():
                expr.set_editor_property(key, value)
            return expr

        vertex = node(ue.MaterialExpressionVertexColor, -850, 160)
        sources = {
            "Face": (node(ue.MaterialExpressionPixelNormalWS,-850,-340),""),
            "Eye": (node(ue.MaterialExpressionCameraVectorWS,-850,-180),""),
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
        assert graph.connect_material_property(surface, "", props.MP_EMISSIVE_COLOR)
    surface.modify()
    surface.set_editor_property("code", code)
    graph.recompile_material(material)
    assert assets.save_loaded_asset(material, False)
assert surface.get_editor_property("code").strip() == code.strip()
assert material.get_editor_property("shading_model") == ue.MaterialShadingModel.MSM_UNLIT
mic_path = folder+"/MI_DuckCurse"
if write and not assets.does_asset_exist(mic_path):
    mic = ue.AssetToolsHelpers.get_asset_tools().create_asset("MI_DuckCurse",folder,ue.MaterialInstanceConstant,ue.MaterialInstanceConstantFactoryNew())
    graph.set_material_instance_parent(mic,material)
    assert assets.save_loaded_asset(mic,False)
mic = assets.load_asset(mic_path)
assert mic.get_editor_property("parent") == material
ue.log("GS67_DUCK_VISUAL_VERIFIED")
