from pathlib import Path
import numpy as np
from PIL import Image
import csv,sys
def sample(f,dim):
 im=Image.open(f)
 assert im.size==dim,f
 im.draft("RGB",(120,66))
 a=np.asarray(im.convert('RGB').resize((120,68)),dtype=np.float32)
 assert a.std()>5,f
 return a
results=[]
for o in range(5):
 for v in [*'ABCDEFG',*['M'+str(i) for i in range(6)]]:
  tag=f'{o}-{v}'
  pics=[sample(Path('Images')/f'{tag}-{k}.png',(1920,1080)) for k in range(2)]
  assert abs(pics[0]-pics[1]).mean()>1
  frames=np.stack([sample(Path('Motion')/f'{tag}-{k:02}.jpg',(960,540)) for k in range(72)])
  diff=abs(frames-np.roll(frames,1,axis=0)).mean(axis=(1,2,3))
  results.append([tag,round(float(diff.mean()),4),round(float(diff[0]),4),round(float(max(diff)),4),round(float(np.max(abs(frames-frames[0]).mean(axis=(1,2,3)))),4)])
  if v=='B':control=frames
  if v=='M1':print(o,'B M1 MAD',float(abs(control-frames).mean()))
print('lowest',sorted(results,key=lambda x:x[-1])[:5])
print('wrap',sorted(results,key=lambda x:x[2]/max(x[1],.001))[-4:])
with open('VisualCheck.csv','w',newline='') as f:
 w=csv.writer(f);w.writerow(['id','mean_delta','wrap_delta','max_delta','max_from_first']);w.writerows(results)
