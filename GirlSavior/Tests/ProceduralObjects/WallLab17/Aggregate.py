from pathlib import Path
import re,csv,json,statistics as st,sys,hashlib
a=Path(__file__).parent
ids=sys.argv[1].split(',')
tags=sys.argv[2:]
names=dict(A='Текущая стена',B='Bump Offset',C='POM · 8 шагов',D='POM · 16 шагов',E='POM · 32 шага',F='Два слоя',G='Запечённая фактура',H='Локальная детализация',N0='Nanite · основа',N='Nanite · тесселяция')
notes=dict(A='Исходная процедурная кладка. Свет реагирует на рельеф, положение рисунка не смещается.',B='Одно смещение по высоте. Сравните с G на косом ракурсе.',F='Второй слой камня со своим цветом, высотой и шероховатостью, смешанный по маске.',G='Общая карта 512 × 512 заменяет основные вычисления фактуры. Выбоины, грязь и сколы остаются процедурными.',H='Дополнительные вершины на крупных гранях. Неровности меняют настоящую поверхность камня.',N0='Отдельный статический меш из той же кладки. Контроль для N.',N='Статический меш Nanite с динамическим смещением по высоте. Сравнивайте с N0. Указано число исходных треугольников.')
for v,n in zip('CDE',[8,16,32]):notes[v]=f'Поиск пересечения с рельефом за {n} шагов. Карта та же, что в G и B. Без самозатенения.'
stats=json.loads((a/'ShaderStats.json').read_text())
ref=None
def measure(tag,key):
 global ref
 root=a/tag/key
 assert (root/'Exit.txt').read_text().strip()=='0'
 log=(root/'Game.log').read_text(encoding='utf-8-sig',errors='replace')
 for t in ['GPU','RTX 5080','r.ScreenPercentage = "100"','t.MaxFPS = "0"','r.VSync = "0"','sg.GlobalIlluminationQuality = "1"','sg.ReflectionQuality = "1"']:
    assert t in log,(root,t)
 assert not re.search('Failed to compile Material|Failed to find object|Fatal error|Error: |Default Material will be used',log),root
 mat,tri,vert,mem,setup,gen=re.search('WALLDATA '+key+r' (\w+) (\d+) (\d+) (\d+) ([\d.]+) ([\d.]+)',log).groups()
 assert mat==('MI_AbyssWall' if key in ['A','H','N0'] else 'MI_'+key)
 cameras=re.findall(r'WALLSHOT (.+?) ram=(\d+) vram=(\d+)',log)
 views=[p[0] for p in cameras]
 assert len(views)==4 and all('X=2560 Y=1440' in v for v in views)
 if ref is None:ref=views
 assert ref==views
 if key.startswith('N'): assert 'enabled=1 tess=1' in log
 out=dict(tri=int(tri),vertices=int(vert),bytes=int(mem),setup=float(setup),gen=float(gen),ram=st.mean(int(p[1]) for p in cameras)/1048576,vram=st.mean(int(p[2]) for p in cameras)/1048576)
 frames=list(csv.DictReader((root/'User/Saved/Wall.csv').open()))
 assert len(frames)==1200
 def get(items):
    ms=sorted(float(f['ms']) for f in items)
    return dict(ms=st.mean(ms),gpu=st.mean(float(f['gpu']) for f in items),p95=ms[int(.95*len(ms))-1],game=st.mean(float(f['game']) for f in items))
 out.update(get(frames))
 out['poses']=[get([f for f in frames if int(f['view'])==i]) for i in range(4)]
 return out
data=[];rows={}
for key in ids:
 trials=[measure(t,key) for t in tags]
 rows[key]=trials
 mean=lambda source:{k:round(st.mean(record[k] for record in source),6) for k in source[0] if k!='poses'}
 v=mean(trials)
 v['poses']=[mean([trial['poses'][i] for trial in trials]) for i in range(4)]
 v.update(id=key,name=names[key],description=notes[key])
 if key.startswith('N'):v['bytes']=v['gen']=None
 s=stats.get('A' if key in ['H','N0'] else key,{})
 v['instructions']=s.get('num_pixel_shader_instructions') or None
 v['samples']=dict(A=0,B=2,C=9,D=17,E=33,F=0,G=1,H=0,N0=0,N=1)[key]
 data.append(v)
 print(key,*(round(v[t],4) if v[t]!=None else '-' for t in ('ms','gpu','p95','gen','ram','vram','tri','bytes','instructions')), [round(t['gpu'],3) for t in trials], [round(t['gpu'],3) for t in v['poses']])
payload=dict(variants=data,views=['Игровая дистанция','Крупно · свет слева','Крупно · свет справа','Вдоль стены'],note=f'Win64 Development · RTX 5080 · DX12 SM6 · 2560 × 1440 · {len(tags)} запуска по 1200 кадров на вариант. Таблица усредняет четыре ракурса поровну. Кадр и память относятся ко всей сцене. Выборки — расчёт по коду только для фактуры стены. Для N это выборка смещения, для остальных — на пиксель. Ноль означает процедурную фактуру. Треугольники Nanite указаны до динамической тесселяции.')
(a/'Results.json').write_text(json.dumps(dict(**payload,runs=rows,series=tags,cameras=ref),indent=2,ensure_ascii=False),encoding='utf-8')
(a/'data.js').write_text('window.LAB='+json.dumps(payload,ensure_ascii=False)+';\n',encoding='utf-8')

