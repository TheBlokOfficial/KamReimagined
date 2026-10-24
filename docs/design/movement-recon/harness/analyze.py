"""Summaries of results/baseline.csv: python3 -I analyze.py results/baseline.csv > results/summary.txt"""
import csv, sys
from collections import defaultdict
rows = list(csv.DictReader(open(sys.argv[1])))
f = lambda r, k: float(r[k])
i = lambda r, k: int(r[k])
def ideal(r):
    # ticks a lone unit needs: 10/straight tile, 14/diagonal tile (Speed 24)
    return None
def show(title, rs, key, n=12, rev=True):
    print(f"\n## {title}")
    for r in sorted(rs, key=key, reverse=rev)[:n]:
        print(f"{r['id']:38s} hyp={r['hyp'] or '-':4s} leaderTick={r['leaderArriveTick']:>5s} formed={r['formedTick']:>5s} "
              f"done={r['orderDoneTick']:>5s} sumOv={r['sumOverhead']} maxOv={r['maxOverhead']} extra={r['maxExtraTiles']} "
              f"spread={r['spreadPeak']}/{r['formRadius']} stall={r['stalledTicks']} wait={r['waitingTicks']} push={r['pushes']} "
              f"exch={r['exchanges']} side={r['sideSteps']} pb={r['pushbackCount']} inexact={r['inexactSlots']} shared={r['sharedTargets']} "
              f"Ldisp={r['leaderDisplaced']} Lok={r['leaderFinalOnSlot']} fail={r['fail'] or '-'}")
print(f"runs {len(rows)}; fail {sum(1 for r in rows if r['fail'])}; timeouts {sum(1 for r in rows if r['timeout']=='1')}; "
      f"leader not on slot {sum(1 for r in rows if r['leaderFinalOnSlot']=='0')}; leader displaced after arrival in "
      f"{sum(1 for r in rows if i(r,'leaderDisplaced')>0)} runs")
# formation settle lag: done - leaderArrive
for fam in "ABCDEH":
    rs = [r for r in rows if r['family'] == fam]
    if not rs: continue
    lag = [i(r,'orderDoneTick') - i(r,'leaderArriveTick') for r in rs if i(r,'leaderArriveTick') > 0]
    print(f"family {fam}: {len(rs)} runs, mean done-leaderArrive {sum(lag)/max(1,len(lag)):.0f} ticks, "
          f"max {max(lag) if lag else 0}; mean sumOverhead {sum(f(r,'sumOverhead') for r in rs)/len(rs):.3f}; "
          f"pushes {sum(i(r,'pushes') for r in rs)}, pushbacks {sum(i(r,'pushbackCount') for r in rs)}, "
          f"leaderDisplaced runs {sum(1 for r in rs if i(r,'leaderDisplaced')>0)}")
show("slowest settle after leader arrival (done - leaderArrive)", [r for r in rows if i(r,'leaderArriveTick')>0],
     lambda r: i(r,'orderDoneTick') - i(r,'leaderArriveTick'))
show("worst sum overhead (size>1)", [r for r in rows if i(r,'size') > 1], lambda r: f(r,'sumOverhead'))
show("worst single member extra tiles", rows, lambda r: f(r,'maxExtraTiles'))
show("most stalled member-ticks", rows, lambda r: i(r,'stalledTicks'))
show("most pushes", rows, lambda r: i(r,'pushes'))
show("leader displaced after arrival", [r for r in rows if i(r,'leaderDisplaced') > 0], lambda r: i(r,'leaderDisplaced'), n=40)
show("hypotheses", [r for r in rows if r['hyp']], lambda r: (r['hyp'], r['id']), n=60, rev=False)
show("family B (turn in place), formation variant", [r for r in rows if r['family']=='B' and r['id'].endswith('formation')],
     lambda r: (i(r,'size'), i(r,'turnDeg')), n=40, rev=False)
show("family D", [r for r in rows if r['family']=='D' and i(r,'size') in (1, 25, 36)], lambda r: r['id'], n=60, rev=False)
show("family E", [r for r in rows if r['family']=='E'], lambda r: r['id'], rev=False)
# A: diagonal vs straight march and keep vs face
print("\n## A: mean (done - dist*10) by bearing kind and facing, sizes>=16 dist 40")
agg = defaultdict(list)
for r in rows:
    if r['family']=='A' and i(r,'size')>=16 and r['dist']=='40' and r['unitsPerRow']==str(int(-(-i(r,'size')**0.5//1))):
        diag = r['bearing'] in ('NE','SE','SW','NW')
        agg[(diag, r['explicitDir'], r['bearing'])].append(i(r,'orderDoneTick'))
for k in sorted(agg): print(k, sum(agg[k])/len(agg[k]))
