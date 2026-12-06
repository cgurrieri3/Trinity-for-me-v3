satfallback/  (2026-11-20, DECISIONS 107)

What: a saturated primary whose floor-run template (sat_run<n>) is not in the library now uses the next lower run the library has
for that pixel (4 -> 3 -> 2 -> 1). User 2026-11-20: "when a template does not exist for an event like 4 saturated bins instead of 3
then it should fall back to 3. That should be logged and if more events end up coming around then the template should be created".

Code:   ../CrosstalkRemoval.h  switch AS_SATFALLBACK (default 1; 0 = old behaviour, no crosstalk predicted from that source)
        ../../multiprimary/fitNsource.h  fitN::SatFallback(), fitN::SatCaseFor() (off for every older caller)
Log:    flag P<pix>_satrun<n>_used<m> in Result::Flags() -> allsignal summary.txt line 2 "Flags ...", CorrectedData CrosstalkFit
        .txt EVENT rows (flags column 17). n = floor run measured, m = run of the template used.
Tally:  ./tally_satfallback.sh <run dirs / CorrectedData output dirs / files>  -> per event + per (pixel, run) counts, with the
        number of events where that pixel is the only primary in the camera (candidate template build events).

Library v1 (CrosstalkTemplates_v1.root): sat_run1 + sat_run2 for all 256 pixels, sat_run3 for 254 (not P211, P221), sat_run4 for
140; of the 116 without run 4, 114 fall back to run 3, P211 and P221 to run 2. Floor runs >= 5 have no template at any pixel and
are NOT changed by this switch (still no crosstalk predicted from that source).

Tests: ../dev/satfallback/  (ex2 = 20241122 E15 + 20251219 E9, off/on; devset_sf0 = regression, devset_sf1 = new default)
Building the missing templates (user 2026-11-23, DECISIONS 111): never automatic. Output flag + suggestion: CorrectedData/scripts/
SatTemplateSuggest.sh (run by condor/resources.sh after every CorrectedData run) suggests a template once >= 10 flagged events the v1
build has not seen are in, with the build steps (SATLIST / SATPOOLS / XT_NIGHTLAST switches of run_scan_sat_allpixels.sh and
run_allpixels.sh, defaults = v1) and the files to rerun. This tally script stays for allsignal dev runs.
2026-11-23 (DECISIONS 113): floor runs >= 5 = run 4 everywhere (suggestion counts them as 4; buildtemplates_sat.C SAT_RUN5TO4=1 in the
suggested build); NEW events (not usable by v1) count toward the 10; CorrectedData's model copy now has the fallback (31a54f29).
