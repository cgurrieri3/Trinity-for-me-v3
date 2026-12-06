import sys
# compare_phaseswap.py: the stored result (loop stopped after round 20 -> fit 21) against the same events with the loop
# stopped after round 19 (fit 20 = the other half of a cycle). Usage: python3 -I compare_phaseswap.py <this folder> <build/out19>
NC, S = sys.argv[1], sys.argv[2]
def read(path):
    hdr=[]; src={}; pix={}
    for l in open(path):
        w=l.split()
        if l.startswith('#'): hdr.append(l.strip()); continue
        if not w: continue
        if w[0] in ('primary','secondary'): src[int(w[1])]=dict(role=w[0],sat=int(w[2]),raw=float(w[3]),after=float(w[4]),A=float(w[5]),t=float(w[6]),A1=float(w[7]))
        elif len(w)>=9: pix[int(w[0])]=dict(cls=w[1],corr=int(w[2]),scale=float(w[3]),rB=float(w[4]),rA=float(w[5]),pB=float(w[6]),pA=float(w[7]),noise=float(w[8]))
    return hdr,src,pix
for l in open(NC+'/events_labels.txt'):
    M,page,lab=l.split()
    a=read(f"{NC}/build/out/primary{M}/event_{lab}/summary.txt"); b=read(f"{S}/primary{M}/event_{lab}/summary.txt")
    print(f"=== {lab} M={M}")
    print("  sources: pixel  A(fit21) A(fit20)  dA | PE-after-others 21 / 20 | rms after 21 / 20 | peak after 21 / 20")
    for p,s in a[1].items():
        t=b[1][p]; q=a[2][p]; r=b[2][p]
        Astr = f"t_half {s['t']:.2f}/{t['t']:.2f}" if s['sat'] else f"{s['A']:7.2f} {t['A']:7.2f} {s['A']-t['A']:+6.2f}"
        print(f"   {s['role'][:4]} P{p:<4} {Astr} | {s['after']:6.2f} / {t['after']:6.2f} | {q['rA']:6.3f} / {r['rA']:6.3f} | {q['pA']:7.2f} / {r['pA']:7.2f}")
    for cls in ('SIAB','quadrant','other'):
        ps=[p for p,v in a[2].items() if v['cls']==cls]
        if not ps: continue
        dr=[a[2][p]['rA']-b[2][p]['rA'] for p in ps]; dp=[a[2][p]['pA']-b[2][p]['pA'] for p in ps]
        ma=sum(a[2][p]['rA'] for p in ps)/len(ps); mb=sum(b[2][p]['rA'] for p in ps)/len(ps)
        sa=sorted(set(round(a[2][p]['scale'],4) for p in ps)); sb=sorted(set(round(b[2][p]['scale'],4) for p in ps))
        print(f"  {cls:8s} n={len(ps):2d} scale {sa} / {sb}; mean rms after {ma:.3f} / {mb:.3f} PE; max|d rms| {max(abs(x) for x in dr):.3f}; max|d peak after| {max(abs(x) for x in dp):.3f} PE")
