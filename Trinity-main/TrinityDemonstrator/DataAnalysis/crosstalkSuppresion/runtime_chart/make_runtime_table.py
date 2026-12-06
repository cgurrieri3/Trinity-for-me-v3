#!/usr/bin/env python3
"""Slide table: CorrectedData (crosstalk correction, 44 V entries) run-time estimates
for OSPool vs PACE Phoenix vs this machine, for three data sets.

Every input is listed in INPUTS with its source; numbers.txt records inputs + results.
Run:  apptainer exec --bind /projects <containers>/python3_10.sif python3 make_runtime_table.py
"""
import os
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle

HERE = os.path.dirname(os.path.abspath(__file__))
SIZES = os.path.join(HERE, "fulldata_files_20261124.txt")      # night  n_files  bytes: copy of CorrectedData/Output/resources/
                                                                # fulldata_files.txt (resources.sh, 2026-11-24 16:06, Phoenix view)
LEVEL44 = os.path.join(HERE, "level44_nights.txt")              # nights with a 44 V flash level (scan 2026-11-18)

INPUTS = dict(
    # 2026-11-24: rates from measured nights (the 11-19 low end 4,900 was a guess; both measured nights are higher)
    rate_lo=8282.0,   # LAB CPU s per input GB: 20241023 on the lab machine (CorrectedData/TestDay_cleanprim/resources/summary.txt)
    rate_hi=10516.0,  # LAB CPU s per input GB: 20241024 first half on Phoenix, 15,963 / 1.518 (Phoenix-to-lab ratio below)
    phx_rate_lo=12571.0,  # PHOENIX CPU s per GB: 20241023, all 96 files (CorrectedData/Output/20241023/logs/*.time, 2026-11-24)
    phx_rate_hi=15963.0,  # PHOENIX CPU s per GB: 20241024 first 60 files (Output/20241024/logs/*.time, inferno, 2026-11-24)
    phx_ratio=1.518,      # Phoenix / lab CPU on the same 96 files of 20241023 (30.3 h / 19.9 h; incl. the newer model's 5-7 %)
    inf_tasks=490,        # inferno: tasks at once (MaxSubmitPU 500 - chain job), CorrectedData/slurm/phoenix.cfg SL_ARRAY_MAX
    inf_slots=8,          # inferno: files at once per task (SL_PARALLEL, user 2026-11-24) -> 490 x 8 = 3920 cores
    inf_gb_task=4.8,      # inferno: input GB per task (8 slots x SL_GB_PER_TASK 0.6)
    inf_tail=(0.1, 0.5),  # h: last files of a task finish after the rest (plumbing 2026-11-24: ~4 of 20 min)
    emb_slots=45,         # embers: one-file tasks at once (MaxSubmitPU 50: array of 45 + chain)
    emb_tail=(1.5, 3.5),  # h: 1 h pass + 4 h rerun of the cut-off big files (test day 2026-11-24: 1.8 h + 1.8 h)
    ospool_overhead=1.30,   # mixed CPUs, evictions, job start-up (estimate 2026-11-18)
    ospool_tail=(1.0, 2.0), # h: slowest file on OSPool (~45 min-1.5 h) + queue 10-30 min
    xfer_factor=2.06,       # each direction through this machine's 1 Gb/s card: input + 1.06 x input returned
    nas_fast=108.0,         # MB/s, 8 streams from /projects, measured 2026-11-18
    nas_slow=50.0,          # MB/s, low end seen 2026-11-18
    phoenix_cap=10000.0,    # CPU-h per month, PACE free tier (per research group)
    inf_charge=0.0083,      # pace-quota balance units per inferno core-hour, measured 2026-11-24/25: gts-aotte6 balance 312.78 (11-24 15:25,
                            # before any inferno job) -> 312.55 (11-25) = 0.23 for 27.86 core-hours = sacct CPUTimeRAW sum of inferno jobs
                            # 16096768, 16096769, 16098027, 16098028, 16098848, 16098854 (100,294 s); no other inferno job since 15:00.
                            # Balances have 2 decimals -> drop 0.22-0.24 -> 0.0079-0.0086. pace-quota prints no unit.
    balance_now=312.55,     # pace-quota gts-aotte6 balance 2026-11-25 (reserved 0.00)
    local_slots=16,         # this machine's HTCondor slots
    cores_main=500, cores_alt=100,
)

DATASETS = [  # label, first night, last night
    ("1 week", "20241022", "20241028"),
    ("Oct 2024 – Dec 2025", "20241001", "20251231"),
    ("All data", "00000000", "99999999"),
]


def sizes(first, last, only=None):
    n = f = b = 0
    with open(SIZES) as fh:
        for line in fh:
            if line.startswith("#"):
                continue
            night, nf, nb = line.split()[:3]
            if not (first <= night <= last) or int(nb) == 0:
                continue
            if only is not None and night not in only:
                continue
            n += 1; f += int(nf); b += int(nb)
    return n, f, b / 1e9


def fmt_range(lo_h, hi_h, short=False):
    """Format a range of hours with one unit chosen by the upper value."""
    if hi_h < 1.0:
        r5 = lambda x: max(5, int(5 * round(x * 60 / 5)))
        return f"{r5(lo_h)}–{r5(hi_h)} min"
    if hi_h <= 48:
        def rh(x):
            return f"{x:.1f}".rstrip("0").rstrip(".") if x < 10 else f"{round(x):d}"
        a, b = rh(lo_h), rh(hi_h)
        return f"~{a} h" if a == b else f"{a}–{b} h"
    rd = lambda x: f"{x / 24:.1f}" if x / 24 < 10 else f"{round(x / 24):d}"
    return f"{rd(lo_h)}–{rd(hi_h)} " + ("d" if short else "days")


def estimate(gb):
    from math import ceil
    I = INPUTS
    cpu = (gb * I["rate_lo"] / 3600, gb * I["rate_hi"] / 3600)            # lab-CPU core-hours (OSPool, this machine)
    pcpu = (gb * I["phx_rate_lo"] / 3600, gb * I["phx_rate_hi"] / 3600)   # Phoenix core-hours (charged on inferno)
    xfer = (I["xfer_factor"] * gb * 1000 / I["nas_fast"] / 3600,
            I["xfer_factor"] * gb * 1000 / I["nas_slow"] / 3600)
    up = (gb * 1000 / I["nas_fast"] / 3600, gb * 1000 / I["nas_slow"] / 3600)
    out = {"cpu": cpu, "pcpu": pcpu, "xfer": xfer, "upload": up}
    for key, n in (("main", I["cores_main"]), ("alt", I["cores_alt"])):
        comp = (I["ospool_overhead"] * cpu[0] / n, I["ospool_overhead"] * cpu[1] / n)
        out["osp_" + key] = (max(xfer[0], comp[0]) + I["ospool_tail"][0],
                             max(xfer[1], comp[1]) + I["ospool_tail"][1])
    # Phoenix inferno: tasks of inf_gb_task GB, inf_slots files at once; arrays of inf_tasks run one after the other (each array ends
    # with its slowest task), so wall = arrays x one task's time + tail
    arrays = max(1, ceil(gb / I["inf_gb_task"] / I["inf_tasks"]))
    task_h = [I["inf_gb_task"] * r / I["inf_slots"] / 3600 for r in (I["phx_rate_lo"], I["phx_rate_hi"])]
    if gb < I["inf_gb_task"] * I["inf_tasks"]:       # one array: no task longer than the data it holds
        task_h = [min(t, gb * r / I["inf_slots"] / 3600) for t, r in zip(task_h, (I["phx_rate_lo"], I["phx_rate_hi"]))]
    out["phx_inf"] = (arrays * task_h[0] + I["inf_tail"][0], arrays * task_h[1] + I["inf_tail"][1])
    out["phx_arrays"] = (arrays, arrays)
    out["phx_emb"] = (pcpu[0] / I["emb_slots"] + I["emb_tail"][0], pcpu[1] / I["emb_slots"] + I["emb_tail"][1])
    out["cap"] = (100 * pcpu[0] / I["phoenix_cap"], 100 * pcpu[1] / I["phoenix_cap"])
    out["charge"] = (pcpu[0] * I["inf_charge"], pcpu[1] * I["inf_charge"])   # pace-quota units if all runs on inferno
    out["local"] = (cpu[0] / I["local_slots"], cpu[1] / I["local_slots"])
    return out


def sig3(x):
    from math import floor, log10
    d = 10 ** max(0, int(floor(log10(x))) - 2)
    return int(round(x / d) * d)


def chg(lo, hi):
    f = lambda x: f"{x:.1f}" if x < 10 else f"{round(x):d}"
    return f"{f(lo)}–{f(hi)}"


def pct(lo, hi):
    f = lambda x: f"{x:.1f}" if x < 10 else f"{round(x):d}"
    return f"{f(lo)}–{f(hi)} %"


def main():
    lvl = set(open(LEVEL44).read().split())
    rows, log = [], []
    log.append("INPUTS\n" + "\n".join(f"  {k} = {v}" for k, v in INPUTS.items()))
    log.append(f"  sizes from {SIZES}\n  44 V level nights from {LEVEL44} ({len(lvl)} nights)")
    for label, a, b in DATASETS:
        n, f, gb = sizes(a, b)
        n44, f44, gb44 = sizes(a, b, lvl)
        e = estimate(gb)
        rows.append((label, n, f, gb, n44, gb44, e))
        log.append(f"\n{label} ({a}-{b}): {n} nights with data, {f} files, {gb:.1f} GB; "
                   f"with a 44 V level now: {n44} nights, {gb44:.1f} GB")
        for k, v in e.items():
            log.append(f"  {k:8s} {v[0]:10.2f} {v[1]:10.2f}" + {"cap": "  (% of cap)", "charge": "  (pace-quota units)", "cpu": "  (core-h)", "pcpu": "  (core-h)", "phx_arrays": "  (arrays)"}.get(k, "  (h)"))
    open(os.path.join(HERE, "numbers.txt"), "w").write("\n".join(log) + "\n")
    draw(rows)


# ---------------------------------------------------------------- drawing
INK, INK2, MUTED = "#1f2328", "#57606a", "#8c959f"
RULE, BAND = "#d0d7de", "#f6f8fa"
GROUP_TINT = {"osp": "#eef4fb", "phx": "#fbf1ea", "loc": "#f3f3f3"}
GROUP_INK = {"osp": "#1f5f9e", "phx": "#a4501b", "loc": INK2}


def draw(rows):
    I = INPUTS
    fig = plt.figure(figsize=(13.333, 7.5), dpi=200)
    fig.patch.set_facecolor("white")
    ax = fig.add_axes([0, 0, 1, 1]); ax.set_xlim(0, 1); ax.set_ylim(0, 1); ax.axis("off")

    ax.text(0.02, 0.935, "Crosstalk correction of the full data set: how long does it take?",
            fontsize=21, fontweight="bold", color=INK, va="center")
    ax.text(0.02, 0.888, "Current model, 44 V entries corrected  ·  measured: this machine 20241023 (11-18), "
            "Phoenix 20241023 + ½ of 20241024 (11-24)",
            fontsize=12.5, color=INK2, va="center")

    # columns: (key, group, width, header, sub-header)
    cols = [
        ("set", None, 2.75, "Data set", ""),
        ("cpu", None, 1.3, "Core-hours", "Phoenix; lab below"),
        ("xfer", "osp", 1.4, "Data transfer", "to OSPool + back"),
        ("osp", "osp", 1.35, "Total time", f"{I['cores_main']} cores"),
        ("ocap", "osp", 0.95, "Monthly cap", "no allocation"),
        ("phx", "phx", 1.45, "Run time", f"inferno: {I['inf_tasks']} x {I['inf_slots']}"),
        ("pcap", "phx", 1.25, "Monthly cap", "free tier 10k"),
        ("chg", "phx", 1.1, "Charge", "pace-quota units"),
        ("loc", "loc", 1.35, "Run time", "16 slots, free"),
    ]
    x0, x1 = 0.02, 0.98
    tot = sum(c[2] for c in cols)
    xs, x = [], x0
    for c in cols:
        w = (x1 - x0) * c[2] / tot
        xs.append((x, w)); x += w

    y_grp, y_hdr_top, y_hdr_bot = 0.835, 0.81, 0.715
    row_h = 0.14
    y_rows_top = y_hdr_bot
    y_rows_bot = y_rows_top - row_h * len(rows)

    # group bands (header + body), group labels
    groups = {"osp": "OSPool (OSG)", "phx": "Phoenix (PACE, Slurm)", "loc": "This machine"}
    for g, name in groups.items():
        idx = [i for i, c in enumerate(cols) if c[1] == g]
        gx = xs[idx[0]][0]; gw = sum(xs[i][1] for i in idx)
        ax.add_patch(Rectangle((gx + 0.002, y_rows_bot), gw - 0.004, y_grp + 0.022 - y_rows_bot,
                               facecolor=GROUP_TINT[g], edgecolor="none", zorder=0))
        ax.text(gx + gw / 2, y_grp, name, ha="center", va="center", fontsize=12.5,
                fontweight="bold", color=GROUP_INK[g])

    for (key, g, w, h, sub), (cx, cw) in zip(cols, xs):
        ha, tx = ("left", cx + 0.008) if key == "set" else ("center", cx + cw / 2)
        ax.text(tx, (y_hdr_top + y_hdr_bot) / 2 + 0.016, h, ha=ha, va="center",
                fontsize=12, fontweight="bold", color=INK)
        if sub:
            ax.text(tx, (y_hdr_top + y_hdr_bot) / 2 - 0.022, sub, ha=ha, va="center",
                    fontsize=9, color=INK2)
    ax.plot([x0, x1], [y_hdr_bot, y_hdr_bot], color=INK2, lw=1.2)

    for r, (label, n, f, gb, n44, gb44, e) in enumerate(rows):
        yt = y_rows_top - r * row_h
        yc = yt - row_h / 2
        if r:
            ax.plot([x0, x1], [yt, yt], color=RULE, lw=0.9)
        cells = {
            "set": (label, f"{n} nights · {f:,} files · {gb:,.0f} GB"),
            "cpu": (f"{sig3(e['pcpu'][0]):,}–{sig3(e['pcpu'][1]):,}", f"lab {sig3(e['cpu'][0]):,}–{sig3(e['cpu'][1]):,}"),
            "xfer": (fmt_range(*e["xfer"]), f"upload only {fmt_range(*e['upload'], True)}"),
            "osp": (fmt_range(*e["osp_main"]), f"{I['cores_alt']} cores: {fmt_range(*e['osp_alt'], True)}"),
            "ocap": ("—", ""),
            "phx": (fmt_range(*e["phx_inf"]), f"embers: {fmt_range(*e['phx_emb'], True)}"),
            "pcap": (pct(*e["cap"]), "embers: 0 %"),
            "chg": (chg(*e["charge"]), f"≤ {100 * e['charge'][1] / I['balance_now']:.0f} % of balance" if e['charge'][1] >= 0.01 * I['balance_now'] else "< 1 % of balance"),
            "loc": (fmt_range(*e["local"]), ""),
        }
        for (key, g, w, h, sub), (cx, cw) in zip(cols, xs):
            main_t, sub_t = cells[key]
            ha, tx = ("left", cx + 0.008) if key == "set" else ("center", cx + cw / 2)
            big = 15 if key == "set" else 13.5
            if sub_t:
                ax.text(tx, yc + 0.019, main_t, ha=ha, va="center", fontsize=big,
                        fontweight="bold", color=INK)
                ax.text(tx, yc - 0.026, sub_t, ha=ha, va="center", fontsize=9, color=INK2)
            else:
                ax.text(tx, yc, main_t, ha=ha, va="center", fontsize=big, fontweight="bold", color=INK)
    ax.plot([x0, x1], [y_rows_bot, y_rows_bot], color=INK2, lw=1.2)

    notes = [
        "Compute, CPU s per GB of input: Phoenix 12,571 (20241023, 96 files) – 15,963 (20241024, first 60 files), measured 2026-11-24; "
        "this machine 8,282 (20241023) – 10,516 (= 15,963 / 1.52).",
        "OSPool: data goes out through this machine's 1 Gb/s link from /projects (50–108 MB/s measured 2026-11-18), "
        "about 2.06 × the input each way, and +30 % CPU for OSPool overhead.",
        "Phoenix reads and writes the Cedar tree in place (tested 2026-11-24: wall = CPU within 0.5 %). inferno = charged: tasks of 4.8 GB, "
        "8 files at once (~2–2.7 h each),",
        "    490 tasks at once = 3,920 cores, arrays one after the other. embers = free, preemptible, 45 one-file tasks at once (50 jobs per user).",
        "    Free tier = 10,000 CPU-h per month per group; unused hours roll over, up to 4 months.",
        f"Charge = Phoenix core-hours x {I['inf_charge']} pace-quota units (no unit printed) per inferno core-hour, measured 2026-11-24/25: balance 312.78 -> 312.55 "
        f"for 27.86 core-hours (sacct, 6 jobs);",
        f"    0.0079–0.0086 from the 2-decimal balance. Balance now {I['balance_now']:.2f} = ~{sig3(I['balance_now'] / I['inf_charge']):,} core-hours at this rate.",
        f"Only nights with a 44 V flash level can run now: {rows[0][4]} of {rows[0][1]} (week), {rows[1][4]} of {rows[1][1]} "
        f"({rows[1][5]:,.0f} GB), {rows[2][4]} of {rows[2][1]} ({rows[2][5]:,.0f} GB). "
        "Add ~10 % for reruns.",
        "Cedar from Phoenix: ~1 GB/s read or write measured (40 nodes, 2026-11-24); the full run needs ~35–65 % of it. Not tested: hours-long rates, ~3,900 streams at once.",
        "Not included: OSPool setup (~1–3 days), the Phoenix queue wait. OSPool and this machine use the lab-CPU rate.",
    ]
    for i, t in enumerate(notes):
        ax.text(0.02, y_rows_bot - 0.036 - i * 0.0255, t, fontsize=9.6, color=INK2, va="center")

    for ext in ("png", "pdf"):
        fig.savefig(os.path.join(HERE, f"RuntimeEstimates.{ext}"), facecolor="white")
    print("wrote", os.path.join(HERE, "RuntimeEstimates.png"))


if __name__ == "__main__":
    main()
