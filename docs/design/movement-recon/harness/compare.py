"""compare.py BASE.csv VAR.csv [--strategy NAME] [--group fam|sub] : per-group deltas of VAR vs BASE joined on id."""
import csv, sys, statistics as st, re
def load(p, strat=None):
    d = {}
    for r in csv.DictReader(open(p)):
        if strat is not None and r.get('strategy') != strat: continue
        d[r['id']] = r
    return d
def sub(r):
    i = r['id']
    if r['family'] == 'D':
        m = re.match(r'D-n\d+r\d+-(\w+)', i); return 'D-' + re.sub(r'\d+$', '', m.group(1)) if m else 'D'
    if r['family'] == 'A':
        return 'A-' + ('face' if i.endswith('face') else 'keep')
    if r['family'] == 'B': return 'B-' + ('walk' if i.endswith('walk') else 'formation')
    return r['family']
def donetick(r):
    return float(r['formedTick']) or float(r['orderDoneTick'])
def pairdone(b, v):
    # formedTick (all members idle on slots with facing) when both runs formed, else orderDoneTick
    if float(b['formedTick']) > 0 and float(v['formedTick']) > 0:
        return float(b['formedTick']), float(v['formedTick'])
    return float(b['orderDoneTick']), float(v['orderDoneTick'])
def metrics(r):
    f = lambda k: float(r[k])
    return {'done': f('formedTick'), 'formed': f('formedTick'), 'leaderT': f('leaderArriveTick'),
            'sumOv': f('sumOverhead'), 'maxOv': f('maxOverhead'),
            'pex': f('pushes') + f('exchanges') + f('sideSteps'), 'stall': f('stalledTicks'),
            'ldisp': f('leaderDisplaced')}
def summarize(base, var, groupfn=sub, verbose=True):
    groups = {}
    for i, v in var.items():
        b = base.get(i)
        if b is None: continue
        groups.setdefault(groupfn(v), []).append((b, v))
    out = []
    for g, pairs in sorted(groups.items()):
        row = {'group': g, 'n': len(pairs)}
        for k in ('done', 'sumOv', 'pex', 'stall', 'leaderT'):
            ds = []
            for b, v in pairs:
                mb, mv = metrics(b)[k], metrics(v)[k]
                if k == 'done': mb, mv = pairdone(b, v)
                if k == 'done' and (mb == 0 or mv == 0): continue
                if k == 'leaderT' and (mb == 0 or mv == 0): continue
                if k == 'leaderT': ds.append(mv - mb); continue
                ds.append((mv - mb) / mb * 100 if mb > 0 else (0.0 if mv == 0 else 100.0))
            row[k] = (round(st.median(ds), 1), round(max(ds), 1), round(min(ds), 1)) if ds else None
        pd = [pairdone(b, v) for b, v in pairs if pairdone(b, v)[0] > 0 and pairdone(b, v)[1] > 0]
        row['bmed'] = round(st.median([x[0] for x in pd])) if pd else 0
        row['vmed'] = round(st.median([x[1] for x in pd])) if pd else 0
        row['lfail'] = sum(1 for b, v in pairs if v['fail'].find('leader') >= 0)
        row['lfail0'] = sum(1 for b, v in pairs if b['fail'].find('leader') >= 0)
        row['fail'] = sum(1 for b, v in pairs if v['fail'])
        row['fail0'] = sum(1 for b, v in pairs if b['fail'])
        row['ldispD'] = int(sum(metrics(v)['ldisp'] - metrics(b)['ldisp'] for b, v in pairs))
        row['better'] = sum(1 for b, v in pairs if 0 < pairdone(b, v)[1] < pairdone(b, v)[0] * 0.97)
        row['worse'] = sum(1 for b, v in pairs if pairdone(b, v)[1] > pairdone(b, v)[0] * 1.03 or (pairdone(b, v)[1] == 0 < pairdone(b, v)[0]))
        out.append(row)
    return out
def fmt(t): return '-' if t is None else f"{t[0]:+.0f}/{t[1]:+.0f}/{t[2]:+.0f}"
if __name__ == '__main__':
    a = sys.argv[1:]; strat = None
    if '--strategy' in a: j = a.index('--strategy'); strat = a[j + 1]; del a[j:j + 2]
    base, var = load(a[0]), load(a[1], strat)
    print('group n | done%(med/max/min) | sumOv% | push+exch+side% | stall% | lfail(base) fail(base) ldispD | better/worse(3%)')
    for r in summarize(base, var):
        print(f"{r['group']:14s} {r['n']:4d} | {fmt(r['done']):>16s} | {fmt(r['sumOv']):>16s} | {fmt(r['pex']):>18s} | {fmt(r['stall']):>18s} | {r['lfail']}({r['lfail0']}) {r['fail']}({r['fail0']}) {r['ldispD']:+d} | {r['better']}/{r['worse']}")
