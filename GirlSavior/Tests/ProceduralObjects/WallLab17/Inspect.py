from PIL import Image
import numpy as np,sys,json
from pathlib import Path
r=Path(__file__).parent
def read(k,i):
 im=Image.open(r/f"Images/{k}-{i}.png")
 assert im.size==(2560,1440)
 return np.asarray(im.convert('RGB')).astype('int16')
rows={}
for i in range(4):
 ref=read('A',i)
 print('view',i,'mean',ref.mean(),'std',ref.std())
 for k in ['B','C','D','E','F','G','H','N0','N']:
    if not (r/f'Images/{k}-{i}.png').is_file(): continue
    a=read(k,i)
    for l in ['A']+({'B':['G'],'C':['G'],'D':['G','C'],'E':['G','C','D'],'N':['N0']}.get(k,[])):
        delta=np.abs(a-(ref if l=='A' else read(l,i)))
        key=l+'-'+k
        rows.setdefault(key,[]).append([round(float(delta.mean()),4),round(float((delta.max(axis=2)>5).mean()*100),3)])
for pair,v in rows.items():print(pair,v)
(r/'PixelDeltas.json').write_text(json.dumps(rows,indent=2))
