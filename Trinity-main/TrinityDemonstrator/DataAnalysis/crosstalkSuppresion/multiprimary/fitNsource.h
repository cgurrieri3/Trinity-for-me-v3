// =====================================================================================
//  fitNsource.h  (crosstalkremoval/multiprimary, new 2026-11-06)
//
//  N crosstalk SOURCES in one event (your request 2026-11-06: "come up with a scheme for building off 2 primaries to
//  3-4-5-6 primaries. For now lets start with the brightest pixel is the primary and then other primaries become
//  'secondaries' where the secondaries cut off for now is 20 PE"). Plan: ~/.claude/plans/so-we-want-to-peppy-thimble.md,
//  Part 2. Kept SEPARATE: reads ../library/ and ../twoprimary/fit2primary.h (Prim, Row, SatEdge, constants), changes neither.
//
//  1  FindSources (your decisions 2026-11-06): primary = the brightest pixel of the camera (largest signal y = pedestal - raw
//     in samples 230-250; readable, not flat); secondaries = pixels IN THE PRIMARY'S SIAB with RAW signal >= secPE (20 PE,
//     before any correction: "so that the crosstalk corrections can be applied linearly") that are connected to the primary
//     through such pixels ("secondaries need to be neighbours or in clusters": touching incl. diagonals, CameraBin). A pixel
//     >= secPE in the SIAB but not connected, and pixels >= secPE outside the SIAB, are counted, not used.
//     REMINDER (you asked): the raw cut is to be rethought; a saturated primary alone gives its SIAB pixels 17.5-24.5 PE.
//  2  FitSources: the joint fit of all N (note eq. 5 for M = N). y_i = A_i P_i(10n - t_i) + sum_{j != i} xs X_ji(n) in each
//     unsaturated source's window k0-4..k0+6; X_ji = the library template of source j into receiver i (SIAB mate case of j if
//     same SIAB, else its quadrant case): linear in A_j for mates_low / quadrant, fixed shape for mates_high / saturated.
//     - At fixed times the unsaturated amplitudes solve one |U| x |U| linear system (normal equations, exact).
//     - Times, sweeps over the sources in index order: a saturated source's t_half from its rising edge with the others'
//       crosstalk removed (fit2p::SatEdge, buildtemplates_sat.C rule); unsaturated times on xtalk::FitPrimary's grid (0.25 ns,
//       +-10 ns around 10 k0) + parabola, ALL unsaturated amplitudes solved again at every grid point: one unsaturated
//       source -> its time alone; 2..maxPairScan (6) -> every PAIR of unsaturated times on the 81 x 81 grid (fit2p::FitJoint),
//       pairs in turn; more -> one time at a time (flag cd_1d). One time at a time alone got stuck in a worse minimum in 10 of
//       446 both-unsaturated pool events (first regression, 2026-11-06), so pairs. Mates cases follow A at once (1500 ADC).
//     - Sweeps repeat until every time moved < 0.01 ns over the whole sweep (fit2primary.h kSatTolNs; NET change from
//       the start to the end of the sweep, 2026-11-06: with 3+ unsaturated sources two pair scans can move one time
//       +0.04 / -0.04 ns forever at an unchanged chi2), at most maxSweeps (default 8 = fit2primary.h kMaxSatIter); a
//       mates-case set that comes back = fit2p's split_flip: the lowest-chi2 sweep is kept.
//     - xs = the cross-term factor (mode B: K_sum of the SIAB pixels without source, iterated by the caller; 1 = mode A).
//     - xshift (2026-11-09, your "the readout clock between pixels can be one time bin out of phase"): the cross terms are
//       delayed by xshift whole samples, X_ji(10 (n - xshift) - t_j); the caller sets it to the SIAB average's delta_S (-1/0/+1).
//       Default 0 = the arithmetic before (10.0*(n - 0) == 10.0*n exactly).
//       2026-11-12 (plan continuring-to-work-in-enumerated-quasar, Part 1): xshift is a double, so the caller can pass a delta on the
//       0.1-sample grid (MP_XSHIFT 2). Whole-sample values give the same numbers as the int version (n - 1.0 == n - 1 exactly).
//     With one source this is xtalk::FitPrimary exactly, with two it is fit2p::FitEvent exactly (regressNsource.C).
//     2026-11-12 (plan continuring-to-work-in-enumerated-quasar, Part 3 step 3.3): FitSources and SatEdgeT take the trace as a template
//     type TraceT: short = the raw ADC as before, double = a CLEANED trace (raw + the other SIABs' predicted quadrant crosstalk,
//     ../multisiab/applyMultiSIAB.C). Same arithmetic: y = ped - trace[n], floor samples = trace <= 1 ADC (SatEdgeT = fit2p::SatEdge's
//     body with the pointer type as a template). Backup fitNsource.h.bak20261112_shorttrace.
// =====================================================================================
#ifndef FITNSOURCE_H
#define FITNSOURCE_H
#include "../twoprimary/fit2primary.h"
#include <vector>
#include <string>
#include <set>
#include <map>
#include <cmath>
#include <cstdio>
#include <algorithm>

namespace fitN {
  using Src = fit2p::Prim;
  const int kPixels = fit2p::kPixels, kSamples = fit2p::kSamples, kPPS = fit2p::kPixelsPerSIAB;
  const double kADCperPE = fit2p::kADCperPE;

  // the case of source s's template in receiver r: the source's mates case in its own SIAB, its quadrant case elsewhere
  inline int CaseFor(const Src& s, int r){ return (s.pix/kPPS == r/kPPS) ? s.caseM : s.caseQ; }
  inline bool Linear(int cs){ return xtalk::Library::LinearCase(cs); }

  // Saturated-template fallback (2026-11-20, user: "when a template does not exist for an event like 4 saturated bins instead of 3
  // then it should fall back to 3"; switch AS_SATFALLBACK in ../allsignal/CrosstalkRemoval.h, which sets SatFallback()):
  // a saturated source whose floor-run template is not in the library takes the next LOWER floor run the library has for that
  // pixel (4 -> 3 -> 2 -> 1). The used run is caseM - kSatRun1 + 1; the source's nFloor keeps the measured run (the log compares
  // the two). SatFallback() = 0 (default, every older caller) == SatCase exactly; 1 = runs 1-4 only (floor runs >= 5 keep SatCase -1,
  // no template, as before); 2 = also floor runs >= 5 (user 2026-11-20: "yes 4 then 3"): they start at run 4, then step down the same way.
  inline int& SatFallback(){ static int on = 0; return on; }
  // Weak primaries (2026-11-27, DECISIONS 121; switch AS_WEAKADC / AS_WEAKLIB in ../allsignal/CrosstalkRemoval.h, which sets Src::weak):
  // an unsaturated source marked weak takes the weak cases 7 mates_weak / 8 quadrant_weak (linear, from the AS_WEAKLIB file) at every
  // amplitude, instead of UnsatCase(A) / kQuadrant. The two case setters below (FitSources init + SetAmps) are the only ones; weak = false
  // (every older caller, switch unset) == before exactly. Port of lowamp/weak100/model/multiprimary/fitNsource.h (1201fe87-based test copy).
  inline int SatCaseFor(xtalk::Library& lib, int pix, int nFloor){ int cs = xtalk::Library::SatCase(nFloor);
    if(SatFallback() >= 2 && cs < 0 && nFloor >= 5) cs = xtalk::kSatRun4;
    if(SatFallback() && cs >= 0) while(cs > xtalk::kSatRun1 && !lib.Get(pix, cs)) cs--;
    return cs; }

  // source s's predicted crosstalk in receiver pixel r at sample n, ADC (signal polarity), x xs, delayed by xshift samples.
  // Same arithmetic as fit2p::Cross when xshift = 0.
  inline double Cross(xtalk::Library& lib, const Src& s, int r, int n, double xs = 1, double xshift = 0){
    const int cs = CaseFor(s, r); const std::vector<float>* T = fit2p::Row(lib, s.pix, cs, r); if(!T) return 0;
    const double v = xs*xtalk::Interp(*T, 10.0*(n - xshift) - s.Origin());
    return Linear(cs) ? s.A*v : v; }

  // ---------------- 1. sources ----------------
  struct Found {
    std::vector<int> sources;            // primary first, then the secondaries by decreasing signal
    std::vector<double> pe;              // their raw signal (largest y in 230-250), PE
    std::vector<int> unconnected;        // >= secPE in the primary's SIAB, not connected to it
    int nOutside = 0; double maxOutsidePE = 0;   // >= secPE outside the primary's SIAB
  };
  // raw = 256 x 512; ped, rms per channel; ok = readable. camBin(p, &x, &y) = camera bin of pixel p (CameraBin).
  template <class CamBin>
  inline Found FindSources(const short* raw, const std::vector<double>& ped, const std::vector<double>& rms, const std::vector<char>& ok,
                           double secPE, double flatADC, CamBin camBin){
    Found F; std::vector<double> pe(kPixels, -1e9);
    for(int c = 0; c < kPixels; c++){ if(!ok[c] || rms[c] < flatADC) continue; const short* r = raw + c*kSamples;
      pe[c] = (ped[c] - *std::min_element(r + fit2p::kW0, r + fit2p::kW1 + 1))/kADCperPE; }
    const int prim = std::max_element(pe.begin(), pe.end()) - pe.begin();
    const int siab = prim/kPPS;
    std::vector<char> in(kPixels, 0); std::vector<int> cand;
    for(int c = 0; c < kPixels; c++){ if(c == prim || pe[c] < secPE) continue;
      if(c/kPPS == siab) cand.push_back(c); else { F.nOutside++; F.maxOutsidePE = std::max(F.maxOutsidePE, pe[c]); } }
    // connected to the primary through >= secPE pixels of the SIAB (touching incl. diagonals)
    std::vector<int> cluster = {prim}; in[prim] = 1;
    for(size_t k = 0; k < cluster.size(); k++){ int x0, y0; camBin(cluster[k], &x0, &y0);
      for(int c : cand){ if(in[c]) continue; int x, y; camBin(c, &x, &y);
        if(std::abs(x - x0) <= 1 && std::abs(y - y0) <= 1){ in[c] = 1; cluster.push_back(c); } } }
    std::vector<int> sec; for(int c : cand) (in[c] ? sec : F.unconnected).push_back(c);
    std::sort(sec.begin(), sec.end(), [&](int a, int b){ return pe[a] > pe[b]; });
    F.sources.push_back(prim); F.pe.push_back(pe[prim]);
    for(int c : sec){ F.sources.push_back(c); F.pe.push_back(pe[c]); }
    return F; }

  // a source's description from its raw trace (as applytemplates2primary.C sets fit2p::Prim before the fit)
  inline Src MakeSrc(const short* raw, int pix, double ped, double rms){
    Src q; q.pix = pix; q.ped = ped; q.rms = rms; const short* r = raw + pix*kSamples;
    const int kmin = std::min_element(r + fit2p::kW0, r + fit2p::kW1 + 1) - r; q.sat = r[kmin] <= fit2p::kFloorADC; q.k0 = kmin; return q; }

  // fit2p::SatEdge (buildtemplates_sat.C:237-245) with the trace type as a template (short raw / double cleaned), same arithmetic
  template <class TraceT>
  inline bool SatEdgeT(const TraceT* raw, double ped, const std::vector<double>& ys, int& nFloor, int& kf, double& Aclip, double& thalf){
    nFloor = 0; kf = -1;
    for(int n = fit2p::kFloorFirst; n <= fit2p::kFloorLast; n++) if(raw[n] <= fit2p::kFloorADC){ nFloor++; if(kf < 0) kf = n; }
    if(nFloor == 0) return false;
    Aclip = ped - *std::min_element(raw, raw + kSamples);
    const double L = 0.5*Aclip; int k = kf - 1;
    while(k > kf - fit2p::kEdgeSearch && ys[k] >= L) k--;
    if(ys[k] >= L) return false;
    thalf = 10.0*(k + (L - ys[k])/(ys[k+1] - ys[k]));
    return true; }

  // ---------------- 2. the joint fit ----------------
  struct Result {
    std::vector<Src> s; double xscale = 1; double xshift = 0;   // cross-term factor and delay (samples) the fit used
    double chi2 = NAN, chi2single = NAN;            // unweighted, on the unsaturated sources' windows: joint / separate single fits
    double chi2w = NAN, chi2wSingle = NAN; int ndf = 0, ndfSingle = 0;   // weighted by sigma = max(1, pedestal rms)
    int sweeps = 0; bool converged = false, tEdge = false, singular = false, caseFlip = false, cd1d = false;
    std::vector<int> noTemplate;                     // source pairs (j*1000 + i) without a cross template
    std::string Flags() const { std::string f; auto add = [&](const char* a){ if(!f.empty()) f += ","; f += a; };
      if(!converged) add("not_converged"); if(tEdge) add("t_at_scan_edge"); if(singular) add("singular_system");
      if(caseFlip) add("split_flip"); if(cd1d) add("cd_1d");
      for(const Src& q : s) if(q.sat && q.caseM < 0){ add("floor_run_without_template"); break; }
      return f.empty() ? std::string("ok") : f; }
  };

  // solve M a = R (n x n, Gaussian elimination with partial pivoting); false when singular
  inline bool SolveLinear(std::vector<double> M, std::vector<double> R, int n, std::vector<double>& a){
    a.assign(n, 0);
    for(int c = 0; c < n; c++){ int p = c; for(int r = c + 1; r < n; r++) if(fabs(M[r*n + c]) > fabs(M[p*n + c])) p = r;
      if(fabs(M[p*n + c]) <= 0) return false;
      if(p != c){ for(int k = 0; k < n; k++) std::swap(M[c*n + k], M[p*n + k]); std::swap(R[c], R[p]); }
      for(int r = c + 1; r < n; r++){ const double f = M[r*n + c]/M[c*n + c]; for(int k = c; k < n; k++) M[r*n + k] -= f*M[c*n + k]; R[r] -= f*R[c]; } }
    for(int c = n - 1; c >= 0; c--){ double s = R[c]; for(int k = c + 1; k < n; k++) s -= M[c*n + k]*a[k]; a[c] = s/M[c*n + c]; }
    return true; }

  // the joint fit. raw = 256 x 512 raw ADC; init = the sources with pix, sat, k0, ped, rms set (MakeSrc).
  // maxPairScan: up to this many unsaturated sources the times are scanned in PAIRS (2-d grid, every pair once per sweep);
  // above it one time at a time (flag cd_1d). 2026-11-06: one-at-a-time alone got stuck in a worse minimum in 10 of 446
  // both-unsaturated pool events (regression/regression.txt of fitNsource.h.bak20261106_cd1d), the pair scan does not.
  template <class TraceT>
  inline Result FitSources(xtalk::Library& lib, const TraceT* raw, std::vector<Src> init, bool XTERMS, double xs, int VERBOSE,
                           int maxSweeps = fit2p::kMaxSatIter, int maxPairScan = 6, double xshift = 0){
    Result F; F.s = init; F.xscale = xs; F.xshift = xshift; const int N = F.s.size();
    std::vector<std::vector<double>> y(N);
    for(int i = 0; i < N; i++){ y[i].assign(kSamples, 0); const TraceT* r = raw + F.s[i].pix*kSamples; for(int n = 0; n < kSamples; n++) y[i][n] = F.s[i].ped - r[n]; }
    std::vector<const std::vector<float>*> P(N, nullptr); std::vector<int> U, posU(N, -1);   // unsaturated sources, position in U
    for(int i = 0; i < N; i++){ Src& q = F.s[i];
      if(!q.sat){ P[i] = lib.Primary(q.pix); if(!P[i]){ printf("fitNsource: no primary template for P%d\n", q.pix); return F; }
        xtalk::FitPrimary(y[i], q.k0, *P[i], q.A1, q.t1); q.A = q.A1; q.t = q.t1; q.caseM = q.weak ? (int)xtalk::kMatesWeak : xtalk::Library::UnsatCase(q.A, true); q.caseQ = q.weak ? (int)xtalk::kQuadWeak : (int)xtalk::kQuadrant; posU[i] = U.size(); U.push_back(i); }   // weak: AS_WEAKADC (2026-11-27)
      else { if(!SatEdgeT(raw + q.pix*kSamples, q.ped, y[i], q.nFloor, q.kf, q.Aclip, q.thalf1)) printf("fitNsource: P%d saturated but no floor sample / rising edge\n", q.pix);
        q.thalf = q.thalf1; q.caseM = q.caseQ = SatCaseFor(lib, q.pix, q.nFloor); } }   // == SatCase(nFloor) unless SatFallback() (2026-11-20)
    for(int j = 0; j < N; j++) for(int i = 0; i < N; i++) if(i != j && XTERMS && !fit2p::Row(lib, F.s[j].pix, CaseFor(F.s[j], F.s[i].pix), F.s[i].pix)) F.noTemplate.push_back(F.s[j].pix*1000 + F.s[i].pix);
    const int nu = U.size(); F.cd1d = nu > maxPairScan;

    // the cross templates for the current cases: X[j*N + i] = source j into receiver i (nullptr = none), lin = scales with A_j
    struct XT { const std::vector<float>* T = nullptr; bool lin = false; };
    std::vector<XT> X(N*N);
    auto BuildX = [&](){ for(int j = 0; j < N; j++) for(int i = 0; i < N; i++){ XT& x = X[j*N + i]; x = XT();
      if(i == j || !XTERMS) continue; const int cs = CaseFor(F.s[j], F.s[i].pix); x.T = fit2p::Row(lib, F.s[j].pix, cs, F.s[i].pix); x.lin = !F.s[j].sat && Linear(cs); } };

    // every unsaturated amplitude at the times tt (tt[i] = t of unsaturated source i; saturated: their t_half is used):
    // normal equations over every unsaturated window; returns the unweighted chi2 (1e300 = no solution), amplitudes in a (U order).
    // 1 unknown: xtalk::FitPrimary's arithmetic; 2 unknowns: fit2p::Solve's (Cramer); more: Gaussian elimination.
    std::vector<double> M(nu*nu), R(nu), col(nu);
    auto SolveAmps = [&](const std::vector<double>& tt, std::vector<double>& a)->double{
      std::fill(M.begin(), M.end(), 0); std::fill(R.begin(), R.end(), 0); double dd = 0;
      for(int ui = 0; ui < nu; ui++){ const int i = U[ui]; const Src& qi = F.s[i];
        for(int n = qi.k0 + fit2p::kFitFirst; n <= qi.k0 + fit2p::kFitLast; n++){
          double d = y[i][n]; std::fill(col.begin(), col.end(), 0);
          col[ui] = xtalk::Interp(*P[i], 10.0*n - tt[i]);
          for(int j = 0; j < N; j++){ const XT& x = X[j*N + i]; if(!x.T) continue;
            const double v = xs*xtalk::Interp(*x.T, 10.0*(n - xshift) - (F.s[j].sat ? F.s[j].thalf : tt[j]));
            if(x.lin) col[posU[j]] += v; else d -= v; }
          for(int r = 0; r < nu; r++){ R[r] += d*col[r]; for(int c = 0; c < nu; c++) M[r*nu + c] += col[r]*col[c]; } dd += d*d; } }
      if(nu == 1){ a.assign(1, M[0] > 0 ? R[0]/M[0] : 0); return dd - a[0]*R[0]; }
      if(nu == 2){ const double S00 = M[0], S01 = M[1], S11 = M[3], det = S00*S11 - S01*S01; a.assign(2, 0);
        if(S00 <= 0 || S11 <= 0 || det <= 0) return 1e300;
        if(S01 == 0){ a[0] = R[0]/S00; a[1] = R[1]/S11; } else { a[0] = (R[0]*S11 - R[1]*S01)/det; a[1] = (R[1]*S00 - R[0]*S01)/det; }
        return dd - a[0]*R[0] - a[1]*R[1]; }
      if(!SolveLinear(M, R, nu, a)){ F.singular = true; return 1e300; }
      double ch = dd; for(int r = 0; r < nu; r++) ch -= a[r]*R[r]; return ch; };
    auto Times = [&](){ std::vector<double> tt(N, 0); for(int i = 0; i < N; i++) tt[i] = F.s[i].sat ? F.s[i].thalf : F.s[i].t; return tt; };
    auto SetAmps = [&](const std::vector<double>& a){ for(int u = 0; u < nu; u++){ Src& qu = F.s[U[u]]; qu.A = a[u]; qu.caseM = qu.weak ? (int)xtalk::kMatesWeak : xtalk::Library::UnsatCase(qu.A, true); } };
    const int NG = 2*fit2p::kScan + 1;

    // one unsaturated time on FitPrimary's grid + parabola (the others fixed); returns the chi2 there
    auto Scan1 = [&](int i, double& moved)->double{
      std::vector<double> tt = Times(), a, chis; const double c0 = 10.0*F.s[i].k0; double best = 1e300; int ib = fit2p::kScan;
      for(int s = -fit2p::kScan; s <= fit2p::kScan; s++){ tt[i] = c0 + fit2p::kStep*s; const double ch = SolveAmps(tt, a); chis.push_back(ch); if(ch < best){ best = ch; ib = s + fit2p::kScan; } }
      double tNew = c0 + fit2p::kStep*(ib - fit2p::kScan);
      if(ib > 0 && ib < NG - 1){ const double d = chis[ib-1] - 2*chis[ib] + chis[ib+1];          // xtalk::FitPrimary's parabola, same arithmetic
        if(d > 0){ const double off = 0.5*(chis[ib-1] - chis[ib+1])/d; tNew += 0.25*off; } } else F.tEdge = true;
      tt[i] = tNew; const double ch = SolveAmps(tt, a);
      moved = std::max(moved, fabs(tNew - F.s[i].t)); F.s[i].t = tNew; SetAmps(a); BuildX(); return ch; };
    // two unsaturated times on the 81 x 81 grid + a parabola along each through the best point (fit2p::FitJoint's arithmetic)
    auto Scan2 = [&](int i, int j, double& moved)->double{
      std::vector<double> tt = Times(), a, chi(NG*NG, 1e300); const double ca = 10.0*F.s[i].k0, cb = 10.0*F.s[j].k0; double best = 1e300; int ia = fit2p::kScan, jb = fit2p::kScan;
      for(int p = 0; p < NG; p++) for(int q = 0; q < NG; q++){ tt[i] = ca + fit2p::kStep*(p - fit2p::kScan); tt[j] = cb + fit2p::kStep*(q - fit2p::kScan);
        const double ch = SolveAmps(tt, a); chi[p*NG + q] = ch; if(ch < best){ best = ch; ia = p; jb = q; } }
      double ta = ca + fit2p::kStep*(ia - fit2p::kScan), tb = cb + fit2p::kStep*(jb - fit2p::kScan);
      if(ia > 0 && ia < NG - 1){ const double d = chi[(ia-1)*NG + jb] - 2*chi[ia*NG + jb] + chi[(ia+1)*NG + jb];
        if(d > 0) ta += fit2p::kStep*0.5*(chi[(ia-1)*NG + jb] - chi[(ia+1)*NG + jb])/d; } else F.tEdge = true;
      if(jb > 0 && jb < NG - 1){ const double d = chi[ia*NG + jb - 1] - 2*chi[ia*NG + jb] + chi[ia*NG + jb + 1];
        if(d > 0) tb += fit2p::kStep*0.5*(chi[ia*NG + jb - 1] - chi[ia*NG + jb + 1])/d; } else F.tEdge = true;
      tt[i] = ta; tt[j] = tb; const double ch = SolveAmps(tt, a);
      moved = std::max(moved, std::max(fabs(ta - F.s[i].t), fabs(tb - F.s[j].t))); F.s[i].t = ta; F.s[j].t = tb; SetAmps(a); BuildX(); return ch; };

    // sweeps, sources in index order: saturated -> t_half without the others' crosstalk; unsaturated -> one time (nu = 1 or
    // above maxPairScan) or, at the first unsaturated source of the sweep, every pair of unsaturated times. A mates case that
    // comes back to one already tried (fit2p's split_flip) stops the loop with the lowest-chi2 sweep.
    std::map<std::vector<int>, std::pair<double, std::vector<Src>>> tried;
    auto CaseKey = [&](){ std::vector<int> k; for(int i : U) k.push_back(F.s[i].caseM); return k; };
    BuildX();
    for(int sw = 1; sw <= maxSweeps; sw++){
      F.sweeps = sw; double moved = 0, chiSweep = NAN; const std::vector<int> keyStart = CaseKey(); bool pairsDone = false;
      const std::vector<double> tStart = Times();       // convergence = NET change over the sweep (2026-11-06, DECISIONS 19)
      for(int i = 0; i < N; i++){ Src& q = F.s[i];
        if(q.sat){ if(!XTERMS) continue;
          std::vector<double> yc = y[i]; for(int j = 0; j < N; j++) if(j != i) for(int n = 0; n < kSamples; n++) yc[n] -= Cross(lib, F.s[j], q.pix, n, xs, xshift);
          int nf, kf; double ac, th; if(SatEdgeT(raw + q.pix*kSamples, q.ped, yc, nf, kf, ac, th)){ moved = std::max(moved, fabs(th - q.thalf)); q.thalf = th; BuildX(); }
          continue; }
        if(nu == 1 || F.cd1d){ chiSweep = Scan1(i, moved); continue; }
        if(pairsDone) continue; pairsDone = true;
        for(int u = 0; u < nu; u++) for(int v = u + 1; v < nu; v++) chiSweep = Scan2(U[u], U[v], moved); }
      { const std::vector<double> tEnd = Times(); moved = 0; for(int i = 0; i < N; i++) moved = std::max(moved, fabs(tEnd[i] - tStart[i])); }
      if(VERBOSE) printf("  fitNsource sweep %d: largest net time change %.4f ns, chi2 %.1f\n", sw, moved, chiSweep);
      if(nu >= 1) tried[keyStart] = {chiSweep, F.s};
      if(moved < fit2p::kSatTolNs){ F.converged = true; break; }
      const std::vector<int> keyNow = CaseKey();
      if(keyNow != keyStart && tried.count(keyNow)){ double b = 1e300; for(auto& kv : tried) if(kv.second.first < b){ b = kv.second.first; F.s = kv.second.second;
          for(size_t u = 0; u < U.size(); u++) F.s[U[u]].caseM = kv.first[u]; }
        F.caseFlip = true; F.converged = true; break; } }

    // chi2 on the unsaturated windows: joint model and the separate single fits (unweighted and sigma-weighted)
    F.chi2 = F.chi2single = F.chi2w = F.chi2wSingle = 0; F.ndf = F.ndfSingle = 0;
    for(int i : U){ const Src& q = F.s[i]; const double sg = std::max(1.0, q.rms);
      for(int n = q.k0 + fit2p::kFitFirst; n <= q.k0 + fit2p::kFitLast; n++){
        double model = q.A*xtalk::Interp(*P[i], 10.0*n - q.t); if(XTERMS) for(int j = 0; j < N; j++) if(j != i) model += Cross(lib, F.s[j], q.pix, n, xs, xshift);
        const double r = y[i][n] - model, r1 = y[i][n] - q.A1*xtalk::Interp(*P[i], 10.0*n - q.t1);
        F.chi2 += r*r; F.chi2single += r1*r1; F.chi2w += (r/sg)*(r/sg); F.chi2wSingle += (r1/sg)*(r1/sg); }
      F.ndf += (fit2p::kFitLast - fit2p::kFitFirst + 1) - 2; F.ndfSingle += (fit2p::kFitLast - fit2p::kFitFirst + 1) - 2; }
    return F; }
}
#endif
