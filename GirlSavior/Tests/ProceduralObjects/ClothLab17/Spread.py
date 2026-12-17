import csv,statistics as st,collections
m={r['id']:r for r in csv.DictReader(open('Measurements.csv'))}
def a(k,o,v):return float(m[str(o)+'-'+v][k])
for k in ('ms','gpu','cpu'):
 print(k, 'control', [round(abs(a(k,o,'B')-a(k,o,'M1')),5) for o in range(5)])
for o in range(5):
 print(o,*[round(a('cpu',o,v),5) for v in 'ABCDEFG'],round(a('gen',o,'G'),3),a('vat',o,'G'))
r=collections.defaultdict(list)
for d in csv.DictReader(open('Samples.csv')):r[(d['id'],d['series'])].append(float(d['ms']))
deltas=[abs(st.median(r[i,'Forward'])-st.median(r[i,'Backward'])) for i in m]
print('repeat',st.median(deltas),max(deltas))
