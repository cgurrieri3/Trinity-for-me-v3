Injection test of the crosstalk model (2026-11-17; plan ~/.claude/plans/okay-create-a-plan-soft-reef.md; DECISIONS 99)
Question: does the correction (../CrosstalkRemoval.h, frozen md5 1201fe87) remove only crosstalk and keep a pixel's own (primary) signal?

Method (injectAllSignal.C header has the details and code references):
  host = a real cosmic event (lists/hosts_<n>.txt, made by lists/make_hosts.sh: every-4th cosmic subset with 1-16 primaries, seed 20261117),
  raw traces from ../scan_all/nights/<night>/events.root. r0 = the model on the host. Per class one injection in its own copy of the event:
    M SIAB mate of a primary, Q quadrant pixel (SIAB without primaries), U untouched quadrant (control), P on top of an unsaturated primary.
  injected: A_true P_p(10 n - t_true) in pixel p (P_p = library own-pulse template, peak 1 at u = 0) + its library crosstalk at K = 1 in its
  15 mates (mates_low < 1500 ADC x A, mates_high fixed) and 48 quadrant pixels (x A); 0 for u < -300 ns. Amplitude ladder (whole dynamic range,
  user 2026-11-17): INJ_NAMP 10 injections per host and class, slot j = A log-uniform in the j-th of 10 equal log steps from 10 ADC to the
  pixel's saturation limit A_max (raw - A P >= 2 ADC over 230-250, x 0.98); pixel and dt random per injection. t_true = t of the brightest
  pixel + dt, dt uniform 0..30 ns. r1 = the model on the injected copy. Receiver samples beyond 0..4095 are clipped (ADC range) and reported.
  reconstructed A, t = xtalk::FitPrimary (CrosstalkTemplates.h:137-146) of p on: before (raw + injection), after (corrected; HEADLINE for M, Q, U),
  diff (host corrected - injected corrected: host light + noise cancel; HEADLINE for P), host (no injection); + the model's own A_i, t_i.
  collateral: rms(y1 - y0) / rms(injected crosstalk) in p's mates and quadrant pixels over -50..+700 ns after t_true (0 = injected crosstalk
  removed and nothing else changed).
Files: injectAllSignal.C (driver), run_injectAllSignal.sh <hosts> <outdir> [scan] [tag], run_batchInject.sh <hosts> <outdir> [workers] (parallel, split
  by class, slowest hosts first; random stream per (host, class) so chunking does not change results; work/report.txt), plotInjection.C + run_plotInjection.sh <outdir> [n examples],
  lists/make_hosts.sh [n] [seed]. Switches INJ_* (driver header), INJ_VERBOSE 1 = CHECK / FIT / COLLATERAL lines, INJ_DUMPR0 1 = r0 pixels for V2.
Outputs per run: injections.txt (one row per injection; column legend in its '#' lines), skipped.txt, traces.root (tree inj), log.txt, settings.txt,
  InjectionValidation_{M,Q,U,P}.pdf (13 pages each, page list in plotInjection.C header), Examples_{M,Q,U,P}.pdf, injection_numbers.txt.
Runs: test_onehost/ (20250305 E13, first test, one A per class, old ladder-less code .bak20261117_onepernclass) + test_null/ (INJ_AFIX 0, V3);
  demo_onehost/ (20241224 E4, all 4 classes, 10-step ladder: 40 injections, pages made with 10 examples per class; older seeding);
  demo_seedcheck/ (same host, per-(host,class) seeding, == its pilot20 rows); pilot20/ (lists/hosts_20.txt, 790 injections, 12 min at 16 workers).
Checks: V1 CHECK inject lines (|raw - raw_inj - A P| <= 0.5 ADC rounding, pedestal shift 0, untouched pixels unchanged); V2 r0 == stored
  ../pages_cosmic*/event_<label>/pixels.txt columns 1-20; V3 A_true = 0 -> corrected traces identical; V4 class U at high A: ratio ~ 1.
Caveats: the truth uses the model's own templates (shape errors not testable); truth K = 1 while fitted K < 1 below ~1000 ADC (R8); a source
  below 240 ADC is not a primary, so its crosstalk is never subtracted (seen as collateral ~1 in class U at low A).
Write-up (2026-11-23): Writeup/InjectionTest.pdf (separate note), built by Writeup/make_writeup.sh from batch250/, pilot20/, test_null/ (Writeup/README.md).
2026-11-24 (user): (1) Poisson lines on the plots (plotInjection.C header; backup .bak20261124_prepoisson): grey dashed y = A_true +- sqrt(A_true/g) g on
  every A vs A_true scatter page, 1 +- sqrt(g/A_true) on page 8 (ratio vs A_true) in place of the +-10 % lines; g = ADC per photoelectron
  (run_plotInjection.sh arg 3: 25 at 44 V, the user's value; 12.5 at 41.5 V = 25 x 11.05/22.1, GAIN_REF in
  MergedData/scripts/IncludeCalibrationData/AddSiPMInfoToEvents.cpp:50 (/data copy)). y = x / ratio 1 / offset 0 now grey SOLID. Page 2 (t_rec vs
  t_true) coloured by A_true in the doubling bins, legend at the right. run_plotInjection.sh arg 4 = tag in the title bracket ([M | 41.5 V hosts]).
  batch250 pages remade (old ones in batch250/pages_20261123/; injection_numbers.txt identical).
  (2) 41.5 V hosts, kept separate: frozen_1201fe87/ (README there) = the model as batch250 ran it; run_batchInject.sh INJ_SRC switch (backup
  .bak20261124_presrc); test_frozen_regress/ (host 20241224 E4): 40/40 rows == batch250 (all columns but sec0/sec1).
  run_scan415.sh -> scan415/ (raw traces of all 2050 41.5 V candidates, 462 files of 9 nights, forced list + caps 0; 2050/2050 stored; the 6 also in
  scan_all: raw traces and nprim/set_new/trig_cell identical). lists/make_hosts415.sh -> hosts415_20.txt (inside hosts415_250.txt).
  pilot415_20/ (INJ_SRC=frozen_1201fe87/allsignal/injection, scan415, 16 workers, 15 min): 770 rows, 3 skipped (no pixel of class), 0 CHECK FAIL;
  pages with g 12.5, tag "41.5 V hosts". 250-host 41.5 V batch (lists/hosts415_250.txt) waits for the user.
2026-11-24 later (user): InjectionValidation PDFs now 14 pages: NEW page 2 = page 1 with every fitted point (symmetric-log y, linear for
  |A_rec| < 10 ADC; batch250 M: 86 fits <= 0, 13 at 0-5 ADC were off page 1's axis); older pages move up by one (ratio vs A_true = page 9).
  Page 9 also has the NSB band (light brown): 1 + n/A_true, n = 16-84 % of A_host (fit on the host trace, no injection) of all class-U rows
  (quadrants without primaries): 44 V batch250 -7.8 .. 64.5 ADC (median 19.9, N 2500); 41.5 V pilot415_20 -7.6 .. 46.0 (median 17.4, N 200).
  Poisson note text (user): C +- A_error, A_error = sqrt(g C), ratio page 1 +- A_error/C.
  NSB band also on pages 1 and 2 as C + n (user; backup plotInjection.C.bak20261124_prensbA).
  Caveat: the host fit takes k0 = the largest sample in 230-250, so on an empty pixel it picks the biggest upward fluctuation (median > 0), and
  U quadrants can hold sub-240 ADC shower light. Backup plotInjection.C.bak20261124_preallpoints. batch250 + pilot415_20 pages remade.
2026-11-24 evening (user answers; backup plotInjection.C.bak20261124_preratiolit = md5 591772d2): page 9 dashed lines = 1 +- sqrt(1/(g C)) (the user's
  formula as written, chosen after being told it is 25x narrower than page 1's lines / C = 1 +- sqrt(g/C)); pages 6 (t before) and 8 (t from the other
  trace) coloured by A_true bin like page 3; NSB band KEPT as the free-time A_host fit (same fit as A_rec), with a caveat line on pages 1, 2, 9.
  batch250, pilot415_20, batch415_250 pages remade (g 25 all; old pages in */pages_20261124_preratiolit/, regenerated from the backup macro;
  injection_numbers.txt identical). InjectionTest.pdf: update from batch250 + batch415_250, kept a SEPARATE note (user).
batch415_250/ (2026-11-24 14:13-16:42, 148 min, 16 workers, 36.20 CPU-h): INJ_SRC=frozen_1201fe87/allsignal/injection INJ_VERBOSE=1
  ./run_batchInject.sh lists/hosts415_250.txt batch415_250 16 with scan415 (settings.txt); 250 hosts of the 2050 in lists/hosts415_eligible.txt
  (lists/make_hosts415.sh 250 20261117), 9840 rows, 16 skipped (no pixel of class: M 12, Q 2, P 2), 0 CHECK FAIL, 0 error lines (work/report.txt);
  the 20 pilot415_20 hosts' rows identical. Pages with g = 25 (user: 25 at 41.5 V too, DECISIONS 116), tag "41.5 V hosts".
  Correction (2026-11-24 evening): the "11.05 ... GAIN_REF ... AddSiPMInfoToEvents.cpp:50" above is not in that file: both the /data and the
  /projects copy have one GAIN_REF = 22.1 (at 25 C) on line 48 and no 41.5 V value. g = 25 at both voltages is the user's choice (DECISIONS 116).
