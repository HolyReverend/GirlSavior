"""Run UE Python with -WriteSlimeMaterial to create the sticky slime lit finish and instance."""
from pathlib import Path
import unreal as ue

assets = ue.EditorAssetLibrary
graph = ue.MaterialEditingLibrary
props = ue.MaterialProperty
folder = "/Game/Art/Materials/Expeditions/Puzzles"
write = "-WriteSlimeMaterial" in ue.SystemLibrary.get_command_line()
source = Path(__file__).with_name("AbyssPuzzleSurface.ush").read_text(encoding="utf-8")
assert "float3 base = lerp" in source
code = source.split("float3 base = lerp", 1)[0] + """
// Alpha .05 masonry, .16 print, .36 wood, .60 bronze, .80 syrup, 1 signal.
// Local low frequency eddies and narrow runnels break up the Torch reflection.
float flow = finish.Noise(p/87.0);
float2 bent = p + float2(37*flow+8*patch,16*flow-5*patch);
float vein = finish.Noise(bent*float2(.019,.046) + .47*patch);
float curl = abs(vein-.5);
float film = (1-smoothstep(.01,.085,curl))*smoothstep(.38,.82,patch);
float flecks = smoothstep(.70,.92,grain)*detail;
// The normal Torch at contact is strong enough to clip an ordinary yellow albedo.
// Keep a deep, green-biased centre. Reserve the high reflectance for the raised meniscus.
float lip = smoothstep(.19,.52,Palette.r);
float3 resin = Palette * lerp(float3(.55,.96,1.42),float3(.88,1.06,1.35),lip)
             * (.58+.58*patch+.28*grain) + float3(.045,.037,.012)*(film+.32*flecks);
// Use the deformed normal to track moving crests and curved bubble shoulders.
float grazing = 1-saturate(dot(normalize(SurfaceNormal), normalize(ToEye)));
float rim = smoothstep(.34,.87,grazing);
float strand = 1-smoothstep(.018,.074,abs(vein-.46-.14*flow));
float filigree = strand*smoothstep(.39,.73,flow);
float3 amber = float3(.60,.42,.095);
resin = resin*(.77+.40*flow) + amber*(.16*filigree+.25*rim+.17*lip*film)*Crest;
// Within the syrup band, alpha 204..227 encodes an interpolated pressure falloff.
// Narrow shoulders ride the coarse physical wave without drawing a hard circular outline.
float pressure = saturate((Kind*255.-204.)/23.)*glass;
float swell = pressure + .038*(vein-.5)*saturate(pressure*10);
float waveA = 1-smoothstep(.011,.041,abs(swell-.58));
float waveB = 1-smoothstep(.009,.034,abs(swell-.32));
float shoulder = (waveA+.64*waveB)*smoothstep(.17,.70,.50*patch+.50*grain);
float trough = smoothstep(.60,.78,swell) + .52*(1-smoothstep(.024,.081,abs(swell-.39)));
resin = resin*(1-.63*saturate(trough)) + amber*.43*shoulder;
float printMask = step(.12,Kind)*(1-step(.25,Kind));
float3 dry = Palette * tone * lerp(float3(1,1,1),float3(.51,.43,.33),dirt*Grime);
float dryScale = Kind < .12 ? Masonry : Kind < .25 ? Prints : wood > .5 ? Timber : Bronze;
PuzzleRoughness = lerp(clamp(.86-.18*metal-.14*rub+.1*dirt,.55,.98),
                        clamp(Viscosity+.13*(vein-.5)+.03*grain-.08*film-.05*lip-.05*rim,.255,.55),glass);
PuzzleMetallic = metal*.035;
PuzzleSpec = lerp(.003,WetSpecular*(.44+.48*lip+.58*rim+.24*strand)*(1-.68*saturate(trough)),glass);
// Simulate light leaking through the curled wet edge on the unlit side.
float roll = (1-smoothstep(.38,.93,SurfaceNormal.z))*glass;
PuzzleGlow = Palette * inlay * InlayBrightness + amber*(.052*roll+.064*shoulder);
dry *= 1-printMask*.42*smoothstep(.57,.8,grain);
return lerp(dry*dryScale,resin*Syrup,glass)*(1-inlay);
"""
defaults = {"Masonry": .045, "Prints": .059, "Timber": .095, "Bronze": .065,
            "Grime": .78, "Syrup": .022, "WetSpecular": .021, "Viscosity": .37, "Crest": .85,
            "InlayBrightness": 1.5}
outputs = {"return": props.MP_BASE_COLOR, "PuzzleRoughness": props.MP_ROUGHNESS,
           "PuzzleSpec": props.MP_SPECULAR, "PuzzleMetallic": props.MP_METALLIC, "PuzzleGlow": props.MP_EMISSIVE_COLOR}
def get_asset(name, cls, factory):
    path = f"{folder}/{name}"
    if assets.does_asset_exist(path):
        result = assets.load_asset(path)
    else:
        assert write, path
        result = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, cls, factory())
    assert isinstance(result, cls), path
    return result

material = get_asset("M_StickySlime", ue.Material, ue.MaterialFactoryNew)
def node(cls, x, y, **settings):
    expr = graph.create_material_expression(material, cls, x, y)
    for key, value in settings.items():
        expr.set_editor_property(key, value)
    return expr

if write:
    material.modify()
    graph.delete_all_material_expressions(material)
    vertex = node(ue.MaterialExpressionVertexColor, -850, 150)
    sources = {
        "SurfaceNormal": (node(ue.MaterialExpressionPixelNormalWS, -1120, -180), ""),
        "ToEye": (node(ue.MaterialExpressionCameraVectorWS, -1120, 0), ""),
        "FaceCm": (node(ue.MaterialExpressionTextureCoordinate, -850, 0), ""),
        "Palette": (vertex, "RGB"), "Kind": (vertex, "A"),
        "Seed": (node(ue.MaterialExpressionScalarParameter, -850, 350, parameter_name="FinishSeed",
                      use_custom_primitive_data=True, primitive_data_index=0), ""),
    }
    for i, (name, value) in enumerate(defaults.items()):
        sources[name] = (node(ue.MaterialExpressionScalarParameter, -850, 550+170*i,
                              parameter_name=name, default_value=value, group="Slime"), "")
    pins = []
    for label in sources:
        pin = ue.CustomInput()
        pin.set_editor_property("input_name", label)
        pins.append(pin)
    surface = node(ue.MaterialExpressionCustom, -440, 0, inputs=pins,
                   output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3, code=code)
    extra = []
    for label in list(outputs)[1:]:
        pin = ue.CustomOutput()
        pin.set_editor_property("output_name", label)
        pin.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT3
                                if label == "PuzzleGlow" else ue.CustomMaterialOutputType.CMOT_FLOAT1)
        extra.append(pin)
    surface.set_editor_property("additional_outputs", extra)
    for label, (source_node, output) in sources.items():
        assert graph.connect_material_expressions(source_node, output, surface, label), label
    for label, prop in outputs.items():
        assert graph.connect_material_property(surface, label, prop), label
    graph.recompile_material(material)
    assert assets.save_loaded_asset(material, False)

instance = get_asset("MI_StickySlime", ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew)
if write and not instance.get_editor_property("parent"):
    graph.set_material_instance_parent(instance, material)
    assert assets.save_loaded_asset(instance, False)
assert instance.get_editor_property("parent") == material
surface = graph.get_material_property_input_node(material, props.MP_BASE_COLOR)
assert surface.get_editor_property("code").strip() == code.strip()
for label, prop in outputs.items():
    assert graph.get_material_property_input_node(material, prop) == surface
    assert graph.get_material_property_input_node_output_name(material, prop) == label
names = graph.get_material_expression_input_names(surface)
nodes = dict(zip(names, graph.get_inputs_for_material_expression(material, surface), strict=True))
pins = dict(zip(names, graph.get_input_node_output_names_for_material_expression(surface), strict=True))
assert nodes["Seed"].get_editor_property("use_custom_primitive_data")
assert nodes["Seed"].get_editor_property("primitive_data_index") == 0
assert nodes["FaceCm"].get_editor_property("coordinate_index") == 0
assert nodes["Palette"] == nodes["Kind"] and pins["Palette"] == "RGB" and pins["Kind"] == "A"
for name, value in defaults.items():
    assert abs(nodes[name].get_editor_property("default_value") - value) < 1.e-5
ue.log("GS65_SLIME_MATERIAL_VERIFIED")
