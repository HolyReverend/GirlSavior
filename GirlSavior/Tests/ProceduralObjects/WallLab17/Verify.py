from pathlib import Path
import struct,hashlib,zipfile,sys,json,math,re
a=Path(__file__).parent
doc=a.parents[2]/'Docs/Technical/AbyssWalls/ReliefExperiment.md'
src=a.parents[1]
for n in ('GirlSaviorAbyssWallGeometry.cpp','GirlSaviorAbyssWallGeometry.h'):
 assert (src/'Source/GirlSavior/Expeditions/Rooms'/n).read_bytes()==(a/'Lab/Source/Lab/Expeditions/Rooms'/n).read_bytes()
assert (src/'Tests/AbyssWall.ush').read_bytes()==(a/'Lab/Tests/AbyssWall.ush').read_bytes()
assert (a/'Lab/Source/Lab/WallDetail.inl').read_bytes()==(a/'Art/WallDetail.inl').read_bytes()
d=json.loads((a/'Results.json').read_text(encoding="utf-8"))
assert len(d['runs'])==10 and len(d['series'])==3
from PIL import Image
for v in d['variants']:
 key=v['id']
 assert (a/'Photo'/key/'Exit.txt').read_text().strip()=='0'
 assert (a/'Animation1'/key/'Exit.txt').read_text().strip()=='0'
 log=(a/'Photo'/key/'Game.log').read_text(encoding='utf-8-sig',errors='replace')
 cameras=re.findall('WALLSHOT (.+?) ram=',log)
 assert cameras==d['cameras'],(key,cameras)
 assert not re.search(r'Fatal error|Failed to compile Material|Failed to find object',log)
 assert all("LogEnhancedInput:" in l for l in log.splitlines() if 'Error: ' in l)
 for i in range(4):
    p=a/f'Images/{key}-{i}.png'
    with Image.open(p) as im:assert im.size==(2560,1440);im.verify()
 for i in range(72):
    p=a/f'Motion/{key}-{i:02}.jpg'
    with Image.open(p) as im:assert im.size==(1280,720);im.verify()
 assert len(set(hashlib.sha256((a/f'Motion/{key}-{i:02}.jpg').read_bytes()).digest() for i in range(72)))>=70
for l in re.findall(r'\]\(([^)]+)\)',doc.read_text(encoding='utf-8')):
 if not l.startswith('http'):assert (doc.parent/l.split('#')[0]).exists(),l
with zipfile.ZipFile(a/'WallLab.zip') as archive:
 assert len(archive.namelist())==767
 assert archive.testzip() is None
print('PASS: identical generator and shader inputs, 40 matched PNGs, 720 JPEG frames, local links, archive contents and CRC')

