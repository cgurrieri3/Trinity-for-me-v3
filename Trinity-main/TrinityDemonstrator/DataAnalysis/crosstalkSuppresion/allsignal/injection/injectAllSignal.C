// =====================================================================================
//  injectAllSignal.C  (crosstalkremoval/allsignal/injection, new 2026-11-17) - plan ~/.claude/plans/okay-create-a-plan-soft-reef.md
//
//  Injection test of the crosstalk model ../CrosstalkRemoval.h (unchanged, md5 1201fe87): does the correction keep a pixel's own
//  (primary) signal? Per host event (a real cosmic event of the scan, ../scan_all/nights/<night>/events.root, read as
//  ../applyAllSignal.C:45-50):
//    r0 = model.Correct(raw)                                   the host as it is (= the stored R7 result, check V2)
//    per class (INJ_CLASSES, default MQUP), one injection each in its OWN copy of the event:
//      M = a SIAB mate (role kMate: non-primary in a SIAB with primaries)      Q = a quadrant pixel (role kQuad)
//      U = a pixel of an untouched quadrant (role kOther: no primaries there)  P = an unsaturated primary (role kPrimary)
//      (all: readable, not flat, not saturated in r0; picked uniformly among the class's pixels)
//      INJ_NAMP (10) injections per class, slot j: A_true log-uniform in the j-th of NAMP equal log steps from INJ_AMIN (10 ADC) to the pixel's
//      saturation limit A_max (raw - A P >= 2 ADC over 230-250, x 0.98; INJ_AMAX > 0 caps it) - the whole dynamic range (user 2026-11-17); t_true = t_ref + dt, dt uniform INJ_DTMIN..INJ_DTMAX (0..+30 ns, user
//      2026-11-17: "anywhere from 0-30 ns range of the peak pixel"), t_ref = r0's time of the brightest pixel (Result::brightest; its
//      own-signal t = t0, or t_half if saturated - column ref_sat).
//      injected signal (y = pedestal - raw units, CrosstalkTemplates.h:13-14):
//        pixel p:        A_true P_p(10 n - t_true)                    P_p = library own-pulse template, peak 1 at u = 0 (CrosstalkTemplates.h:100)
//        its 15 mates:   X_pr(10 n - t_true) [x A_true if linear]     case Library::UnsatCase(A_true, true): mates_low < 1500 ADC, mates_high >=
//        its quadrant:   A_true X_pr(10 n - t_true)                   case kQuadrant (the 48 pixels of p's quadrant outside its SIAB)
//        K = 1 (the library as built; user 2026-11-17), rows = fit2p::Row (= the model's own rows, fit2primary.h:82-87), 0 for u < INJ_UMIN
//        (-300 ns: keeps the library's edge artefact at u ~ -2500..-2390 ns out of the pedestal, STATUS 2026-11-16 R11b).
//      raw_inj = clamp(lround(raw - injected), 0, 4095). Redrawn (new A_true, dt; at most INJ_TRIES = 20) if p's or any receiver's
//      minimum in 230-250 would newly reach the floor (<= fit2p::kFloorADC = saturation) or t_true / 10 leaves 230..250; else skipped.
//      r1 = model.Correct(raw_inj)
//      fits of p's own pulse (xtalk::FitPrimary, CrosstalkTemplates.h:137-146: P_p over k0-4..k0+6, k0 = largest y in 230-250):
//        before: y = ped(raw_inj) - raw_inj          after: y = ped(corr1) - corr1 (pedestal recomputed, = ../applyAllSignal.C:56)
//        diff:   y = corr0 - corr1 (minus its 0-99 mean; the host's own light and noise cancel)     host: y = ped(corr0) - corr0
//  Output <outdir>/injections<tag>.txt (one row per injection, written at once), skipped<tag>.txt, traces<tag>.root (tree "inj": every
//  injection's traces of p, INJ_TRACES 1), with INJ_DUMPR0 1 r0_<label>_pixels.txt (= ../applyAllSignal.C pixels.txt columns 1-20).
//  Switchable cout INJ_VERBOSE 1: CHECK lines per injection (injected arithmetic, pedestals, untouched pixels, other quadrants after).
//  Model settings = the AS_* environment variables (xtr::Settings::FromEnv), cout AS_VERBOSE.
//  Usage: ./run_injectAllSignal.sh <host list "night file entry"> <outdir> [scan dir]
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "../CrosstalkRemoval.h"
#include <TFile.h>
#include <TTree.h>
#include <TRandom3.h>
#include <TSystem.h>
#include <TString.h>
#include <TDatime.h>
#include <TStopwatch.h>
#include <fstream>
#include <sstream>
#include <tuple>

namespace inj {
  using namespace xtr;
  struct Opt {
    unsigned seed = 20261117; double amin = 10, amax = 0, dtmin = 0, dtmax = 30, umin = -300; int nAmp = 10;   // amax 0 = up to the pixel's saturation limit
    bool afixSet = false; double afix = 0; std::string classes = "MQUP"; int tries = 20, verbose = 0, traces = 1, dumpR0 = 0;
    static double Env(const char* k, double d){ const char* v = getenv(k); return (v && *v) ? atof(v) : d; }
    static Opt FromEnv(){ Opt o; o.seed = (unsigned)Env("INJ_SEED", o.seed); o.amin = Env("INJ_AMIN", o.amin); o.amax = Env("INJ_AMAX", o.amax);
      o.dtmin = Env("INJ_DTMIN", o.dtmin); o.dtmax = Env("INJ_DTMAX", o.dtmax); o.umin = Env("INJ_UMIN", o.umin);
      const char* a = getenv("INJ_AFIX"); if(a && *a){ o.afixSet = true; o.afix = atof(a); }
      const char* c = getenv("INJ_CLASSES"); if(c && *c) o.classes = c;
      o.tries = (int)Env("INJ_TRIES", o.tries); o.verbose = (int)Env("INJ_VERBOSE", o.verbose); o.traces = (int)Env("INJ_TRACES", o.traces);
      o.dumpR0 = (int)Env("INJ_DUMPR0", o.dumpR0); o.nAmp = (int)Env("INJ_NAMP", o.nAmp); return o; }
    std::string Text() const { char a[32]; if(afixSet) snprintf(a, sizeof a, "%g", afix); else snprintf(a, sizeof a, "random"); char b[512];
      snprintf(b, sizeof b, "INJ_SEED %u INJ_NAMP %d INJ_AMIN %g INJ_AMAX %g INJ_DTMIN %g INJ_DTMAX %g INJ_UMIN %g INJ_AFIX %s INJ_CLASSES %s INJ_TRIES %d INJ_TRACES %d",
               seed, nAmp, amin, amax, dtmin, dtmax, umin, a, classes.c_str(), tries, traces); return b; }
  };

  // FNV-1a of the host label: each host's random numbers do not depend on the chunking
  inline unsigned LabelHash(const char* s){ unsigned h = 2166136261u; for(; *s; s++){ h ^= (unsigned char)*s; h *= 16777619u; } return h; }

  // pixel eligible for class k in the host result r0
  inline bool InClass(const Result& r0, int c, char k){ const Pixel& P = r0.pix[c]; if(!P.ok || !P.use || P.sat) return false;
    switch(k){ case 'M': return P.role == kMate; case 'Q': return P.role == kQuad; case 'U': return P.role == kOther; case 'P': return P.role == kPrimary; }
    return false; }

  // one own-pulse fit (xtalk::FitPrimary) on y; k0 = largest y in 230-250; peak = that largest y
  struct Fit { double A = NAN, t = NAN, peak = NAN; int k0 = -1; };
  inline Fit FitOwn(const std::vector<double>& y, const std::vector<float>& P){ Fit f; f.k0 = fit2p::kW0; f.peak = -1e300;
    for(int n = fit2p::kW0; n <= fit2p::kW1; n++) if(y[n] > f.peak){ f.peak = y[n]; f.k0 = n; }
    xtalk::FitPrimary(y, f.k0, P, f.A, f.t); return f; }
  // y = mean(samples 0-99) - trace (signal up)
  inline std::vector<double> SignalOf(const double* tr){ double s = 0; for(int n = 0; n <= 99; n++) s += tr[n]; const double p = s/100;
    std::vector<double> y(NS); for(int n = 0; n < NS; n++) y[n] = p - tr[n]; return y; }
  inline double Ped(const double* tr){ double s = 0; for(int n = 0; n <= 99; n++) s += tr[n]; return s/100; }
  inline double MinWin(const double* tr){ double m = 1e300; for(int n = fit2p::kW0; n <= fit2p::kW1; n++) m = std::min(m, tr[n]); return m; }

  // the injected signal (y units) of source p at (A, t): pixel p and its receivers; nTerm = receivers with a template row
  struct Injected { std::vector<double> y; std::vector<char> touched; int nTerm = 0, nNoRow = 0, caseM = -1; double maxX = 0; int maxXpix = -1; };
  inline Injected MakeInjection(xtalk::Library& lib, int p, double A, double t, double umin){
    Injected I; I.y.assign(NPIX*NS, 0); I.touched.assign(NPIX, 0);
    const std::vector<float>* P = lib.Primary(p); if(!P) return I;
    for(int n = 0; n < NS; n++){ const double u = 10.0*n - t; if(u >= umin) I.y[p*NS + n] = A*xtalk::Interp(*P, u); } I.touched[p] = 1;
    I.caseM = xtalk::Library::UnsatCase(A, true); const int qp = QuadOf(p);
    for(int r = 0; r < NPIX; r++){ if(r == p) continue; const bool mate = r/PPS == p/PPS; if(!mate && QuadOf(r) != qp) continue;
      const int cs = mate ? I.caseM : (int)xtalk::kQuadrant; const std::vector<float>* T = fit2p::Row(lib, p, cs, r); if(!T){ I.nNoRow++; continue; }
      const bool lin = xtalk::Library::LinearCase(cs); I.nTerm++; I.touched[r] = 1;
      for(int n = 0; n < NS; n++){ const double u = 10.0*n - t; if(u < umin) continue; const double v = xtalk::Interp(*T, u); I.y[r*NS + n] = lin ? A*v : v;
        if(fabs(I.y[r*NS + n]) > fabs(I.maxX)){ I.maxX = I.y[r*NS + n]; I.maxXpix = r; } } }
    return I; }
}

void injectAllSignal(const char* fileList, const char* hostList, const char* outdir, const char* library = "../../library/CrosstalkTemplates_v1.root", const char* tag = "")
{
  using namespace xtr; using namespace inj;
  setvbuf(stdout, NULL, _IOLBF, 0);
  Settings set = Settings::FromEnv(); const Opt O = Opt::FromEnv();
  Model model; if(!model.Open(library)) return; xtalk::Library& lib = model.Lib();
  gSystem->mkdir(outdir, kTRUE);
  std::set<std::tuple<std::string, std::string, long>> want;
  { std::ifstream in(hostList); std::string l; while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream ss(l); std::string n, f; long e; if(ss >> n >> f >> e) want.emplace(n, f, e); } }
  std::vector<std::string> files; { std::ifstream in(fileList); std::string l; while(std::getline(in, l)) if(!l.empty() && l[0] != '#') files.push_back(l); }
  printf("injectAllSignal: %zu hosts wanted from %zu scan files\n  model settings %s\n  injection %s\n", want.size(), files.size(), set.Text().c_str(), O.Text().c_str());
  const TString day = TDatime().AsSQLString();

  // ---- outputs (rows written at once, so a stopped run keeps what it did) ----
  const TString fRows = TString::Format("%s/injections%s.txt", outdir, tag), fSkip = TString::Format("%s/skipped%s.txt", outdir, tag);
  FILE* oRows = fopen(fRows, "a"); fseek(oRows, 0, SEEK_END);
  if(ftell(oRows) == 0){
    fprintf(oRows, "# injectAllSignal.C %s, model CrosstalkRemoval.h (%s), %s\n", day.Data(), set.Text().c_str(), O.Text().c_str());
    fprintf(oRows, "# label class pix siab quad A_true t_true dt t_ref ref_pix ref_sat ref_ADC host_nprim inj_nprim slot A_max tries case_mates n_xt_terms max_xt_ADC "
                   "A_before t_before A_after t_after A_diff t_diff A_host t_host A_model t_model fit_step_model role_host role_inj primary_inj "
                   "peak_before peak_after ped_shift_after xsub0_at_t xsub1_at_t KS0 dS0 KS1 dS1 KQ0 dQ0 KQ1 dQ1 nconv0 nconv1 other_quads_changed xt_inj_rms_mates left_rms_mates xt_inj_rms_quad left_rms_quad noise_mates noise_quad sec0 sec1 flags1\n");
    fprintf(oRows, "# ADC and ns. A_*/t_* = xtalk::FitPrimary amplitude (peak, ADC) and time (template peak, ns) of p: before = injected raw, after = injected corrected, "
                   "diff = host corrected - injected corrected, host = host corrected (no injection), model = r1's own-signal A, t of p (fit_step 1 sources, 2 SIAB, 3 quadrant). "
                   "peak_* = largest y in 230-250. xsub0/1_at_t = crosstalk subtracted in p (xOwn + xQ) at sample round(t_true/10) in r0 / r1. "
                   "KS/dS = K_S, delta_S of p's SIAB (nan: no primaries), KQ/dQ = K_Q, delta_Q of p's quadrant as applied (nan: untouched), 0 = host, 1 = injected. "
                   "other_quads_changed = samples outside p's quadrant where corr1 != corr0. Collateral (the other half: is ONLY the crosstalk removed?): over p's mates "
                   "(its SIAB without p) and its quadrant pixels (other SIABs), readable + not flat + not saturated, samples u = 10 n - t_true in -50..+700 ns (CrosstalkRemoval.h "
                   "kResFirst/kResLast): xt_inj_rms = rms of the injected crosstalk, left_rms = rms of y1 - y0 (y = mean(0-99) - corrected; 0 = the injected crosstalk "
                   "removed exactly and nothing else changed), noise = mean pedestal rms of those pixels (r0).\n"); }
  fflush(oRows);
  FILE* oSkip = fopen(fSkip, "a"); fseek(oSkip, 0, SEEK_END); if(ftell(oSkip) == 0) fprintf(oSkip, "# label class reason\n"); fflush(oSkip);
  TFile* fTr = nullptr; TTree* tTr = nullptr;
  char trLabel[128]; char trCls; Int_t trPix; Double_t trA, trT; Float_t trRaw[NS], trInj[NS], trC0[NS], trC1[NS], trTruth[NS], trX0[NS], trX1[NS];
  Double_t trFit[8];
  if(O.traces){ fTr = new TFile(TString::Format("%s/traces%s.root", outdir, tag), "RECREATE"); tTr = new TTree("inj", "injectAllSignal.C: traces of the injected pixel p (raw polarity ADC; truth/xsub in y units)");
    tTr->Branch("label", trLabel, "label/C"); tTr->Branch("cls", &trCls, "cls/B"); tTr->Branch("pix", &trPix, "pix/I"); tTr->Branch("A_true", &trA, "A_true/D"); tTr->Branch("t_true", &trT, "t_true/D");
    tTr->Branch("raw", trRaw, Form("raw[%d]/F", NS)); tTr->Branch("raw_inj", trInj, Form("raw_inj[%d]/F", NS)); tTr->Branch("corr0", trC0, Form("corr0[%d]/F", NS));
    tTr->Branch("corr1", trC1, Form("corr1[%d]/F", NS)); tTr->Branch("truth", trTruth, Form("truth[%d]/F", NS)); tTr->Branch("xsub0", trX0, Form("xsub0[%d]/F", NS));
    tTr->Branch("xsub1", trX1, Form("xsub1[%d]/F", NS)); tTr->Branch("fit", trFit, "fit[8]/D"); }   // fit = A,t before, after, diff, host

  int nHosts = 0, nRows = 0, nSkip = 0, nCheckBad = 0;
  for(const std::string& fn : files){
    TFile fin(fn.c_str()); TTree* t = (TTree*)fin.Get("events"); if(!t){ printf("no events tree in %s\n", fn.c_str()); continue; }
    char night[16], file[256]; Long64_t entry; static Short_t raw[NPIX*NS]; Int_t nroi = 0, roi[64];
    t->SetBranchAddress("night", night); t->SetBranchAddress("file", file); t->SetBranchAddress("entry", &entry); t->SetBranchAddress("raw", raw);
    const bool hasRoi = t->GetBranch("roimusic") && t->GetBranch("nroi"); if(hasRoi){ t->SetBranchAddress("nroi", &nroi); t->SetBranchAddress("roimusic", roi); }
    for(Long64_t ke = 0; ke < t->GetEntries(); ke++){ t->GetEntry(ke);
      if(!want.count(std::make_tuple(std::string(night), std::string(file), (long)entry))) continue;
      TString base = file; const Ssiz_t tp = base.Index("T"); TString hms = tp > 0 ? TString(base(tp + 1, 8)).ReplaceAll(":", "") : TString("x");
      const Ssiz_t dot = base.Last('.'); TString part = dot > 4 ? TString(base(dot - 4, 4)) : TString("0");
      const TString label = TString::Format("%s_%s_%s_E%lld", night, hms.Data(), part.Data(), entry);     // = ../applyAllSignal.C:53-55
      std::vector<Int_t> rv; if(hasRoi) rv.assign(roi, roi + std::min(nroi, 64));
      printf("\n==== host %s\n", label.Data());
      std::vector<double> raw0(raw, raw + NPIX*NS);
      TStopwatch sw0; const Result r0 = model.Correct(raw0.data(), rv, set); const double sec0 = sw0.RealTime();
      if(!r0.ok || r0.siabs.empty() || r0.brightest < 0){ fprintf(oSkip, "%s - host_%s\n", label.Data(), !r0.ok ? r0.why.c_str() : "no_primaries"); fflush(oSkip); nSkip++; continue; }
      nHosts++;
      const int b = r0.brightest; const Pixel& B = r0.pix[b];
      double tref = B.t; if(!std::isfinite(tref)){ int kb = fit2p::kW0; for(int n = fit2p::kW0; n <= fit2p::kW1; n++) if(raw0[b*NS + n] < raw0[b*NS + kb]) kb = n; tref = 10.0*kb; }
      if(O.verbose) printf("  r0: %d primaries in %zu SIABs, %zu quadrants, %.2f s; brightest P%d %.1f ADC%s, t_ref %.2f ns; flags %s\n", r0.nPrim, r0.siabs.size(), r0.quads.size(), sec0,
                           b, B.yRaw, B.sat ? " (saturated, t_half)" : "", tref, r0.Flags().c_str());
      if(O.dumpR0){ FILE* o = fopen(TString::Format("%s/r0_%s_pixels.txt", outdir, label.Data()), "w");
        fprintf(o, "# r0 of %s: ../applyAllSignal.C pixels.txt columns 1-20 (same printf)\n", label.Data());
        for(int c = 0; c < NPIX; c++){ const Pixel& q = r0.pix[c];
          fprintf(o, "%d %d %d %s %d %d %d %d %.3f %.3f %.3f %.3f %.3f %.3f %.4f %d %.4f %.1f %.4f %.1f\n", c, q.siab, q.quad, RoleName(q.role), q.order, (int)q.ok, (int)q.use, (int)q.sat,
                  q.ped, q.rms, q.yRaw, q.A, q.Aerr, q.t, q.corrKA, q.fitStep, q.scaleOwn, q.delayOwn, q.scaleQ, q.delayQ); }
        fclose(o); }
      auto KSof = [](const Result& r, int siab, double& K, double& d){ K = d = NAN; for(const SIABFit& S : r.siabs) if(S.siab == siab){ K = S.applyK ? S.K.K : 1.0; d = S.applyK ? S.K.d : 0.0; } };
      auto KQof = [](const Result& r, int q, double& K, double& d){ K = d = NAN; for(const QuadFit& Q : r.quads) if(Q.q == q){ K = Q.scQ; d = Q.dQ; } };
      auto NConv = [](const Result& r){ int n = 0; for(const SIABFit& S : r.siabs) n += !S.converged; for(const QuadFit& Q : r.quads) n += !Q.converged; return n; };
      auto Xsub = [](const Result& r, int c, int n){ const Pixel& P = r.pix[c]; return (P.xOwn.empty() ? 0.0 : P.xOwn[n]) + (P.xQ.empty() ? 0.0 : P.xQ[n]); };

      for(char k : O.classes){
        // one random stream per (host, class): the draws do not depend on the chunking or on INJ_CLASSES (2026-11-17, batch split by class)
        TRandom3 rng(O.seed ^ LabelHash(Form("%s_%c", label.Data(), k)));
        std::vector<int> cand; for(int c = 0; c < NPIX; c++) if(InClass(r0, c, k)) cand.push_back(c);
        if(cand.empty()){ fprintf(oSkip, "%s %c no_pixel_of_class\n", label.Data(), k); fflush(oSkip); nSkip++; if(O.verbose) printf("  %c: no pixel of the class, skipped\n", k); continue; }
        // amplitude ladder (user 2026-11-17: "the samples for each category should be across the whole dynamic range"): nAmp injections per class,
        // slot j draws A in the j-th of nAmp equal log steps from INJ_AMIN (10 ADC) to the pixel's saturation limit at t_true (A_max: the largest A
        // keeping raw - A P >= 2 ADC over 230-250, x 0.98; INJ_AMAX > 0 caps it); pixel, dt and the position inside the step are random per injection.
        for(int j = 0; j < (O.afixSet ? 1 : O.nAmp); j++){
        const int p = cand[std::min((int)cand.size() - 1, (int)(rng.Rndm()*cand.size()))];
        const std::vector<float>* Pp = lib.Primary(p);
        if(!Pp){ fprintf(oSkip, "%s %c no_own_template_P%d\n", label.Data(), k, p); fflush(oSkip); nSkip++; continue; }
        // draw A_true, dt until the injection keeps every pixel's saturation state and the peak in 230-250
        double A = 0, tt = 0, dt = 0, Amax = NAN; int tries = 0; bool good = false; Injected I; std::vector<double> rawI(NPIX*NS); const char* why = "";
        while(tries < O.tries && !good){ tries++;
          dt = O.dtmin + (O.dtmax - O.dtmin)*rng.Rndm(); tt = tref + dt; const double uA = rng.Rndm();
          if(tt/10.0 < fit2p::kW0 || tt/10.0 > fit2p::kW1){ why = "t_out_of_230_250"; continue; }
          Amax = 1e300; for(int n = fit2p::kW0; n <= fit2p::kW1; n++){ const double v = xtalk::Interp(*Pp, 10.0*n - tt); if(v > 0.02) Amax = std::min(Amax, (raw0[p*NS + n] - 2)/v); }
          Amax *= 0.98; if(O.amax > 0) Amax = std::min(Amax, O.amax);
          if(!O.afixSet && !(Amax > O.amin)){ why = "no_range_below_saturation"; continue; }
          A = O.afixSet ? O.afix : O.amin*pow(Amax/O.amin, (j + uA)/O.nAmp);
          I = MakeInjection(lib, p, A, tt, O.umin);
          good = true;
          for(int c = 0; c < NPIX && good; c++){ if(!I.touched[c]) continue;
            for(int n = 0; n < NS; n++) rawI[c*NS + n] = std::min(4095.0, std::max(0.0, (double)lround(raw0[c*NS + n] - I.y[c*NS + n])));
            if(r0.pix[c].ok && r0.pix[c].use && !r0.pix[c].sat && MinWin(&rawI[c*NS]) <= fit2p::kFloorADC){ good = false; why = c == p ? "saturates_p" : "saturates_receiver"; } } }
        if(!good){ fprintf(oSkip, "%s %c %s P%d slot %d after %d tries\n", label.Data(), k, why, p, j, tries); fflush(oSkip); nSkip++; if(O.verbose) printf("  %c P%d: %s after %d tries, skipped\n", k, p, why, tries); continue; }
        for(int c = 0; c < NPIX; c++) if(!I.touched[c]) for(int n = 0; n < NS; n++) rawI[c*NS + n] = raw0[c*NS + n];

        // CHECK (V1): the injected arithmetic
        if(O.verbose){ double dP = 0, dR = 0, dPed = 0; int nClip = 0, nClipLo = 0, nClipHi = 0, nClipP = 0, nUntouchedDiff = 0; std::string clipPix;
          for(int c = 0; c < NPIX; c++){ if(!I.touched[c]){ for(int n = 0; n < NS; n++) nUntouchedDiff += rawI[c*NS + n] != raw0[c*NS + n]; continue; }
            int clipHere = 0;
            for(int n = 0; n < NS; n++){ const double want = raw0[c*NS + n] - I.y[c*NS + n]; if(want < 0 || want > 4095){ nClip++; clipHere++; (want < 0 ? nClipLo : nClipHi)++; if(c == p && want < 0) nClipP++; continue; }
              const double d = fabs((raw0[c*NS + n] - rawI[c*NS + n]) - I.y[c*NS + n]); if(c == p) dP = std::max(dP, d); else dR = std::max(dR, d); }
            if(clipHere) clipPix += Form(" P%d(%d%s%s)", c, clipHere, r0.pix[c].sat ? ",host saturated" : "", c == p ? ",INJECTED" : "");
            dPed = std::max(dPed, fabs(Ped(&rawI[c*NS]) - Ped(&raw0[c*NS]))); }
          const double peak1 = A*xtalk::Interp(*Pp, 0.0);
          const bool bad = dP > 0.5 || dR > 0.5 || dPed >= 0.5 || nUntouchedDiff > 0 || nClipP > 0;   // clipping at the ADC range 0..4095 is physical, reported, not a failure - except p below 0 (= saturation, which A_max must prevent; pilot20 2026-11-17: p's undershoot above 4095 once)
          nCheckBad += bad;
          printf("  %c slot %d P%d (S%d Q%d, host role %s): A_true %.2f ADC (A_max %.1f), t_true %.2f ns (dt %+.2f), tries %d, mates case %s; %d receivers with a template (%d without), largest injected crosstalk %.2f ADC in P%d\n",
                 k, j, p, p/PPS, QuadOf(p), RoleName(r0.pix[p].role), A, Amax, tt, dt, tries, xtalk::CaseName(I.caseM), I.nTerm, I.nNoRow, I.maxX, I.maxXpix);
          printf("    CHECK inject %s: pixel p max |raw - raw_inj - A P| %.3f ADC (<= 0.5 = rounding), receivers max %.3f ADC, A P(u=0) %.3f = A_true x %.6f, pedestal 0-99 max shift %.3f ADC, "
                 "clipped to the ADC range %d (below 0: %d, above 4095: %d; in p below 0: %d)%s, untouched pixels changed %d samples\n", bad ? "FAIL" : "ok", dP, dR, peak1, peak1/A, dPed,
                 nClip, nClipLo, nClipHi, nClipP, clipPix.c_str(), nUntouchedDiff); }

        TStopwatch sw1; const Result r1 = model.Correct(rawI.data(), rv, set); const double sec1 = sw1.RealTime();
        if(!r1.ok){ fprintf(oSkip, "%s %c injected_model_not_ok_%s P%d\n", label.Data(), k, r1.why.c_str(), p); fflush(oSkip); nSkip++; continue; }
        // fits of p
        std::vector<double> yB = SignalOf(&rawI[p*NS]), yA = SignalOf(&r1.corrected[p*NS]), yH = SignalOf(&r0.corrected[p*NS]), yD(NS);
        for(int n = 0; n < NS; n++) yD[n] = r0.corrected[p*NS + n] - r1.corrected[p*NS + n];
        { double s = 0; for(int n = 0; n <= 99; n++) s += yD[n]; s /= 100; for(int n = 0; n < NS; n++) yD[n] -= s; }
        const Fit fB = FitOwn(yB, *Pp), fA = FitOwn(yA, *Pp), fD = FitOwn(yD, *Pp), fH = FitOwn(yH, *Pp);
        const double pedShift = Ped(&r1.corrected[p*NS]) - Ped(&rawI[p*NS]);
        const int nt = std::min(NS - 1, std::max(0, (int)lround(tt/10.0)));
        double KS0, dS0, KS1, dS1, KQ0, dQ0, KQ1, dQ1; KSof(r0, p/PPS, KS0, dS0); KSof(r1, p/PPS, KS1, dS1); KQof(r0, QuadOf(p), KQ0, dQ0); KQof(r1, QuadOf(p), KQ1, dQ1);
        int otherChanged = 0, allChanged = 0; for(int c = 0; c < NPIX; c++) for(int n = 0; n < NS; n++){ const bool ch = r1.corrected[c*NS + n] != r0.corrected[c*NS + n]; allChanged += ch; if(QuadOf(c) != QuadOf(p)) otherChanged += ch; }
        // collateral: what changed in the receivers of p's injected crosstalk
        double xiM = 0, leM = 0, nzM = 0, xiQ = 0, leQ = 0, nzQ = 0; long kM = 0, kQ = 0; int pM = 0, pQ = 0;
        for(int c = 0; c < NPIX; c++){ if(c == p || QuadOf(c) != QuadOf(p) || !r0.pix[c].ok || !r0.pix[c].use || r0.pix[c].sat) continue; const bool mate = c/PPS == p/PPS;
          const double q0 = Ped(&r0.corrected[c*NS]), q1 = Ped(&r1.corrected[c*NS]);
          (mate ? nzM : nzQ) += r0.pix[c].rms; (mate ? pM : pQ)++;
          for(int n = 0; n < NS; n++){ const double u = 10.0*n - tt; if(u < kResFirst || u > kResLast) continue;
            const double e = (q1 - r1.corrected[c*NS + n]) - (q0 - r0.corrected[c*NS + n]), x = I.y[c*NS + n];
            if(mate){ xiM += x*x; leM += e*e; kM++; } else { xiQ += x*x; leQ += e*e; kQ++; } } }
        const double xtM = kM ? sqrt(xiM/kM) : NAN, lfM = kM ? sqrt(leM/kM) : NAN, xtQ = kQ ? sqrt(xiQ/kQ) : NAN, lfQ = kQ ? sqrt(leQ/kQ) : NAN;
        const double noM = pM ? nzM/pM : NAN, noQ = pQ ? nzQ/pQ : NAN;
        const Pixel& P1 = r1.pix[p];
        fprintf(oRows, "%s %c %d %d %d %.3f %.3f %.3f %.3f %d %d %.2f %d %d %d %.2f %d %s %d %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %d %s %s %d %.3f %.3f %.3f %.3f %.3f "
                       "%.4f %.1f %.4f %.1f %.4f %.1f %.4f %.1f %d %d %d %.3f %.3f %.3f %.3f %.3f %.3f %.2f %.2f %s\n",
                label.Data(), k, p, p/PPS, QuadOf(p), A, tt, dt, tref, b, (int)B.sat, B.yRaw, r0.nPrim, r1.nPrim, j, Amax, tries, xtalk::CaseName(I.caseM), I.nTerm, I.maxX,
                fB.A, fB.t, fA.A, fA.t, fD.A, fD.t, fH.A, fH.t, P1.A, P1.t, P1.fitStep, RoleName(r0.pix[p].role), RoleName(P1.role), (int)P1.primary,
                fB.peak, fA.peak, pedShift, Xsub(r0, p, nt), Xsub(r1, p, nt), KS0, dS0, KS1, dS1, KQ0, dQ0, KQ1, dQ1, NConv(r0), NConv(r1), otherChanged, xtM, lfM, xtQ, lfQ, noM, noQ, sec0, sec1, r1.Flags().c_str());
        fflush(oRows); nRows++;
        if(O.verbose){ printf("    r1: %d primaries (P%d %s), %.2f s; K_S %.4f -> %.4f, K_Q %.4f -> %.4f; crosstalk subtracted in p at t_true %.2f -> %.2f ADC; corrected traces changed: %d samples in all, %d outside p's quadrant\n",
                              r1.nPrim, p, P1.primary ? "is a primary" : "not a primary", sec1, KS0, KS1, KQ0, KQ1, Xsub(r0, p, nt), Xsub(r1, p, nt), allChanged, otherChanged);
          printf("    FIT p: A_true %.2f t_true %.2f | before %.2f %.2f | after %.2f %.2f | diff %.2f %.2f | host %.2f %.2f | model %.2f %.2f (fit step %d) | after/true %.4f, diff/true %.4f\n",
                 A, tt, fB.A, fB.t, fA.A, fA.t, fD.A, fD.t, fH.A, fH.t, P1.A, P1.t, P1.fitStep, fA.A/A, fD.A/A);
          printf("    COLLATERAL: mates (%d px) injected crosstalk rms %.2f ADC, left after correction rms %.2f ADC (noise %.2f); quadrant (%d px) %.2f -> %.2f ADC (noise %.2f)\n",
                 pM, xtM, lfM, noM, pQ, xtQ, lfQ, noQ); }
        if(tTr){ snprintf(trLabel, sizeof trLabel, "%s", label.Data()); trCls = k; trPix = p; trA = A; trT = tt;
          for(int n = 0; n < NS; n++){ trRaw[n] = raw0[p*NS + n]; trInj[n] = rawI[p*NS + n]; trC0[n] = r0.corrected[p*NS + n]; trC1[n] = r1.corrected[p*NS + n];
            trTruth[n] = I.y[p*NS + n]; trX0[n] = Xsub(r0, p, n); trX1[n] = Xsub(r1, p, n); }
          const double fv[8] = {fB.A, fB.t, fA.A, fA.t, fD.A, fD.t, fH.A, fH.t}; for(int i = 0; i < 8; i++) trFit[i] = fv[i]; tTr->Fill(); }
        }   // slot
      }
    }
  }
  fclose(oRows); fclose(oSkip);
  if(fTr){ fTr->cd(); tTr->Write(); fTr->Close(); }
  printf("injectAllSignal: %d hosts, %d injection rows, %d skipped (hosts + injections), %d CHECK inject FAIL\n", nHosts, nRows, nSkip, nCheckBad);
}
