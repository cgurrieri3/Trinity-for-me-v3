errorstudy/ (plan shimmying-beaming-squirrel step 5, 2026-11-09/10, Opus) — what does KEEPING a crosstalk-only secondary as a source cost?

The result (pages_v4) keeps every secondary FindSources finds (your rule, DECISIONS 54). The comparison run pages_v3_iter removed
them (MP_ITERDROP=1, code applytemplatesNsource.C.bak20261109_iterdrop); it is used ONLY here, never as a result.

Files
  dumpNsource.C        scratch copy of the step-4 code (343ca95c) + a dump of every receiver's corrected trace (tree "tr"); PAGES 0 writes
                       the result files. Fitting/correction arithmetic untouched (header lists the 3 changes).
  run_dump.sh          runs it on the 3,178 primary2-5 events: rerun_v4 (MP_ITERDROP 0) and rerun_iter (MP_ITERDROP 1), 10 workers each.
  check_dump.sh        -> check_dump.txt: rerun_v4 == pages_v4 and rerun_iter == pages_v3_iter, every result file + index row (0 differ).
  ErrorStudy.C         compares the two re-runs by event label; run_errorstudy.sh runs it (log ../logs/errorstudy.log).
  error_summary.txt    THE numbers: per pixel group, relative peak difference (median, 95 %, max, n > 5 %, n > 10 %), |dpeak| in ADC and
                       / sigma_p, trace max|dy| and rms dy / sigma_p; dA, dt of the primaries; dK, dK_Q, drho SIAB / quadrant.
  error_events.txt     one row per event with >= 1 secondary removed (1538); error_pixels.txt one row per source pixel.
  ErrorStudy.pdf       1 rel. peak difference, 2 |dpeak| vs peak (10 % line, sigma_p lines), 3 in units of sigma_p, 4 dK/dK_Q/drho,
                       5-10 the worst cases: corrected traces kept (magenta) vs dropped (green), and their difference.
  numbers_error.tex, tab_error.tex   for the write-up (Writeup/ Part II).
  flat_traces.txt, flat_pixels_*.txt the "flat corrected traces" reminder: pixels with rho after < 0.5 x own sigma_i, Friday vs 9 Nov.
  peak_error_quicklook.*  the first quick look (2026-11-09 23:39), same numbers.
  rerun_v4/, rerun_iter/  the re-runs (300 MB each; result files + dump__chunk_*.root). Can be deleted once you are done with the study.

Your criterion: corrected peaks kept vs dropped < 10 %. Primaries: 0 of 1538 (max 5.5 %). Kept secondaries: 91 of 1711, 14 of 618 above
482 ADC (max 33.5 %), 0 of 110 above 2000 ADC. Which pixel set the criterion applies to is your choice (DECISIONS 55).
