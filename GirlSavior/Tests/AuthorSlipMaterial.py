"""Run UE Python with -WriteSlipMaterial to create the polished stone lit finish and instance."""
from pathlib import Path
import unreal as ue

assets = ue.EditorAssetLibrary
graph = ue.MaterialEditingLibrary
props = ue.MaterialProperty
folder = "/Game/Art/Materials/Expeditions/Traps"
write = "-WriteSlipMaterial" in ue.SystemLibrary.get_command_line()
source = Path(__file__).with_name("AbyssPuzzleSurface.ush").read_text(encoding="utf-8")
assert "float3 base = lerp" in source
code = source.split("float3 base = lerp", 1)[0] + """
// Alpha selects dry paving, bronze tooling, polished stone or transient inlay.
float2 abrasionUV = FaceCm * float2(.012,.43) + float2(fmod(Seed*11,179),fmod(Seed*3,191));
float drag = smoothstep(.60,.9,finish.Noise(abrasionUV)) * (1-smoothstep(1,5,footprint));
float stain = finish.Noise(FaceCm/87+fmod(Seed*13,211));
float2 stamp = abs(frac((FaceCm+fmod(Seed*17,149))/32+.5)-.5);
float pattern = fmod(floor(Seed/7),3);
float chisel = pattern < 1 ? stamp.x+stamp.y-.34 :
               pattern < 2 ? max(stamp.x,stamp.y)-.27 : abs(stamp.y-.7*stamp.x)-.12;
float engraved = metal*(1-smoothstep(.024,.068,abs(chisel)))*(1-smoothstep(1.2,3.8,footprint));
float3 dry = Palette*lerp(float3(.82,.96,1.21),float3(.74,.92,1.26),metal)*lerp(Masonry,Bronze,metal)*tone*(1-Grime*(.24*dirt+.22*stain))*(1-Engraving*engraved);
// Keep the dark stone chroma stable in the linear toe of the 8-bit sRGB G-buffer.
// Each wear step moves RGB together. Grain stays locked to stone and fades when undersampled.
float grit = (finish.Noise(p*1.05)-.5)*(1-smoothstep(.55,1.55,footprint));
float wear = (.95+.07*patch+.055*stain+.115*drag-.16*pit+.19*grit);
float toneStep = floor(5*Palette.g*wear/.255+.5);
float3 polished = max(0,toneStep+float3(-2,0,4))*(Slate/(.006*12.92*255));
float brakeCut = metal*smoothstep(.38,.47,Palette.b);
dry *= 1-.40*brakeCut;
WaterNormal = float3(0,0,1);
PuzzleMetallic = .027*metal;
PuzzleGlow = Palette*inlay*InlayBrightness;
PuzzleRoughness = .91-.24*metal-.1*rub;
PuzzleSpec = .0004+.003*metal;
[branch] if (glass > .5)
{
// Use local centimetres so the water rotates with the room. A thin film follows the slabs.
// Crossed wave trains bend the reflection, with a slow eddy where water meets the border.
float2 flow = FaceCm+float2(fmod(Seed,153),fmod(Seed*5,187));
float swell = finish.Noise(flow/55+Seconds*float2(.055,-.032));
float2 phase = float2(dot(flow,float2(.089,.043)),dot(flow,float2(-.063,.147)))+
               float2(1.43,-1.89)*Seconds+5*swell+1.3*patch;
float2 wave = sin(phase)+.31*sin(phase.yx*2.47+phase*.26);
float2 margins = float2(HalfX,HalfY)-abs(FaceCm);
float bank = min(margins.x,margins.y);
float edgePool = 1-smoothstep(12,40,bank+14*(patch-.5));
float shore = (1-smoothstep(1.2,3.8,abs(bank-18-8*(swell-.5)-2*wave.x)))*smoothstep(.26,.64,patch);
// Rain strikes are staggered per cell. Fade before the expanding crest reaches the seam.
float2 cellUV = flow/211;
float2 id = floor(cellUV);
float strike = finish.Hash(id+93);
float cycle = Seconds*.155+strike;
float age = min(1,frac(cycle)*2.7);
float2 hit = floor(cycle)+id;
float2 radial = (frac(cellUV)-.28-.44*float2(finish.Hash(hit+9),finish.Hash(hit-21)))*211;
float distanceCm = length(radial);
float crest = distanceCm-(4+age*(33+17*strike))+2.7*(patch-.5)+.78*wave.y;
float envelope = smoothstep(0,.1,age)*(1-smoothstep(.22,.96,age));
float rings = (1-smoothstep(.55,2.4,abs(crest))+.31*(1-smoothstep(.35,1.9,abs(crest+9))))*envelope;
rings *= .29+.71*smoothstep(.21,.76,patch);
float2 slope = .038*wave*(1+.6*edgePool)+radial/max(1,distanceCm)*(.105*rings);
WaterNormal = normalize(float3(glass*RippleStrength*slope,1));
PuzzleRoughness = lerp(.91-.24*metal-.1*rub,clamp(Polish+.053*(stain-.5)+.025*drag-.045*edgePool+.018*wave.x,.16,.43),glass);
PuzzleSpec = lerp(.0004+.003*metal,Reflection*(.81+.28*patch+.18*drag),glass);
float sheen = (.002*edgePool+.018*shore)*smoothstep(.24,.74,swell)+.036*rings;
PuzzleGlow = float3(.39,.75,.93)*sheen*WaterGlint;
}
return lerp(dry,polished,glass)*(1-inlay);
"""
defaults = {"Masonry": .041, "Bronze": .044, "Slate": .006, "Polish": .225,
            "Engraving": .38, "Reflection": .009, "RippleStrength": 1., "WaterGlint": 1., "Grime": .78, "InlayBrightness": 1.65}
outputs = {"return": props.MP_BASE_COLOR, "PuzzleRoughness": props.MP_ROUGHNESS,
           "PuzzleSpec": props.MP_SPECULAR, "PuzzleMetallic": props.MP_METALLIC, "PuzzleGlow": props.MP_EMISSIVE_COLOR,
           "WaterNormal": props.MP_NORMAL}
def get_asset(name, cls, factory):
    path = f"{folder}/{name}"
    if assets.does_asset_exist(path):
        result = assets.load_asset(path)
    else:
        assert write, path
        result = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, cls, factory())
    assert isinstance(result, cls), path
    return result

material = get_asset("M_SlipperyFloor", ue.Material, ue.MaterialFactoryNew)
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
        "Seconds": (node(ue.MaterialExpressionTime, -1130, 0), ""),
        "HalfX": (node(ue.MaterialExpressionScalarParameter, -1130, 210, parameter_name="WetHalfX",
                       use_custom_primitive_data=True, primitive_data_index=1), ""),
        "HalfY": (node(ue.MaterialExpressionScalarParameter, -1130, 420, parameter_name="WetHalfY",
                       use_custom_primitive_data=True, primitive_data_index=2), ""),
        "FaceCm": (node(ue.MaterialExpressionTextureCoordinate, -850, 0), ""),
        "Palette": (vertex, "RGB"), "Kind": (vertex, "A"),
        "Seed": (node(ue.MaterialExpressionScalarParameter, -850, 350, parameter_name="FinishSeed",
                      use_custom_primitive_data=True, primitive_data_index=0), ""),
    }
    for i, (name, value) in enumerate(defaults.items()):
        sources[name] = (node(ue.MaterialExpressionScalarParameter, -850, 550+170*i,
                              parameter_name=name, default_value=value, group="Slip"), "")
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
                                if label in ("PuzzleGlow", "WaterNormal") else ue.CustomMaterialOutputType.CMOT_FLOAT1)
        extra.append(pin)
    surface.set_editor_property("additional_outputs", extra)
    for label, (source_node, output) in sources.items():
        assert graph.connect_material_expressions(source_node, output, surface, label), label
    for label, prop in outputs.items():
        assert graph.connect_material_property(surface, label, prop), label
    graph.recompile_material(material)
    assert assets.save_loaded_asset(material, False)

instance = get_asset("MI_SlipperyFloor", ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew)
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
for index, label in enumerate(("HalfX", "HalfY"), 1):
    assert nodes[label].get_editor_property("use_custom_primitive_data")
    assert nodes[label].get_editor_property("primitive_data_index") == index
assert isinstance(nodes["Seconds"], ue.MaterialExpressionTime)
assert nodes["FaceCm"].get_editor_property("coordinate_index") == 0
assert nodes["Palette"] == nodes["Kind"] and pins["Palette"] == "RGB" and pins["Kind"] == "A"
for name, value in defaults.items():
    assert abs(nodes[name].get_editor_property("default_value") - value) < 1.e-5
ue.log("GS66_SLIP_MATERIAL_VERIFIED")
