# Decisions made without your input (multi-source work)

You asked (2026-11-06 ~20:25, before going to eat): "if i dont answer just continue to run and make notes on when you made a
descion that isnt in the note". Every choice below was mine; each says what, why, and how to undo it. Newest at the bottom.
Plan = `~/.claude/plans/so-we-want-to-peppy-thimble.md`; your decisions are in CHECKLIST.md, not here.

## N1 (fitNsource.h), 2026-11-06 ~20:10
1. **Unsaturated source times are scanned in PAIRS** (81 x 81 grid, every pair per sweep, up to 6 unsaturated sources; one at
   a time above 6, flag cd_1d). Why: one-at-a-time landed in a worse minimum in 10 of 446 two-primary events (chi2/ndf 49.8 vs
   11.5 in P116_P117 0024); pairs reproduce the two-primary fit exactly. Undo: `maxPairScan = 0` argument of FitSources.
2. **"Crosstalk-only" secondaries were counted with the cross terms at K = 1** (mode A) in regressNsource.C R3. Why: N1 only had
   the fit; K_sum needs the correction step. Effect: with mode B less is removed, so fewer would be crosstalk-only.

## N2 (scanNsource.C), 2026-11-06 ~20:20
3. **Loose scan**: every event with the brightest pixel >= 20 PE and nothing >= 20 PE outside its SIAB is kept (all 256 raw
   traces), N counted after. Why: lets the 20 PE rule change later without reading the 159 nights again. (Proposed in chat;
   you said "begin moving to the next step".)
4. **Stored per night**: N = 1: 2 events, N = 2..6: 5 each, N >= 7: 5 (MP_CAP1 / MP_CAPN / MP_CAP7). Why: spread over nights,
   ~1.3 GB at most; every passing event is still listed in candidates.txt. Undo: raise the caps and rerun (resumable per night).
5. **Outside-SIAB veto at 20 PE** (MP_OUTPE = the secondary cut). From the plan; also removes flasher events.
6. **Event health, floor and flat rules copied from scan2primary.C** (drift <= 30 ADC, droop <= 5 %, noise <= 3 x camera
   median, flat state out); a floor sample is allowed only as one clean saturation run in samples 200-299, <= 30 long
   (buildtemplate.C SATURATEDSOURCE). No isolation / second-pulse rules (those were for building templates).
7. **PE in the scan = (mean of samples 0-99) - lowest sample in 230-250**, the apply macros' convention, not the scan's median
   baseline, so N in the scan = N in the correction.
8. **The primary must be a non-flat channel** (pedestal rms >= 3 ADC) and the burst-night rule applies to the primary and to
   every >= 20 PE pixel of its SIAB.

## N2 run / N3 (applytemplatesNsource.C), 2026-11-06 ~20:30-20:45 (you away)
9. **Nights stop reading once every per-N cap is full** (32 stored events): most nights finish in 30-80 s, so the full scan
   takes minutes, not 1.2 h. Consequence: candidates.txt per night covers only the events read until then, so the per-N RATES
   are from a partial night. Undo: set the caps very high (rerun; resumable).
10. **Samples shown = for each N the FIRST stored event in time order** (night, file, entry) among the nights finished at that
   moment (`pick_samples.sh`). No hand picking. Result: the N = 3-6 samples all have a saturated / ~150 PE primary whose
   "secondaries" are crosstalk-only (your 20 PE reminder).
11. **K is applied only to the SIAB pixels without a source, and only for N >= 2 with at least 4 such pixels**; N = 1: K is
   measured and logged, not applied (the library is built for one source). Mode B loop: tolerance 0.001, at most 20 rounds;
   each source's correction (the others' crosstalk) uses the fit's factor. Same as the two-primary mode B.
12. **Quadrant K = DIAGNOSTIC ONLY, not applied.** Seen on sample N = 5 (two real ~150 PE sources): the 48 quadrant pixels got
   WORSE with eq. 6 (rms 2.48 -> 2.85 PE, inverted ringing, -7 PE at +80 ns). The same K measured on the quadrant average is
   0.46 there and would give 1.20 PE (noise 1.03); on the other samples 0.78-1.02 (little change). Your earlier rule was "the
   over fitting only appears in the SIAB containing the primary", so I did not change the correction; numbers are logged in
   summary.txt / applied_summary.txt (columns quadK_diag ...). Undo/adopt: your call.
13. **Crosstalk-only secondaries are fitted as sources as they are** (your raw rule): they get small or NEGATIVE own amplitudes
   (-10.7 to +5.3 PE) with times at the edge of the +-10 ns scan (flag t_at_scan_edge). I did not add an A >= 0 constraint or
   drop them; that is the 20 PE question you wanted to think about.
14. **Pages ported for N sources: camera_before_after (with the trace row), fit, ksum_explained.** Not ported (yet):
   siab_average (its content is ksum_explained (b) and (d)), residual, over_overlay, quadrant pages.
15. **Event names = night_hhmmss_part_E<entry>** from the merged file name (e.g. 20241012_103830_0000_E70); a numbered data set
   comes when the scan is complete.
16. **N4 runs the correction on EVERY stored event with N >= 2, including N >= 7** (run_applyall.sh, no pages, 6 workers).
   Why: the N >= 7 events are mostly the saturated-primary / crosstalk-only case; they are the data for your 20 PE rethink.
   Above 6 unsaturated sources the fit scans times one at a time (flag cd_1d, decision 1).
17. **Second set of samples = for each N = 3..6 the first event (time order) with NO crosstalk-only secondary**
   (`pick_real.sh`), so you also see genuine 3-6 source events. The first set (decision 10) stays as it is.
18. Bug found and fixed on the way (not a method choice): event lists built from `nights/*/candidates.txt` also read nights still
   being scanned (`<night>.tmp/`), whose events cannot be found yet; lists now use finished nights only (`nights/????????/`).
   The 5 samples shown were all from a finished night, unaffected.

## N4 (all stored events), 2026-11-06 21:12-21:20 (you away)
19. **Source-fit convergence is now the NET time change over a whole sweep** (fitNsource.h; was the largest single step). Why:
   with 3+ unsaturated sources two pair scans moved one time +0.04 / -0.04 ns every sweep at an unchanged chi2 (159,348.4
   from sweep 3 to 40 on 20241022_061257_0000_E2), so ~40 % of N = 3-6 fits were flagged not_converged although the
   amplitudes no longer changed. The values do not change (the end-of-sweep state is the same); only the flag. Two-source
   regression re-run: still identical to fit2p (R1, R2 all 0). Old header `fitNsource.h.bak20261106_stepconv`, old regression
   `regression_stepconv_20261106/`, old all-events run `applied_all/` (v1); new run `applied_all_v2/`.
20. **Findings I did not act on (your call):** (a) the joint fit's chi2/ndf is WORSE than the separate single fits in ~37 % of
   events at every N, also in 139 of 312 N = 2 events whose secondary is real (the predicted crosstalk into a source does not
   match its fit window that often; amplitudes may be biased; the Section 5 injection test would measure it); (b) in most
   N >= 3 events a source's time sits at the +-10 ns scan edge (mostly the crosstalk-only secondaries); (c) for N >= 7 (one
   time at a time) the K loop did not converge in 464 of 795 events (20 rounds).
   **Correction 2026-11-08 (recount from every event's summary.txt, weighted chi2/ndf as printed on the pages):** (a) is NOT ~37 %
   at every N. Joint worse than single: N = 2 135/795 (17 %), 3 69/795, 4 44/795, 5 26/793, 6 13/770, 7+ 26/795; all 313/4,743.
   The 37 % holds for the N = 2 events whose secondary is real: 114/312 (not 139). Crosstalk-only secondaries are explained better
   by the joint model, so the fraction falls with N.
21. **Samples with only real secondaries exist for N = 3 (49 events), 4 (4), 5 (1), 6 (0)**; pages for the first of each in
   `applied_real/`. With the raw 20 PE rule, 61 % of the N = 2 "secondaries" are crosstalk-only too (312 of 795 N = 2 events
   have a real secondary).

## primary1-5 folders (your request 2026-11-06 ~21:40: "Do the same for 5 pixels and make sure all the PDFs are findable in like
## primary 1,2,3,4,5 folders storing the before correction post correction pngs")
22. **"primary N" = the number of sources N** (primary + secondaries) of the event; folders `pages/primary1` ... `primary5`.
   "Do the same for 5 pixels" read as: the before / after pages of the 4-source event, for 5 sources (sent: the one 5-source
   event with only real secondaries) and for every N up to 5.
23. **Every stored event goes in** (N = 1: 318, N = 2: 795, 3: 795, 4: 795, 5: 793; ~9 GB), not a selection; index.txt lists
   which have crosstalk-only secondaries and an extra PDF holds only the events with all-real secondaries.
24. **Before / after as separate pictures**: before, after on the before scale, after on its own scale (camera + trace panel
   each), next to the combined page; every page also as a single-page PDF, merged per folder with pdfunite (PDF pages in time
   order = index.txt). README.txt in pages/ explains the layout.

## "Why is the other cases of 4 and 5 so small. Find more" + "Also create a second set with the secondary can be 10 PE" (2026-11-06 ~23:00)
25. **Why so few (answer)**: (1) the real-secondaries PDFs took only events with ZERO crosstalk-only pixels; most events with 4-5
   real sources also hold 1-3 crosstalk-only pixels (raw N 6-7+), so they were in no 4/5 PDF; (2) the first scan stored at most 5
   events per raw N per night, the first ones in file order, and stopped reading each night once all caps were full (~30 % of the
   events read); (3) a saturated primary pushes its SIAB neighbours over 20 PE with crosstalk alone, so the raw N = 4-5 bins fill
   with saturated-primary events. Recount of the stored events by REAL sources (>= 20 PE after the other sources' fitted
   crosstalk): real 4 = 46, real 5 = 9, real 6 = 1 (pages: pages/real_sources/real4, real5, real6).
26. **"Find more" = a second, full scan** (`scan_v2/`, MP_FULLNIGHT 1: every night read to the end) that stores, with no cap, every
   event whose ESTIMATED real sources >= 4 (MP_REALMIN 4; estimate = the primary fitted alone, its predicted crosstalk removed;
   the full fit then decides the real N). The raw-N caps of the first scan are off in this scan (MP_CAP* 0).
27. **10 PE set = secondaries >= 10 PE RAW, connected, primary's SIAB** (your raw rule, threshold 10), primary >= 10 PE; folders
   pages_10PE/primary1-5 as for 20 PE; per night up to 2 (N = 1), 5 (N = 2-6), 5 (N >= 7) events per N bin.
28. **The outside-SIAB veto stays at 20 PE for the 10 PE set** (not 10): a saturated primary puts 7-10 PE of crosstalk into its
   quadrant pixels, so a 10 PE veto would remove most saturated-primary events. Pixels outside the SIAB at 10-20 PE are neither
   sources nor vetoed.
29. Expected with 10 PE raw (seen on the 8-file test): every SIAB pixel of a saturated / >= 62 PE primary is >= 10 PE from
   crosstalk alone (mates_high 14.8 PE), so those events become N = 16 and no pixel is left to measure K (K not applied when
   fewer than 4 non-source SIAB pixels, decision 11).
30. Script options added for this: applytemplatesNsource.C secPE argument (default 20); run_pages.sh PATTERN (folder name) and
   SECPE arguments; scanNsource.C MP_FULLNIGHT / MP_REALMIN / MP_SECPE2 (default off = the first scan). Bug fixed on the way: a
   first real4-7 folder build put extra lines in index.txt (a text with spaces passed to dirname); rebuilt correctly.
31. **Full-scan real-source folders get one more PDF, realN_before_after_K_measured.pdf** = the events where K could be measured
   (>= 4 SIAB pixels without a source). Why: 490 of the 722 real-4 events (95 / 121 real-5) have raw N >= 13 (mostly a saturated
   primary, the raw 20 PE rule makes nearly the whole SIAB "sources"), so K is not measurable there and their correction runs
   unscaled (K = 1), which over-corrects in every case we measured. Finding, not acted on: this is the strongest argument yet
   for your 20 PE rethink.

## Quadrant page (your question 2026-11-08 "why are there no whole quardent plots per event in the folders", then "i need those
## quad plots for all the multiprimimaies")
32. **Why it was missing:** entry 14 - only camera_before_after, fit and ksum_explained were ported to N sources; the two-primary
   quadrant.png (applytemplates2primary.C:579-609) was left for later and never added. **Now ported** to applytemplatesNsource.C:
   the primary's whole 8 x 8 quadrant in camera layout, one panel per pixel, trace - pedestal in ADC (pulse down) like the
   two-primary page; black before, red dashed = what was subtracted (corrected raw - raw, so a saturated source's kept floor samples
   show 0), magenta after; frames red = source (thick = primary), blue = SIAB pixel without a source, black = quadrant. Choices of
   mine: source panels show the fitted A and raw PE -> PE without the others' crosstalk instead of rms; crosstalk-only secondaries
   get an orange label. PAGES 2 = quadrant page only (no other file written), used by run_quadpages.sh to fill in every existing
   folder (pages/primary1-5, pages/real_sources, pages/real_sources_fullscan, pages_10PE/primary1-5) + <folder>_quadrant.pdf merged in
   index.txt order. run_pages.sh now merges quadrant PDFs too. Backups: applytemplatesNsource.C.bak20261108_noquadpage,
   run_pages.sh.bak20261108_noquadpage. Tested: with the page added, summary.txt and camera_pe.txt are unchanged on 4 events.
   Seen on the first pages: in the 5-source all-real event 20250820_054826_0000_E28 the quadrant (x 1) is over-corrected - the red
   subtraction is larger than the black crosstalk and the after trace rings inverted (P118 1.56 -> 2.18 PE); quadrant K 0.58 there.
33. **Thinner trace lines on the camera pages** (your request 2026-11-08: "the lines on these plots primary#_before_after.pdf I dont
   like the thick lines keep all lines the same smaller thickness. apply that correction after the quarent plots are complete"):
   in the trace row under the cameras every trace and both averages are now drawn with line width 1 (were: sources 4, SIAB 2,
   SIAB average 6, quadrant average 5); the averages stay distinguishable by colour (dark purple, black), legend text changed to
   say so. Left as they were (my reading of "lines on these plots" = the traces): the grey horizon line and the red source boxes
   on the camera images. applytemplatesNsource.C PAGES 3 = camera pages only; run_camerapages.sh (started automatically once
   run_quadpages.sh finished) redraws camera_before_after / before / after_same_scale / after_own_scale in every event folder of
   pages/primary1-5, pages/real_sources*, pages_10PE/primary1-5 and re-merges the PDFs made from them (page counts checked).
   Backup: applytemplatesNsource.C.bak20261108_thicklines.
34. **PDF line widths now match the PNGs** (your request 2026-11-08: "the quarent plots lines are to thick have them be like they
   were in the 2primary care"). The two-primary quadrant page you compared with exists only as PNG; ours is also merged into PDFs,
   and ROOT draws a width-w line w x LineScalePS (default 3) heavier in a PDF than in the PNG - so every PDF page (traces, frames,
   dashes) looked several times thicker than the same page as PNG (also the cause of the heavy averages in primary#_before_after.pdf).
   applytemplatesNsource.C now sets gStyle->SetLineScalePS(0.6) (env MP_LINESCALEPS overrides); 1.0 was still heavier than the PNG,
   0.6 matched by eye (scratch comparison of the 5-source example). Line widths in the code are unchanged (quadrant traces 2 as in
   the two-primary page). run_camerapages.sh (entry 33) was stopped at 11:54 after pages/primary1-5 and replaced by
   run_redrawpages.sh: applytemplatesNsource.C PAGES 4 = every page, no result file; redraws all 7 pages of every event folder of
   pages/primary1-5, pages/real_sources*, pages_10PE/primary1-5 and re-merges every folder PDF (page counts checked).
35. **Closer dashes for the subtracted curve on the quadrant page** (your request 2026-11-08: "for the quadrent plot make the red
   dashed line much closer dashes"): line style 7 ("20 20") -> custom style 11 = "6 4" (gStyle->SetLineStyleString; env
   MP_QUADDASH overrides). Tested on the 5-source example (PNG + PDF). A shorter "3 3" made ROOT hang at 100 % CPU (killed after
   46 min), so not used; run_quadpages.sh now stops a worker after 40 min and lists any quadrant page left older than the run.
   All quadrant pages and <folder>_quadrant.pdf redrawn with run_quadpages.sh. Backup: applytemplatesNsource.C.bak20261108_longdash.
36. **"After" curve in every fit panel** (your question 2026-11-08 "so red is after" -> "why no after put them in"): the fit page
   showed the after-correction trace (magenta) only for saturated sources. Now every panel draws it: after = data minus the other
   sources' crosstalk x the fit's factor, i.e. the source's own corrected trace (the correction never removes its own pulse).
   Header split into 3 lines (it was cut off at the right), panel title "raw X PE -> after Y PE". applytemplatesNsource.C PAGES 5 =
   fit page only; run_fitpages.sh redraws fit.png/.pdf in every folder and re-merges <folder>_fit.pdf.
   Backup: applytemplatesNsource.C.bak20261108_noafterfit.

## Mode A vs mode B diagram + appendix (your request 2026-11-09: "a diagram showing the difference between mode a and mode b
## ... before with the sources traces together, then ... joined with the free parameters, then show how the K is found, then
## the traces after; for mode A show how this is directly applied as K=1 always" and "add an appendix showing how the mode that
## is not used is being calculated")
37. **Where:** in the write-up (Writeup/MultiSourceCrosstalk.pdf): Fig. 1 in Section 6.5 + Appendix A; the same diagram alone as
   Writeup/ModeDiagram.pdf / .png. Built by make_writeup.sh step 3b (applytemplatesNsource.C with XKFIT 0 on the example events
   -> logs/example_events_modeA.log; Writeup/ModeDiagram.C recomputes both modes with the Friday code and draws the panels; its
   printed lines are checked identical to both logs: mode A 22 lines, mode B 38 lines). Backups: make_writeup.sh.bak20261109_nomodes,
   MultiSourceCrosstalk.tex.bak20261109_nomodes.
38. **Event in the diagram:** the M = 2 example of the write-up (20241012_103830_0000_E70, P24 + P28, both unsaturated) - two
   sources keep the picture readable; Appendix A's table has all four examples (M = 2-5).
39. **What "mode A" means (your question "am i wrong that mode A uses K=1 all the time"):** the code's mode A (XKFIT 0) has the
   factor kappa = 1 on the other sources' crosstalk in the sources' fit and in the sources' correction, but it still measures K
   once from that fit and applies it to the SIAB pixels without a source (sc[mates] = K does not depend on XKFIT); quadrant x 1 in
   both. So mode A = round 1 of mode B with the sources corrected x 1 (checked: same fit and K in 4/4 examples). The diagram shows
   the code's mode A. "K = 1 everywhere" would be the note's eq. 6 exactly (two-primary MATEFIT 0), not drawn - can be added.
40. **Seen on the 4 examples (Appendix A):** mode B lowers the joint chi2/ndf in 4/4 (5.10 -> 3.56, 42.12 -> 15.43, 18.67 -> 7.50,
   12.28 -> 5.62), its amplitudes lie between mode A and the single fit for 14/14 unsaturated sources, SIAB rms after lower in 4/4,
   but the quadrant rms after is HIGHER in 4/4 (e.g. 1.00 -> 1.11, 1.67 -> 1.86 PE): larger amplitudes x linear quadrant templates x 1
   (likely reason, not tested; same issue as Section 10.5 / the quadrant K question).


## Rise-time overlays of the 10 PE run (your request 2026-11-09: raw source traces on top of each other, 10 events per M = 2-5,
## "I dont want these traces adjusted ... see if the rise time on the traces is at the same time")
41. **Events (my choice):** per M, 10 nights spread evenly over pages_10PE/primaryM's 159 nights, first event of each in page order
   (run_riseoverlays.sh). All 40 primaries happen to be unsaturated. **Traces:** pedestal removed only (+ sign flip, / 24.1 PE);
   the 50 % rise time is measured on the raw trace and only written on the page. Output pages_10PE/rise_overlays/ (README.txt).
   Seen (index.txt): the 90 secondaries the 10 PE run calls crosstalk-only reach 50 % 6-30 ns after the primary (87 of 90 >= +12
   ns, mean +21.6 ns); the 10 real ones -2..+10 ns (mean +3.3 ns). Only 40 events; candidate rule for keeping true sources, not
   applied - would need the decision plot on all ~3,175 10 PE events first.

## Iterated removal of crosstalk secondaries (your request 2026-11-09: "if the pixel after the correction is within the range of
## other crosstalk pixels then ... it gets removed as more crosstalk and the number of primaries gets adjusted")
42. **Your choices:** start with M = 4; one removal per round, weakest first, then refit; secondaries must stay connected to the
   primary (a secondary that loses the connection is dropped). Peak window stays 230-250 (your "230-250 is where the peak always
   lies"): decision quantity = corrected peak in 230-250; corrected rms (-50..+700 ns) only logged in iterdrop.txt.
43. **My choices:** "in range" = corrected peak <= the LARGEST reference value (the minimum changes nothing: below it is even less
   like signal); reference = SIAB pixels without a source minus pixels >= secPE raw not connected to the primary (may carry real
   light, e.g. P126 in 20241012_114230_0000_E0); weakest = lowest corrected peak; removed pixels become reference pixels, dropped
   (disconnected) ones do not; stop when < 4 reference pixels. Option MP_ITERDROP (default 0). Regression with 0: 20/20 files
   identical to pages_10PE. Backup applytemplatesNsource.C.bak20261109_noiterdrop.
44. **First 10 events (M4/summary_old_vs_new.txt):** M 4 -> 4 (2 events: 20250225_034958_0000_E21 = old result unchanged, 3 real
   secondaries 18-20 PE vs reference max 5.3; 20250720_065522_0000_E19 keeps 3 secondaries the old 10 PE rule called crosstalk:
   5.8-6.3 PE vs reference max 3.8, rising 18-24 ns late), 4 -> 2 (2), 4 -> 1 (6). Of 30 secondaries: 8 kept, 13 removed, 9 dropped
   (connectivity). Dropped although ABOVE the range: P43 in E147 (7.5 vs 6.3), P162/P163 in 20250821_035700_0000_E6 (1.9/2.7 vs 1.7).
   Kept although rising like crosstalk: P45 (E147, +29.5 ns), P51/P57/P59 (20250720), P1 (20251231, +11.7 ns). Events ending at
   M = 1 use the one-source rule (K 1.08-1.30 logged, not applied) - open.

## ±1-sample time shift + quadrant K_Q (plan ~/.claude/plans/shimmying-beaming-squirrel.md, step 1, 2026-11-09)
45. **Your choices:** delta in whole samples -1/0/+1 (your "the readout clock between pixels can be one time bin out of phase"),
   ONE per average, not per pixel: delta_S from the SIAB pixels without a source, delta_Q from the quadrant pixels; delta_S also
   delays the cross terms of the sources' fit (like kappa); the continuous best shift is only logged. K_Q from all 48 quadrant pixels
   (the number >= 482 ADC raw is logged), applied, not in the sources' fit. N = 1: logged, not applied; primary1 is not re-run.
   Old results protected (step 0 backup on Cedar; run_pages.sh refuses pages/, pages_10PE/, pages_10PE_iter/).
46. **My choices:** delta = the lowest chi2/ndf of the three, chi2 = sum (Ybar - K(delta) Zbar(n - delta))^2 / sigma_avg^2 over
   -50..+700 ns after the earliest source (sigma_avg as for K's error); a tie keeps 0; samples shifted in from outside the trace = 0.
   Mode-B loop: converged when |dK| < 0.001 AND delta_S unchanged (delta can flip between rounds: E70 +1 then 0). Correction: SIAB
   pixels x K, delta of the last K; sources x kappa, delta of the fit (F.xscale, F.xshift); quadrant x K_Q with delta_Q (with
   MP_QUADK 0 and MP_XSHIFT 1: x 1, still delayed by delta_Q). Continuous delay: Zbar re-predicted with every source's time origin
   moved, 0.25 ns grid over +-10 ns. Bright quadrant pixels counted at secPE x 24.1 ADC (= 482 at 20 PE). Switches MP_XSHIFT and
   MP_QUADK, default 1; both 0 = the old method. New: applied_summary columns 30-52 (index.txt 31-53: dS dS_best K_S at -1/0/+1,
   chi2/ndf at -1/0/+1, continuous shift + K, fit_xshift, the same 10 for the quadrant, quadK_applied, n_quad_ge_secADC_raw);
   summary.txt last line "# SHIFT/K_Q", line 4 says APPLIED when K_Q is applied; ksum_explained panels (e) chi2 vs shift and
   (f) residual at -1/0/+1; kquad_explained.png (same page for the quadrant); merged primaryN_Kquad.pdf. Backups *.bak20261109_noshift.
47. **Regression (switches 0):** 20/20 result files identical to pages_10PE/primary4 (the 10 M = 4 events); 12/12 result files and
   24/24 PNG pages identical to pages/ (the 6 examples); fit regression R1/R2 all 0, lines identical to regression/ (examples_shift/).
   Check (switchable, VERBOSE): the continuous scan at -10/0/+10 ns = chi2 at delta -1/0/+1 to 4 decimals, all 6 events, SIAB and quadrant.
48. **6 examples (examples_shift/compare_6events.pdf, verbose_best_KQ.log):** E51 (M 2) delta_S = +1: chi2/ndf 46.3 -> 18.6
   (continuous best +8.5 ns, 16.9), K 1.130 -> 1.177, SIAB rms after 2.42 -> 1.86 PE (noise 1.19); a first-lobe spike (~8 PE in the
   average residual at 0-20 ns) is left. E17 (M 2, your P36 example): delta_S = 0 (chi2/ndf 3.61; +1: 7.29), continuous best +3.5 ns
   (1.73): NOT changed by a whole-sample shift. E70 (M 2): delta_S = 0 (round 1 chose +1), continuous +5.5 ns (chi2/ndf 3.98 vs 11.06).
   M >= 3 (E0, E2, E28): delta_S = 0, continuous -0.75 / +0.25 / +0.25 ns. Quadrant: delta_Q = 0 in all 6 (continuous -4.0 .. +2.75 ns);
   K_Q 0.47-1.20; quadrant rms after, eq. 6 -> K_Q: E70 1.59 -> 1.53, E51 1.63 -> 1.61, E17 1.81 -> 1.81, E0 1.10 -> 0.58 (noise 0.54),
   E2 1.74 -> 1.42, E28 1.86 -> 1.36 PE: never worse. No quadrant pixel >= 482 ADC raw in these 6. Open: sub-sample offsets
   (E70 +5.5, E17 +3.5 ns) are not fixed by whole samples.
49. **Step 1 approved by you (2026-11-09, after examples_shift/quadrant_before_after_6events.pdf):** whole-sample delta and K_Q as
   implemented, defaults MP_XSHIFT = MP_QUADK = 1. Still open: sub-sample offsets (48) and possibly one quadrant shift per SIAB
   (by eye, some quadrant panels of E51 look out of phase with delta_Q = 0). Next: step 3 (START_adc.md), step 2 in parallel.

## ADC everywhere (plan ~/.claude/plans/shimmying-beaming-squirrel.md, step 3, 2026-11-09; START_adc.md; checks adc_check/, not_converged_adc/)
50. **Your rules (2026-11-09, after round 1):** "convert the 20 PE and any other to ADC / dont change inside of logs or file names unless
   they are new / put as many adc in terms of sig figs as given by the calculations / the plots are shown round to a whole number / just
   make sure to check the captions after the new plots are writen". So: no "PE" in any new output; the cut reads ">= 482 ADC raw" (the
   10 PE run: "241 ADC"); machine-readable files (summary.txt, camera_pe.txt, iterdrop.txt, index/applied_summary, VERBOSE log,
   modeA/B_lines, rise index, decision/secondaries summaries) keep the old PE format's decimals, now in ADC; pages, plots and TeX
   tables/macros show whole ADC. Old files, old logs and existing names (pages_10PE/, camera_pe.txt) unchanged.
51. **My choices:** the cut arguments stay PE inside the code (secPE 20 / 10, SECPE; fitN::FindSources in the frozen fitNsource.h takes PE),
   so every comparison is the same code; values are multiplied by 24.1 where printed (camB stays PE for the quadrant count, camBA = ADC copy).
   Unit-less columns that now hold ADC got the suffix _ADC (siab_rms_before_ADC ... avg_rms_K_ADC, quad_rms_with_quadK_diag_ADC);
   *_PE -> *_ADC; column positions kept. Readers (iterdroppage, riseoverlays, plotNsummary, not_converged_adc/PlotRounds.C) detect the
   unit from the header / the "====" unit token and show old PE files x 24.1. plotNsummary/plotSecondaries/iterdroppage got an optional
   outdir argument; plotNsummary/plotSecondaries also write a .pdf. Comparison tool: cmp_adc.sh (token by token, x 24.1 within rounding).
52. **Checks (adc_check/README.txt, cmp_C*.txt):** C1 = the 6 examples vs examples_shift/best_KQ: 16 files, 0 bad, max |ADC - 24.1 PE|
   0.118; K, kappa, delta, chi2, column 23, flags identical; changed columns = exactly the _ADC ones. VERBOSE log 0 bad (same token count,
   PlotRounds parses it); ITERDROP and no-ITERDROP 10 PE regressions vs pages_10PE_iter/M4, pages_10PE/primary4: 0 bad in the data
   (iterdrop.txt line-1 comment reworded); rise overlays, decision plots, secondaries plot, ModeDiagram, PlotRounds: same numbers within
   rounding. Protected md5s pass. Captions: text of all 213 new PDFs has no "PE" and no decimal next to "ADC"; spot values = PE x 24.1
   (E51: A 61.120 PE -> 1473 ADC, SIAB rms 4.635 -> 1.860 PE -> 112 -> 45 ADC, noise 1.191 PE -> 29 ADC). Caption fix (Opus): K pages
   "the average of 14 8 ADC" -> "the average of the 14: 8 ADC" (adc_check_textfix/, result files unchanged). Known, not changed:
   plotNsummary's title hard-codes ">= 482 ADC raw, scan of 159 nights" (wrong only for 10 PE inputs; it said 20 PE before).
53. **For step 5 (readers not edited, they will see ADC):** Writeup/MakeWriteupFigures.C (index.txt cols 13-18, 23-25, 27, 28-30; bins on
   col 28 = sum_sources_raw_ADC; summary.txt quadrant rows cols 4-5; table labels "(PE)"); make_writeup.sh's ModeDiagram check compares
   with the Friday-code PE logs -> will say DIFFERENT; write-up captions still say PE. run_pages.sh ($6, $23), make_notconverged.sh,
   run_iterdrop_compare.sh use unchanged columns.

54. **Your rule (2026-11-09 23:1x): no dropping of secondaries.** "The dropping of secondarys should not be implemented that was never
   completed ... remove the dropping secondaries and run again ... keep the pdf so that the error can be calculated." The iterated removal
   (42-44, MP_ITERDROP) is deleted from applytemplatesNsource.C (backup .bak20261109_iterdrop); every source FindSources finds is kept.
   The full MP_ITERDROP=1 run (pages_v3_iter, 22:43-23:07) was in the plan (step 4, as the comparison for step 5's error study "crosstalk-
   only secondary kept as a source"), not a result; my step-4 report showed it next to pages_v3 as if it were one. pages_v3_iter/ and
   pages_10PE_iter/ stay as they are (protected md5s) for the error calculation only. Quick look: errorstudy/peak_error_quicklook.txt. pages_v3/ (ITERDROP off, 0 iterdrop.txt files) and the rerun pages_v4/ (code without ITERDROP) should be identical.

## Results + error study + write-up (plan ~/.claude/plans/shimmying-beaming-squirrel.md, step 5, 2026-11-10 00:xx; you asleep: "keep this going until it finished")
55. **Your two open questions, answered by showing both (no choice made for you):** (1) the 10 % criterion (kept vs dropped corrected
   peaks) is reported for the primaries, for all kept sources, and for kept sources above 482 / 1000 / 2000 ADC (corrected peak of the
   dropping run), plus |difference| / sigma_p (errorstudy/error_summary.txt, tab_error.tex). (2) Figure 2 noise: the measured-profile and
   the Gaussian version are both drawn (Writeup/figures/fig5_rms.png, fig5_rms_gauss.png); their medians differ by <= 0.3 ADC. FOUND:
   sigma_p pools all nights (= sqrt(<sigma_i^2>), step 2), so it is ~25 ADC for every event, while an event's own sigma_i is 13-35 ADC
   (M = 2: 577 events have a quadrant rho after < 20 ADC; their own sigma_i averages 13.5 ADC). So a third version, grey = the event's
   own mean sigma_i of the same pixels (fig5_rms_own.png), and rho after / own noise (fig5_rho_over_noise.png). The note shows the
   profile version as Figure 2 (your plan) with the own-noise version next to it; you choose.
56. **Error-study method (my choices):** errorstudy/dumpNsource.C = applytemplatesNsource.C.bak20261109_iterdrop (343ca95c, the step-4
   code) + a dump of every receiver's corrected trace (+ PAGES 0 writes the result files); run_dump.sh ran it with MP_ITERDROP 0 and 1
   (rerun_v4, rerun_iter); check_dump.sh: every result file and index row identical to pages_v4 / pages_v3_iter. ErrorStudy.C compares
   them by event label (folders differ: the dropping run files by final M). Corrected trace difference over -50..+700 ns after t_ref of
   the KEPT run; Delta rho of the SIAB uses only the pixels without a source in BOTH runs. In the 446 events the dropping run ends at
   M = 1, nothing is applied there (N = 1 rule), so the primary gets no correction at all in that run.
57. **ROOT PDF line artifact:** with SetLineScalePS(0.6) some TH1 step segments came out as thin black lines in ErrorStudy.pdf (the PNG
   of the same canvas was right); the new macros keep the default line scale and the write-up figures are PNGs. applytemplatesNsource.C
   pages use 0.6 with TGraph lines (not seen there; not checked page by page).
58. **Write-up:** Part I = the Friday text, numbers in ADC (Friday PE x 24.1, whole ADC); its Figure 2 is the new one (before / after
   Friday / after 9 Nov, grey noise). Part II (part2.tex) = the 9 Nov method and results, noise, error study, open points. The old
   Writeup/ is kept in Writeup.bak20261110_beforestep5/ (PDF md5 2d9a4be4).
59. **Non-convergence after the shift (reminder of the plan, checked 2026-11-10 00:2x, nothing changed):** the 3 events new in pages_v4
   (E31 M2, E23 M3, E20 M5) re-run VERBOSE (errorstudy/nonconv/summary.txt): all are delta_S cycles - E31/E23 alternate delta_S +1/0 every
   round (K 0.832 <-> 0.682 for E31), E20 a 5-round cycle. The stop rule needs delta_S unchanged and delta_S feeds back into the fit. Fix =
   your choice (fix delta_S after round 1; or keep the cycle round with the lowest chi2). E214 (flat traces): see Writeup Part II open points.
60. **Your choices (2026-11-10, after the step-5 report):** (1) the 10 % criterion (kept vs dropped corrected peaks) applies to the
   PRIMARIES: "dropping secondaries is not being kept so it would have to be primaries". Result: 0 of 1538 primaries differ by more
   than 10 % (max 5.5 %) -> passes (errorstudy/error_summary.txt). The secondaries' numbers stay in the note as information only.
   (2) Figure 2 (fig:rms) grey = each event's OWN noise: "events own noise since the before and after are from that event apples to
   apples". Figure 2 = Writeup/figures/fig5_rms_own.png (MakeStep5Figures.C MODE 2: mean sigma_i of the same pixels, index.txt noise
   columns); tab5_results / tab5_split grey rows now give the own noise (tab5_results: profiles in brackets). The profile version
   (fig5_rms.png) and the Gaussian one stay in Part II as comparison figures. Backups *.bak20261110_profilegrey (Writeup/, DECISIONS.md).
61. **Source boxes on the camera pages show before / after values (your request 2026-11-10: "on the before and after plots the after
   should have the updated primary values after crosstalk correction"):** until now every camera map (before and both after maps) labelled
   the red source boxes with the fitted A, the same number before and after. Now the number = the source's largest signal in samples
   230-250 in ADC, as the colour maps and camera_pe.txt: before map = raw, after maps = after the other sources' crosstalk is removed
   (the corrected trace). SAT stays SAT. Fitted A moved to the header ("Fitted A: ..."). Drawing only: applytemplatesNsource.C d2dde8b929b31f86f61a59c3345da78e
   (backup .bak20261110_srclabels = 79841f8b); 6 examples in examples_srclabels/ (README.txt), result files identical to pages_v4.
   My choice: before = raw (not fitted A), so before -> after is exactly what the correction removed. Note: a source can go UP (E51 P118
   1471 -> 1483, E28 P54 1511 -> 1524 ADC): the others' predicted crosstalk is negative at its peak sample; same numbers as summary.txt
   column 5 and the quadrant page since Friday. pages_v4 NOT redrawn yet (waits for your go).
62. **Write-up made readable (your request 2026-11-10: "make it more human readable this is not meant to be used as input else where
   this is for myself and other to get familar, on the front page put all the changes from yesterday to today - no time stamps just
   overall 1 setence per change and if it warrented a new section then cite it"):** Writeup/MultiSourceCrosstalk.tex rewritten as
   one description of the current method (Part I/II merged, part2.tex removed); front page = 15 one-sentence changes of 9-10 Nov
   with section refs; sources in footnotes; no "your/my" voice (decisions cited by number); request quotes dropped. Same numbers
   (make_writeup.sh --numbers, 0 undefined refs, 0 overfull), 38 pages. Decision 61 (source-box labels) is on the front page and in
   Sec. 6.11; the example figures still show the fitted A. Backups *.bak20261110_readable.


## 0.1-sample time shift (plan ~/.claude/plans/continuring-to-work-in-enumerated-quasar.md Part 1, 2026-11-12)
63. **delta_S and delta_Q on a 0.1-sample grid (your request 2026-11-12: "allow in the timestep correct dS and dQ ... any value between [-1,1]
   inclusive"; resolution your choice: "the resolution of the system is 1 ns then 0.1 for the timing delta is sufficient").** MP_XSHIFT 2:
   21 points -1.0 .. +1.0, Zbar re-predicted from the templates at 10 n - 10 delta ns for each (not the stored prediction shifted, which only
   works for whole samples); lowest chi2/ndf, a tie to the smaller |delta|; stop rule |dK| < 0.001 AND delta_S on the same grid point.
   My choices: no finer refinement around the minimum (the 0.1 grid is the method); sigma_delta from the total chi2's curvature x
   sqrt(max(1, chi2/ndf)) logged (for your "phase noise of the clock or a template problem" question); the whole-sample K / chi2 at -1/0/+1
   stay in the files. MP_XSHIFT 1 reproduces pages_v4 exactly (examples_contshift/README.txt). Default stays 1 until your OK on the examples.
   Examples: 6 of 9 pages_v4 non-converged events converge; the 3 left are the old K-cycle / K-drift types (README.txt).
64. **0.01-sample grid tried (your request 2026-11-12: "just allow the delta search to be to the 0.01 precision"):** MP_XSHIFT_STEP (default 0.1).
   On the 16 examples 0.01 changes delta by <= 0.05 (within sigma_delta) and the SIAB rms after by <= 0.3 ADC in 13/16, but E8 stops converging:
   delta flips between neighbouring 0.01 points (+0.25/+0.26). Choice for you: 0.1 grid, or 0.01 with the stop rule "delta moved <= one grid
   step" (my suggestion if you want 0.01). examples_contshift/README.txt.
65. **Your choice 2026-11-12 after the 0.01 test: the 0.1 grid** ("0.1 - same results within the delta uncertainty, and it converges more
   often. okay just use this"). Default now MP_XSHIFT 2, MP_XSHIFT_STEP 0.1 (code e01bc982245698c93120f457728bd2bb, backup .bak20261112_default1). Check: a run with no
   MP_* set on the 16 examples == examples_contshift/grid (32/32 files). Next: batch primary2-5 -> pages_v5.
66. **pages_v5 non-convergence, your choice 2026-11-12: leave as is.** pages_v5 (0.1 grid default) has 30 events not converged (11/7/8/4)
   vs 9 in pages_v4: 6 old ones converge now, 27 new ones are 2-round cycles (delta one grid step apart, two delta minima fed back
   through the fit, or the old two-value K cycle; logs/batch_v5_report.txt). Offered: stop on a 2-cycle keeping the lower chi2, freeze
   delta after round 1, damping. Chosen: keep the 20-round stop and report them. pages_v5 = THE result of Part 1.


## Sources over several SIABs / quadrants (plan continuring-to-work-in-enumerated-quasar Part 3, ~/crosstalkremoval/multisiab, 2026-11-12)
67. **scanMultiSIAB.C (step 3.1) rules - my choices, shown with the samples:** scanNsource.C read at the 200 ADC cut with its rule b
   ("no pixel outside the primary's SIAB >= 20 PE") removed. Rule b also removed flasher events, so a NEW rule b: a flash lights all
   four quadrants -> flasher = the dimmest quadrant's median signal (pedestal - min 230-250, readable pixels) >= 100 ADC AND >= 4 x the
   event noise (median pedestal rms; noise alone gives about 2 x rms, and 20241025 has noise 45 ADC). Decision plot
   samples_test5c/samples_flasher.pdf p.1: flashes at 290-1500 ADC, the noise band at about 2 x noise, the line in the empty gap
   (0 kept events within 0.7 x of it). First try = the camera median >= 100 ADC: WRONG, it removed real events whose sources sit in
   two quadrants (their crosstalk lights half the camera, median 108-136 ADC; 160 of the 5,015 events above 100 ADC are such events;
   examples p.9-12); code backup scanMultiSIAB.C.bak20261112_v2median.
   Burst rule c, per cut: the brightest pixel or ANY pixel >= the cut on its burst night (scanNsource: the primary's SIAB only).
   Classes per cut from raw pixels >= the cut: set 0 one SIAB, 1 several SIABs in one quadrant, 2 several quadrants with one SIAB
   each, 3 several quadrants with several SIABs in one. Quadrant q = 2 (y/8) + x/8 of CameraBin (= ACCESS.md's 8 x 8 quadrant;
   checkquad.C: every SIAB is a 4 x 4 block inside one). Whole nights read; per night 10 events stored per cut and set 1-3.
68. **Check + finding (scan_test5c, 5 nights):** set 0 at 482 ADC == scanNsource's "passed" (scan_v2) exactly on 20241012, 20241025,
   20250820, 20251014. On 20241022 scanNsource has 41 more: all are flashes by the new rule (every quadrant at 291-335 ADC, whole camera
   lit below 482 ADC, so scanNsource's rule b let them through as one-SIAB events). None is a pages_v5 event: all 3,178 pages_v5 events
   have a camera median <= 95.0 ADC (multisiab/checkv5flash.txt), so pages_v5 is not affected.
69. **Your choices 2026-11-12 on the 3.1 samples:** (1) "for the flasher cut off use the one in the flasher calibration script" -> rule b =
   the calibration script's cut, replacing my quadrant rule of 67 (that rule is now only logged as "flash-like"): camera mean of ExACT
   Pulse::GetAmplitude() over 256 channels >= a cut by night and bias. Two versions exist; used (MS_FLASHVER 2, my pick: newest, has the
   bias split) = the two-bias /data/TrinityLabComputer/TrinityDemonstrator/DataAnalysis/flasher_calibration/CalibrationFactor.cpp
   (2026-11-05; 44 V 960 / from 20250629 800 / from 20251017 835 / from 20251204 650; 41.5 V 350 / from 20250629 200; other bias no cut);
   MS_FLASHVER 1 = the /projects single-cut copy (960; < 20241001 350; >= 20241017 835; >= 20251204 700); both decisions logged per event.
   Bias read after GetEntry (the script reads hv before GetEntry = the previous event's). 5 nights (scan_test5d): removes 4,690
   (= the quadrant rule on 20241012, 20241025; 20251014 none). It keeps flashes: 20241022 runs at 42.0 V (611 of 655 events, no cut
   in the script) -> 117 flash-like events kept (camera mean 311-907 ADC; one 44 V flash at 874 < 960); 20250820: 48 flashes at
   754-794 < 800 kept. They land in set 3 (482 cut: set 3 = 159 vs 104 with the quadrant rule). Shown to you; no change made.
   (2) "i am okay with 200 ADC possiblely picking up noise for now" -> 200 ADC raw kept as planned (72 % of other-SIAB groups at that
   cut are one pixel at 5-10 x own rms).
70. **Flasher rule b, your "too much is being kept from the flasher" (2026-11-12 evening):** the calibration script's cut (69) kept
   3,454 dim 44 V flashes on 20251019 (flash level 196.5 ADC; 44 V cut 835), 1,554 on 20251027, 117 on 20241022 (42 V) and 48 on
   20250820. Flash levels of all 159 scan nights (FlatfieldResiduals medianFlashADC, multisiab/flashlevels.txt): 146 >= 700 ADC,
   4 dim (196.5-321), 9 dark (< 100). On 8 nights (5 test + the dim 20250915, 20251019, 20251027) the camera mean alone cannot
   separate: dim flashes 150-320 ADC, real bright events (sources whose crosstalk lights 1-3 quadrants) up to 360 ADC. Rule now
   (MS_FLASHRULE 3, my choice): flasher = camera mean (the calibration script's variable) >= 500 ADC (every event >= 500 on the 8
   nights is a flash, every real event < 400) OR every quadrant lit = the dimmest quadrant's median >= 100 ADC and >= 3 x the event
   noise (3 not 4: noise-only events reach 2.7 x, the 20251019 dim flashes sat at 3.1-4.0 x). 8 nights: removed 11,924 (8,057 by
   the camera mean, 3,867 more by the quadrants) vs 6,730 by the two-bias script; kept with dimmest quadrant >= 100: 12 (8 the
   20241025 noise band, a few dim-flash-like at 2.8-2.9 x, e.g. 20251027 E528, brightest 334 ADC = only in the 200 ADC set).
   The calibration scripts' cuts stay logged per event (MS_FLASHRULE 2 / 1 selects them). scan_test8_sig4/ = the same with 4 x.
71. **Your OK 2026-11-12 late: "lets start with that I may want to change it again tomorrow but use these cuts"** -> 3.2 full scan with the
   rules of 67/69/70 (flasher MS_FLASHRULE 3, 3 x noise; 200 ADC raw). Storage cap (my choice): MS_CAP=5 per night, per cut and set 1-3
   (as scanNsource MP_CAPN 5 -> about 800 per set, the pages_v5 batch size; storing all 482 events would be ~60k events and ~230 GB of
   pages at 3.4). Every event stays listed in candidates.txt (camera mean, dimmest quadrant, noise, flash_v1/v2), so a new flasher rule
   tomorrow can be counted from the text files; events it newly keeps need a rescan (~1 h). Output multisiab/scan_all/ (Sonnet run).
72. **applyMultiSIAB.C (step 3.3, 2026-11-12 night) - method as the plan (your SIAB-by-SIAB method, the multiprimary fit unchanged inside
   each SIAB); my choices, shown with the examples:** (a) search: the next source SIAB = the largest signal in 230-250 among the quadrant's
   SIABs without a source after the found sources' crosstalk x K_Q (delta_Q) is subtracted, >= the cut; K_Q during the search is measured
   on those SIABs (a not-yet-found SIAB's own signal can raise it), so after the re-fit rounds the search is done AGAIN with the final K_Q
   and a SIAB found then is added and the rounds rerun; (b) K_Q applied only when the quadrant holds >= 2 sources (1 source: x 1 = the
   multiprimary N = 1 rule); (c) K_Q from the pixels of the SIABs without a source; if fewer than 4 (every SIAB holds sources) from the source
   SIABs' non-source pixels with their own SIAB's part removed (flag, 0 of 18 examples); (d) re-fit stop: every SIAB |dK_S| < 0.001, delta_S
   same grid point, |dA| < 0.1 ADC, |dt| < 0.01 ns, and |dK_Q| < 0.001, delta_Q same point, <= 5 rounds; each SIAB's mode-B loop restarts
   from x 1 every round (= the unchanged fit); (e) a source SIAB's traces for its fit = raw + K_Q x the other SIABs' prediction, ped from the
   raw trace, a saturated source's floor samples kept (cleaned samples that fall to <= 1 ADC counted, 0 in the examples); sat / k0 of a
   source from the raw trace (MakeSrc); (f) the logged-only continuous delay scan of multiprimary is left out; only MP_XSHIFT 2.
   fitNsource.h: FitSources / SatEdgeT take the trace as a template type (short raw / double cleaned), same arithmetic (backup
   .bak20261112_shorttrace). Checks: run_regressNsource.sh R1/R2 all 0, files == examples_contshift/regress_fit (multisiab/regress_fit);
   applytemplatesNsource.C with the new header on the 16 examples == pages_v5 (multisiab/regress_v5_multiprimary); applyMultiSIAB.C on
   the same 16 one-SIAB events == pages_v5 (summary.txt non-# lines and camera_pe.txt, 16/16; multisiab/regress_v5).
73. **Findings on the 18 examples (multisiab/examples_482, examples_200; examples_table.txt) - open, your choice:** (1) Cleaning works: a
   lone bright source's K_S (logged, N = 1 -> x 1) moves to 1 once the other SIAB's crosstalk is removed (0.63 -> 1.06, 0.70 -> 0.98,
   0.69 -> 1.03, 0.76 -> 0.97), i.e. the single-source library fits after cleaning. (2) Lone sources BELOW ~900 ADC (11 of 24 single
   unsaturated source SIABs) show little of their predicted crosstalk: K_S -0.51 .. +0.43, and x 1 RAISES the SIAB rms in 6 (e.g.
   20251112 E23 P92 789 ADC: K_S 0.10, rms 14 -> 36 ADC, noise 13); lone sources >= 1000 ADC: K_S 0.73-1.10. Options: apply the measured
   K_S also for N = 1, a minimum amplitude for a source SIAB, or leave as is (the multiprimary N = 1 rule). (3) Cut 200: the bright primary's
   whole SIAB is >= 200 ADC RAW (its crosstalk 250-414 ADC) -> all 16 pixels become sources, no pixel left for K_S (x 1, 7 of 9 events),
   cd_1d fits with crosstalk-only secondaries of A -10..+80 ADC; 20241105 E6 Q3 does not converge in 5 rounds (a 2-cycle: P68 A -8 / +9 ADC,
   t at the scan edge). This is the raw secondary rule (reminder) at 200. (4) The class changes after the subtraction at 200 in 4 of 9
   (raw 1 -> 0: 20241122 E10, 20250902 E5; raw 3 -> 2: 20250201 E0, 20250902 E19 - the other SIABs' >= 200 ADC pixels were crosstalk), 0 of 9 at 482.
74. **Raw-event panel on the camera pages (your request 2026-11-13: "add a 4th panel to the before crosstalk / after on before / after on
   own to include a normal event plot where the primary pixels are not masked out"; asked instead of the OK for the 3.4 batches):**
   camera_before_after gets a 4th panel, drawn FIRST (left; my choice of position): the raw event, every readable pixel INCLUDING the
   sources on one colour scale (0 .. brightest pixel; value = camBA, the camera_pe.txt "before" column = largest signal in samples
   230-250), no source boxes (my choice: a plain event picture), quadrant / SIAB outlines as on the other panels; under it every channel's
   raw trace with the sources ON the y scale. The other three panels are unchanged (sources masked, boxes). Canvas 3000 -> 4000 px wide,
   every panel keeps its size. Drawing only: multiprimary/applytemplatesNsource.C (+ SPLITPNG raw_event.png) and
   multisiab/applyMultiSIAB.C (backups .bak20261113_3panel); result files must stay identical (checked on the multisiab examples:
   examples4p_482 / examples4p_200 vs examples_482 / examples_200). Write-up: make_writeup.sh 3c now draws the example pages with the
   current code (build/code_now, switches 0 = Friday method, same Friday x 24.1 check), so Figs. ex2-ex5 also get decision 61's boxes.
   Checks 2026-11-13: multisiab examples4p_482 / examples4p_200 (new code) vs examples_482 / examples_200: every event's summary.txt,
   camera_pe.txt, rounds.txt, pixels_quadrant.txt (non-# lines) identical (36/36 per cut) + applied_summary/siabs/quadrants identical,
   0 errors/warnings; merged examples4p_<cut>_pages.pdf / _K.pdf same page counts (47/38, 41/24). Write-up full build: example summaries
   (code_now, switches 0) == Friday x 24.1 4/4, mode A/B checks same, R1/R2 0; 0 undefined refs, 0 overfull; 37 pages.
   Pages NOT redrawn: multiprimary pages_v4 / pages_v5 (3 panels) - your call.
   CHANGED 2026-11-13 later (your correction: "rather then before I would like it to be the after crosstalk so the primaries are no longer
   masked ... you can see how the image looks in the scale of the primaries"): the 1st panel is now AFTER the crosstalk removal with the
   sources unmasked - every readable pixel incl. the sources on one colour scale 0 .. brightest pixel after the correction (camA = the
   camera_pe.txt "after" column = largest signal of the corrected trace in samples 230-250; a saturated source keeps its floor samples, so
   its value stays ~ the rail), no boxes; trace row = the corrected traces with the sources on the y scale. Variables renamed hR/topR/rLo/rHi
   -> hAll/topAll/allLo/allHi; SPLITPNG picture after_with_sources.png (was raw_event.png). Backups .bak20261113_rawpanel. Same checks
   passed again: examples4p_482 / examples4p_200 result files == examples_482 / examples_200 (36/36 each, summaries same, 0 errors);
   write-up full build 4/4 == Friday x 24.1, mode A/B same, R1/R2 0, 0 undefined / overfull, 37 pages.
   MOVED 2026-11-13 (your "That forth plot should be on the right most"): the after-with-sources panel is now the RIGHT-most panel
   (pad positions only; order left -> right: before, after on the before scale, after on its own scale, after with the sources).
   Backups .bak20261113_leftpanel. Checks again: examples4p_* == examples_* 36/36 per cut, 3/3 summaries; write-up 4/4, R1/R2 0, 37 p.
75. **Step 3.4 settings (2026-11-13 ~17:4x, your answers; multisiab):** (1) LONE SOURCES (DECISIONS 73 (2)): KEEP K = 1 ("x 1" = the library
   prediction subtracted times 1, the single-source library as built), your "yes keep K=1 for lone sources", after looking at
   multisiab/lone_sources/lone_sources_10.pdf (10 lone sources 240-894 ADC; x 1 raised the SIAB rms in 6 of 10; E23 P92: measured K_S 0.10,
   average rms 9 / 8 / 34 ADC at K = 0 / K_S / 1; its quadrant also gets ringing added, K_Q measured 0.14 but x 1 for one source). No code change.
   (2) batches at BOTH cuts (482 and 200 ADC); the raw secondary rule at 200 (73 (3)) stays open (REMIND). (3) The 3.1 scan cuts and flasher
   rule are kept (scan_all, lists/). (4) The batch runs from this chat via the Sonnet rerun agent: run_batchMultiSIAB.sh (parallel driver,
   tested == examples4p_* exactly), lists/cut{482,200}_set{1,2,3}.txt -> multisiab/pages_482/set<k>, pages_200/set<k>.
   Page wording "x 1" kept (offered "K = 1 (library as built)"; drawing only, can change any time).

## 2026-11-14 - the PI's new method (plan ~/.claude/plans/i-have-updates-on-dreamy-rain.md; work in ~/crosstalkremoval/allsignal)
76. **Step 3.4 complete, old 3.5 dropped (your choice 2026-11-14):** pages_482/ and pages_200/ (3.4, 482 + 200 ADC, sets 1-3) stay read-only
   as the "before 14 Nov" reference; the old 3.5 decision plots are not made. The new decision plots (plan 1.7) compare the new method with
   pages_v5 / pages_482 / pages_200 event by event. DECISIONS 73 (3) (raw secondary rule at 200) and the 20 PE raw-secondary reminder are
   replaced by the PI's amplitude rule (77).
77. **The PI's method (relayed by you 2026-11-14):** no connection rule (primaries by amplitude only). Trigger SIAB: its brightest pixel + pixels
   > 20 % of it and >= 240 ADC raw; every other SIAB: pixels > 240 ADC raw. Every pixel has its own signal (A_i, t_i); K is one joint parameter
   of all pixels of the SIAB; primaries are added one by one (brightest first, each stage starts from the previous K, delta). Last step: K_Q,
   delta_Q per quadrant, refitting the signal amplitudes and times of the pixels of source SIABs. delta_Q window -20..+10 ns (Fig. 6 d piles
   at -10 ns); delta_S stays -10..+10 ns. Signal amplitudes and times go into the ROOT file with the corrected traces.
   Found while planning: delta IS applied on the 0.1 grid since 12 Nov (MP_XSHIFT 2: fit applyMultiSIAB.C:276, correction :383, cleaning
   :307); the write-up's "only logged" (p. 12) is the 9-Nov text - write-up update was never done (plan 1.8 of the old plan).
78. **Trigger SIAB = the hardware trigger cell (your choice 2026-11-14: "you can get the ROIMusic at the same time as reading the traces.
   Choose the ROIMusic method with fall back"):** Event::GetROIMusicID() read in the scan's GetEntry (new scan, allsignal/scanAllSignal.C);
   several cells -> the one holding the brightest pixel; none -> the brightest pixel's SIAB, flag trig_fallback.
79. **20 % of the RAW clipped amplitude (your choice):** pedestal - min 230-250, also when the brightest pixel is saturated (~3700 ADC).
80. **Quadrant step: K_S, delta_S FIXED (your choice):** only amplitudes and times refit (the PI's text); one extra SIAB pass only logs how far
   K_S would move.
81. **Production output = separate apply step (your request 2026-11-14):** the model becomes a callable header (allsignal/CrosstalkRemoval.h);
   new folder DataAnalysis/CorrectedData (scripts/, Output/, README.md, run_script.sh; HTCondor later, not now) applies crosstalk removal
   THEN flasher calibration + gain (per pixel, per event: gain from the merged file's SiPM branch of that entry, flasher factor as event
   cleaning's CEvent::LoadFlasherCalibration; no fixed 24.1) and writes Output/<night>/Merged_fc_cr_<original name minus Merged_>
   (capital M, your choice), + tree CrosstalkFit (per pixel A, t, role ...). Test files only for now (your word: no run over the whole data
   set). Event cleaning gets a note (README + comments), no code change. OPEN: how the PE traces are stored (Events is Int_t) - recommended
   Int_t in 0.001 PE, alternative float PE branch; you choose at plan step 1.5.
   OPEN too (noticed while writing 76-81): DECISIONS 75 (1) keeps K = 1 for a LONE source; the PI's procedure fits K from all pixels even
   with one primary. Plan: the new model fits it (the PI's text), switch AS_LONEK1=1 = the old x 1; you choose at 1.5 with the dev-set numbers.
82. **Trigger SIAB fallback rule + new scan (2026-11-14 night, Opus; R1/R2 in allsignal/R1_roicheck.txt):** ROIMusicID is filled in every Test entry
   (2 values, always the same cell); the HLED tree holds 36 zeros (no record). Cell -> SIAB via ExACT's own IUtilities::GetMUSICPosition (no copied
   table): SIAB = MUSIC position / 2. MY CHOICE (extends DECISIONS 78's "none -> fallback"): a record = 1-2 values in 0..31; trig_fallback
   1 = no record, 2 = the cell's SIAB (cell MUSIC + its mate) has no readable pixel >= AS_PRIMADC (240 ADC raw) -> the brightest pixel's SIAB.
   Why 2: on 20241012 13.2 % of the events passing a-f record a cell without signal (cell 24 = P40-47 hot spot in 532 of 1293; cell MUSIC best
   median 119 ADC); on normal nights the cell SIAB == brightest SIAB in ~99 %. OPEN for you at 1.5 (the model gets it as a switch; the scan
   stores the raw roimusic vector, so no rescan): borderline events where only the mate MUSIC reaches 240 ADC or the cell MUSIC stays below
   the ~460 ADC hardware threshold (20241012: 26 / 54 of 8476) - SIAB rule (now) vs cell-MUSIC rule vs a higher threshold.
   Scan allsignal/scanAllSignal.C: old rules a-f, old classes 482/200 and storing (MS_CAP 5 = scan_all) unchanged + new classes at the PI rule
   (AS_CAP 5 per night per new set 0-3, bit 1 << (12 + set)) + forced lists/forced_old.txt (pages_v5 3178 + multisiab 4220 distinct = 7097, bit
   65536). R2 1 night == scan_all (counts, candidates cols 1-29, 33/33 events raw-identical). Full scan R3 started 21:37:21 detached.
83. **Model detail, my choice (2026-11-14 late, step 1.1):** a non-primary's own-pulse time grid (+-10 ns around 10 k0, k0 = largest y - K Z in
   230-250) is centred ONCE per stage of the SIAB fit and once at the start of the quadrant step, then kept for that stage's rounds. Found in the
   first test (20241012 E0): re-centring it every round let noise-only pixels (P1, P7) jump between two peaks 120 ns apart, so Q3 never
   converged (5 rounds); with the fix it converges in 4. Code CrosstalkRemoval.h (k0Fix), comment in MakeRecv.
84. **Seen in the first test, for the user at 1.5 (no change made):** (1) lone sources (one primary 470-770 ADC, 20241012 hot-spot night): the fitted
   K_S spreads 0.19..1.94 and delta_S / delta_Q often end at the grid edge -> evidence for AS_LONEK1 (DECISIONS 75 / 81 OPEN). (2) 20241012 E0: S0
   (one primary 286 ADC) in the trigger SIAB S4's quadrant (6 primaries up to 1918 ADC): K_S 1.66 from the raw traces, the logged pass after the
   quadrant step says 0.21 -> on raw traces a weak SIAB's K_S absorbs the bright SIAB's quadrant crosstalk, and DECISIONS 80 keeps K_S fixed in the
   quadrant step. Options for the user: as now (fixed, logged), fit the later SIABs on traces cleaned of the earlier SIABs' quadrant crosstalk
   (as multisiab's search did), or let K_S refit in the quadrant rounds.
85. **Pages of applyAllSignal.C (2026-11-15, step 1.2, my choices, drawing only; allsignal/AllSignalPages.h):** camera / quadrant / fit pages =
   multisiab's (applyMultiSIAB.C:466-580) with the model's roles ("primaries" instead of "sources"; orange on the quadrant page = a primary below
   AS_PRIMADC once the other primaries' crosstalk is removed). NEW K pages per SIAB and quadrant: ksum_S / kquad_Q = (a) chi2/ndf vs delay, (b) K vs
   delay, (c) K after every round (stages coloured), (d) map of the own signals A_i (diverging colours, primaries grey); krecv_S / krecv_Q = every
   receiver in camera layout: data vs A_i P_i + K Z_i, components, residual with the pixel's own noise band (feedback: same-event noise). Data on the
   S page = y minus the other SIABs' crosstalk as subtracted, on the Q page = y minus the own SIAB's part (K_S fixed), so both pages' residual =
   y - A_i P_i - all crosstalk subtracted (= the corrected signal minus its own pulse). The fit page's data = y minus the other SIABs' crosstalk as
   subtracted (the fit's own cleaned traces are internal to the model). Speed: the receivers pages' data are ROOT marker 7 (dot) - filled circles
   (marker 20) made one 64-panel page take 38 s of PNG rendering (0.3 s with dots). Merged PDFs per kind (run_applyAllSignal.sh, events in
   sort -V = time order): <name>_camera/_quadrant/_fit/_K (ksum + krecv_S)/_Kquad (kquad + krecv_Q).pdf + index.txt.
86. **R5 dev set seen, for the user at 1.5 (2026-11-15 00:0x, no change made; allsignal/devset/devset_table.txt):** 43/43 events, 0 errors.
   (1) Where the old K was measured (pages_v5 method, N >= 2), the new K_S agrees mostly within ~10 % (e.g. 1.179 vs 1.177, 0.658 vs 0.656,
   0.909 vs 0.915; outlier 20241023 E67 0.643 vs 1.023, a trigger-fallback-2 event); single-SIAB quadrants' K_Q too; multi-SIAB quadrants' K_Q
   come out LOWER than old (0.61 vs 0.85, 0.95 vs 1.64, 0.62 vs 1.17): the quadrant pixels' own A_i now take their real light. The 3 delta
   flip-flop events converge. (2) Lone primaries (N = 1) outside the trigger SIAB: K_S -1.7..3.9, many at the delay-grid end -> AS_LONEK1 / DECISIONS
   84 (1)-(2). (3) 13 of 86 cosmic SIABs have ALL 16 pixels as primaries (the bright pixel's crosstalk lifts its mates over 240 ADC): K_S then
   comes only from primaries with their own pulse removed - values plausible (0.43-1.19, close to old where both exist) but 75-158 rounds.
   (4) Not converged: SIABs 4/86 cosmic; quadrant step 10/48 cosmic, all with 3-4 source SIABs, still creeping at the 5-round cap (|dK| 0.002-
   0.007 per round, no cycles) -> AS_MAXQROUNDS 10-20 would likely settle them. (5) Flashes (10): every pixel a primary (81-256), K_S median
   -0.10 (to 536), K_Q 0.07, 23/138 SIABs not converged, 73-421 s per event -> the PI method is not meant for flashes; how to treat HLED in
   CorrectedData is a choice. (6) Model time per cosmic event median 15 s (max 62 s), flash 211 s; pages ~3 s. R7 at 16 workers: ~8,800 cosmic
   ~2.5 h, 584 flashes ~2.2 h. (7) trig_fallback 2 in 5/43.
87. **Your answers at 1.5 (2026-11-15):** (1) lone primaries K = 1 (AS_LONEK1 1 -> make it the model default). (2) trigger fallback as is
   (AS_TRIGRULE 0). (3) DECISIONS 84 (2): "the crosstalk should already be applied from the primary SIAB, then fit off those" = a later SIAB is
   fitted on traces CLEANED of the earlier SIABs' (trigger SIAB first) predicted crosstalk, not on raw traces -> model change in CrosstalkRemoval.h
   (detail to settle in code: which K_Q / delta_Q the cleaning uses before the quadrant step has measured them). (4) all-16-primary SIABs kept
   as they are. (5) AS_MAXQROUNDS: you asked what it is - explained, answer pending. (6) flashes: PROCESS them in the batch (lists/hled.txt) to
   see the result. (7) PE storage in CorrectedData: ask later.
88. **Model change after 87 (1) + (3) (2026-11-15 ~00:3x, Opus; allsignal/CrosstalkRemoval.h, backup .bak20261115_preclean; my choices marked):**
   (1) Settings loneK1 default 1 (AS_LONEK1 0 = K fitted, the R5 behaviour). (2) NEW switch AS_SEQCLEAN (default 1; 0 = every SIAB on the raw
   traces = R5 devset/). The new path now runs QUADRANT BY QUADRANT (crosstalk crosses SIABs only inside a quadrant: RebuildQ/AddTerms only
   take the quadrant's SIABs), its SIABs in the existing order (trigger SIAB first, then by brightest primary). The 1st SIAB is fitted on the
   raw traces; the j-th (j >= 2) on its traces cleaned of SIABs 1..j-1's quadrant crosstalk (CleanTrace, the same arithmetic as the quadrant
   step's source refit; a saturated primary's floor samples kept). (3) MY CHOICE - which K_Q / delta_Q the cleaning uses: a PROVISIONAL
   per-quadrant joint fit after each SIAB is added (QuadProvisional = the quadrant step's QuadJoint, one pass, no source refit): sources =
   the SIABs fitted so far, receivers = the quadrant's other pixels EXCEPT the SIABs still waiting for their fit (their own-SIAB crosstalk is
   not known yet and would bias K_Q). Fewer than 4 receivers, or one source in and AS_LONEK1 1: K_Q 1, delta_Q 0 (the library as built).
   Why not K_Q 1 always: R5 measured multi-SIAB quadrants' K_Q 0.61-0.95 (DECISIONS 86 (1)), so x 1 would over-clean by up to ~40 %. (4) The
   final quadrant step is unchanged (K_S, delta_S fixed, DECISIONS 80) but starts from the last provisional K_Q, delta_Q (only the start of
   the own-pulse time grids and the first round change). (5) Unchanged on purpose: primaries are still chosen on the RAW traces (DECISIONS 77
   "> 240 ADC raw"); the trigger SIAB / the 1st SIAB of a quadrant is not refit after the later ones are known (the quadrant step refits its
   sources' A, t, and logs K_S after the step). (6) Logged: Q.hist "Q<q> provisional K_Q ... -> cleans S<s>", S.hist "S<s> fitted on traces
   cleaned of ... x K_Q ...", both in rounds.txt (wording keeps the pages' round parser away); the driver applyAllSignal.C and its tables are
   unchanged. AS_SIGNALS 0 (old path) untouched.
89. **R5b seen, for you (2026-11-15 ~01:0x, no change made; allsignal/devset_v2/devset_table.txt, checks in SOURCE.md):** R4 16/16 == regress_v5;
   AS_SEQCLEAN 0 AS_LONEK1 0 == devset/ 6/6 (the per-quadrant order alone changes nothing). R5b devset_v2: 43/43, 0 errors, 20 min, 497M.
   (1) Provisional K_Q (DECISIONS 88 (3)) lands close to the final K_Q (20241219 E30 0.85, 0.69 -> 0.64; 20251031 E4 Q3 0.62, 0.61 -> 0.60;
   20241025 E17 0.89, 0.91 -> 0.96). Cosmic K_Q median 0.954 (0.415..1.117; R5 0.678, -0.80..1.27), quadrants not converged 4/48 (R5 10/48).
   (2) Residual rms / own noise, cosmic (33 events): SIAB mates mean / median (SIABs > 1.3 of 74): R5 1.310 / 1.191 (27); lone K = 1 alone
   (dev/seqclean/cosmic_lone1_noseq, AS_SEQCLEAN 0) 1.448 / 1.239 (34); R5b 1.478 / 1.224 (32). Quadrant pixels (SIABs without primaries, of
   43): 1.146 / 1.129 (5) -> 1.206 / 1.132 (9) -> 1.203 / 1.126 (9). So the rise is mostly lone K = 1 (as DECISIONS 75 saw on 10 lone sources);
   the cleaning alone, paired per SIAB: 9 better, 61 same (+-0.05), 4 worse; worst 20241219 E30 S0 1.47 -> 4.86, S4 1.73 -> 2.28; best
   20250727 E13 S4 1.58 -> 1.07. (3) Why E30: its Q3 has 4 SIABs with primaries, so the provisional fit after the 1st (S1: P29 saturated, P28
   3450 ADC) has 0 receivers -> K_Q 1 (over-cleans ~1/0.64); and the later SIABs' "primaries" are mostly S1's quadrant crosstalk (S0/S4/S5
   pixels 248-293 ADC raw, fitted own signal 33-149 ADC). Over the 20 cosmic events with later SIABs: 136 of 147 later-SIAB primaries are
   below 240 ADC once the other primaries' crosstalk is removed (summary.txt ADC_after_others_crosstalk, own-SIAB part included), 27 of 38
   later SIABs would keep none. Such weak SIABs' own crosstalk is tiny, so K_S is ill-determined, either sign (E30 S0 -5.59, E4 S13 -2.92,
   E214 S6 9.85). (4) Flashes: mode-B runaway in all-primary SIABs (K grows each round, primaries' A -> 0, K x A finite; traces stay finite):
   20251120 E22 S1 K 5.3e9, 20250915 E112 S9 3.0e5 (R5 had 20250726 E102 S5 536, now 3.67). HLED K_S median 0.62 (R5 -0.10); not converged
   SIABs 30/138 (23), quadrants 27/37 (13).
   OPTIONS for you: (a) MY RECOMMENDATION: a later SIAB's primaries chosen on ITS CLEANED traces (> 240 ADC after the earlier SIABs' quadrant
   crosstalk is removed at the provisional K_Q) - changes "raw" in DECISIONS 77 for non-first SIABs; such SIABs would mostly become
   crosstalk-only receivers in the quadrant step; the provisional fit then uses the not-yet-fitted SIABs' pixels as receivers too (so the
   0-receiver K_Q 1 case goes away). (b) primaries stay raw; when the provisional K_Q has < 4 receivers fit that SIAB on the raw traces (R5)
   instead of K_Q 1 (fixes E30 S0 only). (c) as now. Flash runaway: a cap on K is a separate choice (flashes are "to see", DECISIONS 87 (6)).
90. **Lone primaries: K FITTED again (your request 2026-11-15 ~12:3x: "allow single primary (lone) to have K change and fit. In the real
   system the lone primary can be different then the template so I think this would be consistent with the multiprimary case"):**
   replaces DECISIONS 75 (1) and 87 (1). allsignal/CrosstalkRemoval.h Settings loneK1 default 0 (backup .bak20261115_lonek1; AS_LONEK1 1 =
   the old K 1, delta 0, R5b). The one switch covers both places (my reading of "consistent with the multiprimary case"): a SIAB with one
   primary fits K_S, delta_S, and a quadrant whose only primary is that one fits K_Q, delta_Q (provisional and final quadrant step) - exactly
   as for >= 2. Unchanged: fewer than 4 receivers -> K 1, delta 0 (flag). Checks: R4 dev/lonek1/R4 == regress_v5 16/16; AS_LONEK1 1
   dev/lonek1/noop6_lone1 == devset_v2 6/6. R5c = allsignal/devset_v3 (lone fitted + AS_SEQCLEAN 1, the 4th corner of devset / devset_v2 /
   dev/seqclean/cosmic_lone1_noseq). Previews dev/lonek1/preview4 (20251031 E4, 20241221 E5, 20250526 E3, 20251112 E23).
   Seen before the run (R5 devset = fitted, no cleaning, vs R5b K 1; 41 lone SIABs, dev/lonek1/lone_devset*.txt): bright lone trigger
   primaries (> 2000 ADC) fit K_S 0.42-1.07 and the SIAB rms/noise drops (20250526 E3 S14 8.59 -> 2.56, 20251112 E23 S6 2.34 -> 1.41,
   20241221 E5 S15 1.62 -> 1.16); mid ones (600-900 ADC) often NEGATIVE K_S (-0.5..-1.7), weak ones (< 300 ADC) +2.5..+3.9 (ill-determined).
   Previews dev/lonek1/preview4 (4/4, 0 errors, 1 min; vs devset_v2 = same cleaning, K 1): bright / mid lone primaries IMPROVE - 20251112
   E23 S6 (3302 ADC, trigger) K_S 1.046, rms/noise 2.34 -> 1.41, S5 (789) K_S 0.126, 2.79 -> 1.03, Q2/Q3 1.64/1.60 -> 1.19/1.23 (pages clean);
   20250526 E3 S14 (3761 ADC SAT, trigger) K_S 0.417 2.56 vs 8.59, Q0 2.51 -> 1.15, BUT delta_S at the -10 ns grid end, chi2/ndf 7.6, mates'
   own A_i -191..-25 ADC (template mismatch of a saturated primary absorbed); 20241221 E5 S15 1.62 -> 1.23, S14 (601) K_S 0.151 2.22 -> 1.64.
   FAILURE 20251031 E4 Q3: the provisional K_Q after S4 (16 primaries) has 0 receivers -> K_Q 1 cleans S0; S0/S1 "lone primaries" (279/254
   ADC raw, mostly S4's crosstalk) fit K_S 23.5 +- 0.7 / -7.3 +- 0.3 -> rms/noise 1.44 -> 13.9, 1.07 -> 6.25; knock-on S5 (2 prim.) K_S -172
   not converged, Q3 K_Q 0.60 -> 0.10. = DECISIONS 89 (3) amplified by a free K; option (a) (later SIABs' primaries on the cleaned traces)
   removes these "primaries". Pages sent to the user: E23, E3 camera + ksum_S14, E4 camera.
91. **Your answer to DECISIONS 89 (2026-11-15 ~13h): option (a) NOT taken** - "for now we are leaving the fake primaries they are being handled
   by the corrections": primaries stay chosen on the RAW traces in every SIAB (DECISIONS 77). Your description of the intended order: "the
   crosstalk in other SIAB primaries should be after the first SIAB in the quadrant is corrected including the quadrant crosstalk ... after
   the first it's just SIAB correction for all, then quadrant refit altogether". Differences to the code (DECISIONS 88) explained to you:
   (1) the code cleans the j-th SIAB of ALL earlier SIABs' quadrant crosstalk (provisional K_Q refit after each), not only the 1st's;
   (2) the provisional K_Q is measured only on pixels of SIABs WITHOUT primaries ("receivers"; SIABs still waiting left out) -> devset_v2:
   after the 1st SIAB 37 of 57 provisional fits had 0 receivers (every SIAB of the quadrant has a primary) -> K_Q fixed 1 (E4 Q3, E30 Q3).
   Proposed: your order exactly + the 1st SIAB's K_Q measured on ALL the quadrant's other pixels (each with its own A_i, t_i). WAITING.
   R5c DONE (90 continued; allsignal/devset_v3, 43/43, 0 errors, 20 min, 497M, table devset_v3/devset_table.txt; per-SIAB files
   dev/lonek1/S_*.txt, Q_*.txt): 33 cosmic events, rms/noise of the 74 SIABs with primaries mean / median / > 1.3: R5 1.310/1.199/27,
   lone1-noseq 1.448/1.252/34, R5b 1.478/1.224/32, R5c 1.599/1.163/26 (without 20251031 E4: R5c 1.288 vs R5b 1.476); quadrant no-primary
   SIABs (43) 1.146/1.129/5 -> 1.206/1.132/9 -> 1.203/1.126/9 -> 1.128/1.100/5; K_Q median 0.733, quadrants not converged 3/48 (R5b 4),
   SIABs not converged 8 (R5b 7). Paired vs R5b: 19 better / 48 same (+-0.05) / 7 worse; worse = 20251031 E4 S0/S1/S5 (+12.5/+5.2/+4.2) and
   20241022 E4 S7 (lone, 1116 ADC, 1.50 -> 2.29); best 20250526 E3 S14 8.59 -> 2.56. Lone K_S range -7.34..23.5 (33 of 35 in -0.93..1.22).
   20241219 E30 S0/S4/S5 unchanged (4.86/2.28/1.57: not lone - the 0-receiver K_Q 1 cleaning, DECISIONS 91 proposal), S6 2.16 -> 1.46.
   Flash runaway unchanged (20251120 E22 S1 K 5.3e9).
92. **Your OK on R5c (2026-11-15 ~13h): "the current code now is good, don't need to change; leave the 0 receivers for now, put a note to ask
   about it later".** THE model = allsignal/CrosstalkRemoval.h 1201fe87 (lone K fitted, AS_SEQCLEAN 1 as DECISIONS 88), result = devset_v3.
   The DECISIONS 91 proposal is NOT done. REMIND (ask later): the provisional K_Q after a quadrant's 1st SIAB has 0 receivers when every SIAB
   of the quadrant has a primary (37 of 57 in devset_v2) -> K_Q fixed 1 for the cleaning -> 20251031 E4 Q3 (S0/S1 K_S 23.5/-7.3), 20241219
   E30 Q3 (S0 4.86). Kept as they are, by the same word (current code unchanged): AS_MAXQROUNDS 5 (3/48 cosmic quadrants not converged in
   R5c), no K cap for flashes. PE storage (CorrectedData) still to ask later.
93. **Batch cut (your words 2026-11-15 14:3x-16:5x): "cut the batches ... every 4th event now and keep what is done"; HLED "keep 95, stop HLED".**
   R7 full cosmic run stopped 14:40 -> pages_cosmic keeps 2124 finished events (all events of nights 20241012..~20250418); the rest of the
   cosmic sample = every 4th event (lists/cosmic.txt in time order, NR % 4 == 1, + dev-set cosmic, minus the done) -> pages_cosmic_every4 (1692).
   Cosmic sample 3816; the uniform every-4th subset (2192, all 159 nights) is the one for global distributions. HLED (~1000 s/event) stopped
   16:51 -> pages_hled keeps 97 (28 nights 20241012..20250128). Lost table rows (written at a chunk's end) -> table-only reruns (PAGES 0) that
   must equal the kept runs (cmp.sh) before their tables are copied in (logs/run_R7c.sh). No merged PDFs for the cosmic sets (BATCH_MERGE 0).
94. **CorrectedData trace storage (your answer 2026-11-15 ~17h): "keep it as the integers"** = the recommendation of plan step 4: the Events
   traces stay Int_t, in units of 0.001 PE (pedestal-subtracted, signal positive; same 4 bytes per sample, so the file size stays; rounding
   0.0005 PE); units + convention written in the TNamed `Corrections`; the original Merged_ files keep the raw ADC. No extra float PE branch.
95. **R8 decision plots seen, for you (2026-11-15 ~20:3x, Opus; NO change made, no choice taken; allsignal/decisionplots/AllSignalDecisionPlots.pdf
   12 p., numbers decision_numbers.txt, README.txt).** Uniform every-4th subset 2192 events (classes 0/1/2/3 = 701/659/298/534; trigger fallback 2: 87).
   (1) Residual rms / own noise is close to noise in every class: SIABs 1.10-1.22, quadrants 1.09-1.11 (medians); quadrants > 1.3: 5-11 %.
   Same events, old vs new (all cosmic): vs multisiab 482 the SIABs improve (1.43 -> 1.17; better/same/worse 1409/303/211), vs multisiab 200
   (1.22 -> 1.10), quadrants slightly better everywhere; vs pages_v5 (one SIAB, brightest) SIABs a little WORSE (1.19 -> 1.22; 171/585/523), the
   pixel sets differ (PI rule: more primaries). K new vs old on the same SIAB/quadrant: median new/old K_S 1.006 (v5), 0.96 (482), 1.03 (200);
   K_Q 0.994 / 0.905 / 0.977.
   (2) NEW FINDING - K depends on the primaries' brightness (page 6): trigger SIABs K_S ~0.55 for a brightest primary of 500-1000 ADC, ~0.9 above
   1000 ADC; the OTHER SIABs ~0.18 at 500-1000 ADC, ~0.9 above 1000; K_Q ~0.25-0.38 for a quadrant brightest < 1000 ADC, 0.78-1.04 above. Fit
   errors there are 0.02-0.06, so the low K are measured, not noise. Library: below 1500 ADC (mates_low) and for the quadrant case at any
   amplitude the prediction is linear in A (library/ACCESS.md cases 0/2). Reading (mine, not checked): the trigger-SIAB part = the linear
   template over-predicts weak primaries (~x 1.8); the other-SIAB part adds the "primaries that are mostly crosstalk" of DECISIONS 89 (3).
   (3) delta_S at the -10/+10 ns grid end in 31 % of SIABs - 48-62 % when the brightest primary is < 1000 ADC, 2-5 % above; delta_Q at the
   grid end 9 % of quadrants (22 % of 1-primary quadrants, <= 6 % otherwise). Not converged: SIABs 5.4 %, quadrants 12.8 % (uniform).
   (4) Own signals A_i of non-primaries: median 0.5-1.5 sigma_i, |A| < 3 sigma for 70-81 %, A < -3 sigma 4-7.5 % (over-subtracted pixels);
   the rest is real light around the primaries (page 8, A_i vs raw follows A = raw for many quadrant pixels).
   (5) By night (page 10): K_S (trigger) and K_Q stable over 2024-10..2025-11; SIAB rms/noise spreads more after ~2025-07; not-converged events
   0-43 % per night; trigger fallback 2 up to 63 % on one night (2025-03).
   (6) REMINDER DECISIONS 92 (page 11): 786 of 4684 provisional cleanings used K_Q fixed 1 (0 receivers after the quadrant's 1st SIAB, always
   that one step). Those SIABs: rms/noise median 1.24 (fitted-K_Q cleaning 1.11, 1st SIABs 1.16), > 2 for 5.6 % (2.5 %, 5.4 %); their quadrants'
   final K_Q median 0.625 (others 0.826) = cleaning at 1 over-cleans ~1.6 x. Worst: 20251031 E4 S0 13.9, 20250916 E13 S4 9.4 (K_S 23.5 / 23.7).
   (7) HLED (97): rms after ~ before (rms/noise ~2.1), K_S median 0.45, K_Q 0.30, not converged 405/1335 SIABs and 290/370 quadrants.
   Possible choices for you (none taken): a brightness rule for K (e.g. K_S, K_Q, delta fitted only above ~1000 ADC, else fixed values), a
   library check of crosstalk linearity below 1000 ADC, the 0-receiver K_Q (DECISIONS 91 proposal), flashes left out of the PI method.
   Your word after the R8 pages (2026-11-15 ~20:4x): "continue and give me the hand off" -> step 4 CorrectedData next with the model as is
   (1201fe87); the choices above are NOT answered yet - raise them again with the step-4 test results.
96. **Step 4 CorrectedData built and tested (2026-11-15 ~17h-23h, Opus; plan step 4; choices below are MINE, for your OK - none is a physics
   change, the model is 1201fe87 as approved).** Tool `DataAnalysis/CorrectedData/` (README.md; md5s SOURCE.md 2026-11-15 ~23:1x).
   Choices: (a) test night 20241023 (`..._04:32:12.658_0000`, holds dev-set E227) INSTEAD of 20241012: the 20241012 flasher factor file is not
   readable for this account (owner lsheram6, group gtguest, mode 770; also 20241022, 20250903). (b) 2024-2025 flasher files hold one histogram
   named `CamFlasher`, not `CamFlasher44`: ApplyCorrections takes CamFlasher44, else CamFlasher, and writes the name into `Corrections`
   (ExACT's CEvent crashes on those files, so the CEvent CHECK is skipped there). (c) a night is REFUSED (exit 2) if its flasher file is missing,
   unreadable, has neither histogram or no finite factor > 0 (June 2026 all-NaN nights). (d) a pixel whose factor or gain is NaN / <= 0 =
   all samples 0 + `CrosstalkFit.calibrated` 0 (none in R9a). (e) pedestal of the stored trace = mean of samples 0-99 of the CORRECTED trace
   (= Pulse::CalcPedestal(100), event cleaning's data pedestal). (f) the model copy lives in `CorrectedData/scripts/crosstalk/`, not in the
   crosstalkSuppresion git checkout (its fitNsource.h is the older ffc047ba; GitHub only on your OK). (g) EVERY tree with Events goes through the
   model, flashes included, as the plan says. (h) entries in parallel (CD_THREADS) with the template library preloaded (653 MB, 3 s; the lazy
   loader is not thread-safe); 20 threads == 1 thread bit for bit. (i) CD_MAXENTRIES = first N entries per tree, tests only, never into Output/.
   R9a (20260603 `..._06:03:56.762_0000`, 97 HLED + 27 Test): ALL PASS - stored PE at event cleaning's peak bin == CEvent::SetAmplitudeValuesTimeBin
   on the corrected ADC (30845 pixel-entries, max 0.0005 PE = rounding); untouched pixels == raw x calibration (2.76 M samples, 0 differ); all
   other branches byte-identical. COST: Test 27 cosmic 180 CPU-s (6.7 s each); HLED 97 flashes 124314 CPU-s = 34.5 CPU-h (largest 1793 s),
   1.85 h wall on 20 threads; HLED 416/1536 SIABs and 345/384 quadrants not converged, trigger fallback 1 on all 97 (no trigger record).
   = 99.9 % of the CPU goes to flashes, where DECISIONS 95 (7) found rms after ~ before. Question for you (95 (7)): flashes out of the model
   (e.g. HLED + flash-like Test entries only calibrated, `CrosstalkFit.ok` 0)? R9b (20241023, 383 Test incl. ~72 flashes + 97 HLED) running.
97. **Write-up + flowchart (2026-11-16, Opus; plan steps 2 + 3; choices below are MINE, for your OK):** (a) a NEW note
   `allsignal/Writeup/CrosstalkRemoval.tex` (21 p.) for the method used since 14 Nov, instead of rewriting
   `multiprimary/Writeup/MultiSourceCrosstalk.tex` (plan said: that file): the current method is one story (feedback 2026-11-10), the
   13 Nov note stays unchanged as the record of the earlier methods and is cited [2]; its "only logged" delay sentence is corrected in
   the new note (Sec. 3). (b) Flowchart `allsignal/Writeup/Flowchart_tikz.tex` -> `Flowchart.pdf/png`, also Fig. 1 of the note; its
   typewriter lines are the programs' print FORMATS with <..> placeholders, not a real event's values. (c) Every number from
   `make_numbers.sh` (run log settings, code greps, R7/R8/R9 records); per-event values of the two examples (E10, E5) quoted with a
   footnote. (d) Examples: 20241122_021734_0000_E10 (1 SIAB, 4 primaries) and 20241221_020803_0000_E5 (2 SIABs in Q0, weak S14).
   (e) `CostSplit.C` -> `Writeup/build/cost_split.txt`: on 20241023 no entry has 65-191 primaries; >= 192 = 98.7 % (Test) / 99.1 %
   (HLED) of the CPU. The HTCondor questions (flashes, K vs brightness, 0-receiver K_Q, DECISIONS 96 OK) stay deferred (your word
   2026-11-16) - the note lists them as open (Sec. 11) without a choice.
98. **CorrectedData output format CHANGED (your words 2026-11-16 ~12:4x): "There is to much in the output file. We do not need to save the
   crosstalk fit parameters in the .root file ... create a separate .txt file or .log file with that info instead; there should just be the
   4 branches if there are two tests that is fine"; "the traces are inverted they need to be the same as the original file so that
   pedestal is like 3800 and then signal causes a drop towards 0".** Asked: calibrated PE cannot sit at ~3800 -> your choice
   "Crosstalk-removed ADC" (over flasher-flattened ADC). REPLACES DECISIONS 94 (0.001 PE) and the calibration step of plan step 4.
   Now: `Merged_cr_<...>.root` = the input's trees/branches only (Test, HLED, BiFocal, Forced; Test;2 backup cycle from autosave),
   traces = lround(crosstalk-corrected raw ADC), raw polarity, NOT calibrated (event cleaning applies f and g itself, runs unchanged);
   untouched pixels == raw exactly. Fit results + provenance -> `Output/<night>/CrosstalkFit/Merged_cr_<...>.txt` (EVENT / SIAB / QUAD /
   PIXEL rows, `# cols` header). My choices (for your OK): (a) PIXEL rows only for pixels in the fit (role 0-2); (b) peaks before/after
   in ADC (were PE), A_PE / calibrated / n_uncalibrated dropped (follow from the columns), flasher_factor + gain kept per PIXEL row for
   PE plots; (c) a night without a usable flasher file is no longer refused (WARNING, factor nan); (d) old code in
   CorrectedData/scripts/backup_20261116_PEformat/, old outputs Merged_fc_cr_ left in Output/<night>/ (delete on your word);
   (e) new tool plot_event.sh / PlotEventTraces.C (one entry before / after). Reruns R10a/R10b (allsignal/logs/run_R10.sh).
   97 addendum (2026-11-16 ~13:1x, your word "for the flow chart do not include adding to the new output file"): the flowchart ends at the
   corrected traces (step 5); the output box AND the calibration box are gone (calibration is no longer in CorrectedData since the
   format change of 2026-11-16 made in another session: raw ADC, Merged_cr_, fit to a text file). The note's CorrectedData section now
   starts with the two formats and describes the tests in the first one (the format they were made in).
   2026-11-16 ~13:5x your word "yeah just do the Test for now" (asked: is HLED rerun too): new switch CD_TREES (comma list; default every
   tree with Events); test reruns R11 with CD_TREES=Test - HLED / BiFocal / Forced copied unchanged (raw traces, no text rows).
99. **Injection test of the primary signal (2026-11-17, your plan ~/.claude/plans/okay-create-a-plan-soft-reef.md; folder allsignal/injection/, README.txt):**
   your choices: (a) reconstructed = xtalk::FitPrimary (own-pulse template) of the injected pixel's CORRECTED trace, companion pages before the correction
   and on the difference host-corrected - injected-corrected; (b) the injected pulse also injects its library crosstalk at K = 1 (mates by A at 1500 ADC,
   quadrant linear); (c) "a variety of examples but keep the plots separate": classes M (SIAB mate), Q (quadrant pixel), U (untouched quadrant), P (on top of
   a primary), one PDF per class, one plot per page; (d) t_true = brightest pixel's time + dt, dt uniform 0..+30 ns ("0-30 ns range of the peak pixel").
   MINE (for your OK): A_true log-uniform 50-3000 ADC; templates 0 for u < -300 ns (the R11b edge artefact not injected); redraw if a pixel would newly
   saturate; P class headline = the difference fit (its corrected trace holds the host primary); hosts = 1000 of the 1739 every-4th cosmic events with
   1-16 primaries (seed 20261117); model CrosstalkRemoval.h 1201fe87 unchanged (runner refuses another md5). ADDED (mine, after the demo showed a K_S flip
   1.33 -> -0.51 from a 124 ADC pulse on a weak primary): collateral columns + pages 11/12 = rms(y1 - y0) / rms(injected crosstalk) in p's mates / quadrant
   pixels (the "only crosstalk removed" half). Checks on the demo hosts: V1 inject arithmetic ok (7/7), V2 r0 == stored R7 pixels.txt (2 hosts, 256 rows),
   V3 A = 0 -> 0 corrected samples change.
   99 addendum (2026-11-17, your word "the samples for each category of M,Q,U,P should be across the whole dynamic range"): amplitude LADDER per
   host and class, INJ_NAMP 10 injections, slot j = A log-uniform inside the j-th of 10 equal log steps from INJ_AMIN 10 ADC to the pixel's own
   saturation limit A_max (raw - A P >= 2 ADC over 230-250, x 0.98; ~3400-3900 ADC; INJ_AMAX 0 = no cap); pixel and dt random per injection.
   Receiver samples pushed past the ADC range (above 4095 by injected negative ringing) are clipped as the ADC would and reported, not failed
   (CHECK fails only if the injected pixel clips). Demo 20241224 E4: 40 injections, 12-3367 ADC in every class, 40/40 CHECK ok; diff/true
   0.995-1.002 above 300 ADC, 0.92-1.04 below 120 ADC. Cost: injected runs ~8x slower than the host run (2.9 s vs 0.37 s) -> batch size set after the pilot.
100. **No pedestal range (your words 2026-11-17, while reading CrosstalkRemoval.pdf Sec. 5.1: "there should be no range set for the pedestal").**
   The pedestal stays the mean of samples 0-99; the 3000-4100 ADC "readable" range (mine, buildtemplate.C:66,192 of 3 Nov: "dead / not
   connected", copied into every later code, not from the PI's note) is dropped. A pixel is readable if it has 512 samples; the flat check
   (rms of samples 0-99 < 3 ADC = not used) stays ("I like the checking that it isn't flat"). CrosstalkRemoval.h 1201fe87 -> 5e743d9b
   (backup CrosstalkRemoval.h.bak20261117_pedrange): new switch AS_PEDRANGE, default 0 = no range, 1 = the old rule. Check
   (allsignal/dev/pedrange, 28 raw Test entries = 20 with a pixel outside 3000-4100 + 8 cosmic-list controls): AS_PEDRANGE 1 == 1201fe87
   on all 28 (text + hash of every corrected trace); AS_PEDRANGE 0 changes exactly the 20 (controls identical); in 11 of them the formerly
   unreadable pixel (pedestal ~1600-2700 ADC, rms ~170-260 ADC, a shifted noisy trace) becomes a primary. NOT propagated yet (your word
   "wait till I make more changes"): CorrectedData model copy (still 1201fe87), injection runner md5 guard (1201fe87), scanAllSignal.C
   kBaseLo/kBaseHi (the selection scan), the note's Sec. 5.1 text; no batch rerun. Every result so far used the range.
101. **CorrectedData: crosstalk as one function, flashes NOT corrected, 4 flag branches, HTCondor (your words + answers 2026-11-17 ~19:4x-20:1x).**
   (a) "the crosstalk reduction is treated just as a function that is called with the input trace and then the corrected trace is returned. The
   information about the fit is then saved to a text file": ApplyCorrections.cpp now has CorrectCrosstalk(raw traces, ROIMusicID) -> corrected
   Int_t traces + xtr::Result (the only model call); FitRows() writes the fit to the text file. Model::Correct already held no per-event state
   (CrosstalkRemoval.h:698-713: a fresh Work per call; only the template library is kept).
   (b) "NO run over flasher events ... use the event cleaning division for HLED vs Test event": event cleaning itself (TimeWalkCleaning) splits only
   by tree (eventBranch 1/9) and its FlasherEventsCutOff is commented out; the division that reads Test + HLED together is the flasher calibration's.
   Your choice: the CamFlasher44 (two-bias, /data) version -> scripts/FlasherDivision.h: camera mean of Pulse::GetAmplitude() >= cut, 44.0 V 960/800
   (20250629)/835 (20251017)/650 (20251204) ADC, 41.5 V 350/200 (20250629); the entry's OWN bias (that code reads the previous Test entry's); any other
   bias -> the 44 V cut (both stated in the option you picked). A flash keeps its raw traces, EVENT row only. 20241023 test file: flashes 1033-1126 ADC,
   everything else <= 199; 72 Test + 25 HLED flashes == the n_primaries >= 192 split of R11b entry by entry; 72 empty HLED entries now corrected.
   (c) flags = Bool_t branches next to Events / SiPM (my choice of place; event cleaning reads only Events/SiPM; Event::eventType left 0 as FileMerge
   writes it): isCrosstalkCorrected (model ran), isFlasherCalApplied (your rename of isFlasherCalibrations: "just if the flasher calibration is
   applied to that event" -> 0 everywhere, traces raw ADC), isFlasherEvent, isGood (your word: "leave them as fine", 1 everywhere until you and
   the PI decide whether flat pixels are dead pixels or remove the event). Format 98 otherwise unchanged; EVENT rows + 5 columns.
   (d) Regression (scratchpad reg20241023, 20 threads): 311 non-flash Test entries == R11b traces, 26150 SIAB/QUAD/PIXEL rows and EVENT rows identical
   (seconds left out); check_script 59 PASS, 1 FAIL = the known E13 P18 pedestal +5.5 ADC (edge artefact; the 18272 flash rows are gone). Found and
   fixed in checkCorrected.C: nNoPrim += ... sat inside a comment (count was always 0).
   (e) HTCondor (CorrectedData/condor/, DeadTime pattern: DAG, read in place, no transfer, FINAL node resources.sh): submit_list.sh, run_condor.sh
   (/usr/bin/time -v per job), resources.sh (files/nights/summary + projection). Test week = 20241022-28 (my pick: 7 consecutive nights containing the
   test night; 803 files, 47 GB) -> TestWeek/, waiting for your go. Plumbing test TestRuns/plumbing_20261117 (1 job, 1 thread). Model copy still
   1201fe87 (decision 100 not propagated: your hold).
102. **Every HLED entry is a flasher event; no-pedestal-range model in CorrectedData; per-run README (your words 2026-11-17 ~20:4x-21:1x).**
   (a) "empty flasher events should be considered flasher events and not corrected and saved as flasher": FlasherDivision.h code 0 / 1 (camera mean
   >= cut, any tree) / 2 (HLED-tree entry below the cut = empty flash); isFlasherEvent = code > 0, not corrected. 20241023 test file: HLED 97 = 25 + 72,
   0 corrected; Test unchanged (72 / 311); regression with AS_PEDRANGE=1: 311 == R11b, check 59 PASS + E13 P18. NOT done (for you): 3 Test entries
   without a trigger record (20241023 file 01:36: E1, E2, E64, camera mean 87-90 ADC) carry the same TB time as an HLED entry (< 1 us) = empty
   flasher triggers filed in Test; 13 other no-record Test entries are 30-500 ms from any HLED trigger. They are still corrected.
   (b) eventType (your question): raw DAQ files - Test 0 in every entry; HLED one arbitrary large value per file (-1387398064, 765568480, 1152240240, ...),
   same for flashes and empty entries = uninitialised memory; merged files 0 everywhere (FileMerge). 18 raw + merged files of 6 nights (20241023,
   20250424, 20250715, 20251020, 20251210, 20260603; 20260115 merged file is 751 bytes = broken). Side findings: 20250715 HLED flashes reach down to
   ~800 ADC = the 800 cut (some real flashes at 799.9 < cut; moot for HLED now); 20251020 no HLED entry reaches the cut (dark flasher night).
   (c) "you can use the no-pedestal-range version for now": CorrectedData model copy 1201fe87 -> 5e743d9b (AS_PEDRANGE default 0), run_script.sh md5 guard
   updated, 1201fe87 kept in scripts/backup_20261117_preflags/.
   (d) "the output should be going projects ... make sure there is a readme file so I know if i need to rerun the week to know what to delete":
   submit_list.sh writes <output root>/README.md (what a run writes + per submission the exact rm command). Timing sample TestRuns/timing_20261117
   (18 files of the 6 nights, 1 thread each, MEMORY 1024) for the new time.
103. **Per-event time allowance (your words 2026-11-17 ~21:3x: "maybe just allow a certian run allowance for events. maybe no more then 10 seconds
   allows for big events for now and then stops before big HLED events take up to much time"; replaces finding dim nights before the run).**
   CrosstalkRemoval.h 5e743d9b -> 14689eb3 (backup .bak20261117_maxsec): AS_MAXSEC (default 0 = no limit = 5e743d9b results) = CPU seconds of the event's
   thread (CLOCK_THREAD_CPUTIME_ID, my choice: not wall time, so machine load matters less), checked at every SIAB stage round, provisional K_Q and quadrant
   round; over it -> Result ok 0, why time_limit, corrected = raw, fits dropped, nPrim kept. CorrectedData CD_MAXSECONDS default 10 -> AS_MAXSEC.
   Checks: CD_MAXSECONDS 0 + AS_PEDRANGE 1 on 20241023 == R11b (311/311); 20251020 05:00 file with 10 s: 126 of 219 Test entries over the limit (camera
   mean ~179 ADC = dim flashes at 44 V under the 835 cut; + showers like E3 17 primaries), 147 s wall at 12 threads instead of > 1.5 h; check_script all
   pass but 1 pixel pedestal > 5 ADC (edge artefact check). Stops at 10-12 s (one round late). Entries near 10 s can flip between runs (HT load).
   TRADE-OFF found (for you): timing sample 17 files / 6 nights, no limit: 101 of 1207 corrected entries (8.4 %) > 10 s = large showers (7-41 primaries,
   2-5 SIABs, camera mean 72-127 ADC), 52 % of the CPU. Limit table: 5 s 11.9 % / 33 % CPU kept; 10 s 8.4 % / 48 %; 20 s 4.4 % / 68 %; 30 s 2.3 % / 77 %;
   60 s 0.8 % / 89 %; 120 s 0.2 % / 95 %. Side result of the night scan (CorrectedData/FlashLevels, HLED only, 524 nights, 173019 entries; not used now):
   20251020 runs at 42 / 41.5 / 44 V.
104. **44 V flash level rule, 44 V only, no time limit (your words 2026-11-18: "can the median flasher value for the night be read from the flasher
   Cam files and then used as a baseline so that the event can be rejected ... flasher calibration and merged data will be done prior to this";
   after updating the flasher files "the 41.5 and 44 are seperated so the mean should be better"; then "the only focus should be on 44 V data for now
   and lets have no upper limit on events so no 10s limit for now. Lets run a test day").**
   CorrectedData/scripts/FlasherDivision.h (backup scripts/backup_20261118_level44/): fdv::Rule = the night's level44 = MEAN of the flasher calibration
   file's canvas HLEDAvgAmp / histogram h4 (44 V flashes; 41.5 V are h6); 44.0 V cut = lround(CD_FLASH_FRACTION x level44), fraction default 0.5 =
   MY PROVISIONAL choice until the test-night plots; 41.5 V keeps the fixed cut, other biases the 44 V cut (flag only). New code 3 = not a flasher event at a
   bias other than 44.0 V -> not corrected (CD_ONLY44 default 1). Night without h4 (older calibration files) or empty h4 -> ApplyCorrections REFUSES (exit 4).
   CD_MAXSECONDS default 10 -> 0. checkCorrected re-reads level44 from the file named in the new header line "flashrule ...". Fixed: the cout DivisionText
   printed ">=" for empty HLED entries (now aboveCut). Rescan of the flasher files 2026-11-18 ~13:4x: 213 CamFlasher44 files (178 with 44 V flashes; mean within
   5 % of median on all 178), 233 old v1 + 36 AvgAmpDistributionFlasher files still to regenerate; 15 CamFlasher44 nights with no flash above the fixed cut.
   Regression (20241023 04:32:12 file, TestRuns/regress_level44_20261118): Test traces == plumbing run, EVENT/SIAB/QUAD rows identical; differences = HLED
   empties not corrected (DECISIONS 102), flash_cut 960 -> 546, flasher_factor (20241023 flasher file regenerated by you today, CamFlasher -> CamFlasher44);
   check 60 PASS + the known 1-pixel pedestal FAIL. Test night 20241023 (96 files) submitted to HTCondor -> CorrectedData/TestDay/ (DAG cluster 2585).

105. **The user's order for later SIABs, AS_CLEANPRIM (your words 2026-11-18): "I thought the primary siabs quadrent crosstalk was getting
   applied to all pixel provisionally then the primary search in other pixels would occur. all pixels in the other siabs will have this
   quadrent crosstalk and then it will get corrected later. if the primary in the other siabs are a true primary right then quadrent
   corsstalk signal will typically be after and very small compared to the true signal ... the fits will get refit later"; then on my 5-step
   proposal: re-cleaning each later SIAB of the 2nd, 3rd ... SIABs "is fine so keep 4 and 5 as is"** (4 = the provisional K_Q refit after
   each SIAB and the next one cleaned of all earlier ones, as DECISIONS 88; 5 = K_S NOT refit after the quadrant step, only logged).
   Replaces DECISIONS 91's "option (a) NOT taken" (primaries raw) and closes the 0-receiver K_Q 1 question (DECISIONS 91/92).
   allsignal/CrosstalkRemoval.h (backup .bak20261118_precleanprim = 14689eb3): NEW switch AS_CLEANPRIM (default 0 = unchanged until your OK
   on the devset). With 1, per quadrant: 1st SIAB (trigger, else brightest raw primary) on the raw traces with its raw primaries; then while
   a candidate SIAB (raw primaries) is left: provisional K_Q with EVERY other pixel of the quadrant a receiver (own A_i, t_i; saturated out),
   candidates' traces cleaned of the fitted SIABs' quadrant crosstalk x that K_Q, primaries searched again on the cleaned traces (same rule,
   > 240 ADC cleaned amplitude, saturated from the raw trace always), the candidate with the brightest cleaned primary fitted next on its
   cleaned traces. MY CHOICES: (i) only SIABs with raw primaries are searched (a SIAB with none raw is not searched after cleaning);
   (ii) the next SIAB = brightest CLEANED primary (not the raw order); (iii) a candidate without cleaned primaries stays a candidate and
   is searched again after the next SIAB; left at the end -> no primaries (quadrant receivers), flag S<s>_no_primaries_after_cleaning;
   (iv) primADC in siabs.txt = the cleaned amplitude for SIABs searched on cleaned traces. Logged per candidate in rounds.txt ("Q<q> primary
   search on traces cleaned of ..."); CHECK (verbose >= 1): search amplitudes == the fitted SIAB's cleaned traces (0.00 ADC on 3 events).
   Test dev/cleanprim/ex3_on (20241012 E118, 20241219 E30, 20251031 E4): first provisional fits 48 receivers (was 0 -> K_Q 1);
   E4 Q3: S0/S1/S5 primaries 279/254/252+241 ADC -> 107/85/50+32 cleaned -> no primaries; final K_Q 0.60 (was 0.095 not converged).
   Devset: devset_v4base (AS_CLEANPRIM 0, model 14689eb3 = CorrectedData's) vs devset_v4clean (1); compare dev/cleanprim/compare_runs.sh.
   RESULTS 2026-11-18 ~14:1x [Opus] (devset_v4clean/compare_vs_devset_v4base.txt, dev/cleanprim/compare_runs.sh; paired per SIAB over the
   pixels that are non-primaries in BOTH runs, rms_after/noise): new run 43/43, 0 errors, 21 min (base 34 min). Provisional fits 123, 0 with
   0 receivers (base: 0-receiver -> K_Q 1). COSMIC (33 events): SIABs whose raw primaries all vanish after cleaning (28) 2.017 -> 1.092
   (better 7 / same 18 / worse 3); SIABs keeping primaries (29) 1.392 -> 1.397 (2/24/3); SIABs without primaries in both (122) 1.143 ->
   1.148 (1/118/3); quadrants not converged 3/48 -> 0/48, SIABs not converged 8 -> 1; SIABs with primaries 86 -> 58. Best: 20251031 E4
   S0 13.91 -> 1.46, S1 6.25 -> 1.09, S5 5.69 -> 1.46; 20241219 E30 S0 4.86 -> 1.26 (pages: camera p. 39 / 18 of devset_v4base_camera.pdf
   vs devset_v4clean_camera.pdf). Worst: 20250617 E15 Q2 S7 2.43 -> 2.83, S2 1.73 -> 1.99, S6 1.54 -> 1.77 - S2/S6's raw "primaries"
   242-283 ADC are 90-132 ADC after S7+S3's crosstalk is removed, so below 240 ADC they are no longer sources and their own (real, ~100
   ADC) crosstalk is not subtracted (the 240 ADC rule now on cleaned amplitudes). FLASH (10 events): quadrants not converged 27/37 ->
   14/37; SIABs 2.59 -> 2.57 (P->P, 8 better / 11 same / 7 worse). Regression AS_CLEANPRIM 0 (new code) == devset_v4base:
   dev/cleanprim/devset_v4regress0 (pages off, 43/43, 27 min) - all 172 per-event files (pixels/rounds/camera_pe + summary body) identical, siabs.txt + quadrants.txt identical, applied_summary.txt identical except the seconds column.
   WAITING: your OK to make AS_CLEANPRIM 1 the default (then CorrectedData's model copy + injection rerun question).
   2026-11-18 ~15h [Opus]: numbered 105 (was 104; a 2nd chat wrote its own 104 = 44 V flash rule at the same time; my RESULTS lines had
   landed under it and were moved back here). YOUR WORD "okay go ahead and apply this correction": AS_CLEANPRIM default 1 in
   allsignal/CrosstalkRemoval.h (backup .bak20261118_cleanprim0 = 98bb0806); default == forced 1 on ex3 (dev/cleanprim/ex3_default, 0 files
   differ). Timing, both modes side by side, same load (dev/cleanprim/time_cp0 / time_cp1, 33 cosmic devset events, 3 workers each, TestDay
   jobs running): sum of per-event wall time 726.8 s -> 659.4 s (-9 %); 20250617 E15 61.2 -> 22.4 s, 20250727 E13 56.7 -> 22.7 s; slower
   20241105 E6 30.8 -> 56.1 s (primaries 11 -> 13: cleaning RAISED amplitudes), 20251031 E4 37.5 -> 42.6 s. Wall time, not CPU.
   CorrectedData NOT yet updated: its TestDay DAG (20241023, condor 2585) runs on 14689eb3 and run_script.sh records the copy's md5 per job,
   so the copy + rebuild wait until that DAG is done (HANDOFF.md). Performance tests: your next chat.

106. **CorrectedData model copy -> 58d940ac (AS_CLEANPRIM 1) and the test night again (your words 2026-11-18 ~15:3x: "try the test again i update the
   crosstalk allpixels to chagne how primareis are choosen").** [CorrectedData chat; the other chat's DECISIONS 105 = the CLEANPRIM method itself]
   Old-model DAG 2585 stopped at 72 of 96 files (kept in TestDay/ as the old-model baseline; 30 .part files of the stopped jobs deleted). Copy:
   scripts/crosstalk/allsignal/CrosstalkRemoval.h 14689eb3 -> 58d940ac (backup .bak20261118_14689eb3), run_script.sh md5 check, README Model copy row.
   Regression 04:32 file: AS_CLEANPRIM 0 --same == regress_level44 (old copy) ALL PASS (traces + 786595 text values); default 1: check_script 62 PASS
   (the known 1-pixel pedestal FAIL gone), 60 of 383 Test entries differ from old, primaries 861 -> 795, SIABs 475 -> 439, model 940 s (cp0, same
   load) -> 843 s, largest 104.7 -> 55.6 s, > 10 s 23 -> 21. Note: CLEANPRIM changes only SIABs after a quadrant's 1st; the one-SIAB "whole SIAB
   lit" slow entries (raw primaries of the 1st SIAB) are not affected. Test night resubmitted -> CorrectedData/TestDay_cleanprim/ (DAG 2679).
   RESULT (2026-11-18 16:55, DAG 2679, TestDay_cleanprim/): 96/96 files, 19.9 CPU h, 8282 CPU s per input GB, peak 565 MB, largest entry 306 s.
   check_script: 65 ALL PASS, 31 with only the known pedestal check (249 of 2,871,973 touched pixel-entries shift > 5 ADC = template edge artefact,
   STATUS 11-16 R11b; first cases P9). Old vs new on the 72 common files (14282 entries): primaries -5.3 %, 840 entries fewer / 13 more, model
   seconds -21 %, > 10 s 1095 -> 1046 (one-SIAB slow: 436 -> 417 still > 10 s). Whole night new: 1753 of 33072 (5.3 %) > 10 s = 90.3 % of the CPU.
   Flash rule on the night: corrected entries <= 0.209 x level44 (228 ADC), flashes >= 0.742 x level44 (810 ADC), 0 entries in 0.3-0.7; 1160 of
   7058 flashes are below the old fixed 960 ADC cut (68 in Test) - the old rule would have corrected them.

107. **Saturated-template fallback, AS_SATFALLBACK (your words 2026-11-20: "when a template does not exist for an event like 4 saturated bins instead of
   3 then it should fall back to 3. That should be logged and if more events end up coming around then the template should be created").**
   A saturated primary whose floor-run template sat_run<n> is not in the library takes the next LOWER run the library has for that pixel
   (4 -> 3 -> 2 -> 1). MY CHOICE: "next lower that exists" (not only 4 -> 3) - library v1 lacks run 4 for 116 pixels: 114 have run 3, P211 and
   P221 have neither 3 nor 4 and go to run 2. Floor runs >= 5 (no template at any pixel) are NOT changed (your call, asked). Code:
   multiprimary/fitNsource.h 3f1d1c9e -> a204a174 (fitN::SatFallback() switch, default 0 = every older caller unchanged; SatCaseFor used at the
   saturated case choice, :155 before), allsignal/CrosstalkRemoval.h 58d940ac -> 2af6712d (AS_SATFALLBACK default 1 sets the switch per event;
   flag P<pix>_satrun<n>_used<m> in Result::Flags(), so it lands in summary.txt and in CorrectedData's CrosstalkFit EVENT rows). Backups
   *.bak20261120_presatfallback. Log tally: allsignal/satfallback/tally_satfallback.sh (README.txt there); "lone" column = events where the
   pixel is the only primary in the camera (candidate build events; the build index has its own selection). Building the templates: NOT done,
   waits for your threshold. Cause found: the SIAB "0 receivers" cases 20241122 E15 S6 and 20251219 E9 S15 (zerocheck pages 1-2) were this -
   lone saturated primary with floor run 4, P96 / P252 have no sat_run4 -> no crosstalk predicted into any pixel -> K_S had nothing to be
   measured on and NOTHING was subtracted (not "no other primaries").
   Tests (allsignal/dev/satfallback): ex2 (E15, E9) off/on: E9 K_S 0.83 (15 px), K_Q 0.96 (48 px), S15 rms 92.0 -> 26.2 ADC (noise 12.6; off:
   nothing corrected), quadrant SIABs without primaries 51.4 -> 24.2 (noise 22.6). E15 K_S 0.97 (15 px), S6 rms 133.6 -> 38.3 (noise 31.3; off
   128.5), primaries 8 -> 2 (S3 lost its primaries after cleaning), quadrant 70.4 -> 38.5 (noise 35.6; off 67.3 -> 73.7 WORSE), 1.38 -> 0.09 s.
   Regression devset_sf0 (AS_SATFALLBACK 0) == devset_v4clean (58d940ac): 0 of 174 files differ. devset_sf1 (default): only 20251101 E5 changes
   (flash-like, 88 primaries, P73_satrun4_used3): S0 non-primaries rms/noise 6.60 -> 6.80, Q3 K_Q 0.2375 -> 0.2170 (not converged in both),
   other SIABs identical (compare_sf1_vs_sf0.txt). Stored cosmic batch (pages_cosmic + _every4, 3816 events, older model, same case rule): 72
   saturated primaries in 70 events hit a missing run 4 (none a missing run 3); 36 have floor run >= 5. NOT propagated: CorrectedData's model
   copy (58d940ac + fitNsource 3f1d1c9e) waits for your go; the write-up does not describe it yet.

108. **Flat pixels and "cookie" events -> isGood / dead pixels (your words 2026-11-20, after FlatPixels.pdf Sec. 2: "events like this where you have
   flasher event showing what we call cookie plotting ... the yellow for normal signal and blue to bad configuration as the 'choclate chip' these
   events are bad configurtion and should be skipped entirely and maked in isGood as false. if the hled event has the cookie then that pattern
   with be in the test events in that same file. however if those 4 flat pixels are a problem and there is no cookie plotting then those pixels
   should be treated as dead and held out of the cleaning. Maybe set the the entire trace to all zero and create a flag in the crosstalk to
   ignore 0 traces").**
   Rule: cookie = bad configuration -> the event is skipped entirely, isGood = 0 (CorrectedData). The HLED flashes of a file show whether the
   file has the cookie; Test events of the same file then have it too. No cookie but flat pixels -> those pixels are DEAD: trace set to all 0,
   held out of the cleaning; the crosstalk model ignores 0 traces.
   Found the same day (allsignal/cookie/chipCheck.C on the 13 FlatPixels samples): the cookie chips are EXACTLY scanAllSignal.C's 20 fixed
   channels {6,9,38,41,65,78,84,97,110,116,134,137,166,169,193,206,212,225,238,244} (the template build's FLATSKIP "f_flat" state: >= 15 of them
   rms < 3 ADC in samples 150-219). Flashes 20250122 E50 / 20250424 E43: pixels with amplitude < 0.2 x camera median = those 20, no other.
   Group-1 flat pixels 84,116,212,244 are 4 of the 20; flat scan: 11,270 of 11,271 group-1 events are in that state (cosmics too: the 20
   channels are flat in 150-219 also without light), group-2 (12,44,140,172) 0 of 4,262, single flat pixels 0 of 416.
   The model ALREADY leaves out a pixel with rms < 3 ADC in samples 0-99 (CrosstalkRemoval.h:274 use[c]; not a source, not measured on), so an
   all-0 trace (rms 0) is ignored as is.
   ADDENDUM 2026-11-20 ~14h (your answers): (1) lone primary K_S STAYS FITTED (DECISIONS 90 unchanged; "stay fitted"). (2) Floor runs >= 5
   ALSO fall back, 4 then 3 ("add to the count in the template but yes 4 then 3"): AS_SATFALLBACK 2 = NEW DEFAULT (1 = runs 1-4 only = this
   morning's devset_sf1; 0 = off). MY reading of "add to the count": the >= 5 fallbacks are logged with their measured run
   (P<pix>_satrun<n>_used<m>, n >= 5) and counted by tally_satfallback.sh like the others - not merged into the run-4 count. Code
   fitNsource.h -> SatCaseFor starts run >= 5 at kSatRun4 when SatFallback() >= 2; CrosstalkRemoval.h default 2. (3) Build minimum (your
   question): the library build makes a template from >= 1 build event (run_allpixels.sh MAXRUN 4 LOWSTAT 10: < 10 flagged low_statistics,
   1 also not_checked, both used); run 4: 140 pixels, 134 below 10 events, 48 from one event; run 3: 254, 26 below 10. Threshold for
   building the missing ones NOT chosen. (4) "make sure this gets into the document": allsignal/Writeup/CrosstalkRemoval.tex Sec. sat (new),
   open item sec:opensat, front page; I ALSO brought the note's pedestal-range and SIAB-order text and the flowchart up to DECISIONS 100/105
   (they described the 15 Nov model). Tests ex5 (dev/satfallback/ex5_sf1 vs ex5_sf2): floor run 5 (20241228 E20 -> run 4, 20250128 E22 -> run 3):
   every SIAB of the quadrant better (E22 S6 rms/noise 6.68 -> 2.50); floor run 8 (20250503 E2 -> run 4): own SIAB 8.26 -> 7.95 but the other
   3 SIABs WORSE (2.14 -> 2.30, 2.50 -> 2.92, 2.81 -> 3.35), later crosstalk lobes left, 2nd primary P190 (778 ADC raw) fitted A -595 ADC
   (798 with switch 1). In the cosmic batch 11 of the 36 long runs are >= 7. Kept as you said; flagged in the note as open.

109. **Cookie + dead pixels, the user's answers (2026-11-20, after CookieEvents.pdf): "Theese are all cookie plots" (the 100 sampled events);
   "isGood should be per event"; "the dead pixels will need to be added to the timewalk but just add it to the to do list there I am not focusing
   on event cleaning ... add to .md"; "no i would like the trace to be 0 at all time bins make it clear it was changed and set to be dead".**
   CorrectedData: cookie = >= 15 of the 20 channels rms < 3 ADC in samples 150-219, decided PER EVENT -> isGood = 0, the entry skipped entirely
   (stored as read, no crosstalk correction). Every other entry: a dead pixel (rms < 3 ADC in samples 0-99, the model's flat check) gets its
   trace set to 0 at all 512 samples, recorded per entry. TimeWalkCleaning: dead (all-0) pixels go on its to-do list only (not implemented).
   CORRECTION the same day (user asked "are cookie plots always the same pixels?"): NO - a second set of 20, pattern B
   {12,22,25,44,54,57,81,94,113,126,140,150,153,172,182,185,209,222,241,254}, found in 12 flashes of 20250326 (chips exactly these 20). It holds the
   group-2 flat pixels 12,44,140,172: 30 sampled group-2 events on all 5 group-2 nights have all 20 B channels flat in 150-219 and those 4 flat in 0-99
   (allsignal/cookie/patternB_check_list.txt, chipCheck.C). So group 2 = cookie B (isGood 0), NOT dead pixels; the "group 2 never with the cookie"
   line in 108 meant only pattern A. Dead pixels = the single flat pixels (e.g. 113 on 20251128 12:27 alone, B count 1). Rule: cookie = nA >= 15 OR
   nB >= 15. cookieScan.C v2 (A, B, and all pixels flat in 150-219 to catch a third set) restarted on all nights; v1 partial = scan_A_partial_20261120.
110. **2-cycle stop, AS_CYCLESTOP (your words 2026-11-20: "if the flipping occurs then stop and choose the lower. 2 low and 2 high at the same
   value is enough or within a small tolerance"; chat on the round caps, memory crosstalk-round-caps-convergence):** allsignal/CrosstalkRemoval.h
   (backup .bak20261120_precyclestop = 47ade9fe; applyAllSignal.C / AllSignalPages.h .bak20261120_precyclestop = 005bad9f / c6e7e8ca).
   SIAB stage loop and quadrant step: from round 4, round r vs r-2 AND r-1 vs r-3 within AS_CYCTOLK 0.001 / AS_CYCTOLA 0.1 ADC / AS_CYCTOLT 0.01 ns
   (defaults = the stop rule), the same delay grid points, the same pixels -> stop, keep whichever of r, r-1 has the lower chi2/ndf of the K fit
   (tie keeps r; kept round's F, K fit, receivers and R.pix put back; quadrant: also the primaries' fits of that round + RebuildQ). converged
   stays 0; new SIABFit/QuadFit::cycled, cycleKept, stageCycle; flags S<s>_2cycle_stop / Q<q>_2cycle_stop instead of _not_converged;
   applied_summary n_not_converged no longer counts them; text "2-cycle stop", pages "(2C)" per stage. rounds.txt: "2-CYCLE STOP" line, or at the
   cap "2-cycle test at the round cap ... none" with the distances (parser-safe wording). AS_VERBOSE 1: CHECK line after a keep (0 difference on
   20250923 E15, 9 keeps); AS_VERBOSE 2: the test every round. My choice, OPEN for you: strict test (K, delta AND every A, t) is the default;
   20250923 E15 Q2 (delta -1.1/-1.0, |dK| 0.0009) is NOT caught because one pixel's A still moves 5 ADC between the pairs; K + delta only =
   AS_CYCTOLA=1e9 AS_CYCTOLT=1e9. Dev set runs dev/cyclestop/devset_cs0 (off, regression vs devset_sf2), devset_cs1 (strict), devset_cs1K
   (K + delta only). CorrectedData copy NOT changed (needs your go; ApplyCorrections.cpp counts !converged, would need the cycled column).
   110 RESULT (2026-11-20 ~17h, dev set 43 events, dev/cyclestop/README.txt): AS_CYCLESTOP 0 == devset_sf2 (47ade9fe) on all files.
   First K + delta run (devset_cs1K) stopped 689 stages = K settled while A, t still settling -> added "low != high" (rounds r, r-1
   must differ: K by >= AS_CYCTOLK or another delta point, or A / t beyond a used tolerance); strict results unchanged by it (cs1b == cs1).
   Off / strict / loose (1 ADC, 0.1 ns) / K + delta: K_S stages stopped 0/68/69/73 (last stage 0/4/4/4), still at the 20 cap 143/75/74/70;
   quadrants stopped 0/0/0/2 (Q1 20251019_082248 E27 K 0.1849/0.1818 d +0.3/+0.2; Q2 20250923 E15 d -1.1/-1.0), at the 5 cap 14/14/14/12;
   n_not_converged 25/21/21/19; rounds 14322/13643/13524/13393; K_S changed in 0/4/5/6 SIABs (max 0.0085, 20250923 E15 flash), K_Q 0/1/1/2
   (max 0.0012); corrected traces (compare_runs.sh rms after / own noise, 224 SIABs) all "same". Keep checks 37/34/51: 0 difference.
   MY CHOICE from your words ("2 low and 2 high at the same value"): DEFAULT = K + delta only (AS_CYCTOLA / AS_CYCTOLT default -1 = not
   compared; strict = AS_CYCTOLA=0.1 AS_CYCTOLT=0.01). Model 31a54f29. Default run devset_default == devset_cs1Kb on every file (checked 17:07).
   110 TIMING (your question 2026-11-23 "what ends up being the timing cost of 2-cycle stop"): both modes side by side, same load (dev/cyclestop/
   time_cs0|time_cs1 = 33 cosmic dev-set events, 3 workers each; time300_cs0|time300_cs1 = 300 random every-4th cosmic events, cosmic300.txt
   seed 20261123, 8 workers each; analyze_vs_cs0.txt in each *_cs1). NOT a cost, a small saving: 300 cosmic: model 5554 -> 5475 s (-1.4 %),
   SIAB rounds 21704 -> 21360 (-1.6 %), quadrant rounds 1084 -> 1083; it fires in 29 K_S stages (4 last stages) + 1 quadrant, 5 of 300 events
   flagged, those 5 events 207.6 -> 165.1 s (-20 %); 126 K_S stages still end at the 20-round cap. Dev-set cosmic: 650 -> 640 s (-1.6 %),
   rounds 2007 -> 1982. Per-event wall time between the two runs scatters +-5-15 % (load), so the totals are about at noise level; the rounds
   are exact. Results: corrected traces "same" in all 1607 + 179 SIABs (compare_runs.sh); K_S changed in 4 SIABs (largest +0.049, 20251224
   E7 S3: an earlier stage stopped, the later stages started from it), K_Q in 5 quadrants (largest +0.021).
111. **Missing saturated templates: output flag + suggestion, NO automatic build (your words 2026-11-23: "this should jsut be an output flag so
   then after everything is run those events can be updated if 10+ events are discovered to build the template. the script should not
   automatically build the tempate for the starturated events but should suggest it nad say how to create from those found events";
   REPLACES my first reading the same morning, "current minimum = 1 build event").** The model's flag P<pix>_satrun<n>_used<m> (AS_SATFALLBACK,
   DECISIONS 107) is the output flag (CorrectedData EVENT rows, flags column). After a run, CorrectedData/scripts/SatTemplateSuggest.sh (also
   called by condor/resources.sh, the DAG's FINAL node) counts per (pixel, measured run) the flagged events and, at >= 10 (SAT_SUGGEST_MIN)
   events the v1 build has NOT seen, writes a SUGGEST block: the events, the steps to build the template from them, and the files to rerun
   afterwards. It builds nothing. MY CHOICES (for your OK): (a) only events the v1 build never saw count toward the 10 - the v1 saturated build
   scanned every saturated pulse of AllSaturated_pulse_list.txt (nights 20241012-20260120) for that pixel in nights 20241001-20251231
   (run_allpixels.sh prod) through its own selection, so a flagged event already in that set was looked at and not used (or was in a held-out
   night); adding it again builds nothing new. Such events are still listed and counted separately. (b) "lone" (only primary in the camera)
   is shown, not required - the builder's selection decides. (c) floor runs >= 5: the builder (MAXRUN 4), packer (sat_run1..4) and loader stop
   at run 4, so the block says so instead of giving a recipe. The build chain got three switches for the recipe, defaults unchanged:
   run_scan_sat_allpixels.sh SATLIST, run_allpixels.sh SATPOOLS (pool folder of the saturated merge) and XT_NIGHTLAST (prod night range end).
   The recipe has not been run end to end (no build made).
   Same message: "Corrected Crosstalk should have no limit right now" - already so, nothing changed: CorrectedData CD_MAXSECONDS default 0 since
   2026-11-18 (ApplyCorrections.cpp:361, DECISIONS 104), model AS_MAXSEC default 0; TestDay_cleanprim headers all read AS_MAXSEC 0.
112. **Template edge artefact: NO correction, left as it is (your words 2026-11-23: "why do i care about the edge of the template like bines 0-5
   since the section of the trace that has signal is not effected. dont do any correction for this leave it as it").** What it is:
   allsignal/edgecheck/README.txt + EdgeArtefact.pdf (raw sample 0 ~45 ADC below the pedestal in every trace = readout; the templates averaged
   it in at u = -t0, so the correction lifts receiver samples 0-~8; pulse window 230-250 untouched; test night 20241023: mean pedestal(0-99)
   shift 0.12 ADC, 249 of 2,901,824 PIXEL rows > 5 ADC, max 22 ADC). No code change. The CorrectedData check "touched pixels keep the
   pedestal within 5 ADC" keeps failing on those few pixels; that FAIL is this known, accepted effect.
113. **Your answers 2026-11-23 (after 111/112): (1) "Runs of 5 or more samples: just start with always converting 5 down to 4"; (2) "Dont do the
   change to a 4 cycle instead of 2 i want to ensure it is only happening on the proper events and cite the change based off on most events the
   effect is order 1% and only really changes for longest running events"; (3) "Count new events towards the 10"; (4) "yes CorrectedData should
   use the most recent crosstalk removal when calling the function".**
   (1) Floor runs >= 5 = run 4 everywhere. Model: already so (AS_SATFALLBACK 2, fitNsource.h SatCaseFor: >= 5 starts at kSatRun4, then 3 if the
   pixel has no run 4). CorrectedData/scripts/SatTemplateSuggest.sh: a run >= 5 that got the run-4 template is the rule (one count line, nothing
   missing); one that got run 3 or lower counts toward that pixel's missing run 4; the run >= 5 SUGGEST block (code extension) is gone.
   Builder: buildtemplates_sat.C switch SAT_RUN5TO4 (environment, default 0 = library v1: runs > MAXRUN left out; 1 = they enter as run MAXRUN,
   still listed in floorrun_over_max.txt; backup .bak20261123_prerun5to4; compiles), set by the suggested build command. Today it builds nothing:
   the 116 pixels without run 4 have 3 build events with floor run >= 5 in all (floorrun_over_max.txt), none with >= 10.
   (2) The 2-cycle stop stays as built (DECISIONS 110: rounds r = r-2 and r-1 = r-3 in K + delta, r != r-1, lower chi2/ndf kept); no longer cycle.
   PROPER EVENTS CHECK (dev/cyclestop/check_stops.sh <on> <off>: for every stop, the same fit with AS_CYCLESTOP 0): 107 stops in 3 sets
   (time300 30, time 2, devset_default 75) - ALL 107 are fits that with the stop off ran to the round cap (20 per K_S stage, 5 per quadrant step)
   without converging, still flipping between the same two values at the cap; 54 of them exact (every round before the stop identical in both
   runs); 0 cut a fit that would have converged. Files <on run>/check_stops.txt. The effect, in your words, for the note: on most events the effect
   is of order 1 % and it only really changes the longest-running events (300 random cosmic: model time -1.4 %, rounds -1.6 %; the 5 events with a
   final-stage stop -20 %; corrected traces "same" in all 1607 SIABs - DECISIONS 110 TIMING).
   (3) NEW events count toward the 10 (DECISIONS 111 (a) confirmed): an event the v1 build could not use = not in the pixel's v1 candidate list,
   or in it but left out by v1 only for a floor run > 4. Events v1 saw and did not use are listed, not counted.
   (4) CorrectedData model copy 58d940ac -> 31a54f29 (CrosstalkRemoval.h) + fitNsource.h 3f1d1c9e -> 15ec947b (= ~/crosstalkremoval master: no
   pedestal range, AS_CLEANPRIM 1, AS_SATFALLBACK 2, AS_CYCLESTOP 1); old copies *.bak20261123_*, code before in scripts/backup_20261123_premodel31a5/.
   ApplyCorrections.cpp: SIAB and QUAD rows get a last column two_cycle_stop; n_not_converged and the log's not-converged counts leave 2-cycle
   stops out (as applyAllSignal.C); log text "2-cycle stop". run_script.sh md5 guard updated. Tests on 20241023 04:32:12 (TestRuns/model31a5_20261123):
   new copy with AS_SATFALLBACK=0 AS_CYCLESTOP=0 == old copy (check_script --same ALL PASS: 383 Test entries traces 0 differ, 786,691 text values
   0 differ); new default: check_script ALL PASS (pedestal check included); dev-set E227 == dev/cyclestop/devset_default (same model, 256 pixel
   rows 0 differ) - the old reference devset_v3 is from before AS_CLEANPRIM and fails the same way on the OLD copy (known, not this change);
   old vs new default: 1 of 383 entries differs (E59: an inner stage stopped on a 2-cycle, rounds 84 -> 76, K_S 1.391134 -> 1.391131, no flag
   because the last stage converged). Fallback in real output: 20241122 02:17:34 first 20 entries -> EVENT Test 15 flags P96_satrun4_used3;
   SatTemplateSuggest.sh on it: P96 run 4, 1 event, seen by v1 and not used (n_primaries 2) -> not counted.
114. **2-cycle stop KEPT as built and implemented (your words 2026-11-24: "keep the 2-cycle stop and have it be implemented").** Closes the
   open item of DECISIONS 110 (my choice of the default test): the default stays K + delta only (rounds r == r-2 and r-1 == r-3 with |dK| <
   AS_CYCTOLK 0.001 and the same delta grid point, the same pixels, r != r-1; the lower chi2/ndf of r, r-1 kept; AS_CYCTOLA / AS_CYCTOLT -1 =
   A, t not compared; strict = AS_CYCTOLA=0.1 AS_CYCTOLT=0.01 stays available, not the default). Checked 2026-11-24, NO code change needed:
   ~/crosstalkremoval/allsignal/CrosstalkRemoval.h 31a54f29 (AS_CYCLESTOP 1 default, :141-142) + multiprimary/fitNsource.h 15ec947b ==
   CorrectedData/scripts/crosstalk copies (md5 identical; run_script.sh:39 refuses any other copy; README "Model copy" row); ApplyCorrections.cpp
   SIAB/QUAD rows carry two_cycle_stop (DECISIONS 113); write-up allsignal/Writeup/CrosstalkRemoval.pdf (built 2026-11-23 13:04) describes it
   (Sec. fit, "The 2-cycle stop" / "What the 2-cycle stop changes", front page, flowchart). Not changed: the injection test (frozen 1201fe87,
   before the stop) - rerunning it on the current model is a separate question.
115. **Trigger fallback KEPT, with a switch (your words 2026-11-24: "For now keep the fallback but have a variable in the code make it hardcoded so it can
   be switched between allowing the fall back and not"; after the no-fallback test, allsignal/dev/nofallback/README.txt + plots/ExtraPrimariesNoFallback.pdf).**
   allsignal/CrosstalkRemoval.h 31a54f29 -> ef424a21 (backup .bak20261124_pretrigfallback): Settings::trigFallback, hard-coded default 1 in the
   Settings struct (:135; the AS_TRIGFALLBACK environment variable overrides it, like every other switch, and the value is written on the "model
   settings" line). 1 = as before: a trigger cell that fails AS_TRIGRULE falls back to the brightest pixel's SIAB (trig_fallback2). 0 = no fallback:
   the cell's SIAB stays the trigger SIAB (it then has no primaries; the bright SIAB is chosen by the other-SIAB rule, every pixel > 240 ADC),
   flag trig_cell_kept_no_fallback. "No record" (trig_fallback1, HLED tree only) still falls back with 0 - there is no cell to keep. Only variant A
   of the test is in the model; variant B (forced primary) stays in the test copy only. Edits on existing lines only (932 lines before and after),
   so the note's code-line footnotes still hold; Writeup/make_numbers.sh LnFbTwo pattern updated (backup .bak20261124_pretrigfallback).
   Checks (dev/nofallback/regress/run_regress.sh, 454 events = 440 random 20241023 + 14 LowTriggerEvents): new default == 31a54f29 on all 454
   (corrected-trace md5, trigger SIAB, fallback, primaries, flags); AS_TRIGFALLBACK=0 == the test copy's AS_TRIGRULE 3 on all 454 (flags equal
   up to the flag's name); with 0, 412 events are flagged trig_cell_kept_no_fallback and 30 change their traces (all brightest >= 1224 ADC).
   NOT propagated: CorrectedData's model copy stays 31a54f29 (the Phoenix test day was still running; the default gives the same traces, only
   the settings line would gain AS_TRIGFALLBACK 1) - copy on your word.
116. **Injection test: plot reference lines, NSB band, 41.5 V set and the note (your answers 2026-11-24).** Earlier that day: Poisson lines
   C +- A_error, A_error = sqrt(g C), C = A_true in ADC, on the amplitude pages; g = 25 ADC per photoelectron at 44 V AND at 41.5 V ("g = 25
   at 41.5 V too"; the code has one GAIN_REF = 22.1 at 25 C, MergedData/scripts/IncludeCalibrationData/AddSiPMInfoToEvents.cpp:48, no 41.5 V
   value - the earlier "11.05" in injection/README.txt is not in that file, checked 2026-11-24); NSB band (light
   brown) = 16-84 % of A_host of the class-U rows, on the ratio page as 1 + n/C and on the amplitude pages as C + n; the 41.5 V hosts kept a
   separate set (batch415_250, model frozen_1201fe87). Answers to the four questions (AskUserQuestion, evening): (1) ratio page 9 dashed lines =
   1 +- sqrt(1/(25 C)) as you first wrote it (told it is 25x narrower than page 1's lines / C = 1 +- sqrt(25/C)); (2) pages 6 and 8 (time before /
   from the other trace) coloured by A_true bin like page 3; (3) NSB band KEPT as the free-time fit (the same FitOwn as A_rec, so on an empty pixel
   it picks the largest noise upswing: median n 20 ADC at 44 V, 17 at 41.5 V), with a caveat line on the pages; (4) InjectionTest.pdf updated now
   from batch250 + batch415_250 (g 25 both) and kept a SEPARATE note (not referenced from / included in CrosstalkRemoval.pdf).
   allsignal/injection/plotInjection.C 591772d2 -> new (backup .bak20261124_preratiolit); pages of batch250, pilot415_20, batch415_250 remade
   (old ones in */pages_20261124_preratiolit/).
117. **41.5 V data will be crosstalk corrected too (your words 2026-11-25: "41.5 V data will also need to be crosstalk corrected so for the
   crosstalkRemoval.pdf saying only 44V is possible is not correct. all testing was done on 44V and then will be applied to 41.5V").** The
   method was developed and tested on 44.0 V data and will be applied to 41.5 V data as well. CorrectedData today still corrects 44.0 V
   entries only (FlasherDivision.h only44 = true, switch CD_ONLY44; 2026-11-18 "the only focus should be on 44 V data for now"); a 41.5 V
   entry is stored as read (code 3), CD_ONLY44=0 corrects it like a 44.0 V entry, its flash cut = the calibration's fixed 41.5 V cut. A night
   without the 44 V flash level is refused, also for its 41.5 V entries. Code NOT changed; CrosstalkRemoval.pdf (25 Nov) says so, open
   item for 41.5 V added. OPEN (user): when to switch CD_ONLY44 to 0, the 41.5 V flash cut, nights without a 44 V level.
118. **Trigger fallback kept for performance (your words 2026-11-25: "you can write that the fallback choice is preformace based").** The
   no-fallback test (dev/nofallback, decision 115) found the same quality with or without fallback 2 and more CPU without it; the note
   (Sec. trigger SIAB, 25 Nov) states the fallback is kept for speed, with the test numbers.
119. **Two HLED rules in CorrectedData (user 2026-11-25).** (a) "HLED entries with no Test entries at all in the same file can be skipped
   entirely they are a part of the camera warm up sequence": a file with 0 Test entries (or no Test tree) -> every HLED entry code 4,
   stored as read, no bad-channel step (isGood 1, deadPixels empty), no division, isFlasherEvent 1. (b) Proposed rule answered "yes": an
   HLED entry below the flash cut with a pixel >= 240 ADC (Pulse::GetAmplitude, raw) is judged like a Test entry (code 0 at 44.0 V,
   code 3 otherwise), isFlasherEvent 0; without such a pixel it stays code 2. Replaces the HLED part of decision 102. My choices: warm-up
   entries keep isGood 1 (not tested) and no dead-pixel zeroing ("skipped entirely" read literally); new last EVENT column
   brightest_pulse_ADC. FlasherDivision.h eec1b4d8 -> 00048758, ApplyCorrections.cpp 0d6dfaf3 -> 6c82e108, binary b359955e -> 8f345609
   (backup scripts/backup_20261125_prewarmup/). Tests TestRuns/hledrules_20261125: check ALL PASS (2 files), Test identical to the old
   output, exactly the 72 lit HLED entries of 04:32:12 changed. Flowchart CorrectedData/Flowchart/FlasherFlowchart.pdf. 20241023 night:
   +3552 HLED entries to correct (+10.7 %), 1034 warm-up skipped, 0 code 2.

120. **Flowchart review: warm-up bad, 100 ADC lit pixel, bias rule (user 2026-11-27).** (a) warm-up HLED entries (code 4) "should be set to
   isGood = false" (replaces my isGood 1 of 119). (b) lit pixel: "I think this should be dropped to 100 ADC" (one pixel is enough;
   kLitPixelADC 240 -> 100; same split on 20241023). (c) "the code should auto read the bias voltage by reading the mergeddata file ...
   only 41.5 and 44 are allowed to be corrected currently, 42V should automatically be bad": 44.0 + 41.5 V corrected (CD_ONLY44 default
   1 -> 0; 41.5 V keeps the calibration's fixed 350/200 ADC flash cut), 42.0 V = isGood 0, skipped as read (new step B), any other bias /
   no hv = code 3 (flags bias_not_corrected). Replaces 104's 44 V-only default (117 said 41.5 V would follow). My choices: 42.0 V skips
   the bad-channel step like warm-up; EVENT column is_good; 41.5 V PIXEL rows get the CamFlasher415 factor. FlasherDivision.h d48a795c,
   ApplyCorrections.cpp b0c00e7a, binary bae00c12 (backup scripts/backup_20261127_prebias/). Tests TestRuns/biasrule_20261127:
   A, B ALL PASS, B identical to 119's output, A only isGood 1 -> 0; C (41.5 V), D (42.0 V) fail only the 5 ADC pedestal check, from
   whole-SIAB saturated entries (D == old binary). Flowchart rebuilt (v20261125/ kept).

121. **Weak (100-240 ADC) templates in production, without waiting for the validation (user 2026-11-27).** Asked whether the Phoenix
   week should use the weak100 templates (pilot20: no M gain below 160 ADC, Q 2.5 % worse, CPU x12; batch250 injection still running),
   the user: "The templates for 100-240 should be built use those without waiting for the validation". So: primaries down to 100 ADC with
   the weak cases 7/8 (lowamp/weak100/CrosstalkTemplates_weak100.root) - this changes DECISIONS 77 (PI rule >= 240 ADC). The weak switch
   (AS_WEAKADC / AS_WEAKLIB, today only in lowamp/weak100/model = 1201fe87 + switch) must be ported into the newest model ef424a21 first
   ("have it run on the newest version of the correction and with the new templates"). Week: 20251027-20251102 (user's pick; 20251029 has no
   44 V level). Run on Phoenix embers from a new chat (HANDOFF_phoenixweek.md).

122. **Weak switch in the master + CorrectedData: run_script.sh default, 44.0 V entries only (user 2026-11-27).** Port (Opus): the
   AS_WEAKADC / AS_WEAKLIB switch of lowamp/weak100/model into allsignal/CrosstalkRemoval.h (ef424a21 -> fdbe178b), multiprimary/fitNsource.h
   (15ec947b -> bde037fb), twoprimary/fit2primary.h (-> 30f5edbb), library/CrosstalkTemplates.h (-> 6437f8a5); backups *.bak20261127_preweak.
   My choice (follows "the primaries that are new"): a WEAK primary = unsaturated and its amplitude IN THE SEARCH THAT FOUND IT < AS_PRIMADC -
   raw yRaw for a quadrant's first SIAB, the CLEANED amplitude for later SIABs (AS_CLEANPRIM 1); with AS_CLEANPRIM 0 this is the test copy's
   y_raw < 240 rule exactly. Asked (question dialog): where the switch is set -> "run_script.sh default" (AS_WEAKADC=100, AS_WEAKLIB =
   /cedar/DataAnalysis/crosstalkSuppresion/library/CrosstalkTemplates_weak100.root, AS_WEAKADC=0 = off; plot_event.sh the same); 41.5 V
   entries -> "44.0 V entries only" (the weak templates are built from 44.0 V entries): ApplyCorrections turns the switch off for every
   entry that is not 44.0 V (CD_WEAK415=1 = 41.5 V too). Regression allsignal/dev/weak/regress; CorrectedData tests TestRuns/weak_20261127.

123. **Phoenix week 20251027-1102 with weak primaries: embers, 1 core per task (user 2026-11-27).** Timing (CorrectedData TestRuns/weak_20261127,
   20251027 05:13:56, 55 Test entries = p90 of the week, lab overloaded): weak on 5,472 CPU s vs off 961 (x5.7; pilot20 x12); week 64,450
   44 V Test entries -> ~800-2,200 Phoenix core-h; top 1 % of files (>= 205 entries) ~8 h on one core, 20251027 07:25:55 (3,027 entries) far more.
   Options asked: embers 8 threads per file / embers 1 core per task / inferno SL_PARALLEL 8. User: "embers, 1 core per task" -> SL_QOS embers,
   threads 1, SL_TIME 04:00:00, SL_GB_PER_TASK 0.03 (1-2 files per task); status.sh reruns killed files at up to 8 h (embers SL_TIME_MAX);
   expected: ~20 heaviest files cannot finish within 8 h -> listed by status.sh, back to the user.
   UPDATE 2026-11-27 (user, right after: "Wait can I do 8 cores"): 8 threads per file on embers instead (CD_THREADS 8 = submit_list.sh 4th
   argument; --cpus-per-task 8; embers has no per-user core cap, only MaxSubmitPU 50 jobs; nodes 24+ cores; status.sh reruns keep 8 threads).
   Values: SL_TIME 04:00:00, SL_GB_PER_TASK 0.1 (cfg default), SL_MEM 4G (with threads > 1 ApplyCorrections holds CD_CHUNK 1024 entries in
   memory - the 3,027-entry file - plus the preloaded v1 + weak library; 1 thread holds 1). Throughput ~45 tasks x 8 = 360 cores vs 45.

124. **43.9 V counts as 44.0 V (user 2026-11-30).** "43.9V should be considered 44 V": an entry whose own bias rounds to 43.9 V has bias class 44
   (44 V flash cut, CamFlasher44 factor, weak primaries on as 44.0 V); bias_V in the text still reads 43.9. Only 43.9, not 44.1. FlasherDivision.h
   (kAlso44V) is the single place; checkCorrected.C and PlotEventTraces.C use fdv::. Not changed: CalibrationFactor.cpp (its == 44.0 for the h4 level) and event
   cleaning (EventCleaning.h 44.0 factor). In the week 20251027-1102 all 32 entries at 43.9 V are in one file (20251030 07:55:00): 13 flashes (unchanged)
   and 19 Test entries that were code 3 and become corrected.

125. **100-240 ADC templates OFF in the final version, kept as a note (user 2026-11-30).** "remove the 100-240 Tempaltes from the final version of the
   crosstalkreduction. keep them but just leave them as note incase they need to go back". Replaces 121 (and the default of 122): CorrectedData run_script.sh
   and plot_event.sh default AS_WEAKADC 100 -> 0; templates, code and master switch kept, how to go back = CorrectedData/WEAK_TEMPLATES_NOTE.md. Binary
   e6390ac8 and model copy fdbe178b unchanged; new default == f108_off (152 entries, 0 traces, 0 of 157,214 text values differ; TestRuns/weakoff_20261130).

126. **Full-data batch on Phoenix inferno: nights, bad files, known bad events (user's answers 2026-11-30).** (a) a night counts as merged complete when its bad
   files are <= 10 % of the good ones ("lets allow a tolerance of bad files up to 10% of the good files to count"); (b) bad merged files: "I would like the
   script to just not produce anything when it comes across these files but not to fail just skip bad files" -> run_script.sh skips them (scripts/input_ok.sh,
   exit 0); (c) flasher good = CamFlasher44 and CamFlasher415 (user) + a 44 V level (what the code needs; my addition); (d) oscillating / whole-SIAB events:
   "Run as is, list them after" -> scripts/list_bad_events.sh; K vs brightness (95) and 96 stay open; (e) "Set up, then wait for my go". My choices, told the user:
   second period starts 20260101 (December 2025 is in the first); SL_GB_PER_TASK 0.4 instead of 0.6 (week rates: 0.6 would reach 3.9-4.4 h on dense nights, limit 4 h);
   old test outputs of Output/ renamed to TestRuns/old_Output_20261124/. Lists CorrectedData/BatchLists_20261130/, submit list condor/lists/fulldata_20261130.txt.
127. **CorrectedData phases: crosstalk -> flasher -> gain, any of them on its own (user 2026-12-01; plan
   ~/.claude/plans/so-for-the-corrected-glittery-canyon-of-a491b15c-3d67-4c35-84ac-0d6d567310af.md).** "the CorrectedData should be able to run
   the full chain ... since I already applied the crosstalk correction i would like to be able to just apply the flasher and ADC to PE".
   Your answers: (a) whole PE, pulse positive, pedestal 0; fraction rounded up with probability 1 - e^-fraction ("the system works off
   poisson so use poisson"; shown before: it lowers the mean - measured -0.132 PE per sample, -2.64 PE per 20-sample pulse window);
   (b) names Merged_cr_fc_pe_<rest> (F only: Merged_cr_fc_<rest>); (c) keep both Merged_cr_ and the calibrated file for this first run, a
   switch for calibrated-only later (CD_KEEP_CR=0); (d) "only need to apply calibration to crosstalk corrected events" (isCrosstalkCorrected 1;
   all other entries raw ADC); (e) calibrate-only pass on Phoenix; (f) event cleaning's reader = separate plan later (TimeWalkCleaning TODO 5).
   My choices: CD_PHASES X (default) / XF / XFG / F / FG; new ApplyCalibration + Calibration.h (ApplyCorrections untouched, not rebuilt);
   41.5 V entries CamFlasher415 (event cleaning uses the 44 V map for all); NaN / <= 0 f or g -> pixel 0 + uncalibratedPixels; saturation
   (<= 1 ADC in samples 230-249, event cleaning's rule) -> saturatedPixels; seeded per entry (reruns identical); CD_ROUND switch (poisson /
   fraction); embers for the FG pass (free; Phoenix packing defaults for F/FG in phoenix.cfg); future batches XFG in one Phoenix job.
   Tests CorrectedData/TestRuns/calib_20261201 (README.txt): every check ALL PASS, incl. ExACT CEvent::SetAmplitudeValuesTimeBin within rounding.

128. **A flasher file with BOTH maps all 1 = no flasher that night = no flash cut, for every night (user 2026-12-02).** "20251019 the flasher was not
   working that night so when the whole calibration histogram is all 1s there is not flasher cut off" and "when all 1s in both 44 and 41.5V that applies
   to all the data". CamFlasher44 AND CamFlasher415 exactly 1.0 in all 256 pixels marks a no-flasher night; it must not be refused for a missing 44 V level.
   Scan of all 496 flasher files (CD/FlashLevels/flasher_ones_scan_20261202.tsv, scanones.C): 10 such nights = 20250928, 20251009-20251016, 20251019
   (h4: 0 entries; 20251019 1 entry in overflow). 20251019 was refused in the full batch (328 files); the other 9 were left out by make_batch_lists.sh
   as no_44V_level (2,073 good files, 43.8 GB; 20251015 merged incomplete). Old one-map files all 1 (CamFlasher only): 20241011, 20250607 - NOT covered
   by the user's words, asked. Code NOT changed yet (FG array 16494501 running from the same scripts, 12-02 ~12:35).
   User's answers 2026-12-02: (a) 20241011 and 20250607 (old one-map files, CamFlasher all 1) are NOT no-flasher nights: "These two nights will need
   to be rerun with new flasher calibration files in the future" - left out until new flasher files exist. (b) the 10 nights: "wait till the flasher
   calibration and ADC-PE change to complete then rerun them on embers" (after FG array 16494501: code change, then X + FG on embers).
   (c) 2026-12-02, other chat, user: "rerun these nights on embers 20250928, 20251009-20251016 (9 nights) these nights have no flasher so no flasher
   calibration but do need adc-pe"; asked the flash rule: "for these nights when the flasher was not working HLED events are flasher and Test are the
   data so only test events should be crosstalk corrrected. This is seperate then how it is normally done when the flahser is working"; output name
   chosen: Merged_cr_pe_ (no "fc": isFlasherCalApplied 0, isGainApplied 1). BUILT 2026-12-02 (backups scripts/backup_20261202_prenoflasher/, *.bak20261202_prenoflasher):
   FlasherDivision.h LoadRule detects the night (CamFlasher44 AND CamFlasher415 exactly 1.0 in all 256 bins; no switch); Classify: Test entries code 0/3 by
   the bias rule with no cut, every other tree code 5 (flasher event, not corrected); warm-up (code 4) and 42.0 V rules unchanged; no flasher factor in
   the text file. New phases XG / G (Calibration.h, ApplyCalibration: factor 1, isFlasherCalApplied 0) -> Merged_cr_pe_; F / FG REFUSE such a night.
   Tests TestRuns/noflasher_20261202/v2. 20251019 (same rule) not in the user's 9-night request - asked.

129. **Dim-flash rule: brightest pixel / camera mean < 4.7, plus camera mean >= 150 ADC at 44.0 V (user 2026-12-02).** After the DimFlashes plots
   (CD/FlashLevels/DimFlashes: DimFlashImages, DimFlashScatter, DimFlashRatio): "I like the brigthest sample vs the mean as a dim cut off", "The ratio can
   be 5 for the dim flashes to be allowed and when they are dim flashes do not apply the crosstalk correction", then FINAL: "lets do less than 4.7 and
   ADC mean + 150". An entry below the night's flash cut with ratio < 4.7 (and camera mean >= 150 ADC when 44.0 V) is a DIM FLASH: flasher event,
   NOT crosstalk-corrected (traces as read), new code 5. Floor applied at 44.0 V only (Claude's reading, told to the user): 41.5 V dim flashes are 62-101 ADC,
   a 150 floor there catches 0 of 326. Sample effect: catches all 88 + 714 raw dim flashes; Test events also caught 7/37,952 (44 V), 2/3,734 (41.5 V).
   Both trees (17 of the 88 are in Test). Files with dim flashes in the full run must be rerun (list: DimFlashes/dim_files_*.txt).
   CORRECTED same day (user: "but that is for 44V for 41.5 its different", "41.5 is 5 ratio and 60 adc"): FINAL RULE per bias -
   44.0 V: ratio < 4.7 AND camera mean >= 150 ADC; 41.5 V: ratio < 5 AND camera mean >= 60 ADC. Sample: catches all 88 + 388 (44 V) + 326 (41.5 V) dim
   flashes; Test events also caught 7/37,952 (44 V), 2/3,734 (41.5 V). Lowest 41.5 V dim flash seen: 61.7 ADC (close to 60).

130. **Dim-flash rule also for Test entries on no-flasher nights (user 2026-12-03).** After the 20251019 hold (its flasher was dim, not off: 124 flash-like
   Test entries corrected as showers): "working with the corrected data for 20251019 yes the dim flasher rule should apply to the test branches as well
   this needs to be applied to all files". On a no-flasher night (both maps all 1, or listed in data_lists/bad_flasher_nights.txt) a Test entry that
   passes the DECISIONS 129 rule (44.0 V ratio < 4.7 + mean >= 150 ADC; 41.5 V ratio < 5 + mean >= 60 ADC) is now code 6 (dim flash, not corrected);
   other Test entries code 0 / 3 as before; non-Test trees stay code 5. Flasher nights unchanged (the rule was already on in both trees).
   Installed 2026-12-03 (FlasherDivision.h Classify + IsDim; backup CD/scripts/backup_20261203_predimtest; tests CD/TestRuns/dimtest_20261203:
   dark night 20251013 and flasher night 20241023 --same ALL PASS, 20251019 07:58:47 only its 3 dim Test entries change, checker ALL PASS).
   Scan of all 38,712 output text files (CD/FlashLevels/DimTest_20261203): affected = 12 files of 20251019 (165 entries, all Test, 44.0 V); 0 elsewhere.
