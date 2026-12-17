from pathlib import Path
import csv,statistics as st,json,re
root=Path(__file__).parent
d=root/'Paired/A'
log=(d/'Game.log').read_text(encoding='utf-8-sig',errors='replace')
assert not re.search('Failed to compile Material|Failed to find object|Fatal error|Error: |Default Material will be used',log)
assert (d/'Exit.txt').read_text().strip()=='0'
data=list(csv.DictReader((d/'User/Saved/Wall.csv').open()))
assert len(data)==21*720
for i,k in enumerate('AGBCDEFAGBCDEFFEDCBGA'):
 for j in range(4):
    assert f'PAIR {i} {j} MI_'+('AbyssWall' if k=='A' else k) in log
rows={}
for key in 'ABCDEFG':
 trials=[r for r in data if r['variant']==key and int(r['block'])>=7]
 assert len(trials)==1440
 def calc(xs):return {k:round(st.mean([float(r[k]) for r in xs]),5) for k in ['ms','gpu']}
 rows[key]=dict(total=calc(trials),byView=[calc([r for r in trials if int(r['view'])==i]) for i in range(4)],forward=calc(trials[:720]),reverse=calc(trials[720:]))
 print(key,rows[key])
(root/'Paired.json').write_text(json.dumps(rows,indent=2))

