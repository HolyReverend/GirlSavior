from PIL import Image
from pathlib import Path
import numpy as np
from hashlib import sha256
import json
a=Path(__file__).parent
rows={}
for i in [0,1,2,3,4,5]:
    stats=[]
    for run in ('BeforePhoto','AfterFinalPhoto'):
        path=a/run/'User/Saved'/f'Pose{i}.png'
        with Image.open(path) as im:
            assert im.size==(2560,1440)
            k={1:(1195,210,1650,585),4:(1450,270,1880,555),0:(800,910,1550,1150)}.get(i)
            stats.append({'shot':str(path.relative_to(a)),'sha256':sha256(path.read_bytes()).hexdigest()})
            if k:
                gray=np.asarray(im.crop(k).convert('L'))
                stats[-1].update({'roi':k,'mean':round(float(gray.mean()),2),'over240':round(float((gray>=240).mean())*100,2)})
    rows[i]=stats
    if k:print(i,stats)
for tag in ('Before','Final'):
    mat=a/tag/'Win64Development/Cooked/Windows/GirlSavior/Content/Art/Materials/Expeditions'
    files={p.name:p.stat().st_size for p in mat.glob('*Abyss*') if p.suffix in ('.uasset','.uexp')}
    print(tag,sum(files.values()),files)
    exe=a/tag/'Win64Development/Archive/GirlSavior/Binaries/Win64/GirlSavior.exe'
    rows[tag]=dict(cooked=files,sha256=sha256(exe.read_bytes()).hexdigest())
(a/'Shots.json').write_text(json.dumps(rows,indent=2))

