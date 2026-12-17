from pathlib import Path
import json,csv,zipfile
a=Path(__file__).parent
d=json.loads((a/'Results.json').read_text(encoding="utf-8"))
for v in d['variants']:
 for i in range(72):
    p=a/f"Motion/{v['id']}-{i:02}.jpg"
    assert p.stat().st_size>10000,p
paired=json.loads((a/'Paired.json').read_text())
d['motion']=True
d['paired']=paired
(a/'data.js').write_text('window.LAB='+json.dumps({k:d[k] for k in ('variants','views','note','motion','paired')},ensure_ascii=False)+';\n',encoding='utf-8')
with (a/'Measurements.csv').open('w',encoding='utf-8-sig',newline='') as f:
 w=csv.writer(f,delimiter=';')
 w.writerow(['variant','name','run','view','tri','vertices','cpu_heap_bytes','gen_ms','install_ms','RAM_MiB','VRAM_MiB','ms','p95_ms','GPU_ms','game_thread_ms','PS_static','custom_texture_reads'])
 for v in d['variants']:
    for tag,r in zip(d['series'],d['runs'][v['id']]):
        for i,p in enumerate(r['poses']):
            w.writerow([v['id'],v['name'],tag,d['views'][i],v['tri'],v['vertices'],v['bytes'],r['gen'] if v['gen'] is not None else None,r['setup'],r['ram'],r['vram'],p['ms'],p['p95'],p['gpu'],p['game'],v['instructions'],v['samples']])
with zipfile.ZipFile(a/'WallLab.zip','w',compression=zipfile.ZIP_STORED) as z:
 for file in ['Compare.html','data.js','Measurements.csv','Results.json','PixelDeltas.json','ShaderStats.json','Paired.json']:
    z.write(a/file,file)
 for v in d['variants']:
    for i in range(72):
        file=f"Motion/{v['id']}-{i:02}.jpg"
        z.write(a/file,file)
    for i in range(len(d['views'])):
        file=f"Images/{v['id']}-{i}.png"
        z.write(a/file,file)
print('viewer package', (a/'WallLab.zip').stat().st_size)

