from pathlib import Path
import csv,re,statistics as st,json,hashlib
a=Path(__file__).parent
styles='Supply Expedition Final Sealed Puzzle TrapTrial'.split()
ref={}
def read(name):
 d=a/name
 assert (d/'Exit.txt').read_text().strip()=='0'
 log=(d/'Game.log').read_text(encoding="utf-8-sig",errors="replace")
 for needle in ['r.ScreenPercentage = "100"','t.MaxFPS = "0"','r.VSync = "0"','sg.GlobalIlluminationQuality = "1"','sg.ReflectionQuality = "1"','RTX 5080','GameModeBase']:
    assert needle in log,needle
 assert not re.search('Failed to compile Material|Fatal error|CDO Constructor|Failed to find object.*Abyss|Error: ',log)
 poses=re.findall(r'CHESTPOSE (.+?) ram=(\d+)',log)
 cams=[v for v,_ in poses]
 photo=name.endswith('Photo')
 assert len(cams)==(16 if photo else 3) and all('X=2560 Y=1440' in v for v in cams)
 assert cams==ref.setdefault('shots' if photo else 'poses',cams)
 mesh=re.findall(r'REWARD (\d+) (\d+) (\d+) (\d+) ([\d.]+) ([\d.]+)',log)
 assert len(mesh)==6
 assert [int(r[0]) for r in mesh]==list(range(6))
 side=name[:5] if name.startswith('After') else 'Before'
 geometry={styles[int(r[0])]:list(map(int,r[1:4])) for r in mesh}
 assert geometry==ref.setdefault(side,geometry)
 if photo:
    assert all((d/f'User/Saved/Pose{i}.png').stat().st_size>10000 for i in range(16))
    return
 frames=list(csv.DictReader((d/'User/Saved/ChestFrames.csv').open()))
 assert len(frames)==1800
 out={'CPUms':[float(x[5]) for x in mesh],'install':sum(float(x[4]) for x in mesh),'RAM':st.mean(int(n) for _,n in poses)/2**20}
 out['generate']=sum(out['CPUms'])
 for i in range(4):
    sample=[f for f in frames if i==3 or int(f['pose'])==i]
    assert len(sample)==(1800 if i==3 else 600)
    ms=sorted(float(f['ms']) for f in sample)
    out[str(i)]={'ms':st.mean(ms),'fps':1000/st.mean(ms),'p95':ms[int(.95*len(ms))-1],'gpu':st.mean(float(f['gpu']) for f in sample),'game':st.mean(float(f['game']) for f in sample)}
 return out
data={}
for t in ('Before','After'):
 read(t+'WarmPhoto')
 for n in range(1,5):
    k=t+str(n)
    if (a/k/'Exit.txt').is_file():data[k]=read(k)
 print(t,ref[t],list(map(sum,zip(*ref[t].values()))))
for name,r in data.items():print(name,*[round(x,4) for x in (r['RAM'],r['generate'],r['install'],*r['3'].values())])
summary={}
if len(data)==8:
 def avg(fn):
    b,c=[st.mean(fn(r) for name,r in data.items() if name.startswith(t)) for t in ('Before','After')]
    return [round(x,6) for x in [b,c,c-b,100*(c-b)/b]]
 summary={k:avg(lambda r:r[k]) for k in ('generate','install','RAM')}
 for i,t in enumerate(styles):summary[t]=avg(lambda r:r['CPUms'][i])
 for pose in '0123':summary[pose]={k:avg(lambda r:r[pose][k]) for k in data['Before1'][pose]}
 print(summary)
 for tag in ('Control','Final'):
    root=a/tag/'Win64Development'
    cooked=root/'Cooked/Windows/GirlSavior'
    mat=cooked/'Content/Art/Materials/Expeditions/Loot'
    files={p.name:p.stat().st_size for p in mat.glob('*AbyssChest.*') if p.suffix in ('.uasset','.uexp')}
    shader=next((cooked/'Metadata/ShaderLibrarySource').rglob('ShaderArchive-GirlSavior*SM6*.ushaderbytecode'))
    exe=root/'Archive/GirlSavior/Binaries/Win64/GirlSavior.exe'
    ref[tag]=dict(cooked=files,sm6=shader.stat().st_size,sha256=hashlib.sha256(exe.read_bytes()).hexdigest())
 (a/'Results.json').write_text(json.dumps(dict(scene=ref,runs=data,summary=summary),indent=2))

