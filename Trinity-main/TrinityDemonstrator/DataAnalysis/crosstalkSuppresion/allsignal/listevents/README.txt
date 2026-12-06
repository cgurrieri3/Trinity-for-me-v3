listevents/  (new 2026-11-24)  - the crosstalk model (../CrosstalkRemoval.h 31a54f29, unchanged) on listed events
User 2026-11-23: "crosstalk correction on all the events in MakeThingsPretty/EventGiFs/EventGifs.txt" + "some sample simulated events run
through the crosstalk - lets go with 100".

Steps (run_listevents.sh; then ../run_applyAllSignal.sh with pages):
  1 pickSims.C (run_listevents.sh pick 100 SimSample100.csv): all 905 20260924_taudavid _tdem files (all Tilt_90), Sim branch triggered ->
    3583 triggered of 180861 thrown; the 16 already in EventGifs.txt left out; 100 drawn uniformly (TRandom3 seed 20261124), <= 1 per file,
    named SimR001..SimR100 in neutrino-energy order. SimSample100.csv (EventGifs format) + .population.txt (energies).
  2 extractListEvents.C (run_listevents.sh extract <csv> <name>) -> scan_<name>/nights/<night>/events.root (scanAllSignal.C format),
    events.txt (driver list), index.txt (one line per row: kind, bias, trigger record, brightest; sims: peak sample, shift, railed, noise).
    Data rows: traces + ROIMusicID exactly as stored. Sim rows made data-like (see the macro header): railed pixels (EventCleaning rail rule)
    -> 0 ADC, CARE block shifted so the brightest pixel's peak is at sample 240, every sample outside it = Gaussian noise of the pixel's own
    CARE samples away from the pulse, trigger record without the -1 padding.
    giflist: 62 rows -> 38 data + 16 sim events (7 duplicate rows = same file + entry, 1 unreadable: LMCE16, 20251128 08:39:20 file is 0 bytes).
    sim100: 100 sims, brightest pixel 457-3790 ADC, peaks at samples 174-216 before the shift.
  3 ../run_applyAllSignal.sh listevents/scan_<name>/events.txt listevents/out_<name> listevents/scan_<name> 1 1
    -> out_<name>/out_<name>_camera.pdf (+ _quadrant, _fit, _K, _Kquad), applied_summary.txt, siabs.txt, quadrants.txt.
    test_SimR050/ = the one-event check (K_S 0.053 +- 0.012, 0.3 s).

NOTE: the 20260924 CARE sims have NO electronic crosstalk (Trinity_Demonstrator_CARE.cfg line 139 "USECROSSTALK 0 0"), so whatever the
model subtracts from a sim is shower light / noise: the sims are a null test of the model, not a test of the correction.
Page change for sims: ../AllSignalPages.h kSimHorizonY 7.5 for a "night" starting with Sim (tilt 90; backup .bak20261124_presimhorizon).

RESULTS 2026-11-24 13:15 (model 31a54f29, AS_* defaults; stats: scratch kstat.py logic = siabs.txt cols 12/13 K_S/err, 5 trigger, 30-32 rms before/after/noise)
  giflist: 54/54 events, 1374 CPU s (max 240 s 20241130_062328 E8), 1538 primaries (87 saturated), 12 events with a not-converged fit, 0 errors.
  sim100: 100/100, 232 CPU s (max 48 s SimR089), 458 primaries (28 saturated), 0 not converged; delta at the grid end common (dS_edge / dQ_edge).
  K (median, 16-84 %):  sims (100) K_S 0.009 (-0.05..0.10), trigger SIAB 0.010, K_Q -0.010 (-0.07..0.06)
                        data (38 events) K_S 0.31 (-0.05..0.78), trigger SIAB 0.37 (0.20..0.98), K_Q 0.43 (0.29..0.95)
  rms/noise of the non-primary pixels of source SIABs: data 3.35 -> 1.77 (88 SIABs with receivers; nan = every pixel a primary),
  sims 1.35 -> 1.39 (no crosstalk to remove: unchanged / slightly worse).
  False K in sims: 11 of 254 sim SIABs K_S > 0.2 (max SimR072 S12 0.80, chi2/ndf 220, rms 23 -> 35 ADC). fit_S12 page: the CARE pulse is
  wider than the data template and rings (+130, +260 ns); the own-SIAB crosstalk term absorbs the shape mismatch. = sim pulse shape, not crosstalk.
GIFS 2026-11-24 ~13:35 (user: "before after gifs, the one with the own scale and the primary pixel scale"): animation/run_beforeAfterGif.sh with
  gifs/order_giflist.txt (EventGifs.txt row order, 54; col 2 = EventGifs names since 14:2x) and gifs/order_sim100.txt (SimR001-100; col 2 = name + E_nu + Test entry + full _tdem path) -> animation/BeforeAfter_giflist[_primscale]/,
  BeforeAfter_sim100[_primscale]/ (gif + mp4 + frames/), real copies in gifs/ (symlinks showed as 0 bytes to the user, replaced 14:13). Own scale = 0..brightest non-primary before; primary scale = 0..brightest
  pixel incl. primaries. No all-camera flashes in either list. beforeAfterGif.C: sim horizon 7.5 (backup .bak20261124_presimhorizon).
