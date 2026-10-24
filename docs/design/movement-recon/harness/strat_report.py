import sys, re, csv
sys.path.insert(0, sys.argv[0].rsplit('/', 1)[0])
import compare as C
base = C.load('results/baseline.csv')
rows = list(csv.DictReader(open('results/strategies.csv')))
strats = sorted({r['strategy'] for r in rows})
def grp(r):
    i = r['id']; f = r['family']
    if f == 'B': return 'B-n%s' % ('small' if int(r['size']) <= 10 else 'big')
    if f == 'H': return 'H'
    if f == 'C': return 'C-%s-%s' % (r['bearing'], 't%s' % ('<=90' if int(r['turnDeg']) <= 90 else '135+'))
    if f == 'A': return 'A-d%s-%s' % (r['dist'], 'S' if '-S-' in i else 'other')
    if f == 'D': return 'D-' + re.sub(r'\d+$', '', i.split('-', 2)[2]) + i.split('-', 2)[2][-1]
    return f
only = sys.argv[1:] 
for st in strats:
    if only and st not in only: continue
    var = C.load('results/strategies.csv', st)
    print('###', st)
    for r in C.summarize(base, var, grp):
        print(f"{r['group']:16s} {r['n']:4d} | done {r['bmed']:>4d}->{r['vmed']:<4d} {C.fmt(r['done']):>16s} | sumOv {C.fmt(r['sumOv']):>16s} | pex {C.fmt(r['pex']):>18s} | stall {C.fmt(r['stall']):>16s} | lTabs {C.fmt(r['leaderT']):>14s} | Lfail {r['lfail']} fail {r['fail']}({r['fail0']}) Ldisp {r['ldispD']:+d} | b/w {r['better']}/{r['worse']}")
