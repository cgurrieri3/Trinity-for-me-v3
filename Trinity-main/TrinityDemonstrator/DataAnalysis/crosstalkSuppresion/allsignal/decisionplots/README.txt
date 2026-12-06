decisionplots/ - step 1.7 / run R8 of plan i-have-updates-on-dreamy-rain (2026-11-15, Opus). Decision plots of the PI crosstalk method
(allsignal/CrosstalkRemoval.h 1201fe87) over the R7 result set. Text inputs only: nothing is refit, nothing in pages_*/ is written.

Run:   ./run_MakeAllSignalPlots.sh          (Kerberos ticket needed: the container is on /projects; ~30 s)
       The inputs below are relative to allsignal/; DP_ALLSIGNAL=<folder> reads them from another allsignal copy (the published
       plots' inputs are in the home archive .backup/crosstalkremoval_20261202/allsignal.tar.zst, multiprimary.tar.zst, multisiab.tar.zst).
In:    ../pages_cosmic (2124) + ../pages_cosmic_every4 (1692) = 3816 cosmic, ../pages_hled (97): applied_summary.txt, siabs.txt,
       quadrants.txt, event_*/rounds.txt (provisional K_Q lines), event_*/pixels.txt; old K / rms: ../../multiprimary/pages_v5/primary*/index.txt,
       ../../multisiab/pages_<482|200>/set*/siabs.txt + quadrants.txt. Columns: header of MakeAllSignalPlots.C.
Out:   AllSignalDecisionPlots.pdf (12 pages), png/page<NN>_<name>.png (one per page), decision_numbers.txt (every number on the pages + more),
       uniform4_labels.txt (the uniform every-4th subset, 2192 labels, DECISIONS 93), settings.txt (date + md5 per run), logs/, build/.
Samples: global distributions (pages 2, 3, 5, 6, 8, 9) = the uniform subset; pages 4, 7 (new vs old), 10 (by night), 11 (provisional K_Q) = all
       3816 cosmic; page 12 = HLED. Classes = the scan's new sets 0-3 recomputed from the order column (scanAllSignal.C:140-141).
Pages: 1 overview counts | 2 rms before/after per class with own-noise grey | 3 rms after / own noise (lone vs >= 2 primaries) | 4 new vs old rms
       on the same SIAB/quadrant | 5 K_S, K_Q per class | 6 K vs the primaries' brightness (trigger vs other SIABs) + fit errors | 7 K new vs old
       | 8 own signals A_i of non-primaries | 9 delta_S / delta_Q + grid-end hits | 10 by night | 11 provisional K_Q = 1 cleanings
       (DECISIONS 92 reminder) | 12 HLED.
cout: DP_VERBOSE=1 (per-table row counts) or 2 (+ one line per event: class, counts, flags).
