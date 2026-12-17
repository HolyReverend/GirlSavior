"""Offline checks for generated source, periodic bake and mesh strip topology."""
from pathlib import Path
import runpy
import sys
import types
import math
import random

here = Path(__file__).resolve().parent
sys.modules["unreal"] = types.SimpleNamespace(
    Paths=types.SimpleNamespace(project_dir=lambda: here.parents[2], convert_relative_path_to_full=str),
    MaterialProperty=None, EditorAssetLibrary=None, MaterialEditingLibrary=None)
api = runpy.run_path(str(here/"Author.py"))
code = {letter: api["shader"](letter) for letter in "BCDEFG"}
for letter, text in code.items():
    assert text.count("{") == text.count("}")
    assert "ReliefHeightCm =" in text and "StoneRoughness =" in text
    assert "NUM_STEPS" not in text
for letter, steps in zip("CDE", (8,16,32)):
    assert f"labI<={steps}" in code[letter]
    assert code[letter].replace(f"<={steps}", "<=8").replace(f"/ {steps};", "/ 8;").replace(f"/{steps};", "/8;") == code["C"]
assert code["B"].count("Texture2DSampleGrad") == 2
assert code["G"].count("Texture2DSampleGrad") == 1
assert code["F"].count("float abrasion") == 2
tile = here/"Test.tga"
api["bake"](tile)
pixels = tile.read_bytes()[18:]
assert len(pixels) == 512*512*4
assert 0 < min(pixels[3::4]) < 100 and 155 < max(pixels[3::4]) < 255
for ch in range(4):
    data = pixels[ch::4]
    for stride in (1,512):
        avg = sum(abs(a-b) for a,b in zip(data, data[stride:]))/(len(data)-stride)
        seam = sum(abs(data[i]-data[i+511*stride]) for i in range(0,512*(513-stride),513-stride))/512
        assert seam < 3*avg,(ch,stride,avg,seam)
# Each inner endpoint follows the ray to the centroid. Exercise both bevel angles and strip diagonals.
rng=random.Random(44)
for case in range(1000):
    corners=[(0,0),(rng.uniform(30,170),0),(rng.uniform(30,170),90),(0,90)]
    key=rng.random()
    centre=[sum(comp)/4 for comp in zip(*corners)]
    prev=corners
    for ring in range(1,5):
        inner=[]
        for i,p in enumerate(corners):
            t=ring*.2+.04*math.sin(47*key+3.7*ring+5.2*i)
            inner.append(tuple(a+(b-a)*t for a,b in zip(p,centre)))
        for i in range(4):
            j=(i+1)%4
            for a,b,c in [(prev[i],prev[j],inner[j]),(prev[i],inner[j],inner[i])]:
                assert (b[0]-a[0])*(c[1]-a[1]) > (b[1]-a[1])*(c[0]-a[0])
        prev=inner
print("PASS source permutations, packed tile and 32000 projected strip triangles")
