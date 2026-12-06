// =====================================================================================
//  buildtemplates.C  (crosstalkremoval, new 2026-11-03)
//
//  Template library and linearity for one source pixel, following the analysis note
//  trinity_crosstalk_implementation-2.pdf (Implementation concept v2.1, 2026-11-03), section 3, with the crosstalk models
//  you set on 2026-11-03:
//    case 1  SIAB mates (same SIAB as the source), primary A < SPLIT (1500 ADC): linear, z = A T_low(u)        [eq. 3]
//    case 2  SIAB mates, A >= SPLIT: CONSTANT crosstalk, z = C(u), independent of A (least squares: the mean of z)
//    case 3  the other pixels of the source's quadrant (its 3 other SIABs): linear over all A, z = A T(u)       [eq. 3]
//    case 3 selection (your request, 2026-11-03): per pixel only events whose EXPECTED crosstalk |k| A >= SNMIN (3) x the
//       pixel's noise, and whose noise in that event <= NOISEMAX (1.5) x its median. See "case 3 selection" below.
//  Every other receiver (the other 3 quadrants) gets the linear eq. 3 template too, for inspection ("initially inspect all
//  receiving pixels").
//
//  Steps (note section 3):
//    0  events: images<j>/index.txt; nights in time order alternate between BUILD and HELD-OUT (your choice, 2026-11-03);
//       the held-out half never enters a template ("keep a separate sample of muons out of this construction").
//       Pedestal of every channel = mean of samples PEDFIRST..PEDLAST (150-219; you will be asked again about 0-100);
//       y_i(t) = pedestal_i - raw_i(t), so the primary is positive.
//    2  initial T_jj: primaries aligned on their peak sample, divided by it, averaged.
//    3  fit A and t0 per event: minimise sum_n [y_j(t_n) - A T_jj(t_n - t0)]^2 over samples peak-4..peak+6, A analytic,
//       t0 by a 0.25 ns scan + parabola. T_jj lives on a DU = 2.5 ns grid and is linearly interpolated between its points.
//    4  refine T_jj: every build waveform shifted by its t0 and divided by its A goes into the 2.5 ns grid (the events'
//       sub-sample phases fill it), averaged, peak renormalised to 1 at u = 0; refit; repeat until max|dT| < 1e-3 and the
//       rms change of t0 < 0.05 ns. Interpolation check: chi2/ndf (sigma = pedestal rms) and the mean residual against u.
//    5  every channel aligned on the fitted t0: z_ie(u) = y_ie(u + t0_e), samples binned on the same 2.5 ns grid.
//    6  templates per 2.5 ns bin: linear T = sum A z / sum A^2 with error sqrt(sum A^2 (z - A T)^2) / sum A^2;
//       constant C = mean z with error rms / sqrt(n).
//    7  extra pulses: each build event predicted with the case models (primary: A T_jj); an event is rejected when a
//       channel (primary + the 63 quadrant receivers) has >= 3 consecutive samples beyond REJSIGMA x its pedestal rms
//       AND beyond REJMINPE (10 PE: a clear pulse, not the few-PE dark counts / NSB that every event has somewhere)
//       in u = -300..+1000 ns, outside -50..+150 ns (where the models are least exact). Templates rebuilt, repeated
//       until the rejected set no longer changes. Every event's largest 3-sample excursion is written to events.txt, so
//       the threshold can be set from its distribution.
//  Proportionality and pulse shape: every template = (its peak value) x (its shape scaled to unit peak). Peak value =
//  largest POSITIVE T (the main crosstalk lobe) in u = -50..+300 ns for the mates and the quadrant pixels (largest |T| for
//  the inspection-only receivers): per unit A for cases 1 and 3, in ADC for case 2.
//  Linearity check (note section 5): each event's crosstalk at the template's peak time (interpolated from its samples)
//  against A, with the case model, for build and held-out events; residual = data - model.
//
//  Output <outdir>/ (default response<j>/): nights_build.txt and nights_heldout.txt (every night with its events),
//    primary_template.txt, templates_mates_low_linear.txt,
//    templates_mates_high_constant.txt, templates_quadrant_linear.txt, templates_all_linear.txt, proportionality.txt,
//    events.txt, and the pages primary_template.png, template_shapes.png, templates_absolute.png, proportionality.png,
//    linearity_model.png.
//  Usage (rootandexact.sif): ./run_buildtemplates.sh <pixel>
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IEvent.h"
#include "../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include "rawpath.h"
#include <TFile.h>
#include <TTree.h>
#include <TCanvas.h>
#include <TPad.h>
#include <TGraph.h>
#include <TGraphErrors.h>
#include <TH1F.h>
#include <TProfile.h>
#include <TLine.h>
#include <TLatex.h>
#include <TLegend.h>
#include <TStyle.h>
#include <TColor.h>
#include <TSystem.h>
#include <TString.h>
#include <TMD5.h>
#include <TDatime.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <algorithm>
#include <numeric>
#include <cmath>
#include <cstdio>

namespace {
  const int    kPixels = 256, kSamples = 512, kPixelsPerSIAB = 16;
  const double kADCperPE = 24.1;
  const double DU = 2.5, UMIN = -2500, UMAX = 2800;                 // template grid, ns
  const int    NB = (int)((UMAX - UMIN)/DU);
  const int    kFitFirst = -4, kFitLast = 6;                       // primary fit window, samples around its peak sample
  const double kPeakSearchFirst = -50, kPeakSearchLast = 300;      // ns: where a template's peak (proportionality) is taken
  const double kRejFirst = -300, kRejLast = 1000, kRejSkipFirst = -50, kRejSkipLast = 150;   // ns, step 7
  const double kShowFirst = -150, kShowLast = 800;                 // ns, plots
  enum Cls { kPrimary = 0, kMate = 1, kQuad = 2, kOther = 3 };

  inline int    Bin(double u){ return (int)floor((u - UMIN)/DU); }
  inline double Centre(int b){ return UMIN + (b + 0.5)*DU; }
  // linear interpolation of a grid function at u
  inline double Interp(const std::vector<double>& T, double u){
    const double x = (u - UMIN)/DU - 0.5; int b = (int)floor(x); const double f = x - b;
    if(b < 0) return T[0]; if(b >= NB - 1) return T[NB-1];
    return T[b]*(1-f) + T[b+1]*f;
  }
  // fill empty grid bins by linear interpolation between filled neighbours
  void FillGaps(std::vector<double>& v, const std::vector<double>& n){
    int last = -1;
    for(int b = 0; b < NB; b++){
      if(n[b] <= 0) continue;
      if(last >= 0 && b - last > 1) for(int k = last+1; k < b; k++) v[k] = v[last] + (v[b]-v[last])*(k-last)/double(b-last);
      if(last < 0) for(int k = 0; k < b; k++) v[k] = v[b];
      last = b;
    }
    if(last >= 0) for(int k = last+1; k < NB; k++) v[k] = v[last];
  }

  struct BEvent {
    int num = 0; TString night; std::string file; long ev = 0; bool build = false;
    int k0 = -1; double A = 0, t0 = 0, chi2ndf = 0;
    std::vector<short> raw; std::vector<float> ped, rms; std::vector<char> ok;
    int rejIter = 0; std::string why; double maxExcPE = 0;   // step 7: largest 3-sample residual excursion (PE)
    inline double y(int c, int n) const { return ped[c] - raw[c*kSamples + n]; }
  };

  double Mean(const std::vector<Int_t>& tr, int a, int b){ double s = 0; for(int k = a; k <= b; k++) s += tr[k]; return s/(b-a+1); }

  // step 3: fit A and t0 of one event with the current primary template
  void FitPrimary(BEvent& e, int src, const std::vector<double>& T){
    auto eval = [&](double t0, double& A, double& chi2){
      double syt = 0, stt = 0, syy = 0;
      for(int n = e.k0 + kFitFirst; n <= e.k0 + kFitLast; n++){ const double tv = Interp(T, 10.0*n - t0), yv = e.y(src, n); syt += yv*tv; stt += tv*tv; syy += yv*yv; }
      A = stt > 0 ? syt/stt : 0; chi2 = syy - A*syt; };
    double best = 1e300, bestT = 10.0*e.k0, bestA = 0; const double c0 = 10.0*e.k0;
    std::vector<double> chis;
    for(int s = -40; s <= 40; s++){ double A, ch; eval(c0 + 0.25*s, A, ch); chis.push_back(ch); if(ch < best){ best = ch; bestT = c0 + 0.25*s; bestA = A; } }
    const int i = (int)lround((bestT - c0)/0.25) + 40;
    if(i > 0 && i < (int)chis.size()-1){                          // parabola through the three best points
      const double d = chis[i-1] - 2*chis[i] + chis[i+1];
      if(d > 0){ const double off = 0.5*(chis[i-1] - chis[i+1])/d; bestT += 0.25*off; double A, ch; eval(bestT, A, ch); bestA = A; best = ch; }
    }
    e.t0 = bestT; e.A = bestA;
    const double sig = std::max(1.0, (double)e.rms[src]);
    e.chi2ndf = best/(sig*sig)/(kFitLast - kFitFirst + 1 - 2);
  }

  struct Lin { std::vector<double> s1, s2, szz, s3, s4; void init(){ s1.assign(NB,0); s2.assign(NB,0); szz.assign(NB,0); s3.assign(NB,0); s4.assign(NB,0); }
               void add(int b, double A, double z){ s1[b] += A*z; s2[b] += A*A; szz[b] += A*A*z*z; s3[b] += A*A*A*z; s4[b] += A*A*A*A; } };
  struct Con { std::vector<double> sz, szz, n; void init(){ sz.assign(NB,0); szz.assign(NB,0); n.assign(NB,0); }
               void add(int b, double z){ sz[b] += z; szz[b] += z*z; n[b] += 1; } };
  void Solve(const Lin& L, std::vector<double>& T, std::vector<double>& E){
    T.assign(NB, 0); E.assign(NB, 0); std::vector<double> cnt(NB, 0);
    for(int b = 0; b < NB; b++) if(L.s2[b] > 0){ T[b] = L.s1[b]/L.s2[b]; E[b] = sqrt(std::max(0.0, L.szz[b] - 2*T[b]*L.s3[b] + T[b]*T[b]*L.s4[b]))/L.s2[b]; cnt[b] = 1; }
    FillGaps(T, cnt); FillGaps(E, cnt);
  }
  void Solve(const Con& C, std::vector<double>& T, std::vector<double>& E){
    T.assign(NB, 0); E.assign(NB, 0);
    for(int b = 0; b < NB; b++) if(C.n[b] > 1){ T[b] = C.sz[b]/C.n[b]; E[b] = sqrt(std::max(0.0, C.szz[b]/C.n[b] - T[b]*T[b])/C.n[b]); }
    FillGaps(T, C.n); FillGaps(E, C.n);
  }
  // peak of the primary template: least-squares parabola through the bins within +-10 ns of the highest bin in -20..+20 ns.
  // Its top is flat to 0.3% over 5 ns, so the highest bin alone jumps between neighbours (2026-11-03, the time origin
  // flipped by 3.4 ns between iterations); the parabola uses the whole top and is stable.
  void RobustPeak(const std::vector<double>& T, double& u, double& v){
    int bm = Bin(-20); for(int b = Bin(-20); b <= Bin(20); b++) if(T[b] > T[bm]) bm = b;
    double s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, t0 = 0, t1 = 0, t2 = 0;
    for(int b = bm - 4; b <= bm + 4; b++){ const double x = Centre(b) - Centre(bm), y = T[b];
      s0 += 1; s1 += x; s2 += x*x; s3 += x*x*x; s4 += x*x*x*x; t0 += y; t1 += x*y; t2 += x*x*y; }
    // solve the 3x3 normal equations for y = a + b x + c x^2 (Cramer's rule)
    const double D = s0*(s2*s4 - s3*s3) - s1*(s1*s4 - s3*s2) + s2*(s1*s3 - s2*s2);
    const double a = (t0*(s2*s4 - s3*s3) - s1*(t1*s4 - s3*t2) + s2*(t1*s3 - s2*t2))/D;
    const double b = (s0*(t1*s4 - s3*t2) - t0*(s1*s4 - s3*s2) + s2*(s1*t2 - t1*s2))/D;
    const double c = (s0*(s2*t2 - t1*s3) - s1*(s1*t2 - t1*s2) + t0*(s1*s3 - s2*s2))/D;
    if(c < 0){ const double xv = -b/(2*c); u = Centre(bm) + xv; v = a + b*xv + c*xv*xv; } else { u = Centre(bm); v = T[bm]; }
  }
  // peak of a template in the peak window: value and time. positiveOnly = the largest POSITIVE value, used for the SIAB mates
  // and the quadrant pixels so every pixel of a case is measured on the same feature, its main crosstalk lobe (2026-11-03:
  // with "largest |T|", P200's upward lobe at +146 ns, of nearly the same size, was taken instead). Otherwise largest |T|.
  std::pair<double,double> Peak(const std::vector<double>& T, bool positiveOnly = false){
    double v = 0, at = 0;
    for(int b = Bin(kPeakSearchFirst); b <= Bin(kPeakSearchLast); b++){ const bool better = positiveOnly ? T[b] > v : fabs(T[b]) > fabs(v); if(better){ v = T[b]; at = Centre(b); } }
    return {v, at}; }

  void Text(double x, double y, const char* s, double size, Color_t c = kBlack){
    TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(size); t->SetTextFont(42); t->SetTextColor(c); t->SetBit(kCanDelete); t->Draw(); }
  TGraph* GridGraph(const std::vector<double>& v, double scale, Color_t c, int w, int style = 1, double first = kShowFirst, double last = kShowLast){
    std::vector<double> x, y; for(int b = Bin(first); b <= Bin(last); b++){ x.push_back(Centre(b)); y.push_back(v[b]/scale); }
    TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetLineColor(c); g->SetLineWidth(w); g->SetLineStyle(style); g->SetBit(kCanDelete); return g; }
  TH1F* Frame(const char* n, double x0, double x1, double y0, double y1, const char* xt, const char* yt){
    TH1F* f = new TH1F(n, "", 10, x0, x1); f->SetBit(kCanDelete); f->SetMinimum(y0); f->SetMaximum(y1);
    f->GetXaxis()->SetTitle(xt); f->GetYaxis()->SetTitle(yt); f->GetXaxis()->SetTitleSize(0.045); f->GetYaxis()->SetTitleSize(0.045);
    f->GetXaxis()->SetLabelSize(0.04); f->GetYaxis()->SetLabelSize(0.04); f->GetYaxis()->SetTitleOffset(1.25); f->Draw("AXIS"); return f; }
  void HLine(double x0, double x1, double y, Color_t c = kGray+1, int st = 2){ TLine* l = new TLine(x0, y, x1, y); l->SetLineColor(c); l->SetLineStyle(st); l->SetBit(kCanDelete); l->Draw(); }
  void VLine(double x, double y0, double y1, Color_t c = kGray+1, int st = 2){ TLine* l = new TLine(x, y0, x, y1); l->SetLineColor(c); l->SetLineStyle(st); l->SetBit(kCanDelete); l->Draw(); }
}

void buildtemplates(int SOURCE = 157, const char* indexfile = "images157/index.txt", const char* outdir = "response157",
                    int PEDFIRST = 150, int PEDLAST = 219, double SPLIT = 1500, double REJSIGMA = 6, double REJMINPE = 10,
                    double SNMIN = 3, double NOISEMAX = 1.5, int W0 = 230, int W1 = 250,
                    const char* archive = rawpath::kArchive, int HELDOUTEVERY = 0, int FLATSKIP = 0, int STEP7FLAG = 0)
{
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0);
  gSystem->mkdir(outdir, kTRUE);
  // HELDOUTEVERY (Phase 4, 2026-11-04, your choice "10% for both"): 0 = nights alternate (1st, 3rd, ... build) as before;
  // N > 0 = every Nth night in time order held out (the Nth, 2Nth, ...), the rest build: run_split10_sat.sh's rule.
  const TString splitText = HELDOUTEVERY > 0 ? TString::Format("every %dth night held out, the rest build", HELDOUTEVERY) : TString("alternate: 1st, 3rd, ... build; 2nd, 4th, ... held-out");
  // ---- receivers by class ----
  int sx, sy; CameraBin(SOURCE, &sx, &sy);
  std::vector<int> cls(kPixels, kOther); std::vector<int> mates, quad;
  for(int p = 0; p < kPixels; p++){
    int x, y; CameraBin(p, &x, &y);
    if(p == SOURCE) cls[p] = kPrimary;
    else if(p/kPixelsPerSIAB == SOURCE/kPixelsPerSIAB){ cls[p] = kMate; mates.push_back(p); }
    else if(x/8 == sx/8 && y/8 == sy/8){ cls[p] = kQuad; quad.push_back(p); }
  }
  std::set<int> quadSIABs; for(int p : quad) quadSIABs.insert(p/kPixelsPerSIAB);
  printf("source P%d (SIAB %d): %zu SIAB mates (cases 1, 2), %zu other quadrant pixels in SIABs", SOURCE, SOURCE/kPixelsPerSIAB, mates.size(), quad.size());
  for(int s : quadSIABs) printf(" %d", s); printf(" (case 3)\n");

  // ---- step 0: events, build / held-out by alternate nights ----
  std::vector<BEvent> E;
  { std::ifstream in(indexfile); std::string l;
    while(std::getline(in, l)){
      if(l.empty() || l[0] == '#') continue;
      std::istringstream is(l); BEvent e; int ch, imin, nother; double b, amp; std::string tree, src;
      if(!(is >> e.num >> e.file >> tree >> e.ev >> ch >> b >> amp >> imin >> nother) || ch != SOURCE) continue;
      if(is >> src) e.night = rawpath::nightOf(src.c_str());
      E.push_back(e);
    } }
  std::vector<TString> nights; for(auto& e : E) if(std::find(nights.begin(), nights.end(), e.night) == nights.end()) nights.push_back(e.night);
  std::sort(nights.begin(), nights.end());
  std::map<TString,bool> isBuild; for(size_t i = 0; i < nights.size(); i++) isBuild[nights[i]] = HELDOUTEVERY > 0 ? ((i + 1) % HELDOUTEVERY != 0) : (i % 2 == 0);
  for(auto& e : E) e.build = isBuild[e.night];
  if(HELDOUTEVERY > 0) printf("%zu events from %zu nights: every %dth night in time order held out, the rest build\n", E.size(), nights.size(), HELDOUTEVERY);
  else printf("%zu events from %zu nights: build = nights 1st, 3rd, 5th ... in time order\n", E.size(), nights.size());
  // the two night lists (your request: keep a list of the nights used for the templates and of those held for validation)
  { std::map<TString,int> perNight; for(auto& e : E) perNight[e.night]++;
    for(int w = 0; w < 2; w++){
      FILE* o = fopen(TString::Format("%s/%s", outdir, w == 0 ? "nights_build.txt" : "nights_heldout.txt"), "w");
      int nn = 0, ne = 0; for(auto& nt : nights) if(isBuild[nt] == (w == 0)){ nn++; ne += perNight[nt]; }
      fprintf(o, "# P%d %s: %d nights, %d events (before step 7). Nights of %s in time order %s.\n",
              SOURCE, w == 0 ? "nights USED TO BUILD the templates" : "nights HELD OUT for validation (never used in a template)", nn, ne, indexfile,
              HELDOUTEVERY > 0 ? splitText.Data() : "alternate: 1st, 3rd, ... build; 2nd, 4th, ... held-out");
      fprintf(o, "# night  events\n");
      for(auto& nt : nights) if(isBuild[nt] == (w == 0)) fprintf(o, "%s %d\n", nt.Data(), perNight[nt]);
      fclose(o);
    } }

  // ---- read every event once, grouped by file ----
  const int kFlatChannels[20] = {6, 9, 38, 41, 65, 78, 84, 97, 110, 116, 134, 137, 166, 169, 193, 206, 212, 225, 238, 244};
  const int kFlatFirst = 150, kFlatLast = 219, kFlatMin = 15; const double kFlatADC = 3.0;
  std::vector<TString> flatSkipped;
  { std::vector<int> order(E.size()); std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](int a, int b){ return E[a].file != E[b].file ? E[a].file < E[b].file : E[a].ev < E[b].ev; });
    std::string openFile; TFile* f = nullptr; TTree* t = nullptr; IEvent* ev = nullptr; int missing = 0;
    for(int k : order){
      BEvent& e = E[k];
      if(e.file != openFile){
        if(ev){ delete ev; ev = nullptr; } if(f){ f->Close(); delete f; f = nullptr; } t = nullptr; openFile = "";
        f = TFile::Open(rawpath::resolve(e.file.c_str(), e.night, archive)); if(!f || f->IsZombie()){ f = nullptr; missing++; continue; }
        t = (TTree*)f->Get("Test"); if(!t){ f->Close(); delete f; f = nullptr; missing++; continue; }
        ev = new IEvent(); t->SetBranchAddress("Events", &ev); openFile = e.file;
      }
      if(!t) continue;
      t->GetEntry(e.ev);
      e.raw.assign(kPixels*kSamples, 0); e.ped.assign(kPixels, 0); e.rms.assign(kPixels, 0); e.ok.assign(kPixels, 0);
      for(int c = 0; c < kPixels; c++){
        std::vector<Int_t> tr = ev->GetSignalValue(c); if((int)tr.size() < kSamples) continue;
        const double p = Mean(tr, PEDFIRST, PEDLAST); if(p < 3000 || p > 4100) continue;
        double s = 0; for(int n = PEDFIRST; n <= PEDLAST; n++) s += (tr[n]-p)*(tr[n]-p);
        e.ped[c] = p; e.rms[c] = sqrt(s/(PEDLAST-PEDFIRST+1)); e.ok[c] = 1;
        for(int n = 0; n < kSamples; n++) e.raw[c*kSamples+n] = tr[n];
      }
      if(!e.ok[SOURCE]){ missing++; e.raw.clear(); continue; }
      // FLATSKIP (Phase 4, 2026-11-04, your decision "flag flat events and do not include them at all"; 0 = off): an event in
      // the "20 flat channels" state is flagged (flat_state_events.txt) and enters nothing, neither build nor held-out. State =
      // at least kFlatMin of the 20 channels with rms < kFlatADC in samples kFlatFirst..kFlatLast (the channels are flat from
      // sample 1 on; sample 0 sits ~40 ADC off, so the pedestal window 0-99 cannot show it). In P157's events it is 0 or 20.
      if(FLATSKIP){ int nLow = 0;
        for(int c : kFlatChannels){ if(!e.ok[c]) continue; double m = 0, q = 0; for(int n = kFlatFirst; n <= kFlatLast; n++) m += e.raw[c*kSamples+n]; m /= (kFlatLast-kFlatFirst+1);
          for(int n = kFlatFirst; n <= kFlatLast; n++) q += (e.raw[c*kSamples+n]-m)*(e.raw[c*kSamples+n]-m); if(sqrt(q/(kFlatLast-kFlatFirst+1)) < kFlatADC) nLow++; }
        if(nLow >= kFlatMin){ flatSkipped.push_back(TString::Format("%04d %s %s %ld %s %d", e.num, e.night.Data(), e.file.c_str(), e.ev, e.build ? "build" : "heldout", nLow)); e.raw.clear(); continue; } }
      int k0 = W0; for(int n = W0; n <= W1; n++) if(e.y(SOURCE, n) > e.y(SOURCE, k0)) k0 = n;
      e.k0 = k0;
    }
    if(ev) delete ev; if(f){ f->Close(); delete f; }
    printf("read: %d events not readable\n", missing);
    if(FLATSKIP){ FILE* fo = fopen(TString::Format("%s/flat_state_events.txt", outdir), "w");
      fprintf(fo, "# P%d: events in the \"20 flat channels\" state (>= %d of P6 P9 P38 P41 P65 P78 P84 P97 P110 P116 P134 P137 P166 P169 P193 P206 P212 P225 P238 P244 with rms < %.0f ADC in samples %d-%d), FLAGGED and left out of everything (FLATSKIP)\n# image night file event sample channels_below\n", SOURCE, kFlatMin, kFlatADC, kFlatFirst, kFlatLast);
      for(auto& l : flatSkipped) fprintf(fo, "%s\n", l.Data()); fclose(fo);
      printf("FLATSKIP: %zu events in the flat state flagged and left out (flat_state_events.txt)\n", flatSkipped.size()); } }
  std::vector<BEvent*> all; for(auto& e : E) if(e.k0 >= 0) all.push_back(&e);
  int nB = 0, nH = 0; for(auto* e : all) (e->build ? nB : nH)++;
  printf("events: %d build, %d held-out\n", nB, nH);

  // ---- step 2: initial primary template, aligned on the peak sample ----
  std::vector<double> Tjj(NB, 0);
  { std::vector<double> s(NB, 0), n(NB, 0);
    for(auto* e : all) if(e->build){ const double pk = e->y(SOURCE, e->k0);
      for(int k = 0; k < kSamples; k++){ const int b = Bin(10.0*(k - e->k0)); if(b < 0 || b >= NB) continue; s[b] += e->y(SOURCE, k)/pk; n[b] += 1; } }
    for(int b = 0; b < NB; b++) if(n[b] > 0) Tjj[b] = s[b]/n[b];
    FillGaps(Tjj, n); }

  // ---- steps 3-7 ----
  std::vector<double> Tlow[kPixels], Elow[kPixels], Chigh[kPixels], Ehigh[kPixels], Tall[kPixels], Eall[kPixels];
  std::vector<double> nPrim(NB, 0);
  // case 3 selection (your request, 2026-11-03: "for non-SIAB pixels make sure the signal amplitudes are large enough and not
  // contaminated by too much noise"), per quadrant pixel c: sigma_c = its median pedestal rms over the build events;
  // an event is used only if its EXPECTED crosstalk |k_c| A >= SNMIN sigma_c (k_c = peak of the unselected eq. 3
  // template), i.e. A >= Amin3_c, and if its pedestal rms in that event <= NOISEMAX sigma_c. The cut is on the primary's
  // amplitude, not on the receiver's measured signal, which would pick upward noise fluctuations.
  std::vector<double> Tunsel[kPixels], Amin3(kPixels, 0), sig3(kPixels, 0); std::vector<int> nUse3(kPixels, 0), nNoisy3(kPixels, 0), nSmall3(kPixels, 0);
  int nLow = 0, nHigh = 0, nBuildUsed = 0, primaryIterations = 0;
  double lastMaxDT = 0, lastRmsDt0 = 0;
  auto predict = [&](const BEvent& e, int c, double u)->double{
    if(c == SOURCE) return e.A*Interp(Tjj, u);
    if(cls[c] == kMate) return e.A < SPLIT ? e.A*Interp(Tlow[c], u) : Interp(Chigh[c], u);
    return e.A*Interp(Tall[c], u); };
  std::set<int> rejected, previous; int rejIteration = 0; bool lastPass = false;
  std::set<int> flagOnly;                                        // STEP7FLAG: flagged, not rejected
  for(rejIteration = 1; rejIteration <= 8; rejIteration++){
    // steps 3-4: fit and refine the primary template on the accepted build events
    for(int it = 1; it <= 15; it++){
      std::vector<double> t0old; for(auto* e : all){ FitPrimary(*e, SOURCE, Tjj); }
      std::vector<double> s(NB, 0); std::fill(nPrim.begin(), nPrim.end(), 0);
      for(auto* e : all) if(e->build && !rejected.count(e->num)) for(int k = 0; k < kSamples; k++){
        const int b = Bin(10.0*k - e->t0); if(b < 0 || b >= NB) continue; s[b] += e->y(SOURCE, k)/e->A; nPrim[b] += 1; }
      std::vector<double> Tn(NB, 0); for(int b = 0; b < NB; b++) if(nPrim[b] > 0) Tn[b] = s[b]/nPrim[b];
      FillGaps(Tn, nPrim);
      // renormalise the peak to 1 (parabola through the three highest bins). The peak is NOT moved back to u = 0 here:
      // doing that every round shifted every t0 by the same amount and the loop never settled (first full run,
      // 2026-11-03); it is done once, after convergence, below.
      double upk0, vpk; RobustPeak(Tn, upk0, vpk);
      std::vector<double> Tr(NB); for(int b = 0; b < NB; b++) Tr[b] = Tn[b]/vpk;
      double maxd = 0; for(int b = Bin(-200); b <= Bin(800); b++) maxd = std::max(maxd, fabs(Tr[b] - Tjj[b]));
      std::vector<double> t0b; for(auto* e : all) t0b.push_back(e->t0);
      Tjj = Tr;
      double sd = 0; int m = 0; for(auto* e : all){ const double t0 = e->t0; FitPrimary(*e, SOURCE, Tjj); sd += (e->t0 - t0)*(e->t0 - t0); m++; }
      lastMaxDT = maxd; lastRmsDt0 = sqrt(sd/std::max(1, m)); primaryIterations = it;
      if(maxd < 1e-3 && lastRmsDt0 < 0.05) break;
    }
    // once converged: move the template's peak to u = 0 and every t0 with it (T(u) -> T(u + upk), t0 -> t0 + upk leaves
    // every fit unchanged), so u = 0 is the peak of the primary signal (note section 2)
    { double upk, vpk; RobustPeak(Tjj, upk, vpk);
      std::vector<double> Ts(NB); for(int b = 0; b < NB; b++) Ts[b] = Interp(Tjj, Centre(b) + upk);
      double u2, pk; RobustPeak(Ts, u2, pk);
      for(int b = 0; b < NB; b++) Tjj[b] = Ts[b]/pk;
      for(auto* e : all) e->t0 += upk;
      printf("  primary template peak moved by %+.2f ns to u = 0\n", upk); }
    // steps 5-6: every receiver aligned on t0, templates per case
    Lin lowAcc[kPixels], allAcc[kPixels]; Con highAcc[kPixels];
    for(int c = 0; c < kPixels; c++){ lowAcc[c].init(); allAcc[c].init(); highAcc[c].init(); }
    nLow = nHigh = nBuildUsed = 0;
    for(auto* e : all){
      if(!e->build || rejected.count(e->num)) continue;
      nBuildUsed++; const bool low = e->A < SPLIT; (low ? nLow : nHigh)++;
      for(int c = 0; c < kPixels; c++){
        if(c == SOURCE || !e->ok[c]) continue;
        for(int k = 0; k < kSamples; k++){
          const int b = Bin(10.0*k - e->t0); if(b < 0 || b >= NB) continue;
          const double z = e->y(c, k);
          allAcc[c].add(b, e->A, z);
          if(low) lowAcc[c].add(b, e->A, z); else highAcc[c].add(b, z);
        }
      }
    }
    for(int c = 0; c < kPixels; c++){ if(c == SOURCE) continue; Solve(allAcc[c], Tall[c], Eall[c]); Solve(lowAcc[c], Tlow[c], Elow[c]); Solve(highAcc[c], Chigh[c], Ehigh[c]); }
    // case 3: rebuild each quadrant pixel's template from the events with a large enough expected signal and normal noise
    for(int c : quad){
      Tunsel[c] = Tall[c];
      std::vector<double> nz; for(auto* e : all) if(e->build && !rejected.count(e->num) && e->ok[c]) nz.push_back(e->rms[c]);
      std::sort(nz.begin(), nz.end()); sig3[c] = nz.empty() ? 0 : nz[nz.size()/2];
      const double kc = fabs(Peak(Tunsel[c], true).first);
      Amin3[c] = kc > 0 ? SNMIN*sig3[c]/kc : 1e9;
      Lin acc; acc.init(); nUse3[c] = nNoisy3[c] = nSmall3[c] = 0;
      for(auto* e : all){
        if(!e->build || rejected.count(e->num) || !e->ok[c]) continue;
        if(e->rms[c] > NOISEMAX*sig3[c]){ nNoisy3[c]++; continue; }
        if(e->A < Amin3[c]){ nSmall3[c]++; continue; }
        nUse3[c]++;
        for(int k = 0; k < kSamples; k++){ const int b = Bin(10.0*k - e->t0); if(b >= 0 && b < NB) acc.add(b, e->A, e->y(c, k)); }
      }
      Solve(acc, Tall[c], Eall[c]);                               // the case-3 template from here on
    }
    // step 7: extra pulses left after subtracting the prediction
    std::set<int> flagged;
    for(auto* e : all){
      if(!e->build) continue;
      e->why = ""; e->maxExcPE = 0; double worst = 0;
      std::vector<int> chk = mates; chk.insert(chk.end(), quad.begin(), quad.end()); chk.push_back(SOURCE);
      for(int c : chk){
        if(!e->ok[c]) continue;
        const double thr = std::max(REJSIGMA*std::max(1.0f, e->rms[c]), REJMINPE*kADCperPE);
        std::vector<double> r(kSamples, 0); std::vector<char> in(kSamples, 0);
        for(int k = 0; k < kSamples; k++){ const double u = 10.0*k - e->t0;
          if(u < kRejFirst || u > kRejLast || (u >= kRejSkipFirst && u <= kRejSkipLast)) continue;
          r[k] = fabs(e->y(c, k) - predict(*e, c, u)); in[k] = 1; }
        for(int k = 0; k + 2 < kSamples; k++){
          if(!in[k] || !in[k+1] || !in[k+2]) continue;
          const double exc = std::min(r[k], std::min(r[k+1], r[k+2]));     // excursion held for 3 consecutive samples
          e->maxExcPE = std::max(e->maxExcPE, exc/kADCperPE);
          if(exc > thr && exc > worst){ worst = exc; e->why = Form("P%d_at_%+.0fns_%.0fADC", c, 10.0*k - e->t0, exc); }
        }
      }
      if(!e->why.empty()) flagged.insert(e->num);
    }
    printf("iteration %d: primary template %d refits (max dT %.1e, rms dt0 %.3f ns); %d build events used (%d below, %d at or above %.0f ADC); %zu flagged with an extra pulse\n",
           rejIteration, primaryIterations, lastMaxDT, lastRmsDt0, nBuildUsed, nLow, nHigh, SPLIT, flagged.size());
    for(auto* e : all) if(e->build && flagged.count(e->num) && !rejected.count(e->num) && !e->rejIter) e->rejIter = rejIteration;
    // STEP7FLAG (Phase 4, 2026-11-04, your decision "don't reject, flag these events to be decided on after"; 0 = off):
    // the check runs once on templates from every build event; the events it would reject are only flagged
    if(STEP7FLAG){ flagOnly = flagged; break; }
    if(lastPass || flagged == rejected) break;
    if(flagged == previous){                                      // the set cycles (one borderline event in and out):
      for(int k : flagged) rejected.insert(k);                   // reject the union and do one last build
      printf("  rejected set cycles; using the union of the two (%zu events) for a last build\n", rejected.size());
      lastPass = true; continue;
    }
    previous = rejected; rejected = flagged;
  }
  for(auto* e : all) if(!rejected.count(e->num)){ e->rejIter = 0; if(e->build && !flagOnly.count(e->num)) e->why = ""; }
  if(STEP7FLAG){ FILE* fo = fopen(TString::Format("%s/step7_flagged.txt", outdir), "w");
    fprintf(fo, "# build events step 7 would reject (>= 3 consecutive samples beyond max(%.0f sigma, %.0f PE) after subtracting the prediction), FLAGGED ONLY, still in the templates (STEP7FLAG)\n", REJSIGMA, REJMINPE);
    fprintf(fo, "# image night file event %s largest_3sample_residual_PE where\n", "A_ADC");
    for(auto* e : all) if(flagOnly.count(e->num)) fprintf(fo, "%04d %s %s %ld %.1f %.2f %s\n", e->num, e->night.Data(), e->file.c_str(), e->ev, e->A, e->maxExcPE, e->why.c_str());
    fclose(fo); printf("STEP7FLAG: %zu build events flagged (step7_flagged.txt), none rejected\n", flagOnly.size()); }

  { std::vector<double> ex; for(auto* e : all) if(e->build) ex.push_back(e->maxExcPE); std::sort(ex.begin(), ex.end());
    if(!ex.empty()) printf("step 7: largest 3-sample residual per build event [PE]: median %.1f, 90%% %.1f, 99%% %.1f, max %.1f; threshold max(%.0f sigma, %.0f PE) rejects %zu\n",
                           ex[ex.size()/2], ex[ex.size()*90/100], ex[std::min(ex.size()-1, ex.size()*99/100)], ex.back(), REJSIGMA, REJMINPE, rejected.size()); }
  // ---- interpolation check (step 3): mean residual of the primary fit against u, chi2/ndf ----
  std::vector<double> resS(NB, 0), resN(NB, 0); std::vector<double> chis;
  for(auto* e : all) if(e->build && !rejected.count(e->num)){
    chis.push_back(e->chi2ndf);
    for(int k = e->k0 + kFitFirst; k <= e->k0 + kFitLast; k++){ const double u = 10.0*k - e->t0; const int b = Bin(u); resS[b] += (e->y(SOURCE, k) - e->A*Interp(Tjj, u))/e->A; resN[b] += 1; } }
  std::sort(chis.begin(), chis.end());
  double maxRes = 0; for(int b = 0; b < NB; b++) if(resN[b] >= 20) maxRes = std::max(maxRes, fabs(resS[b]/resN[b]));
  int emptyFit = 0; for(int b = Bin(10.0*kFitFirst); b <= Bin(10.0*kFitLast); b++) if(nPrim[b] < 20) emptyFit++;
  { std::map<int, std::vector<double>> byA; for(auto* e : all) if(e->build && !rejected.count(e->num)) byA[(int)(e->A/500)*500].push_back(e->chi2ndf);
    printf("primary fit chi2/ndf median by A:"); for(auto& kv : byA){ std::sort(kv.second.begin(), kv.second.end()); printf(" %d-%d:%.1f(n=%zu)", kv.first, kv.first+500, kv.second[kv.second.size()/2], kv.second.size()); } printf("\n"); }
  printf("primary fit: chi2/ndf median %.2f (16%%: %.2f, 84%%: %.2f); largest mean residual in the fit window %.4f of A; grid bins in the fit window with < 20 entries: %d\n",
         chis[chis.size()/2], chis[chis.size()*16/100], chis[chis.size()*84/100], maxRes, emptyFit);

  // ---- proportionality and shapes ----
  struct Prop { double kLow = 0, kLowE = 0, uLow = 0, cHigh = 0, cHighE = 0, uHigh = 0, kAll = 0, kAllE = 0, uAll = 0, minAll = 0, uMinAll = 0, noise = 0, predErr = 0, kUnsel = 0;
                int nOk = 0; bool calibrated = true; std::string flag; };
  std::vector<Prop> P(kPixels);
  double Abuildmax = 0; for(auto* e : all) if(e->build && !rejected.count(e->num)) Abuildmax = std::max(Abuildmax, e->A);
  for(int c = 0; c < kPixels; c++){
    if(c == SOURCE) continue;
    const bool resp = cls[c] == kMate || cls[c] == kQuad;          // responding pixels: their main (positive) lobe
    auto pl = Peak(Tlow[c], resp), ph = Peak(Chigh[c], resp), pa = Peak(Tall[c], resp);
    P[c].kLow = pl.first; P[c].uLow = pl.second; P[c].kLowE = Elow[c][Bin(pl.second)];
    P[c].cHigh = ph.first; P[c].uHigh = ph.second; P[c].cHighE = Ehigh[c][Bin(ph.second)];
    P[c].kAll = pa.first; P[c].uAll = pa.second; P[c].kAllE = Eall[c][Bin(pa.second)];
    if(cls[c] == kQuad){ auto pu = Peak(Tunsel[c], true); P[c].kUnsel = pu.first; }
    double mn = 0; for(int b = Bin(kPeakSearchFirst); b <= Bin(kPeakSearchLast); b++) if(Tall[c][b] < mn){ mn = Tall[c][b]; P[c].uMinAll = Centre(b); } P[c].minAll = mn;
    for(auto* e : all) if(e->build && !rejected.count(e->num) && e->ok[c]) P[c].nOk++;
    // adequate calibration (note: a pair without it is marked, not set to zero). The template's own error, as a
    // PREDICTION error in ADC at the largest amplitude where it is used (case 1: x SPLIT; case 2: ADC already; case 3 and
    // the rest: x the largest build A), largest over -50..+300 ns, must be at most half the channel's noise (median
    // pedestal rms over the build events): it then adds at most 12% to the noise in quadrature. And the channel must be
    // readable in >= 95% of the build events. (First version, 2026-11-03: 0.002 per unit A for every case.)
    { std::vector<double> nz; for(auto* e : all) if(e->build && !rejected.count(e->num) && e->ok[c]) nz.push_back(e->rms[c]);
      std::sort(nz.begin(), nz.end()); P[c].noise = nz.empty() ? 0 : nz[nz.size()/2];
      double eLow = 0, eHigh = 0, eAll = 0;
      for(int b = Bin(kPeakSearchFirst); b <= Bin(kPeakSearchLast); b++){ eLow = std::max(eLow, Elow[c][b]*SPLIT); eHigh = std::max(eHigh, Ehigh[c][b]); eAll = std::max(eAll, Eall[c][b]*Abuildmax); }
      P[c].predErr = cls[c] == kMate ? std::max(eLow, eHigh) : eAll;
      if(P[c].nOk < 0.95*nBuildUsed){ P[c].calibrated = false; P[c].flag = "unreadable in > 5% of events"; }
      else if(P[c].predErr > 0.5*P[c].noise){ P[c].calibrated = false;
        P[c].flag = cls[c] == kMate ? Form("prediction error %.1f ADC (case 1 %.1f, case 2 %.1f) > half the noise %.1f", P[c].predErr, eLow, eHigh, P[c].noise)
                                    : Form("prediction error %.1f ADC > half the noise %.1f", P[c].predErr, P[c].noise); } }
  }

  // ---- files ----
  TString md5 = "unavailable"; if(TMD5* m = TMD5::FileChecksum(indexfile)){ md5 = m->AsString(); delete m; }
  TString day = TDatime().AsSQLString();
  auto header = [&](FILE* o, const char* what){
    fprintf(o, "# %s\n", what);
    fprintf(o, "# Source pixel P%d. buildtemplates.C, %s, analysis note v2.1 section 3. Events: %s (md5 %s).\n", SOURCE, day.Data(), indexfile, md5.Data());
    fprintf(o, "# Polarity: y = pedestal - raw ADC (primary positive). Pedestal = mean of samples %d-%d per channel per event, subtracted first.\n", PEDFIRST, PEDLAST);
    fprintf(o, "# Time u = ns after the fitted peak of the primary signal (t0); grid %.1f ns, bin centres. Primary template peak = 1 at u = 0; A in ADC.\n", DU);
    if(HELDOUTEVERY > 0)
      fprintf(o, "# Build events: %d of %d (%s, of %zu nights in time order), %d below and %d at or above %.0f ADC; %zu rejected (extra pulse, step 7). Held-out: %d events, the other nights.\n",
              nBuildUsed, nB, splitText.Data(), nights.size(), nLow, nHigh, SPLIT, rejected.size(), nH);
    else
    fprintf(o, "# Build events: %d of %d (nights 1st, 3rd, ... of %zu in time order), %d below and %d at or above %.0f ADC; %zu rejected (extra pulse, step 7). Held-out: %d events, the other nights.\n",
            nBuildUsed, nB, nights.size(), nLow, nHigh, SPLIT, rejected.size(), nH);
    fprintf(o, "# Nights: build in nights_build.txt, held-out in nights_heldout.txt (same folder).\n");
  };
  { FILE* o = fopen(TString::Format("%s/primary_template.txt", outdir), "w"); header(o, "Primary template T_jj (steps 2-4)");
    fprintf(o, "# u_ns  T_jj  entries\n"); for(int b = 0; b < NB; b++) fprintf(o, "%.2f %.6f %.0f\n", Centre(b), Tjj[b], nPrim[b]); fclose(o); }
  auto writeSet = [&](const char* fn, const char* what, const std::vector<int>& pix, std::vector<double>* T, std::vector<double>* Er, const char* unit){
    FILE* o = fopen(TString::Format("%s/%s", outdir, fn), "w"); header(o, what);
    fprintf(o, "# unit: %s. Columns: u_ns, then per pixel its template and error\n# u_ns", unit);
    for(int p : pix) fprintf(o, " P%d err_P%d", p, p); fprintf(o, "\n");
    for(int b = 0; b < NB; b++){ fprintf(o, "%.2f", Centre(b)); for(int p : pix) fprintf(o, " %.6g %.3g", T[p][b], Er[p][b]); fprintf(o, "\n"); }
    fclose(o); };
  std::vector<int> receivers; for(int c = 0; c < kPixels; c++) if(c != SOURCE) receivers.push_back(c);
  writeSet("templates_mates_low_linear.txt", Form("Case 1: SIAB mates, primary A < %.0f ADC, linear z = A T_low(u), eq. 3", SPLIT), mates, Tlow, Elow, "per ADC of primary amplitude");
  writeSet("templates_mates_high_constant.txt", Form("Case 2: SIAB mates, primary A >= %.0f ADC, constant z = C(u) (mean of z)", SPLIT), mates, Chigh, Ehigh, "ADC");
  writeSet("templates_quadrant_linear.txt", "Case 3: other pixels of the source's quadrant, linear z = A T(u) over all A, eq. 3", quad, Tall, Eall, "per ADC of primary amplitude");
  writeSet("templates_all_linear.txt", "Every receiver, linear eq. 3 over all A (for inspection; mates use cases 1 and 2)", receivers, Tall, Eall, "per ADC of primary amplitude");
  { FILE* o = fopen(TString::Format("%s/proportionality.txt", outdir), "w"); header(o, "Proportionality = template peak (largest |T| in -50..+300 ns) and its time; shape = template / peak");
    fprintf(o, "# calibrated: template prediction error (ADC, at the largest A where the template is used; mates: worse of cases 1 and 2) <= half the channel's noise, and readable in >= 95%% of build events\n");
    fprintf(o, "# case 3 (quadrant pixels): peak_all is from the SELECTED events (expected crosstalk >= %.0f x the pixel's noise, i.e. A >= case3_Amin; event noise <= %.1f x the median); peak_unselected from all events\n", SNMIN, NOISEMAX);
    fprintf(o, "# pixel SIAB camera_x camera_y class case  peak_low_perA err u_low_ns  peak_high_ADC err u_high_ns  peak_all_perA err u_all_ns  min_all_perA u_min_ns  low_x_%.0f_ADC  case3_Amin_ADC case3_events_used dropped_small dropped_noisy peak_unselected_perA  events_ok noise_ADC prediction_error_ADC calibrated\n", SPLIT);
    const char* cn[4] = {"primary", "SIAB_mate", "quadrant", "other_quadrant"};
    for(int c = 0; c < kPixels; c++){ if(c == SOURCE) continue; int x, y; CameraBin(c, &x, &y);
      fprintf(o, "%d %d %d %d %s %s  %.5f %.5f %.1f  %.1f %.1f %.1f  %.5f %.5f %.1f  %.5f %.1f  %.1f  %.0f %d %d %d %.5f  %d %.1f %.1f %s\n", c, c/kPixelsPerSIAB, x, y, cn[cls[c]],
              cls[c] == kMate ? "1+2" : cls[c] == kQuad ? "3" : "inspect", P[c].kLow, P[c].kLowE, P[c].uLow, P[c].cHigh, P[c].cHighE, P[c].uHigh,
              P[c].kAll, P[c].kAllE, P[c].uAll, P[c].minAll, P[c].uMinAll, P[c].kLow*SPLIT,
              cls[c] == kQuad ? Amin3[c] : 0.0, cls[c] == kQuad ? nUse3[c] : 0, cls[c] == kQuad ? nSmall3[c] : 0, cls[c] == kQuad ? nNoisy3[c] : 0, cls[c] == kQuad ? P[c].kUnsel : 0.0,
              P[c].nOk, P[c].noise, P[c].predErr,
              P[c].calibrated ? "yes" : ("NO (" + P[c].flag + ")").c_str()); }
    fclose(o); }

  // ---- linearity check: crosstalk at the template's peak time against A, with the model ----
  auto zAt = [&](const BEvent& e, int c, double u)->double{ const double t = u + e.t0; const int k = (int)floor(t/10.0); const double f = t/10.0 - k;
    if(k < 0 || k+1 >= kSamples) return 0; return e.y(c, k)*(1-f) + e.y(c, k+1)*f; };
  for(auto* e : all) if(!e->build) FitPrimary(*e, SOURCE, Tjj);       // held-out: fitted with the final T_jj only
  { FILE* o = fopen(TString::Format("%s/events.txt", outdir), "w"); header(o, "Every event: sample, fitted A and t0, fit quality, step-7 result");
    fprintf(o, "# step 7: an extra pulse = 3 consecutive samples beyond max(%.0f x pedestal rms, %.0f PE) in u = %.0f..%.0f ns outside %.0f..%.0f ns, primary + 63 quadrant pixels\n",
            REJSIGMA, REJMINPE, kRejFirst, kRejLast, kRejSkipFirst, kRejSkipLast);
    fprintf(o, "# image night file event sample A_ADC A_PE t0_ns peak_sample chi2ndf largest_3sample_residual_PE rejected_in_iteration why\n");
    for(auto* e : all) fprintf(o, "%04d %s %s %ld %s %.1f %.2f %.2f %d %.2f %.2f %d %s\n", e->num, e->night.Data(), e->file.c_str(), e->ev, e->build ? "build" : "heldout",
                               e->A, e->A/kADCperPE, e->t0, e->k0, e->chi2ndf, e->maxExcPE, e->rejIter, e->why.empty() ? "-" : e->why.c_str());
    fclose(o); }

  // =============================== pages ===============================
  const int nPal = TColor::GetNumberOfColors(); gStyle->SetPalette(kBird);
  // 1. primary template and the interpolation check
  { TCanvas c("c1", "", 1700, 1150); c.Divide(2, 2, 0.004, 0.004);
    c.cd(1); gPad->SetMargin(0.11, 0.03, 0.11, 0.08);
    Frame("p1", kShowFirst, kShowLast, -0.3, 1.1, "u = time after the primary's fitted peak [ns]", "T_{jj}(u)");
    GridGraph(Tjj, 1, kBlack, 2)->Draw("L"); HLine(kShowFirst, kShowLast, 0); VLine(0, -0.3, 1.1, kRed+1);
    Text(0.12, 0.94, Form("P%d primary template on a %.1f ns grid, %d build events, %d refits in the last iteration", SOURCE, DU, nBuildUsed, primaryIterations), 0.035);
    c.cd(2); gPad->SetMargin(0.11, 0.03, 0.11, 0.08);
    Frame("p2", 10.0*kFitFirst - 10, 10.0*kFitLast + 10, -0.03, 0.03, "u [ns] (fit window)", "mean (y - A T_{jj}) / A");
    { std::vector<double> x, y; for(int b = Bin(10.0*kFitFirst - 10); b <= Bin(10.0*kFitLast + 10); b++) if(resN[b] >= 20){ x.push_back(Centre(b)); y.push_back(resS[b]/resN[b]); }
      TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetMarkerStyle(20); g->SetMarkerSize(0.7); g->SetBit(kCanDelete); g->Draw("P"); }
    HLine(10.0*kFitFirst - 10, 10.0*kFitLast + 10, 0);
    Text(0.12, 0.94, Form("Interpolation check: largest mean residual %.4f of A (bins with >= 20 entries)", maxRes), 0.035);
    c.cd(3); gPad->SetMargin(0.11, 0.03, 0.11, 0.08);
    TH1F* hc = new TH1F("hc", "", 60, 0, 6); hc->SetBit(kCanDelete); for(double v : chis) hc->Fill(std::min(v, 5.99));
    hc->GetXaxis()->SetTitle("primary fit #chi^{2}/ndf (#sigma = pedestal rms)"); hc->GetYaxis()->SetTitle("build events"); hc->Draw();
    Text(0.40, 0.85, Form("median %.2f, 16-84%%: %.2f-%.2f", chis[chis.size()/2], chis[chis.size()*16/100], chis[chis.size()*84/100]), 0.04);
    c.cd(4); gPad->SetMargin(0.11, 0.03, 0.11, 0.08);
    TH1F* hp = new TH1F("hp", "", 40, 0, 10); hp->SetBit(kCanDelete); for(auto* e : all) if(e->build) hp->Fill(fmod(e->t0, 10.0) + (fmod(e->t0, 10.0) < 0 ? 10 : 0));
    hp->SetMinimum(0); hp->GetXaxis()->SetTitle("t0 modulo 10 ns (sub-sample phase)"); hp->GetYaxis()->SetTitle("build events"); hp->Draw();
    Text(0.15, 0.85, "sub-sample phases fill the 2.5 ns grid", 0.04);
    c.SaveAs(TString::Format("%s/primary_template.png", outdir)); }

  // 2. pulse shapes (unit peak) for the three cases, and 3. absolute templates
  auto shapePanel = [&](int pad, const std::vector<int>& pix, std::vector<double>* T, int which, const char* title, const char* ytitle, bool absolute, double ylo, double yhi){
    const TString ttl(title);
    gPad->cd(pad); gPad->SetMargin(0.12, 0.03, 0.11, 0.09);
    Frame(Form("f%d_%d_%d", pad, which, absolute), kShowFirst, kShowLast, ylo, yhi, "u = time after the primary's fitted peak [ns]", ytitle);
    HLine(kShowFirst, kShowLast, 0); VLine(0, ylo, yhi, kRed+1);
    std::vector<double> meanShape(NB, 0);
    for(size_t k = 0; k < pix.size(); k++){ const int p = pix[k];
      const double pk = which == 0 ? P[p].kLow : which == 1 ? P[p].cHigh : P[p].kAll;
      const double sc = absolute ? 1 : (pk != 0 ? pk : 1);
      for(int b = 0; b < NB; b++) meanShape[b] += T[p][b]/(pk != 0 ? pk : 1)/pix.size();
      GridGraph(T[p], sc, TColor::GetColorPalette(k*(nPal-1)/std::max<size_t>(1, pix.size()-1)), 1)->Draw("L"); }
    if(!absolute) GridGraph(meanShape, 1, kBlack, 3)->Draw("L");
    Text(0.13, 0.93, ttl.Data(), 0.036);
  };
  { TCanvas c("c2", "", 1800, 1250); c.Divide(2, 2, 0.004, 0.004);
    c.cd(); shapePanel(1, mates, Tlow, 0, Form("Case 1: 15 SIAB mates, A < %.0f ADC (%d events). Shape = T / its peak; black: mean", SPLIT, nLow), "template / its peak", false, -1.1, 1.15);
    c.cd(); shapePanel(2, mates, Chigh, 1, Form("Case 2: 15 SIAB mates, A #geq %.0f ADC (%d events), constant. Shape = C / its peak", SPLIT, nHigh), "template / its peak", false, -1.1, 1.15);
    c.cd(); shapePanel(3, quad, Tall, 2, Form("Case 3: %zu other quadrant pixels, all A (%d events). Shape = T / its peak", quad.size(), nBuildUsed), "template / its peak", false, -1.3, 1.15);
    // 4: the three mean shapes together
    c.cd(4); gPad->SetMargin(0.12, 0.03, 0.11, 0.09);
    Frame("f4s", kShowFirst, kShowLast, -1.3, 1.15, "u = time after the primary's fitted peak [ns]", "mean shape (unit peak)"); HLine(kShowFirst, kShowLast, 0); VLine(0, -1.3, 1.15, kRed+1);
    std::vector<double> m[3]; for(int w = 0; w < 3; w++) m[w].assign(NB, 0);
    for(int p : mates){ for(int b = 0; b < NB; b++){ m[0][b] += Tlow[p][b]/P[p].kLow/mates.size(); m[1][b] += Chigh[p][b]/P[p].cHigh/mates.size(); } }
    for(int p : quad) for(int b = 0; b < NB; b++) m[2][b] += Tall[p][b]/P[p].kAll/quad.size();
    TGraph* g0 = GridGraph(m[0], 1, kAzure+1, 3); g0->Draw("L"); TGraph* g1 = GridGraph(m[1], 1, kRed+1, 3, 2); g1->Draw("L"); TGraph* g2 = GridGraph(m[2], 1, kGreen+2, 3); g2->Draw("L");
    GridGraph(Tjj, 1, kGray+2, 1, 3)->Draw("L");
    TLegend* L = new TLegend(0.50, 0.14, 0.97, 0.36); L->SetBorderSize(0); L->SetFillStyle(0); L->SetTextSize(0.034); L->SetBit(kCanDelete);
    L->AddEntry(g0, Form("case 1: mates, A < %.0f ADC", SPLIT), "l"); L->AddEntry(g1, Form("case 2: mates, A #geq %.0f ADC", SPLIT), "l");
    L->AddEntry(g2, "case 3: other quadrant pixels", "l"); L->Draw();
    Text(0.13, 0.93, "Mean pulse shapes of the three cases (grey dotted: the primary T_{jj})", 0.036);
    c.SaveAs(TString::Format("%s/template_shapes.png", outdir)); }
  { TCanvas c("c3", "", 1800, 650); c.Divide(3, 1, 0.004, 0.004);
    auto range = [&](const std::vector<int>& pix, std::vector<double>* T){ double lo = 0, hi = 0; for(int p : pix) for(int b = Bin(kShowFirst); b <= Bin(kShowLast); b++){ lo = std::min(lo, T[p][b]); hi = std::max(hi, T[p][b]); } return std::make_pair(lo*1.1, hi*1.15); };
    auto r1 = range(mates, Tlow), r2 = range(mates, Chigh), r3 = range(quad, Tall);
    c.cd(); shapePanel(1, mates, Tlow, 0, "Case 1: T_low(u), per ADC of A", "T_low(u)  [per ADC of primary]", true, r1.first, r1.second);
    c.cd(); shapePanel(2, mates, Chigh, 1, "Case 2: C(u), in ADC (constant)", "C(u)  [ADC]", true, r2.first, r2.second);
    c.cd(); shapePanel(3, quad, Tall, 2, "Case 3: T(u), per ADC of A", "T(u)  [per ADC of primary]", true, r3.first, r3.second);
    c.SaveAs(TString::Format("%s/templates_absolute.png", outdir)); }

  // 4. proportionality per pixel
  { TCanvas c("c4", "", 1800, 1100); c.Divide(1, 3, 0.004, 0.004);
    auto row = [&](int pad, const std::vector<int>& pix, int which, const char* yt, const char* title){
      c.cd(pad); gPad->SetMargin(0.07, 0.02, 0.15, 0.12);
      std::vector<double> x, y, ex, ey; for(size_t k = 0; k < pix.size(); k++){ const int p = pix[k]; x.push_back(k); ex.push_back(0);
        y.push_back(which == 0 ? P[p].kLow : which == 1 ? P[p].cHigh : P[p].kAll); ey.push_back(which == 0 ? P[p].kLowE : which == 1 ? P[p].cHighE : P[p].kAllE); }
      double lo = 0, hi = 0; for(size_t k = 0; k < y.size(); k++){ lo = std::min(lo, y[k] - ey[k]); hi = std::max(hi, y[k] + ey[k]); }
      TH1F* f = new TH1F(Form("pr%d", pad), "", pix.size(), -0.5, pix.size() - 0.5); f->SetBit(kCanDelete); f->SetMinimum(lo*1.1); f->SetMaximum(hi*1.25);
      for(size_t k = 0; k < pix.size(); k++) f->GetXaxis()->SetBinLabel(k+1, Form("P%d", pix[k]));
      f->GetXaxis()->SetLabelSize(pix.size() > 20 ? 0.05 : 0.08); f->GetYaxis()->SetTitle(yt); f->GetYaxis()->SetTitleSize(0.07); f->GetYaxis()->SetLabelSize(0.06); f->GetYaxis()->SetTitleOffset(0.45);
      f->Draw("AXIS"); HLine(-0.5, pix.size() - 0.5, 0);
      TGraphErrors* g = new TGraphErrors(x.size(), x.data(), y.data(), ex.data(), ey.data()); g->SetMarkerStyle(20); g->SetBit(kCanDelete); g->Draw("P");
      double m = 0; for(double v : y) m += v/y.size(); double s = 0; for(double v : y) s += (v-m)*(v-m)/y.size();
      Text(0.08, 0.92, Form("%s   mean %.4g, spread (rms) %.2g", title, m, sqrt(s)), 0.075); };
    row(1, mates, 0, "per ADC of A", Form("Case 1, SIAB mates, A < %.0f ADC: peak of T_low (proportionality)", SPLIT));
    row(2, mates, 1, "ADC", Form("Case 2, SIAB mates, A #geq %.0f ADC: peak of the constant C (ADC)", SPLIT));
    row(3, quad, 2, "per ADC of A", "Case 3, other quadrant pixels: peak of T (proportionality)");
    c.SaveAs(TString::Format("%s/proportionality.png", outdir)); }

  // 5. linearity with the model: class-mean crosstalk at each pixel's template peak, build and held-out
  { TCanvas c("c5", "", 1800, 1250); c.Divide(2, 2, 0.004, 0.004);
    for(int cl = 0; cl < 2; cl++){
      const std::vector<int>& pix = cl == 0 ? mates : quad;
      std::vector<double> xb, yb, xh, yh, rh, ab;
      for(auto* e : all){
        if(e->build && rejected.count(e->num)) continue;
        double z = 0, mdl = 0; int n = 0;
        for(int p : pix){ if(!e->ok[p]) continue;
          const double u = cl == 0 ? P[p].uLow : P[p].uAll, sgn = (cl == 0 ? P[p].kLow : P[p].kAll) < 0 ? -1 : 1;
          z += sgn*zAt(*e, p, u);
          mdl += sgn*(cl == 0 ? (e->A < SPLIT ? e->A*Interp(Tlow[p], u) : Interp(Chigh[p], u)) : e->A*Interp(Tall[p], u)); n++; }
        if(!n) continue; z /= n; mdl /= n;
        if(e->build){ xb.push_back(e->A); yb.push_back(z); } else { xh.push_back(e->A); yh.push_back(z); rh.push_back(z - mdl); }
      }
      c.cd(1 + cl); gPad->SetMargin(0.12, 0.03, 0.11, 0.09);
      double hi = 0, lo = 0; for(double v : yb){ hi = std::max(hi, v); lo = std::min(lo, v); } for(double v : yh){ hi = std::max(hi, v); lo = std::min(lo, v); }
      Frame(Form("l%d", cl), 0, 4000, lo*1.1, hi*1.15, "primary amplitude A [ADC] (fitted)", cl == 0 ? "mean of the 15 mates at their T_low peak [ADC]" : "mean of the 48 at their T peak [ADC]");
      TGraph* gb = new TGraph(xb.size(), xb.data(), yb.data()); gb->SetMarkerStyle(20); gb->SetMarkerSize(0.45); gb->SetMarkerColor(kGray+1); gb->SetBit(kCanDelete); gb->Draw("P");
      TGraph* gh = new TGraph(xh.size(), xh.data(), yh.data()); gh->SetMarkerStyle(24); gh->SetMarkerSize(0.45); gh->SetMarkerColor(kOrange+7); gh->SetBit(kCanDelete); gh->Draw("P");
      // model curve (class mean)
      std::vector<double> mx, my; for(int a = 0; a <= 4000; a += 20){ double s = 0; int n = 0;
        for(int p : pix){ const double u = cl == 0 ? P[p].uLow : P[p].uAll, sgn = (cl == 0 ? P[p].kLow : P[p].kAll) < 0 ? -1 : 1;
          s += sgn*(cl == 0 ? (a < SPLIT ? a*Interp(Tlow[p], u) : Interp(Chigh[p], u)) : a*Interp(Tall[p], u)); n++; }
        mx.push_back(a); my.push_back(s/n); }
      TGraph* gm = new TGraph(mx.size(), mx.data(), my.data()); gm->SetLineColor(kBlue+1); gm->SetLineWidth(3); gm->SetBit(kCanDelete); gm->Draw("L");
      if(cl == 0) VLine(SPLIT, lo*1.1, hi*1.15, kRed+1);
      TLegend* L = new TLegend(0.13, 0.70, 0.62, 0.88); L->SetBorderSize(0); L->SetFillStyle(0); L->SetTextSize(0.036); L->SetBit(kCanDelete);
      L->AddEntry(gb, Form("build events (%zu)", xb.size()), "p"); L->AddEntry(gh, Form("held-out events (%zu)", xh.size()), "p");
      L->AddEntry(gm, cl == 0 ? Form("model: A T_{low} below %.0f, C above", SPLIT) : "model: A T (linear)", "l"); L->Draw();
      Text(0.13, 0.93, cl == 0 ? "Cases 1 + 2: SIAB mates" : "Case 3: other quadrant pixels", 0.04);
      // residuals of the held-out events against A
      c.cd(3 + cl); gPad->SetMargin(0.12, 0.03, 0.11, 0.09);
      TProfile* pr = new TProfile(Form("res%d", cl), "", 15, 250, 4000); pr->SetBit(kCanDelete); for(size_t i = 0; i < xh.size(); i++) pr->Fill(xh[i], rh[i]);
      double rlo = -50, rhi = 50; for(double v : rh){ rlo = std::min(rlo, v); rhi = std::max(rhi, v); } rlo = std::max(rlo, -300.0); rhi = std::min(rhi, 300.0);
      Frame(Form("r%d", cl), 0, 4000, rlo*1.1, rhi*1.1, "primary amplitude A [ADC] (fitted)", "held-out: data - model [ADC]");
      TGraph* gr = new TGraph(xh.size(), xh.data(), rh.data()); gr->SetMarkerStyle(24); gr->SetMarkerSize(0.45); gr->SetMarkerColor(kOrange+7); gr->SetBit(kCanDelete); gr->Draw("P");
      pr->SetMarkerStyle(21); pr->SetMarkerColor(kBlack); pr->SetLineColor(kBlack); pr->Draw("E1 SAME"); HLine(0, 4000, 0, kBlue+1, 1);
      if(cl == 0) VLine(SPLIT, rlo*1.1, rhi*1.1, kRed+1);
      Text(0.13, 0.93, "Held-out residual against A (note section 5: should be flat at 0); black: mean per 250 ADC", 0.036);
      printf("%s, held-out residual (data - model) mean per A bin [ADC]:", cl == 0 ? "mates" : "quadrant");
      for(int b = 1; b <= pr->GetNbinsX(); b++) if(pr->GetBinEntries(b) >= 5) printf(" %.0f:%+.0f", pr->GetBinCenter(b), pr->GetBinContent(b)); printf("\n");
    }
    c.SaveAs(TString::Format("%s/linearity_model.png", outdir)); }

  // ---- summary on stdout ----
  auto stat = [&](const std::vector<int>& pix, int which){ double m = 0, s = 0, um = 0; for(int p : pix){ const double v = which == 0 ? P[p].kLow : which == 1 ? P[p].cHigh : P[p].kAll; m += v; s += v*v; um += which == 0 ? P[p].uLow : which == 1 ? P[p].uHigh : P[p].uAll; }
    m /= pix.size(); return std::make_tuple(m, sqrt(std::max(0.0, s/pix.size() - m*m)), um/pix.size()); };
  auto s1 = stat(mates, 0), s2 = stat(mates, 1), s3 = stat(quad, 2);
  printf("case 1 (mates, A < %.0f): peak of T_low %.4f per ADC of A (rms over pixels %.4f), at %+.1f ns on average\n", SPLIT, std::get<0>(s1), std::get<1>(s1), std::get<2>(s1));
  printf("case 2 (mates, A >= %.0f): peak of C %.1f ADC (rms %.1f), at %+.1f ns; case 1 x %.0f ADC = %.1f ADC\n", SPLIT, std::get<0>(s2), std::get<1>(s2), std::get<2>(s2), SPLIT, std::get<0>(s1)*SPLIT);
  printf("case 3 (quadrant): peak of T %.4f per ADC of A (rms %.4f), at %+.1f ns\n", std::get<0>(s3), std::get<1>(s3), std::get<2>(s3));
  { std::vector<double> am, nu, ku, ks; int sm = 0, nzy = 0;
    for(int c : quad){ am.push_back(Amin3[c]); nu.push_back(nUse3[c]); ku.push_back(fabs(P[c].kUnsel)); ks.push_back(fabs(P[c].kAll)); sm += nSmall3[c]; nzy += nNoisy3[c]; }
    std::sort(am.begin(), am.end()); std::sort(nu.begin(), nu.end());
    double mu = 0, msel = 0; for(size_t i = 0; i < ku.size(); i++){ mu += ku[i]/ku.size(); msel += ks[i]/ks.size(); }
    printf("case 3 selection (expected crosstalk >= %.0f sigma, event noise <= %.1f x median): A_min %.0f-%.0f ADC (median %.0f); events used per pixel %.0f-%.0f (median %.0f) of %d; "
           "dropped for small expected signal %d, for noise %d (all 48 together); mean |peak| %.4f selected vs %.4f all events\n",
           SNMIN, NOISEMAX, am.front(), am.back(), am[am.size()/2], nu.front(), nu.back(), nu[nu.size()/2], nBuildUsed, sm, nzy, msel, mu); }
  int nUncal = 0; for(int c = 0; c < kPixels; c++) if(c != SOURCE && !P[c].calibrated) nUncal++;
  printf("pairs not adequately calibrated: %d of 255 (proportionality.txt)\n", nUncal);
  printf("wrote %s/: primary_template, templates_* (4 files), proportionality, events (.txt) and 5 pages (.png)\n", outdir);
}
