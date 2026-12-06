dev/nofallback (2026-11-24, Opus) - TEST ONLY, the model (allsignal/CrosstalkRemoval.h 31a54f29) is NOT changed.
User: "what would happen if there was no fallback and just let the script start with the triggered music so that all events are handled
the same way? dont implement this yet just make a test".

CrosstalkRemoval.h here = master 31a54f29 + AS_TRIGRULE 3 / 4 (diff_vs_master.txt; md5 773bb3df; include path made absolute):
  default AS_TRIGRULE 0 = the current model (cell SIAB without a pixel >= 240 ADC -> trigger SIAB = brightest pixel's SIAB, fallback 2)
  A       AS_TRIGRULE 3 = no fallback, same rules: the cell's SIAB stays the trigger SIAB (no primaries there); the brightest SIAB is found by
          the other-SIAB rule (every pixel > 240 ADC) instead of the trigger rule (brightest + pixels > 20 % of it and >= 240 ADC)
  B       AS_TRIGRULE 4 = no fallback + the cell MUSIC's brightest pixel is a primary at any amplitude (its SIAB fitted first in its quadrant)
noFallbackTest.C runs each entry with all three; run_test.sh <list> <out> [workers]; analyze.sh <out> -> <out>/summary.txt.
Quality = mean rms/noise (applyAllSignal.C:80-84 arithmetic) over pixels non-primary in ALL three runs, one window per quadrant (paired).
Lists: lists/lowtrigger_pdf14.txt (trigcheck/LowTriggerEvents.pdf), lists/fb2_400_20241023.txt + fb0_40 (random, seed 20261124, from the
Phoenix CorrectedData run of 20241023, lists/night_events_20241023.txt), lists/sample440_20241023.txt = both.

RESULTS
out_pdf14 (14 events): A == default on all 14; B changes all 12 fallback events (max 35 ADC), quality equal.
out_sample440 (400 fallback + 40 normal, 20241023):
  normal 40: A and B identical to default (by construction).
  fallback 400, A: 370 identical; 30 differ, ALL with brightest pixel >= 1224 ADC (the 20 % rule stops applying to the bright SIAB ->
    its pixels > 240 ADC, mostly its own crosstalk, become primaries: typically 1-4 -> 16). Quality on those 30: 1.1246 -> 1.1235 (none
    beyond +-0.02); CPU 321 -> 1113 s; events with a fit not converged 4 -> 6 (of 400). Whole sample CPU 955 -> 1681 s.
  fallback 400, B: 400 differ (max 158 ADC, mean per-event max 21 ADC); quality 1.1157 -> 1.1152 (none beyond +-0.014); the forced SIAB's
    K_S median 0.10, p10 -1.19, p90 1.35, range -3.77..4.01, < 0 in 197, |K_S| > 2 in 24; negative-K fits 103 -> 400; not converged 4 -> 7;
    CPU 955 -> 1755 s. (11-17 trigcheck: in fallback events the recorded MUSIC has no pulse in 230-250 in ~95 %.)

PLOTS (2026-11-24, user "plot these" = the 30 events where A differs): plots/ExtraPrimariesNoFallback.pdf (33 p.), plots/run_plots.sh
(step 1: models in parallel -> plots/pages/cache/, step 2: pages from the cache; restyle = rerun, cached events are not recomputed).
extraPrimPages.C: p.1 A-only primaries raw vs amplitude after the current model (283/285 < 240 ADC), p.2 crosstalk share (median 0.84,
p10 0.59, p90 0.95), p.3 primaries in the bright SIAB vs brightest ADC (current vs A), then one page per event: (a) raw camera with primary
boxes, (b) after current, (c) after A, (d) traces of the 2 brightest A-only primaries. Rows: plots/pages/extra_primaries.txt, events.txt.
PDF line widths: gStyle->SetLineScalePS(1.5) (default 3 too heavy, 0.6 hides the horizon under the SIAB line). First draft kept in
plots/pages_v1_20261124/ (text ran off the page edge; same numbers).

IN THE MODEL (2026-11-24, DECISIONS 115): variant A is now the switch AS_TRIGFALLBACK in allsignal/CrosstalkRemoval.h (ef424a21), default 1 =
fallback kept. regress/run_regress.sh: default == 31a54f29 and AS_TRIGFALLBACK=0 == AS_TRIGRULE 3 of this test copy, 454 events each.
