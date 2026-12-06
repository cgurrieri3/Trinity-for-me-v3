# CLAUDE.md - crosstalkSuppresion

For any Claude Code session that picks up the Trinity crosstalk work. Read this first, then `README.md` (folder map, how to run).
Last updated 2026-12-05.

## What this is

Removes electronic crosstalk from the Trinity demonstrator camera traces, in raw ADC, before pedestal subtraction and calibration.
The model in use is `allsignal/CrosstalkRemoval.h` (the PI's method, DECISIONS 77 onward; settings `AS_*` described in its header).
It reads the template library through `library/CrosstalkTemplates.h` and the source fit in `multiprimary/fitNsource.h`
(built on `twoprimary/fit2primary.h`). Production on all data runs in a separate folder, `DataAnalysis/CorrectedData` (see below).

## Where things live

| What | Where |
|---|---|
| Live folder (code runs and is edited here) | Cedar: `/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/crosstalkSuppresion`. From Phoenix: `/storage/cedar/cedar_cos/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/crosstalkSuppresion`. Needs a valid Kerberos ticket: an expired one shows up as "Permission denied". |
| Git | github.gatech.edu `aotte6/Trinity`, this folder only: code, READMEs, notes (tex + PDF + figures), `DECISIONS.md`. No data, no run outputs, no logs. |
| On Cedar only | `library/CrosstalkTemplates_v1.root` + its 256 `library/PrimaryPixel<NNN>/` build folders, `library/v1_satcandidates/` (the v1 saturated candidate lists, see its README.txt), `overlays/`, `backups/`, `templates/pools_backup/*.tar.gz`, the contents of `logs/`, and `.backup/crosstalkremoval_20261202/` (full archive of the old development folder, `MANIFEST.tsv` lists every part with md5). |
| Old development folder | `~/crosstalkremoval` on the lab machine, owner's home. Its CODE is frozen since 2026-12 (the code lives here now). The owner's own work log and session notes (`STATUS.md`, `HANDOFF_*.md`) stay there and are the owner's; nobody else needs them. Paths in `DECISIONS.md` and the notes that start with `~/crosstalkremoval/` point there; the same relative path is inside the `.backup/` archive. Nothing that runs reads from it. |
| Production (crosstalk -> flasher -> gain on all nights) | Cedar `DataAnalysis/CorrectedData`, not in git and NOT part of this folder: do not move or edit it from here. Start with its own `CLAUDE.md` (Cedar only); its `README.md` has the rules, the Phoenix Slurm (`slurm/`) and HTCondor (`condor/`) scripts. Its model copy `scripts/crosstalk/allsignal/CrosstalkRemoval.h` must equal this folder's (md5 in its README section "Model copy"). |
| Machine paths | `paths.sh` (`XT_*`); every `run_*.sh` sources it. Override with environment variables, never hard-code a path. |

## Current state (2026-12-05)

- Model md5 (first 8): `CrosstalkRemoval.h` fdbe178b, `fitNsource.h` bde037fb, `fit2primary.h` 30f5edbb, `CrosstalkTemplates.h` 6437f8a5,
  library `CrosstalkTemplates_v1.root` 825e72ce. CorrectedData's copy = fdbe178b.
- Note: `allsignal/Writeup/CrosstalkRemoval.pdf` of 4 December 2026 (approved by the owner 2026-12-05), with
  `CrosstalkRemoval_changes_since_20261125.pdf` and `Flowchart.pdf`. Study notes: `allsignal/{cookie,flatcheck,injection}/Writeup/`,
  `multiprimary/Writeup/MultiSourceCrosstalk.pdf`.
- Cedar copy validated 2026-12-03: `tests/v20261203/REPORT.txt` (builds, notes, scans and corrections reproduce the lab-machine results).
- CorrectedData run state changes daily: read its `README.md` and `Output/slurm/`, not this file.
- Open or parked. Do not start any of these without the owner's go:
  - Low-amplitude templates (`lowamp/`): parked 2026-12-01.
  - Weak 100-240 ADC templates (`lowamp/weak100/`): built, OFF (DECISIONS 125).
  - Whole-SIAB oscillation events (`|K_S|` > 1000; the whole trigger SIAB rings with a ~140 ns period in the raw traces): not flagged
    yet, still `isGood` 1. Decision plots come first.
  - High-amplitude quadrant template case: an idea only, not in the model.
  - Missing saturated templates are flagged, and `CorrectedData/scripts/SatTemplateSuggest.sh` suggests a build. Never built
    automatically (DECISIONS 111). It reads the v1 reference from `library/v1_satcandidates/` and `library/PrimaryPixel<NNN>/` here on Cedar
    and writes `resources/sat_templates/*_phoenix` or `*_labmachine` in the CorrectedData output root (2026-12-05).
  - About 30 study scripts under `allsignal/dev/` and similar still write a local `logs/` folder instead of `XT_LOGS`.

## Decisions

`multiprimary/DECISIONS.md` is the record of every choice: 130 numbered entries, oldest first. It sits in `multiprimary/` for
historical reasons (it started with the multi-source work) but covers the whole project. Entries 1-75 belong to the earlier
multi-source method; the PI's method starts at 76. Later entries often replace earlier ones ("replaces DECISIONS N"), so search
for an entry's number before relying on it. Earlier plan steps: `multiprimary/CHECKLIST.md`, `docs/CHECKLIST_templates.md`.

In force today:

| Topic | Rule | Switch (default) | DECISIONS |
|---|---|---|---|
| Primaries | By amplitude only, no connection rule. Trigger SIAB: its brightest pixel + pixels > 20 % of it and >= 240 ADC raw; other SIABs: pixels > 240 ADC raw; saturated pixels always | `AS_PRIMRULE` 1 | 77, 79 |
| Trigger SIAB | The hardware trigger cell (ROIMusic); fallback to the brightest pixel's SIAB, kept for performance | `AS_TRIGFALLBACK` 1 | 78, 115, 118 |
| SIAB fit | Every pixel has its own signal; one K_S, delta_S per SIAB fitted jointly; primaries added brightest first | `AS_SIGNALS` 1, `AS_STAGES` 1 | 77 |
| Lone primary | K fitted, as for several primaries | `AS_LONEK1` 0 | 90 |
| Quadrant step | K_Q, delta_Q per quadrant; K_S, delta_S fixed | | 80 |
| Later SIABs | Earlier SIABs' quadrant crosstalk removed from all pixels provisionally, then primaries searched on the cleaned traces | `AS_CLEANPRIM` 1 | 105 (reverses 91) |
| Pedestal | Mean of samples 0-99, no allowed range | `AS_PEDRANGE` 0 | 100 |
| Saturated primary without its template | Next shorter floor-run template; floor runs >= 5 use run 4 | `AS_SATFALLBACK` 2 | 107, 113 |
| Convergence | 2-cycle stop; caps: K_S 20 rounds per stage, K_Q 5 rounds | `AS_CYCLESTOP` 1 | 110, 114 |
| Secondaries | Never dropped. `*_iter` folders are an error study, never a result | | 54, 60 |
| Weak templates | OFF | `AS_WEAKADC` unset | 125 (replaces 121, 122) |
| Template edge artefact (samples 0 to ~8) | Not corrected, leave it | | 112 |
| CorrectedData | Crosstalk-removed ADC as integers, original polarity; fit details in text files; flashes not corrected; cookie events `isGood` 0; dead pixels set to 0; 44.0 V (43.9 V counts as 44.0) and 41.5 V corrected, 42.0 V bad; phases crosstalk / flasher / gain run on their own; dim-flash rule | `CD_*` in CorrectedData | 98, 101, 102, 108, 109, 117, 119, 120, 124, 126-130 |

Replaced, do not bring back: the 482 ADC (20 PE) raw source cut of the multi-source method (now the rule above; still reachable as
`AS_PRIMRULE` 0 for regressions); iterated dropping of secondaries (42-44, abandoned in 54); K = 1 for lone primaries (75, 87 -> 90);
"fake primaries stay" (91 -> 105); the 0.001 PE output (94 -> 98).

## Working rules (the owner's, for every session)

- **Ask first** before: any physics choice (cut, threshold, new case, flag), a model change, a push or merge, any Phoenix or HTCondor
  submission, deleting anything. For a physics choice, make the decision plots first and show them, then ask: the distribution with
  the candidate cuts marked, example events kept and removed, and the effect night by night.
- **Record every choice** in `DECISIONS.md`: the next number (read the last number first, because more than one session writes this
  file), date, the owner's words in quotes, what changed (file and new md5), how to undo it. Say which choices were the assistant's.
- **Units are ADC.** Never write "PE" in anything new (pages, plots, logs, notes): write "482 ADC raw", not "20 PE". Plots show whole
  ADC; machine-readable files keep full precision. Existing file and folder names stay as they are.
- **Noise.** An event's rms is compared with that event's own noise (rms of samples 0-99), never with a noise pooled over nights.
- **Fits.** Judge them with the owner's criterion as the pages show it. Look at the pages before calling a fit failed.
- **Templates** are never built automatically.
- **Running.** Everything runs inside `rootandexact.sif` through the `run_*.sh` scripts. Do not use host Python or ROOT.
- **Never overwrite a script that running jobs use** (bash reads a script as it runs): write a new file, then `mv` it into place.
- **Model changes.** Keep a dated backup (`*.bak<YYYYMMDD>_<why>`) and record the new md5. CorrectedData's copy must then be
  re-copied and its README md5 updated: ask first, because runs may be using it.
- **Code.** Readable helpers; per-event diagnostics behind a `cout` switch (like `AS_VERBOSE`).
- **Write-ups** are LaTeX notes in `*/Writeup/`. Every number and statement has a source (file:line, log, script output); every
  variable is defined; legends never cover data; say "saturation", not "rail". Before editing a note, save `build/v<date>/`, then
  run `make_writeup.sh`, then `make_changes.sh build/v<date>` for the marked-changes PDF.
- **Files for the owner:** real copies, not symlinks. Rewrite ROOT landscape PDFs with `gs -q -o out.pdf -sDEVICE=pdfwrite -dUseCropBox in.pdf`.

## Git

Edit and run on Cedar. To update git: copy the changed files into a clone of the repo, commit, and push only with the owner's OK.
Afterwards check that every tracked file of this folder on Cedar matches git (md5). The lab machine's clone is
`/data/TrinityLabComputer/Trinity` (branch `main`); other people's uncommitted files live there, so commit only your own paths.

## Keeping this file current

When a session changes the state, update "Current state" with the date, add a row to the decisions table when a default changes,
and commit this file with the code. Keep it short: details belong in `DECISIONS.md` and the READMEs.
