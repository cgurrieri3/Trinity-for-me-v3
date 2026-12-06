Events in which the mode-B loop did not converge (2026-11-09)
MultiSourceCrosstalk.pdf Sec. 10.6 (p. 21): "The mode-B loop reached 20 rounds without converging in 2, 3, 0, 1 events" (M = 2-5).

NotConvergedEvents.pdf   58 pages. Section 1 (added 2026-11-09): the loop + what a GOOD convergence looks like = rounds needed
                         by all 3,172 converged events + the write-up's 4 example events (one per M) drawn the same way.
                         Then which events did not converge + what the loop did (tables; y - kappa z depends on where the
                         loop stopped, logs/phaseswap.txt), then per event a header page
                         (sources table + K / |K - kappa| / amplitudes after every fit) and its 7 pages from
                         ../primaryM/event_<label>/ (camera_before_after, before, after_same_scale, after_own_scale, fit,
                         ksum_explained, quadrant). Bookmarked per event and per page.
events_labels.txt        M, page in ../primaryM/primaryM_*.pdf, label  (index.txt column 13 converged == 0)
events.txt               night, merged file, entry
good_labels.txt          the 4 converged examples (= ../../Writeup/build/example_labels.txt); logs/verbose_good.log
logs/phaseswap.txt       the 6 events stopped one round earlier (kXkMaxRounds 19 copy in build/rerun19) vs stored
logs/verbose.log         the 6 events re-run with VERBOSE = 1 (code copy = ../work, same md5): kappa, amplitudes, K per round
PlotRounds.C             log -> figures/rounds_<label>.pdf + tables
make_notconverged.sh     whole chain (~2 min; needs a Kerberos ticket for the container on /projects)

The 6 events: 5 cycle between two K values in alternate fits; the M = 5 one (saturated P167) drifts up (K 2.17 -> 4.69,
last |K - kappa| 0.0012). Re-run summary.txt / camera_pe.txt == stored ones (date line excepted).
