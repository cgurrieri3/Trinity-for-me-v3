# Injection test write-up (2026-11-23)

`InjectionTest.pdf`: the injection test of the crosstalk correction (does it remove only crosstalk and keep each pixel's own
signal?), written from the runs already made: `../batch250` (44 V set: 250 hosts, 9770 injections, model `CrosstalkRemoval.h` 1201fe87,
17 Nov 2026; one host is a 42.0 V event), `../pilot20`, `../test_null`, and since 24 Nov 2026 `../batch415_250` (41.5 V set: 250 hosts,
9840 injections, frozen copy of the same model), `../pilot415_20`, `../test_frozen_regress`. Nothing is rerun. A SEPARATE note
(user, 2026-11-24, DECISIONS 116: not referenced from / included in `../../Writeup/CrosstalkRemoval.pdf`).
Versions: `build/v20261123/` = the 23 Nov note (tex, pdf, figures, scripts) saved before the 24 Nov update.

Build: `./make_writeup.sh` (needs a Kerberos ticket: the ROOT container is on /projects).

| file | what |
|---|---|
| `InjectionTest.tex` | the note; every number is a macro from `figures/numbers.tex` |
| `make_numbers.sh` | run facts of both batches (`settings.txt`, `DONE`, `work/report.txt`, `skipped.txt`, `../lists`), host bias from `../../scan_all/nights/*/candidates.txt` (`logs/host_bias_{250,415}.txt`), code line numbers (grep -F, stops if a cited line is gone), the example row, the example pages (gs), then `MakeWriteupFigures.C` twice, `figures/tab_cmp.tex` (44 V vs 41.5 V medians) and `figures/tab_time_both.tex` |
| `MakeWriteupFigures.C` | ROOT, one call per set: numbers (`figures/numbers_data{,_415}.tex`; 41.5 V macros prefixed `Lv`), tables (`figures/tab_*{,_415}.tex`), per-bin medians (`figures/bins{,_415}.txt`) and panels (`figures/<name>_<class>{,_415}.pdf`) from `<batch>/injections.txt`, `<batch>/traces_*.root`, the pilot (and `../test_frozen_regress`); reference lines and NSB band as `../plotInjection.C` (DECISIONS 116); definitions as `../plotInjection.C` |
| `make_writeup.sh` | `make_numbers.sh` + latexmk in `~/trypeakprediction/Writeup/latex.sif` |
| `figures/` | generated; `figures/raw/` = ROOT's PDFs before the gs rewrite (ROOT writes A4 + CropBox + Rotate pages) |
| `logs/` | `MakeWriteupFigures.log`, `latex.log` |

`make_numbers.sh` stops if `../injectAllSignal.C` changed since the batch (its line numbers would no longer match) or if
`../CrosstalkRemoval.h.bak20261117_pedrange` is not the batch's model.
