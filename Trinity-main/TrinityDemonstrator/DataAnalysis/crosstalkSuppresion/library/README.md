# Crosstalk template library (Phase 4)

Each source pixel ("primary") has its crosstalk templates built from its own single-pixel muon events: 3 unsaturated
cases and 4 saturated floor-run cases. The plan is `~/.claude/plans/i-want-to-create-melodic-twilight.md`; progress and
numbers are in `../docs/CHECKLIST_templates.md` (Phase 4). How to read the templates from code is in [ACCESS.md](ACCESS.md).

## Settings (decided 2026-11-04)

- Nights 20241001–20251231.
- Pedestal: mean of samples 0–99.
- Held-out: every 10th night in time order, in both chains.
- No hand vetoes.
- Glitch veto: a pixel's candidates are removed on its burst nights only (`../templates/burst_nights.txt`; P74 and P77).
- Flat-state events (the 20 channels P6 … P244 dead flat): flagged and left out of everything.
- Step 7 extra-pulse check: flags only; flagged events stay in the templates.
- Saturated quadrant noise cut: none.
- Saturated cases: floor runs 1–4 from their own events; under 10 events a run is flagged `low_statistics`.

The decision pages: code and `README.txt` in `../templates/decisionplots/`; the pages themselves (made on the lab machine) are kept in `../.backup/crosstalkremoval_20261202/decisionplots.tar.zst`.

## Per receiver pixel: `ReceiverTemplates_all.pdf`

The library turned around (2026-11-05, `../templates/receivertemplates.C`, `../templates/run_receivertemplates_all.sh`): for each pixel R, every
template it receives when one of the other 63 pixels of its quadrant is the primary, blue = same SIAB (15), green = same
quadrant, other SIAB (48). 7 pages per pixel, 1792 pages in pixel order (PDF bookmarks "P<R> ..."): 1 camera map + missing
templates, 2 unsaturated A < 1500 ADC (drawn at A = 1000 ADC), 3 unsaturated A >= 1500 ADC (SIAB constant, quadrant at
A = 1500 ADC), 4-7 saturated floor runs 1-4 (shared y range). Low-statistics pairs dashed. Values are read from
`CrosstalkTemplates_v1.root`, not recomputed. 194 MB.


## Per source pixel: `PrimaryPixel<NNN>/`

| Folder | What |
|---|---|
| `figures/correlation/unsaturated/` | `linearity<NNN>.png` (+ `_mates`), `correlation<NNN>_all256.png` (256 panels), one `correlation_P<r>_vs_P<NNN>.png` per receiver (all A, `_Abelow1500ADC`, `_Aabove1500ADC`) |
| `figures/correlation/saturated/` | the same for the saturated build events, plus `_byfloorrun` versions and the floor run on x (`*_vs_floorrun.png`) |
| `figures/correlation/combined/` | unsaturated (grey) and saturated (green) together, per receiver, all A and above 1500 ADC, plain and `_byfloorrun` |
| `figures/overlays/unsaturated/` | `overlay_P<p>.png` for all 256 pixels in ADC; normalised (`_normA`, `_normpeak`) and A-split versions for the source and its 63 receivers; `combined_*.png` |
| `figures/overlays/saturated/` | all 256 in ADC and `_normpeak` for the source and its 63 receivers, coloured by floor run |
| `figures/responses/unsaturated/`, `saturated/` | the template pages of the build macros (template shapes, proportionality, linearity / held-out model, rms before/after, ...); camera images before and after the correction for held-out events |
| `figures/responses/heldout_diagnostic.png` | every held-out event's rms after the correction / its noise; `heldout_outliers.txt` lists events above 2x (candidates for removal) |
| `templates/` | `P<r>.txt` + `.png` for each of the 63 receivers (all its cases side by side), `P<NNN>_primary.txt` |
| `images/unsaturated/`, `images/saturated/` | an event picture (`log/`, `linear/`) of every build event used to train the templates, and `selected_images.txt` |
| `gifs/` | empty for now |
| `data/` | everything the chain wrote: image indexes and splits, `response_unsat/`, `response_sat/` (templates, `events.txt`, `proportionality.txt`, `flat_state_events.txt`, `step7_flagged.txt`), `applied_unsat/`, `applied_sat/` (held-out corrections), `timing.txt`, `logs/` |

Made by `../templates/run_allpixels.sh prod library <pixels>` (run in `templates/`, so a rebuild lands in `templates/library/`). All figures use the source's build events: the events behind its
templates, without flat-state events.
