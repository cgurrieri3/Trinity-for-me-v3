#!/usr/bin/env python3
# check_vs_pilot.py <run dir> [pilot dir]  (2026-11-27): rows of the finished units of a run_injectweak_pool.sh run (work/done/<tag> ->
# <run>/injections_<tag>.txt) compared with the pilot run (default out/inj_pilot20_w100/injections.txt), key = label class A_true t_true,
# every column except the timings sec0 / sec1. Same model + same random stream per (host, class) -> expected: identical.
import sys, os, glob
run = sys.argv[1]; pilot = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out/inj_pilot20_w100')
def read(p):
    cols = None; rows = []
    for l in open(p):
        if l.startswith('# label class'): cols = l[2:].split(); continue
        if l.startswith('#') or not l.strip(): continue
        rows.append(dict(zip(cols, l.split())))
    return cols, rows
cols, prow = read(os.path.join(pilot, 'injections.txt'))
key = lambda r: (r['label'], r['class'], r['A_true'], r['t_true'])
P = {key(r): r for r in prow}
skip = {'sec0', 'sec1'}
done = sorted(os.listdir(os.path.join(run, 'work/done')))
n = same = 0; bad = []
for t in done:
    f = os.path.join(run, 'injections_%s.txt' % t)
    if not os.path.exists(f): continue
    _, rows = read(f)
    for r in rows:
        if key(r) not in P: continue
        n += 1; d = [c for c in cols if c not in skip and r.get(c) != P[key(r)].get(c)]
        if d: bad.append((t, r['label'], r['class'], r['A_true'], d[:6]))
        else: same += 1
rss = []
for f in glob.glob(os.path.join(run, 'work/logs/*.time')):
    for l in open(f):
        if 'max RSS' in l: rss.append((float(l.split()[0]), int(l.split()[3]) / 1024))
print('units done %d; rows paired with the pilot %d: identical %d, different %d' % (len(done), n, same, len(bad)))
for b in bad[:10]: print('  DIFF', b)
if rss: w = sorted(x[0] for x in rss); m = sorted(x[1] for x in rss); print('unit wall median %.0f s (max %.0f), max RSS median %.0f MB (max %.0f)' % (w[len(w)//2], w[-1], m[len(m)//2], m[-1]))
