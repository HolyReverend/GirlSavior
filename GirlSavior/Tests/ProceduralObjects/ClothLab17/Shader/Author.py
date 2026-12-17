"""ClothLab17 only. Run with the isolated Lab.uproject Python commandlet."""
from pathlib import Path
import math
import struct
import unreal as ue

HERE = Path(__file__).resolve().parent
ROOT = "/Game/Cloth"
assets = ue.EditorAssetLibrary
graph = ue.MaterialEditingLibrary
props = ue.MaterialProperty
tools = ue.AssetToolsHelpers.get_asset_tools()


def bake_weave(path):
    # Tile of alternating warp and weft. RG store tangent slopes, B stores the yarn value.
    size = 256
    image = bytearray(struct.pack("<BBB5xHHHHBB", 0, 0, 2, 0, 0, size, size, 32, 40))
    def height(u, v):
        cross = math.cos(math.pi*u)*math.cos(math.pi*v)
        warp = math.cos(2*math.pi*u)
        weft = math.cos(2*math.pi*v)
        return .25*(warp+weft+cross*(warp-weft)) + .38*abs(cross)
    for j in range(size):
        for i in range(size):
            u, v = (i+.5)/16, (j+.5)/16
            dx = height(u-.04,v)-height(u+.04,v)
            dy = height(u,v-.04)-height(u,v+.04)
            image.extend((round(119+115*height(u,v)), round(128+300*dy), round(128+300*dx), 255))
    path.write_bytes(image)


def import_weave():
    path = HERE / "T_Weave.tga"
    if not assets.does_asset_exist(ROOT+"/T_Weave"):
        bake_weave(path)
        task = ue.AssetImportTask()
        for key, value in dict(filename=str(path), destination_path=ROOT, automated=True, save=True).items():
            task.set_editor_property(key, value)
        tools.import_asset_tasks([task])
    tile = assets.load_asset(ROOT+"/T_Weave")
    assert isinstance(tile, ue.Texture2D)
    tile.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_MASKS)
    tile.set_editor_property("srgb", False)
    assert assets.save_loaded_asset(tile, False)
    return tile


def asset(name, cls, factory):
    path = ROOT+"/"+name
    result = assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(name, ROOT, cls, factory())
    assert isinstance(result, cls), name
    return result


def enum_value(cls, name):
    if hasattr(cls,name): return getattr(cls,name)
    return next(getattr(cls, key) for key in dir(cls) if key.replace("_","") == name.replace("_",""))


BORDER = """
float2 hem = min(UV,1.-UV);
float edge = min(hem.x,hem.y);
float aa = max(.0004,.5*fwidth(edge));
float braid = 1.-smoothstep(.006-aa,.006+aa,abs(edge-.021));
float piping = 1.-smoothstep(.002-aa,.002+aa,abs(edge-.035));
float along = hem.x<hem.y ? UV.y : UV.x;
float stitch = cos(320.*along+860.*edge)*(1.-smoothstep(.002,.012,fwidth(along)));
float3 bullion = float3(.39,.202,.048)*(.89+.11*stitch)*Masks.g;
return Richness*lerp(dye,bullion,saturate(braid+.78*piping+.16*Masks.b));
"""
NAP = """
float2 bias = float2(UV.x+.15*UV.y, UV.y-.16*UV.x);
float tuft = sin(91.*bias.x+1.6*sin(44.*bias.y))*cos(78.*bias.y);
float3 dye = Wine.rgb * Masks.g * (.985+.045*tuft);
"""
FUZZ = """
float grazing = 1.-saturate(abs(dot(normalize(Face),normalize(Eye))));
float sheen = pow(grazing,1.65)*(.94+.06*tuft);
dye += Fuzz*float3(.28,.047,.049)*sheen*Masks.g;
"""
WRINKLES = """
float2 warpedUV = UV + .002*float2(sin(29.*UV.y),sin(35.*UV.x));
float3 yarn = Texture2DSample(Weave,WeaveSampler,warpedUV*6.).rgb;
float rib = sin(81.*UV.x + 23.*UV.y + 3.*sin(18.*UV.y));
float diagonal = sin(44.*UV.x - 63.*UV.y + 2.8*sin(14.*UV.x));
float pinch = smoothstep(.18,.86,abs(2.*UV.y-1.));
"""
WIND = """
float phase = Seconds*2.0943951;
float freeEdge = saturate(Masks.r);
float flagWeight = (Kind>1.5 && Kind<2.5) ? 1. : 0.;
float path = lerp(UV.y,UV.x,flagWeight);
float span = lerp(UV.x,UV.y,flagWeight);
float wave = phase - path*(3.3+4.*flagWeight) - span*2.3;
float drift = sin(wave);
float lift = cos(wave);
"""
GUST = """
float gust = .77+.23*sin(phase-1.4*path);
float ripple = sin(3.*phase-14.*path + 3.2*span + .7*drift);
float flick = sin(6.*phase - 23.*path - 8.*span);
drift = gust*(.86*drift + .48*ripple + freeEdge*.21*flick);
lift = .67*lift+.37*sin(2.*phase-8.*path+4.*span)+freeEdge*.29*flick;
"""
POSE = """
float3 windCm = float3(8.*drift,1.4*lift,2.*abs(drift));
if (Kind>.5) windCm = float3(4.*lift,2.*drift,11.*drift);
if (Kind>1.5) windCm = float3(18.*drift,-3.*abs(drift),8.*lift);
if (Kind>2.5) windCm = float3(5.*drift,4.*lift,3.*abs(drift));
if (Kind>3.5) windCm = freeEdge*float3(7.*drift,17.*lift,4.*abs(drift));
return Amplitude*freeEdge*windCm;
"""
VAT = """
float2 coords = float2(Column.x + Column.y, frac(Seconds/3. + .5/72.));
float3 value = Texture2DSampleLevel(FrameMap,FrameMapSampler,coords,0.).xyz;
"""

def build(key, tile):
    mat = asset("M_"+key, ue.Material, ue.MaterialFactoryNew)
    mat.modify()
    graph.delete_all_material_expressions(mat)
    mat.set_editor_property("two_sided", True)
    model = {"M2":"MSM_CLOTH", "M5":"MSM_TWO_SIDED_FOLIAGE"}.get(key,"MSM_DEFAULT_LIT")
    mat.set_editor_property("shading_model", enum_value(ue.MaterialShadingModel, model))
    mat.set_editor_property("tangent_space_normal", key!="G")
    inputs = []
    checks = []

    def node(cls, x=-1100, y=None, **settings):
        if y is None:
            y = -700+len(inputs)*175
            inputs.append(cls)
        item = graph.create_material_expression(mat, cls, x, y)
        for name, value in settings.items():
            item.set_editor_property(name, value)
        return item

    def scalar(name, value, **settings):
        return node(ue.MaterialExpressionScalarParameter, parameter_name=name, default_value=value, **settings)

    def color(name, r, g, b):
        return node(ue.MaterialExpressionVectorParameter, parameter_name=name, default_value=ue.LinearColor(r,g,b,1))

    def custom(code, y, rough=False, **sources):
        pins = []
        for name in sources:
            pin = ue.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        outputs = []
        if rough:
            output = ue.CustomOutput()
            output.set_editor_property("output_name", "SurfaceRoughness")
            output.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT1)
            outputs.append(output)
        expr = node(ue.MaterialExpressionCustom,-520,y,code=code,inputs=pins,additional_outputs=outputs,
                    output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3)
        for name, source in sources.items():
            assert graph.connect_material_expressions(source, "", expr, name), name
        return expr

    def bind(prop, expr, pin=""):
        assert graph.connect_material_property(expr,pin,prop), (key,prop)
        checks.append((prop,expr))

    masks = node(ue.MaterialExpressionVertexColor)
    if key=="Prop":
        bind(props.MP_BASE_COLOR,custom("return Tint.rgb*Masks.rgb;",0,Tint=color("Tint",1,1,1),Masks=masks))
        bind(props.MP_ROUGHNESS,scalar("Roughness",.68))
    else:
        uv = node(ue.MaterialExpressionTextureCoordinate)
        material = "M1" if key in ("C","D","G") else key
        rough, spec = {"M0":(.84,.18),"M1":(.73,.27),"M2":(.69,.31),
                       "M3":(.34,.48),"M4":(.79,.26),"M5":(.74,.26)}[material]
        args = dict(UV=uv,Masks=masks,Richness=scalar("Richness",1.),BodyRoughness=scalar("Roughness",rough))
        code = NAP
        if material in ("M0","M1"):
            args.update(Face=node(ue.MaterialExpressionPixelNormalWS),Eye=node(ue.MaterialExpressionCameraVectorWS))
        if material=="M0":
            formula = (HERE.parents[2]/"Tests/GalleryVelvet.ush").read_text(encoding="utf-8")
            code = formula.split("return Tint")[0]+"float3 dye = Masks.g*Masks.g*(warp + float3(.16,.015,.022)*rim);\n"
        else:
            args.update(Wine=color("Wine",.156,.0025,.008))
        if material=="M1":
            args.update(Fuzz=scalar("Fuzz",.86))
            code += FUZZ
        elif material=="M2":
            bind(props.MP_SUBSURFACE_COLOR,color("FuzzColor",.51,.092,.073))
            bind(enum_value(props,"MP_CUSTOM_DATA_0"),scalar("Cloth",.69))
        elif material=="M3":
            bind(props.MP_ANISOTROPY,scalar("Anisotropy",.86))
            bind(props.MP_TANGENT,custom("return normalize(float3(1.,.09*sin(17.*UV.y),0.));",480,UV=uv))
        elif material=="M4":
            weave = node(ue.MaterialExpressionTextureObject,texture=tile,sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
            args.update(Weave=weave)
            code += WRINKLES+"dye *= .75+.45*yarn.b+.065*pinch*rib;\n"
            bind(props.MP_NORMAL,custom(WRINKLES+"""
float2 slope = .62*(yarn.rg-.5)+(.32+.68*pinch)*float2(.21*rib+.10*diagonal,.07*rib-.17*diagonal);
return normalize(float3(slope*Relief,1.));
""",480,UV=uv,Weave=weave,Relief=scalar("Relief",1.)))
        elif material=="M5":
            bind(props.MP_SUBSURFACE_COLOR,color("Transmission",.47,.039,.019))
        variation = {"M0":"", "M4":"+.21*(.5-yarn.b)+.043*rib"}.get(material,"+.035*tuft")
        finish = "SurfaceRoughness = lerp(saturate(BodyRoughness"+variation+"),.42,saturate(braid+piping));\n"
        surface = custom(code+BORDER.replace("return Richness",finish+"return Richness"),-250,True,**args)
        bind(props.MP_BASE_COLOR,surface)
        bind(props.MP_ROUGHNESS,surface,"SurfaceRoughness")
        bind(props.MP_SPECULAR,scalar("Specular",spec))
        if key in ("C","D","G"):
            seconds = scalar("Seconds",0.,use_custom_primitive_data=True,primitive_data_index=0)
            if key=="G":
                column = node(ue.MaterialExpressionTextureCoordinate,coordinate_index=1)
                for name, prop, result, y in (("Offsets",props.MP_WORLD_POSITION_OFFSET,"return value;",440),
                                               ("Normals",props.MP_NORMAL,"return normalize(value);",780)):
                    texture = node(ue.MaterialExpressionTextureObjectParameter,parameter_name=name,texture=tile,
                                   sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
                    sampled = custom(VAT+result,y,Column=column,Seconds=seconds,FrameMap=texture)
                    if name=="Normals":
                        # Adjacent grid rows jump by a full row of VAT columns. Interpolate
                        # sampled directions across the face, never their texture addresses.
                        varying = node(ue.MaterialExpressionVertexInterpolator,-280,780)
                        assert graph.connect_material_expressions(sampled,"",varying,"VS")
                        sampled = custom("return normalize(Direction);",1020,Direction=varying)
                    bind(prop,sampled)
            else:
                kind = scalar("Kind",0.,use_custom_primitive_data=True,primitive_data_index=1)
                bind(props.MP_WORLD_POSITION_OFFSET,custom(WIND+(GUST if key=="D" else "")+POSE,460,
                     UV=uv,Masks=masks,Seconds=seconds,Kind=kind,Amplitude=scalar("Amplitude",1.)))
    graph.recompile_material(mat)
    for prop, expr in checks:
        assert graph.get_material_property_input_node(mat,prop)==expr, (key,prop)
    assert assets.save_loaded_asset(mat,False)
    mi = asset("MI_"+key,ue.MaterialInstanceConstant,ue.MaterialInstanceConstantFactoryNew)
    graph.set_material_instance_parent(mi,mat)
    graph.update_material_instance(mi)
    assert mi.get_editor_property("parent")==mat
    assert assets.save_loaded_asset(mi,False)
    ue.log("CLOTH_SAVED "+mi.get_path_name()+" "+model)


if __name__=="__main__":
    project = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())).resolve()
    assert project == HERE.parent/"Lab" and (project/"Lab.uproject").is_file(), project
    assets.make_directory(ROOT)
    weave_tile = import_weave()
    for variant in ("Prop","M0","M1","C","D","G","M2","M3","M4","M5"):
        build(variant,weave_tile)

