from pathlib import Path
from zipfile import ZipFile,ZIP_STORED,ZIP_DEFLATED
import json,csv
root=Path('.')
assert len(list(root.glob("Motion/*.jpg")))==4680
assert len(list(root.glob("Images/*.png")))==130
assert len(list(csv.DictReader(open('Measurements.csv'))))==65
assert len(list(csv.DictReader(open('Samples.csv'))))==18720
with ZipFile('ClothLab.zip','w') as z:
 for f in ['Compare.html','data.js','Measurements.csv','Samples.csv','ShaderStats.json','VisualCheck.csv','Readme.txt']:
  z.write(f,compress_type=ZIP_DEFLATED)
 for p in [*sorted(root.glob('Images/*.png')),*sorted(root.glob('Motion/*.jpg'))]:
  z.write(p,compress_type=ZIP_STORED)
with ZipFile('ClothLab.zip') as z:
 assert z.testzip() is None
 print(len(z.namelist()),Path('ClothLab.zip').stat().st_size)
