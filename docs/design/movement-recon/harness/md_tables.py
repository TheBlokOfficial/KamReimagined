import sys,re; sys.path.insert(0,sys.argv[0].rsplit('/',1)[0])
import compare as C
base=C.load('results/baseline.csv')
def row(label,n,r):
    f=lambda t:'-' if t is None else f"{t[0]:+.0f}/{t[1]:+.0f}"
    return f"| {label} | {r['n']} | {r['bmed']}→{r['vmed']} | {f(r['done'])} | {f(r['sumOv'])} | {f(r['pex'])} | {r['lfail']} | {r['better']}/{r['worse']} |"
HDR="| wariant / grupa | n | done mediana (tick) | done % med/najgorszy | sumOv % | pchnięcia % | leader-fail | lepiej/gorzej |\n|---|---|---|---|---|---|---|---|"
def table(title,items):
    print('\n'+title); print(HDR)
    for label,var,gfn,flt in items:
        v={i:x for i,x in var.items() if flt(x)}
        for r in C.summarize(base,v,gfn): print(row(label+' '+r['group'],r['n'],r))
fam=lambda r:r['family']
big=lambda r:int(r['size'])>=26
allr=lambda r:True
print('## 1 data')
items=[]
for name,flt in [('done3',allr),('exact64/200 (n>=26)',big),('greedy16 (n>=26)',big),('pushback500',allr)]:
    key=name.split()[0].replace('/200','')
    var=C.load(f'results/rules-{key}/baseline.csv')
    items.append((name,var,lambda r:'A+B+C' if r['family'] in 'ABC' else 'D+E+H',flt))
table('',items)
print('## 2/3/5')
def g2(r):
    f=r['family']; i=r['id']
    if f=='B': return {45:'B45',90:'B90',135:'B135',180:'B180'}[int(r['turnDeg'])]
    return f
table('',[('centre-turn',C.load('results/strategies.csv','centre-turn'),g2,allr)])
def g3(r):
    f=r['family']; i=r['id']
    if f=='A': return 'A-d5-S' if ('-d5-S-' in i) else ('A-d15-S' if '-d15-S-' in i else 'A-pozostałe(turn>=90)')
    return 'C-'+r['bearing']
items=[(s,C.load('results/strategies.csv',s),g3,allr) for s in ['turn-then-march-centre','turn-then-march-leader','march-then-turn-centre','march-then-turn-leader']]
table('',items)
print('## 4')
def g4(r):
    i=r['id']; w=int(i[-1]); big=int(r['size'])>=36
    return ('w1' if w==1 else 'w2-3')+(' n>=36' if big else ' n<36') if w==1 else 'w2-3'
strs=['waypoint-only','narrow-start-restore-arrive','narrow-start-restore-pass','waypoint-narrow-restore-pass','narrow-nowait-w1','narrow-nowait-w2','narrow-nowait-w3','waypoint-narrow-nowait-w2']
table('',[(s,C.load('results/strategies.csv',s),g4,allr) for s in strs])
