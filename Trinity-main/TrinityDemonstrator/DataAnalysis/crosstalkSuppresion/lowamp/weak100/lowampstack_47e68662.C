// =====================================================================================
//  lowampstack.C  (crosstalkremoval/lowamp, new 2026-11-25; plan i-would-like-to-imperative-ember, Phase 1)
//
//  Receiver stacks around WEAK source pulses (fitted A 25-240 ADC) at the shower time, for a few source pixels, to see
//  whether crosstalk is measurable below the model's 240 ADC primary threshold (allsignal/CrosstalkRemoval.h:322-325).
//  Library v1, the model, CorrectedData and the note are not touched: this macro only READS library/CrosstalkTemplates_v1.root.
//
//  Two modes, one event code path (ReadEvent + Stack), so the closure tests the code that makes the low-amplitude stacks:
//
//  MODE "closure": the v1 build events of each source (library/PrimaryPixel<NNN>/data/response_unsat/events.txt, sample
//    "build", A < 1500 ADC = the events of case 0 mates_low, buildtemplates.C:347-357). Two stacks per source:
//      "v1fit"  aligned on the A, t0 that v1 wrote in events.txt  -> tests reading, pedestal, alignment, grid, estimator;
//      "refit"  aligned on xtalk::FitPrimary with the library's primary template -> also tests the fit of the weak pulses;
//      "refit_0000_0700", "_0700_1000", "_1000_1500": the refit events by A (mean-estimator points of v1 events, page 4).
//    No 44 V cut and no dark-quadrant gate here (v1 had neither). Every event's v1 and refitted A, t0: closure_events.txt.
//
//  MODE "scan": every Test-tree entry of the files listed in FILELIST (one raw file per line, full path).
//    Event: bias 44.0 V (EntryBias of IEvent::Gethv, = CorrectedData/scripts/FlasherDivision.h:89); not in the "20 flat
//      channels" state (buildtemplates.C FLATSKIP rule, the prod build's setting, run_allpixels.sh:37).
//    Per pixel (= allsignal/CrosstalkRemoval.h:291-295, the model's own Prep): pedestal = mean of samples 0-99, rms over the
//      same samples, ok = pedestal in 3000-4100 ADC, use = rms >= 3 ADC (not flat), y_raw = pedestal - min(samples 230-250).
//    Quadrant "dark": no ok pixel with y_raw >= 240 ADC (AS_PRIMADC, the PI rule DECISIONS 77) and no ok pixel with any
//      sample <= 1 ADC in samples 0-499 (saturated or a read-out dropout; buildtemplate.C:262, kLastUsableSample 499).
//    Source s is a candidate when its quadrant is dark and it is ok + use. Its pulse: k0 = largest y in 230-250, A and t0
//      from xtalk::FitPrimary (library/CrosstalkTemplates.h:137) with the library primary of s (t0 free within +-10 ns).
//    MIRROR: the same fit on -y of the source (k0' = largest -y in 230-250). Light makes no negative pulse, so a mirror
//      candidate is a pure fluctuation of the source (electronic noise + night-sky photo-electrons).
//    Bins on the fitted A: 25-50, 50-100, 100-200, 200-240 ADC, real and mirror separately (8 stacks per source).
//
//  Stack (both modes): every receiver r = 0..255 (the source itself included, as r = s: its mean pulse), its
//    pedestal-subtracted y_r(k) = ped_r - raw_r(k) at u = 10 k - t0 on the v1 library grid (2.5 ns bins from u = -2500 ns,
//    2120 bins, buildtemplates.C:79-81). Per (source, stack, receiver, u bin): sum z, sum z^2, count. Per (source, stack,
//    u bin): count and sum A (the normalisation per ADC). Closure stacks also hold the v1 linear estimator sums
//    (sum A z, sum A^2, sum A^2 z^2, sum A^3 z, sum A^4 per receiver: buildtemplates.C:145-150 Lin / Solve).
//    Class means (c1, c2, cn per class and u bin): each event's mean z over the gated receivers of a class, summed and
//    squared, so a class-mean template gets its error from the event-to-event spread of that mean (receivers of one event
//    are correlated). Classes: relation (source / SIAB mate / quadrant / outside the quadrant) x ring (Chebyshev camera
//    distance from the source), plus all mates (64), all quadrant pixels (65), all outside pixels (66); ClassesOf().
//    Scan mode: a receiver OUTSIDE the source's quadrant is stacked only when its own quadrant is dark too, so the
//    out-of-quadrant pixels (no crosstalk in the model) are a control for direct light under the same condition.
//    Receivers are NOT required to be dark (that would fake a negative response at the source time; plan).
//
//  Output OUTDIR/: stacks.root (TH2D sz, szz, TH2F n per stack: x = u bin, y = receiver; TH1D nA, sA per stack;
//    TH1D "scalars" bins 1-3 = events, sum A, sum A^2; TH1D Areal / Amirror of every eligible candidate, 0-300 ADC),
//    counts.txt, candidates.txt (scan: one row per candidate with A >= 25 ADC), closure_events.txt (closure).
//    All TH are plain sums, so parts from several workers add with hadd.
//
//  Usage (rootandexact.sif, ExACT include path set; see run_lowamp.sh):
//    lowampstack("scan", "157,181,44,16", "<file list>", "out/parts/w00")
//    lowampstack("closure", "157", "", "out/closure/P157")
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IEvent.h"
#include "../../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include "../../library/CrosstalkTemplates.h"
#include "../../templates/rawpath.h"
#include <TFile.h>
#include <TTree.h>
#include <TH1D.h>
#include <TH2D.h>
#include <TH2F.h>
#include <TSystem.h>
#include <TString.h>
#include <TStopwatch.h>
#include <vector>
#include <string>
#include <map>
#include <set>
#include <fstream>
#include <sstream>
#include <numeric>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace lowamp {
  // ---- switches and constants (every number traced in the header above / README.txt) ----
  const bool   kPrintEveryCandidate = false;    // one stdout line per candidate (switchable per-event diagnostics)
  const bool   kPrintEveryEvent     = false;    // one stdout line per event: bias, flat, dark quadrants
  const int    kPix = 256, kSamples = 512, kPixelsPerSIAB = 16;
  const int    kPedFirst = 0, kPedLast = 99;   // prod build (run_allpixels.sh:32) = model (CrosstalkRemoval.h:291)
  const double kPedLo = 3000, kPedHi = 4100, kFlatADC = 3;   // CrosstalkRemoval.h:110
  const int    kW0 = 230, kW1 = 250;           // trigger window: k0 and y_raw (CrosstalkRemoval.h:23)
  const double kPrimADC = 240;                 // AS_PRIMADC (CrosstalkRemoval.h:125)
  const double kFloorADC = 1;                  // IUtilities::kSatADCFloor (buildtemplate.C:153)
  const int    kLastUsableSample = 499;        // buildtemplate.C:154
  const double kBiasV = 44.0;                  // FlasherDivision.h biasClass 44
  const double kSplitADC = 1500;               // closure: case 0 events are A < this (CrosstalkTemplates.h:40)
  const int    kNBinsA = 4;
  const double kBinEdge[kNBinsA + 1] = {25, 50, 100, 200, 240};   // ADC, the plan's bins
  const double kCandMinADC = 25;               // candidates.txt rows from this A up
  const int    kNClosureBins = 3;              // closure: the v1 events also stacked by refitted A (page 4 of lowampplots.C)
  const double kClosureEdge[kNClosureBins + 1] = {0, 700, 1000, 1500};   // ADC; v1's lowest build source is 449 ADC
  // the 20 flat-state channels and the FLATSKIP rule (buildtemplates.C:253-254)
  const int kFlatChannels[20] = {6, 9, 38, 41, 65, 78, 84, 97, 110, 116, 134, 137, 166, 169, 193, 206, 212, 225, 238, 244};
  const int kFlatFirst = 150, kFlatLast = 219, kFlatMin = 15; const double kFlatRmsADC = 3.0;
  const double UMIN = xtalk::kUMin, DU = xtalk::kDU; const int NB = xtalk::kNBins;
  inline int Bin(double u){ return (int)std::floor((u - UMIN)/DU); }

  inline int QuadOf(int p){ int x, y; CameraBin(p, &x, &y); return 2*(y/8) + x/8; }   // = CrosstalkRemoval.h:121

  // FlasherDivision.h:89 EntryBias (CalibrationFactor.cpp's rounding)
  inline float EntryBias(const std::vector<float>& hv){
    if(hv.empty()) return NAN;
    const float sum = std::accumulate(hv.begin(), hv.end(), 0.0);
    return std::round(10*(sum/hv.size()))/10; }

  // one event's 256 traces with the model's per-pixel quantities
  struct Ev {
    std::vector<short> raw; std::vector<double> ped, rms, yraw; std::vector<char> ok, use, floorAny;
    bool flatState = false; float bias = NAN; double camMeanY = 0;
    std::vector<char> dark;   // per quadrant
    double y(int c, int k) const { return ped[c] - raw[c*kSamples + k]; }
  };

  bool ReadEvent(IEvent* ev, Ev& E){
    E.raw.assign(kPix*kSamples, 0); E.ped.assign(kPix, 0); E.rms.assign(kPix, 0); E.yraw.assign(kPix, 0);
    E.ok.assign(kPix, 0); E.use.assign(kPix, 0); E.floorAny.assign(kPix, 0);
    int nOk = 0; double sumY = 0;
    for(int c = 0; c < kPix; c++){
      std::vector<Int_t> tr = ev->GetSignalValue(c); if((int)tr.size() < kSamples) continue;
      double s = 0; for(int n = kPedFirst; n <= kPedLast; n++) s += tr[n]; const double p = s/(kPedLast - kPedFirst + 1);
      if(p < kPedLo || p > kPedHi) continue;
      double v = 0; for(int n = kPedFirst; n <= kPedLast; n++) v += (tr[n] - p)*(tr[n] - p);
      E.ped[c] = p; E.rms[c] = std::sqrt(v/(kPedLast - kPedFirst + 1)); E.ok[c] = 1; E.use[c] = E.rms[c] >= kFlatADC;
      int mn = tr[kW0]; for(int n = kW0; n <= kW1; n++) mn = std::min(mn, tr[n]); E.yraw[c] = p - mn;
      for(int n = 0; n <= kLastUsableSample; n++) if(tr[n] <= kFloorADC){ E.floorAny[c] = 1; break; }
      for(int n = 0; n < kSamples; n++) E.raw[c*kSamples + n] = (short)tr[n];
      nOk++; sumY += E.yraw[c];
    }
    E.camMeanY = nOk ? sumY/nOk : 0;
    int nLow = 0;
    for(int c : kFlatChannels){ if(!E.ok[c]) continue; double m = 0, q = 0;
      for(int n = kFlatFirst; n <= kFlatLast; n++) m += E.raw[c*kSamples + n]; m /= (kFlatLast - kFlatFirst + 1);
      for(int n = kFlatFirst; n <= kFlatLast; n++){ const double d = E.raw[c*kSamples + n] - m; q += d*d; }
      if(std::sqrt(q/(kFlatLast - kFlatFirst + 1)) < kFlatRmsADC) nLow++; }
    E.flatState = nLow >= kFlatMin;
    E.dark.assign(4, 1);
    for(int c = 0; c < kPix; c++) if(E.ok[c] && (E.yraw[c] >= kPrimADC || E.floorAny[c])) E.dark[QuadOf(c)] = 0;
    E.bias = EntryBias(ev->Gethv());
    return nOk > 0; }

  // receiver classes of a source, for class-mean stacks whose errors come from the event-to-event spread of the class mean
  // (the receivers of one event are correlated: shower light, common mode). id = relation*16 + ring, ring = Chebyshev camera
  // distance max(|dx|, |dy|) capped at 15; relation 0 = the source itself, 1 = SIAB mate, 2 = other pixel of the quadrant,
  // 3 = outside the quadrant. Ids 64, 65, 66 = all mates, all quadrant pixels, all outside pixels.
  const int kNCls = 67, kClsAllMates = 64;
  std::vector<int> ClassesOf(int s){ std::vector<int> c(kPix); int sx, sy; CameraBin(s, &sx, &sy);
    for(int r = 0; r < kPix; r++){ int x, y; CameraBin(r, &x, &y); const int d = std::min(15, std::max(std::abs(x - sx), std::abs(y - sy)));
      const int rel = r == s ? 0 : r/kPixelsPerSIAB == s/kPixelsPerSIAB ? 1 : QuadOf(r) == QuadOf(s) ? 2 : 3; c[r] = rel*16 + d; }
    return c; }

  // accumulators of one stack (one source, one bin or closure set)
  struct Stack {
    std::string name; bool lin = false;
    std::vector<double> sz, szz; std::vector<float> n;              // [r*NB + b]
    std::vector<double> nA, sA;                                     // [b]
    std::vector<double> sAz, sA2, sA2z2, sA3z, sA4;                 // closure only, [r*NB + b]
    std::vector<double> c1, c2, cn;                                 // class means: [cls*NB + b] sum, sum of squares, count
    std::vector<int> cls;                                           // class of each receiver
    double N = 0, SA = 0, SA2 = 0;
    void Init(const std::string& nm, bool withLin, const std::vector<int>& classes){ name = nm; lin = withLin; cls = classes;
      sz.assign(kPix*NB, 0); szz.assign(kPix*NB, 0); n.assign(kPix*NB, 0); nA.assign(NB, 0); sA.assign(NB, 0);
      c1.assign(kNCls*NB, 0); c2.assign(kNCls*NB, 0); cn.assign(kNCls*NB, 0);
      if(lin){ sAz.assign(kPix*NB, 0); sA2.assign(kPix*NB, 0); sA2z2.assign(kPix*NB, 0); sA3z.assign(kPix*NB, 0); sA4.assign(kPix*NB, 0); } }
    // add one event aligned on t0; gate[r] = 0 leaves receiver r out of this event
    void Add(const Ev& E, double A, double t0, const std::vector<char>& gate){
      N += 1; SA += A; SA2 += A*A;
      std::vector<int> bk(kSamples); for(int k = 0; k < kSamples; k++) bk[k] = Bin(10.0*k - t0);
      for(int k = 0; k < kSamples; k++){ const int b = bk[k]; if(b < 0 || b >= NB) continue; nA[b] += 1; sA[b] += A; }
      static std::vector<double> es, en; es.assign(kNCls*kSamples, 0); en.assign(kNCls*kSamples, 0);   // this event's class sums
      for(int r = 0; r < kPix; r++){
        if(!E.ok[r] || !gate[r]) continue;
        const short* rw = &E.raw[r*kSamples]; const double p = E.ped[r];
        const int cr = cls[r], ca = cr >= 16 ? kClsAllMates + cr/16 - 1 : -1;
        for(int k = 0; k < kSamples; k++){ const int b = bk[k]; if(b < 0 || b >= NB) continue;
          const double z = p - rw[k]; const int i = r*NB + b;
          sz[i] += z; szz[i] += z*z; n[i] += 1;
          es[cr*kSamples + k] += z; en[cr*kSamples + k] += 1; if(ca >= 0){ es[ca*kSamples + k] += z; en[ca*kSamples + k] += 1; }
          if(lin){ sAz[i] += A*z; sA2[i] += A*A; sA2z2[i] += A*A*z*z; sA3z[i] += A*A*A*z; sA4[i] += A*A*A*A; } } }
      for(int c = 0; c < kNCls; c++) for(int k = 0; k < kSamples; k++){ const int b = bk[k]; const double m = en[c*kSamples + k];
        if(b < 0 || b >= NB || m <= 0) continue; const double v = es[c*kSamples + k]/m; const int i = c*NB + b; c1[i] += v; c2[i] += v*v; cn[i] += 1; } }
    void Write(TDirectory* d) const {
      d->cd();
      { auto hc = [&](const char* q, const std::vector<double>& v){ TH2D h(q, (name + " class means " + q).c_str(), NB, UMIN, UMIN + NB*DU, kNCls, -0.5, kNCls - 0.5);
          for(int c = 0; c < kNCls; c++) for(int b = 0; b < NB; b++) h.SetBinContent(b + 1, c + 1, v[c*NB + b]); h.Write(); };
        hc("c1", c1); hc("c2", c2); hc("cn", cn);
        TH1D hcl("class_of_receiver", (name + " class id of receiver r (bin r+1): relation*16 + ring").c_str(), kPix, -0.5, kPix - 0.5);
        for(int r = 0; r < kPix; r++) hcl.SetBinContent(r + 1, cls[r]); hcl.Write(); }
      auto h2 = [&](const char* q, const std::vector<double>& v){ TH2D h(q, (name + " " + q).c_str(), NB, UMIN, UMIN + NB*DU, kPix, -0.5, kPix - 0.5);
        for(int r = 0; r < kPix; r++) for(int b = 0; b < NB; b++) h.SetBinContent(b + 1, r + 1, v[r*NB + b]); h.Write(); };
      h2("sz", sz); h2("szz", szz);
      { TH2F h("n", (name + " n").c_str(), NB, UMIN, UMIN + NB*DU, kPix, -0.5, kPix - 0.5);
        for(int r = 0; r < kPix; r++) for(int b = 0; b < NB; b++) h.SetBinContent(b + 1, r + 1, n[r*NB + b]); h.Write(); }
      auto h1 = [&](const char* q, const std::vector<double>& v){ TH1D h(q, (name + " " + q).c_str(), NB, UMIN, UMIN + NB*DU);
        for(int b = 0; b < NB; b++) h.SetBinContent(b + 1, v[b]); h.Write(); };
      h1("nA", nA); h1("sA", sA);
      TH1D sc("scalars", (name + " scalars: 1 events, 2 sum A, 3 sum A^2").c_str(), 3, 0.5, 3.5);
      sc.SetBinContent(1, N); sc.SetBinContent(2, SA); sc.SetBinContent(3, SA2); sc.Write();
      if(lin){ h2("sAz", sAz); h2("sA2", sA2); h2("sA2z2", sA2z2); h2("sA3z", sA3z); h2("sA4", sA4); } }
  };

  std::vector<int> ParseList(const char* s){ std::vector<int> v; std::stringstream ss(s); std::string t; while(std::getline(ss, t, ',')) if(!t.empty()) v.push_back(atoi(t.c_str())); return v; }
  int BinOf(double A){ for(int k = 0; k < kNBinsA; k++) if(A >= kBinEdge[k] && A < kBinEdge[k+1]) return k; return -1; }
  std::string BinName(bool mirror, int k){ return Form("%s_%03.0f_%03.0f", mirror ? "mirror" : "real", kBinEdge[k], kBinEdge[k+1]); }
  // night from ".../Output/<night>/Merged_..." (lists/<night>.txt paths)
  std::string NightOfPath(const std::string& p){ const size_t e = p.rfind('/'); if(e == std::string::npos) return "?"; const size_t s = p.rfind('/', e - 1); return p.substr(s + 1, e - s - 1); }
}

void lowampstack(const char* MODE = "closure", const char* SOURCES = "157", const char* FILELIST = "", const char* OUTDIR = "out/closure/P157",
                 const char* LIBRARY = "../../library/CrosstalkTemplates_v1.root",
                 const char* V1ROOT = "../../library", long MAXENTRIES = -1)
{
  using namespace lowamp;
  TStopwatch sw;
  const bool closure = std::string(MODE) == "closure";
  if(!closure && std::string(MODE) != "scan"){ printf("MODE must be closure or scan\n"); return; }
  gSystem->mkdir(OUTDIR, kTRUE);
  const std::vector<int> src = ParseList(SOURCES);
  xtalk::Library lib; if(!lib.Open(LIBRARY)) return;
  std::map<int, const std::vector<float>*> prim;
  for(int s : src){ prim[s] = lib.Primary(s); if(!prim[s]){ printf("no primary template for P%d in %s\n", s, LIBRARY); return; } }
  printf("lowampstack %s, sources", MODE); for(int s : src) printf(" P%d (quadrant %d)", s, QuadOf(s)); printf("; library %s\n", LIBRARY);

  // ---- stacks ----
  std::map<int, std::vector<Stack>> st;   // per source: scan = 4 real + 4 mirror; closure = v1fit, refit
  for(int s : src){ auto& v = st[s]; const std::vector<int> cl = ClassesOf(s);
    if(closure){ v.resize(2 + kNClosureBins); v[0].Init("v1fit", true, cl); v[1].Init("refit", true, cl);
                 for(int k = 0; k < kNClosureBins; k++) v[2 + k].Init(Form("refit_%04.0f_%04.0f", kClosureEdge[k], kClosureEdge[k+1]), false, cl); }
    else { v.resize(2*kNBinsA); for(int m = 0; m < 2; m++) for(int k = 0; k < kNBinsA; k++) v[m*kNBinsA + k].Init(BinName(m, k), false, cl); } }
  std::map<int, TH1D*> hReal, hMirror;
  for(int s : src){ hReal[s] = new TH1D(Form("Areal_P%03d", s), Form("P%d fitted A of every eligible candidate;A (ADC);candidates", s), 300, 0, 300);
                    hMirror[s] = new TH1D(Form("Amirror_P%03d", s), Form("P%d fitted A of the mirror (-y) fit;A (ADC);candidates", s), 300, 0, 300);
                    hReal[s]->SetDirectory(nullptr); hMirror[s]->SetDirectory(nullptr); }

  // ---- counts ----
  long nFiles = 0, nUnreadable = 0, nEntries = 0, nRead = 0, nBiasOther = 0, nBiasNan = 0, nFlat = 0;
  std::map<int, long> nSrcNotOk, nQuadNotDark, nElig, nBelow, nAbove, nMBelow, nMAbove;
  std::map<int, std::vector<long>> nReal, nMirror; for(int s : src){ nReal[s].assign(kNBinsA, 0); nMirror[s].assign(kNBinsA, 0); }
  FILE* cand = closure ? nullptr : fopen(Form("%s/candidates.txt", OUTDIR), "w");
  if(cand) fprintf(cand, "# night file entry source kind A_ADC t0_ns k0 yraw_source_ADC bin camera_mean_yraw_ADC dark_quadrants   (kind R = real fit on y, M = mirror fit on -y; rows with A >= %.0f ADC)\n", kCandMinADC);
  FILE* cev = closure ? fopen(Form("%s/closure_events.txt", OUTDIR), "w") : nullptr;
  if(cev) fprintf(cev, "# source night file entry bias_V A_v1 A_refit t0_v1_ns t0_refit_ns k0 flat_state\n");

  Ev E; std::vector<char> gateAll(kPix, 1), gate(kPix, 1);
  auto fitSource = [&](int s, bool mirror, int& k0, double& A, double& t0){
    std::vector<double> y(kSamples); for(int k = 0; k < kSamples; k++) y[k] = (mirror ? -1 : 1)*E.y(s, k);
    k0 = kW0; for(int k = kW0; k <= kW1; k++) if(y[k] > y[k0]) k0 = k;
    xtalk::FitPrimary(y, k0, *prim[s], A, t0); };

  if(closure){
    // ---- closure: v1 build events of each source with A < 1500 ADC ----
    struct CE { int s; std::string night, file; long entry; double A, t0; };
    std::vector<CE> list;
    for(int s : src){
      std::ifstream in(Form("%s/PrimaryPixel%03d/data/response_unsat/events.txt", V1ROOT, s)); std::string l; int m = 0;
      while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream is(l); std::string img, night, file, sample; long e; double A, Ape, t0;
        if(!(is >> img >> night >> file >> e >> sample >> A >> Ape >> t0)) continue;
        if(sample != "build" || A >= kSplitADC) continue; list.push_back({s, night, file, e, A, t0}); m++; }
      printf("closure P%d: %d v1 build events with A < %.0f ADC\n", s, m, kSplitADC); }
    std::sort(list.begin(), list.end(), [](const CE& a, const CE& b){ return a.file != b.file ? a.file < b.file : a.entry < b.entry; });
    std::string open; TFile* f = nullptr; TTree* t = nullptr; IEvent* ev = nullptr;
    for(auto& c : list){
      if(c.file != open){ if(ev){ delete ev; ev = nullptr; } if(f){ f->Close(); delete f; f = nullptr; } t = nullptr; open = c.file;
        f = TFile::Open(rawpath::resolve(c.file.c_str(), c.night.c_str())); if(!f || f->IsZombie()){ nUnreadable++; f = nullptr; continue; }
        t = (TTree*)f->Get("Test"); if(!t){ nUnreadable++; continue; } ev = new IEvent(); t->SetBranchAddress("Events", &ev); nFiles++; }
      if(!t) continue;
      t->GetEntry(c.entry); nRead++; ReadEvent(ev, E);
      if(!E.ok[c.s]){ nSrcNotOk[c.s]++; continue; }
      int k0; double A, t0; fitSource(c.s, false, k0, A, t0);
      fprintf(cev, "%d %s %s %ld %.1f %.2f %.3f %.3f %.3f %d %d\n", c.s, c.night.c_str(), c.file.c_str(), c.entry, E.bias, c.A, A, c.t0, t0, k0, (int)E.flatState);
      st[c.s][0].Add(E, c.A, c.t0, gateAll);
      st[c.s][1].Add(E, A, t0, gateAll);
      for(int k = 0; k < kNClosureBins; k++) if(A >= kClosureEdge[k] && A < kClosureEdge[k+1]) st[c.s][2 + k].Add(E, A, t0, gateAll);
      nElig[c.s]++;
    }
    if(ev) delete ev; if(f){ f->Close(); delete f; }
  } else {
    // ---- scan ----
    std::vector<std::string> files; { std::ifstream in(FILELIST); std::string l; while(std::getline(in, l)) if(!l.empty() && l[0] != '#') files.push_back(l); }
    printf("scan: %zu files from %s\n", files.size(), FILELIST);
    for(auto& fn : files){
      if(MAXENTRIES > 0 && nRead >= MAXENTRIES) break;
      TFile* f = TFile::Open(fn.c_str()); TTree* t = (f && !f->IsZombie()) ? (TTree*)f->Get("Test") : nullptr;
      if(!t){ nUnreadable++; if(f){ f->Close(); delete f; } continue; }
      nFiles++; IEvent* ev = new IEvent(); t->SetBranchAddress("Events", &ev);
      const std::string night = NightOfPath(fn), base = gSystem->BaseName(fn.c_str());
      for(Long64_t e = 0; e < t->GetEntries(); e++){
        if(MAXENTRIES > 0 && nRead >= MAXENTRIES) break;
        nEntries++; t->GetEntry(e); nRead++; ReadEvent(ev, E);
        if(kPrintEveryEvent) printf("event %s E%lld bias %.1f flat %d dark %d%d%d%d camMean %.1f\n", base.c_str(), e, E.bias, (int)E.flatState, E.dark[0], E.dark[1], E.dark[2], E.dark[3], E.camMeanY);
        if(std::isnan(E.bias)){ nBiasNan++; continue; }
        if(std::fabs(E.bias - kBiasV) > 1e-3){ nBiasOther++; continue; }
        if(E.flatState){ nFlat++; continue; }
        const int nDark = E.dark[0] + E.dark[1] + E.dark[2] + E.dark[3];
        for(int s : src){
          if(!E.ok[s] || !E.use[s]){ nSrcNotOk[s]++; continue; }
          const int q = QuadOf(s); if(!E.dark[q]){ nQuadNotDark[s]++; continue; }
          nElig[s]++;
          for(int r = 0; r < kPix; r++){ const int qr = QuadOf(r); gate[r] = (qr == q || E.dark[qr]) ? 1 : 0; }
          for(int m = 0; m < 2; m++){
            int k0; double A, t0; fitSource(s, m == 1, k0, A, t0);
            (m ? hMirror : hReal)[s]->Fill(A);
            const int k = BinOf(A);
            if(A < kBinEdge[0]) (m ? nMBelow : nBelow)[s]++; else if(A >= kBinEdge[kNBinsA]) (m ? nMAbove : nAbove)[s]++;
            if(k >= 0){ (m ? nMirror : nReal)[s][k]++; st[s][m*kNBinsA + k].Add(E, A, t0, gate); }
            if(A >= kCandMinADC && cand) fprintf(cand, "%s %s %lld %d %c %.2f %.3f %d %.1f %d %.1f %d\n", night.c_str(), base.c_str(), e, s, m ? 'M' : 'R', A, t0, k0, E.yraw[s], k, E.camMeanY, nDark);
            if(kPrintEveryCandidate && k >= 0) printf("cand %s E%lld P%d %c A %.1f t0 %.2f k0 %d yraw %.1f bin %d\n", base.c_str(), e, s, m ? 'M' : 'R', A, t0, k0, E.yraw[s], k);
          }
        }
      }
      delete ev; f->Close(); delete f;
    }
  }
  if(cand) fclose(cand); if(cev) fclose(cev);

  // ---- write ----
  TFile out(Form("%s/stacks.root", OUTDIR), "RECREATE");
  for(int s : src){ TDirectory* d = out.mkdir(Form("P%03d", s));
    for(auto& S : st[s]){ TDirectory* dd = d->mkdir(S.name.c_str()); S.Write(dd); }
    d->cd(); hReal[s]->Write(); hMirror[s]->Write(); }
  out.Close();
  FILE* c = fopen(Form("%s/counts.txt", OUTDIR), "w");
  fprintf(c, "# lowampstack.C %s, sources %s, list %s, library %s\n", MODE, SOURCES, FILELIST, LIBRARY);
  fprintf(c, "files %ld unreadable %ld entries %ld read %ld bias_nan %ld bias_not_44 %ld flat_state %ld\n", nFiles, nUnreadable, nEntries, nRead, nBiasNan, nBiasOther, nFlat);
  for(int s : src){
    fprintf(c, "P%d source_not_ok_or_flat %ld quadrant_not_dark %ld eligible %ld", s, nSrcNotOk[s], nQuadNotDark[s], nElig[s]);
    if(!closure){ fprintf(c, " real_below25 %ld", nBelow[s]); for(int k = 0; k < kNBinsA; k++) fprintf(c, " real_%s %ld", BinName(false, k).c_str() + 5, nReal[s][k]); fprintf(c, " real_above240 %ld", nAbove[s]);
                  fprintf(c, " mirror_below25 %ld", nMBelow[s]); for(int k = 0; k < kNBinsA; k++) fprintf(c, " mirror_%s %ld", BinName(true, k).c_str() + 7, nMirror[s][k]); fprintf(c, " mirror_above240 %ld", nMAbove[s]); }
    else fprintf(c, " stacked_v1fit %.0f stacked_refit %.0f", st[s][0].N, st[s][1].N);
    fprintf(c, "\n"); }
  fprintf(c, "cpu_s %.0f real_s %.0f\n", sw.CpuTime(), sw.RealTime());
  fclose(c);
  printf("done: %ld files, %ld entries read, %.0f s real, %.0f s cpu -> %s\n", nFiles, nRead, sw.RealTime(), sw.CpuTime(), OUTDIR);
  lib.PrintStats();
}
