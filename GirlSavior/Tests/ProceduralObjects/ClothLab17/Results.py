import csv,json,statistics as s,math,sys
from pathlib import Path
from collections import defaultdict
rows=defaultdict(list)
stats=json.load(open('ShaderStats.json'))
def options(ids,content):
 return [dict(id=k,name=x.split('|')[0],description=x.split('|')[1]) for k,x in zip(ids,content.strip().splitlines(),strict=True)]
lab=dict(objects=['Занавес','Навес','Флаг','Скатерть','Плащ на манекене'],frames=72,results={},
motion=options('ABCDEFG','''
Базовые складки|Простые волны и провисание. У занавеса низ отстаёт от верха. Скатерть здесь неподвижна.
Форма и натяжение|Складки, сборка, провисание и взмах края рассчитываются по форме предмета. Контрольная пара с M1.
Ветер на GPU|Амплитуда зависит от расстояния до креплений. Для занавеса CPU дополнительно разводит полотна.
Порывы на GPU|К основной волне добавлены порывы и мелкое движение свободных участков. Занавес также раскрывается на CPU.
Пружина и ветер|Инерцию задаёт пружина на CPU, мелкое движение добавляет ослабленный ветер на GPU.
Сетка Верле|Редкая сетка с ограничениями длины и привязкой к заданной форме. Без столкновений с персонажем.
Запись движения F|Позиции и нормали 72 поз читаются из двух текстур. Повторяется один и тот же цикл, окраска вершин фиксирована.
'''),materials=options(['M'+str(i) for i in range(6)],'''
Бархат тира|Адаптация окраски из тира на общей сетке. Для всех материалов используется движение B.
Мягкий ворс|Светлая кайма под скользящим углом имитирует ворс. Контрольная пара с B.
UE Cloth|Штатная модель освещения ткани с цветным ворсом. Движение такое же, как у других материалов.
Атлас|Низкая шероховатость и направленный блик вдоль нитей. Сравните вершины складок при двух положениях света.
Плетение и заломы|Запечённое переплетение нитей, процедурные заломы и вариация шероховатости. Рассмотрите в лупу.
Свет сквозь ткань|Имитация просвечивания через Two Sided Foliage. Эффект сильнее при контровом свете.
'''),note='Win64 Development · 1920 × 1080 · RTX 5080 · Ryzen 7 9700X. Время кадра и GPU относится ко всей сцене. CPU ткани включает отправку обновления сетки. B и M1 идентичны. Их разброс помогает оценить шум. Кадры анимации сняты отдельно при 960 × 540.')
for series in sys.argv[1:]:
 for o in range(5):
  for row in csv.DictReader(open(f'{series}/{o}/User/Saved/Cloth.csv',encoding='utf-8-sig')):
   rows[row.pop('id')].append(dict(series=series,**{k:float(v) for k,v in row.items()}))
if rows:
 assert len(rows)==65
 with open('Samples.csv','w',newline='') as f:
  w=csv.writer(f);w.writerow(['id',*next(iter(rows.values()))[0]])
  for key,rr in rows.items():
   assert len(rr)==144*(len(sys.argv)-1)
   for r in rr:w.writerow([key,*r.values()])
 for key,rr in rows.items():
  def vals(k):return [r[k] for r in rr]
  v=key.split('-')[1];st=stats[{'A':'M1','B':'M1','E':'D','F':'M1'}.get(v,v)]
  d={k:s.median(vals(k)) for k in rr[0] if k not in ('series','frame')}
  d.update(p95=sorted(vals('ms'))[math.ceil(.95*len(rr))-1],instructions=st['num_pixel_shader_instructions'],vs=st['num_vertex_shader_instructions'])
  assert min(d['gpu'],d['ms'],d['vs'])>0
  lab['results'][key]=d
 with open('Measurements.csv','w',newline='') as f:
  w=csv.writer(f);w.writerow(['id',*d])
  for key,x in sorted(lab['results'].items()):w.writerow([key,*x.values()])
 for v in [*'ABCDEFG',*['M'+str(i) for i in range(6)]]:
  ds=[lab['results'][str(o)+'-'+v] for o in range(5)]
  print(v,*[round(s.median(x[k] for x in ds),5) for k in ('ms','gpu','cpu','p95','gen','vs','instructions')], 'curtain CPU', round(ds[0]['cpu'],5))
Path('data.js').write_text('window.LAB='+json.dumps(lab,ensure_ascii=False)+';',encoding='utf8')
