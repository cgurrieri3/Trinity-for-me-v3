// =====================================================================================
//  fit2primary.h  (crosstalkremoval/twoprimary, new 2026-11-06)
//
//  The two-primary fit of the analysis note v2.1 Section 4 (trinity_crosstalk_implementation-2.pdf, eq. 5) with the
//  1-primary template library (../library/CrosstalkTemplates.h, CrosstalkTemplates_v1.root). Your request 2026-11-06:
//  "apply the templates created for each pixel from the one primary to the events found with 2 pixel primaries", "fit the
//  primary signals together - using the 2 amplitudes and the 2 times". Your choices (2026-11-06): the chi2 uses the two
//  primary traces only; the receivers get eq. 6 as written (applytemplates2primary.C).
//
//  a, b = the two primaries (same SIAB: each is a SIAB mate, i.e. a receiver, of the other). y = pedestal - raw (library
//  convention, pedestal = mean of samples 0-99). Model in the two primary channels (eq. 5 for M = 2):
//      y_a(n) = A_a P_a(10n - t_a) + X_ab(n)        y_b(n) = A_b P_b(10n - t_b) + X_ba(n)
//  P = the library primary template (peak 1 at u = 0). X_ab = b's crosstalk into a, the library template of SOURCE b,
//  RECEIVER a: A_b < 1500 ADC -> A_b T_low(10n - t_b) (case 0, linear in A_b); A_b >= 1500 ADC -> C_high(10n - t_b)
//  (case 1, fixed ADC shape); b saturated -> C_run(10n - t_half_b) (cases 3-6 by floor run 1-4).
//
//  Both unsaturated: chi2 = sum over n = k0_a-4..k0_a+6 of (y_a - model_a)^2 + sum over n = k0_b-4..k0_b+6 of
//  (y_b - model_b)^2 (xtalk::FitPrimary's window, unweighted like it). For fixed (t_a, t_b) the model is linear in
//  (A_a, A_b): 2x2 normal equations, solved exactly. (t_a, t_b): 0.25 ns grid over +-10 ns around 10 k0 each (81 x 81),
//  then FitPrimary's parabola along t_a and along t_b through the best grid point, amplitudes solved again there. The
//  mate cases start from the separate single fits; when a joint A crosses 1500 ADC the case is switched and the fit
//  repeated; a case that flips back and forth keeps the lower chi2 (flag split_flip).
//  One saturated: its floor run and t_half from its rising edge (buildtemplates_sat.C:237-245); the other's A, t by
//  FitPrimary on y - C_run(10n - t_half); t_half measured again on y_sat - X(A, t); repeated until both times move
//  < 0.01 ns. Both saturated: both t_half and floor runs, each measured again without the other's crosstalk, same loop.
//  XTERMS = 0: no cross terms (regression: must give xtalk::FitPrimary on each primary).
//  xscale (2026-11-06, default 1 = unchanged): every cross term X is multiplied by it (Solve's linear column and fixed term,
//  Cross(), the saturated loop, the chi2). Your request "show both": the primaries fitted with the other's crosstalk at K = 1
//  (mode A) and at K_sum x it, iterated with the SIAB-average K_sum (mode B, applytemplates2primary.C XKFIT = 1).
// =====================================================================================
#ifndef FIT2PRIMARY_H
#define FIT2PRIMARY_H
#include "../library/CrosstalkTemplates.h"
#include <vector>
#include <string>
#include <map>
#include <cmath>
#include <cstdio>
#include <algorithm>

namespace fit2p {
  const int    kPixels = 256, kSamples = 512, kPixelsPerSIAB = 16;
  const double kADCperPE = 24.1;
  const int    kW0 = 230, kW1 = 250;                       // primary peak search (ACCESS.md, xtalk::FitPrimary's k0)
  const int    kFitFirst = -4, kFitLast = 6;               // fit window around k0 (xtalk::FitPrimary)
  const int    kScan = 40; const double kStep = 0.25;      // t scan: +-40 steps of 0.25 ns = +-10 ns (xtalk::FitPrimary)
  const int    kFloorFirst = 200, kFloorLast = 299, kEdgeSearch = 8;   // buildtemplates_sat.C:95-96
  const double kFloorADC = 1;
  const int    kMaxCaseRounds = 4, kMaxSatIter = 8;
  const double kSatTolNs = 0.01;

  struct Prim {
    int pix = -1; bool sat = false;
    int k0 = -1;                         // unsat: largest y in 230-250 (first one); sat: first lowest raw sample in 230-250
    double ped = 0, rms = 0;             // pedestal (0-99) and its rms, ADC
    double A1 = NAN, t1 = NAN;           // unsat: single fit, xtalk::FitPrimary of this primary alone
    double A = NAN, t = NAN;             // unsat: joint fit
    int nFloor = 0, kf = -1;             // sat: samples at the floor (raw <= 1) in 200-299, first of them
    double Aclip = NAN, thalf1 = NAN, thalf = NAN;   // sat: pedestal - lowest raw; t_half of the raw edge / with the other's crosstalk removed
    int caseM = -1, caseQ = -1;          // library case for this source's SIAB mates (0/1 or 3-6) and quadrant pixels (2 or 3-6); -1 = none
    bool weak = false;                   // weak primary (AS_WEAKADC on, DECISIONS 121; set by ../allsignal/CrosstalkRemoval.h MakeSrc): cases 7 mates_weak / 8 quadrant_weak
    double Origin() const { return sat ? thalf : t; }     // time origin of its templates, ns
    double Apred()  const { return sat ? 0 : A; }         // amplitude given to Library::Predict (ignored for cases 1, 3-6)
  };

  struct Fit {
    Prim p[2];
    int category = 0;                    // 1 both unsat, 2 both sat, 3 one of each (read2primary.h)
    double chi2 = NAN, chi2single = NAN; // unweighted, on the fit windows of the unsaturated primaries: joint / the separate fits
    double chi2w = NAN, chi2wSingle = NAN; int ndf = 0, ndfSingle = 0;  // weighted by sigma = max(1, pedestal rms) per channel
    int rounds = 0, satIter = 0;
    double xscale = 1;                   // the factor every cross term was multiplied by (1 = the library as it is)
    bool splitFlip = false, tEdge = false, refineWorse = false, noCross[2] = {false, false};
    std::string Flags() const { std::string s;
      auto add = [&](const char* f){ if(!s.empty()) s += ","; s += f; };
      if(splitFlip) add("split_flip"); if(tEdge) add("t_at_scan_edge"); if(refineWorse) add("parabola_worse");
      if(noCross[0]) add("no_cross_template_from_a"); if(noCross[1]) add("no_cross_template_from_b");
      for(int m = 0; m < 2; m++) if(p[m].sat && p[m].caseM < 0) add(m == 0 ? "a_floor_run_without_template" : "b_floor_run_without_template");
      return s.empty() ? std::string("ok") : s; }
  };

  // the template row of receiver r for source s in case cs; nullptr when the library has none or the pair had no build event
  inline const std::vector<float>* Row(xtalk::Library& lib, int s, int cs, int r){
    if(cs < 0) return nullptr;
    const xtalk::SourceCase* sc = lib.Get(s, cs); if(!sc) return nullptr;
    const int i = sc->Row(r); if(i < 0) return nullptr;
    const xtalk::PairInfo* pi = lib.Pair(s, cs, r); if(pi && pi->events <= 0) return nullptr;
    return &sc->T[i];
  }

  // floor run, first floor sample, A_clip and t_half of a saturated primary, as buildtemplates_sat.C:237-245.
  // raw = its raw trace (floor test), ys = its signal (pedestal - raw), possibly with another source's crosstalk removed.
  inline bool SatEdge(const short* raw, double ped, const std::vector<double>& ys, int& nFloor, int& kf, double& Aclip, double& thalf){
    nFloor = 0; kf = -1;
    for(int n = kFloorFirst; n <= kFloorLast; n++) if(raw[n] <= kFloorADC){ nFloor++; if(kf < 0) kf = n; }
    if(nFloor == 0) return false;
    Aclip = ped - *std::min_element(raw, raw + kSamples);
    const double L = 0.5*Aclip; int k = kf - 1;
    while(k > kf - kEdgeSearch && ys[k] >= L) k--;
    if(ys[k] >= L) return false;
    thalf = 10.0*(k + (L - ys[k])/(ys[k+1] - ys[k]));
    return true;
  }

  // one evaluation of the joint unsaturated model at (ta, tb): amplitudes from the 2x2 normal equations, unweighted chi2.
  // Xab = template of source b into receiver a (nullptr = none), linB = it scales with A_b; Xba, linA likewise.
  struct Eval { double A[2] = {0, 0}; double chi2 = 1e300; bool ok = false; };
  inline Eval Solve(const std::vector<double>& ya, const std::vector<double>& yb, int k0a, int k0b,
                    const std::vector<float>& Pa, const std::vector<float>& Pb,
                    const std::vector<float>* Xab, bool linB, const std::vector<float>* Xba, bool linA, double ta, double tb, double xs = 1){
    double S00 = 0, S01 = 0, S11 = 0, R0 = 0, R1 = 0, dd = 0;
    for(int n = k0a + kFitFirst; n <= k0a + kFitLast; n++){        // channel a: col0 = P_a, col1 = X_ab (if linear)
      const double c0 = xtalk::Interp(Pa, 10.0*n - ta);
      const double x = Xab ? xs*xtalk::Interp(*Xab, 10.0*n - tb) : 0;
      const double c1 = linB ? x : 0, K = linB ? 0 : x, d = ya[n] - K;
      S00 += c0*c0; S01 += c0*c1; S11 += c1*c1; R0 += d*c0; R1 += d*c1; dd += d*d; }
    for(int n = k0b + kFitFirst; n <= k0b + kFitLast; n++){        // channel b: col0 = X_ba (if linear), col1 = P_b
      const double c1 = xtalk::Interp(Pb, 10.0*n - tb);
      const double x = Xba ? xs*xtalk::Interp(*Xba, 10.0*n - ta) : 0;
      const double c0 = linA ? x : 0, K = linA ? 0 : x, d = yb[n] - K;
      S00 += c0*c0; S01 += c0*c1; S11 += c1*c1; R0 += d*c0; R1 += d*c1; dd += d*d; }
    Eval e; const double det = S00*S11 - S01*S01;
    if(S00 <= 0 || S11 <= 0 || det <= 0) return e;
    if(S01 == 0){ e.A[0] = R0/S00; e.A[1] = R1/S11; }               // decoupled (XTERMS = 0): xtalk::FitPrimary's a = syt/stt
    else { e.A[0] = (R0*S11 - R1*S01)/det; e.A[1] = (R1*S00 - R0*S01)/det; }
    e.chi2 = dd - e.A[0]*R0 - e.A[1]*R1;                             // = sum (d - model)^2 at the least-squares amplitudes
    e.ok = true; return e;
  }

  // the joint unsaturated fit for given mate cases (cA for a's crosstalk into b, cB for b's into a)
  struct JointResult { double A[2] = {0, 0}, t[2] = {0, 0}, chi2 = 1e300; bool tEdge = false, refineWorse = false, ok = false; };
  inline JointResult FitJoint(xtalk::Library& lib, const Prim& a, const Prim& b, const std::vector<double>& ya, const std::vector<double>& yb,
                              const std::vector<float>& Pa, const std::vector<float>& Pb, int cA, int cB, bool XTERMS, double xs = 1){
    const std::vector<float>* Xab = XTERMS ? Row(lib, b.pix, cB, a.pix) : nullptr;   // b -> a
    const std::vector<float>* Xba = XTERMS ? Row(lib, a.pix, cA, b.pix) : nullptr;   // a -> b
    const bool linB = Xab && xtalk::Library::LinearCase(cB), linA = Xba && xtalk::Library::LinearCase(cA);
    const double ca = 10.0*a.k0, cb = 10.0*b.k0; const int N = 2*kScan + 1;
    std::vector<double> chi(N*N, 1e300); double best = 1e300; int ia = kScan, ib = kScan;
    for(int i = 0; i < N; i++) for(int j = 0; j < N; j++){
      Eval e = Solve(ya, yb, a.k0, b.k0, Pa, Pb, Xab, linB, Xba, linA, ca + kStep*(i - kScan), cb + kStep*(j - kScan), xs);
      chi[i*N + j] = e.chi2; if(e.ok && e.chi2 < best){ best = e.chi2; ia = i; ib = j; } }
    JointResult r; double ta = ca + kStep*(ia - kScan), tb = cb + kStep*(ib - kScan);
    if(ia > 0 && ia < N - 1){ const double d = chi[(ia-1)*N + ib] - 2*chi[ia*N + ib] + chi[(ia+1)*N + ib];
      if(d > 0) ta += kStep*0.5*(chi[(ia-1)*N + ib] - chi[(ia+1)*N + ib])/d; } else r.tEdge = true;
    if(ib > 0 && ib < N - 1){ const double d = chi[ia*N + ib - 1] - 2*chi[ia*N + ib] + chi[ia*N + ib + 1];
      if(d > 0) tb += kStep*0.5*(chi[ia*N + ib - 1] - chi[ia*N + ib + 1])/d; } else r.tEdge = true;
    Eval e = Solve(ya, yb, a.k0, b.k0, Pa, Pb, Xab, linB, Xba, linA, ta, tb, xs);
    r.refineWorse = e.chi2 > best;                                   // taken anyway, as xtalk::FitPrimary does; counted
    r.A[0] = e.A[0]; r.A[1] = e.A[1]; r.t[0] = ta; r.t[1] = tb; r.chi2 = e.chi2; r.ok = e.ok;
    return r;
  }

  // unweighted chi2 of xtalk::FitPrimary's single fit (A, t0) on its window
  inline double SingleChi2(const std::vector<double>& y, int k0, const std::vector<float>& P, double A, double t0, double sigma = 1){
    double s = 0; for(int n = k0 + kFitFirst; n <= k0 + kFitLast; n++){ const double r = (y[n] - A*xtalk::Interp(P, 10.0*n - t0))/sigma; s += r*r; } return s; }

  // the cross term of primary m (fitted / measured) into the other primary at sample n, ADC
  inline double Cross(xtalk::Library& lib, const Prim& src, const Prim& rcv, int n, double xs = 1){
    const std::vector<float>* T = Row(lib, src.pix, src.caseM, rcv.pix); if(!T) return 0;
    const double v = xs*xtalk::Interp(*T, 10.0*n - src.Origin());
    return xtalk::Library::LinearCase(src.caseM) ? src.A*v : v; }

  // the whole fit of one event. raw = 256 x 512 raw ADC; p[0], p[1] arrive with pix, sat, k0, ped, rms set.
  inline Fit FitEvent(xtalk::Library& lib, const short* raw, Prim pa, Prim pb, bool XTERMS, bool VERBOSE, double xscale = 1){
    Fit F; F.p[0] = pa; F.p[1] = pb; F.xscale = xscale;
    std::vector<double> y[2];
    for(int m = 0; m < 2; m++){ y[m].assign(kSamples, 0); const short* r = raw + F.p[m].pix*kSamples;
      for(int n = 0; n < kSamples; n++) y[m][n] = F.p[m].ped - r[n]; }
    const int nsat = F.p[0].sat + F.p[1].sat; F.category = nsat == 0 ? 1 : nsat == 2 ? 2 : 3;
    const std::vector<float>* P[2] = {nullptr, nullptr};
    for(int m = 0; m < 2; m++) if(!F.p[m].sat){ P[m] = lib.Primary(F.p[m].pix);
      if(!P[m]){ printf("fit2primary: no primary template for P%d\n", F.p[m].pix); return F; }
      xtalk::FitPrimary(y[m], F.p[m].k0, *P[m], F.p[m].A1, F.p[m].t1); }
    for(int m = 0; m < 2; m++) if(F.p[m].sat){
      if(!SatEdge(raw + F.p[m].pix*kSamples, F.p[m].ped, y[m], F.p[m].nFloor, F.p[m].kf, F.p[m].Aclip, F.p[m].thalf1))
        printf("fit2primary: P%d saturated but no floor sample / rising edge\n", F.p[m].pix);
      F.p[m].thalf = F.p[m].thalf1;
      F.p[m].caseM = F.p[m].caseQ = xtalk::Library::SatCase(F.p[m].nFloor); }

    if(F.category == 1){
      // ---- both unsaturated: 2 amplitudes + 2 times, case loop ----
      int cA = xtalk::Library::UnsatCase(F.p[0].A1, true), cB = xtalk::Library::UnsatCase(F.p[1].A1, true);
      std::map<std::pair<int,int>, JointResult> tried; JointResult use;
      for(int round = 1; round <= kMaxCaseRounds; round++){
        JointResult r = FitJoint(lib, F.p[0], F.p[1], y[0], y[1], *P[0], *P[1], cA, cB, XTERMS, xscale);
        tried[{cA, cB}] = r; F.rounds = round;
        const int nA = xtalk::Library::UnsatCase(r.A[0], true), nB = xtalk::Library::UnsatCase(r.A[1], true);
        if(VERBOSE) printf("  joint round %d: cases a %s b %s -> A_a %.1f A_b %.1f ADC, t_a %.2f t_b %.2f ns, chi2 %.1f\n",
                           round, xtalk::CaseName(cA), xtalk::CaseName(cB), r.A[0], r.A[1], r.t[0], r.t[1], r.chi2);
        if(nA == cA && nB == cB){ use = r; break; }
        if(tried.count({nA, nB})){ F.splitFlip = true; double b = 1e300;
          for(auto& kv : tried) if(kv.second.chi2 < b){ b = kv.second.chi2; use = kv.second; cA = kv.first.first; cB = kv.first.second; }
          break; }
        cA = nA; cB = nB; use = r;
      }
      F.p[0].A = use.A[0]; F.p[0].t = use.t[0]; F.p[1].A = use.A[1]; F.p[1].t = use.t[1];
      F.p[0].caseM = cA; F.p[1].caseM = cB; F.p[0].caseQ = F.p[1].caseQ = xtalk::kQuadrant;
      F.tEdge = use.tEdge; F.refineWorse = use.refineWorse; F.chi2 = use.chi2;
      F.chi2single = SingleChi2(y[0], F.p[0].k0, *P[0], F.p[0].A1, F.p[0].t1) + SingleChi2(y[1], F.p[1].k0, *P[1], F.p[1].A1, F.p[1].t1);
    } else {
      // ---- one or both saturated: the saturated ones' t_half measured, the unsaturated one fitted, alternated ----
      for(int m = 0; m < 2; m++) if(!F.p[m].sat){ F.p[m].A = F.p[m].A1; F.p[m].t = F.p[m].t1;
        F.p[m].caseM = xtalk::Library::UnsatCase(F.p[m].A, true); F.p[m].caseQ = xtalk::kQuadrant; }
      if(XTERMS) for(int it = 1; it <= kMaxSatIter; it++){
        F.satIter = it; double moved = 0;
        for(int m = 0; m < 2; m++){
          const Prim& o = F.p[1-m]; Prim& me = F.p[m];
          std::vector<double> yc = y[m]; for(int n = 0; n < kSamples; n++) yc[n] -= Cross(lib, o, me, n, xscale);
          if(me.sat){ int nf, kf; double ac, th;
            if(SatEdge(raw + me.pix*kSamples, me.ped, yc, nf, kf, ac, th)){ moved = std::max(moved, fabs(th - me.thalf)); me.thalf = th; } }
          else { double A, t; xtalk::FitPrimary(yc, me.k0, *P[m], A, t); moved = std::max(moved, fabs(t - me.t)); me.A = A; me.t = t;
            me.caseM = xtalk::Library::UnsatCase(A, true); }
        }
        if(VERBOSE) printf("  saturated loop %d: largest time change %.4f ns\n", it, moved);
        if(moved < kSatTolNs) break;
      }
      for(int m = 0; m < 2; m++) if(!F.p[m].sat){
        std::vector<double> yc = y[m]; for(int n = 0; n < kSamples; n++) yc[n] -= XTERMS ? Cross(lib, F.p[1-m], F.p[m], n, xscale) : 0;
        F.chi2 = SingleChi2(yc, F.p[m].k0, *P[m], F.p[m].A, F.p[m].t); F.chi2single = SingleChi2(y[m], F.p[m].k0, *P[m], F.p[m].A1, F.p[m].t1); }
    }
    for(int m = 0; m < 2; m++) F.noCross[m] = XTERMS && !Row(lib, F.p[m].pix, F.p[m].caseM, F.p[1-m].pix);

    // weighted chi2 / ndf for the log (sigma = max(1, pedestal rms) per channel), the unsaturated channels only
    F.chi2w = F.chi2wSingle = 0; F.ndf = F.ndfSingle = 0;
    for(int m = 0; m < 2; m++){ if(F.p[m].sat) continue; const double sg = std::max(1.0, F.p[m].rms);
      for(int n = F.p[m].k0 + kFitFirst; n <= F.p[m].k0 + kFitLast; n++){
        const double model = F.p[m].A*xtalk::Interp(*P[m], 10.0*n - F.p[m].t) + (XTERMS ? Cross(lib, F.p[1-m], F.p[m], n, xscale) : 0);
        const double r = (y[m][n] - model)/sg, r1 = (y[m][n] - F.p[m].A1*xtalk::Interp(*P[m], 10.0*n - F.p[m].t1))/sg;
        F.chi2w += r*r; F.chi2wSingle += r1*r1; }
      F.ndf += (kFitLast - kFitFirst + 1) - 2; F.ndfSingle += (kFitLast - kFitFirst + 1) - 2; }
    return F;
  }
}
#endif
