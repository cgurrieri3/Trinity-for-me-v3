# Multi-source crosstalk (2 -> 3-6 sources in a SIAB), separate from the 1- and 2-primary work

Started 2026-11-06. Plan `~/.claude/plans/so-we-want-to-peppy-thimble.md`, Part 2. Your words: "come up with a scheme for building
off 2 primaries to 3-4-5-6 primaries. For now lets start with the brightest pixel is the primary and then other primaries become
'secondaries' where the secondaries cut off for now is 20 PE". Read only: `../library/`, `../twoprimary/fit2primary.h`,
`../twoprimary/<pool>/dataset/pairs.root`. Nothing outside `multiprimary/` is written.

Your decisions (2026-11-06):
- primary = brightest pixel of the camera; secondaries = pixels in the primary's SIAB with RAW signal >= 20 PE (before any
  correction), connected to the primary (touching incl. diagonals, through other >= 20 PE pixels). For this test only the
  primary's SIAB; in real images secondaries can be anywhere.
- the sources' joint fit uses MODE B (others' crosstalk x K_sum of the SIAB pixels without source, iterated), chosen 2026-11-06
  on the two-primary comparison (`../twoprimary/compare_modes/`).
- **REMINDER (you asked): rethink the RAW 20 PE secondary cut.** Numbers below (N1, R3).

## Steps (each waits for your go)
- [x] **N1 fitNsource.h + regressions** (2026-11-06)
- [x] **N2 scan** (your go 2026-11-06 "being moving to the next step"; LOOSE so the source rule can change without a rescan):
  `scanNsource.C` md5 f7bdac075140edc5a178beb91442d588 + `run_scanNsource.sh` md5 3dae1148ee08283d66e82e3271c97e74 (every setting an MP_* variable). Keep: primary = brightest pixel
  >= 20 PE; no pixel outside its SIAB >= 20 PE; burst-night glitch rule; floor samples only as one clean saturation run in
  200-299 (<= 30 long); event health (drift / droop / noise, scan2primary.C k); flat state out. N = FindSources (the fit's rule).
  Stored per night: N = 1 2 events, N = 2..6 5 each, N >= 7 5 (all 256 raw traces, tree "sources"); every passing event listed
  in candidates.txt with N and its sources. Test `test8/` (8 files of 20241012, 24 s): 1449 events, 995 passed (N=1 971, 2 19,
  3 1, 4 3, 5 1), 12 stored; the N = 4 ones are saturated primaries with 21-26 PE "secondaries" (the 20 PE reminder).
  FULL SCAN `scan_all/` DONE 2026-11-06 20:23:56-20:46:20 (22 min; nights stop once every cap is full, DECISIONS 9): 159 nights,
  11,003 files (268 unreadable), 592,105 events read; removed: primary < 20 PE 16,988, pixel outside the SIAB >= 20 PE 79,445,
  burst night 20,648, floor dropout 542, drift 63,120, droop 1, noisy 1,703, flat state 2,140; passed 407,518 (N=1 353,921,
  2 36,414, 3 7,176, 4 2,766, 5 1,325, 6 818, 7+ 5,098 - of the events read). Stored (744 MB): N=1 318, 2 795, 3 795, 4 795,
  5 793, 6 770, 7+ 795 = 4,743 with N >= 2.
- [x] **N3** (2026-11-06 20:30-20:45, you away: "if i dont answer just continue to run and make notes" -> DECISIONS.md 9-18):
  `applytemplatesNsource.C` + `run_applyNsource.sh` (mode B, K on the SIAB pixels without a source, quadrant x 1, quadrant K
  logged as a diagnostic only). Samples `samples_N2to6.txt` (first stored event per N, time order) -> `applied/event_*/`
  (camera_before_after.png with the trace row, fit.png, ksum_explained.png, summary.txt):
  | N | event | sources (raw PE) | K | SIAB rms before -> after (noise) | quadrant before -> after (noise) | quadrant K (diag) |
  | 2 | 20241012_103830_0000_E70  | P24 75, P28 64 | 0.713 | 4.69 -> 2.08 (1.51) | 2.37 -> 1.59 (1.31) | 0.86 |
  | 3 | 20241012_103830_0000_E118 | P38 SAT, P42 21, P41 21 (both crosstalk-only) | 0.866 | 5.54 -> 2.41 (1.54) | 2.72 -> 1.64 (1.20) | 0.92 |
  | 4 | 20241012_104230_0000_E107 | P183 SAT + 3 crosstalk-only (A down to -10.7 PE) | 1.120 | 6.06 -> 2.09 (1.00) | 2.47 -> 1.17 (1.01) | 1.02 |
  | 5 | 20241012_105430_0000_E146 | P170 157, P169 147 + 3 crosstalk-only | 0.585 | 5.62 -> 1.51 (1.10) | **2.48 -> 2.85** (1.03) | **0.46** |
  | 6 | 20241012_113030_0000_E212 | P191 SAT, P187 45 + 4 crosstalk-only | 0.781 | 5.40 -> 1.95 (1.08) | 2.61 -> 1.52 (1.13) | 0.78 |
  Seen: (1) every N >= 3 sample is the 20 PE reminder case (crosstalk-only secondaries get ~0 or negative A, times at the scan
  edge); (2) with two strong real sources the QUADRANT is over-corrected by eq. 6 (quadrant K 0.46 would fix it, not applied);
  (3) N = 2: joint chi2/ndf 3.56 vs single 1.73.
- [x] **N4** (2026-11-06 20:48-21:33, you away): `run_applyall.sh` (every stored event N >= 2, no pages, 6 workers) ->
  `applied_all_v2/` (4,743 events, 13.5 min; v1 `applied_all/` = same values, old convergence flag, DECISIONS 19);
  `run_plotNsummary.sh` -> `applied_all_v2/decision_plots.png` + `decision_summary.txt` (medians per N and primary saturation);
  `pick_real.sh` -> `applied_real/` pages (first event with only real secondaries: N = 3 20241022_030457_0000_E0, N = 4
  20241022_061257_0000_E2, N = 5 20250820_054826_0000_E28; none for N = 6).
  - SIAB pixels without a source (x K): better in 4,743 of 4,743 events; median rms 4.5-5.9 -> 0.9-1.7 PE (noise 0.6-1.1).
  - K median 0.92 (N = 2) ... 0.87 (N = 6); falls from ~1 to ~0.55 as the sources' summed raw light grows past ~300 PE;
    unsaturated primaries lower (0.67 at N = 6) than saturated (0.91).
  - Quadrant (eq. 6, K = 1): worse in 98 of 4,743; diagnostic quadrant K falls with total light like K (0.66-0.70 median for
    unsaturated N >= 5); not applied (DECISIONS 12).
  - 20 PE reminder: crosstalk-only fraction of secondaries 0.59 (N = 2, unsat primary) to 0.92 (saturated); events with only real
    secondaries: N = 2 312 / 795, 3 49, 4 4, 5 1, 6 0.
  - Open (DECISIONS 20): joint chi2/ndf worse than single fits in 17 % (N = 2) ... 3 % (N = 5) of events, 37 % (114 / 312) of real N = 2 (recount 2026-11-08; was written ~37 % / 139); times at the scan
    edge in most N >= 3; K loop not converged in 464 / 795 N >= 7 events.
- [ ] N5 your choices: the 20 PE secondary rule (raw vs after the others' crosstalk), quadrant K (apply or not), what to do
  about the joint fit being worse than single fits, N >= 7.

## N1 results (2026-11-06)
Files (md5): `fitNsource.h` b5c503233030e1185bfc148dae163ea5, `regressNsource.C` 24b7e378a8376ea59525b329d71b5e92,
`run_regressNsource.sh` d0978ba451ad885abb6e3773db1900f2, `plotSecondaries.C` b79703c556b7e84ad29d7ed7d40f3ecb,
`run_plotSecondaries.sh` 2684e19b5e7cd652a6296bb1a24f9bae. Uses `../twoprimary/fit2primary.h` b927d02e0d3180eba87243abf313066d,
library `CrosstalkTemplates_v1.root` 825e72ce06ca90cd02e1bc311b52c406.
- `fitNsource.h`: `FindSources` (rule above), `MakeSrc`, `Cross` (mates case in the source's SIAB, quadrant case elsewhere),
  `FitSources(lib, raw, sources, XTERMS, xs)`: unsaturated amplitudes = one |U| x |U| linear system at fixed times; saturated
  t_half from the rising edge with the others' crosstalk removed; unsaturated times on FitPrimary's 0.25 ns grid, in PAIRS
  (81 x 81, every pair per sweep) up to 6 unsaturated sources, one at a time above (flag cd_1d); sweeps until times move
  < 0.01 ns (max 8); mates-case flips keep the lowest chi2 (fit2p's rule).
- First version did one time at a time only: 15 of 446 both-unsaturated pool events differed from fit2p (|dA| up to 7.7 PE),
  10 of them in a WORSE minimum (e.g. P116_P117 0024: chi2/ndf 49.8 vs 11.5) -> pairs. Kept: `fitNsource.h.bak20261106_cd1d`,
  `regression_cd1d_20261106/`.
- `run_regressNsource.sh` -> `regression/` (regression.txt, regression_events.txt, sources_pool.txt), 558 pool events, 68 s:
  - R1 one source vs xtalk::FitPrimary: 962 unsaturated primaries, max |dA| 0, max |dt| 0 (identical).
  - R2 two sources vs fit2p::FitEvent, cross terms x 1 and x 0.6: all 558 events (446 / 42 / 70 both unsat / both sat / one sat),
    max |dA| 0, |dt| 0, |dt_half| 0, |d chi2/ndf| 0 (identical).
  - R3 FindSources (20 PE raw) on the same 558 events: both pool primaries found in 519 (39 events: the second primary < 20 PE
    raw, the pool took >= 8.3 PE). N sources: both unsat N=1 39, 2 296, 3 57, 4 21, 5 11, 6 6, 7+ 16; one sat N=2 5, 3 4, 4 7,
    5 7, 6 4, 7+ 43; both sat N=3 2, 7+ 40.
  - **For the 20 PE rethink**: 1760 secondaries, 1218 (69 %) crosstalk-only = below 20 PE once the other sources' fitted crosstalk
    is removed (mode A, x 1): both unsat 256 / 661 (39 %), one sat 478 / 555 (86 %), both sat 484 / 544 (89 %). Page
    `regression/secondaries_raw_vs_after.png` (`run_plotSecondaries.sh`): real secondaries lie near y = x, crosstalk-only ones
    cluster at 20-40 PE raw / 0-15 PE after. With mode B (x K ~ 0.6) less is removed, so the "after" values would be higher.

## primary1-5 folders (your request 2026-11-06 ~21:40)
"Do the same for 5 pixels and make sure all the PDFs are findable in like primary 1,2,3,4,5 folders storing the before correction
post correction pngs". `applytemplatesNsource.C` (new options SPLITPNG, PDFS, tag; outdir with %d = N) + `run_pages.sh` ->
`pages/primary1` ... `primary5` (README.txt explains): every stored event N = 1-5 (3,496), per event before.png,
after_same_scale.png, after_own_scale.png, camera_before_after.png, fit.png, ksum_explained.png + PDFs; per folder index.txt and
merged PDFs (before_after, before, after_same_scale, after_own_scale, fit, K, before_after_real_secondaries). DONE 21:49-22:05
(8.1 GB): primary1 318, primary2 795, primary3 795, primary4 795, primary5 793 events; every event folder has its 6 PNG + 6 PDF,
every merged PDF has one page per index.txt row; real-secondary PDFs 312 / 49 / 4 / 1 pages (primary2-5).
Sent: the 5-source event with all secondaries real (20250820_054826_0000_E28: SIAB 4.19 -> 1.54 PE, K 0.52).

## More 4-5 source events + the 10 PE set (your requests 2026-11-06 ~23:00, DECISIONS 25-30)
- [x] Why so few: real-secondaries PDFs needed ZERO crosstalk-only pixels; the first scan's caps (5 per raw N per night, nights
  stopped early, ~30 % read); saturated primaries fill the raw N 4-5 bins. Recount by REAL sources of the stored events:
  raw N vs real N table (real 4 = 46, real 5 = 9, real 6 = 1) -> `pages/real_sources/real4,5,6` (index + merged PDFs).
- [x] `scan_v2/` DONE 2026-11-06 23:19 - 11-07 00:16 (56 min, 8 workers, 1.3 GB): every event of the 159 nights (33,578 files, 612
  unreadable, 1,946,413 events). 20 PE rule, passed: N=1 1,153,437, 2 122,904, 3 24,771, 4 9,662, 5 4,687, 6 3,051, 7+ 17,422;
  stored est_real >= 4: 3,337. 10 PE rule (N2), passed: 1 546,224, 2 106,662, 3 30,869, 4 17,309, 5 11,751, 6 9,423,
  7+ 633,638 (the raw 10 PE rule makes a third of all events 7+); stored 318 / 795 / 795 / 795 / 790 / 786 / 795.
- [x] `run_after_v2.sh` (00:17-00:51): find-more pass `applied_v2_realest/` (3,337 events) -> REAL sources: real 4 = 722 (was 46),
  5 = 121 (was 9), 6 = 26, 7 = 17, 8 = 7, 9 = 4, 10 = 5, 11 = 2, 13 = 1, 15 = 2, 16 = 2 -> `pages/real_sources_fullscan/realN`
  (index + merged PDFs + realN_before_after_real_secondaries.pdf (raw N = real N: real4 63, real5 5, real6 1) +
  realN_before_after_K_measured.pdf (real4 232, real5 26, real6 6, real7 3)). Of the real-4 events 469 / 722 have a saturated
  primary and 490 raw N >= 13 -> K not measurable, correction unscaled (DECISIONS 31). 10 PE set `pages_10PE/primary1-5`:
  318 / 795 / 795 / 795 / 790 events, all pages complete; events with all secondaries real (>= 10 PE after the others'
  crosstalk): 282 / 45 / 16 / 5 (primary2-5). Both trees checked: index rows = event folders = PDF pages; the only missing
  files are ksum_explained where K is not measurable (642 real-source events).
  find-more pass `applied_v2_realest/` + `pages/real_sources_fullscan/realN`, and `pages_10PE/primary1-5`.

## 2026-11-08: quadrant pages, thinner lines, PDF line scale, write-up
- [x] Quadrant page ported (DECISIONS 32): `quadrant.png/.pdf` in every event folder + `<folder>_quadrant.pdf` (run_quadpages.sh, 11:25-11:45).
- [x] Camera-page traces one thin width (DECISIONS 33) and PDF line scale 0.6 so PDFs look like the PNGs (DECISIONS 34):
      run_redrawpages.sh (applytemplatesNsource.C PAGES 4) redraws every page of every folder and re-merges every folder PDF.
- [x] LaTeX write-up of the Friday M = 2-5 runs in the v2.1 note's notation: `Writeup/MultiSourceCrosstalk.pdf`
      (`Writeup/make_writeup.sh`; every number from MakeWriteupFigures.C; regression re-run identical; examples reproduce).
      Finding while writing it: quadrant-worse events are mostly LOW light (46 of 77 below 100 PE, 45 of them M = 2, where
      K ~ 0.47 and K_Q ~ 0.40 = templates predict ~2x the crosstalk); high light: quadrant improves but K_Q would do better.
