dev/cyclestop (2026-11-20, DECISIONS 110): the 2-cycle stop AS_CYCLESTOP in ../../CrosstalkRemoval.h, dev set lists/devset.txt (43 events).
  devset_cs0      AS_CYCLESTOP 0                         regression: == ../satfallback/devset_sf2 (47ade9fe) on every file (regress.sh)
  devset_cs1      strict (A 0.1 ADC, t 0.01 ns), before "low != high"; devset_cs1b = the same after it (identical numbers)
  devset_cs1K     K + delta only, BEFORE "low != high" - 689 false stops, superseded (kept for the record)
  devset_cs1Kb    K + delta only (AS_CYCTOLA=1e9 AS_CYCTOLT=1e9) with "low != high"
  devset_cs1L     loose (AS_CYCTOLA=1 AS_CYCTOLT=0.1)
  devset_default  no AS_* set = the new default (K + delta only, AS_CYCTOLA/T -1); == devset_cs1Kb on every file (checked)
  one_E15_on      20250923 E15 alone, AS_VERBOSE 1 (first test)
  regress.sh <base> <new>   per-event + table identity check;  analyze.sh <base> <new>   counts, changed fits, compare_runs.sh rms/noise
  <run>/analyze_vs_cs0.txt = analyze.sh devset_cs0 <run>
