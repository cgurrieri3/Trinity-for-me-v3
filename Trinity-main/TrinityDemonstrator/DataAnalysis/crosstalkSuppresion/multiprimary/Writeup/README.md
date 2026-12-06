# Write-up: crosstalk removal with several sources in one SIAB (runs of Friday 2026-11-06, M = 2-5)

`MultiSourceCrosstalk.pdf` describes the multi-source crosstalk correction as it ran on 2026-11-06
(`../scan_all/`, `../pages/primary2` ... `primary5`) in the notation of the analysis note
`~/crosstalkremoval/trinity_crosstalk_implementation-2.pdf` (v2.1), which it cites as [1] with equation, section and page at
every use. It covers:
- how the note's steps map onto what ran, and every departure from the note (table in Section 3);
- the template library cases, the scan's selection and counts;
- the procedure for one event: baseline, sources (20 PE raw rule), single fits, the joint fit (normal equations, pair time
  scans, sweeps), the factor K and the mode-B loop, the correction (note eq. 6 with scales K / kappa / 1);
- checks (regression re-run, reproducibility of the example events), results per M, example events with their pages;
- what is not behaving and ideas to improve the model (Section 10);
- mode A vs mode B (added 2026-11-09): diagram Fig. 1 (Section 6.5) and Appendix A = how mode A (not used: kappa = 1 in the
  fit and on the sources, K only on the SIAB pixels) is calculated, worked example, both modes on the 4 example events.
  The diagram alone: `ModeDiagram.pdf` / `ModeDiagram.png` (for e-mail / slides).

## Build

```bash
./make_writeup.sh             # copy the Friday code, line numbers, example re-run, regression re-run, numbers + plots, LaTeX (~3 min)
./make_writeup.sh --numbers   # same without the example and regression re-runs
./make_writeup.sh --pdf-only  # LaTeX only (after editing the .tex)
```

Needs a Kerberos ticket (the ROOT container is on `/projects`). ROOT: `DataAnalysis/containers/rootandexact.sif`;
LaTeX: `/home/sstepanoff3/trypeakprediction/Writeup/latex.sif` (`LATEX_CONTAINER` overrides).

## How the numbers flow

```
../pages/work/{applytemplatesNsource.C,fitNsource.h,fit2primary.h}, ../scan_all/build/scanNsource.C  (the code that ran)
   -> build/code, build/twoprimary, build/library (copies, md5 in build/md5.txt)
   -> figures/srclines.tex (line numbers by grep, cited as [file:line])
../scan_all/nights/*/counts.txt, ../pages/primaryN/index.txt + event_*/summary.txt, ../regression/
   -> MakeWriteupFigures.C -> figures/numbers.tex (every number), figures/tab_*.tex, figures/fig_*.pdf
example events (first all-real event per M) re-run with the Friday code, VERBOSE -> logs/example_events.log (mode-B rounds)
regressNsource.C re-run -> build/regression/ (compared with ../regression/)
../pages/primaryN/event_<example>/*.png -> figures/ex<M>_*.png
```

The page folders were redrawn on 2026-11-08 (quadrant page, thinner trace lines, PDF line scale; `../DECISIONS.md` 32-34)
with the same fit; `summary.txt`, `camera_pe.txt` and `index.txt` are the Friday files.

## Part II (added 2026-11-10, step 5 of plan shimmying-beaming-squirrel)
- `part2.tex` (input by MultiSourceCrosstalk.tex before "Files and commands"): the 9 Nov re-run (pages_v4: shift delta, quadrant K_Q),
  noise profiles, error study (what keeping crosstalk-only secondaries costs), open points.
- `MakeStep5Figures.C` -> figures/numbers5.tex, tab5_*.tex, fig5_*.png (PNG: ROOT's PDF drew some histogram steps black with LineScalePS 0.6).
- The error study is NOT run by make_writeup.sh: ../errorstudy/run_dump.sh, check_dump.sh, run_errorstudy.sh (see ../errorstudy/README.txt);
  make_writeup.sh copies its numbers_error.tex, tab_error.tex, ErrorStudy.pdf.
- Everything in ADC since 2026-11-10: MakeWriteupFigures.C multiplies the Friday PE files by 24.1; the example pages of Part I come from
  build/example_out_adc (9 Nov code, MP_XSHIFT=0 MP_QUADK=0 = the Friday method; checked = Friday x 24.1).
- The note before all this: ../Writeup.bak20261110_beforestep5/.

## Readable rewrite (2026-11-10, DECISIONS 62)
- One document for newcomers: front page = the changes of 9-10 November (one sentence each, section cited); Overview; the
  current method (Friday steps + 9 Nov shift delta / K_Q as Sections 6.8-6.10); noise; checks; results (Friday, 9 Nov, rms vs
  noise); examples; error study; open issues; files. Appendix A (mode A) unchanged in content.
- part2.tex is merged into MultiSourceCrosstalk.tex and removed (copy: part2.tex.bak20261110_readable).
- Sources moved from the running text into footnotes (\src{...}); decisions cited as [decision n, DECISIONS.md:line] (\dec).
  make_writeup.sh step 2b greps 7 more lines (decisions 37, 41, 42, 48, 59, 61; ACCESS.md pixels).
- Backups of the previous version: *.bak20261110_readable (tex, part2.tex, make_writeup.sh, README.md, PDF).

## After-with-sources panel (added 2026-11-13, DECISIONS 74)
- The camera pages (`camera_before_after`) end with a 4th panel (right): the camera AFTER the correction with the sources unmasked, every pixel
  on one colour scale up to the brightest pixel after the correction, no boxes; its trace row = corrected traces, sources on the y scale.
  (A first version the same day showed the raw event; you asked for the after image instead - backups *.bak20261113_rawpanel.) Code: `../applytemplatesNsource.C` (and `../../multisiab/applyMultiSIAB.C`).
- make_writeup.sh step 1c copies the CURRENT code to build/code_now; step 3c draws the example pages with it (MP_XSHIFT=0 MP_QUADK=0
  = Friday method; check build/example_adc_check.txt -> figures/example_adc_check.tex). So Figs. 11-14 also show decision 61's
  before / after source boxes. Camera figures are 1.18 x textwidth (centred). Front page: "What changed on 13 November 2026".
- Backups: *.bak20261113_3panel (tex, pdf, make_writeup.sh, README.md), figures.bak20261113_3panel/ (old ex*_camera PNGs).
