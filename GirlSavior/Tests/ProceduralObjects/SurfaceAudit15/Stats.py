from pathlib import Path
import csv,re,statistics as st,json,hashlib
root=Path(__file__).parent
ref=None
kitref=None
def read(name):
    global ref,kitref
    d=root/name
    assert (d/'Exit.txt').read_text().strip()=='0'
    log=(d/'Game.log').read_text(encoding="utf-8-sig",errors="replace")
    for needle in ['GIRLSAVIOR_14C_PASS WallCost','Table world rooms=16','Rescue.Liora seed=0','r.ScreenPercentage = "100"','t.MaxFPS = "0"','r.VSync = "0"','sg.GlobalIlluminationQuality = "1"','sg.ReflectionQuality = "1"','RTX 5080']:
        assert needle in log,needle
    assert not re.search('Keeping authored walls|Failed to compile Material|Fatal error|Using fallback gate|CDO Constructor|Failed to find object.*Abyss',log)
    assert 'preset=Base radiusCm=950.0' in log
    assert log.index('WALLPOSE 4') < log.index('commit group=1 room=Supply.Storage') < log.index('WALLPOSE 5')
    assert len(re.findall(r'commit group=1 room=Supply.Storage .*actual=2 ',log))==1
    poses=re.findall(r'WALLPOSE (.+?) ram=(\d+)',log)
    cams=[v for v,_ in poses]
    assert len(cams)==6 and all('size=X=2560 Y=1440' in v for v in cams)
    if ref is None:ref=cams
    assert cams==ref,(name,cams)
    kit={}
    times={}
    for part,count in [('Wall',64),('Floor',16),('Door',1)]:
        items=re.findall('KIT '+part+r' MI_Abyss'+part+r' (\d+) (\d+) (\d+)',log)
        assert len(items)==count,(part,len(items))
        kit[part]=dict(zip(['triangles','vertices','allocated'],[sum(int(i[k]) for i in items) for k in range(3)]))
        if part=='Floor':
            assert len(set(items))==1
            kit[part]['allocated']=int(items[0][2])
        t=[float(x) for x in re.findall('SETUPCOST '+part+r' ([\d.]+)',log)]
        assert len(t)==(1 if part=='Door' else 16)
        times[part]=sum(t)
    if kitref is None:kitref=kit
    assert kit==kitref
    frames=list(csv.DictReader((d/'User/Saved/WallFrames.csv').open()))
    assert len(frames)==3600
    out={**times,'setup':sum(times.values()),'RAM':st.mean(int(n) for _,n in poses)/2**20}
    for i in range(8):
        sample=[f for f in frames if i==6 or int(f['pose'])==i or (i==7 and int(f['pose'])<5)]
        assert len(sample)=={6:3600,7:3000}.get(i,600)
        ms=sorted(float(f['ms']) for f in sample)
        out[str(i)]={'ms':st.mean(ms),'fps':1000/st.mean(ms),'p95':ms[int(.95*len(ms))-1],'gpu':st.mean(float(f['gpu']) for f in sample),'game':st.mean(float(f['game']) for f in sample)}
    return out
data={}
for tag in ['Before','After']:
    for n in ('Photo','1','2','3','4'):
        if tag=="After" and n=="Photo": n="FinalPhoto"
        if (root/(tag+n)/'Exit.txt').is_file():data[tag+n]=read(tag+n)
print(kitref)
for name,r in data.items():print(name,*[round(x,4) for x in (r['RAM'],r['setup'],*r['6'].values())])
summary={}
if len(data)==10:
    def avg(fn):
        a,b=[st.mean(fn(r) for name,r in data.items() if name.startswith(t) and not name.endswith('Photo')) for t in ('Before','After')]
        return [round(x,5) for x in [a,b,b-a,100*(b-a)/a]]
    summary={k:avg(lambda r:r[k]) for k in ('Wall','Floor','Door','setup','RAM')}
    for pose in '01234567':
        summary[pose]={k:avg(lambda r:r[pose][k]) for k in data['Before1'][pose]}
    print(summary)
(root/'Results.json').write_text(json.dumps(dict(scene=ref,mesh=kitref,runs=data,summary=summary),indent=2))


