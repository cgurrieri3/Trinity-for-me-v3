# allsignal/Writeup - the note on the current crosstalk method + its flowchart (2026-11-16)

Plan `~/.claude/plans/i-have-updates-on-dreamy-rain.md`, steps 2 (write-up) and 3 (flowchart). Decision 97 in
`~/crosstalkremoval/multiprimary/DECISIONS.md`: this is a NEW note for the method used since 14 November; the 13 November note
`multiprimary/Writeup/MultiSourceCrosstalk.pdf` stays as it is, as the record of the earlier methods (cited as [2]).

## Outputs
- 2026-12-04 version (fixes only, on Cedar after the move; DECISIONS 117-130): `CrosstalkRemoval_changes_since_20261125.pdf` marks every
  change against `build/v20261125/` (`CHANGES_FLOW='The flowchart (Fig.~\ref{fig:flow}) changed only in its code line numbers (grey).' ./make_changes.sh build/v20261125`).
  The run outputs make_numbers.sh / make_writeup.sh read are results, not code: on Cedar only, at their old relative paths
  (list + md5 check: `../../logs/notesources_20261204/`); CHECKLIST.md is now `../../docs/CHECKLIST_templates.md`, buildtemplates*.C
  and run_allpixels.sh are in `../../templates/`, runtime_chart/ code is in `../../runtime_chart/`.
- `CrosstalkRemoval.pdf` - the note: method step by step, checks, results of the R7 batch (R8 summary plots), two example
  events, flasher events, CorrectedData, open questions. Front page = what changed since the 13 November note.
- `CrosstalkRemoval_changes_since_20261123.pdf` - every change since the 23 November version marked (2026-11-24: Sec. 5.3 wording on
  events without primaries + front page; `CHANGES_FLOW='The flowchart (Fig.~\ref{fig:flow}) did not change.' ./make_changes.sh build/v20261123`;
  CHANGES_FLOW = the flowchart sentence of the first-page box, default = the 23 November one).
- `CrosstalkRemoval_changes_since_20261120.pdf` - the same note with every change since the 20 November version marked
  (added blue underlined, removed red struck through; numbers compared by value), `make_changes.sh build/v20261120`.
- `Flowchart.pdf`, `Flowchart.png` - one event through the model (blue), one fit round (orange) and CorrectedData (green);
  also Fig. 1 of the note.

## Build
```
kinit                      # /projects (CorrectedData code, test outputs, containers) is Kerberos NFS
./make_writeup.sh          # numbers + figures + flowchart + note, ~1 min
./make_writeup.sh --cost   # also re-runs CostSplit.C on the two CorrectedData test files (ROOT container)
./make_changes.sh build/v20261120   # the changes-marked copy against a saved version (after make_writeup.sh)
```
Before changing the note, save the current version for the next changes copy: `mkdir build/v<date>` and copy
`CrosstalkRemoval.tex`, `CrosstalkRemoval.pdf`, `figures/fc_numbers.tex` (and the flowchart) into it, as `build/v20261120/`, `build/v20261123/`.
The date is typed twice in `CrosstalkRemoval.tex`: `\date{}` (unused) and the hand-made title line - change the title line.
Logs in `logs/`; LaTeX = `XT_LATEX_SIF` of `../../paths.sh` (`DataAnalysis/containers/latex.sif`).

## Where every number comes from
Nothing in `CrosstalkRemoval.tex` or `Flowchart_tikz.tex` is typed except event names and a few per-event values quoted with a
footnote. `make_numbers.sh` writes `figures/fc_numbers.tex` (macros) and `figures/tab_kbright.tex`, `figures/tab_rms.tex`:
- settings: the "model settings" line of the CorrectedData test run `../logs/R9b.out` (what the model really ran with);
- constants and code lines: `grep` of `../CrosstalkRemoval.h`, `../../twoprimary/fit2primary.h`, `../scanAllSignal.C`,
  `../../library/ACCESS.md`, `CorrectedData/scripts/*` (each grep must match, else the script stops and writes nothing);
- results: `../decisionplots/decision_numbers.txt` (R8), `../logs/check_scan_all.txt`, `../logs/R7c_report.txt`,
  `../regress_v5/compare.txt`, `../dev/test3.log`, `../logs/R9a.out`, `../logs/R9b.out`, `../logs/R9b_check.txt`,
  `build/cost_split.txt` (`CostSplit.C`), `../devset_v3/event_20241221_020803_0000_E5/summary.txt`;
- 2026-11-23: `../dev/cyclestop/timing_summary.txt` (`timing_compare.sh`, `check_stops.sh`), `../edgecheck/startDip_20241023_0432.txt`,
  `../edgecheck/template_P164_P165.txt`, `../edgecheck/night_pedestal_shift.txt`, `../satfallback/run5to4_census.txt`, CorrectedData's
  `scripts/*` (current code), `TestDay_cleanprim/` (resources, FlashCut, SlowEvents, checks), `TestRuns/model31a5_20261123/check_*.txt`,
  `FlashLevels/CalibrationCoverage/README.txt`, `../cookie/scan_full/nights/`;
- decision line numbers (`\dec{n}`): `grep` of DECISIONS.md.
`FC_VERBOSE=1 ./make_numbers.sh` prints every macro with its source. It warns if the model md5 the run used differs from the file now.

Figures: copied by `make_writeup.sh` into `figures/dp/` (from `../decisionplots/png/`) and `figures/ex/` (from
`../devset_v3/event_<label>/`); md5s in `build/figure_md5.txt`.

- 2026-11-25: Sec. 5.4 cites where the template suggestions and template files are (`SatTemplateSuggest.sh` / `run_script.sh` line macros); Sec. 5.10
  (first samples) cut to three sentences, no figure (user: no correction is made, DECISIONS 112); Sec. 10.6 run times, 44.0 V files only, hours:
  `~/crosstalkremoval/runtime_chart/make_runtime44.py` (python3_10.sif, --bind /projects) -> `numbers44.txt` (Rt* macros) + `tab_runtime44.tex`
  (rows; make_numbers.sh writes the whole tabular into figures/tab_runtime44.tex so latexdiff never marks inside \cmidrule). Sizes
  `runtime_chart/merged_sizes_20261125.txt` (find on MergedData/Output), bias `runtime_chart/hvcensus.txt`. Backups *.bak20261125_preloc.

## Files
| file | what |
|---|---|
| `CrosstalkRemoval.tex` | the note |
| `Flowchart_tikz.tex`, `Flowchart_standalone.tex` | the flowchart (TikZ) and its one-page wrapper |
| `make_numbers.sh` | every number / setting / code line -> `figures/fc_numbers.tex`, tables |
| `CameraLayout.C` | the camera map, Fig. 1 (2026-11-17): SIABs + quadrants, and one source pixel's receivers, from the model's `CamBin` / `QuadOf`; checks -> `build/camera_layout.txt` (make_writeup.sh step 1b) |
| `CostSplit.C` | CPU per entry by number of primaries, from a `Merged_fc_cr_` file's CrosstalkFit tree |
| `make_writeup.sh` | the build |
| `make_changes.sh` | the changes-marked copy (macros replaced by their values in old and new, then latexdiff) |
| `build/v20261120/` | the 20 November version (tex, pdf, numbers, flowchart), the base of the changes copy |
