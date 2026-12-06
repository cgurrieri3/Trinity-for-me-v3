lowamp/weak100/  -  weak primaries (100-240 ADC) as real primaries with their own templates: build + injection test (2026-11-25)
===================================================================================================================================
User 2026-11-25 (gate 1 answer): "get the templates going from +100 ADC counts, rerun the injection test on those event primaries and show the
comparison of adding the templates to the last run, then have smaller primaries using the 100 ADC template and see if that improves <100 ADC
primaries on its own". Choices in the question dialog: templates "the same as all other pixels" (per-receiver templates like v1, not beta x v1);
"these pixels are primary so they should receive the full fit like higher ADC count primaries so everything is consistent"; injected truth
KEPT as batch250's (v1 mates_low x A at K = 1 for every A_true).
Library v1, allsignal/CrosstalkRemoval.h (master), frozen_1201fe87/, CorrectedData, the notes and ../ (Phase 1 files) are NOT touched.
A TEST of the model only: primaries below 240 ADC change the PI rule (DECISIONS 77) and need the PI's OK before any production use.

FILES
  lowampstack_47e68662.C   cp -p of ../lowampstack.C (Phase 1, md5 47e68662): its ReadEvent / Ev / QuadOf are #included by buildweak.C.
  buildweak.C (dde810f5)   sums for all 256 sources (header has the rules); run_buildweak.sh <nightlist> [workers] [tag].
  packweak.C               solves T = sum A z / sum A^2 (buildtemplates.C step 6) -> CrosstalkTemplates_weak100.root, weakinfo.txt,
                           numbers.txt, WeakTemplates_20261125.pdf (9 pages, gs crop rewrite).
  model/                   copy of ../../allsignal/injection/frozen_1201fe87/ (same relative layout) + the AS_WEAKADC switch; md5s in
                           model_MD5SUMS.txt (run_injectweak.sh refuses if they differ). Edits (all inert with AS_WEAKADC unset):
                             library/CrosstalkTemplates.h  cases 7 mates_weak / 8 quadrant_weak (linear), read from the file AS_WEAKLIB;
                             twoprimary/fit2primary.h      Prim::weak;
                             multiprimary/fitNsource.h     weak sources take cases 7/8 (FitSources init + SetAmps, the only case setters);
                             allsignal/CrosstalkRemoval.h  Settings weakADC (AS_WEAKADC) + PrimThr(): the PI rule's 240 ADC threshold
                               (trigger SIAB and other SIABs) becomes AS_WEAKADC; the trigger test (Trigger(), AS_TRIGRULE 0) stays at 240;
                               the 0.2 x brightest rule in the trigger SIAB is kept; MakeSrc: weak = unsaturated and y_raw < 240 (the
                               primaries that are new; every primary >= 240 keeps its v1 case); Result::nWeak, flag weak_primaries_<n>;
                             allsignal/injection/injectAllSignal.C  with AS_WEAKADC on, the host skip, t_ref and the class pixels are
                               drawn from a second host run with the switch OFF, so every injection = the 1201fe87 run's (paired rows).
  run_injectweak.sh        = ../../allsignal/injection/run_batchInject.sh for model/ (absolute library v1 / scan_all paths).
  compareInjection.C       paired comparison of two injections.txt (header lists the pages) -> <stem>.pdf + <stem>_numbers.txt.
  primcount.C              pixels above a floor per host (upper count, no 0.2 rule) -> primcount_pilot20.txt.

BUILD (out/build_nights20/, 2026-11-25 17:04-17:20, 8 workers, 15 min): the 20 Phase 1 nights (../nights20.txt), 298,277 entries (= Phase 1).
  Selection = Phase 1's (user: "keep 100+ the same"): Test tree, 44.0 V, not flat state, source ok + use, quadrant dark, FitPrimary A in [100, 240).
  v1's relative one-source rules NOT used (they sit inside the noise maximum at these amplitudes; buildweak.C header). Reference (outside quadrant,
  ring >= 4, dark) subtracted per event and sample. Kept u range -500..+1500 ns (0 outside).
  Closure vs Phase 1 (numbers.txt vs ../numbers.txt), mates-mean at the v1 peak per ADC: P157 0.0319 (Phase 1 100-200 0.0326, 200-240 0.0307),
  P181 0.0306 (0.031 / 0.023), P44 0.0167 (0.016 / 0.018), P16 0.0190 (0.019 / 0.018); errors 0.0006.
  All 256: weak / v1 mates_low at the v1 peak median 0.209 (16-84 %: 0.158-0.272); events per source 5,919-28,489 (median 16,467);
  split-half (even vs odd workers) chi2/ndf median 0.995, max 1.281.
  Seen: the weak mates template has v1 timing (+20, +140, +270 ns) at ~1/5 of v1, plus a small oscillation before the source (+-0.005-0.01 per
  ADC at -300..-100 ns, page 2) = Phase 1's selection-phased ringing.
  Regression: model/ with AS_WEAKADC unset on lists/hosts_regress1.txt (out/inj_regress_off/): 40/40 rows identical to
  ../../allsignal/injection/test_frozen_regress (all columns but sec0/sec1).
  Floors (primcount_pilot20.txt, 20 pilot hosts, median per host): pixels above 240 / 150 / 100 / 75 / 50 / 25 ADC = 17 / 32 / 64 / 78 / 100 / 164;
  SIABs holding one 2 / 5 / 8 / 12 / 15 / 16; SIABs with >= 13 (< 4 receivers left) 1 / 1 / 4 / 4 / 4 / 4.

INJECTION, pilot20 hosts, weak primaries >= 100 ADC (out/inj_pilot20_w100/, 2026-11-25 17:21-19:58, 16 workers)
  AS_WEAKADC=100 AS_WEAKLIB=CrosstalkTemplates_weak100.root ./run_injectweak.sh ../../allsignal/injection/lists/hosts_20.txt out/inj_pilot20_w100 16
  790 rows (= pilot20), 1 skipped (Q no_pixel_of_class, = pilot20), 0 CHECK fail, 0 error lines. COST: 19.92 CPU-h, wall 156 min, mean 98 s per
  injected model run (pilot20 = last run: 1.66 CPU-h, 12 min, 7.4 s): x12. Injected events hold a median 45 more primaries (5-91); flags show many
  SIABs not_converged / dS_edge / t_at_scan_edge.
  Comparison (compareInjection.C vs ../../allsignal/injection/pilot20/injections.txt = batch250's rows of these hosts): InjectionCompare_w100_vs_last.pdf
  (20 pages, 5 per class), InjectionCompare_w100_vs_last_numbers.txt. 790 pairs, 0 mismatched (same pix, A_true, t_true).
  Median A_diff / A_true, last -> weak (error of the weak median):
    M  10-20 0.945->0.938 (0.035)  20-40 0.969->0.959 (0.026)  40-80 0.953->0.944 (0.027)  80-160 0.944->0.947 (0.015)  160-320 0.984->0.983  >= 320 equal
    Q  20-40 0.998->0.975 (0.043)  40-80 0.998->0.974 (0.023)  80-160 0.998->0.973 (0.017)  160-320 0.997->0.972 (0.013)  >= 320 equal
    U, P: equal within errors at every A.
  Paired change per injection (weak - last)/A_true: M -0.004..+0.001 (all within errors); Q -0.012..-0.024 at 20-320 ADC (each ~1-1.5 errors, all
  four the same sign); U, P ~0.
  => Weak primaries at 100 ADC do NOT remove the class-M loss below 160 ADC and make class Q ~2.5 % worse at 20-320 ADC. Mates collateral of class M
  below 160 ADC is worse too (left/injected rms 0.58-0.81 -> 0.74-1.43). Caveat: the injected truth is v1 mates_low x A (~5x the weak templates),
  kept by the user's choice, so a weak primary removes only ~1/5 of its own injected crosstalk.

FLOOR 25 ADC (step 3: the 100-240 ADC templates used for every primary from 25 ADC)
  One-host timing test out/inj_regress1_w25/ (lists/hosts_regress1.txt, 4 workers): 40 rows, 169-171 primaries per injected event (last run 4-6),
  4.49 CPU-h = 405 s per injected model run (x55). compare_w25_vs_last: below 100 ADC erratic (n = 1-2 per bin): M 10-40 ADC 1.38-1.39 (last
  0.75-0.92), P 10-80 ADC 1.15-1.26 (last 0.95-0.99), U 0.81-1.07.
  Pilot20 at floor 25 started 2026-11-25 19:59 (out/inj_pilot20_w25/, logs/inj_pilot20_w25.out; ~89 CPU-h estimated, ~5.6 h): compare with
  root -l -b -q 'compareInjection.C+("../../allsignal/injection/pilot20/injections.txt","out/inj_pilot20_w25/injections.txt","out/inj_pilot20_w25/InjectionCompare_w25_vs_last","pilot20 hosts, floor 25 ADC",25)'
  (+ gs -dUseCropBox rewrite of the PDF).
VALIDATION PAGES 2026-11-27 (user): ../../allsignal/injection/run_plotInjection.sh <dir> 5 25 <tag>, plotInjection.C d9cc88f1 (= batch250's):
  out/inj_pilot20_w100/InjectionValidation_{M,Q,U,P}.pdf (tag 'weak primaries >= 100 ADC') and the last run redrawn with the same script in
  out/pilot20_last_pages/ (cp -p of allsignal/injection/pilot20 inputs, SOURCE.txt; tag 'last run, 1201fe87'). 14 pages each, 790 rows, page list in plotInjection.C.
OVERLAY ON BATCH250 2026-11-27 (user: 'i want to new templates put in red ontop of the 250 batch'): plotInjectionOverlay.C (ca11efbe; copy of
  plotInjection.C d9cc88f1 + red overlay, no example pages) via ./run_plotOverlay.sh <basedir> <overlaydir> <outdir> [g] [tag] [name] [base name]:
  ./run_plotOverlay.sh ~/crosstalkremoval/allsignal/injection/batch250 out/inj_pilot20_w100 out/overlay_batch250_w100 25 'weak100 in red'
  -> out/overlay_batch250_w100/InjectionValidation_{M,Q,U,P}.pdf (14 pages; batch250 drawn as before, the w100 run in red on top: points, red
  median + 16-84 % on the median pages, open circles on the 10 ns cell page). Pages 5-6 (BEFORE) no red: 790/790 paired rows have the same
  A_before and t_before. Checks: injection_numbers.txt == batch250/injection_numbers.txt; injection_numbers_overlay.txt == inj_pilot20_w100's.
BATCH250 44 V AT FLOOR 100 - DONE 2026-11-28 09:17 (RESULT at the end of this file), started 2026-11-27 14:06 (user: 'lets just run the full batch 250 ... the weekend'; 'the templates should only be run
  on 44V'): hosts_250_44V.txt = lists/hosts_250.txt minus its one 42.0 V host (249 hosts, scan_all candidates.txt col 11). NEW run_injectweak_pool.sh
  (same model/ + md5 check + injectAllSignal.C as run_injectweak.sh; one unit per host x class = 996 units, dispatcher keeps <slots> running: 16 while
  pull_newdata.sh runs, 20 after, or the number in work/slots; compile once; kinit -R every 4 h; RESUME=1; pilot hosts first). Command:
  ( AS_WEAKADC=100 AS_WEAKLIB=$PWD/CrosstalkTemplates_weak100.root setsid nohup ./run_injectweak_pool.sh hosts_250_44V.txt out/inj_batch250_44V_w100 \
      > logs/inj_batch250_44V_w100.out 2>&1 < /dev/null & )
  Expected ~380-430 CPU-h (pilot x12 cost on batch250's 31.88 CPU-h), ~20-27 h wall; ~9,730 rows. Progress: out/inj_batch250_44V_w100/work/progress.txt;
  finished = out/inj_batch250_44V_w100/DONE + work/report.txt. Check: ./check_vs_pilot.py out/inj_batch250_44V_w100 (pilot-host rows == inj_pilot20_w100).
  After: compareInjection.C vs batch250 (paired), run_plotOverlay.sh batch250 + this run in red, run_plotInjection.sh pages.
  REBOOT 2026-11-27 18:02 (lab machine restarted): run died at 178-179 of 996 units done (last progress 18:01:41), 19 units in flight
  (M0047-50, P0045-49, Q0046-50, U0045-49). injectAllSignal.C appends rows (fopen "a", no skip), so their partial injections_/skipped_/traces_
  files + work/logs .log/.time were MOVED to out/inj_batch250_44V_w100/partial_reboot_20261127/ (merge globs the top level only). RESUMED 19:30
  with the same env: RESUME=1 AS_WEAKADC=100 AS_WEAKLIB=$PWD/CrosstalkTemplates_weak100.root ... > logs/inj_batch250_44V_w100_resume1.out.
  Report's 'wall' then counts from 19:30 only. CHECK when they finish: each rerun file must START with its partial file's rows (same
  per (host, class) random stream; sec0/sec1 CPU columns aside), e.g. diff <(grep -v '^#' partial_reboot_20261127/injections_M0047.txt) <(grep -v '^#' injections_M0047.txt | head -n N).
  CHECKED 19:47 (./check_resume_reboot.sh): 6 of the 19 finished (M0047, M0049, P0049, Q0047, Q0049, U0049): rerun rows = partial rows, all
  6 SAME (8-9 partial of 10 rows each); skipped files SAME. Rerun the script at the end for the other 13.
(superseded by the line above) NOT RUN: batch250 hosts at floor 100 (estimated 36.2 x 12 ~ 430 CPU-h, ~27 h on 16 workers) - the user's call.
BATCH250 44 V RESULT (2026-11-30; user: 'run these 4 now'): run DONE 2026-11-28 09:17 (827 min since the 19:30 resume), 996/996 units, 9,730 rows (M 2420, Q 2410,
  U 2490, P 2410), 23 skipped (no_pixel_of_class: 7 M, 8 P, 8 Q), 0 CHECK fail, 0 error lines, 325.72 CPU-h (work/report.txt).
  Checks: check_resume_reboot.sh 19/19 SAME (Q0050 had 0 partial rows, nothing to compare); check_vs_pilot.py 790 identical / 0 different.
  compareInjection.C vs ../../allsignal/injection/batch250/injections.txt: 9,730 pairs, 0 mismatched, 40 rows only in batch250 (its 42.0 V host)
  -> out/inj_batch250_44V_w100/InjectionCompare_w100_vs_batch250.pdf (20 p.) + _numbers.txt.
  Median A_diff/A_true batch250 -> weak100, [paired change +- 1.2533 rms/sqrt(n)], fraction > 20 % off (bins over A_true, not the doubling bins of the pages):
    10-100 ADC   M 0.9547->0.9462 [-0.0009+-0.0060] 5.9->9.3 %   Q 0.9973->0.9802 [-0.0143+-0.0077] 1.3->11.8 %   U 1.0000->0.9969 [0+-0.0033] 0.1->3.7 %   P 0.9989->0.9963 [-0.0006+-0.0058] 4.7->7.1 %
    100-240 ADC  M 0.9705->0.9630 [-0.0006+-0.0026] 0.3->1.6 %   Q 0.9976->0.9795 [-0.0143+-0.0038] 0.3->2.5 %    U 1.0000->0.9992 [0+-0.0027] 0.0->0.8 %   P 0.9983->0.9932 [-0.0014+-0.0309] 0.5->2.6 %
    >= 240 ADC   medians equal to ~0.1 % in every class.
  Collateral (left / injected rms, SIAB mates) worse below 160 ADC for M, Q, P (Q 10-40 ADC 1.00-1.04 -> 1.76-2.03); numbers file.
  Conclusion = the pilot's: the class-M loss is not removed, class Q gets ~1.4 % worse (now ~4 errors at 100-240 ADC), U/P medians unchanged.
  Same caveat: injected truth = v1 mates_low x A (~5x the weak templates).
  Pages: run_plotInjection.sh <dir> 5 25 'weak100' (tag shortened: the long one pushed the Examples title off the page) -> InjectionValidation_{M,Q,U,P}.pdf (14 p.), Examples_* (10 p.,
  EXAMPLE CHECK 20/20 ok). run_plotOverlay.sh -> out/overlay_batch250_w100_full/ (the 20-host overlay_batch250_w100/ kept): 9,730/9,730 paired rows with identical A_before and t_before,
  base numbers == batch250's (one extra '# base run' comment line), red numbers == the run's own. All these PDFs rewritten with gs -dUseCropBox.
  compareInjection.C 8483f8e5 (backup .bak20261130_pretitle): page titles were missing on EVERY page (DrawFrame cleared them; the pilot's 11-25 PDF has the same), x axis from 9.5; drawing only,
  _numbers.txt identical before/after.
FLOOR 25 PILOT RESULT (2026-11-30): out/inj_pilot20_w25 (DONE 2026-11-26 02:37, 398 min, 56.48 CPU-h, 790 rows, 0 CHECK fail) vs pilot20 -> InjectionCompare_w25_vs_last.pdf + _numbers.txt, 790 pairs, 0 mismatched.
  Paired change 100-240 ADC: M -0.002+-0.006, Q -0.024+-0.013, U -0.016+-0.007, P -0.003+-0.005; 10-100 ADC: M -0.004+-0.032, Q -0.026+-0.021, U -0.021+-0.015, P +0.004+-0.049.
  No gain in any class; the untouched-quadrant control U also drops (at floor 100 it did not). > 20 % off at 10-100 ADC: M 3.7->12.5, Q 0->12.0, U 0->5.2, P 4.6->11.5 %.
