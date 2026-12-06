#!/usr/bin/env python3
"""Run-time estimates for CorrectedData on 44.0 V data ONLY, in hours, for the note (CrosstalkRemoval.pdf, Sec. "Estimated run times").

User 2026-11-25: "the pdf can be updated with estimated runtimes for OSPOOL and Phonex embers and inferno. hours only for 1 week,
oct24-dec25 and all data at 44V only".

Same model as the slide (make_runtime_table.py: INPUTS, estimate()), but the input volume is only the merged files whose bias is
44.0 V: the file's mean hvValues1 (InfluxDB TDFiles DataInfo, hvcensus.txt) rounded to 0.1 V == 44.0, as CorrectedData decides
for an entry (README.md: "The bias is the entry's own (mean of IEvent::Gethv(), rounded to 0.1 V)"; CD_ONLY44 1).
Sizes: merged_sizes_20261125.txt (every Merged_*.root in MergedData/Output, find on /projects).

Writes numbers44.txt (inputs + results) and tab_runtime44.tex (table rows for the note; make_numbers.sh copies it).
Run:  apptainer exec --bind /projects <DataAnalysis>/containers/python3_10.sif python3 make_runtime44.py
"""
import os
import make_runtime_table as M

HERE = os.path.dirname(os.path.abspath(__file__))
SIZES = os.path.join(HERE, "merged_sizes_20261125.txt")   # night file bytes
HV = os.path.join(HERE, "hvcensus.txt")                    # night file hvValues1 OpMode TestEvents (raw file names)
BIAS = 44.0


def hours(lo, hi):
    """Hours only (user): one decimal below 10 h, whole hours above."""
    f = lambda x: f"{x:.1f}" if x < 10 else f"{round(x):,d}".replace(",", "{,}")
    return f"{f(lo)}--{f(hi)}"


def main():
    hv = {}
    for line in open(HV):
        if line.startswith("#"):
            continue
        p = line.split()
        try:
            hv[p[1]] = float(p[2])
        except (IndexError, ValueError):
            pass
    files = []   # night, file, bytes, bias class
    for line in open(SIZES):
        if line.startswith("#"):
            continue
        night, f, b = line.split()
        raw = f[len("Merged_"):] if f.startswith("Merged_") else f
        v = hv.get(raw)
        cls = "none" if v is None else ("44" if round(v, 1) == BIAS else "other")
        files.append((night, f, int(b), cls))
    lvl = set(open(M.LEVEL44).read().split())

    log = [f"# make_runtime44.py: 44.0 V files only (bias rounded to 0.1 V == {BIAS}); model and INPUTS of make_runtime_table.py",
           f"# sizes {SIZES} ({len(files)} files); bias {HV} ({len(hv)} files)",
           "INPUTS\n" + "\n".join(f"  {k} = {v}" for k, v in M.INPUTS.items())]
    rows = []
    for label, a, b in M.DATASETS:
        sel = [x for x in files if a <= x[0] <= b]
        f44 = [x for x in sel if x[3] == "44"]
        gb_all = sum(x[2] for x in sel) / 1e9
        gb44 = sum(x[2] for x in f44) / 1e9
        gb_none = sum(x[2] for x in sel if x[3] == "none") / 1e9
        n_none = sum(1 for x in sel if x[3] == "none")
        nights44 = sorted({x[0] for x in f44})
        gb44_lvl = sum(x[2] for x in f44 if x[0] in lvl) / 1e9
        e = M.estimate(gb44)
        log.append(f"\n{label} ({a}-{b}): all {len(sel)} files {gb_all:.1f} GB; 44.0 V: {len(f44)} files in {len(nights44)} nights, "
                   f"{gb44:.1f} GB ({100 * gb44 / gb_all:.0f} %); no bias in the census: {n_none} files {gb_none:.1f} GB; "
                   f"44.0 V on nights with a 44 V flash level now: {gb44_lvl:.1f} GB")
        for k in ("cpu", "pcpu", "osp_main", "osp_alt", "phx_inf", "phx_arrays", "phx_emb"):
            v = e[k]
            log.append(f"  {k:10s} {v[0]:10.2f} {v[1]:10.2f}" + {"cpu": "  (core-h)", "pcpu": "  (core-h)", "phx_arrays": "  (arrays)"}.get(k, "  (h)"))
        rows.append((label, len(nights44), len(f44), gb44, e))
    open(os.path.join(HERE, "numbers44.txt"), "w").write("\n".join(log) + "\n")

    with open(os.path.join(HERE, "tab_runtime44.tex"), "w") as t:
        t.write("% tab_runtime44.tex - make_runtime44.py (runtime_chart/numbers44.txt): 44.0 V files only, hours\n")
        for label, n, f, gb, e in rows:
            name = label.replace("–", "--")
            t.write(f"{name} & {n} & {f:,d} & {round(gb):,d} & {hours(*e['osp_main'])} & {hours(*e['phx_inf'])} & "
                    f"{hours(*e['phx_emb'])} \\\\\n".replace(",", "{,}").replace("{{,}}", "{,}"))
    print("\n".join(log))


if __name__ == "__main__":
    main()
