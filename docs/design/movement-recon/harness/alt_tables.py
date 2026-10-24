"""alt_tables.py REF.csv VAR.csv [VAR.csv ...] [--fam F,F] : per family table of VAR runs against REF (joined on id).

Columns (reports/alt-mode.md): done = mean orderDoneTick over runs without timeout in both REF and VAR, in brackets the
number of runs better/worse by more than 7 ticks; LD = sum of leaderDisplaced (runs with LD > 0 in brackets); P/E/S =
pushes/exchanges/sideSteps; TO = timeouts; fail = runs with a non-empty fail column (leader = leader invariant);
split = sum of splitMembers; shared = sum of sharedTargets; holes = sum of exactOffSlotEnd; pb = max pushbackFrac.
Input needs the --alt-scenarios columns. Run with python3 -I."""
import csv, sys, os


def load(path):
    return {r['id']: r for r in csv.DictReader(open(path))}


def fam(r):
    if r['family'] == 'D' and 'past' in r['id']:
        return 'Dpast'
    return r['family']


def num(r, k):
    return float(r[k])


def row(ref, var, fams):
    out = []
    for f in fams:
        ids = [i for i, r in var.items() if fam(r) == f and i in ref]
        if not ids:
            continue
        both = [i for i in ids if num(ref[i], 'timeout') == 0 and num(var[i], 'timeout') == 0
                and num(ref[i], 'orderDoneTick') > 0 and num(var[i], 'orderDoneTick') > 0]
        mean = lambda d, k: sum(num(d[i], k) for i in both) / len(both) if both else 0
        better = sum(1 for i in both if num(var[i], 'orderDoneTick') < num(ref[i], 'orderDoneTick') - 7)
        worse = sum(1 for i in both if num(var[i], 'orderDoneTick') > num(ref[i], 'orderDoneTick') + 7)
        ld = [num(var[i], 'leaderDisplaced') for i in ids]
        s = lambda k: int(sum(num(var[i], k) for i in ids))
        out.append((f, len(ids), mean(ref, 'orderDoneTick'), mean(var, 'orderDoneTick'), better, worse,
                    int(sum(ld)), sum(1 for x in ld if x > 0), s('pushes'), s('exchanges'), s('sideSteps'),
                    s('timeout'), sum(1 for i in ids if var[i]['fail']),
                    sum(1 for i in ids if 'leader' in var[i]['fail']), s('splitMembers'), s('sharedTargets'),
                    s('exactOffSlotEnd'), max(num(var[i], 'pushbackFrac') for i in ids)))
    return out


if __name__ == '__main__':
    a = sys.argv[1:]
    fams = ['A', 'B', 'C', 'D', 'Dpast', 'E', 'H', 'F', 'R']
    only_diff = '--diff' in a
    if only_diff:
        a.remove('--diff')
    if '--fam' in a:
        j = a.index('--fam')
        fams = a[j + 1].split(',')
        del a[j:j + 2]
    ref = load(a[0])
    own = {r[0]: r[1:] for r in row(ref, ref, fams)}
    print('| wariant | rodz. | n | done ref→var (lepiej/gorzej) | LD | P/E/S | TO | fail (leader) | split | shared | dziury | pb |')
    print('|---|---|---|---|---|---|---|---|---|---|---|---|')
    for p in a[1:]:
        name = os.path.basename(os.path.dirname(p))
        for (f, n, d0, d1, b, w, ld, ldn, P, E, S, to, fl, fll, sp, sh, ho, pb) in row(ref, load(p), fams):
            if only_diff and (d1, ld, P, E, S, to, fl, sp, sh, ho) == (own[f][2], own[f][5], own[f][7], own[f][8], own[f][9],
                                                                      own[f][10], own[f][11], own[f][13], own[f][14], own[f][15]):
                continue
            print(f'| {name} | {f} | {n} | {d0:.0f}→{d1:.0f} ({b}/{w}) | {ld} ({ldn}) | {P}/{E}/{S} | {to} | {fl} ({fll}) | '
                  f'{sp} | {sh} | {ho} | {pb:.2f} |')
