# How to access the crosstalk templates

This file explains how to read the template library and apply it to a raw event. It is meant for Phase 5, when the
subtraction goes into EventCleaning; nothing in EventCleaning uses it yet.

## What is where

| Path | What |
|---|---|
| `CrosstalkTemplates_v1.root` | The packed library: every source pixel's templates in one file, one object per source and case. This is what code should read. |
| `CrosstalkTemplates.h` | Header-only loader (namespace `xtalk`). It reads an object the first time it is asked for, then keeps it in memory. |
| `accessexample.C` | A worked example that corrects one held-out event and checks the result against `applytemplates_camera.C`. |
| `PrimaryPixel<NNN>/templates/P<r>.txt` | The same numbers as text, one file per receiver `r` of source `NNN`, all cases side by side (plus `.png`). |
| `PrimaryPixel<NNN>/data/response_unsat/`, `response_sat/` | The original outputs of `buildtemplates.C` and `buildtemplates_sat.C` that the library was packed from. |

## Conventions

- **Pixels.** Source = the pixel with the big pulse. Receivers are the source's 15 SIAB mates (same SIAB, `pixel/16`) and
  the 48 pixels of its 8x8 quadrant outside that SIAB (`CameraBin` x/8 and y/8 equal to the source's). The other 192
  pixels have no template: they get no crosstalk from this source.
- **Signal polarity.** y = pedestal − raw, so pulses are positive. The pedestal of a channel is the mean of samples 0–99,
  the same as the cleaning's `Pulse::CalcPedestal(100)`.
- **Correction.** raw′(n) = raw(n) + z(n) in ADC, applied to the raw trace before pedestal subtraction and calibration.
  Take the pedestal again from raw′. Only receivers are corrected, never the source itself.
- **Time grid.** u in ns, 2120 bins of 2.5 ns starting at u = −2500 ns, with values at the bin centres. Between bin
  centres use linear interpolation (`xtalk::Interp`, the same as `buildtemplates.C:94-97`). Sample n of a trace sits at
  t = 10 n ns.

## The seven cases

| Case (index, name) | When | Receivers | Formula | Unit of the stored template |
|---|---|---|---|---|
| 0 `mates_low` | unsaturated source, A < 1500 ADC | 15 SIAB mates | z(t) = A · T(t − t0) | per ADC of A |
| 1 `mates_high` | unsaturated source, A ≥ 1500 ADC | 15 SIAB mates | z(t) = C(t − t0) | ADC |
| 2 `quadrant` | unsaturated source, any A | 48 quadrant pixels | z(t) = A · T(t − t0) | per ADC of A |
| 3–6 `sat_run1..4` | saturated source with 1–4 samples at the floor | 15 mates, then 48 quadrant pixels | z(t) = C_n(t − t_half) | ADC |

- **A and t0 (unsaturated source).** Find the source's peak sample k0, the largest y in samples 230–250. Then fit the
  primary template `P<NNN>/primary` (peak = 1 at u = 0) to y over samples k0−4..k0+6. A is solved analytically; t0 comes
  from a 0.25 ns scan over ±10 ns plus a parabola. `xtalk::FitPrimary` does exactly this; it is the code of
  `buildtemplates.C` / `applytemplates_camera.C`.
- **Floor run and t_half (saturated source).** The floor run is the number of source samples with raw ≤ 1 ADC in samples
  200–299. t_half is where the rising edge crosses half of (pedestal − lowest raw), linearly interpolated
  (`buildtemplates_sat.C`).
- **Floor runs of 5 or more samples.** No template exists. `SatCase` returns −1: leave the event uncorrected and count it.
- **A missing saturated run.** If a floor run had no build events for a source, its object is absent and `Get` returns
  nullptr.

## Flags (information only; the templates are applied to every event)

The `pairs` tree has one row per source × case × receiver. `xtalk::Library::Pair()` returns it.

| Field | Meaning |
|---|---|
| `events` | build events behind that pair's template |
| `calibrated` | the analysis note's rule: prediction error ≤ half the channel's noise. Many pairs fail it while still correcting well on held-out events; see `figures/responses/heldout_diagnostic.png` |
| `low_statistics` | a saturated floor run with fewer than 10 build events |
| `not_checked` | a run with one event, which could not get the leave-one-out extra-pulse check |

The `sources` tree has one row per source: event counts, events flagged by step 7 and skipped as flat state, held-out
rms before and after, and the step at the 1500 ADC split. Events that step 7 would reject are listed in each
`data/response_*/step7_flagged.txt`; they are still in the templates, awaiting a decision.

## Reading it in code

```cpp
#include "CrosstalkTemplates.h"          // from ~/crosstalkremoval/library/
xtalk::Library lib;
lib.Open("CrosstalkTemplates_v1.root");  // reads provenance + pairs (~ms); no templates yet

// unsaturated source s with fitted A (ADC) and t0 (ns): every mate m and quadrant pixel q
int cm = xtalk::Library::UnsatCase(A, /*isMate=*/true);
for (int n = 0; n < 512; n++) raw_m[n] += lib.Predict(s, cm, m, 10.0*n, t0, A);
for (int n = 0; n < 512; n++) raw_q[n] += lib.Predict(s, xtalk::kQuadrant, q, 10.0*n, t0, A);

// saturated source with floor run nf and t_half (ns)
int cs = xtalk::Library::SatCase(nf);    // -1: no template, leave the event uncorrected
if (cs >= 0) for (int n = 0; n < 512; n++) raw_r[n] += lib.Predict(s, cs, r, 10.0*n, t_half, 0);

lib.PrintStats();                        // objects read, MB in memory, read time
```

`Get(source, case)` returns all receivers of one source and case at once (`receivers`, `T[row][bin]`), for code that
loops over receivers itself. Set `lib.verbose = true` to get one line per object read.

## Size and speed

- About 0.7 MB per source for the three unsaturated cases and 0.5 MB per saturated floor run.
- About 0.7 GB in memory if all 256 × 7 objects are loaded. Condor jobs request 2 GB (`submit_night_list.sh:61`), which
  is why the loader only reads what an event needs.
- The read times measured from `~/crosstalkremoval/library` are in `../docs/CHECKLIST_templates.md` (Phase 4, library check).

## Phase 5 note

Condor jobs bind only the TrinityDemonstrator tree (`run_night_condor.sh:23-25`), not `$HOME`. Before the cleaning can
use the library, copy `CrosstalkTemplates_v1.root` and `CrosstalkTemplates.h` under `/projects`, together with a
`SOURCE.md` that records their md5s. Reads there run at about 3 MB/s per reader.

## Checking it

- `root -l -b -q 'checklibrary.C+("library/CrosstalkTemplates_v1.root","library","all")'` (from `~/crosstalkremoval`)
  compares every value with the text files.
- `root -l -b -q 'library/accessexample.C+("library/CrosstalkTemplates_v1.root",181,"library/PrimaryPixel181/data",0)'`
  corrects one held-out event and compares it with `applytemplates_camera.C`.
