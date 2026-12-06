# crosstalkSuppresion

Removes electronic crosstalk from the Trinity demonstrator camera traces. A bright pulse in one pixel (the *source*)
induces a ringing signal in the other pixels of its SIAB (16 pixels) and, weaker, in the other 48 pixels of its 8 x 8
quadrant. Pixels in other quadrants get none. The crosstalk is predicted from measured templates and subtracted from the
raw trace in ADC, before pedestal subtraction and calibration.

Everything runs inside the `rootandexact.sif` container (ROOT + ExACT). The machine paths are all in `paths.sh`.

Picking up the work (people or Claude Code sessions): read `CLAUDE.md` first. It has where everything lives, the current
state, the decisions in force and the working rules.

## Folders

| Folder | What it holds |
|---|---|
| `paths.sh` | Container, bind list, raw-data archive, overlay folder, scratch, LaTeX container, log folder (`XT_LOGS`), event-plots scripts (optional). Sourced by every `run_*.sh`. |
| `logs/` | Logs of this folder's own runs (`XT_LOGS`): `logs/templates/` (template builds), `logs/allsignal/` (`run_applyAllSignal.sh`, `run_batchAllSignal.sh`). Only `logs/README.md` is in git. |
| `templates/` | Rebuilding the template library from raw data: finding single-primary events, building the unsaturated and saturated templates of every source pixel, packing them. Run every script from inside `templates/`. Its `library/` subfolder is the build area. |
| `library/` | The library in use: `CrosstalkTemplates.h` (reader), `ACCESS.md` (how to read it), `accessexample.C`. The packed file `CrosstalkTemplates_v1.root` (502 MB, md5 `825e72ce06ca90cd02e1bc311b52c406`) is not in git; on Cedar it is in this folder. |
| `twoprimary/` | `fit2primary.h`, the two-source fit that `multiprimary/fitNsource.h` builds on. |
| `multiprimary/` | The correction for events with several sources in one SIAB: scan, joint fit, mode-B correction, pages. `DECISIONS.md` and `CHECKLIST.md` record every choice. |
| `allsignal/` | **The crosstalk model in use** (the PI's method, DECISIONS 76 onward): `CrosstalkRemoval.h` (header only: `xtr::Model`, settings `AS_*`, described in its header), `AllSignalPages.h` (per-event pages), `applyAllSignal.C` + `run_applyAllSignal.sh` / `run_batchAllSignal.sh` (correct a list of events, tables + pages), `scanAllSignal.C` + `run_scanAllSignal.sh` (the scan that finds and classes events), `lists/` (event lists the runs read: `devset.txt`, `forced_old.txt`, ...). Subfolders: the studies the notes cite (`decisionplots/`, `satfallback/`, `edgecheck/`, `trigcheck/`, `zerocheck/`, `cookie/`, `flatcheck/`, `injection/`, `listevents/`, `dev/<study>/`), each with its code and README; and `Writeup/` (the note `CrosstalkRemoval`). |
| `lowamp/weak100/` | The builder of the 100-240 ADC ("weak") templates (DECISIONS 121, 125). The templates exist but are OFF by default (`AS_WEAKADC` unset) since 2026-11-30. |
| `docs/` | The method notes (PDF), the project record of the template work (`CHECKLIST_templates.md`) and the md5 of every code version (`SOURCE_md5.md`). The records name the folders where the work was done. |

On Cedar (`/projects/.../DataAnalysis/crosstalkSuppresion/`) there are also `backups/` and `overlays/` (per-pixel overlay
pages, about 0.7 GB per pixel), the template library `library/CrosstalkTemplates_v1.root`, and the scan pools as archives
in `templates/pools_backup/` (`pool.tar.gz`, `pool_sat_search.tar.gz`, `pools_sat_list.tar.gz`; unpack them in `templates/`
to rebuild templates without rescanning the raw archive), and `library/v1_satcandidates/` (the v1 saturated candidate lists
`P<NNN>/events/<night>.txt`, extracted from `pools_sat_list.tar.gz` on 2026-12-05; read by `CorrectedData/scripts/SatTemplateSuggest.sh`).
None of these are in git.
`.backup/crosstalkremoval_20261202/` holds the full archive of the development folder (code, outputs, logs; `MANIFEST.tsv`
lists every part with its md5 and entry count): the outputs and old logs that the notes and some studies read are there.

## Needed from outside this folder

- `../event_cleaning/TimeWalkCleaning/CameraOrientation.h` (pixel -> camera bin, `CameraBin`). It is included with a
  relative path, so this folder must sit in `DataAnalysis/` next to `event_cleaning/`. The header is in git (commit
  aebc201) and in the live `/projects` tree.
- The raw merged data under `XT_ARCHIVE` (paths also inside `templates/lists*/<night>.txt`), readable with a Kerberos ticket.

## Rebuilding the templates (`templates/`)

Run from `templates/`, in this order. Every step skips work already done, so a stopped run can be restarted.

| Step | Command | Output |
|---|---|---|
| S1 unsaturated scan, every night | `./run_scan.sh 8 $(cat nights_scanned.txt)` | `pool/<night>/` |
| S2 saturated search | `./run_search_sat.sh 8` | `pool_sat_search/<night>/` |
| S3 saturated scan per pixel | `MODE=session ./run_scan_sat_allpixels.sh "$(seq -s ' ' 0 255)" 8` | `pools_sat_list/P<NNN>/` |
| S4 glitch-night veto | `./make_veto_glitchnights.sh` | `veto_glitchnights.txt`, `burst_nights.txt` |
| S5 per-pixel chain, the 20 pixels without a cap | `./run_allpixels.sh prod library "$(tr '\n' ' ' < pixels_started_before_cap.txt)" umerge,ubuild,uapply,smerge,ssplit,sbuild,sapply,index,templates,images,ucorr,scorr,layout 8` | `library/PrimaryPixel<NNN>/data/` |
| S5 the other 236 pixels, at most 1000 unsaturated events each | `UCAP=1000 ./run_allpixels.sh prod library "<the other pixels>" <same stages> 8` | `library/PrimaryPixel<NNN>/data/` |
| S6 pack | `packtemplates.C+("library","library/CrosstalkTemplates_v1.root","all")` (in the container) | `library/CrosstalkTemplates_v1.root` |
| S7 check, value by value | `checklibrary.C+("library/CrosstalkTemplates_v1.root","library","all")` | log |

- The published library was built this way: pixels 0-18 and 181 (`pixels_started_before_cap.txt`) kept
  every candidate event, the other 236 pixels at most 1000 (`UCAP=1000`). `run_batch_resume.sh` is the script that did
  the second part plus S6, S7 and the overlay pass (`uover,sover` -> `XT_OVERLAYS`); `run_batch_all.sh` did S3, S4 and
  the first part.
- One pixel only: `./run_allpixels.sh prod library "181"` (stages and workers optional, see the script header).
- The settings above (glitch veto, flat-state events, step-7 threshold, saturated noise cut) were decided on the pages of
  `decisionplots/` (P157, 2026-11-04; `decisionplots/README.txt`, code there, the pages in the home archive).
- The library in use is `../library/`: `CrosstalkTemplates_v1.root` (what the model and CorrectedData read) and its 256 build
  folders `PrimaryPixel<NNN>/` (templates as text, event lists, figures; 85 GB, on Cedar only, not in git; copied from the lab
  machine 2026-12-03). A rebuild run from `templates/` lands in `templates/library/` and leaves the library in use alone. To use
  a rebuilt library, keep the old `../library/` contents elsewhere first, then copy `templates/library/CrosstalkTemplates_v1.root`
  and its `PrimaryPixel<NNN>/` folders to `../library/`.
- The pools from the published build (S1-S3 outputs, about 11 GB) are backed up on Cedar in `templates/`, so S5-S7 can
  be rerun without rescanning the raw data.

## Correcting events with several sources in one SIAB (`multiprimary/`)

| Step | Command | Output |
|---|---|---|
| Scan for events | `./run_scanNsource.sh scan_all` (settings: `settings_scan_all.txt`) | `scan_all/nights/<night>/sources.root` |
| Correct + pages, events with N = 2-5 sources | `./run_pages.sh "2 3 4 5" pages_v5 6` | `pages_v5/primaryN/event_<label>/`, `index.txt`, merged PDFs |
| A few events | `./run_applyNsource.sh <list: night file entry> <outdir>` | `<outdir>/` |
| Every mode-B round printed | `tools/run_verbose.sh <events: night file entry N> <log>` | the log |

Settings (environment): `MP_XSHIFT` = time shift of the prediction (2 = 0.1-sample grid from -1 to +1, default;
1 = whole samples; 0 = none), `MP_XSHIFT_STEP` (default 0.1), `MP_QUADK` (1 = quadrant pixels x K_Q, default).
`run_pages.sh` refuses to write into an existing output folder that has a `DONE` file.

Checks: `./run_regressNsource.sh` compares `fitNsource.h` with the one- and two-source fits (needs the two-primary
pools, not in git). `tools/cmp_runs.sh <new> <old>` compares two runs' result files.

## Correcting events: the model in use (`allsignal/`)

Run from `allsignal/`. Every setting is an `AS_*` environment variable read by `xtr::Settings::FromEnv()`; the defaults are
the method of the notes and are listed in the header of `CrosstalkRemoval.h`.

| Step | Command | Output |
|---|---|---|
| Scan for events (classes, stored events per night) | `./run_scanAllSignal.sh scan_all` | `scan_all/nights/<night>/events.root` |
| Correct a list of events, one process | `./run_applyAllSignal.sh lists/devset.txt <outdir> [scan dir] [pages] [pdfs]` | `<outdir>/` tables, pages |
| Correct a list of events, in parallel | `./run_batchAllSignal.sh <event list> <outdir> [workers]` | `<outdir>/applied_summary.txt`, `siabs.txt`, `quadrants.txt`, merged PDFs |

Both refuse to write into an existing output folder. The model reads `../library/CrosstalkTemplates_v1.root` (not in git,
see `library/`).

Whole nights of data are corrected by the apply step in `DataAnalysis/CorrectedData/` (HTCondor and Phoenix). It has its
own pinned copy of the model and is not part of this folder.

## Write-ups

| File | What it is |
|---|---|
| `docs/trinity_crosstalk_implementation-1.pdf`, `-2.pdf` | The method notes the work follows (implementation concept v2.0 / v2.1). |
| `allsignal/Writeup/CrosstalkRemoval.pdf` | **The note of the model in use** (version of 25 November 2026): method, decisions, results, the corrected data files, how to rebuild. `make_writeup.sh` rebuilds it (numbers from `make_numbers.sh`), `make_changes.sh` makes a copy with the changes since an earlier version marked. `Flowchart_tikz.tex` is the flowchart. |
| `allsignal/injection/Writeup/InjectionTest.pdf` | Injection test of the crosstalk correction (24 November 2026). |
| `allsignal/cookie/Writeup/CookieEvents.pdf` | Cookie events: a sample to check the cookie-event rule by eye (20 November 2026). |
| `allsignal/flatcheck/Writeup/FlatPixels.pdf` | Flat pixels in the camera traces: the flat-pixel scan of 17 November 2026, sample events added 20 November 2026. |
| `multiprimary/Writeup/MultiSourceCrosstalk.pdf` | The multi-source correction: method, results, error study, noise (note of 13 November 2026). LaTeX source, generated tables (`figures/*.tex`) and the figures it uses are next to it. |
| `multiprimary/Writeup/NotConvergedEvents/NotConvergedEvents.pdf` | The events whose mode-B loop did not converge (2026-11-09), with its source. It was made in `multiprimary/pages/not_converged/` and embeds the per-event pages of `pages/primaryM/`, so it can only be rebuilt where those outputs exist. |

Each note folder holds its LaTeX source, generated tables and the figures it uses. The `make_*.sh` scripts read the
outputs of the runs above, so they need them on disk. LaTeX runs in `XT_LATEX_SIF` (default `DataAnalysis/containers/latex.sif`).
PDFs and PNGs are git-ignored in this repo, so these were added with `git add -f`.
