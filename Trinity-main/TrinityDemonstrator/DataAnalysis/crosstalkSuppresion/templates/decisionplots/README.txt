In the repo (2026-12-03): templates/decisionplots/ holds the code and this README; the pages and builds named below (274 MB)
were made on the lab machine in ~/crosstalkremoval/decisionplots/ and are kept in
crosstalkSuppresion/.backup/crosstalkremoval_20261202/decisionplots.tar.zst. Run from templates/ (paths below are relative to it).

Phase 4, Step 1: decision pages (2026-11-04). P157 with the production settings: pedestal samples 0-99, 10% held-out (every
10th night), nights 20241001-20251231, no hand vetoes, glitch burst-night veto, flat-state events left out (FLATSKIP).
Samples: run_allpixels.sh prod decisionplots/prod 157 umerge,smerge,ssplit -> 1731 unsaturated images, 147 saturated (134 build
/ 13 held-out). Builds: run_decision_builds.sh -> response157_ped0{,_norej}/, response157sat_ped0{,_noise3,_noisenone,_norej}/,
applied157_ped0_heldout/, applied157sat_ped0/. Every page is listed with the macro that makes it and its numbers.

1. GLITCH VETO (glitch/, decision_glitch.C, tables glitch_tables.sh)      DECIDED: remove a pixel's candidates on its burst nights only
   glitch_fwhm.png, glitch_fwhm_vs_amplitude.png, glitch_example_traces.png, glitch_camera_counts.png, glitch_by_night.png, summary.txt
   The 2-3-sample spikes come in bursts on a few nights per pixel. On those nights the wide survivors are glitch-shaped too; on all
   other nights they look like P181 muons at a typical rate (0.84-1.58 x). In 2024-10..2025-12 only P74 (8 nights) and P77 (8 nights)
   have burst nights (>= 10 narrow per 10k events read). -> ../make_veto_glitchnights.sh, ../burst_nights.txt, ../veto_glitchnights.txt

2. "20 FLAT CHANNELS" STATE (flat_noise/flat_pages_final/, decision_flat_noise.C(1), decision_flat_traces.C)
                                                                            DECIDED: flag flat-state events, include them nowhere
   flat_traces.png: the 20 channels (P6 P9 P38 P41 P65 P78 P84 P97 P110 P116 P134 P137 P166 P169 P193 P206 P212 P225 P238 P244) go
   dead flat (rms ~1.5 ADC instead of ~21) from sample 1 on; sample 0 sits ~40-50 ADC off. Every other channel stays normal.
   flat_rms.png: in every P157 event either all 20 are flat or none. flat_response.png: in the flat state the crosstalk changes
   (P156's main lobe at +77 ns instead of +22 ns unsaturated; +92 vs +47 ns saturated). flat_by_date.png: 15 P157 events in 12 nights.
   The test uses the rms in samples 150-219 (the pedestal stays 0-99; sample 0 hides the state in 0-99).
   P157: 8 unsaturated build events (step 7 caught none) and 7 saturated build events (all 7 were step 7's saturated rejections).
   -> buildtemplates.C / buildtemplates_sat.C FLATSKIP 1, flat_state_events.txt in each response folder

3. STEP-7 THRESHOLD (step7/, decision_step7.C)                            OPEN
   step7_hist.png: each build event's largest 3-sample leftover after subtracting the prediction. Unsaturated: median 5.9 PE,
   90% 8.1, 99% 10.2, max 16.9; 10 PE (now) rejects 20 of 1568, 8 PE would reject 173. Saturated (flat events out): median 6.1,
   90% 7.9, 99% 10.5, max 12.4; 10 PE rejects 2 of 127, 8 PE 12. 6 sigma of the median noise = 5.3 PE, so 10 PE decides.
   step7_where.png: the rejected unsaturated events fail almost all in quadrant pixels at +150..+970 ns (single ~10 PE pulses,
   not crosstalk). step7_examples.png: three of them drawn; the saturated ones are P157's own recovery and a P208 pulse.
   step7_templates.png: templates with vs without step 7 differ by <= 2.6 PE (unsaturated case 2, P156), <= 0.94 PE saturated.

4. SATURATED QUADRANT NOISE CUT (flat_noise/noise_*.png, decision_flat_noise.C(2), summary_noise.txt)   OPEN
   noise_ratio.png: 11.0% of quadrant pixel-events are above 1.5 x their median noise, 1 above 3 x.
   noise_kept_removed.png: the removed events (red) carry the same crosstalk as the kept (grey); the templates with and without the
   cut lie on top of each other. noise_templates.png: the quadrant class-mean template moves by <= 0.19 PE (3 x and "none" are
   identical). noise_kept_per_pixel.png: events used per quadrant pixel, floor runs 1-4: 1.5 x 30.1 / 57.6 / 19.6 / 3.8,
   none 34 / 64 / 23 / 4.
