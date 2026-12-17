"""WallLab only. UE Python commandlet in isolated clone. No production writes."""
from pathlib import Path
import math
import random
import struct
import unreal as ue

project = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
folder = "/Game/WallLab"
original = "/Game/Art/Materials/Expeditions/"
assets = ue.EditorAssetLibrary
graph = ue.MaterialEditingLibrary
prop = ue.MaterialProperty
source = (project / "Tests/AbyssWall.ush").read_text(encoding="utf-8")
noise, body = source.split("FAshlar stone;")
body = body.replace("return saturate(pigment * tone);", "layerRGB = saturate(pigment * tone);")


def bake(path):
    # Lattice periods are integer vectors across the 256 cm tile, even for skewed layers.
    rng = random.Random(971)
    def lattice(n):
        values = [[rng.random() for _ in range(n)] for _ in range(n)]
        def sample(x, y):
            i, j = math.floor(x), math.floor(y)
            u, v = x-i, y-j
            u, v = u*u*(3-2*u), v*v*(3-2*v)
            a, b = values[j % n], values[(j+1) % n]
            l, r = i % n, (i+1) % n
            return (a[l]*(1-u)+a[r]*u)*(1-v)+(b[l]*(1-u)+b[r]*u)*v
        return sample

    macro, vein, tool, speck = [lattice(n) for n in (5, 16, 40, 128)]
    data = bytearray(struct.pack("<BBB5xHHHHBB", 0, 0, 2, 0, 0, 512, 512, 32, 40))
    for j in range(512):
        y = (j+.5)/512
        for i in range(512):
            x = (i+.5)/512
            m = macro(5*x, 5*y)
            g = vein(16*(x+y), 16*y)
            u, v = x + 5.5*(g-.5)/256, y + (3.5*(g-.5)+4*(m-.5))/256
            s = tool(40*u, 80*v-40*u)
            f = speck(128*(u-v), 128*v)-.5
            h = .50 + .46*(g-.5) + .25*(s-.5) + .09*f
            data.extend((round(255*s), round(255*g), round(255*m), round(255*h)))
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


def tile_asset():
    path = project / "Saved/WallLab17/Art/T_Ashlar.tga"
    if not assets.does_asset_exist(folder+"/T_Ashlar"):
        bake(path)
        task = ue.AssetImportTask()
        for name, value in dict(filename=str(path), destination_path=folder, automated=True, save=True).items():
            task.set_editor_property(name, value)
        ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    tile = assets.load_asset(folder+"/T_Ashlar")
    assert isinstance(tile, ue.Texture2D)
    tile.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_MASKS)
    tile.set_editor_property("srgb", False)
    assert assets.save_loaded_asset(tile, False)
    return tile


basis = """
float3 labDx = ddx(GetTranslatedWorldPosition(Parameters));
float3 labDy = ddy(GetTranslatedWorldPosition(Parameters));
float2 labUx = ddx(FaceCm), labUy = ddy(FaceCm);
float labDet = labUx.x*labUy.y-labUx.y*labUy.x;
float labInv = sign(labDet)/max(abs(labDet),1.e-6);
float3 labU = (labDx*labUy.y-labDy*labUx.y)*labInv;
float3 labV = (labDy*labUx.x-labDx*labUy.x)*labInv;
float3 labEye = Parameters.CameraVector;
float2 labRay = float2(dot(labEye,labU),dot(labEye,labV)) /
    max(.3,abs(dot(labEye,cross(labU,labV))));
labRay *= 2.4 * smoothstep(.18,.4,Masks.b) * detail;
float2 labUV = p/256.;
float2 labDU = labUx/256., labDV = labUy/256.;
"""
bump = """
float labHeight = Texture2DSampleGrad(Ashlar,AshlarSampler,labUV,labDU,labDV).a;
p += labRay * (labHeight-.5);
"""
pom = """
float labPrev = 1., labDepth = 1.;
bool labOpen = true;
[loop] for (int labI=1; labI<=NUM_STEPS; ++labI)
{
    float labT = float(labI) / NUM_STEPS;
    float2 labAt = labUV + labRay*(.5-labT)/256.;
    float labGap = 1.-labT-Texture2DSampleGrad(Ashlar,AshlarSampler,labAt,labDU,labDV).a;
    if (labOpen && labGap<=0.)
    {
        labDepth = (labI-1 + labPrev/max(1.e-6,labPrev-labGap))/NUM_STEPS;
        labOpen = false;
    }
    labPrev = labGap;
}
p += labRay * (.5-labDepth);
"""
packed = """
float4 labPacked = Texture2DSampleGrad(Ashlar,AshlarSampler,p/256.,ddx(FaceCm)/256.,ddy(FaceCm)/256.);
float large = labPacked.r, grain = labPacked.g, stroke = labPacked.b;
float2 bedding = float2(.8*p.x + .6*p.y, -.6*p.x + .8*p.y);
float fineWeight = 1.0 - smoothstep(.45, 1.65, pixel);
float fleck = clamp((labPacked.a-.5-.46*(grain-.5)-.25*(stroke-.5))/.09,-.5,.5)*fineWeight;
"""


def shader(letter):
    start = noise + "FAshlar stone;\nfloat3 layerRGB;\n"
    if letter == "F":
        secondary = body.replace("float2 p = FaceCm", "float2 p = float2(-FaceCm.y,FaceCm.x)*1.32 + 47.")
        secondary = secondary.replace("StoneTint.rgb", "(StoneTint.rgb*float3(.64,.73,.85))")
        secondary = secondary.replace("BaseRoughness +", "BaseRoughness - .14 +")
        return start+"{"+body+"""
float3 firstRGB = layerRGB;
float firstHeight = ReliefHeightCm, firstRough = StoneRoughness;
float labMix = .68*smoothstep(.22,.74,large*.7 + grain*.3 + foot*.15);
{
""" + secondary + """
}
ReliefHeightCm = lerp(firstHeight, ReliefHeightCm, labMix);
StoneRoughness = lerp(firstRough, StoneRoughness, labMix);
return lerp(firstRGB,layerRGB,labMix);
}
"""
    offset = "" if letter=="G" else basis + (bump if letter=="B" else pom.replace("NUM_STEPS",dict(C="8",D="16",E="32")[letter]))
    result = body[:body.index("float large =")] + offset + packed + body[body.index("float2 cell ="):]
    return start + result + "\nreturn layerRGB;"


def copy_asset(src, dst):
    path = folder+"/"+dst
    return assets.load_asset(path) if assets.does_asset_exist(path) else assets.duplicate_asset(original+src, path)


def build(letter, tile):
    mat = copy_asset("M_AbyssWall", "M_"+letter)
    mat.modify()
    stone = graph.get_material_property_input_node(mat, prop.MP_BASE_COLOR)
    stone.modify()
    if letter != "F" and "Ashlar" not in graph.get_material_expression_input_names(stone):
        tex = graph.create_material_expression(mat, ue.MaterialExpressionTextureObject, -1050, -690)
        tex.set_editor_property("texture", tile)
        tex.set_editor_property("sampler_type", ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
        pin = ue.CustomInput()
        pin.set_editor_property("input_name", "Ashlar")
        stone.set_editor_property("inputs", list(stone.get_editor_property("inputs"))+[pin])
        assert graph.connect_material_expressions(tex, "", stone, "Ashlar")
    stone.set_editor_property("code", shader(letter))
    graph.recompile_material(mat)
    assert graph.get_material_property_input_node(mat, prop.MP_ROUGHNESS) == stone
    assert graph.get_material_property_input_node(mat, prop.MP_OPACITY_MASK)
    assert graph.get_material_property_input_node(mat, prop.MP_NORMAL)
    assert assets.save_loaded_asset(mat, False)
    mi = copy_asset("MI_AbyssWall", "MI_"+letter)
    graph.set_material_instance_parent(mi, mat)
    graph.update_material_instance(mi)
    assert mi.get_editor_property("parent") == mat
    assert assets.save_loaded_asset(mi,False)
    ue.log("WALL_LAB_SAVED "+letter)


if __name__ == "__main__":
    assert (project/"Lab.uproject").is_file(), project
    assets.make_directory(folder)
    tile = tile_asset()
    for letter in "GBCDEF":
        build(letter, tile)
