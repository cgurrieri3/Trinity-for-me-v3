# Where version 2's code comes from

Version 2 starts 2026-11-02. Version 1 (the 1000 images from all pixels, fifth selection) is kept whole in
`v1_1000images_20261102/`, and its own `SOURCE.md` traces those files back to the CARE pulse template code.

Every file here is a copy from `v1_1000images_20261102/`. The md5 is of the version 1 file, so an edit can be traced back.

| File | md5 in version 1 | Edited here? |
|---|---|---|
| `buildtemplate.C` | `2f376af64906080565236fe7fc9d249e` | Yes, see below |
| `mergepulses.C` | `30127ef80d573f81a4be983301e0a40d` | Yes, see below |
| `crosstalkimagepng.C` | `1ff6b8aa498178c5f88c00506fc04cf8` | Yes, 2026-11-03, see below |
| `verify_images.C` | `502533ee1718828d81d915a9bfbca6a0` | No (it reads any list in the `selected_images.txt` format) |
| `rawpath.h` | `3f0ac7109908f0393b76b8a428fd5c81` | No |
| `veto.txt` | `b58cb260cce7ad6ab96b7fb6ee6472a6` | No: the 11 hand vetoes |
| `nights_rank8.txt` | `b614145519e81f08b5c4b6314d9e5692` | No |
| `summarise_scan.sh` | `06dc1df8e3e5564c51a7fa56f2d913fe` | Yes, see below |
| `spread_check.sh` | `008babdeac4cb3a84596ab5db2dad567` | No |
| `lists/<night>.txt` | version 1's unshuffled lists, 159 nights, 34,190 merged files | No |
| `run_scan_pixel.sh` | from `run_nights_hi.sh` (`37a0468039d5dc5ec67d7dbb4cf364f5`) | New driver, see below |
| `run_merge_pixel.sh` | from `run_merge.sh` (`fd952be59adde1831cae56f1b0c6cd0d`) | New driver, see below |
| `run_images_pixel.sh` | from `run_images.sh` (`2c5f9336a115b8008d7b82a76c3cd083`) | New driver, see below |
| `linearity.C`, `run_linearity.sh` | new 2026-11-03 | New, see below |
| `pixeloverlays.C`, `run_pixeloverlays.sh`, `paircorrelation.C` | new 2026-11-03 | New, see below |
| `combinedtraces.C` | new 2026-11-03 | New, see below |
| `buildprimary.C`, `run_buildprimary.sh` | new 2026-11-03, guided by TrinitySims `CARE/macros/pulse_template/` | New, see the end |

## Every edit

### `buildtemplate.C`
- New last argument `SOURCEPIXEL` (-1 = any pixel, the version 1 behaviour). An image whose brightest pixel is not
  `SOURCEPIXEL` is dropped after the crosstalk check, with its own counter and report line. Because the check comes
  first, `crosstalk_checks.txt` still lists the images of every pixel.

### `mergepulses.C`
- New last argument `chronological` (default false, the version 1 behaviour). When true, the chosen pulses are numbered in
  time order (night as listed in the dirs file, then the order the night's scan found them) instead of one night after
  another in turn, and the "band not filled" warning is skipped, since taking everything never fills the requested number.

### `summarise_scan.sh`
- Reads `pool<pixel>/` instead of `pool/`, takes the pixel as an argument, and also adds up the "brightest pixel is not
  <pixel>" counter.

### `run_scan_pixel.sh` (from `run_nights_hi.sh`)
- Reads every file of each night in list order: no 40-image stop, no shuffle (the shuffle only spread a capped sample).
- Passes the source pixel as `SOURCEPIXEL` and writes to `pool<pixel>/`. All other arguments as version 1:
  `"Test",1000000,10.0,40,51,dump,200,100,230,250,8,1,0.30,2410,3615,<pixel>`.

### `run_merge_pixel.sh` (from `run_merge.sh`)
- `NMAX` and `MAXPERNIGHT` 1,000,000, so every candidate is visited, and `chronological` true.
- Same cuts as version 1's fifth selection: saturation window 20-4075 ADC, event health (30 ADC, 5%, 3x), `veto.txt`,
  one-source rules 1-3 at 10 and 14 PE. Writes `images<pixel>/`, `template_source<pixel>.txt`, `logs/merge<pixel>.log`.

### `run_images_pixel.sh` (from `run_images.sh`)
- Every image goes in the GIF (`nrandom` 0), in time order. Output names carry the pixel.

## Relaxed rules, 2026-11-03

Reason: step 3.1 of the analysis note `trinity_crosstalk_implementation-1.pdf` (Implementation concept v2.0, 2026-11-02;
md5 `35e7c8630f15d175837801ead1986a5b`, copied from `~/Downloads/`): "Select single-pixel muons. Start with strong,
unsaturated primary pulses fully contained in the record. Allow small responses in other channels: those are the crosstalk
to be measured. Requiring them to be zero would bias the result." It also says "Collect many such events for each source
pixel", so the scan now keeps every source pixel and the merge picks one pixel, up to 1000 images.

The files and outputs before this change are in `superseded/20261103_before_relaxed/`: `buildtemplate.C`
(`f8aa33512c4e56643ab2b083df49ad72`), `mergepulses.C` (`6740aee7e94521f83167ef8ec524814f`), `run_scan_pixel.sh`
(`bd3237f16a80f95874f2d13a6e069ea1`), `run_merge_pixel.sh` (`602443e301aaac97409fb96adc4bc023`), `summarise_scan.sh`,
`run_images_pixel.sh`, the strict P157 pool `pool157/` (155 of 159 nights finished) and its scan logs. The old calls of
both macros still give the old result: every new argument defaults to the old behaviour.

What the strict rules did to the other channels, measured before the change:

| Old cut | What it did | Why it goes or changes |
|---|---|---|
| Crosstalk present: 12 of 15 SIAB mates >= 4 PE peaking +1..+4 bins late | Rejected 234 of 88,581 images | Selects on the quantity to be measured, from each mate's own largest sample (the note: never align a receiving channel to its own largest sample) |
| Next brightest pixel anywhere < 30% of the source | The brightest SIAB mate ran up to the cut: 4,672 images at 0.25-0.30, none above | Clips the strong end of the crosstalk |
| Rule 1: any SIAB mate in the source's peak bin, at any height | 26 of version 1's pool, all at 20-45 PE | Without the crosstalk cut, a mate with no response has a noise peak bin that can land there |

12-night test (every file; 20241012 20241129 20250102 20250305 20250423 20250529 20250702 20250723 20250820 20250915
20251015 20251104), crosstalk not required, SIAB mates allowed up to the source: 7,468 images against 6,731 with the strict
scan. The brightest SIAB mate against its delay after the source (own peak bin, used here only to sort the populations):

| Mate / source | +0 | +1 | +2 | +3 | other |
|---|---|---|---|---|---|
| < 0.10 | 4 | 5 | 71 | 171 | 29 |
| 0.10-0.25 | 7 | 553 | 3,786 | 1,863 | 33 |
| 0.25-0.30 | 12 | 135 | 57 | 3 | 0 |
| 0.30-0.50 | 115 | 254 | 33 | 0 | 0 |
| 0.50-1.00 | 224 | 104 | 3 | 0 | 6 |

Crosstalk timing (+2, +3) runs to about 0.45 (3 images above 0.50). Above 0.50 the +0 bin, light in the source's own bin,
outnumbers +1 two to one and stays flat up to 1.0. So the mates may now reach 50% of the source, and rule 1 still rejects
the +0 light below that. Outside the SIAB the brightest pixel peaks at 0.05-0.10 of the source and has thinned to 20-45
images per 0.025 bin by 0.30, so the 30% limit stays there.

### `buildtemplate.C` (relaxed rules: `0c114871a66a7d4f9fca0f8bc8eefa72`)
- New argument `REQUIRECROSSTALK` (default true, the old cut). False: the check is still computed and written to
  `crosstalk_checks.txt` (column `passed`), but rejects nothing; the report line counts the images kept without it.
- New argument `SIABFRAC` (default -1, the old behaviour: `DOMFRAC` applies to every other pixel). > 0: `DOMFRAC` applies
  only to pixels outside the source's SIAB, and the 15 SIAB mates must stay below `SIABFRAC` of the source.
- `crosstalk_checks.txt` has three more columns: brightest SIAB mate / source, its delay in bins, brightest pixel outside
  the SIAB / source.

### `mergepulses.C` (now `20bd281082aad529c4a3f35459278841`, unchanged by the band removal)
- New argument `SAMEBINPE` (default 0, the old rule 1 at any height): a SIAB mate breaks rule 1 only at this PE or more.
- New argument `SOURCEPIXEL` (default -1, all): only the candidates of this source pixel are read from the dumps.

### `run_scan.sh` (new, relaxed rules: `9a4b40a644bc6cb086b26295c498231f`; replaces `run_scan_pixel.sh`)
- Every file of every night, any source pixel, into one `pool/`. Arguments
  `"Test",1000000,10.0,40,51,pool/<night>,200,100,230,250,8,1,0.30,2410,3615,-1,false,0.50`.

### `run_merge_pixel.sh` (relaxed rules: `6dcb8f7c997e5d59dd01d7402b0388f8`)
- Reads `pool/` with `SOURCEPIXEL` = the pixel. Up to 1000 images per pixel (every candidate if the pixel has fewer, else
  1000 spread over the nights), time order. Rule 1 at >= 4 PE (`SAMEBIN_PE`, the scan's "lit" level), rules 2 and 3 as
  before at 10 and 14 PE; saturation window, event health and `veto.txt` as before.

### `summarise_scan.sh` (relaxed rules: `dec99bef930e8f14da6a93b3121138d0`)
- Reads `pool/`, prints the brightest-mate histogram, and writes `logs/pool_per_pixel.txt` (images and nights per source
  pixel, all 256).

## No amplitude band, 2026-11-03 (later the same day)

Your request: "Remove the 100-150 PE band, no lower limit and no upper limit, just NO SATURATION." And on the P77 glitches:
"just flag the pixel 77 glitches and we can come back if this analysis is successful."

The first relaxed scan (still with the band) was stopped after ~20 minutes and its partial `pool/` and logs deleted.

| Limit on the primary | Before | Now |
|---|---|---|
| Amplitude band | 100-150 PE (2410-3615 ADC) | None (`BANDHI` 0) |
| Smallest primary | 100 PE | 200 ADC (8.3 PE), the scan's threshold for a pulse at all (`AMIN`, unchanged since the template code) |
| Saturation | unchanged | The cleaning's definition: the demonstrator rails at the bottom of the ADC range (`IUtilities::kSatADCFloor` = 1). No pixel of the event at the floor; the primary's lowest sample >= 100 ADC (`HEADROOM`); every primary sample inside 20-4075 ADC (merge). With baselines at 3600-4000 ADC the largest primary is ~145-162 PE |
| Merge priority band | 2410-3615 ADC filled first | 0-4096 ADC, so no amplitude is preferred |

One-night check, 20241012 (64 files): 1,712 images against 135 with the band. By primary PE: 10-25: 190, 25-50: 989,
50-100: 398, 100-150: 130, >= 150: 5. Second pulse in the primary's trace rejected 1,546 there.

### `buildtemplate.C` (now `d9c692463ab3c626e484a45dcba5f540`)
- The primary's FWHM (samples) is computed before the `crosstalk_checks.txt` line and written as a 15th column,
  `primary_FWHM_samples`, for every kept image. Information only, so glitches can be flagged. The same `fl`, `fr` feed the
  FWHM summary as before, so the report is unchanged.

### `run_scan.sh` (now `4bf631c09a845706cf1363a6b2935c5f`)
- `AMIN`, `HEADROOM`, `BANDLO`, `BANDHI` are settings at the top; `BANDLO=0 BANDHI=0` (no band). Arguments now
  `"Test",1000000,10.0,40,51,pool/<night>,200,100,230,250,8,1,0.30,0,0,-1,false,0.50`.

### `run_merge_pixel.sh` (now `49c1c2df3d004f9e9d3adc86a8949162`)
- `BAND_LO=0 BAND_HI=4096` replace 2410,3615 in the `mergepulses.C` call.

### `summarise_scan.sh` (now `4782cc1ff1713d481da1b89b0385de14`)
- Prints the primary PE spread and the FWHM histogram, and writes `logs/flagged_narrow_pulses.txt`: every kept image
  whose primary FWHM is below `NARROW_FWHM` = 3.5 samples (the electronics' pulse is ~4.8; P77's glitches 2-3). A flag,
  not a cut.

### `crosstalkimagepng.C` (now `bc534ff3689cf2d612905a31889deaf0`)
- `kCameraLinearMaxPE` 150 -> 170, so the linear copy does not saturate its colour scale on primaries above the old band
  (up to ~162 PE unsaturated). Header comment updated to match.

## Linearity check, 2026-11-03

### `linearity.C` (new, `405f10f1fbbc8c60725c30047478d151`) and `run_linearity.sh` (new, `e1f5f0afdb4f01799480be20664c3264`)
- Your request: "check the linearity of the crosstalk: a plot of the correlation between crosstalk and primary amplitude.
  Make sure the traces for the amplitude are pedestal subtracted first."
- Reads the raw event of each chosen image (`images<pixel>/index.txt` format), subtracts from EVERY channel its pedestal =
  mean of samples 150-219 (the note's baseline, section 2), A = pedestal - lowest sample of the source in 230-250. The 15
  SIAB mates are read at the source's peak + d, never at their own peak (note 3.4). Crosstalk X_peak = mean of the mates
  at d* (where the summed mean response R_i = sum A z / sum A^2 peaks), and X_proj = projection on each mate's mean shape.
  Fits through the origin, with an intercept, and a parabola. Pages: summary (4 panels) and one panel per mate.
- `ExACT` defines a class `Event`, so the macro's struct is `XtalkEvent` (as `mergepulses.C` renamed `Pulse`).
- First run, 27 finished nights, 274 P157 events: `linearity157_27nights/` (plots, per-event table, the index and nights used).

### `pixeloverlays.C` (new, `edceb8a415225efc74fa6ca29160519d`) and `run_pixeloverlays.sh` (new, `75aeebe93e44226e18c8a97a5ee2734d`)
- Your request: "an overlay for each pixel including the primary, all traces overlaid, one plot for each pixel; then each
  pixel in the camera (all 256) plotted individually against the primary amplitude, as a new plot".
- Every channel pedestal-subtracted first (mean of samples 150-219), everything aligned on the primary's peak sample.
  `overlays/overlay_PNNN.png`: all events' traces of pixel NNN, coloured by the primary's amplitude, whole read-out and
  -300..+700 ns, drawn pulse-down with labels reading pedestal - trace. `correlation<j>_all256.png/.txt`: 256 panels in
  camera layout, each pixel at its own delay d (0..+10 samples, where |sum A z / sum A^2| is largest) against A.
- First run: `overlays157_27nights/`, the same 274 events as `linearity157_27nights/`.

### `paircorrelation.C` (new, `e3c03c9efdff4d91351e29e6568ac9c6`)
- Your request: "the correlation plot with all events in one panel, with 156 as crosstalk and 157 as primary". Reads
  `linearity<j>.txt`, plots one receiver's value at d* against A with the bin means and the three fits.
- First run: `linearity157_27nights/correlation_P156_vs_P157.png`.

## Primary template T_jj, note step 3.2, 2026-11-03

### `buildprimary.C` (new, `21721829a2585538701aa2bbab9570e1`) and `run_buildprimary.sh` (new, `134053f034cad71a92620cf60c52a482`)
- Your request: "create the T_jj template for P157 and use the TrinitySims CARE trace template script as guidance", and
  "reference 3.2 as well". Note step 3.2: "Find the primary shape. Align and normalize primary pulses, then average them
  to obtain an initial T_jj. Refine this shape after the next step."
- Guide: `/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/TrinitySims/CARE/macros/pulse_template/`
  (`buildtemplate.C` `6f6ab82f...`, `mergepulses.C` `26705364...`, `rebuildfromindex.C` `cf4ea7d4...`, README, and
  `docs/care_pulse_shape.tex`). No code copied; the reading of an index, the per-event normalisation and equal-weight
  average, the re-derivation of the index's numbers from the raw trace, and the self-describing header follow it.
- Changed from the CARE recipe: baseline = mean of samples 150-219 (CARE: median of the trace); y = baseline - raw, peak +1
  (CARE: -1 at the minimum); aligned on the parabola t0 on a 2.5 ns grid (CARE: on the 10 ns minimum sample, which it
  notes broadens the average ~2%); whole record (CARE: -400..+510 ns); construction nights only, alternating with held-out
  nights, held-out never opened (CARE: all); a pulse >= 100 ADC in the baseline window is dropped and counted.
- The driver copies the index and `template_source<j>.txt` into the output folder and reads them from there, writes
  `inputs_md5.txt` and its log into the output folder too (not `logs/`).
- First run: `primary157/` from `images157/index.txt` (`247568d4525c98f33275d1ad1f81423a`), `template_source157.txt`
  (`2325e298b0a48f4deab8d28891c46f37`) and the installed CARE template (`56e259d378f5c53d2fd06bceedd43d28`).
  `Tjj_P157.txt` `9b4c133627618baeea24eed353ac6e33`. Results in `CHECKLIST.md`, Phase 2.
- 2026-11-03, later (`paircorrelation.C` now `bc60dc66736e851188bfff40ee3c3aaa`): new last arguments `AMIN_ADC`, `AMAX_ADC` (your request: two plots,
  primary < 1500 and >= 1500 ADC). Only events in the range are plotted and fitted; file names carry the range
  (`correlation_P156_vs_P157_Abelow1500ADC.png`, `..._Aabove1500ADC.png`). `pixeloverlays.C` gained `PIXELS` and `NORM`
  (normalised overlays `overlay_PNNN_normA.png`, `overlay_PNNN_normpeak.png`); defaults unchanged.
- 2026-11-03, later (`pixeloverlays.C` now `eb8bd71dbdc2e7868bef4f1d009fe019`, `run_pixeloverlays.sh` `b4ff8253c39db2606494c718a439be5d`): new last arguments `AMIN_ADC`,
  `AMAX_ADC` (your request: the 1500 ADC split for the overlays too); only events in the range are drawn, file names get
  `_Abelow1500ADC` / `_Aabove1500ADC`. Driver: optional 6th and 7th arguments.
- 2026-11-03, for P201 (your request: "everything done for pixel 156, now for pixel 201"): `pixeloverlays.C` (`78d7533eda03804202563f1c5845e877`) writes
  `correlation<j>_all256_events.txt` (every pixel at its own delay, per event), takes `PIXELS="none"` (no overlays, only the
  correlation outputs), and for `NORM` 2 shifts the own-peak window later by (d - 2) samples for a pixel whose mean response
  peaks at d > 2 (P201: d = 8, window +40..+110 ns; P156 and P157 unchanged). `paircorrelation.C` (`5ce49094fb10d99d5380f06190ab15d4`) finds the
  receiver's column by name in either table and takes the delay from it (`z201_at_d8`). Checked: P156 at +2 samples is
  identical in both tables for all 274 events (largest difference 0.00 ADC).

### `combinedtraces.C` (new, `12455499127ffe3102b070c0e65a2298`)
- Your request: "combine all the crosstalk traces and normalize to one", then "don't average them, have them be separate".
  Every event's trace of each crosstalk pixel is its own line (no averaging), pedestal-subtracted first (samples 150-219),
  aligned on the primary's peak, normalised by its own peak (same window as `pixeloverlays.C` NORM 2; traces < 2 PE left
  out and counted) or by the primary's A. Plots: `combined_P156_P201_{normpeak,normA}.png` (coloured by pixel) and
  `combined_quadrant157_{normpeak,normA}.png` (all 63 responding pixels: 15 SIAB mates blue, 48 other quadrant pixels
  green). Lines semi-transparent (35% / 4%), y range = envelope of each colour group's 0.5-99.5% quantiles.
- First run: `overlays157_27nights/`, the same 274 events.

### `applytemplates.C` (new, now `50872006475b76e615d907f890b65210`), `run_applytemplates.sh` (now `3db9fa4e478c368ea4bec3272cc1ae81`)
- Your request (2026-11-03): apply the 3 crosstalk templates to a held-out event, every SIAB mate and quadrant pixel by
  its case, on the traces before calibration and pedestal subtraction, and show the result over
  `overlay_P156_normpeak_A{above,below}1500ADC.png` (mates, by case) or `overlay_P201_normpeak.png` (quadrant).
- Copied from `buildtemplates.C`: grid (2.5 ns, -2500..+2800 ns), `Interp`, `FitPrimary`, the pixel classes, the case
  rule of `predict()` (mates A < 1500 ADC: A T_low; >= 1500: C; quadrant: A T). Reads the four template files of
  `response157/` (md5s written into `summary.txt` / `traces.txt`) and refuses a build event.
- Correction: raw' = raw + z on the raw ADC trace (y = pedestal - raw), pedestal (samples 150-219) then taken again from raw'.
- Background of the overlay pages: the same 274 events and code as `pixeloverlays.C` NORM 2 (alignment on P157's peak
  sample, own-peak window shifted by d - 2 for late responders, 2-PE cut, 0.2-99.8% y range, colours). Checked: same
  counts as the originals (P156 >= 1500 ADC 118; P201 225 + 49 left out).
- First run: `applied157/image0487/` (held-out, 20250325 E7, 102.3 PE). Refit = `events.txt` to 0.04 ADC, 0.003 ns.
- 2026-11-03, later (your request: "a third plot below with just the before predicted and after"): the over_overlay pages
  have a third panel, the zoom range (-300..+700 ns) with only the event's before / predicted / after, y range from
  those lines (22% headroom on top for its label); first two panels unchanged, canvas 1500 x 1500.
- 2026-11-03, later: `applytemplates.C` also writes `camera_pe.txt` (every channel's PE before and after: largest signal
  in samples 230-250, and at the primary's peak sample; CameraBin position), and `run_applytemplates.sh` then calls
  `run_cameraimages.sh` for the image it wrote.

### `cameraimages.C` (new, `0240e692ba3ebe2b08ae6f81af8f01e1`), `run_cameraimages.sh` (`0a06acd95af6cccce54afeffac2be05f`)
- Your request (2026-11-03): "the pre image and the post image like the make camera pretty plots ... This needs to be a
  script as well". Reads `applied<j>/image<NNNN>/camera_pe.txt`; draws before and after side by side.
- Style copied from `MakeThingsPretty/CreateCameraImageFromHist/PlotCamera.cpp` (MakeCamera, not changed): 1000 x 900 per
  camera, margins 0.15, COLZ (kBird), palette 0.86-0.90 x 0.1-0.9, axis titles, z "PE" offset 1.4,
  `IPlotTools::DrawSIABBoundaries`, grey Sky/Ground line at y = 11.5 before 20251001 and 8.5 from it (Sofia's row
  ratios), "Sky"/"Ground" at x = 13.1. Positions from CameraBin = the same 180-degree flip PlotCamera applies.
  Added: header, a label per camera, a black box round the source's quadrant.
- Mode 0 (default): each pixel's largest signal in 230-250 (crosstalkimagepng.C's own peak, the cleaning's pulse window);
  mode 1: all pixels at the primary's peak sample. PE = ADC / 24.1, pedestal = mean of samples 150-219.
- Pages: one common scale 0..brightest, and `_capped` at the brightest non-source pixel of the before image (rounded up to
  5 PE), the source drawn at the cap. Negative values drawn as 0 (counted in the log).
- First run: `applied157/image0487/camera_before_after*.png/.pdf/.root` (mode 0 and `_snap` mode 1).

### Saturated sources (2026-11-03; "start again but this time with P157 in the saturated case"; kept separate, code shared)
- `buildtemplate.C` now `bc55f7deff26d50b0dff4b607ab1c6fa` (was `d9c692463ab3c626e484a45dcba5f540`): last arguments
  SATURATEDSOURCE (false) and EVENTLIST (""), see its header. Checked: the run_scan.sh call on 20250407 into a scratch
  folder gives a dump folder and template file identical to `pool/20250407/` (diff -r empty).
- `pixeloverlays.C` now `21f75138e5bf6b0673e04082439fb30a` (was `78d7533eda03804202563f1c5845e877`): last argument COLOURBY
  (0 = amplitude, default; 1 = the source's samples at the ADC floor). Checked: NORM 2 P156 >= 1500 ADC on the 27-night
  index gives the same PNG as `overlays157_27nights/overlays/overlay_P156_normpeak_Aabove1500ADC.png` (md5 d3022d87...);
  NORM 0 P156 gives the same PNG from the old and the new code (the stored `overlay_P156.png` of 12:35 came from an older
  version of the macro).
- New drivers: `run_select_sat.sh` (`786d515d3dd91a2a52bdaaefa46d732d`: candidates from AllSaturated_pulse_list.txt, scan,
  merge with SATLO -1 and file names from lists<pixel>sat/), `run_split_sat.sh` (`a426c07ae8522c93bcff26a742dbdf0f`),
  `run_overlays_sat.sh` (`7bafcca582cc99d0089d05a8c659334d`).
- Outputs: `lists157sat/`, `events157sat/`, `nights157sat.txt`, `pool157sat/`, `dirs157sat.txt`, `images157sat/`,
  `template_source157sat.txt`, `overlays157sat_build/`, logs `*_scan157sat.log`, `merge157sat.log`, `overlays157sat_build.log`.
- `run_correlations_sat.sh` (`ceb55eed9698de1e442c93cd93e4b645`): the unsaturated correlation plots reproduced on the saturated build events with the
  same macros and x = A in ADC (your call "just use the adc"): `linearity.C` -> `linearity157sat_build/`, `paircorrelation.C`
  P156 from its table, `pixeloverlays.C` PIXELS "none" COLOURBY 1 -> `overlays157sat_build/correlation157_all256*`,
  `paircorrelation.C` P201 from that table. Own log name (logs/correlations157sat_build.log), so the unsaturated logs
  of run_linearity.sh / run_pixeloverlays.sh are not overwritten. A floor-run x axis was tried in `pixeloverlays.C` and
  `paircorrelation.C` first and taken out again on your answer: both are back to `21f75138e5bf6b0673e04082439fb30a` and
  `5ce49094fb10d99d5380f06190ab15d4`.
- `paircorrelation.C` now `63c19559da0ae285e580bb28be879b2b` (was `5ce49094fb10d99d5380f06190ab15d4`): last argument COMPARE
  (your request: unsaturated grey, saturated light green, one plot). The reading moved into ReadPairTable, used for both
  tables. Checked: the default call on linearity157_27nights/linearity157.txt gives the same PNG from the old and the new
  code (md5 5b6f17b7...). `run_correlations_combined.sh` (`93bf891c48ebce8d082fb9d86e74259a`) -> `correlations157_unsat_and_sat/`.
- `run_images_sat.sh` (`baa7fbeb391eafe2764f1d800c637889`): crosstalkimagepng.C on `images157sat/index_build.txt` and `index_heldout.txt` (your
  request "where are the png of the selected saturated events"); own output and log names, so the running unsaturated
  `run_images_pixel.sh 157` (which deletes images157_png*/ when it starts) is not touched.

### More saturated events (2026-11-03; "search for more saturated pixel in 157", "ensure that what is seen with 48 continues with more")
- `run_search_sat.sh` (`b79aece636546a44a72a9e5103ca2e02`): the run_select_sat.sh scan with SOURCEPIXEL -1 and no EVENTLIST on
  every file of `lists_sat_search/` (306 nights) -> `pool_sat_search/`. Same rules checked: on 20251025 and 20250924 (every
  entry, scratch folder) it gives exactly the P157 candidates of `pool157sat/`.
- `run_extend_sat.sh` (`485138ea85034a4a8717ec31ee4aacd8`): lists + pool directories of both samples, mergepulses.C with
  run_select_sat.sh's arguments -> `images157sat_all/`; renumbering map; split (first-sample nights keep their side, new
  nights alternate) -> `index_{build,heldout}{,_first,_new}.txt`. Checked: `index_build_first` and `index_heldout_first`
  hold the same file + entry rows as `images157sat/index_build.txt` and `index_heldout.txt`.
- Optional arguments, defaults unchanged (the default names come out as before):
  `run_overlays_sat.sh` now `77125f172481d544ae18449a9384d588` (was `7bafcca5...`): [index] [outdir];
  `run_correlations_sat.sh` now `ad127d45be5ca2e121abed1e31eb2d63` (was `ceb55eed...`): [index] [tag];
  `run_correlations_combined.sh` now `8f7e6305a3b534a00ff2ae1f58953eeb` (was `93bf891c...`): [tag];
  `run_images_sat.sh` now `94fb7193d134284b6ca010f853540599` (was `baa7fbeb...`): [images folder].
- `comparesat.C` (`b3e2e35523a36a9f6fff5e48234b086a`): per pixel k = sum A z / sum A^2 of the first vs the new build events,
  read from the ALL-build per-event table so both share each pixel's delay -> `comparison157sat_first_vs_new/`.
- `floorrun_sat.sh` (`0a92d4546ec11348571facee133c546d`): mean mate z/A per build event against the floor run, date and
  sample, and the new events re-weighted to the first sample's floor-run mix -> `comparison157sat_first_vs_new/floor_run*.txt`.
- Outputs: `pool_sat_search/`, `lists157sat_all/`, `dirs157sat_all.txt`, `images157sat_all/`, `template_source157sat_all.txt`,
  `overlays157sat_build_{new,all}/`, `linearity157sat_build_{new,all}/`, `correlations157_unsat_and_sat_build_{new,all}/`,
  `comparison157sat_first_vs_new/`; logs `*_search_sat.log`, `search_sat_driver.out`, `merge157sat_all.log`,
  `overlays157sat_build_{new,all}.log`, `correlations157sat_build_{new,all}.log`, `correlations157_unsat_and_sat_build_{new,all}.log`,
  `comparesat157.log`, `extend157sat_plots.out`.

### Correlation plots coloured by floor run (2026-11-04; your request "for the correlation plots add color based on how many railed bins there are")
- `floorruncolours.h` (new, `735d853959735c3da4cfaeaccad47094`): `FloorRunColour(n)`, one-hue green ramp `#6fc46f`, `#3ea83e`,
  `#1f7a1f`, `#0b4d0b` for 1, 2, 3, >= 4 samples at the floor. Checked in OKLab (scratch script): L 0.746, 0.648, 0.508, 0.367;
  hue 143-144 deg; contrast on white 2.1-10.1 : 1.
- `paircorrelation.C` now `a7378a33bf0d6c9670b1e0d137a06f46` (was `63c19559da0ae285e580bb28be879b2b`): last argument FLOORRUNS
  (list "file event floor_run"). Events found in it are drawn in their floor run's colour; each run gets its mean (diamond,
  drawn in a row just LEFT of the points, since every saturated A is ~3745 ADC; x shifted only) and a line in a second
  legend under the fit legend; overall saturated mean black star. Fits, bin means unchanged; file names end in
  `_byfloorrun`. Default ("") checked byte-identical: the two plots
  `correlations157_unsat_and_sat_build90/correlation_P156_vs_P157_Aabove1500ADC_unsat_and_sat.png` and
  `linearity157sat_build90/correlation_P156_vs_P157.png` remade to scratch with the old and the new macro, same md5.
- `pixeloverlays.C` now `d45b6e7947933267d66a751e72f0fe63` (was `21f75138e5bf6b0673e04082439fb30a`): with COLOURBY 1 the
  256-panel correlation plot's points are coloured by floor run (nFloor) and a colour key is in the header; written as
  `correlation<j>_all256_byfloorrun.png` (the grey one is kept). COLOURBY 0 unchanged. The `.txt` tables rewritten by the
  run are byte-identical (md5 check inside the driver).
- `run_correlations_floorrun.sh` (new, `d51659753fac63672cf9459e50ce55ff`): `<pixel> [tag] [index]`, default tag sat_build90.
  Writes `floorruns<pixel>sat.txt` (267 P157 candidates from `pool157sat/*/saturation.txt` + `pool_sat_search/*/saturation.txt`,
  as `floorrun_sat.sh`), then the 2 saturated-only + 4 grey/coloured combined plots from the existing tables, and the
  256-panel plot (re-reads raw). Log `logs/correlations157sat_build90_byfloorrun.log`.
- Outputs (build90): `linearity157sat_build90/correlation_P156_vs_P157_byfloorrun.png`,
  `overlays157sat_build90/correlation_P201_vs_P157_byfloorrun.png`, `overlays157sat_build90/correlation157_all256_byfloorrun.png`,
  `correlations157_unsat_and_sat_build90/correlation_P{156,201}_vs_P157{,_Aabove1500ADC}_unsat_and_sat_byfloorrun.png`.

### Saturated templates per floor run (2026-11-04; your request "lets make template for each rail case for the saturated pixels like for the 3 cases in unsaturated")
- `buildtemplates_sat.C` (new; now `93b72fd1a130e95c31b64be7a60fc0dd` with the per-pixel shape page `template_shapes_pixels.png`, 2026-11-04 later) + `run_buildtemplates_sat.sh` (new, `a3734d67437ccddf1b7a432cb335ee36`). Separate macro;
  helpers (grid, FillGaps, Interp, Peak, page helpers, event reading, step-7 loop) copied from `buildtemplates.C`
  (`38eb59d309442ec23966b2d9b72a2db6`, not changed). Differences: one CONSTANT template per floor run (case 2's model) for
  mates and quadrant (and every channel, for inspection); time origin t_half = half-height crossing of the source's rising
  edge (no primary fit possible); step 7 predicts each event from its run's template WITHOUT that event (leave-one-out);
  `Solve(Con)` sets the mean where >= 1 entry (buildtemplates.C's needs > 1 entry but fills gaps only at 0 entries, so a
  bin with exactly one entry stays 0: harmless there, ~30 entries per bin, not with floor run 4's 3 events). Held-out check:
  data and template at the same samples within +-20 ns of each pixel's peak (first version compared an interpolated value at
  the peak with the template's highest bin: build and held-out both 15-90 ADC low, a bias of the check; the build events'
  leave-one-out residual is now 0 +- 2 ADC).
- Output `response157sat/`, log `logs/buildtemplates157sat.log`.
- `floorruncorrelation.C` (new, `fd21c21fc8ee42f3031ec1c4352636b8`; your request "a plot with rail samples along the x and
  correlations y axis"): x = floor run, y = the receiver's signal from the existing tables (no raw read); pair plots and the
  256-panel version + table. Added to `run_correlations_floorrun.sh` (now `1103ce91dea8441f79ff050c7177ac32`). Log
  `logs/floorruncorrelation157sat_build90.log`.

### Saturated templates applied to one held-out event (2026-11-04; your request "apply the templates and produce the same plots like the before predicted and after 3 panel and the 2 panel before PE and After PE plots", "start with just one")
- `applytemplates_sat.C` (new, `3ac9f8a5b929098b8022a23e920278e6`) + `run_applytemplates_sat.sh` (new, `cf6176e80336b0cf89f3ef1cbe7cdded`): applytemplates.C's steps and
  pages with the floor-run templates (z = C_n(u), u = ns after t_half; t_half and floor run recomputed from the raw trace
  as buildtemplates_sat.C does); background of the 3-panel pages = overlays157sat_build90 normpeak overlays redrawn
  (pixeloverlays.C code, colour = floor run as COLOURBY 1); rms window u = -50..+700 ns after t_half (= events.txt's).
  applytemplates.C not changed.
- `cameraimages.C` now `260f91fc5a7e51fed79b326f1e9d8803`: optional `floor_run=` on the EVENT line labels the page as
  saturated; default checked byte-identical (image 0487, modes 0 and 1, all 4 PNGs `cmp`-identical to the existing ones).
- Output `applied157sat/image0047/`; logs `logs/applytemplates157sat_image0.log`, `logs/cameraimages157sat_image0047_mode{0,1}.log`.

### All held-out events, and before/after GIFs (2026-11-04; your requests "all held out images to get the saturation applied", "create a gif where the before image shows then crosstalk applied then next event repeat for all saturated and then go through and make one for the un saturated. Do the capped version at 30 but put an x on the triggered pixel")
- `applytemplates_sat.C` now `39dba0b3a8d162c0c87b29f01702f224`, `run_applytemplates_sat.sh` now `65031173bf235974ea1fd2f7bf310cb9`: IMAGE < 0 (`all`) = every held-out event, background read
  once, `applied157sat/heldout_summary.txt`; restructuring checked: image 0047 rerun gives byte-identical PNGs and identical text
  files (date line apart). Flat-channel guard: a channel with pedestal rms < 3 ADC is not corrected (it has no signal; correcting
  it only adds the template: image 0168 got ~2.4 PE in five flat channels).
- `applytemplates_camera.C` (new, `c98f54e2cc0249e2f427d8cf97eb5a0d`): applytemplates.C's fit / prediction / correction copied, for all 865 unsaturated held-out
  events, writing only camera_pe.txt + summary.txt to `applied157_heldout/image<NNNN>/` and `applied157_heldout/heldout_summary.txt`;
  same flat-channel guard. Image 0487's camera_pe.txt data identical to `applied157/image0487/` (applytemplates.C). applytemplates.C
  not changed.
- `cameragif.C` (new, `e070a38ed428de3b38a5917b82517687`) + `run_cameragif.sh` (new, `1e798bfcafeb000faf8a9dfd9a0b1dd6`): before frame, after frame, next event; MakeCamera style as
  cameraimages.C; scale fixed 0-30 PE; X on the triggered pixel = the brightest before (EventCleaning.cpp
  SetTriggeredPixelID(GetMaxAmplitudePixelID())); 100 cs per frame; "gif++" closes and loops, as PlotCleanedPixelTimingGif.cpp.
- Scratch check (not kept in the project): flat channels per event in build90 / heldout10 (a ROOT macro in the session scratchpad).
- 2026-11-04 later (your requests "rather then just the x just set the primary to 0 so that the scale is based on the other pixel",
  "dont cap at 30 just have it scale without the primary"): `cameragif.C` now `3be0bc27ff7233dc8733014f115c05f3`, `run_cameragif.sh` now `c139ced085e64862d0404c241911413f`. Cap <= 0 =
  the triggered pixel set to 0 (X kept on it), each event's scale 0..its brightest OTHER pixel of the before image (rounded up to
  a whole PE), same scale in its before and after frames; the driver's default is now cap 0 -> `heldout_before_after_primary0.gif`.
  The capped-30 GIFs were removed (`./run_cameragif.sh 157 sat 30` remakes one). `run_cameragif.sh unsat` no longer redoes the 865
  corrections when `applied157_heldout/heldout_summary.txt` exists (REDO=1 forces it).
- 2026-11-04 17:08 (your request "the gif should be updated so another image of the cleaned crosstalk shows based on the final
  image scale"): `cameragif.C` now `73b695c15179447d4b5cf4b1b3b735e0`, `run_cameragif.sh` now `8af664ec2d83766a13f49d1f7150022e`.
  New args `RESCALE` (default 1) and `framedir`. RESCALE = 1 adds a third frame per event: the after image again, triggered pixel
  at 0 (X kept), scale 0..its brightest OTHER pixel of the AFTER image (rounded up to a whole PE, at least 1), title "After
  crosstalk removal, own scale". framedir non-empty = each frame printed as `framedir/f00001.png ...` instead of ROOT's
  "gif+DELAY" append (1730 frames had taken ~2 h); the driver then joins them with host `/usr/bin/ffmpeg`
  (`-framerate 100/DELAY`, `palettegen=max_colors=256:stats_mode=full` + `paletteuse=dither=none`, `-loop 0`) and deletes the
  PNGs (KEEPFRAMES=1 keeps them). Scale line shortened to fit (font 0.22 -> 0.19, "before" / "AFTER" named; it ran off the
  right edge before). The two-frame GIFs were renamed `heldout_before_after_primary0_2frame.gif` (RESCALE=0 remakes that kind).
  Checked: saturated 75 frames (25 x 3), ffprobe 75 frames at 1/1 fps, 996 x 972; frame 5 read back from the GIF matches its PNG.

## Phase 4 (all 256 source pixels), started 2026-11-04 (plan `~/.claude/plans/i-want-to-create-melodic-twilight.md`)
- BACKUP before any Phase 4 change (your request "create a backup of the current directory as is as the first step"):
  `rsync -a --exclude=/.backup20261104 ~/crosstalkremoval/ ~/crosstalkremoval/.backup20261104/`, 16:56-16:57, exit 0.
  Checked: 660,049 files on both sides, 10,265,256,808 bytes copied; `diff -rq` finds only `logs/backup20261104.log`
  (the rsync log, written while it copied: the two lines appended after the copy = the 33 bytes). No symlinks. Log:
  `logs/backup20261104.log`. Restore = copy `.backup20261104/` back over the top folder.

### Phase 4 code, 2026-11-04 (md5 at the time of the P181 fresh-pixel run)
Changed macros (every new option default-off; the old-settings chain check `chaincheck_old2/` reproduces P157's response157/, response157sat/, held-out summaries exactly: 30 files, 0 differ):
- `buildtemplates.C` now `6f7c52ca0d6907727368c8e66db31ab2`
- `buildtemplates_sat.C` now `51a3cb09cfaf9f90cf90bcde47c4b575`
- `applytemplates_sat.C` now `7e4af0a64d8ab1c615f80a6f68a1515c`
  - buildtemplates.C: HELDOUTEVERY (0 = alternate nights; N = every Nth night held out), FLATSKIP (flat-state events flagged in flat_state_events.txt and left out; test = >= 15 of the 20 channels with rms < 3 ADC in samples 150-219), STEP7FLAG (step 7 flags only: step7_flagged.txt, nothing rejected)
  - buildtemplates_sat.C: MAXRUN (floor runs above it counted in floorrun_over_max.txt, not templated), LOWSTAT (runs with fewer build events flagged low_statistics; 1 event also not_checked), FLATSKIP (skip = flat_state in events.txt), STEP7FLAG
  - applytemplates_sat.C: PAGES (0 = summary, traces, camera_pe only; no background, no pages); held-out rows with skip flat_state left out
New files:
- `run_scan_sat_allpixels.sh` `ae9b05e4163f2a0574043a9704037368`
- `run_allpixels.sh` `626bd5dca57525cf2dafcf17a122c145`
- `make_veto_glitchnights.sh` `e74e3c5bdbbc17c455bab2c60203a8d7`
- `paircorrelation_many.C` `a1ac65ee5c5c4bae76f5c96ded1f3d5c`
- `maketemplatefiles.C` `c50b2ccb0d1b4626ead4959a239c04ed`
- `heldoutdiag.C` `aa5e270557b49675b849fb7bf82cdb43`
- `packtemplates.C` `01e35d8db4cceaed0b82ffb4f6c7da6c`
- `checklibrary.C` `cbee1b636aa30e815d5946b1958ffcd7`
- `estimate_batch_time.sh` `d437ca4d7a94c9e16ef37446cf82e667`
- `library/CrosstalkTemplates.h` `98df8077dbf83a9d49c3c5ae4df7238c`
- `library/accessexample.C` `6bbeb96a163cb30744b63387ba52a9a6`
- `library/ACCESS.md` `05c364d44088e80669863def287d74d0`
- `library/README.md` `52df72ec797af64a74c9187eed85dcc3`
- `decisionplots/run_decision_builds.sh` `ddf38630737a8d999ba63688e059f409`
- `decisionplots/glitch_tables.sh` `db3ea203f4856c862dce9f13d54f41a3`
- `decisionplots/decision_common.h` `11a9ab8df4a3da8c94d143a155387b74`
- `decisionplots/decision_glitch.C` `596eb6274dbcca0a4828b3416b964cbc`
- `decisionplots/decision_step7.C` `13aad3dbe002e160bab9902db9de8006`
- `decisionplots/decision_flat_noise.C` `48a59706db28346e5fba7ef75f206b65`
- `decisionplots/decision_flat_traces.C` `23401f26511e6af2afd59471e60c8020`
  - paircorrelation_many.C: paircorrelation.C (unchanged, included) for every line of a job file in one ROOT session; 3 test plots byte-identical (cmp) to single calls
  - pool_sat_search/20250125/ + lists_sat_search/20250125.txt: the night closed during the 11-03 search, searched 2026-11-04 with run_search_sat.sh's exact call (432 candidates, P157 1); the old profile leaves it out (pool_sat_search_added_after_20261103.txt)
- 2026-11-04 19:3x, XTALK_FASTMARKERS (environment variable, unset = unchanged): pixeloverlays.C `ed742ea95d211fe046dd7e0ad017a908`, paircorrelation.C `62fe0ae281dc7a1c50711043f7c8518f`, floorruncorrelation.C `d6e170103b923674fb113048605b8493`, linearity.C `f73bbd59bfa9f66a341088acafea78d0` draw event points as marker style 7 (small square dots) instead of 20 (filled circles) when it is set; run_allpixels.sh `f0a7beb16d67dc7daa3bcf08ae95d9fc` sets it. Why: P181's 256-panel correlation (1959 events) sat > 45 min in libASImage rendering the circles; test 16 panels x 1959 points: style 20 178.5 s, style 7 0.5 s, same look. Unset: paircorrelation PNGs byte-identical to the P157 originals (cmp).
- 2026-11-04 20:xx: `pixeloverlays.C` now `fc50f89910758a150c2094e75c714d3e` (XTALK_OVERLAYCACHE, unset = unchanged: the events of a session's first call are kept for later calls with the same index/source/pedestal/archive); `pixeloverlays_many.C` (new) `7433688bf5f14115e5d7987bc4d0a366` runs a job list in one session with the cache on: P157 sat build90 test, 259 PNGs byte-identical to overlays157sat_build90/. `run_allpixels.sh` now `e99fc0b85798b0af4a5c3a25743e1ba7`: plot stages split into ucorr/scorr (batch) and uover/sover (later overlay pass to /projects/.../DataAnalysis/crosstalk/overlays/, linked from library/PrimaryPixel<NNN>/figures/overlays). `estimate_batch_time.sh` `8a427ed1618189848f71175751def390`.
- 2026-11-04 23:2x: `run_allpixels.sh` `46678d2b99d50b5e50b3006989fae409`: UCAP (unsaturated merge NMAX; unset = every candidate), slot guard MAXPIX (counts working top-level one_pixel processes, earlier drivers' included), data/settings.txt per pixel; `run_batch_resume.sh` (new) `2274bf50cefdd6dd9d35006a15697bd2`; `run_scan_sat_allpixels.sh` `358433323060704d29507b0e92772d83` MODE=session (P157 test identical to pool157sat); `run_batch_all.sh` `6087c9d748ef47f91f68989a0b1a2d5a`.
- 2026-11-05 15:2x: `receivertemplates.C` (new) `6bfa3a2850ba39e5dd763fcb861802a2`: every template a pixel RECEIVES, one page per receiver: the 63 other pixels of its 8x8 quadrant as source (blue = same SIAB, green = same quadrant other SIAB), 6 panels (unsat A<1500 at A=1000 ADC; unsat A>=1500: mates_high + quadrant at A=1500 ADC; sat runs 1-4), camera map sky up, missing/low_statistics noted. Reads library/CrosstalkTemplates_v1.root, nothing recomputed. P157 test: receiverpages/ReceiverTemplates_P157.pdf (+ png/); S156->P157 peaks 8.12 PE (mates_low x1000) and 18.24 PE (mates_high), S205->P157 1.91 PE, equal to library/PrimaryPixel156|205/templates/P157.txt. Run with /data/.../containers/rootandexact.sif (Oct 26) because the Kerberos ticket had expired (/projects unreadable); plotting only.
- 2026-11-05 15:5x: `receivertemplates.C` now `c569576b770dce9ba9f690c96f204047`: one plot per page (user: finer resolution): 7 pages per receiver (1 camera map + notes, 2-7 one template panel each, 2400x1500, 50 ns grid); panel titles kept as TString (Form()'s shared buffer had garbled them). The 4x2 grid page is kept as receiverpages/ReceiverTemplates_P157_grid.pdf.
- 2026-11-05 16:2x: `receivertemplates.C` now `a77b97ff12ab10d5d786bb55c6c60a42` (drawn curves kCanDelete, freed per page; P157 output unchanged); `run_receivertemplates_all.sh` (new) `1cf69f91ab4a13fd53553319c56719ec` -> library/ReceiverTemplates_all.pdf, 256 receivers, 1792 pages, 194 MB, 40 s, exit 0. Check: receivers P0/P100/P200/P255 (one per quadrant) verbose, 1395 curves' peak |z| equal to library/PrimaryPixel<S>/templates/P<R>.txt (largest diff below the log's 0.01 PE rounding); reverse of every data/receivers_*.txt gives 63 sources (15 SIAB) for all 256 receivers. `library/README.md` now `0167a85d987147673e32ce31df292010` (section for the PDF).
- 2026-11-05 15:3x: `run_allpixels.sh` `318f1ecf7b7155f1924b622cc365d099`: a stage failing with "Permission denied" (NFS service ticket lapse) is retried after 5 min, up to 3 times; `run_overlays_resume.sh` (new) `448521b1764aff5237898b7a9e71b825`. Phase 4 batch complete 2026-11-05 20:30.

### Multi-source ±1-sample shift + quadrant K_Q, 2026-11-09 (plan `~/.claude/plans/shimmying-beaming-squirrel.md` step 1; multiprimary/DECISIONS.md 45-48)
Switches MP_XSHIFT / MP_QUADK (default 1; both 0 = identical to before: 20/20 + 12/12 files, 24/24 PNGs, R1/R2 0). Backups *.bak20261109_noshift; step-0 backup on Cedar crosstalk/backups/20261109_before_shift/.
- `multiprimary/fitNsource.h` `1883d3f5be329c495d4f66b836393348`
- `multiprimary/applytemplatesNsource.C` `e7ec1198e57447f242ec9669e27cc521`
- `multiprimary/run_pages.sh` `4b738bfcb54488969262644112a9c172`
- `multiprimary/examples_shift/run_verbose.sh` `58fdde90f8ec35b4f591cf3624fa82a1`
- `multiprimary/examples_shift/cmp_runs.sh` `1c94988e6ab2f9f1eb05784b63ddf783`
- `multiprimary/noise/START_noise.md` `3b7ca5610dd8fb703a33bcf840fb2260`

### Step 3 of the shift/K_Q plan: units only, ADC everywhere, 2026-11-09 (multiprimary/START_adc.md; checks in multiprimary/adc_check/; backups *.bak20261109_pe; revision 2: whole ADC on pages/tex, old decimals in txt, no PE text; round 1 kept in adc_check_r1/)
- `multiprimary/applytemplatesNsource.C` `343ca95cd7f65b93fcc8d2c61290e34c` (caption fix "the average of the 14: 8 ADC", Opus check)
- `multiprimary/iterdroppage.C` `db938e8f6c81aa04fe0dc8c529162df1`
- `multiprimary/riseoverlays.C` `f377a436c97405e2160699c88d857dee`
- `multiprimary/plotNsummary.C` `7718d18503cfade994bab4759a41b721`
- `multiprimary/plotSecondaries.C` `acd69ba9d8841ca868c706457d7ee1f5`
- `multiprimary/Writeup/ModeDiagram.C` `2ad05104ad3b8af1826214c79fde6460`
- `multiprimary/not_converged_adc/PlotRounds.C` `b854c8d9d3a696fb46ff369cdf61688e`
- `multiprimary/cmp_adc.sh` (new, Opus) `a341abf26503888ca84181d9c1bcca1d`: PE file vs ADC file, token by token (SAME / SCALED x 24.1 within print rounding / MISMATCH)

### Iterated dropping of secondaries REMOVED, 2026-11-09 23:1x (your word: "the dropping of secondaries should not be implemented", never completed)
- `multiprimary/applytemplatesNsource.C` `79841f8bc827af701c52f48f6be50abc` (MP_ITERDROP switch, step 2b loop, ITERDROP summary line and iterdrop.txt writer deleted, 52 lines; the
  rest unchanged). Backup with ITERDROP: applytemplatesNsource.C.bak20261109_iterdrop (343ca95c). Run with it: multiprimary/pages_v4/ (logs/batch_v4.log).
- pages_v3_iter/ (made with MP_ITERDROP=1) KEPT for the error calculation: its merged PDFs + index.txt + DONE added to logs/protected_md5_20261109.txt (211 -> 261 lines).

### Step 5: results, error study, write-up Part II (2026-11-10 00:xx, Opus; plan shimmying-beaming-squirrel; DECISIONS 55-58)
- `multiprimary/errorstudy/dumpNsource.C` `628641eacfe1946a780fa751a0bc54b3`
- `multiprimary/errorstudy/run_dump.sh` `2bb5d902e6da9af942a963b581a18e66`
- `multiprimary/errorstudy/check_dump.sh` `1d758904e7cdb2cf57940798385bbc18`
- `multiprimary/errorstudy/ErrorStudy.C` `73952c1352dd0dae7d00370f9252a34d`
- `multiprimary/errorstudy/run_errorstudy.sh` `a824e0b7a9eb81a8100f706bfc453e83`
- `multiprimary/Writeup/MakeStep5Figures.C` `ff17c43e56b035de5cd492668226ee70`
- `multiprimary/Writeup/MakeWriteupFigures.C` `48c5b8051356be3ffafeb7aa61599106`
- `multiprimary/Writeup/make_writeup.sh` `708ac6b60ce893a22a7ed4c576eb8120`
- `multiprimary/Writeup/part2.tex` `cf2916a37feea9b52ed3d7666e747c0c`
- `multiprimary/Writeup/MultiSourceCrosstalk.tex` `d9892df4307a14dee1342bb27d64e23d`
- `multiprimary/Writeup/ModeDiagram_tikz.tex` `e61620ccdbf48456d564c80f57e24fc6`
- `multiprimary/Writeup/ModeDiagram_standalone.tex` `6442e0d7535dc37949a75d18aee74ae3`
  New: errorstudy/* (dump copy of the step-4 code 343ca95c + comparison). Changed: Writeup/ (Part I in ADC, Part II added); backups *.bak20261110_pe, make_writeup.sh.bak20261110_nopart2,
  whole folder Writeup.bak20261110_beforestep5/. No change to applytemplatesNsource.C (79841f8b), fitNsource.h, run_pages.sh, pages*/ (protected md5s pass, 261 files).

## 2026-11-10 your choices after step 5 (DECISIONS 60): 10 % criterion = primaries; Figure 2 grey = the event's own noise
- `multiprimary/Writeup/MakeStep5Figures.C` `32743ac1911facaf432205a24d99bdda` (tab5_results / tab5_split noise rows = own mean sigma_i; figures unchanged)
- `multiprimary/Writeup/make_writeup.sh` `a44cf91aaa3bff1529ca6e53bd9e8e2b` (+ \DocDecChoices)
- `multiprimary/Writeup/part2.tex` `75e062588fec299fbc207d08257c32cd`
- `multiprimary/Writeup/MultiSourceCrosstalk.tex` `fa355649f89a70cb9b7cbcab8705b164` (Figure 2 = fig5_rms_own.png)
- `multiprimary/Writeup/MultiSourceCrosstalk.pdf` `3337c57b4721202399cb2f915e78d569` (34 p.; previous 2fb6ed21 = *.bak20261110_profilegrey)

## 2026-11-10 camera-page source boxes = before / after values (DECISIONS 61), drawing only
- `multiprimary/applytemplatesNsource.C` `d2dde8b929b31f86f61a59c3345da78e` (backup .bak20261110_srclabels = 79841f8b). Result files identical (examples_srclabels/README.txt).

## 2026-11-12 0.1-sample time shift, MP_XSHIFT 2 (plan continuring-to-work-in-enumerated-quasar Part 1; DECISIONS 63)
- `multiprimary/applytemplatesNsource.C` `7b1a857a94eb71433a7444b6ee2ae84f` (backup .bak20261112_wholeshift = d2dde8b9). MP_XSHIFT 1 == pages_v4 (examples_contshift/whole).
- `multiprimary/fitNsource.h` `ffc047ba5575752136b9fa67ce95731c` (xshift int -> double; backup .bak20261112_wholeshift = 1883d3f5); regression R1/R2 all 0 (examples_contshift/regress_fit).
- `multiprimary/examples_contshift/compare.sh` `e0a84cf47c5607c5138f659854adf137` (args: new folder, reference folder)
- `multiprimary/applytemplatesNsource.C` `3ab39146b3e3f86e3015e3bc22746d74` (MP_XSHIFT_STEP, default 0.1 = the grid/ files; backup .bak20261112_grid01; DECISIONS 64)
- Note: errorstudy/dumpNsource.C prints F.xshift with %d; it is a frozen copy for the finished error study - do not rerun it with the new fitNsource.h.
- `multiprimary/applytemplatesNsource.C` `e01bc982245698c93120f457728bd2bb` (default MP_XSHIFT 2, step 0.1; DECISIONS 65; == grid/ on the 16 examples)
- Part 3 step 3.1 (2026-11-12, multisiab/, DECISIONS 67-68): `multisiab/scanMultiSIAB.C` `c02cb55341691238d5e27486055bb7ac` (quadrant flasher rule; backups
  .bak20261112_v1 = no noise column, .bak20261112_v2median = camera-median flasher rule), `multisiab/run_scanMultiSIAB.sh` `8bce2bd37f3b0f0d03f2b31fac78e0f6`,
  `multisiab/plotMultiSIABsamples.C` `ac5b1decb7928515161d13bf2d0d7e29`, `multisiab/checkquad.C` `ceb9c3258056c001c848b974da078401`, `multisiab/checkv5flash.C` `e62e5e4d8e3068da51073fb8fd96b6ab`
- 2026-11-12 evening (DECISIONS 69, rule b = flasher calibration script cut): `multisiab/scanMultiSIAB.C` `ec311c3087f8c91f1b59a73bbf36053a` (backup .bak20261112_v3quadrant = c02cb553),
  `multisiab/run_scanMultiSIAB.sh` `ce0f1685d52d1fee7166ca965d652f64`, `multisiab/plotMultiSIABsamples.C` `4783690e7600bd5a0c2bfac4af656202` (backup .bak20261112_v3quadrant)
- 2026-11-12 late (DECISIONS 70, rule b = camera mean >= 500 or every quadrant lit, 3 x noise): `multisiab/scanMultiSIAB.C` `2191473b7944cc14cd701d6a880ed0c7` (backup .bak20261112_v4calib = ec311c30),
  `multisiab/run_scanMultiSIAB.sh` `57dfe1e9dbd3c12e12c7256919fd3c9d`, `multisiab/plotMultiSIABsamples.C` `63923c8595bf5167722fbfbe1f806c77` (backup .bak20261112_v4calib), `multisiab/flashlevels.C` `26045a9625ed3db6cf554aa9c619c5c5`
- Part 3 step 3.3 (2026-11-12 night, DECISIONS 72-73): `multisiab/applyMultiSIAB.C` `24ca3e89a8836c6e8dda0bcbec12989e`, `multisiab/run_applyMultiSIAB.sh` `645de089e33eeb40fca74b3bb8dc1734`;
  `multiprimary/fitNsource.h` `3f1d1c9e2dc0187ee27feafc00dec8b9` (FitSources/SatEdgeT templated on the trace type; backup .bak20261112_shorttrace = ffc047ba; R1/R2 0, pages_v5 16/16 same)
- 2026-11-13 raw-event panel (DECISIONS 74, drawing only): `multiprimary/applytemplatesNsource.C` `210b93d8aca9bb1611d232dfbdb45436` (backup .bak20261113_3panel = e01bc982),
  `multisiab/applyMultiSIAB.C` `aa8e8a2c0acdb334cb1b59d6ee6a905e` (backup .bak20261113_3panel = 24ca3e89), `multiprimary/Writeup/make_writeup.sh` `33a8c0417d530d78467edd8544bb6c18`
  (backup .bak20261113_3panel). Checks: multisiab examples4p_482 / examples4p_200 result files == examples_482 / examples_200 (36/36 each,
  applied_summary / siabs / quadrants same); write-up example summaries drawn with the new code == Friday x 24.1 (4/4), R1/R2 0.
- 2026-11-13 later, 1st panel = AFTER with the sources unmasked (DECISIONS 74, your correction): `multiprimary/applytemplatesNsource.C` `586c43bb4de4eb4303208cf1ac136df9`,
  `multisiab/applyMultiSIAB.C` `09c92bc77f3d0f395cd0e8b7c7655795` (backups .bak20261113_rawpanel = the raw-panel versions), `multiprimary/Writeup/make_writeup.sh` `305453b0b6f7209c3c7e825c8e99f8be`.
  Same checks passed (examples4p_* == examples_* 36/36 per cut; write-up 4/4 == Friday x 24.1, R1/R2 0).
- 2026-11-13 panel moved to the right (DECISIONS 74): `multiprimary/applytemplatesNsource.C` `678327c3f6fb23a955d48c056ddd2653`, `multisiab/applyMultiSIAB.C` `5e5d866c2e26a4781186c2b158a45c23`
  (backups .bak20261113_leftpanel). Same checks passed.
- Part 3 step 3.4 prep (2026-11-13 ~17:0x, Opus): `multisiab/run_batchMultiSIAB.sh` `e41c0910a9f1f5524571308ae65c7046` (parallel driver;
  applyMultiSIAB.C unchanged = 5e5d866c). Check: batchtest_482 / batchtest_200 (3 chunks) == examples4p_482 / examples4p_200: 36/36 event txt
  (dates stripped), PNG 85/85 and 65/65 byte-identical, applied_summary / siabs / quadrants identical, merged page totals 47+38 / 41+24.
  Lists multisiab/lists/cut{482,200}_set{1,2,3}.txt from scan_all stored bits: 795/795/789 and 795/795/795 == scan_all counts.txt.
- 2026-11-14 night (plan i-have-updates-on-dreamy-rain 1.4a/b, DECISIONS 82; allsignal/R1_roicheck.txt): `allsignal/scanAllSignal.C` `55a72043e51a8894a18a50dce6148edb`
  (from multisiab/scanMultiSIAB.C 2191473b, unchanged there), `allsignal/run_scanAllSignal.sh` `010cca8806809c22019ed5a5b9329db2`, `allsignal/check_scan.sh` `8565bbc83c099e3ba664d664b3d35e3d`,
  `allsignal/cmp_events.C` `02c31552c724193a1438129504e662e7`, `allsignal/lists/forced_old.txt` `06af758f141ec84267928a463685c19f` (7097 events); fitNsource.h unchanged 3f1d1c9e
- 2026-11-14 late (plan i-have-updates-on-dreamy-rain 1.1-1.3, DECISIONS 83-84): `allsignal/CrosstalkRemoval.h` `a2a5ac337f47bde793bc35dc44a9bdd2` (the callable model),
  `allsignal/applyAllSignal.C` `c945e77501def28a7e06695aacc15c29` (driver, text files only, no pages yet), `allsignal/run_applyAllSignal.sh` `6d7ed56ce596305471fcd1352c9b413d`,
  `allsignal/dev/testModel.C` `11131b16d466076b81d73d05b8dc8042` (smoke test), `allsignal/lists/regress_events16.txt` `e6a72f13c658b28a48787314988a4645` (= multisiab/regress_events16.txt).
  fitNsource.h unchanged 3f1d1c9e. R4 allsignal/regress_v5 (AS_SIGNALS 0 AS_PRIMRULE 0) == multisiab/regress_v5 == pages_v5: 16/16 (summary.txt non-# lines + camera_pe.txt).
  Smoke test dev/test2.log, test3.log (20241012, 13 events): CHECK closed-form K == full normal matrix on 231 fits, max |dK| 1.3e-15, max |dA| 5.7e-13 ADC.
- 2026-11-15 (plan i-have-updates-on-dreamy-rain 1.2 pages + R5 tools, DECISIONS 85): `allsignal/AllSignalPages.h` `c6e7e8ca931c792ddd1476079fa52776` (pages, drawing only),
  `allsignal/applyAllSignal.C` `005bad9f98181104171b2cb938ba668d` (+ PAGES 1 / PDFS; text files unchanged: R4 rerun dev/pagetest/regress_v5_pages == regress_v5 16/16
  summary non-# + camera_pe + pixels + rounds), `allsignal/run_applyAllSignal.sh` `a91c9524fe1032c2356e87a4a50388c4` (+ pdfs arg, merged PDFs, DONE),
  `allsignal/run_batchAllSignal.sh` `078fdb2fc9799ad9a21eed1d8976fdbe` (parallel driver, round-robin chunks), `allsignal/lists/make_devset.sh` `b36f41f215f7026b7a0adf359fcecfd4`,
  `allsignal/lists/devset.txt` `6fcaae00acfb21e851ca4ab3ff5c683c` (43 events), `allsignal/devset_table.sh` `cbb1e1497f728e52dca3c178acc98e04`. CrosstalkRemoval.h unchanged a2a5ac33, fitNsource.h unchanged 3f1d1c9e.
- 2026-11-15 ~00:3x (plan i-have-updates-on-dreamy-rain, model change after DECISIONS 87, DECISIONS 88): `allsignal/CrosstalkRemoval.h` `7560993a894f09e58cc492394bd59222`
  (from a2a5ac33, backup .bak20261115_preclean: loneK1 default 1; AS_SEQCLEAN 1 = later SIABs of a quadrant on traces cleaned of the earlier ones' quadrant crosstalk at a
  provisional K_Q). `allsignal/dev/seqclean/cmp.sh` `58672ae04882cfb5cb4e8b29a596add2`. Checks: R4 dev/seqclean/R4 == regress_v5 16/16 (summary non-# + camera_pe + pixels + rounds);
  AS_SEQCLEAN 0 AS_LONEK1 0 dev/seqclean/noop6_off == devset/ 6/6 (multi-SIAB quadrants + 1 flash). applyAllSignal.C 005bad9f, AllSignalPages.h c6e7e8ca, fitNsource.h 3f1d1c9e unchanged.
- 2026-11-15 ~12:3x (DECISIONS 90, lone primaries K fitted): `allsignal/CrosstalkRemoval.h` `1201fe8734818f8b2d942853c04f171c` (from 7560993a, backup .bak20261115_lonek1:
  Settings loneK1 default 0 + comments only). Checks: R4 dev/lonek1/R4 == regress_v5 16/16; AS_LONEK1 1 dev/lonek1/noop6_lone1 == devset_v2 6/6 (dev/seqclean/cmp.sh).
- 2026-11-15 ~20:3x (step 1.7 / R8 decision plots, DECISIONS 95): `allsignal/decisionplots/MakeAllSignalPlots.C` `0c9852898ebc9edb750aa13c3f66b891`,
  `run_MakeAllSignalPlots.sh` `857fc03e9d815065db0e79b5d369e933` (new; reads the R7 tables only). Checks: rows read == table lines (cosmic SIABs 6074 + 4319,
  quadrants 3289 + 2420; HLED 1335 / 370), uniform labels 2192 of 2192 found, 0 WARNING lines; class from the order column == cols 11/12 on every event.
- 2026-11-15 ~23:1x (plan i-have-updates-on-dreamy-rain step 4 CorrectedData, DECISIONS 96; new tool, all in
  /projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/CorrectedData/): `README.md` `a2e2005776c921c9846d49aaa01d4bfc`,
  `run_script.sh` `f834d578e7ea3c16fa693a679a2aa165`, `compile_script.sh` `19578ac6b8605ddb980aab48dc0a8366`, `check_script.sh` `2cb5182bb83d0b35ba60760abe949ab8`,
  `scripts/ApplyCorrections.cpp` `1365901a1453285f923750b965c7d98e` (binary `scripts/ApplyCorrections` `8e9b1fcc3eab8098a2d9a0d5d1452304`),
  `scripts/CorrectedUnits.h` `dae324d5fdcc25743429f74e8cb4f01c`, `scripts/Makefile` `88957f6d0ad347927497d271fb519b03`, `scripts/checkCorrected.C` `f65a1bf56749877926c58dcbb941c5c8`.
  Model copies in `scripts/crosstalk/` == ~/crosstalkremoval: allsignal/CrosstalkRemoval.h 1201fe87, multiprimary/fitNsource.h 3f1d1c9e,
  twoprimary/fit2primary.h b927d02e, library/CrosstalkTemplates.h 98df8077; library read in place crosstalkSuppresion/library/CrosstalkTemplates_v1.root 825e72ce.
  TimeWalkCleaning comments only (no code change): `EventCleaning.h` c21273b9 -> `133cedc56c5a0fc1ca87f2e6a6e13dc9`, `README.md` 8f2ac22c -> `2aff9ef91317b3977c3d55ea5db20b60`
  (backups *.bak20261115_cdnote). Test driver `allsignal/logs/run_R9.sh` `1db339e0d705a5f54079cab0184755d3`.
  R9a output `CorrectedData/Output/20260603/Merged_fc_cr_CoBo0_AsAd0_2026-06-03T06:03:56.762_0000.root` `2905b2db9caabf1e9d98dedc8215820a` (log R9a.out, exit 0).
  Checks R9a: CHECK vs CEvent::SetAmplitudeValuesTimeBin HLED 24785 + Test 6060 pixel-entries, max |diff| 0.000502 PE, 0 above 0.001;
  check_script.sh RESULT ALL PASS (untouched pixels == raw x calibration: HLED 131072 + Test 2627584 samples, 0 differ; IEvent w/o traces + ISiPM
  byte-identical 97 + 27 entries); --same 1-thread ref (scratch ref1, first 3 entries/tree) vs 20-thread R9a: traces 0 differ, fit values 22409 + 21657, 0 differ.
- 2026-11-16 (plan i-have-updates-on-dreamy-rain steps 2 + 3, DECISIONS 97): new folder allsignal/Writeup/: `CrosstalkRemoval.tex` `ffa0ee591aa7c620c4c6e573a261bd68`,
  `Flowchart_tikz.tex` `a5764c14a7cd50e8d4a3fce9106155eb`, `Flowchart_standalone.tex` `939e3b0e015d40164fb245b8d89d6f68`, `make_numbers.sh` `ff2662e3372c72860f97e212eb8ab9cf`,
  `make_writeup.sh` `ac2773228adaf669273b60a9d3dcc40b`, `CostSplit.C` `3ae776c776446b0aeb2027437cce1a36`, `README.md` `3f97f4cddcadf50c1cedcaf4bc454640`.
  Build ./make_writeup.sh: 0 undefined refs, 2 overfull boxes < 2.2 pt; CrosstalkRemoval.pdf 21 p., Flowchart.pdf 1 p. Model unchanged (CrosstalkRemoval.h 1201fe87).
  R9b check logs/R9b_check.txt (36 PASS, 0 FAIL).
- 2026-11-16 ~13:1x (DECISIONS 97 addendum): flowchart without the output-file box and the calibration box (user: "do not include adding to the
  new output file"; CorrectedData format changed the same day to raw ADC Merged_cr_ in another session); note Sec. 10 now says the tests used the
  first (calibrated) format; make_numbers.sh reads that format's code from CorrectedData/scripts/backup_20261116_PEformat/ (md5 1365901a / dae324d5
  == the R9 runs). New md5s: `Flowchart_tikz.tex` `ee9a9d9252472a22660de0a4485834dc`, `Flowchart_standalone.tex` `29bc34cf0f7392b1cc521bd683233e34`, `CrosstalkRemoval.tex` `299d92ded0d979091c1fe6a5bd4b13ad`, `make_numbers.sh` `5ffb24d87f01d2bf1f3b68fe4287abdd`. Backups Flowchart_tikz.tex.bak20261116_withoutput, CrosstalkRemoval.tex.bak20261116_preformat.

2026-11-17 injection test (allsignal/injection, DECISIONS 99): injectAllSignal.C 160f1bd4, plotInjection.C b10e198d, run_injectAllSignal.sh b26269d5, run_plotInjection.sh b51f3c32, lists/make_hosts.sh c1e6d589; model CrosstalkRemoval.h 1201fe87 unchanged.
2026-11-17 injection ladder (DECISIONS 99 addendum): injectAllSignal.C 40c0480c (backup .bak20261117_onepernclass), plotInjection.C ccc84e78.
2026-11-17 injection pilot: injectAllSignal.C f7810b05 (per (host,class) RNG, CHECK clip rule), plotInjection.C 823a847d, run_batchInject.sh 26bab54d (new).
2026-11-17 plotInjection.C d787af2e: Examples get a 1st page per injection (raw, raw + injection, their difference vs the injection term A P; largest gap printed) - user 'injected pulse is the same as raw + injection's injection term'; pilot20 pages remade (20/20 examples <= 0.50 ADC).
2026-11-17 plotInjection.C 82faef16: the injection page removed again (user: not necessary); truth label stays 'injection term A P (truth)'.
2026-11-17 plotInjection.C 3cf5dff4: one colour per quantity in InjectionValidation + Examples (user question): before orange, after blue, diff aqua (P headline = aqua), truth black dashed, model A yellow, crosstalk subtracted magenta, host grey, medians/bands black.
2026-11-17 plotInjection.C 69a34dc2: Examples page (a) = the traces directly in raw ADC (host raw, raw + injection = model input, raw - A P computed from the truth (must overlap; largest gap printed, 0.47-0.50 ADC on all 20 pilot examples), corrected, host corrected) - user 'show the traces directly'.
2026-11-17 plotInjection.C 34b0752a: Examples page (a) + 'injection only' = host pedestal - A P (black dashed); raw - A P check now black dotted, host corrected grey dashed (user: 'where is the injection only').
2026-11-17 plotInjection.C d85df0ac: 'injection only' curve removed again (user); note explains host corrected.
2026-11-17 plotInjection.C c1ec7f71: 'injection only' curve put back (user 'wait nvm put it back'); note also explains host corrected.
- 2026-11-20 (DECISIONS 107, AS_SATFALLBACK): `allsignal/CrosstalkRemoval.h` `2af6712d16b47a962da2cbd29ce10a40` (from 58d940ac, backup .bak20261120_presatfallback),
  `multiprimary/fitNsource.h` `a204a1740af4c2145e8b71889fd5b1cc` (from 3f1d1c9e, backup .bak20261120_presatfallback; switch off by default = older callers unchanged),
  `allsignal/satfallback/tally_satfallback.sh` `5014961315c17f4b1773ab852b4080b4`. Regression allsignal/dev/satfallback/devset_sf0 == devset_v4clean 174/174.
- 2026-11-20 ~14:5x (DECISIONS 107 addendum: AS_SATFALLBACK 2 default = floor runs >= 5 -> 4 -> 3; write-up): allsignal/CrosstalkRemoval.h 47ade9fe; multiprimary/fitNsource.h 15ec947b; allsignal/satfallback/tally_satfallback.sh 50149613; allsignal/satfallback/make_numbers_satfallback.sh 103597a0; allsignal/satfallback/libCensus.C 694987a4; allsignal/Writeup/CrosstalkRemoval.tex cb95743c; allsignal/Writeup/Flowchart_tikz.tex 2f6f324c; allsignal/Writeup/make_numbers.sh 7163beb9; 
  Regression (satfallback/satfallback_numbers.txt): sf0 == devset_v4clean 0/174; sf1 vs sf0 1 event (20251101 E5); sf2 vs sf1 2 events (20250726 E102, 20251019 E27).
  Write-up rebuilt: CrosstalkRemoval.pdf 28 p., 0 undefined; backups *.bak20261120_presatfallback in allsignal/Writeup.
