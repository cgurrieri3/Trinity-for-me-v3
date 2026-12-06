// =====================================================================================
//  CrosstalkRemoval.h  (crosstalkremoval/allsignal, new 2026-11-14) - plan ~/.claude/plans/i-have-updates-on-dreamy-rain.md step 1.1
//
//  The callable crosstalk model, the PI's method (DECISIONS 76-82). Header only: no pages, no file output; it reads only the
//  template library (../library/CrosstalkTemplates_v1.root, xtalk::Library) and uses ExACT for the trigger cell -> SIAB map.
//
//      xtr::Model m; m.Open("../library/CrosstalkTemplates_v1.root");
//      xtr::Settings s = xtr::Settings::FromEnv();                         // AS_* environment variables (defaults below)
//      xtr::Result r = m.Correct(ev->GetSignalValue(), ev->GetROIMusicID(), s);   // or m.Correct(short raw[256*512], roi, s)
//      r.corrected[c*512 + n]   crosstalk-corrected trace of pixel c, RAW polarity, ADC (pedestal not subtracted)
//      r.pix[c]                 role, own signal A (ADC) and t (ns), the crosstalk subtracted (xOwn + xQ), scales, flags
//      r.siabs[k], r.quads[q]   per source SIAB K_S, delta_S, stages, rounds; per quadrant K_Q, delta_Q
//
//  Conventions (as the library, CrosstalkTemplates.h:13-14): y = pedestal - raw (signal up), pedestal = mean of samples 0-99,
//  readable = 512 samples (AS_PEDRANGE 1, the old rule up to 2026-11-17: and pedestal 3000-4100 ADC, applyMultiSIAB.C:174-175, scanAllSignal.C:99;
//  AS_PEDRANGE 0 = no pedestal range, DECISIONS 100), flat = pedestal rms < 3 ADC (not used: a dead channel);
//  AS_MAXSEC (2026-11-17, default 0 = no limit): CPU-time allowance per event in s; over it the fit stops at its next round, Result ok = 0, why =
//  "time_limit", corrected = the raw traces (CorrectedData sets 10 s, CD_MAXSECONDS).
//  AS_SATFALLBACK (2026-11-20, default 2): a saturated primary whose floor-run template (sat_run<n>) is not in the library uses the next lower
//  run that is (4 -> 3 -> 2 -> 1; library v1: run 4 missing for 116 pixels, 114 have run 3, P211/P221 go to run 2); 2 = also floor runs >= 5
//  (no template at any pixel): start at run 4, then down (user 2026-11-20 "yes 4 then 3"); 1 = runs 1-4 only; logged as flag
//  P<pix>_satrun<n>_used<m> in Flags(). Before (= 0): no crosstalk was predicted from that source (e.g. 20241122 E15 S6, 20251219 E9 S15).
//  raw amplitude yRaw = pedestal - min of samples 230-250 (the RAW clipped amplitude, DECISIONS 79); saturated = that min <= 1 ADC.
//  A predicted crosstalk z is in signal units; the correction is raw' = raw + z (a saturated primary's floor samples are kept).
//
//  1  Trigger SIAB (DECISIONS 78, 82; = scanAllSignal.C TriggerOf): ROIMusicID record = 1-2 values in 0..31; several cells -> the one
//     whose MUSIC holds the brightest pixel; MUSIC m = IUtilities::GetMUSICPosition(cell), pixels 8m..8m+7, SIAB = m/2.
//     trigFallback 1 = no record, 2 = the cell fails AS_TRIGRULE -> the brightest pixel's SIAB. Switch AS_TRIGFALLBACK (Settings::trigFallback, 2026-11-24): 1 (default) = that fallback 2; 0 = no fallback 2, the cell's SIAB stays the trigger SIAB (flag trig_cell_kept_no_fallback; no record still falls back); test dev/nofallback.
//       AS_TRIGRULE 0 (default, = the scan): the cell's SIAB has a pixel >= AS_PRIMADC; 1: the cell's MUSIC has a pixel >= AS_PRIMADC;
//       2: the cell's MUSIC has a pixel >= AS_TRIGTHR (460 ADC, ~ the hardware threshold). OPEN for the user (plan 1.5).
//  2  Primaries (AS_PRIMRULE 1, DECISIONS 77; = scanAllSignal.C ClassifyPI): in the trigger SIAB its brightest pixel + pixels with
//     yRaw > AS_PRIMFRAC (0.20) x that and yRaw >= AS_PRIMADC (240 ADC); in every other SIAB pixels with yRaw > AS_PRIMADC; saturated
//     pixels always; readable, not flat pixels only; no connection rule. AS_PRIMRULE 0 = the old rule for the regression: per quadrant
//     whose brightest pixel is >= AS_CUTADC (482) the SIAB of that pixel, sources = it + the SIAB's pixels >= the cut connected to it
//     (applyMultiSIAB.C:250-258), no search for further SIABs.
//     WEAK PRIMARIES (AS_WEAKADC / AS_WEAKLIB, 2026-11-27, DECISIONS 121; port of the lowamp/weak100/model test copy of 1201fe87): with
//     0 < AS_WEAKADC < AS_PRIMADC (production: 100) the PI rule's threshold above (trigger SIAB: brightest pixel and the 0.20 x pixels;
//     other SIABs; AS_CLEANPRIM's search on the cleaned traces too) is AS_WEAKADC instead of AS_PRIMADC. The trigger test (step 1)
//     stays at AS_PRIMADC. A WEAK primary = unsaturated and its amplitude in the search that found it below AS_PRIMADC (raw yRaw; for
//     a quadrant's later SIABs with AS_CLEANPRIM 1 the cleaned amplitude, = SIABFit::primADC), i.e. exactly the primaries the switch
//     adds; it takes the templates mates_weak / quadrant_weak (cases 7/8, linear) from the file AS_WEAKLIB (weak100: built from
//     sources with FitPrimary A in [100, 240) ADC); every other primary keeps its v1 case. Flag weak_primaries_<n>; Result::nWeak.
//     Unset / 0 (default) = the model before exactly (regression dev/weak). AS_WEAKADC on and AS_WEAKLIB unset: the weak cases have
//     no templates (no crosstalk predicted from weak primaries) - set both.
//  3  SIAB fit (AS_SIGNALS 1). For every receiver i of the SIAB (its non-primaries, free own signal; its primaries with their fitted
//     pulse removed, AS_KSRC 1):
//        y_i(n) = A_i P_i(10 n - t_i) + K Z_i(n; delta),   Z_i(n; delta) = sum_{j source, j != i} X_ji(10 (n - delta) - t_j)  [x A_j, linear cases]
//     P_i = the library's own-pulse template of pixel i, X_ji = the library template of source j into i (xtalk::Library::Predict).
//     Weighted least squares over the window -50..+700 ns after the SIAB's earliest source, weight w_i = 1/max(1, rms_i)^2.
//     Fixed times and delta: K and the A_i are linear; eliminating each A_i = (<P_i,y_i> - K <P_i,Z_i>)/<P_i,P_i> gives
//        K = sum_i w_i (<y_i,Z_i> - <P_i,y_i><P_i,Z_i>/<P_i,P_i>) / sum_i w_i (<Z_i,Z_i> - <P_i,Z_i>^2/<P_i,P_i>)
//     (a receiver with a fixed pulse adds w_i <y_i,Z_i> / w_i <Z_i,Z_i>). Times t_i: xtalk::FitPrimary's grid (0.25 ns, +-10 ns around
//     10 k0_i, k0_i = largest y_i - K Z_i in 230-250) + its parabola, K re-solved at every grid point, receivers in turn until no
//     time moves 0.01 ns (<= 10 passes). delta on the grid AS_DSMIN..AS_DSMAX (-1..+1 sample) in steps AS_DSTEP (0.1): lowest chi2.
//     Mode B loop (kept): fitN::FitSources(xs = K, xshift = delta) -> Z(delta) -> (K, delta, A_i, t_i) -> ... until |dK| < 0.001,
//     the same delta grid point, every |dA| < 0.1 ADC and |dt| < 0.01 ns (round >= 2; <= 20 rounds, else not converged).
//     2-cycle stop (AS_CYCLESTOP 1, default since 2026-11-20, user: "if the flipping occurs then stop and choose the lower. 2 low and
//     2 high at the same value is enough or within a small tolerance"): from round 4 on, if round r matches round r-2 AND round r-1
//     matches round r-3 (|dK| < AS_CYCTOLK 0.001, the same delta grid point, the same pixels; DEFAULT = K + delta only; with AS_CYCTOLA /
//     AS_CYCTOLT >= 0 also every |dA| < AS_CYCTOLA ADC and |dt| < AS_CYCTOLT ns, e.g. 0.1 / 0.01 = strict = the stop rule; the dev set
//     DECISIONS 110: strict misses the quadrant flip-flops whose A still move a few ADC) and rounds r, r-1 differ ("low != high": K by
//     >= AS_CYCTOLK or another delta point, or an A / t beyond a tolerance that is used),
//     the loop stops and keeps whichever of rounds r and r-1 has the lower
//     chi2/ndf of the K fit (a tie keeps r). Flag S<s>_2cycle_stop / Q<q>_2cycle_stop instead of _not_converged; `converged` stays
//     false (the stop rule was not met). Same test in the quadrant step. AS_CYCLESTOP 0 = no test (== 47ade9fe).
//     Stages (AS_STAGES 1): stage m fits the m brightest primaries (the others left out of sources and receivers), starting from
//     the previous stage's K, delta and times, m = 1..M. A_i free in sign. Lone source (M = 1): AS_LONEK1 0 (default again since
//     2026-11-15 ~10h, DECISIONS 90) = K fitted, as for M >= 2; 1 = K 1, delta 0 (DECISIONS 75, 87 (1), the library as built). Fewer
//     than 4 receivers: K 1, delta 0 (flag).
//     Order (AS_SEQCLEAN 1, DECISIONS 87 (3), 88): quadrant by quadrant, its SIABs in the order trigger SIAB first, then by brightest
//     primary; the 1st on the raw traces; after each one a PROVISIONAL quadrant fit (the joint fit of 4 below, one pass, the SIABs fitted
//     so far as the sources, the waiting SIABs left out) gives K_Q, delta_Q; the next SIAB is fitted on its traces cleaned of the earlier
//     SIABs' quadrant crosstalk x that K_Q (delayed delta_Q; a saturated primary's floor samples kept). Primaries stay chosen on the RAW
//     traces (DECISIONS 77). AS_SEQCLEAN 0 = every SIAB on the raw traces (R5, 2026-11-15 devset/).
//     AS_CLEANPRIM 1 (the user's order, 2026-11-18, DECISIONS 105; needs AS_SEQCLEAN 1, AS_SIGNALS 1, AS_PRIMRULE 1; THE DEFAULT since
//     2026-11-18 ~15h; 0 = as above):
//     per quadrant the 1st SIAB (trigger SIAB, else the brightest raw primary) is fitted on the raw traces with its raw primaries. Then,
//     while a candidate SIAB (one with raw primaries) is left: a provisional quadrant fit with EVERY other pixel of the quadrant as a
//     receiver (the candidates' pixels too, each with its own A_i, t_i; none left out as "waiting"; saturated pixels out as always), the
//     candidates' traces cleaned of the fitted SIABs' quadrant crosstalk x that K_Q (delayed delta_Q; saturated floor samples kept), their
//     primaries searched AGAIN on the cleaned traces (the same rule: cleaned amplitude > AS_PRIMADC, saturated (raw) always), and the
//     candidate with the brightest cleaned primary is fitted next on its cleaned traces (as above). A candidate without cleaned primaries
//     stays a candidate (searched again after the next SIAB); candidates still without primaries at the end are SIABs without primaries
//     (quadrant receivers; flag S<s>_no_primaries_after_cleaning). Steps 4 and 5 unchanged (user: "keep 4 and 5 as is").
//  4  Quadrant step (DECISIONS 80), per quadrant holding sources: receivers = its pixels receiving another SIAB's quadrant crosstalk,
//     data y_i - K_S Z_own,i(delta_S) (own SIAB part fixed), the same joint fit for K_Q, delta_Q (AS_DQMIN..AS_DQMAX = -2..+1 sample,
//     = -20..+10 ns), each with its own (A_i, t_i). With >= 2 source SIABs the sources' A, t are refit (FitSources on traces cleaned
//     of K_Q Z_Q, xs = K_S, xshift = delta_S FIXED); <= 5 rounds, the same stop rule. One extra SIAB pass afterwards only LOGS how far
//     K_S, delta_S would move (SIABFit::KafterQ). One source in the quadrant + AS_LONEK1 1: K_Q 1, delta_Q 0 (default 0: fitted). With >= 2 source SIABs
//     the step starts from the last provisional K_Q, delta_Q (AS_SEQCLEAN 1; else 1, 0).
//  5  Correction on the raw trace: primary of SIAB S: S's other sources x the fit's factor (delayed) + the other SIABs x K_Q;
//     non-primary of S: S's sources x K_S (delta_S) + the other SIABs x K_Q (delta_Q); pixel of a SIAB without primaries in a quadrant
//     with sources: x K_Q (delta_Q); other quadrants untouched (= applyMultiSIAB.C:30-34).
//  AS_SIGNALS 0 = the old K (applyMultiSIAB.C Kof: SIAB average of the non-sources, mode B only for >= 2 sources, K_Q from the SIABs
//  without sources, re-fit rounds for >= 2 source SIABs), the same arithmetic as applyMultiSIAB.C; with AS_PRIMRULE 0 and one source
//  SIAB this is applyMultiSIAB.C / pages_v5 exactly (regression R4).
//  Switchable cout (AS_VERBOSE): 1 = per event the trigger, primaries, per SIAB stage results, quadrant rounds, CHECK lines (closed-form
//  K == the full normal-matrix solve, also with AS_CHECK 1); 2 = every round of every stage.
// =====================================================================================
#ifndef CROSSTALK_REMOVAL_H
#define CROSSTALK_REMOVAL_H
#include "../multiprimary/fitNsource.h"     // fitN::FitSources, Src, CaseFor, SolveLinear; fit2p constants + Row; xtalk::Library
#include "IUtilities.h"                      // ExACT: IUtilities::GetMUSICPosition (trigger cell -> MUSIC)
#include "IPlotTools.h"                      // ExACT: IPlotTools::FindBin (camera bin: quadrants, touching pixels)
#include <vector>
#include <string>
#include <set>
#include <map>
#include <functional>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>                                   // strlen: Settings::Text (AS_WEAKADC)
#include <ctime>                                   // clock_gettime(CLOCK_THREAD_CPUTIME_ID): AS_MAXSEC

namespace xtr {
  const int    NPIX = fitN::kPixels, NS = fitN::kSamples, PPS = fitN::kPPS, NSIAB = NPIX/PPS;
  const double kADCperPE = fitN::kADCperPE;                            // nominal, only for the old rule's cut in PE (regression)
  const double kPedLo = 3000, kPedHi = 4100, kFlatADC = 3;             // applyMultiSIAB.C:174-175, scanAllSignal.C:99
  const double kResFirst = -50, kResLast = 700, kLateFirst = 50;       // fit window, ns after the earliest source (applyMultiSIAB.C:86)
  const int    kMinRecv = 4;                                           // fewest receivers / pixels for a K (applyMultiSIAB.C:88)
  const int    kTScan = 40; const double kTStep = 0.25;                // own-pulse time grid: +-40 x 0.25 ns (CrosstalkTemplates.h:142)
  const int    kMaxTPasses = 10;                                       // receivers' time passes per delay point
  const int    kMaxRefitOld = 5;                                       // AS_SIGNALS 0: re-fit rounds (applyMultiSIAB.C:91)
  enum Role { kPrimary = 0, kMate = 1, kQuad = 2, kOther = 3 };        // = applyMultiSIAB.C cls (kSrc, kMate, kQuad, kOther)
  inline const char* RoleName(int r){ static const char* n[4] = {"source", "SIAB", "quadrant", "other"}; return (r >= 0 && r < 4) ? n[r] : "?"; }

  // sky-up camera bin (= CameraOrientation.h CameraBin with ImagesSkyUp true): quadrant q = 2 (y/8) + x/8 (scanAllSignal.C:117)
  inline void CamBin(int p, int& x, int& y){ IPlotTools::FindBin(p, &x, &y); x = 15 - x; y = 15 - y; }
  inline int  QuadOf(int p){ int x, y; CamBin(p, x, y); return 2*(y/8) + x/8; }

  // ---------------- settings ----------------
  struct Settings {
    double primADC = 240, primFrac = 0.20;   // AS_PRIMADC, AS_PRIMFRAC (DECISIONS 77, 79)
    int    primRule = 1;                     // AS_PRIMRULE 1 = the PI's amplitude rule; 0 = old connected rule at cutADC (regression)
    double cutADC = 482;                     // AS_CUTADC, rule 0 only (482 ADC = 20 PE x 24.1, the multiprimary rule)
    int    signals = 1;                      // AS_SIGNALS 1 = joint K + own (A_i, t_i) in every pixel; 0 = old K (SIAB average)
    int    kSrc = 1;                         // AS_KSRC 1 = primaries enter the K sum with their fitted pulse removed; 0 = non-primaries only
    int    loneK1 = 0;                       // AS_LONEK1 0 = K fitted for a lone source (SIAB) / one-source quadrant as for >= 2 (default, DECISIONS 90); 1 = K 1, delta 0 (DECISIONS 87 (1), R5b)
    int    seqClean = 1;                     // AS_SEQCLEAN 1 = a quadrant's later SIAB fitted on traces cleaned of the earlier SIABs' quadrant crosstalk (DECISIONS 87 (3), 88); 0 = raw (R5)
    int    cleanPrim = 1;                    // AS_CLEANPRIM 1 (DEFAULT since 2026-11-18, user "go ahead and apply this correction") = the user's order (DECISIONS 105):
                                             //   provisional K_Q on every other pixel of the quadrant, later SIABs' primaries searched on the cleaned traces (header
                                             //   step 3); 0 = DECISIONS 88 (primaries raw, waiting SIABs left out; == 14689eb3, regression devset_v4regress0)
    int    trigRule = 0, trigFallback = 1;   // AS_TRIGRULE 0 = cell SIAB >= primADC (= the scan); 1 = cell MUSIC >= primADC; 2 = cell MUSIC >= trigThr.  AS_TRIGFALLBACK 1 (default, user 2026-11-24 "keep the fallback") = a cell that fails AS_TRIGRULE -> the brightest pixel's SIAB; 0 = no fallback: the cell's SIAB stays the trigger SIAB
    double trigThr = 460;                    // AS_TRIGTHR, ADC (rule 2)
    int    stages = 1;                       // AS_STAGES 1 = primaries added one by one; 0 = all at once
    double dSmin = -1, dSmax = 1, dQmin = -2, dQmax = 1, dStep = 0.1;   // AS_DSMIN/MAX, AS_DQMIN/MAX, AS_DSTEP (samples of 10 ns)
    int    maxRounds = 20, maxQRounds = 5;   // AS_MAXROUNDS (per stage), AS_MAXQROUNDS (quadrant step)
    double tolK = 0.001, tolA = 0.1, tolT = 0.01;   // AS_TOLK, AS_TOLA (ADC), AS_TOLT (ns)
    int    cycleStop = 1;                    // AS_CYCLESTOP 1 = stop a SIAB stage / quadrant step on a 2-cycle, keep the lower-chi2 round (header step 3); 0 = off (== 47ade9fe)
    double cycTolK = 0.001, cycTolA = -1, cycTolT = -1;      // AS_CYCTOLK, AS_CYCTOLA (ADC), AS_CYCTOLT (ns): "the same value" for the 2-cycle test; A, t < 0 = not
                                             //   compared (default: K + delta only, the user's "2 low and 2 high at the same value"; 0.1 / 0.01 = strict, = the stop rule)
    int    pedRange = 0;                     // AS_PEDRANGE 0 = every pixel with 512 samples is readable, no pedestal range (DECISIONS 100, user 2026-11-17);
                                             //   1 = readable only if the pedestal is kPedLo-kPedHi (3000-4100 ADC), the rule of every run up to 2026-11-17 (regression)
    double maxSec = 0;                       // AS_MAXSEC: CPU-time allowance per event, seconds of this thread's CPU (0 = no limit, the default: results
                                             //   unchanged). Over it, the fit stops at the next round: Result ok = false, why = "time_limit", corrected = raw
                                             //   (user 2026-11-17, CorrectedData: "no more then 10 seconds ... stops before big HLED events take up to much time")
    int    satFallback = 2;                  // AS_SATFALLBACK 2 (DEFAULT; 2 = also floor runs >= 5 -> 4 -> 3, user 2026-11-20 "yes 4 then 3"; 1 = runs 1-4 only; user 2026-11-20: "when a template does not exist for an event like 4 saturated
                                             //   bins instead of 3 then it should fall back to 3 ... That should be logged"): a saturated source whose
                                             //   floor-run template is missing takes the next lower run the library has (fitN::SatCaseFor, fitNsource.h);
                                             //   flag P<pix>_satrun<n>_used<m>. 0 = no fallback (no crosstalk predicted from that source; == 58d940ac)
    double weakADC = 0;                      // AS_WEAKADC (2026-11-27, DECISIONS 121): > 0 and < primADC = the PI rule's primary threshold becomes weakADC;
                                             //   the new (weak) primaries take cases 7/8 from AS_WEAKLIB (header step 2); the trigger test stays at primADC. 0 = off
    bool   WeakOn() const { return weakADC > 0 && weakADC < primADC; }
    double PrimThr() const { return WeakOn() ? weakADC : primADC; }
    int    verbose = 0, check = 0;           // AS_VERBOSE 0/1/2, AS_CHECK 1 = closed-form K vs the full normal matrix (always at verbose >= 1)
    static double Env(const char* k, double d){ const char* v = getenv(k); return (v && *v) ? atof(v) : d; }
    static Settings FromEnv(){ Settings s;
      s.primADC = Env("AS_PRIMADC", s.primADC); s.primFrac = Env("AS_PRIMFRAC", s.primFrac); s.primRule = (int)Env("AS_PRIMRULE", s.primRule);
      s.cutADC = Env("AS_CUTADC", s.cutADC); s.signals = (int)Env("AS_SIGNALS", s.signals); s.kSrc = (int)Env("AS_KSRC", s.kSrc);
      s.loneK1 = (int)Env("AS_LONEK1", s.loneK1); s.seqClean = (int)Env("AS_SEQCLEAN", s.seqClean); s.cleanPrim = (int)Env("AS_CLEANPRIM", s.cleanPrim); s.trigRule = (int)Env("AS_TRIGRULE", s.trigRule); s.trigThr = Env("AS_TRIGTHR", s.trigThr); s.trigFallback = (int)Env("AS_TRIGFALLBACK", s.trigFallback);
      s.stages = (int)Env("AS_STAGES", s.stages); s.dSmin = Env("AS_DSMIN", s.dSmin); s.dSmax = Env("AS_DSMAX", s.dSmax);
      s.dQmin = Env("AS_DQMIN", s.dQmin); s.dQmax = Env("AS_DQMAX", s.dQmax); s.dStep = Env("AS_DSTEP", s.dStep);
      s.maxRounds = (int)Env("AS_MAXROUNDS", s.maxRounds); s.maxQRounds = (int)Env("AS_MAXQROUNDS", s.maxQRounds);
      s.tolK = Env("AS_TOLK", s.tolK); s.tolA = Env("AS_TOLA", s.tolA); s.tolT = Env("AS_TOLT", s.tolT);
      s.cycleStop = (int)Env("AS_CYCLESTOP", s.cycleStop); s.cycTolK = Env("AS_CYCTOLK", s.cycTolK); s.cycTolA = Env("AS_CYCTOLA", s.cycTolA); s.cycTolT = Env("AS_CYCTOLT", s.cycTolT);
      s.pedRange = (int)Env("AS_PEDRANGE", s.pedRange); s.maxSec = Env("AS_MAXSEC", s.maxSec); s.satFallback = (int)Env("AS_SATFALLBACK", s.satFallback);
      s.verbose = (int)Env("AS_VERBOSE", s.verbose); s.check = (int)Env("AS_CHECK", s.check); s.weakADC = Env("AS_WEAKADC", s.weakADC); return s; }
    std::string Text() const { char b[1024];
      snprintf(b, sizeof b, "AS_PRIMRULE %d AS_PRIMADC %g AS_PRIMFRAC %g AS_CUTADC %g AS_SIGNALS %d AS_KSRC %d AS_LONEK1 %d AS_SEQCLEAN %d AS_TRIGRULE %d AS_TRIGTHR %g "
               "AS_STAGES %d AS_DSMIN %g AS_DSMAX %g AS_DQMIN %g AS_DQMAX %g AS_DSTEP %g AS_MAXROUNDS %d AS_MAXQROUNDS %d AS_TOLK %g AS_TOLA %g AS_TOLT %g AS_PEDRANGE %d AS_MAXSEC %g AS_CLEANPRIM %d AS_SATFALLBACK %d "
               "AS_CYCLESTOP %d AS_CYCTOLK %g AS_CYCTOLA %g AS_CYCTOLT %g AS_TRIGFALLBACK %d",
               primRule, primADC, primFrac, cutADC, signals, kSrc, loneK1, seqClean, trigRule, trigThr, stages, dSmin, dSmax, dQmin, dQmax, dStep,
               maxRounds, maxQRounds, tolK, tolA, tolT, pedRange, maxSec, cleanPrim, satFallback, cycleStop, cycTolK, cycTolA, cycTolT, trigFallback);
      if(WeakOn()){ const size_t l = strlen(b); const char* w = getenv("AS_WEAKLIB"); snprintf(b + l, sizeof b - l, " AS_WEAKADC %g AS_WEAKLIB %s", weakADC, w && *w ? w : "(unset)"); }
      return b; }                            // switch off: the text before exactly
  };

  // ---------------- results ----------------
  // a K fit (SIAB K_S or quadrant K_Q): the new joint fit (AS_SIGNALS 1) or the old SIAB average (AS_SIGNALS 0, Kof)
  struct KFit {
    double K = NAN, Kerr = NAN, d = 0; int g = 0;           // K, its error (x sqrt(max(1, chi2/ndf))), delay d = g x step (samples)
    double chi2 = NAN; int ndf = 0;                          // weighted chi2 of the joint fit at the chosen delay (new) / chi2_K per point (old)
    int nRecv = 0, nFree = 0;                                // receivers, of them with a free own signal (new)
    bool fixed = false, fitted = false, dEdge = false;      // fixed: K 1, delta 0 not fitted; dEdge: delay at the grid end
    int nTEdge = 0;                                          // free receivers whose time stayed at the +-10 ns grid end
    std::vector<double> gD, gK, gChi;                        // the delay grid: d, K, chi2/ndf at each point
    double checkK = NAN;                                     // the full normal-matrix solve (CHECK)
    // old method (Kof) only
    double Klate = NAN, dSig = NAN, sigAvg = NAN, rB = NAN, r1 = NAN, rK = NAN, chK = NAN; int nAvg = 0, nS = 0;
    std::vector<int> used; std::vector<double> avgY, avgZ;
  };
  struct Pixel {
    int pix = -1, siab = -1, quad = -1, role = kOther;
    bool present = false, ok = false, use = false, sat = false;    // 512 samples; readable; not flat; raw min 230-250 <= 1 ADC
    double ped = 0, rms = 0, yRaw = NAN;                            // pedestal (0-99), its rms, raw clipped amplitude (ADC)
    bool primary = false; int order = -1;                           // a primary; its order in its SIAB (0 = brightest)
    double A = NAN, t = NAN, Aerr = NAN, corrKA = NAN, Aclip = NAN; // own signal: A (ADC; saturated NAN, Aclip = raw clipped), t (ns; saturated = t_half)
    int fitStep = 0;                                                // where A, t come from: 0 none, 1 sources' fit, 2 SIAB joint fit, 3 quadrant joint fit
    double scaleOwn = 0, delayOwn = 0, scaleQ = 0, delayQ = 0;      // the factors and delays (samples) the correction used
    int nOwn = 0, nQ = 0, floorKept = 0;                            // crosstalk terms from its own SIAB / other SIABs; floor samples kept
    std::vector<double> xOwn, xQ;                                   // crosstalk subtracted (signal polarity, ADC, scaled + delayed; empty = none)
  };
  struct SIABFit {
    int siab = -1, quad = -1, order = 0; bool trigger = false;
    std::vector<int> prim; std::vector<double> primADC;            // primaries, brightest first, and their raw amplitude (ADC; AS_CLEANPRIM 1, SIABs after
                                                                    //   the quadrant's 1st: the amplitude on the cleaned traces the search used)
    std::vector<int> mates;                                         // the SIAB's other pixels
    fitN::Result F;                                                 // the primaries' joint fit (fitNsource.h) the correction uses
    KFit K; double Kfirst = NAN, tref = 0;                          // K_S, delta_S; K of the first round; time origin of the window (ns)
    int stages = 0, rounds = 0; bool converged = false, applyK = false;
    bool cycled = false; int cycleKept = 0;                         // AS_CYCLESTOP: the last stage stopped on a 2-cycle; the round kept (in that stage)
    std::vector<double> stageK, stageD; std::vector<int> stageRounds; std::vector<char> stageConv, stageCycle;   // per stage
    double KafterQ = NAN, dAfterQ = NAN;                            // logged: one SIAB pass after the quadrant step (K_S, delta_S fixed)
    std::vector<int> cleanOf; double cleanK = NAN, cleanD = 0; bool cleanFixed = false;   // AS_SEQCLEAN 1: fitted on traces cleaned of these SIABs' quadrant crosstalk x cleanK (delayed cleanD)
    fitN::Result Fraw; KFit Kraw; double scQused = 1, dQused = 0; int floorDropped = 0;   // AS_SIGNALS 0 (as applyMultiSIAB.C)
    std::vector<std::string> hist;
  };
  struct QuadFit {
    int q = -1; std::vector<int> fits;                              // indices into Result::siabs
    KFit K; bool applied = false, fallback = false, converged = true; double scQ = 1, dQ = 0, tref = 0;
    int nSrc = 0, rounds = 0; std::vector<std::string> hist;
    bool cycled = false; int cycleKept = 0;                         // AS_CYCLESTOP: the quadrant step stopped on a 2-cycle; the round kept
    int nIn = 0;                                                   // the first nIn of fits are in the quadrant terms (RebuildQ); the others still wait for their fit
    std::vector<double> provK, provD; std::vector<char> provFixed;  // AS_SEQCLEAN 1: provisional K_Q, delta_Q after the 1st, 2nd, ... SIAB (cleaning of the next one)
  };
  struct Result {
    bool ok = false; std::string why; Settings set;
    std::vector<double> corrected;                                  // NPIX x NS, raw polarity ADC
    std::vector<Pixel> pix; std::vector<SIABFit> siabs; std::vector<QuadFit> quads;
    int nroi = 0, trigCell = -1, trigSIAB = -1, trigFallback = 0, brightest = -1, trigKept = 0; double cellBest = NAN;   // trigKept: AS_TRIGFALLBACK 0 kept a cell that failed AS_TRIGRULE
    std::vector<int> roi;
    int nPrim = 0, nSat = 0, nWeak = 0;                            // nWeak: weak primaries (AS_WEAKADC, header step 2)
    std::vector<int> lostSIABs;                                    // AS_CLEANPRIM 1: SIABs with raw primaries but none on the cleaned traces
    std::string Flags() const { std::string f; auto add = [&](const std::string& a){ if(!f.empty()) f += ","; f += a; };
      if(!ok) add("not_ok:" + why); if(trigFallback) add(trigFallback == 1 ? "trig_fallback1" : "trig_fallback2"); if(trigKept) add("trig_cell_kept_no_fallback");
      if(ok && siabs.empty()) add("no_primaries"); if(nWeak) add("weak_primaries_" + std::to_string(nWeak));
      for(const SIABFit& S : siabs){ if(S.cycled) add("S" + std::to_string(S.siab) + "_2cycle_stop"); else if(!S.converged) add("S" + std::to_string(S.siab) + "_not_converged");
        if(S.K.dEdge) add("S" + std::to_string(S.siab) + "_dS_edge"); if(S.K.fixed && S.prim.size() > 1) add("S" + std::to_string(S.siab) + "_K_not_fitted");
        const std::string ff = S.F.Flags(); if(ff != "ok") add("S" + std::to_string(S.siab) + ":" + ff); }
      for(const QuadFit& Q : quads){ if(Q.cycled) add("Q" + std::to_string(Q.q) + "_2cycle_stop"); else if(!Q.converged) add("Q" + std::to_string(Q.q) + "_not_converged"); if(Q.K.dEdge) add("Q" + std::to_string(Q.q) + "_dQ_edge");
        if(Q.fallback) add("Q" + std::to_string(Q.q) + "_KQ_from_source_SIABs"); }
      for(int s : lostSIABs) add("S" + std::to_string(s) + "_no_primaries_after_cleaning");
      // AS_SATFALLBACK (2026-11-20): saturated primary whose floor-run template is missing -> fitted with a lower run's template.
      // P<pix>_satrun<n>_used<m>: n = measured floor run, m = the run used. Tally: satfallback/tally_satfallback.sh
      for(const SIABFit& S : siabs) for(const fitN::Src& q : S.F.s) if(q.sat && q.caseM >= 0 && q.caseM != xtalk::Library::SatCase(q.nFloor))
        add("P" + std::to_string(q.pix) + "_satrun" + std::to_string(q.nFloor) + "_used" + std::to_string(q.caseM - xtalk::kSatRun1 + 1));
      return f.empty() ? std::string("ok") : f; }
  };

  // how a SIAB stage / quadrant step ended: the stop rule met, stopped on a 2-cycle (AS_CYCLESTOP), or the round cap
  inline const char* StopText(bool converged, bool cycled){ return converged ? "converged" : cycled ? "2-cycle stop" : "NOT converged"; }

  // ---------------- internals ----------------
  struct Term { int pix, cs; double origin, A; const std::vector<float>* T; bool lin; };
  // one term at time tns: = xtalk::Library::Predict(pix, cs, receiver, tns, origin, A) (CrosstalkTemplates.h:116-118), same arithmetic
  inline double TermAt(const Term& x, double tns){ const double v = xtalk::Interp(*x.T, tns - x.origin); return x.lin ? x.A*v : v; }

  // one receiver of a joint fit (window samples w = n - n0)
  struct Recv {
    int pix = -1; bool freeA = false; double w = 1;
    std::vector<double> d; double dd = 0;                   // data (fixed parts removed), <d,d>
    std::vector<std::vector<double>> Z;                     // predicted crosstalk at K = 1, one row per delay point of the Z grid
    const std::vector<float>* P = nullptr; int k0 = 0; double tStart = NAN;   // own-pulse template, grid centre sample, start time
    std::vector<std::vector<double>> Pg; std::vector<double> PPg, Pdg;        // P at the 81 grid times, <P,P>, <P,d> there
    double A = NAN, t = NAN, Aerr = NAN, corrKA = NAN; bool tEdge = false;   // results at the chosen delay
  };

  // AS_MAXSEC: the event ran out of its CPU-time allowance (thrown by Work::CheckTime at a fit round, caught in Model::Run)
  struct TimeUp {};
  inline double ThreadCPUSeconds(){ timespec ts; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts); return ts.tv_sec + 1e-9*ts.tv_nsec; }

  class Work {
  public:
    Work(xtalk::Library& l, const Settings& s, Result& r) : lib(l), S(s), R(r) { cpu0 = ThreadCPUSeconds(); }
    xtalk::Library& lib; const Settings& S; Result& R;
    double cpu0 = 0;                                         // this thread's CPU time when the event started (AS_MAXSEC)
    void CheckTime() const { if(S.maxSec > 0 && ThreadCPUSeconds() - cpu0 > S.maxSec) throw TimeUp(); }
    std::vector<double> raw, ped, rms, y, pe; std::vector<char> present, ok, use, sat;
    std::vector<char> weak;                                  // AS_WEAKADC: pixel is a weak primary of its SIAB's current primary list (MarkWeak)
    std::vector<std::vector<int>> quadPix;
    std::vector<std::vector<Term>> tOwn, tQ; std::vector<std::vector<double>> zOwn, zQ; std::vector<int> nOwn, nQt;
    std::vector<int> siabFit;                                // SIAB -> index into R.siabs (-1 = no primaries)
    std::vector<int> k0Fix;                                  // a free receiver's time-grid centre, found once per stage / quadrant step (-1 = not yet)
    int gS0 = 0, gS1 = 0, gQ0 = 0, gQ1 = 0;                  // delay grid indices (d = g x dStep)
    using YFn = std::function<double(int,int)>;

    // ---- 0. pixels: pedestal, rms, raw amplitude (applyMultiSIAB.C:173-179, scanAllSignal.C:259-264) ----
    void Prep(){
      ped.assign(NPIX, 0); rms.assign(NPIX, 0); y.assign(NPIX, -1e9); pe.assign(NPIX, -1e9); ok.assign(NPIX, 0); use.assign(NPIX, 0); sat.assign(NPIX, 0);
      quadPix.assign(4, {}); for(int p = 0; p < NPIX; p++) quadPix[QuadOf(p)].push_back(p);
      tOwn.assign(NPIX, {}); tQ.assign(NPIX, {}); zOwn.assign(NPIX, {}); zQ.assign(NPIX, {}); nOwn.assign(NPIX, 0); nQt.assign(NPIX, 0);
      siabFit.assign(NSIAB, -1); k0Fix.assign(NPIX, -1); weak.assign(NPIX, 0);
      gS0 = (int)lround(S.dSmin/S.dStep); gS1 = (int)lround(S.dSmax/S.dStep); gQ0 = (int)lround(S.dQmin/S.dStep); gQ1 = (int)lround(S.dQmax/S.dStep);
      R.pix.assign(NPIX, Pixel());
      for(int c = 0; c < NPIX; c++){ Pixel& P = R.pix[c]; P.pix = c; P.siab = c/PPS; P.quad = QuadOf(c); P.present = present[c];
        if(!present[c]) continue; const double* r = &raw[c*NS]; double s = 0; for(int n = 0; n <= 99; n++) s += r[n]; const double p = s/100;
        if(S.pedRange && (p < kPedLo || p > kPedHi)) continue;           // AS_PEDRANGE 1 only (DECISIONS 100)
        double v = 0; for(int n = 0; n <= 99; n++) v += (r[n]-p)*(r[n]-p);
        ped[c] = p; rms[c] = sqrt(v/100); ok[c] = 1; use[c] = rms[c] >= kFlatADC;
        const double mn = *std::min_element(r + fit2p::kW0, r + fit2p::kW1 + 1); y[c] = p - mn;
        if(use[c]){ pe[c] = (p - mn)/kADCperPE; sat[c] = mn <= fit2p::kFloorADC; }
        P.ok = ok[c]; P.use = use[c]; P.sat = sat[c]; P.ped = ped[c]; P.rms = rms[c]; P.yRaw = y[c]; } }

    // ---- 1. trigger cell -> trigger SIAB (scanAllSignal.C TriggerOf + AS_TRIGRULE) ----
    void Trigger(const std::vector<Int_t>& roi){
      R.roi = roi; R.nroi = roi.size();
      int top = -1; for(int c = 0; c < NPIX; c++) if(use[c] && (top < 0 || y[c] > y[top])) top = c; R.brightest = top;
      bool valid = !roi.empty() && roi.size() <= 2; for(int v : roi) if(v < 0 || v > 31) valid = false;
      if(!valid){ R.trigFallback = 1; R.trigSIAB = top >= 0 ? top/PPS : -1; return; }
      std::set<int> cells(roi.begin(), roi.end());
      for(int cell : cells){ const int m = IUtilities::GetMUSICPosition(cell); double b = -1e9;
        for(int c = 8*m; c < 8*m + 8; c++) if(c >= 0 && c < NPIX && use[c]) b = std::max(b, y[c]);
        if(R.trigCell < 0 || b > R.cellBest){ R.trigCell = cell; R.cellBest = b; } }
      R.trigSIAB = IUtilities::GetMUSICPosition(R.trigCell)/2;          // MUSIC m = pixels 8m..8m+7, SIAB = pixel/16 = m/2
      double sb = -1e9; for(int c = PPS*R.trigSIAB; c < PPS*(R.trigSIAB + 1); c++) if(use[c]) sb = std::max(sb, y[c]);
      const bool pass = S.trigRule == 1 ? R.cellBest >= S.primADC : S.trigRule == 2 ? R.cellBest >= S.trigThr : sb >= S.primADC;
      if(!pass){ if(S.trigFallback){ R.trigFallback = 2; R.trigSIAB = top >= 0 ? top/PPS : -1; } else R.trigKept = 1; } }   // AS_TRIGFALLBACK 0: the cell's SIAB stays

    // ---- 2. primaries ----
    void AddSIAB(int s, const std::vector<int>& P){
      SIABFit Sf; Sf.siab = s; Sf.quad = QuadOf(s*PPS); Sf.trigger = s == R.trigSIAB; Sf.prim = P;
      for(int c : P) Sf.primADC.push_back(y[c]);
      for(int c = s*PPS; c < (s + 1)*PPS; c++) if(std::find(P.begin(), P.end(), c) == P.end()) Sf.mates.push_back(c);
      R.siabs.push_back(Sf); MarkWeak(Sf); }
    // AS_WEAKADC (header step 2): the weak marks of SIAB Sf's pixels from its primary list: unsaturated and the search amplitude
    // (primADC, raw or cleaned) below AS_PRIMADC. PI rule only; switch off: no pixel weak (== the model before)
    void MarkWeak(const SIABFit& Sf){ for(int c = Sf.siab*PPS; c < (Sf.siab + 1)*PPS; c++) weak[c] = 0;
      if(!S.WeakOn() || S.primRule != 1) return;
      for(size_t i = 0; i < Sf.prim.size() && i < Sf.primADC.size(); i++){ const int c = Sf.prim[i]; weak[c] = !sat[c] && Sf.primADC[i] < S.primADC; } }
    // the PI's rule (scanAllSignal.C ClassifyPI) for SIAB s on the amplitudes yv (the raw y; AS_CLEANPRIM 1: the cleaned amplitudes);
    // saturated = sat[] from the RAW trace in both cases; primaries brightest first
    std::vector<int> PrimariesOf(int s, const std::vector<double>& yv) const { std::vector<int> P;
      if(s == R.trigSIAB){ int t = -1; for(int c = PPS*s; c < PPS*(s + 1); c++) if(use[c] && (t < 0 || yv[c] > yv[t])) t = c;
        if(t >= 0 && yv[t] >= S.PrimThr()) for(int c = PPS*s; c < PPS*(s + 1); c++) if(use[c] && (c == t || sat[c] || (yv[c] > S.primFrac*yv[t] && yv[c] >= S.PrimThr()))) P.push_back(c); }
      else for(int c = PPS*s; c < PPS*(s + 1); c++) if(use[c] && (sat[c] || yv[c] > S.PrimThr())) P.push_back(c);   // PrimThr = AS_PRIMADC, or AS_WEAKADC when on
      std::stable_sort(P.begin(), P.end(), [&](int a, int b){ return yv[a] > yv[b]; });
      return P; }
    // SIABs: trigger first, then by brightest primary
    void PrimariesPI(){
      std::vector<std::pair<double, std::vector<int>>> per(NSIAB);
      for(int s = 0; s < NSIAB; s++){ const std::vector<int> P = PrimariesOf(s, y); per[s] = {P.empty() ? -1e300 : y[P[0]], P}; }
      std::vector<int> order; for(int s = 0; s < NSIAB; s++) if(!per[s].second.empty()) order.push_back(s);
      std::stable_sort(order.begin(), order.end(), [&](int a, int b){ const bool ta = a == R.trigSIAB, tb = b == R.trigSIAB;
        if(ta != tb) return ta; return per[a].first > per[b].first; });
      for(int s : order) AddSIAB(s, per[s].second); }
    // the old rule (AS_PRIMRULE 0, regression): applyMultiSIAB.C:344-354 + SourcesIn :250-258 (cut in PE as there), no search
    void PrimariesOld(){
      const double SECPE = S.cutADC == 482 ? 20.0 : S.cutADC/kADCperPE;
      std::vector<std::pair<double,int>> qOrder;
      for(int q = 0; q < 4; q++){ int b = -1; for(int c : quadPix[q]) if(use[c] && (b < 0 || pe[c] > pe[b])) b = c; if(b >= 0 && pe[b] >= SECPE) qOrder.push_back({pe[b], q}); }
      std::sort(qOrder.begin(), qOrder.end(), [](const std::pair<double,int>& a, const std::pair<double,int>& b){ return a.first > b.first; });
      for(auto& qo : qOrder){ int b = -1; for(int c : quadPix[qo.second]) if(use[c] && (b < 0 || pe[c] > pe[b])) b = c;
        const int siab = b/PPS; std::vector<char> in(NPIX, 0); std::vector<int> cand;
        for(int c = 0; c < NPIX; c++){ if(c == b || pe[c] < SECPE) continue; if(c/PPS == siab) cand.push_back(c); }
        std::vector<int> cluster = {b}; in[b] = 1;
        for(size_t k = 0; k < cluster.size(); k++){ int x0, y0; CamBin(cluster[k], x0, y0);
          for(int c : cand){ if(in[c]) continue; int x, yy; CamBin(c, x, yy); if(std::abs(x - x0) <= 1 && std::abs(yy - y0) <= 1){ in[c] = 1; cluster.push_back(c); } } }
        std::vector<int> sec; for(int c : cand) if(in[c]) sec.push_back(c);
        std::sort(sec.begin(), sec.end(), [&](int a, int bb){ return pe[a] > pe[bb]; });
        std::vector<int> src(1, b); for(int c : sec) src.push_back(c);
        AddSIAB(siab, src);
        R.siabs.back().primADC.clear(); for(int c : src) R.siabs.back().primADC.push_back(pe[c]*kADCperPE); } }

    // ---- prediction terms (applyMultiSIAB.C AddTerms :188-192, zDelOf :194-196, same arithmetic) ----
    int AddTerms(const fitN::Result& F, int c, std::vector<Term>& tt, std::vector<double>& z){ int m = 0;
      for(const fitN::Src& s : F.s){ if(s.pix == c) continue; const int cs = fitN::CaseFor(s, c); const std::vector<float>* T = fit2p::Row(lib, s.pix, cs, c); if(!T) continue; m++;
        Term x{s.pix, cs, s.Origin(), s.Apred(), T, xtalk::Library::LinearCase(cs)}; tt.push_back(x);
        for(int n = 0; n < NS; n++) z[n] += TermAt(x, 10.0*n); }
      return m; }
    double ZDel(const std::vector<double>& z, const std::vector<Term>& tt, int n, double d) const {
      if(z.empty()) return 0.0; if(d == 0) return z[n];
      double v = 0; for(const Term& x : tt) v += TermAt(x, 10.0*n - 10.0*d); return v; }
    fitN::Src MakeSrc(int pix) const {                        // = fitN::MakeSrc on the raw trace (fitNsource.h:99-101)
      fitN::Src q; q.pix = pix; q.ped = ped[pix]; q.rms = rms[pix]; const double* r = &raw[pix*NS];
      const int kmin = std::min_element(r + fit2p::kW0, r + fit2p::kW1 + 1) - r; q.sat = r[kmin] <= fit2p::kFloorADC; q.k0 = kmin;
      q.weak = weak[pix]; return q; }                         // AS_WEAKADC: cases 7/8 (fitNsource.h)
    std::vector<fitN::Src> Init(const std::vector<int>& src) const { std::vector<fitN::Src> v; for(int p : src) v.push_back(MakeSrc(p)); return v; }
    double TrefOf(const fitN::Result& F) const { double t = 1e300; for(const fitN::Src& s : F.s) t = std::min(t, s.sat ? s.thalf : 10.0*s.k0); return t; }
    void Window(double tref, int& n0, int& nw) const { n0 = -1; int n1 = -1;
      for(int n = 0; n < NS; n++){ const double u = 10.0*n - tref; if(u < kResFirst || u > kResLast) continue; if(n0 < 0) n0 = n; n1 = n; }
      nw = n0 < 0 ? 0 : n1 - n0 + 1; if(n0 < 0) n0 = 0; }
    static int IndexIn(const std::vector<int>& v, int c){ for(size_t i = 0; i < v.size(); i++) if(v[i] == c) return i; return -1; }
    static int SrcIndex(const fitN::Result& F, int c){ for(size_t i = 0; i < F.s.size(); i++) if(F.s[i].pix == c) return i; return -1; }

    // =====================================================================================
    //  the joint fit (AS_SIGNALS 1): K, delay and every free receiver's (A_i, t_i)
    // =====================================================================================
    // a receiver: dfull = its data on all samples (fixed parts removed); z, tt = its crosstalk terms at K = 1; Z rows on delays zg0..zg1.
    // free: k0 = largest dfull - K0 Z(d0) in 230-250 (first), the own-pulse table on the 81 grid times around 10 k0.
    Recv MakeRecv(int c, bool freeA, const std::vector<double>& dfull, const std::vector<double>& z, const std::vector<Term>& tt,
                  int n0, int nw, int zg0, int zg1, double K0, double d0, double tStart){
      Recv r; r.pix = c; r.freeA = freeA; r.w = 1.0/pow(std::max(1.0, rms[c]), 2);
      r.d.assign(dfull.begin() + n0, dfull.begin() + n0 + nw); for(double v : r.d) r.dd += v*v;
      for(int g = zg0; g <= zg1; g++){ std::vector<double> Zv(nw); const double dd = S.dStep*g; for(int w = 0; w < nw; w++) Zv[w] = ZDel(z, tt, n0 + w, dd); r.Z.push_back(Zv); }
      if(!freeA) return r;
      r.P = lib.Primary(c); if(!r.P){ r.freeA = false; if(S.verbose) printf("  xtr: no own-pulse template for P%d, its own signal not fitted\n", c); return r; }
      // grid centre: found at the first round of a stage / of the quadrant step, then kept (re-finding it every round let noise-only
      // pixels jump between two peaks 120 ns apart, so the rounds never converged - first test 2026-11-14)
      if(k0Fix[c] < 0){ int kb = fit2p::kW0; double best = -1e300;
        for(int n = fit2p::kW0; n <= fit2p::kW1; n++){ const double v = dfull[n] - K0*ZDel(z, tt, n, d0); if(v > best){ best = v; kb = n; } }
        k0Fix[c] = kb; }
      const int k0 = k0Fix[c]; r.k0 = k0; r.tStart = tStart; const int NG = 2*kTScan + 1;
      r.Pg.assign(NG, std::vector<double>(nw)); r.PPg.assign(NG, 0); r.Pdg.assign(NG, 0);
      for(int gi = 0; gi < NG; gi++){ const double t = 10.0*k0 + kTStep*(gi - kTScan);
        for(int w = 0; w < nw; w++){ const double p = xtalk::Interp(*r.P, 10.0*(n0 + w) - t); r.Pg[gi][w] = p; r.PPg[gi] += p*p; r.Pdg[gi] += p*r.d[w]; } }
      return r; }

    // The fit. Z rows cover delays zg0.., the search g0..g1 (fixK: only d = 0, K = 1). For each delay: receivers' times in turn on
    // FitPrimary's grid + parabola with K re-solved; lowest chi2 over the delays (ties: smaller |g|, as Kof). Results into rv and K.
    KFit JointK(std::vector<Recv>& rv, int n0, int nw, int zg0, int g0, int g1, bool fixK, const char* who){
      KFit K; const int nr = rv.size(), NG = 2*kTScan + 1; K.nRecv = nr; for(auto& r : rv) K.nFree += r.freeA; K.fixed = fixK;
      if(fixK){ g0 = g1 = 0; }
      std::vector<double> tCur(nr), PPc(nr), Pdc(nr), PZc(nr), ZZ(nr), dZ(nr), a(nr), b(nr), c(nr); std::vector<char> edge(nr, 0);
      std::vector<std::vector<double>> PZg(nr, std::vector<double>(NG, 0));
      auto Products = [&](int i, int k, double t){ const Recv& r = rv[i]; double PP = 0, Pd = 0, PZ = 0;
        for(int w = 0; w < nw; w++){ const double p = xtalk::Interp(*r.P, 10.0*(n0 + w) - t); PP += p*p; Pd += p*r.d[w]; PZ += p*r.Z[k][w]; }
        PPc[i] = PP; Pdc[i] = Pd; PZc[i] = PZ; };
      auto ABC = [&](int i){ const Recv& r = rv[i];
        if(r.freeA && PPc[i] > 0){ a[i] = r.w*(ZZ[i] - PZc[i]*PZc[i]/PPc[i]); b[i] = r.w*(dZ[i] - Pdc[i]*PZc[i]/PPc[i]); c[i] = r.w*(r.dd - Pdc[i]*Pdc[i]/PPc[i]); }
        else { a[i] = r.w*ZZ[i]; b[i] = r.w*dZ[i]; c[i] = r.w*r.dd; } };
      auto Chi = [&](double As, double Bs, double Cs){ return fixK ? Cs - 2*Bs + As : (As > 0 ? Cs - Bs*Bs/As : 1e300); };
      double best = 1e300; int gBest = 0; double Abest = 0;
      std::vector<double> tB(nr), PPB(nr), PdB(nr), PZB(nr); std::vector<char> eB(nr, 0); double chiB = NAN;
      const int ndf = nr*nw - 2*K.nFree - (fixK ? 0 : 2);
      for(int g = g0; g <= g1; g++){ const int k = g - zg0;
        for(int i = 0; i < nr; i++){ Recv& r = rv[i]; ZZ[i] = dZ[i] = 0;
          for(int w = 0; w < nw; w++){ ZZ[i] += r.Z[k][w]*r.Z[k][w]; dZ[i] += r.d[w]*r.Z[k][w]; }
          if(r.freeA){ for(int gi = 0; gi < NG; gi++){ double s = 0; for(int w = 0; w < nw; w++) s += r.Pg[gi][w]*r.Z[k][w]; PZg[i][gi] = s; }
            const double c0 = 10.0*r.k0; tCur[i] = (std::isfinite(r.tStart) && fabs(r.tStart - c0) <= kTScan*kTStep) ? r.tStart : c0;
            Products(i, k, tCur[i]); edge[i] = 0; }
          ABC(i); }
        auto Sums = [&](double& As, double& Bs, double& Cs){ As = Bs = Cs = 0; for(int i = 0; i < nr; i++){ As += a[i]; Bs += b[i]; Cs += c[i]; } };
        double As, Bs, Cs; Sums(As, Bs, Cs);
        for(int pass = 1; pass <= kMaxTPasses && K.nFree; pass++){ double moved = 0;
          for(int i = 0; i < nr; i++){ Recv& r = rv[i]; if(!r.freeA) continue;
            As -= a[i]; Bs -= b[i]; Cs -= c[i];
            std::vector<double> ch(NG); int ib = 0; double cb = 1e300; const double c0 = 10.0*r.k0;
            for(int gi = 0; gi < NG; gi++){ PPc[i] = r.PPg[gi]; Pdc[i] = r.Pdg[gi]; PZc[i] = PZg[i][gi]; ABC(i);
              ch[gi] = Chi(As + a[i], Bs + b[i], Cs + c[i]); if(ch[gi] < cb){ cb = ch[gi]; ib = gi; } }
            double tn = c0 + kTStep*(ib - kTScan); edge[i] = 0;
            if(ib > 0 && ib < NG - 1){ const double den = ch[ib-1] - 2*ch[ib] + ch[ib+1]; if(den > 0) tn += kTStep*0.5*(ch[ib-1] - ch[ib+1])/den; }   // FitPrimary's parabola
            else edge[i] = 1;
            Products(i, k, tn); ABC(i); moved = std::max(moved, fabs(tn - tCur[i])); tCur[i] = tn;
            As += a[i]; Bs += b[i]; Cs += c[i]; }
          Sums(As, Bs, Cs);
          if(moved < S.tolT) break; }
        const double chi2 = Chi(As, Bs, Cs), Kx = fixK ? 1.0 : (As > 0 ? Bs/As : NAN);
        K.gD.push_back(S.dStep*g); K.gK.push_back(Kx); K.gChi.push_back(ndf > 0 ? chi2/ndf : NAN);
        if(std::isfinite(Kx) && (chi2 < best || (chi2 == best && std::abs(g) < std::abs(gBest)))){ best = chi2; gBest = g; Abest = As; chiB = chi2;
          tB = tCur; PPB = PPc; PdB = Pdc; PZB = PZc; eB = edge;
          K.K = Kx; } }
      if(!std::isfinite(K.K)) return K;                       // no crosstalk predicted in any receiver
      K.fitted = !fixK; K.g = gBest; K.d = S.dStep*gBest; K.chi2 = chiB; K.ndf = ndf; K.dEdge = !fixK && (gBest == g0 || gBest == g1) && g0 != g1;
      const double scale = sqrt(std::max(1.0, ndf > 0 ? chiB/ndf : 1.0));
      K.Kerr = fixK ? 0 : (Abest > 0 ? scale/sqrt(Abest) : NAN);
      for(int i = 0; i < nr; i++){ Recv& r = rv[i]; if(!r.freeA){ r.A = r.t = r.Aerr = r.corrKA = NAN; continue; }
        r.t = tB[i]; r.tEdge = eB[i]; K.nTEdge += eB[i];
        if(!(PPB[i] > 0)){ r.A = NAN; continue; }
        r.A = (PdB[i] - K.K*PZB[i])/PPB[i];
        const double D = r.w*PPB[i], v = r.w*PZB[i];
        if(fixK){ r.Aerr = scale/sqrt(D); r.corrKA = NAN; }
        else { r.Aerr = scale*sqrt((D*Abest + v*v)/(D*D*Abest)); r.corrKA = -v/sqrt(D*Abest + v*v); } }
      // CHECK: the closed form == the full normal matrix (K and every free A_i), solved by Gaussian elimination at the chosen delay and times
      if(!fixK && (S.check || S.verbose >= 1)){
        std::vector<int> fr; for(int i = 0; i < nr; i++) if(rv[i].freeA && PPB[i] > 0) fr.push_back(i);
        const int nu = 1 + fr.size(), k = gBest - zg0; std::vector<double> M(nu*nu, 0), Rv(nu, 0), sol;
        for(int i = 0; i < nr; i++){ double zz = 0, dz = 0; for(int w = 0; w < nw; w++){ zz += rv[i].Z[k][w]*rv[i].Z[k][w]; dz += rv[i].d[w]*rv[i].Z[k][w]; }
          M[0] += rv[i].w*zz; Rv[0] += rv[i].w*dz; }
        for(size_t q = 0; q < fr.size(); q++){ const int i = fr[q]; M[q + 1] = M[(q + 1)*nu] = rv[i].w*PZB[i]; M[(q + 1)*nu + q + 1] = rv[i].w*PPB[i]; Rv[q + 1] = rv[i].w*PdB[i]; }
        if(fitN::SolveLinear(M, Rv, nu, sol)){ K.checkK = sol[0]; double dAmax = 0;
          for(size_t q = 0; q < fr.size(); q++) dAmax = std::max(dAmax, fabs(sol[q + 1] - rv[fr[q]].A));
          if(S.verbose >= 1 || S.check) printf("    CHECK %s: K closed form %.10f, full normal matrix (%d unknowns) %.10f, |dK| %.2e, largest |dA| %.2e ADC\n",
                                              who, K.K, nu, K.checkK, fabs(K.K - K.checkK), dAmax); }
        else if(S.verbose >= 1 || S.check) printf("    CHECK %s: full normal matrix singular\n", who); }
      return K; }

    // receivers of one SIAB for the primaries' fit F (left-out primaries excluded); data from the trace tr (raw polarity).
    // store: write A, t of the free receivers into R.pix (fitStep 2); the logging pass after the quadrant step does not.
    KFit SIABJoint(SIABFit& Sf, const fitN::Result& F, const std::set<int>& leftOut, const std::vector<double>& tr, double K0, double d0, bool fixK, bool store,
                   std::vector<Recv>& rv){
      const int p0 = Sf.siab*PPS; std::vector<std::vector<double>> z(PPS); std::vector<std::vector<Term>> tt(PPS); std::vector<int> nt(PPS, 0);
      for(int c = p0; c < p0 + PPS; c++){ z[c - p0].assign(NS, 0); if(!use[c] || leftOut.count(c)) continue; nt[c - p0] = AddTerms(F, c, tt[c - p0], z[c - p0]); }
      const double tref = TrefOf(F); int n0, nw; Window(tref, n0, nw); rv.clear();
      for(int c = p0; c < p0 + PPS; c++){ const int i = c - p0; if(!ok[c] || !use[c] || sat[c] || leftOut.count(c) || !nt[i]) continue;
        const int si = SrcIndex(F, c); std::vector<double> dfull(NS); for(int n = 0; n < NS; n++) dfull[n] = ped[c] - tr[c*NS + n];
        if(si >= 0){ if(!S.kSrc || F.s[si].sat) continue; const std::vector<float>* P = lib.Primary(c); if(!P) continue;
          for(int n = 0; n < NS; n++) dfull[n] -= F.s[si].A*xtalk::Interp(*P, 10.0*n - F.s[si].t);
          rv.push_back(MakeRecv(c, false, dfull, z[i], tt[i], n0, nw, gS0, gS1, K0, d0, NAN)); }
        else rv.push_back(MakeRecv(c, true, dfull, z[i], tt[i], n0, nw, gS0, gS1, K0, d0, R.pix[c].t)); }
      const bool few = (int)rv.size() < kMinRecv;
      KFit K = JointK(rv, n0, nw, gS0, gS0, gS1, fixK || few, Form("S%d", Sf.siab));
      if(!std::isfinite(K.K)){ K = JointK(rv, n0, nw, gS0, 0, 0, true, Form("S%d", Sf.siab)); }   // nothing predicted: K 1 (flag via fixed)
      if(store) StoreRecv(rv, 2);
      return K; }
    // the free receivers' A, t (and errors) into R.pix, fitStep 2 (SIAB joint fit) or 3 (quadrant joint fit); also used to put back a
    // 2-cycle's kept round (AS_CYCLESTOP)
    void StoreRecv(const std::vector<Recv>& rv, int step){
      for(const Recv& r : rv) if(r.freeA){ Pixel& P = R.pix[r.pix]; P.A = r.A; P.t = r.t; P.Aerr = r.Aerr; P.corrKA = r.corrKA; P.fitStep = step; } }

    // largest change of the primaries' (A, time) and the free receivers' (A, t) from one round to the next
    struct AT { double A, t; };
    std::map<int, AT> Snapshot(const fitN::Result& F, const std::vector<Recv>& rv) const { std::map<int, AT> m;
      for(const fitN::Src& s : F.s) m[s.pix] = {s.sat ? 0.0 : s.A, s.Origin()};
      for(const Recv& r : rv) if(r.freeA) m[r.pix] = {r.A, r.t}; return m; }
    static bool Moved(const std::map<int, AT>& a, const std::map<int, AT>& b, double& dA, double& dT, int& pA){ dA = dT = 0; pA = -1;
      if(a.size() != b.size()) return true;
      for(auto& kv : b){ auto it = a.find(kv.first); if(it == a.end()) return true;
        const double da = fabs(kv.second.A - it->second.A), dt = fabs(kv.second.t - it->second.t);
        if(!std::isfinite(da) || !std::isfinite(dt)){ if(std::isfinite(kv.second.A) || std::isfinite(it->second.A)) return true; continue; }
        if(da > dA){ dA = da; pA = kv.first; } dT = std::max(dT, dt); }
      return false; }

    static std::string ChangeText(int r, double dA, int pA, double dT){ if(r < 2) return "first round"; char b[128];
      snprintf(b, sizeof b, "largest change |dA| %.3f ADC (P%d), |dt| %.4f ns", dA, pA, dT); return b; }

    // ---- AS_CYCLESTOP: the 2-cycle test (header step 3) ----
    // one round's state: K, its delay grid point, chi2/ndf of the K fit, and the stop rule's snapshot (every primary's and free receiver's A, t)
    struct RoundState { double K = NAN; int g = 0; double chi = NAN; std::map<int, AT> at; };
    struct Cycle { bool found = false, keepPrev = false, sameSets = false, sameG = false, alt = false; double dK = NAN, dA = NAN, dT = NAN, dKalt = NAN; };
    // h.back() = round r. Pairs (r, r-2) and (r-1, r-3): dK, dA, dT = the largest change over both pairs. A 2-cycle ("2 low and 2 high at
    // the same value"): both pairs within AS_CYCTOLK / AS_CYCTOLA / AS_CYCTOLT, both on the same delay grid point, all 4 rounds with the same
    // pixels, AND "low != high" (alt): rounds r and r-1 differ by at least one of those tolerances (|dK| >= AS_CYCTOLK, another delay
    // point, an |dA| >= AS_CYCTOLA or |dt| >= AS_CYCTOLT) - without it a K that has settled while A, t still settle would count (dev run
    // devset_cs1K, 689 stops). With the defaults (= the stop rule) alt always holds when the stop rule failed. keepPrev: round r-1 has the
    // lower chi2/ndf (a tie keeps round r).
    Cycle TwoCycle(const std::vector<RoundState>& h) const { Cycle c; const int n = h.size(); if(n < 4) return c;
      const RoundState &a = h[n-1], &b = h[n-2], &a2 = h[n-3], &b2 = h[n-4];
      double dA1 = 0, dT1 = 0, dA2 = 0, dT2 = 0, dA3 = 0, dT3 = 0; int p;
      const bool m1 = Moved(a2.at, a.at, dA1, dT1, p), m2 = Moved(b2.at, b.at, dA2, dT2, p), m3 = Moved(b.at, a.at, dA3, dT3, p);
      c.sameSets = !m1 && !m2 && !m3;
      c.dK = std::max(fabs(a.K - a2.K), fabs(b.K - b2.K)); c.dA = std::max(dA1, dA2); c.dT = std::max(dT1, dT2);
      c.sameG = a.g == a2.g && b.g == b2.g;
      c.dKalt = fabs(a.K - b.K);
      const bool useA = S.cycTolA >= 0, useT = S.cycTolT >= 0;                // < 0: A or t not compared (the default)
      c.alt = c.dKalt >= S.cycTolK || a.g != b.g || (useA && dA3 >= S.cycTolA) || (useT && dT3 >= S.cycTolT);
      const bool finite = std::isfinite(a.K) && std::isfinite(b.K) && std::isfinite(a2.K) && std::isfinite(b2.K);
      c.found = finite && c.sameSets && c.sameG && c.alt && c.dK < S.cycTolK && (!useA || c.dA < S.cycTolA) && (!useT || c.dT < S.cycTolT);
      c.keepPrev = c.found && std::isfinite(b.chi) && (!std::isfinite(a.chi) || b.chi < a.chi);
      return c; }
    // history line (rounds.txt): a 2-cycle stop (found) or, at the round cap, how far from one the last 4 rounds were. Worded so that the
    // pages' round parser (AllSignalPages.h RoundsOf) skips it: no "stage N/M round N" / "round N: K_Q" / "CONVERGED".
    std::string CycleText(const std::string& who, int r, const std::vector<RoundState>& h, const Cycle& c, int kept) const {
      const int n = h.size(); char b[640]; if(n < 4) return who + " 2-cycle test: fewer than 4 rounds";
      const RoundState &r0 = h[n-4], &r1 = h[n-3], &r2 = h[n-2], &r3 = h[n-1];
      char start[160], tail[128] = "";
      if(c.found){ snprintf(start, sizeof start, "%s 2-CYCLE STOP at round %d", who.c_str(), r);
        snprintf(tail, sizeof tail, " -> round %d kept (chi2/ndf %.4f vs %.4f)", kept, kept == r ? r3.chi : r2.chi, kept == r ? r2.chi : r3.chi); }
      else snprintf(start, sizeof start, "%s 2-cycle test at the round cap (round %d): none", who.c_str(), r);
      snprintf(b, sizeof b, "%s; rounds %d-%d K %.4f/%.4f/%.4f/%.4f, delta %+.1f/%+.1f/%+.1f/%+.1f, chi2/ndf %.4f/%.4f/%.4f/%.4f; r vs r-2 and r-1 vs r-3: largest |dK| %.5f, "
               "|dA| %.3f ADC, |dt| %.4f ns, delta points %s, pixel sets %s; r vs r-1: |dK| %.5f, %s%s", start, r - 3, r, r0.K, r1.K, r2.K, r3.K, S.dStep*r0.g, S.dStep*r1.g, S.dStep*r2.g, S.dStep*r3.g,
               r0.chi, r1.chi, r2.chi, r3.chi, c.dK, c.dA, c.dT, c.sameG ? "same" : "differ", c.sameSets ? "same" : "differ", c.dKalt, c.alt ? "differ (low != high)" : "within the tolerances", tail);
      return b; }
    // CHECK (AS_VERBOSE >= 1) after keeping round r-1: the fit put back == that round's stored state, and R.pix holds its receivers' values
    void CycleKeepCheck(const std::string& who, const RoundState& kept, double K, const std::map<int, AT>& now, const std::vector<Recv>& rv) const {
      double dA = 0, dT = 0; int p; const bool moved = Moved(kept.at, now, dA, dT, p); double dPix = 0;
      for(const Recv& x : rv) if(x.freeA && std::isfinite(x.A)) dPix = std::max(dPix, fabs(R.pix[x.pix].A - x.A) + fabs(R.pix[x.pix].t - x.t));
      printf("    CHECK %s 2-cycle keep: K %.6f vs the kept round's %.6f, pixel sets %s, largest |dA| %.2e ADC, |dt| %.2e ns, R.pix vs receivers %.2e\n",
             who.c_str(), K, kept.K, moved ? "DIFFER" : "same", dA, dT, dPix); }
    std::string SrcText(const fitN::Result& F) const { std::string s; for(const fitN::Src& q : F.s){ char b[96];
        if(q.sat) snprintf(b, sizeof b, " P%d SAT t_half %.2f", q.pix, q.thalf); else snprintf(b, sizeof b, " P%d A %.2f t %.2f", q.pix, q.A, q.t); s += b; } return s; }
    std::string RecvText(const std::vector<Recv>& rv) const { int nf = 0, nneg = 0; double amin = 1e300, amax = -1e300, cmax = 0; int pc = -1; std::vector<double> as;
      for(const Recv& r : rv){ if(!r.freeA || !std::isfinite(r.A)) continue; nf++; as.push_back(r.A); if(r.A < 0) nneg++; amin = std::min(amin, r.A); amax = std::max(amax, r.A);
        if(std::isfinite(r.corrKA) && fabs(r.corrKA) > cmax){ cmax = fabs(r.corrKA); pc = r.pix; } }
      if(!nf) return " (no free receivers)";
      std::sort(as.begin(), as.end()); const double med = as.size() % 2 ? as[as.size()/2] : 0.5*(as[as.size()/2 - 1] + as[as.size()/2]);
      char b[256]; snprintf(b, sizeof b, " own A of %d receivers: median %.1f, %.1f..%.1f ADC, %d negative; largest |corr(K,A)| %.3f (P%d)", nf, med, amin, amax, nneg, cmax, pc); return b; }

    // ---- 3. one SIAB, the new method: stages m = 1..M, mode B rounds, on the trace tr (raw, or cleaned of the earlier SIABs' quadrant crosstalk) ----
    void FitSIABNew(SIABFit& Sf, const std::vector<double>& tr){
      const int M = Sf.prim.size(); const bool fixK = M == 1 && S.loneK1;
      double K = 1, d = 0; int g = 0; fitN::Result F; KFit Kf; std::vector<Recv> rv;
      fitN::Result Fp; KFit Kp; std::vector<Recv> rvp;                   // AS_CYCLESTOP: the previous round's fit (put back if a 2-cycle keeps it)
      Sf.rounds = 0; Sf.stages = 0;
      for(int m = S.stages ? 1 : M; m <= M; m++){ Sf.stages++;
        const std::vector<int> src(Sf.prim.begin(), Sf.prim.begin() + m); const std::set<int> leftOut(Sf.prim.begin() + m, Sf.prim.end());
        const std::vector<fitN::Src> init = Init(src); bool conv = false, cyc = false; int kept = 0; std::map<int, AT> prev; int r;
        std::vector<RoundState> hs;                                          // AS_CYCLESTOP: this stage's rounds
        char who[48]; snprintf(who, sizeof who, "S%d (stage %d/%d)", Sf.siab, m, M);
        for(int c = Sf.siab*PPS; c < (Sf.siab + 1)*PPS; c++) k0Fix[c] = -1;      // grid centres found again for this stage
        for(r = 1; r <= S.maxRounds; r++){ CheckTime(); Sf.rounds++;
          if(S.cycleStop){ std::swap(Fp, F); std::swap(Kp, Kf); rvp.swap(rv); }   // round r-1 kept aside; F, Kf, rv are all refilled below
          F = fitN::FitSources(lib, tr.data(), init, true, K, 0, fit2p::kMaxSatIter, 6, d);
          Kf = SIABJoint(Sf, F, leftOut, tr, K, d, fixK, true, rv);
          if(r == 1 && m == (S.stages ? 1 : M)) Sf.Kfirst = Kf.K;
          const std::map<int, AT> now = Snapshot(F, rv); double dA = 0, dT = 0; int pA = -1;
          const bool movedSet = r < 2 || Moved(prev, now, dA, dT, pA);
          const bool same = !movedSet && fabs(Kf.K - K) < S.tolK && Kf.g == g && dA < S.tolA && dT < S.tolT;
          char h[512]; snprintf(h, sizeof h, "S%d stage %d/%d round %d: cross terms x %.4f delayed %+.1f ->%s -> K %.4f +- %.4f, delta %+.1f, chi2/ndf %.3f (%d receivers, %d free)%s; "
                               "%s%s", Sf.siab, m, M, r, K, d, SrcText(F).c_str(), Kf.K, Kf.Kerr, Kf.d, Kf.ndf ? Kf.chi2/Kf.ndf : NAN,
                               Kf.nRecv, Kf.nFree, Kf.fixed ? " [K fixed 1]" : "", ChangeText(r, dA, pA, dT).c_str(), same ? " CONVERGED" : "");
          Sf.hist.push_back(h); if(S.verbose >= 2) printf("    %s\n", h);
          K = Kf.K; d = Kf.d; g = Kf.g; prev = now;
          if(same){ conv = true; break; }
          if(S.cycleStop){ hs.push_back({Kf.K, Kf.g, Kf.ndf ? Kf.chi2/Kf.ndf : NAN, now}); const Cycle cy = TwoCycle(hs);
            if(S.verbose >= 2 && hs.size() >= 4) printf("      %s round %d 2-cycle test: largest |dK| %.5f, |dA| %.3f ADC, |dt| %.4f ns, delta points %s, pixel sets %s -> %s\n", who, r,
                                                        cy.dK, cy.dA, cy.dT, cy.sameG ? "same" : "differ", cy.sameSets ? "same" : "differ", cy.found ? "2-cycle" : "no");
            if(cy.found){ cyc = true; kept = cy.keepPrev ? r - 1 : r;
              if(cy.keepPrev){ std::swap(Fp, F); std::swap(Kp, Kf); rvp.swap(rv); StoreRecv(rv, 2); K = Kf.K; d = Kf.d; g = Kf.g; }
              const std::string h = CycleText(who, r, hs, cy, kept); Sf.hist.push_back(h); if(S.verbose >= 1) printf("    %s\n", h.c_str());
              if(S.verbose >= 1 && cy.keepPrev) CycleKeepCheck(who, hs[hs.size() - 2], Kf.K, Snapshot(F, rv), rv);
              break; }
            if(r == S.maxRounds && hs.size() >= 4){ const std::string h = CycleText(who, r, hs, cy, 0); Sf.hist.push_back(h); if(S.verbose >= 1) printf("    %s\n", h.c_str()); } } }
        Sf.converged = conv; Sf.cycled = cyc; Sf.cycleKept = kept;
        Sf.stageK.push_back(K); Sf.stageD.push_back(d); Sf.stageRounds.push_back(std::min(r, S.maxRounds)); Sf.stageConv.push_back(conv); Sf.stageCycle.push_back(cyc);
        if(S.verbose >= 1) printf("  S%d stage %d/%d (%zu primaries in, %zu left out): K_S %.4f +- %.4f, delta_S %+.1f, %d rounds %s;%s\n", Sf.siab, m, M, src.size(), leftOut.size(),
                                  Kf.K, Kf.Kerr, Kf.d, std::min(r, S.maxRounds), StopText(conv, cyc), RecvText(rv).c_str()); }
      Sf.F = F; Sf.K = Kf; Sf.applyK = true; Sf.tref = TrefOf(F); }

    // ---- quadrant terms (applyMultiSIAB.C Rebuild :282-290, same arithmetic) ----
    // nIn: only the first nIn SIABs of Q.fits are in (AS_SEQCLEAN 1, while the quadrant's later SIABs still wait for their fit; -1 = all).
    // A pixel of a waiting SIAB gets no own-SIAB terms, only the quadrant terms of the SIABs in (used to clean its trace before its fit).
    static bool InQ(const QuadFit& Q, int fi){ for(int j = 0; j < Q.nIn && j < (int)Q.fits.size(); j++) if(Q.fits[j] == fi) return true; return false; }
    void RebuildQ(QuadFit& Q, int nIn = -1){
      Q.nIn = (nIn < 0 || nIn > (int)Q.fits.size()) ? (int)Q.fits.size() : nIn; const std::vector<int> in(Q.fits.begin(), Q.fits.begin() + Q.nIn);
      for(int c : quadPix[Q.q]){ zOwn[c].clear(); zQ[c].clear(); tOwn[c].clear(); tQ[c].clear(); nOwn[c] = nQt[c] = 0;
        const int fi = siabFit[c/PPS]; const bool own = fi >= 0 && InQ(Q, fi);        // with all SIABs in: own == (fi >= 0), as before
        if(own) zOwn[c].assign(NS, 0.0);
        if((int)in.size() > (own ? 1 : 0)) zQ[c].assign(NS, 0.0);
        if(!use[c]) continue;
        if(own) nOwn[c] = AddTerms(R.siabs[fi].F, c, tOwn[c], zOwn[c]);
        for(int k : in) if(k != fi) nQt[c] += AddTerms(R.siabs[k].F, c, tQ[c], zQ[c]); }
      Q.tref = 1e300; Q.nSrc = 0; for(int k : in){ Q.nSrc += R.siabs[k].prim.size(); for(auto& s : R.siabs[k].F.s) Q.tref = std::min(Q.tref, s.sat ? s.thalf : 10.0*s.k0); } }
    // SIAB Sf's traces cleaned of the other source SIABs' quadrant crosstalk x KQ (delayed dQ); a saturated primary's floor samples kept
    // (applyMultiSIAB.C CleanFor :303-308). multi = the quadrant holds >= 2 source SIABs (otherwise the raw trace).
    void CleanTrace(SIABFit& Sf, bool multi, double KQ, double dQ, std::vector<double>& tr){
      tr = raw; if(!multi) return; Sf.scQused = KQ; Sf.dQused = dQ; Sf.floorDropped = 0;
      for(int p = Sf.siab*PPS; p < (Sf.siab + 1)*PPS; p++){ if(!nQt[p]) continue; const bool satSrc = sat[p] && IndexIn(Sf.prim, p) >= 0;
        for(int n = 0; n < NS; n++){ if(satSrc && raw[p*NS + n] <= fit2p::kFloorADC) continue; tr[p*NS + n] = raw[p*NS + n] + KQ*ZDel(zQ[p], tQ[p], n, dQ);
          if(satSrc && n >= fit2p::kFloorFirst && n <= fit2p::kFloorLast && tr[p*NS + n] <= fit2p::kFloorADC) Sf.floorDropped++; } } }

    // ---- 4. the quadrant step, the new method ----
    KFit QuadJoint(QuadFit& Q, double K0, double d0, bool fixK, std::vector<Recv>& rv){
      int n0, nw; Window(Q.tref, n0, nw); rv.clear();
      for(int c : quadPix[Q.q]){ if(!ok[c] || !use[c] || sat[c] || !nQt[c]) continue;
        const int fi = siabFit[c/PPS]; if(fi >= 0 && !InQ(Q, fi)) continue;             // a SIAB still waiting for its fit: left out (AS_SEQCLEAN 1)
        std::vector<double> dfull(NS); for(int n = 0; n < NS; n++) dfull[n] = ped[c] - raw[c*NS + n]; bool isSrc = false;
        if(fi >= 0){ const SIABFit& Sf = R.siabs[fi]; const int si = SrcIndex(Sf.F, c); isSrc = si >= 0;
          const double sc = isSrc ? Sf.F.xscale : Sf.K.K, dd = isSrc ? Sf.F.xshift : Sf.K.d;
          for(int n = 0; n < NS; n++) dfull[n] -= sc*ZDel(zOwn[c], tOwn[c], n, dd);           // own SIAB part x K_S on the data side
          if(isSrc){ if(!S.kSrc || Sf.F.s[si].sat) continue; const std::vector<float>* P = lib.Primary(c); if(!P) continue;
            for(int n = 0; n < NS; n++) dfull[n] -= Sf.F.s[si].A*xtalk::Interp(*P, 10.0*n - Sf.F.s[si].t); } }
        rv.push_back(MakeRecv(c, !isSrc, dfull, zQ[c], tQ[c], n0, nw, gQ0, gQ1, K0, d0, R.pix[c].t)); }
      const bool few = (int)rv.size() < kMinRecv;
      KFit K = JointK(rv, n0, nw, gQ0, gQ0, gQ1, fixK || few, Form("Q%d", Q.q));
      if(!std::isfinite(K.K)) K = JointK(rv, n0, nw, gQ0, 0, 0, true, Form("Q%d", Q.q));
      StoreRecv(rv, 3);
      return K; }
    // AS_SEQCLEAN 1 (DECISIONS 87 (3), 88): after the nIn-th SIAB of the quadrant is fitted, the quadrant joint fit (QuadJoint, the same as the
    // quadrant step's) with the SIABs fitted so far as the sources and the SIABs still waiting left out -> a provisional K_Q, delta_Q, used
    // only to clean the next SIAB's traces of these SIABs' quadrant crosstalk before its fit. One pass (no refit of the sources); fewer than
    // 4 receivers, or one source in and AS_LONEK1 1 (not the default): K_Q 1, delta_Q 0 (the library as built). The quadrant step itself refits it all.
    void QuadProvisional(QuadFit& Q, int nIn){
      CheckTime(); RebuildQ(Q, nIn); const bool fixK = Q.nSrc == 1 && S.loneK1;
      for(int c : quadPix[Q.q]) k0Fix[c] = -1;                                  // grid centres found again (as the quadrant step)
      const double K0 = Q.provK.empty() ? 1.0 : Q.provK.back(), d0 = Q.provD.empty() ? 0.0 : Q.provD.back();
      std::vector<Recv> rv; const KFit J = QuadJoint(Q, K0, d0, fixK, rv);
      Q.provK.push_back(J.K); Q.provD.push_back(J.d); Q.provFixed.push_back(J.fixed);
      std::string in; for(int j = 0; j < Q.nIn; j++) in += (j ? "," : "") + std::string("S") + std::to_string(R.siabs[Q.fits[j]].siab);
      // what the provisional K_Q cleans next: the next SIAB in the fixed order, or (AS_CLEANPRIM 1, every fit in) the candidates before their search
      const std::string next = Q.nIn < (int)Q.fits.size() ? "S" + std::to_string(R.siabs[Q.fits[Q.nIn]].siab) + " before its fit"
                                                           : std::string("the candidate SIABs before their primary search");
      char h[512]; snprintf(h, sizeof h, "Q%d provisional K_Q %.4f +- %.4f, delta_Q %+.1f, chi2/ndf %.3f with %s in (%d receivers, %d free)%s -> cleans %s",
                           Q.q, J.K, J.Kerr, J.d, J.ndf ? J.chi2/J.ndf : NAN, in.c_str(), J.nRecv, J.nFree, J.fixed ? (fixK ? " [K fixed 1: one source]" : " [K fixed 1: < 4 receivers]") : "",
                           next.c_str());
      Q.hist.push_back(h); if(S.verbose >= 1) printf("  %s;%s\n", h, RecvText(rv).c_str()); }
    void QuadStepNew(QuadFit& Q){
      RebuildQ(Q); const bool fixK = Q.nSrc == 1 && S.loneK1, multi = Q.fits.size() >= 2;
      for(int c : quadPix[Q.q]) k0Fix[c] = -1;                                  // grid centres found again for the quadrant step
      // start from the last provisional K_Q, delta_Q (AS_SEQCLEAN 1, >= 2 source SIABs), as a SIAB stage starts from the previous one; else 1, 0
      double K = Q.provK.empty() ? 1.0 : Q.provK.back(), d = Q.provD.empty() ? 0.0 : Q.provD.back(); int g = (int)lround(d/S.dStep);
      KFit J; std::vector<Recv> rv; std::map<int, AT> prev; Q.converged = false;
      KFit Jp; std::vector<Recv> rvp; std::vector<fitN::Result> Fp; std::vector<RoundState> hs;   // AS_CYCLESTOP: round r-1 kept aside; this step's rounds
      const std::string who = "Q" + std::to_string(Q.q);
      for(int r = 1; r <= S.maxQRounds; r++){ CheckTime(); Q.rounds = r;
        // round r-1 = its K fit, its receivers and the primaries' fits refit at its end (= the fits before this round's refit)
        if(S.cycleStop){ std::swap(Jp, J); rvp.swap(rv); Fp.clear(); for(int k : Q.fits) Fp.push_back(R.siabs[k].F); }
        J = QuadJoint(Q, K, d, fixK, rv);
        // the source SIABs' primaries refit on traces cleaned of K_Q Z_Q, K_S and delta_S FIXED (DECISIONS 80)
        if(multi) for(int k : Q.fits){ SIABFit& Sf = R.siabs[k]; std::vector<double> tr; CleanTrace(Sf, true, J.K, J.d, tr);
          Sf.F = fitN::FitSources(lib, tr.data(), Init(Sf.prim), true, Sf.K.K, 0, fit2p::kMaxSatIter, 6, Sf.K.d); }
        std::map<int, AT> now; for(const Recv& x : rv) if(x.freeA) now[x.pix] = {x.A, x.t};
        for(int k : Q.fits) for(const fitN::Src& s : R.siabs[k].F.s) now[s.pix] = {s.sat ? 0.0 : s.A, s.Origin()};
        double dA = 0, dT = 0; int pA = -1; const bool movedSet = r < 2 || Moved(prev, now, dA, dT, pA);
        const bool same = !movedSet && fabs(J.K - K) < S.tolK && J.g == g && dA < S.tolA && dT < S.tolT;
        std::string srcs; for(int k : Q.fits) srcs += " | S" + std::to_string(R.siabs[k].siab) + SrcText(R.siabs[k].F);
        char h[512]; snprintf(h, sizeof h, "Q%d round %d: K_Q %.4f +- %.4f, delta_Q %+.1f, chi2/ndf %.3f (%d receivers, %d free)%s; %s%s",
                             Q.q, r, J.K, J.Kerr, J.d, J.ndf ? J.chi2/J.ndf : NAN, J.nRecv, J.nFree, J.fixed ? " [K fixed 1]" : "", ChangeText(r, dA, pA, dT).c_str(), same ? " CONVERGED" : "");
        Q.hist.push_back(std::string(h) + srcs); if(S.verbose >= 1) printf("  %s;%s\n", h, RecvText(rv).c_str());
        K = J.K; d = J.d; g = J.g; prev = now;
        RebuildQ(Q);                                                   // terms from the refit primaries
        if(same){ Q.converged = true; break; }
        if(S.cycleStop){ hs.push_back({J.K, J.g, J.ndf ? J.chi2/J.ndf : NAN, now}); const Cycle cy = TwoCycle(hs);
          if(S.verbose >= 2 && hs.size() >= 4) printf("      %s round %d 2-cycle test: largest |dK| %.5f, |dA| %.3f ADC, |dt| %.4f ns, delta points %s, pixel sets %s -> %s\n", who.c_str(), r,
                                                      cy.dK, cy.dA, cy.dT, cy.sameG ? "same" : "differ", cy.sameSets ? "same" : "differ", cy.found ? "2-cycle" : "no");
          if(cy.found){ Q.cycled = true; Q.cycleKept = cy.keepPrev ? r - 1 : r;
            if(cy.keepPrev){ std::swap(Jp, J); rvp.swap(rv); StoreRecv(rv, 3);
              for(size_t j = 0; j < Q.fits.size(); j++) R.siabs[Q.fits[j]].F = Fp[j];
              RebuildQ(Q); K = J.K; d = J.d; g = J.g; }                 // terms from the kept round's primaries
            const std::string h = CycleText(who, r, hs, cy, Q.cycleKept); Q.hist.push_back(h); if(S.verbose >= 1) printf("  %s\n", h.c_str());
            if(S.verbose >= 1 && cy.keepPrev){ std::map<int, AT> kn; for(const Recv& x : rv) if(x.freeA) kn[x.pix] = {x.A, x.t};
              for(int k : Q.fits) for(const fitN::Src& s : R.siabs[k].F.s) kn[s.pix] = {s.sat ? 0.0 : s.A, s.Origin()};
              CycleKeepCheck(who, hs[hs.size() - 2], J.K, kn, rv); }
            break; }
          if(r == S.maxQRounds && hs.size() >= 4){ const std::string h = CycleText(who, r, hs, cy, 0); Q.hist.push_back(h); if(S.verbose >= 1) printf("  %s\n", h.c_str()); } } }
      Q.K = J; Q.applied = true; Q.scQ = K; Q.dQ = d;
      // logged only: how far K_S, delta_S would move on the traces cleaned of the final K_Q Z_Q (sources and their fit fixed)
      if(multi) for(int k : Q.fits){ SIABFit& Sf = R.siabs[k]; std::vector<double> tr; CleanTrace(Sf, true, K, d, tr); std::vector<Recv> rl;
        const KFit Kl = SIABJoint(Sf, Sf.F, {}, tr, Sf.K.K, Sf.K.d, Sf.prim.size() == 1 && S.loneK1, false, rl); Sf.KafterQ = Kl.K; Sf.dAfterQ = Kl.d;
        if(S.verbose >= 1) printf("  S%d after the quadrant step (logged only): K_S would be %.4f (delta %+.1f) vs %.4f (%+.1f) applied\n", Sf.siab, Kl.K, Kl.d, Sf.K.K, Sf.K.d); } }

    // =====================================================================================
    //  AS_CLEANPRIM 1 (the user's order, 2026-11-18, DECISIONS 105): the later SIABs' primaries searched on cleaned traces
    // =====================================================================================
    // pixel p's amplitude (pedestal - min of samples 230-250, as y) on its trace cleaned of the fitted SIABs' quadrant crosstalk x K
    // (delayed d) = CleanTrace's arithmetic (zQ, tQ from the last RebuildQ); a saturated pixel's floor samples kept
    double CleanedY(int p, double K, double d) const {
      if(!use[p] || !nQt[p]) return y[p];
      double mn = 1e300;
      for(int n = fit2p::kW0; n <= fit2p::kW1; n++){ const double r = raw[p*NS + n];
        const double v = (sat[p] && r <= fit2p::kFloorADC) ? r : r + K*ZDel(zQ[p], tQ[p], n, d); mn = std::min(mn, v); }
      return ped[p] - mn; }
    // one quadrant. cand = its SIABs with raw primaries in the raw order (trigger SIAB first, then brightest raw primary). The 1st is fitted
    // on the raw traces; then, while a candidate is left: provisional K_Q (every fit in, the candidates' pixels receivers) -> each
    // candidate's traces cleaned -> primaries searched on them -> the candidate with the brightest cleaned primary fitted next on its
    // cleaned traces. Candidates without cleaned primaries stay candidates; those left at the end go to R.lostSIABs (no primaries).
    void FitQuadCleanPrim(QuadFit& Q, std::vector<SIABFit> cand){
      auto AddFit = [&](SIABFit Sf)->int{ Sf.order = R.siabs.size(); siabFit[Sf.siab] = Sf.order; Q.fits.push_back(Sf.order); R.siabs.push_back(Sf); return Sf.order; };
      const int k1 = AddFit(cand.front()); FitSIABNew(R.siabs[k1], raw); cand.erase(cand.begin());
      std::vector<double> yc(y);                                  // the amplitudes the search uses (candidates' pixels: cleaned)
      while(!cand.empty()){
        QuadProvisional(Q, -1);                                   // every fit in; the candidates' pixels are receivers (siabFit -1)
        const double K = Q.provK.back(), d = Q.provD.back(); const bool fixed = Q.provFixed.back();
        std::string in; for(size_t j = 0; j < Q.fits.size(); j++) in += (j ? ",S" : "S") + std::to_string(R.siabs[Q.fits[j]].siab);
        int best = -1; std::vector<std::vector<int>> found(cand.size());
        for(size_t i = 0; i < cand.size(); i++){ const int s = cand[i].siab;
          for(int c = s*PPS; c < (s + 1)*PPS; c++) yc[c] = CleanedY(c, K, d);
          found[i] = PrimariesOf(s, yc);
          if(!found[i].empty() && (best < 0 || yc[found[i][0]] > yc[found[best][0]])) best = i;
          std::string was, now;                                   // log: raw primaries raw -> cleaned ADC; what the search finds
          for(int c : cand[i].prim) was += Form(" P%d %.0f->%.0f%s", c, y[c], yc[c], sat[c] ? "S" : "");
          for(int c : found[i]) now += Form(" P%d %.0f", c, yc[c]);
          char h[1024]; snprintf(h, sizeof h, "Q%d primary search on traces cleaned of %s x K_Q %.4f delayed %+.1f%s: S%d raw primaries (raw->cleaned ADC)%s; cleaned primaries %zu:%s",
                                 Q.q, in.c_str(), K, d, fixed ? " (K fixed 1)" : "", s, was.c_str(), found[i].size(), found[i].empty() ? " none" : now.c_str());
          Q.hist.push_back(h); if(S.verbose >= 1) printf("  %s\n", h); }
        if(best < 0) break;                                       // no candidate has primaries left
        SIABFit Sf = cand[best]; cand.erase(cand.begin() + best);  // the next SIAB, with its cleaned primaries
        Sf.prim = found[best]; Sf.primADC.clear(); for(int c : Sf.prim) Sf.primADC.push_back(yc[c]); MarkWeak(Sf);   // weak by the cleaned amplitude
        Sf.mates.clear(); for(int c = Sf.siab*PPS; c < (Sf.siab + 1)*PPS; c++) if(IndexIn(Sf.prim, c) < 0) Sf.mates.push_back(c);
        Sf.cleanK = K; Sf.cleanD = d; Sf.cleanFixed = fixed; for(int k : Q.fits) Sf.cleanOf.push_back(R.siabs[k].siab);
        const int k = AddFit(Sf); SIABFit& F = R.siabs[k];
        std::vector<double> tr; CleanTrace(F, true, K, d, tr);    // zQ of F's pixels = the fitted SIABs (RebuildQ in QuadProvisional)
        if(S.verbose >= 1 || S.check){ double dmax = 0;         // CHECK: the search's amplitudes == the traces the fit gets
          for(int c = F.siab*PPS; c < (F.siab + 1)*PPS; c++){ if(!use[c]) continue;
            const double mn = *std::min_element(tr.begin() + c*NS + fit2p::kW0, tr.begin() + c*NS + fit2p::kW1 + 1); dmax = std::max(dmax, fabs((ped[c] - mn) - yc[c])); }
          printf("    CHECK S%d: search amplitudes vs its cleaned fit traces, largest |difference| %.2e ADC\n", F.siab, dmax); }
        std::string of; for(size_t i = 0; i < F.cleanOf.size(); i++) of += (i ? ",S" : "S") + std::to_string(F.cleanOf[i]);
        char h[512]; snprintf(h, sizeof h, "S%d fitted on traces cleaned of the quadrant crosstalk of %s x K_Q %.4f delayed %+.1f (provisional%s)%s; primaries searched on these traces",
                              F.siab, of.c_str(), K, d, fixed ? ", K fixed 1" : "", F.floorDropped ? Form("; %d floor samples left the floor", F.floorDropped) : "");
        F.hist.push_back(h); if(S.verbose >= 1) printf("  %s\n", h);
        FitSIABNew(F, tr); }
      for(const SIABFit& C : cand) R.lostSIABs.push_back(C.siab); }

    // =====================================================================================
    //  the old method (AS_SIGNALS 0), applyMultiSIAB.C arithmetic
    // =====================================================================================
    // K of a pixel set as the SIAB average (applyMultiSIAB.C Kof :203-238, MP_XSHIFT 2 branch; its whole-sample block only logged, left out)
    KFit KofOld(const std::vector<int>& set, const YFn& Y, const std::vector<std::vector<double>>& zz, const std::vector<std::vector<Term>>& tt, const std::vector<int>& ncorr, double tref){
      KFit k; k.avgY.assign(NS, 0); k.avgZ.assign(NS, 0); double var = 0;
      for(int c : set){ if(!ok[c] || !ncorr[c]) continue; k.used.push_back(c); k.nAvg++; var += pow(std::max(1.0, rms[c]), 2); for(int n = 0; n < NS; n++){ k.avgY[n] += Y(c, n); k.avgZ[n] += zz[c][n]; } }
      if(k.nAvg < kMinRecv) return k;
      for(int n = 0; n < NS; n++){ k.avgY[n] /= k.nAvg; k.avgZ[n] /= k.nAvg; } k.sigAvg = sqrt(var)/k.nAvg;
      { std::vector<int> win; for(int n = 0; n < NS; n++){ const double u = 10.0*n - tref; if(u >= kResFirst && u <= kResLast) win.push_back(n); }
        std::vector<double> zb(win.size()); const int m = win.size(); int gBest = 0; double chBest = 1e300;
        for(int g = gS0; g <= gS1; g++){ const double dd = S.dStep*g; std::fill(zb.begin(), zb.end(), 0.0);
          for(int c : k.used) for(int w = 0; w < m; w++) zb[w] += ZDel(zz[c], tt[c], win[w], dd);
          double syz = 0, szz = 0; for(int w = 0; w < m; w++){ zb[w] /= k.nAvg; syz += k.avgY[win[w]]*zb[w]; szz += zb[w]*zb[w]; }
          double Kx = NAN, ch = NAN;
          if(szz > 0 && m >= 2){ Kx = syz/szz; ch = 0; for(int w = 0; w < m; w++) ch += pow((k.avgY[win[w]] - Kx*zb[w])/k.sigAvg, 2); ch /= (m - 1); }
          k.gD.push_back(dd); k.gK.push_back(Kx); k.gChi.push_back(ch);
          if(std::isfinite(ch) && (ch < chBest || (ch == chBest && std::abs(g) < std::abs(gBest)))){ chBest = ch; gBest = g; } }
        k.g = gBest; k.d = S.dStep*gBest; k.dEdge = (gBest == gS0 || gBest == gS1);
        const int ib = gBest - gS0;
        if(ib > 0 && ib < gS1 - gS0 && std::isfinite(k.gChi[ib - 1]) && std::isfinite(k.gChi[ib + 1])){
          const double c2 = (k.gChi[ib - 1] - 2*k.gChi[ib] + k.gChi[ib + 1])*(m - 1)/(S.dStep*S.dStep);
          if(c2 > 0) k.dSig = sqrt(2.0/c2)*sqrt(std::max(1.0, k.gChi[ib])); }
        if(k.d != 0) for(int n = 0; n < NS; n++){ double s = 0; for(int c : k.used) s += ZDel(zz[c], tt[c], n, k.d); k.avgZ[n] = s/k.nAvg; } }
      double syz = 0, szz = 0, syzL = 0, szzL = 0; double ch1 = 0, chK = 0;
      for(int n = 0; n < NS; n++){ const double u = 10.0*n - tref; if(u < kResFirst || u > kResLast) continue; syz += k.avgY[n]*k.avgZ[n]; szz += k.avgZ[n]*k.avgZ[n]; k.nS++;
        if(u >= kLateFirst){ syzL += k.avgY[n]*k.avgZ[n]; szzL += k.avgZ[n]*k.avgZ[n]; } }
      if(szz <= 0) return k;
      k.K = syz/szz; k.fitted = true; k.Klate = szzL > 0 ? syzL/szzL : NAN; double rb = 0, r1 = 0, rk = 0;
      for(int n = 0; n < NS; n++){ const double u = 10.0*n - tref; if(u < kResFirst || u > kResLast) continue; const double yv = k.avgY[n], zv = k.avgZ[n];
        rb += yv*yv; r1 += (yv - zv)*(yv - zv); rk += (yv - k.K*zv)*(yv - k.K*zv); ch1 += pow((yv - zv)/k.sigAvg, 2); chK += pow((yv - k.K*zv)/k.sigAvg, 2); }
      k.rB = sqrt(rb/k.nS); k.r1 = sqrt(r1/k.nS); k.rK = sqrt(rk/k.nS); k.chK = chK/(k.nS - 1); k.chi2 = k.chK; k.ndf = k.nS - 1; k.nRecv = k.nAvg;
      k.Kerr = k.sigAvg/sqrt(szz)*sqrt(std::max(1.0, k.chK)); return k; }

    // the multi-primary fit of one SIAB, unchanged (applyMultiSIAB.C FitSIAB :261-279), on the trace tr
    void FitSIABOld(SIABFit& Sf, const std::vector<double>& tr, int verbose){
      const std::vector<fitN::Src> init = Init(Sf.prim);
      std::vector<std::vector<double>> zO(NPIX); std::vector<std::vector<Term>> tO(NPIX); std::vector<int> nO(NPIX, 0);
      std::vector<int> recv = Sf.prim; recv.insert(recv.end(), Sf.mates.begin(), Sf.mates.end());
      auto Pred = [&](const fitN::Result& F){ for(int c : recv){ zO[c].assign(NS, 0); tO[c].clear(); nO[c] = 0; if(!use[c]) continue; nO[c] = AddTerms(F, c, tO[c], zO[c]); }
        Sf.tref = TrefOf(F); };
      YFn Y = [&](int c, int n)->double{ return ped[c] - tr[c*NS + n]; };
      fitN::Result F = fitN::FitSources(lib, tr.data(), init, true, 1.0, 0); Pred(F); KFit K = KofOld(Sf.mates, Y, zO, tO, nO, Sf.tref);
      Sf.Kfirst = K.K; int rounds = 1; bool conv = Sf.prim.size() == 1;
      if(Sf.prim.size() >= 2){ double xk = 1, dk = 0;
        for(int r = 1; r <= S.maxRounds; r++){ rounds = r;
          char h[512]; snprintf(h, sizeof h, "S%d mode-B round %d: cross terms x %.4f (delayed %+.1f) ->%s -> K %.4f, delta %+.1f", Sf.siab, r, xk, dk, SrcText(F).c_str(), K.K, K.d);
          Sf.hist.push_back(h); if(verbose) printf("    %s\n", h);
          if(!std::isfinite(K.K)) break;
          if(fabs(K.K - xk) < S.tolK && fabs(K.d - dk) < 1e-9){ conv = true; break; }
          xk = K.K; dk = K.d; F = fitN::FitSources(lib, tr.data(), init, true, xk, 0, fit2p::kMaxSatIter, 6, dk); Pred(F); K = KofOld(Sf.mates, Y, zO, tO, nO, Sf.tref); } }
      Sf.F = F; Sf.K = K; Sf.rounds = rounds; Sf.stages = 1; Sf.converged = conv; Sf.applyK = Sf.prim.size() >= 2 && std::isfinite(K.K); Sf.K.fixed = !Sf.applyK; }
    // K_Q, delta_Q (applyMultiSIAB.C UpdateKQ :292-301)
    void UpdateKQOld(QuadFit& Q){
      std::vector<int> W; for(int c : quadPix[Q.q]) if(siabFit[c/PPS] < 0) W.push_back(c);
      YFn Ynf = [&](int c, int n)->double{ return ped[c] - raw[c*NS + n]; };
      Q.K = KofOld(W, Ynf, zQ, tQ, nQt, Q.tref); Q.fallback = false;
      if(Q.K.nAvg < kMinRecv && Q.fits.size() >= 2){ W.clear(); for(int c : quadPix[Q.q]){ const int fi = siabFit[c/PPS]; if(fi < 0) continue; if(IndexIn(R.siabs[fi].prim, c) < 0) W.push_back(c); }
        YFn Yf = [&](int c, int n)->double{ const SIABFit& Sf = R.siabs[siabFit[c/PPS]]; const double so = Sf.applyK ? Sf.K.K : 1.0, dd = Sf.applyK ? Sf.K.d : 0.0;
          return ped[c] - raw[c*NS + n] - so*ZDel(zOwn[c], tOwn[c], n, dd); };
        Q.K = KofOld(W, Yf, zQ, tQ, nQt, Q.tref); Q.fallback = true; }
      Q.applied = Q.nSrc >= 2 && std::isfinite(Q.K.K); Q.scQ = Q.applied ? Q.K.K : 1.0; Q.dQ = Q.applied ? Q.K.d : 0.0; Q.K.fixed = !Q.applied; }
    // re-fit rounds for >= 2 source SIABs (applyMultiSIAB.C :363-369 with its stop rule :331-340), no search for further SIABs
    void RefitRoundsOld(QuadFit& Q){
      auto Take = [&](){ std::vector<double> v; for(int k : Q.fits){ const SIABFit& Sf = R.siabs[k]; v.push_back(Sf.K.K); v.push_back(Sf.K.d);
          for(auto& q : Sf.F.s){ v.push_back(q.sat ? 0 : q.A); v.push_back(q.Origin()); } } v.push_back(Q.K.K); v.push_back(Q.K.d); return v; };
      auto Same = [&](const std::vector<double>& a, const std::vector<double>& b, double& dKm, double& dAm, double& dTm)->bool{ dKm = dAm = dTm = 0; if(a.size() != b.size()) return false; bool same = true; size_t i = 0;
        auto cmpK = [&](double x, double yv){ if(std::isnan(x) && std::isnan(yv)) return; const double dd = fabs(x - yv); if(!(dd < S.tolK)) same = false; if(std::isfinite(dd)) dKm = std::max(dKm, dd); else same = false; };
        auto cmpD = [&](double x, double yv){ if(fabs(x - yv) > 1e-9) same = false; };
        for(int k : Q.fits){ cmpK(a[i], b[i]); i++; cmpD(a[i], b[i]); i++;
          for(size_t j = 0; j < R.siabs[k].F.s.size(); j++){ const double dA = fabs(a[i] - b[i]); i++; const double dT = fabs(a[i] - b[i]); i++;
            dAm = std::max(dAm, dA); dTm = std::max(dTm, dT); if(!(dA < S.tolA) || !(dT < S.tolT)) same = false; } }
        cmpK(a[i], b[i]); i++; cmpD(a[i], b[i]); return same; };
      Q.converged = false;
      for(int r = 1; r <= kMaxRefitOld; r++){ const std::vector<double> before = Take();
        for(int k : Q.fits){ UpdateKQOld(Q); std::vector<double> tr; CleanTrace(R.siabs[k], Q.fits.size() >= 2, Q.scQ, Q.dQ, tr); FitSIABOld(R.siabs[k], tr, S.verbose >= 2); RebuildQ(Q); }
        UpdateKQOld(Q); Q.rounds++; double dK, dA, dT; const bool same = Same(before, Take(), dK, dA, dT);
        char h[256]; snprintf(h, sizeof h, "Q%d re-fit round %d: K_Q %.4f d_Q %+.1f (largest change: K %.4f, A %.3f ADC, t %.4f ns)", Q.q, Q.rounds, Q.K.K, Q.K.d, dK, dA, dT);
        Q.hist.push_back(h); if(S.verbose >= 1) printf("  %s\n", h);
        if(same){ Q.converged = true; break; } } }

    // ---- 5. correction (applyMultiSIAB.C :374-384, same arithmetic) + roles ----
    void Apply(){
      R.corrected = raw;
      for(QuadFit& Q : R.quads) for(int c : quadPix[Q.q]){ Pixel& P = R.pix[c]; const int fi = siabFit[c/PPS];
        P.role = fi >= 0 ? kMate : kQuad; P.scaleQ = Q.scQ; P.delayQ = Q.dQ;
        if(fi >= 0){ const SIABFit& Sf = R.siabs[fi]; const int si = IndexIn(Sf.prim, c);
          if(si >= 0){ P.role = kPrimary; P.primary = true; P.order = si; P.scaleOwn = Sf.F.xscale; P.delayOwn = Sf.F.xshift; }
          else if(Sf.applyK){ P.scaleOwn = Sf.K.K; P.delayOwn = Sf.K.d; } else { P.scaleOwn = 1.0; P.delayOwn = 0; } } }
      for(QuadFit& Q : R.quads) for(int c : quadPix[Q.q]){ Pixel& P = R.pix[c]; P.nOwn = nOwn[c]; P.nQ = nQt[c]; if(!(nOwn[c] + nQt[c])) continue;
        const bool satSrc = P.role == kPrimary && R.siabs[siabFit[c/PPS]].F.s[P.order].sat;
        P.xOwn.assign(NS, 0); P.xQ.assign(NS, 0);
        for(int n = 0; n < NS; n++){ P.xOwn[n] = P.scaleOwn*ZDel(zOwn[c], tOwn[c], n, P.delayOwn); P.xQ[n] = P.scaleQ*ZDel(zQ[c], tQ[c], n, P.delayQ);
          if(satSrc && raw[c*NS + n] <= fit2p::kFloorADC){ P.floorKept++; continue; }
          R.corrected[c*NS + n] = raw[c*NS + n] + P.xOwn[n] + P.xQ[n]; } }
      // the primaries' own signal = their final joint fit (after the quadrant step's refits)
      for(const SIABFit& Sf : R.siabs) for(const fitN::Src& q : Sf.F.s){ Pixel& P = R.pix[q.pix]; P.fitStep = 1; P.t = q.Origin(); P.Aerr = P.corrKA = NAN;
        if(q.sat){ P.A = NAN; P.Aclip = q.Aclip; } else P.A = q.A; }
      R.nPrim = R.nSat = R.nWeak = 0; for(const SIABFit& Sf : R.siabs){ R.nPrim += Sf.prim.size(); for(int c : Sf.prim){ R.nSat += sat[c]; R.nWeak += weak[c]; } } }

    // ---- the event ----
    void Run(const std::vector<Int_t>& roi){
      R.set = S; fitN::SatFallback() = S.satFallback; Prep(); Trigger(roi);   // AS_SATFALLBACK -> fitNsource.h (2026-11-20)
      if(R.brightest < 0){ R.why = "no_readable_pixel"; R.corrected = raw; return; }
      if(S.primRule == 1) PrimariesPI(); else PrimariesOld();
      for(size_t k = 0; k < R.siabs.size(); k++){ R.siabs[k].order = k; siabFit[R.siabs[k].siab] = k; }
      if(S.verbose >= 1){ printf("xtr: trigger cell %d (%d ROI values) -> SIAB %d, fallback %d (cell MUSIC best %.1f ADC); brightest P%d %.1f ADC; %s; %zu SIABs with primaries:",
                                 R.trigCell, R.nroi, R.trigSIAB, R.trigFallback, R.cellBest, R.brightest, y[R.brightest], S.primRule ? "PI rule" : "old connected rule", R.siabs.size());
        for(const SIABFit& Sf : R.siabs){ printf(" %sS%d(Q%d):", Sf.trigger ? "T" : "", Sf.siab, Sf.quad); for(size_t i = 0; i < Sf.prim.size(); i++) printf(" P%d %.0f%s", Sf.prim[i], y[Sf.prim[i]], sat[Sf.prim[i]] ? "S" : weak[Sf.prim[i]] ? "W" : ""); printf(";"); }
        printf("\n"); }
      if(R.siabs.empty()){ R.ok = true; R.corrected = raw; return; }
      const bool cleanPrimPath = S.signals && S.seqClean && S.cleanPrim && S.primRule == 1;
      // quadrants: in the order their first SIAB appears (trigger SIAB's first, then by brightest primary)
      if(!cleanPrimPath) for(size_t k = 0; k < R.siabs.size(); k++){ int qi = -1; for(size_t j = 0; j < R.quads.size(); j++) if(R.quads[j].q == R.siabs[k].quad) qi = j;
        if(qi < 0){ QuadFit Q; Q.q = R.siabs[k].quad; R.quads.push_back(Q); qi = R.quads.size() - 1; } R.quads[qi].fits.push_back(k); }
      if(cleanPrimPath){
        // AS_CLEANPRIM 1: R.siabs rebuilt quadrant by quadrant as SIABs are fitted; the raw list = the candidates, in the raw order
        std::vector<SIABFit> rawList; rawList.swap(R.siabs); siabFit.assign(NSIAB, -1);
        std::vector<int> qOrder; for(const SIABFit& Sf : rawList) if(std::find(qOrder.begin(), qOrder.end(), Sf.quad) == qOrder.end()) qOrder.push_back(Sf.quad);
        for(int q : qOrder){ std::vector<SIABFit> cand; for(const SIABFit& Sf : rawList) if(Sf.quad == q) cand.push_back(Sf);
          R.quads.push_back(QuadFit()); R.quads.back().q = q;
          FitQuadCleanPrim(R.quads.back(), cand); QuadStepNew(R.quads.back()); } }
      else if(S.signals){
        // per quadrant (crosstalk crosses SIABs only inside a quadrant): its SIABs in order (trigger SIAB first, then by brightest primary);
        // AS_SEQCLEAN 1: the j-th SIAB (j >= 2) is fitted on traces cleaned of the earlier ones' quadrant crosstalk x the provisional K_Q
        for(QuadFit& Q : R.quads){
          for(size_t j = 0; j < Q.fits.size(); j++){ SIABFit& Sf = R.siabs[Q.fits[j]];
            if(j == 0 || !S.seqClean){ FitSIABNew(Sf, raw); }
            else { std::vector<double> tr; Sf.cleanK = Q.provK.back(); Sf.cleanD = Q.provD.back(); Sf.cleanFixed = Q.provFixed.back();
              for(size_t i = 0; i < j; i++) Sf.cleanOf.push_back(R.siabs[Q.fits[i]].siab);
              CleanTrace(Sf, true, Sf.cleanK, Sf.cleanD, tr);                   // zQ of Sf's pixels = the SIABs in (RebuildQ in QuadProvisional)
              std::string of; for(size_t i = 0; i < Sf.cleanOf.size(); i++) of += (i ? ",S" : "S") + std::to_string(Sf.cleanOf[i]);
              char h[384]; snprintf(h, sizeof h, "S%d fitted on traces cleaned of the quadrant crosstalk of %s x K_Q %.4f delayed %+.1f (provisional%s)%s",
                                   Sf.siab, of.c_str(), Sf.cleanK, Sf.cleanD, Sf.cleanFixed ? ", K fixed 1" : "", Sf.floorDropped ? Form("; %d floor samples left the floor", Sf.floorDropped) : "");
              Sf.hist.push_back(h); if(S.verbose >= 1) printf("  %s\n", h);
              FitSIABNew(Sf, tr); }
            if(S.seqClean && j + 1 < Q.fits.size()) QuadProvisional(Q, j + 1); }
          QuadStepNew(Q); } }
      else {
        for(QuadFit& Q : R.quads){
          for(int k : Q.fits){ SIABFit& Sf = R.siabs[k]; FitSIABOld(Sf, raw, S.verbose >= 2); Sf.Fraw = Sf.F; Sf.Kraw = Sf.K;
            if(S.verbose >= 1) printf("  S%d (Q%d): K_S %.4f +- %.4f (%s), delta_S %+.1f, mode B %d rounds %s;%s\n", Sf.siab, Sf.quad, Sf.K.K, Sf.K.Kerr, Sf.applyK ? "applied" : "N = 1, x 1",
                                      Sf.K.d, Sf.rounds, Sf.converged ? "converged" : "NOT converged", SrcText(Sf.F).c_str()); }
          RebuildQ(Q); UpdateKQOld(Q);
          char h[256]; snprintf(h, sizeof h, "Q%d after the SIAB fits: K_Q %.4f d_Q %+.1f (%s%s, %d px)", Q.q, Q.K.K, Q.K.d, Q.applied ? "applied" : "x 1", Q.fallback ? ", from source SIABs" : "", Q.K.nAvg);
          Q.hist.push_back(h); if(S.verbose >= 1) printf("  %s\n", h);
          if(Q.fits.size() >= 2) RefitRoundsOld(Q); } }
      Apply(); R.ok = true;
      if(S.verbose >= 1){ printf("xtr RESULT: %d primaries (%d saturated) in %zu SIABs, %zu quadrants;", R.nPrim, R.nSat, R.siabs.size(), R.quads.size());
        for(const SIABFit& Sf : R.siabs) printf(" S%d K_S %.4f d %+.1f%s", Sf.siab, Sf.K.K, Sf.K.d, Sf.converged ? "" : " (NOT converged)");
        for(const QuadFit& Q : R.quads) printf(" | Q%d K_Q %.4f d %+.1f%s", Q.q, Q.scQ, Q.dQ, Q.converged ? "" : " (NOT converged)");
        printf("; flags %s\n", R.Flags().c_str()); } }
  };

  // ---------------- the model ----------------
  class Model {
  public:
    bool Open(const std::string& path){ return fLib.Open(path); }
    xtalk::Library& Lib(){ return fLib; }
    // traces as IEvent::GetSignalValue() (one vector per pixel; a pixel with fewer than 512 samples is unreadable)
    Result Correct(const std::vector<std::vector<Int_t>>& tr, const std::vector<Int_t>& roi, const Settings& s){
      std::vector<double> raw(NPIX*NS, 0); std::vector<char> present(NPIX, 0);
      for(int c = 0; c < NPIX && c < (int)tr.size(); c++){ if((int)tr[c].size() < NS) continue; present[c] = 1; for(int n = 0; n < NS; n++) raw[c*NS + n] = tr[c][n]; }
      return Run(raw, present, roi, s); }
    // a flat 256 x 512 trace array (the scans' raw[] Short_t, or double)
    template <class T> Result Correct(const T* tr, const std::vector<Int_t>& roi, const Settings& s){
      std::vector<double> raw(tr, tr + NPIX*NS); std::vector<char> present(NPIX, 1); return Run(raw, present, roi, s); }
  private:
    xtalk::Library fLib;
    Result Run(std::vector<double>& raw, const std::vector<char>& present, const std::vector<Int_t>& roi, const Settings& s){
      Result R; Work W(fLib, s, R); W.raw.swap(raw); W.present = present;
      try { W.Run(roi); }
      catch(const TimeUp&){                                    // AS_MAXSEC: out of time - nothing subtracted, the fits so far dropped
        R.ok = false; R.why = "time_limit"; R.corrected = W.raw;
        R.nPrim = R.nSat = R.nWeak = 0; for(const SIABFit& Sf : R.siabs){ R.nPrim += Sf.prim.size(); for(int c : Sf.prim){ R.nSat += W.sat[c]; R.nWeak += W.weak[c]; } }   // how big it was
        R.siabs.clear(); R.quads.clear();
        for(Pixel& p : R.pix){ p.nOwn = 0; p.nQ = 0; } }
      return R; }
  };
}
#endif
