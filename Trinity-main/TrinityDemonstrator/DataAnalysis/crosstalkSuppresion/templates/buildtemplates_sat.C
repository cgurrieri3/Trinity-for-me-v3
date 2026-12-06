// =====================================================================================
//  buildtemplates_sat.C  (crosstalkremoval, new 2026-11-04)
//
//  Template library for a SATURATED source pixel, one set per floor run ("rail case"), like the 3 unsaturated cases of
//  buildtemplates.C. Your request 2026-11-04: "lets make template for each rail case for the saturated pixels like for the
//  3 cases in unsaturated". Kept SEPARATE from the unsaturated work (outputs in response<j>sat/); helpers copied from
//  buildtemplates.C (md5 in SOURCE.md), nothing in it changed.
//
//  Why per floor run: the clipped amplitude A is ~3745 ADC for every saturated event, so it cannot scale a template; the
//  crosstalk grows with the number of samples the source spends at the ADC floor (floorrun_sat.sh: mates z/A 0.107, 0.116,
//  0.129, 0.144 for 1-4 floor samples; the _byfloorrun correlation plots: P156 18, 21, 26, 27 PE). So each floor run n gets
//  its own CONSTANT template, the model of unsaturated case 2:
//    mates     the 15 SIAB mates:              z = C_n(u)   (least squares: the mean of z over the build events of run n)
//    quadrant  the 48 other quadrant pixels:   z = C_n(u)   (event used only if the pixel's noise in it <= NOISEMAX x its
//              median, as case 3; the S/N part of case 3 cannot select by A here, so a pixel whose |peak C_n| < SNMIN x
//              noise is only marked in proportionality.txt)
//    every other channel, the source included (its own mean trace per run), the same way, for inspection.
//
//  Steps:
//    0  events: BUILD = buildindex (default images<j>sat_all/index_build90.txt, every 10th night held out, your request
//       2026-11-03), HELD-OUT = heldindex (index_heldout10.txt). Held-out events never enter a template.
//       Pedestal of every channel = mean of samples PEDFIRST..PEDLAST (150-219, as everything else; the 0-100 question is
//       still open); y_i(t) = pedestal_i - raw_i(t), so the primary is positive.
//    1  floor run n = source samples at raw <= 1 ADC in 200-299 (as the scan and pixeloverlays.C COLOURBY 1).
//       Time origin (the clipped primary cannot be fitted for t0): t_half = where the source's rising edge crosses half
//       its clipped amplitude (A_clip = pedestal - lowest raw sample), linear interpolation between the two samples around
//       it. u = time after t_half. Sub-sample, so the events' phases fill the 2.5 ns grid; computable on any event.
//    2  every channel aligned on t_half: z_ie(u) = y_ie(u + t_half), binned on the 2.5 ns grid; per run and channel the
//       mean C_n(u) and its error rms / sqrt(n). Bins with no entry are interpolated from their neighbours (FillGaps).
//    3  extra pulses (buildtemplates.C step 7): a build event is rejected when a channel (source + 63 quadrant receivers)
//       has >= 3 consecutive samples beyond max(REJSIGMA x its pedestal rms, REJMINPE PE) from the prediction, in
//       u = -300..+1000 ns outside -50..+150 ns. The prediction is the event's run template built WITHOUT that event
//       (leave-one-out: floor run 4 has 3 events, so an event's own share of the mean would hide its own pulse).
//       Templates rebuilt, repeated until the rejected set no longer changes.
//  Proportionality: each template's peak = largest POSITIVE C in u = -50..+300 ns for mates and quadrant pixels (their main
//  lobe, as buildtemplates.C), largest |C| for the rest; calibrated = prediction error (template error, largest in
//  -50..+300 ns) <= half the channel's noise and readable in >= 95% of the run's build events.
//  Held-out check: each event's mates (quadrant) mean of its samples within +-20 ns of each pixel's template peak, against
//  floor run, with the template at the same samples (residual = data - model);
//  and the rms of data and of data - model in u = -50..+700 ns (applytemplates.C's window), per event, in PE. Build events
//  use their leave-one-out template there too.
//  Early mate light (open question: P158 light in ~15-20% of events): per run, each mate's events above 35 PE at the
//  source's first or second floor sample, and that mate's template peak without them. Printed and in early_light.txt;
//  the templates themselves include those events (no cut until you decide).
//
//  Output <outdir>/ (default response<j>sat/): nights_build.txt, nights_heldout.txt, templates_run<n>_{mates,quadrant,all}
//  _constant.txt, proportionality.txt, events.txt, early_light.txt; pages source_by_floorrun.png, template_shapes.png (class
//  means per run), template_shapes_pixels.png (every pixel / its peak + black mean, as the unsaturated template_shapes.png),
//  templates_absolute.png, proportionality.png, heldout_model.png, rms_before_after.png.
//  Usage (rootandexact.sif): ./run_buildtemplates_sat.sh <pixel> [build index] [held-out index] [output folder]
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IEvent.h"
#include "../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include "rawpath.h"
#include "floorruncolours.h"
#include <TFile.h>
#include <TTree.h>
#include <TCanvas.h>
#include <TPad.h>
#include <TGraph.h>
#include <TGraphErrors.h>
#include <TH1F.h>
#include <TLine.h>
#include <TLatex.h>
#include <TLegend.h>
#include <TStyle.h>
#include <TColor.h>
#include <TSystem.h>
#include <TString.h>
#include <TMD5.h>
#include <TDatime.h>
#include <TRandom3.h>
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
  const double DU = 2.5, UMIN = -2500, UMAX = 2800;                 // template grid, ns (as buildtemplates.C)
  const int    NB = (int)((UMAX - UMIN)/DU);
  const double kPeakSearchFirst = -50, kPeakSearchLast = 300;      // ns: where a template's peak is taken
  const double kRejFirst = -300, kRejLast = 1000, kRejSkipFirst = -50, kRejSkipLast = 150;   // ns, extra-pulse check
  const double kShowFirst = -150, kShowLast = 800;                 // ns, plots
  const double kRmsFirst = -50, kRmsLast = 700;                    // ns, rms before / after (applytemplates.C)
  const int    kFloorFirst = 200, kFloorLast = 299, kFloorADC = 1; // floor run: raw <= 1 ADC in samples 200-299
  const int    kEdgeSearch = 8;                                    // samples before the first floor sample searched for t_half
  const double kEarlyLightPE = 35;                                 // early mate light diagnostic
  enum Cls { kPrimary = 0, kMate = 1, kQuad = 2, kOther = 3 };

  inline int    Bin(double u){ return (int)floor((u - UMIN)/DU); }
  inline double Centre(int b){ return UMIN + (b + 0.5)*DU; }
  inline double Interp(const std::vector<double>& T, double u){
    const double x = (u - UMIN)/DU - 0.5; int b = (int)floor(x); const double f = x - b;
    if(b < 0) return T[0]; if(b >= NB - 1) return T[NB-1];
    return T[b]*(1-f) + T[b+1]*f;
  }
  // fill grid bins whose mask is 0 by linear interpolation between filled neighbours (buildtemplates.C)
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

  struct SatEvent {
    int num = 0; TString night; std::string file; long ev = 0; bool build = false;
    int kf = -1, nFloor = 0; double Aclip = 0, thalf = 0;
    std::vector<short> raw; std::vector<float> ped, rms; std::vector<char> ok;
    int rejIter = 0; std::string why, skip; double maxExcPE = 0;
    double earlyPE = 0; int earlyPix = -1;
    double rmsMB = 0, rmsMA = 0, rmsQB = 0, rmsQA = 0, noiseM = 0, noiseQ = 0;   // PE: mates / quadrant, before / after, noise
    double zMates = 0, mMates = 0, zQuad = 0, mQuad = 0;                          // ADC: class mean at template peaks, data / model
    inline double y(int c, int n) const { return ped[c] - raw[c*kSamples + n]; }
  };
  double Mean(const std::vector<Int_t>& tr, int a, int b){ double s = 0; for(int k = a; k <= b; k++) s += tr[k]; return s/(b-a+1); }

  struct Con { std::vector<double> sz, szz, n; void init(){ sz.assign(NB,0); szz.assign(NB,0); n.assign(NB,0); }
               void add(int b, double z){ sz[b] += z; szz[b] += z*z; n[b] += 1; } };
  // mean and its error per bin. Mean where >= 1 entry, error where >= 2; the rest interpolated. (buildtemplates.C's
  // Solve(Con) sets the mean only where n > 1 but fills gaps only where n == 0, so a bin with exactly one entry stays 0;
  // harmless with its ~30 entries per bin, not with floor run 4's 3 events.)
  void Solve(const Con& C, std::vector<double>& T, std::vector<double>& E){
    T.assign(NB, 0); E.assign(NB, 0); std::vector<double> m1(NB, 0), m2(NB, 0);
    for(int b = 0; b < NB; b++){
      if(C.n[b] >= 1){ T[b] = C.sz[b]/C.n[b]; m1[b] = 1; }
      if(C.n[b] >= 2){ E[b] = sqrt(std::max(0.0, C.szz[b]/C.n[b] - T[b]*T[b])/(C.n[b] - 1)); m2[b] = 1; }
    }
    FillGaps(T, m1); FillGaps(E, m2);
  }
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

  // index file rows (num file tree event channel baseline amplitude min_sample n_other (source_dir)) of one source pixel
  void ReadIndex(const char* fn, int SOURCE, bool build, std::vector<SatEvent>& E){
    std::ifstream in(fn); std::string l;
    while(std::getline(in, l)){
      if(l.empty() || l[0] == '#') continue;
      std::istringstream is(l); SatEvent e; int ch, imin, nother; double b, amp; std::string tree, src;
      if(!(is >> e.num >> e.file >> tree >> e.ev >> ch >> b >> amp >> imin >> nother) || ch != SOURCE) continue;
      if(is >> src) e.night = rawpath::nightOf(src.c_str());
      e.build = build; E.push_back(e);
    }
  }
}

void buildtemplates_sat(int SOURCE = 157, const char* buildindex = "images157sat_all/index_build90.txt",
                        const char* heldindex = "images157sat_all/index_heldout10.txt", const char* outdir = "response157sat",
                        int PEDFIRST = 150, int PEDLAST = 219, double REJSIGMA = 6, double REJMINPE = 10,
                        double SNMIN = 3, double NOISEMAX = 1.5, const char* archive = rawpath::kArchive,
                        int MAXRUN = 0, int LOWSTAT = 0, int FLATSKIP = 0, int STEP7FLAG = 0)
{
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0);
  gSystem->mkdir(outdir, kTRUE);
  // ---- receivers by class (buildtemplates.C) ----
  int sx, sy; CameraBin(SOURCE, &sx, &sy);
  std::vector<int> cls(kPixels, kOther); std::vector<int> mates, quad;
  for(int p = 0; p < kPixels; p++){
    int x, y; CameraBin(p, &x, &y);
    if(p == SOURCE) cls[p] = kPrimary;
    else if(p/kPixelsPerSIAB == SOURCE/kPixelsPerSIAB){ cls[p] = kMate; mates.push_back(p); }
    else if(x/8 == sx/8 && y/8 == sy/8){ cls[p] = kQuad; quad.push_back(p); }
  }
  printf("source P%d (SIAB %d), SATURATED: %zu SIAB mates, %zu other quadrant pixels; one constant template per floor run\n", SOURCE, SOURCE/kPixelsPerSIAB, mates.size(), quad.size());

  // ---- step 0: events ----
  std::vector<SatEvent> E; ReadIndex(buildindex, SOURCE, true, E); ReadIndex(heldindex, SOURCE, false, E);
  { std::map<TString,int> nb, nh; for(auto& e : E) (e.build ? nb : nh)[e.night]++;
    for(int w = 0; w < 2; w++){ auto& m = w == 0 ? nb : nh; int ne = 0; for(auto& kv : m) ne += kv.second;
      FILE* o = fopen(TString::Format("%s/%s", outdir, w == 0 ? "nights_build.txt" : "nights_heldout.txt"), "w");
      fprintf(o, "# P%d SATURATED %s: %zu nights, %d events, from %s\n# night  events\n", SOURCE,
              w == 0 ? "nights USED TO BUILD the templates" : "nights HELD OUT for validation (never used in a template)", m.size(), ne, w == 0 ? buildindex : heldindex);
      for(auto& kv : m) fprintf(o, "%s %d\n", kv.first.Data(), kv.second); fclose(o); }
    printf("%zu events: build %zu nights, held-out %zu nights\n", E.size(), nb.size(), nh.size()); }

  // ---- step 1: read every event once (grouped by file), floor run and t_half ----
  int missing = 0, noFloor = 0, noEdge = 0;
  // FLATSKIP (Phase 4, 2026-11-04, your decision "flag flat events and do not include them at all"; 0 = off): an event in the
  // "20 flat channels" state (>= kFlatMin of the 20 with rms < kFlatADC in samples kFlatFirst..kFlatLast; they are flat from
  // sample 1 on, sample 0 sits ~40 ADC off) gets skip "flat_state" in events.txt, a line in flat_state_events.txt, and enters
  // nothing; applytemplates_sat.C leaves such held-out rows out.
  const int kFlatChannels[20] = {6, 9, 38, 41, 65, 78, 84, 97, 110, 116, 134, 137, 166, 169, 193, 206, 212, 225, 238, 244};
  const int kFlatFirst = 150, kFlatLast = 219, kFlatMin = 15; const double kFlatADC = 3.0; int nFlatState = 0;
  { std::vector<int> order(E.size()); std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](int a, int b){ return E[a].file != E[b].file ? E[a].file < E[b].file : E[a].ev < E[b].ev; });
    std::string openFile; TFile* f = nullptr; TTree* t = nullptr; IEvent* ev = nullptr;
    for(int k : order){
      SatEvent& e = E[k];
      if(e.file != openFile){
        if(ev){ delete ev; ev = nullptr; } if(f){ f->Close(); delete f; f = nullptr; } t = nullptr; openFile = "";
        f = TFile::Open(rawpath::resolve(e.file.c_str(), e.night, archive)); if(!f || f->IsZombie()){ f = nullptr; missing++; e.skip = "unreadable"; continue; }
        t = (TTree*)f->Get("Test"); if(!t){ f->Close(); delete f; f = nullptr; missing++; e.skip = "unreadable"; continue; }
        ev = new IEvent(); t->SetBranchAddress("Events", &ev); openFile = e.file;
      }
      if(!t){ e.skip = "unreadable"; continue; }
      t->GetEntry(e.ev);
      e.raw.assign(kPixels*kSamples, 0); e.ped.assign(kPixels, 0); e.rms.assign(kPixels, 0); e.ok.assign(kPixels, 0);
      for(int c = 0; c < kPixels; c++){
        std::vector<Int_t> tr = ev->GetSignalValue(c); if((int)tr.size() < kSamples) continue;
        const double p = Mean(tr, PEDFIRST, PEDLAST); if(p < 3000 || p > 4100) continue;
        double s = 0; for(int n = PEDFIRST; n <= PEDLAST; n++) s += (tr[n]-p)*(tr[n]-p);
        e.ped[c] = p; e.rms[c] = sqrt(s/(PEDLAST-PEDFIRST+1)); e.ok[c] = 1;
        for(int n = 0; n < kSamples; n++) e.raw[c*kSamples+n] = tr[n];
      }
      if(!e.ok[SOURCE]){ missing++; e.skip = "source channel not working"; e.raw.clear(); continue; }
      if(FLATSKIP){ int nLow = 0;
        for(int c : kFlatChannels){ if(!e.ok[c]) continue; double m = 0, q = 0; for(int n = kFlatFirst; n <= kFlatLast; n++) m += e.raw[c*kSamples+n]; m /= (kFlatLast-kFlatFirst+1);
          for(int n = kFlatFirst; n <= kFlatLast; n++) q += (e.raw[c*kSamples+n]-m)*(e.raw[c*kSamples+n]-m); if(sqrt(q/(kFlatLast-kFlatFirst+1)) < kFlatADC) nLow++; }
        if(nLow >= kFlatMin){ nFlatState++; e.skip = "flat_state"; e.kf = -1; e.raw.clear(); continue; } }
      const short* rs = &e.raw[SOURCE*kSamples];
      for(int n = kFloorFirst; n <= kFloorLast; n++) if(rs[n] <= kFloorADC){ e.nFloor++; if(e.kf < 0) e.kf = n; }
      if(e.nFloor == 0){ noFloor++; e.skip = "no floor sample"; e.kf = -1; continue; }
      e.Aclip = e.ped[SOURCE] - *std::min_element(rs, rs + kSamples);
      const double L = 0.5*e.Aclip;
      int k0 = e.kf - 1; while(k0 > e.kf - kEdgeSearch && e.y(SOURCE, k0) >= L) k0--;
      if(e.y(SOURCE, k0) >= L){ noEdge++; e.skip = "no rising edge within 8 samples"; e.kf = -1; continue; }
      const double y0 = e.y(SOURCE, k0), y1 = e.y(SOURCE, k0 + 1);
      e.thalf = 10.0*(k0 + (L - y0)/(y1 - y0));
      // early mate light: largest mate signal at the first or second floor sample
      for(int c : mates) if(e.ok[c]) for(int n = e.kf; n <= e.kf + 1; n++){ const double v = e.y(c, n)/kADCperPE; if(v > e.earlyPE){ e.earlyPE = v; e.earlyPix = c; } }
    }
    if(ev) delete ev; if(f){ f->Close(); delete f; }
  }
  std::vector<SatEvent*> all; for(auto& e : E) if(e.kf >= 0) all.push_back(&e);
  // MAXRUN (Phase 4, 2026-11-04; 0 = off): only floor runs 1..MAXRUN become templates (your 4 saturated cases); events with a
  // longer floor run are counted and listed in floorrun_over_max.txt, and enter nothing.
  // SAT_RUN5TO4 (environment, 2026-11-23, user "always converting 5 down to 4", DECISIONS 113; default 0 = as library v1): such an event
  // is NOT left out but enters as floor run MAXRUN (the model uses the run-4 template for floor runs >= 5, AS_SATFALLBACK 2); still listed.
  int nOverMax = 0; const bool run5to4 = gSystem->Getenv("SAT_RUN5TO4") && atoi(gSystem->Getenv("SAT_RUN5TO4")) > 0;
  if(MAXRUN > 0){
    FILE* fo = fopen(TString::Format("%s/floorrun_over_max.txt", outdir), "w");
    fprintf(fo, "# P%d SATURATED: events with more than %d samples at the floor (MAXRUN): %s (buildtemplates_sat.C)\n# image night file event sample floor_run\n",
            SOURCE, MAXRUN, run5to4 ? "CONVERTED to floor run MAXRUN and templated with it (SAT_RUN5TO4)" : "counted, not templated");
    std::vector<SatEvent*> keep;
    for(auto* e : all){ if(e->nFloor > MAXRUN){ nOverMax++; fprintf(fo, "%04d %s %s %ld %s %d\n", e->num, e->night.Data(), e->file.c_str(), e->ev, e->build ? "build" : "heldout", e->nFloor);
                                              if(run5to4){ e->nFloor = MAXRUN; keep.push_back(e); } } else keep.push_back(e); }
    fclose(fo); all = keep;
    printf("MAXRUN %d: %d events with a longer floor run %s (floorrun_over_max.txt)\n", MAXRUN, nOverMax, run5to4 ? "converted to run MAXRUN (SAT_RUN5TO4)" : "left out");
  }
  std::map<int, int> nRunB, nRunH; for(auto* e : all) (e->build ? nRunB : nRunH)[e->nFloor]++;
  printf("read: %d not readable, %d without a floor sample, %d without a rising edge; usable %zu\n", missing, noFloor, noEdge, all.size());
  if(FLATSKIP){ FILE* fo = fopen(TString::Format("%s/flat_state_events.txt", outdir), "w");
    fprintf(fo, "# P%d SATURATED: events in the \"20 flat channels\" state (>= %d of P6 P9 P38 P41 P65 P78 P84 P97 P110 P116 P134 P137 P166 P169 P193 P206 P212 P225 P238 P244 with rms < %.0f ADC in samples %d-%d), FLAGGED and left out of everything (FLATSKIP)\n# image night file event sample\n", SOURCE, kFlatMin, kFlatADC, kFlatFirst, kFlatLast);
    for(auto& e : E) if(e.skip == "flat_state") fprintf(fo, "%04d %s %s %ld %s\n", e.num, e.night.Data(), e.file.c_str(), e.ev, e.build ? "build" : "heldout");
    fclose(fo); printf("FLATSKIP: %d events in the flat state flagged and left out (flat_state_events.txt)\n", nFlatState); }
  printf("floor runs (samples: build / held-out):"); { std::set<int> rs; for(auto& kv : nRunB) rs.insert(kv.first); for(auto& kv : nRunH) rs.insert(kv.first);
    for(int r : rs) printf("  %d: %d / %d", r, nRunB[r], nRunH[r]); } printf("\n");
  { std::map<int, std::vector<double>> d; for(auto* e : all) d[e->nFloor].push_back(10.0*e->kf - e->thalf);
    printf("first floor sample after t_half [ns], mean per run:"); for(auto& kv : d){ double m = 0; for(double v : kv.second) m += v/kv.second.size(); printf("  %d: %+.2f", kv.first, m); } printf("\n"); }

  // quadrant pixels: median pedestal rms over the build events (noise cut as case 3)
  std::vector<double> sigQ(kPixels, 0);
  for(int c : quad){ std::vector<double> nz; for(auto* e : all) if(e->build && e->ok[c]) nz.push_back(e->rms[c]); std::sort(nz.begin(), nz.end()); sigQ[c] = nz.empty() ? 0 : nz[nz.size()/2]; }
  auto enters = [&](const SatEvent& e, int c, const std::set<int>& rej){ return e.build && !rej.count(e.num) && e.ok[c] && !(cls[c] == kQuad && e.rms[c] > NOISEMAX*sigQ[c]); };

  // ---- steps 2-3: templates per floor run, extra-pulse rejection with leave-one-out predictions ----
  std::map<int, std::vector<Con>> acc;                                       // run -> channel -> sums
  std::map<int, std::vector<std::vector<double>>> C, Er;                     // run -> channel -> template, error
  std::set<int> rejected, previous; bool lastPass = false; int rejIteration = 0;
  std::set<int> flagOnly;                                        // STEP7FLAG: flagged, not rejected
  auto build = [&](){
    acc.clear(); C.clear(); Er.clear();
    for(auto* e : all){
      if(!e->build || rejected.count(e->num)) continue;
      auto& A = acc[e->nFloor]; if(A.empty()){ A.resize(kPixels); for(auto& x : A) x.init(); }
      for(int c = 0; c < kPixels; c++){ if(!enters(*e, c, rejected)) continue;
        for(int k = 0; k < kSamples; k++){ const int b = Bin(10.0*k - e->thalf); if(b >= 0 && b < NB) A[c].add(b, e->y(c, k)); } }
    }
    for(auto& kv : acc){ auto& T = C[kv.first]; auto& R = Er[kv.first]; T.resize(kPixels); R.resize(kPixels);
      for(int c = 0; c < kPixels; c++) Solve(kv.second[c], T[c], R[c]); }
  };
  // prediction grid for event e, channel c: its run's template, without e itself if e is in it
  auto predGrid = [&](const SatEvent& e, int c, std::vector<double>& g)->bool{
    auto it = acc.find(e.nFloor); if(it == acc.end()) return false;
    if(!enters(e, c, rejected)){ g = C[e.nFloor][c]; return true; }
    Con L = it->second[c];
    for(int k = 0; k < kSamples; k++){ const int b = Bin(10.0*k - e.thalf); if(b >= 0 && b < NB){ const double z = e.y(c, k); L.sz[b] -= z; L.szz[b] -= z*z; L.n[b] -= 1; } }
    std::vector<double> dummy; Solve(L, g, dummy);
    double ntot = 0; for(int b = Bin(kRejFirst); b <= Bin(kRejLast); b++) ntot += L.n[b];
    return ntot > 0;                                                            // false: e is the only event of its run
  };
  std::vector<int> chk = mates; chk.insert(chk.end(), quad.begin(), quad.end()); chk.push_back(SOURCE);
  for(rejIteration = 1; rejIteration <= 8; rejIteration++){
    build();
    std::set<int> flagged;
    for(auto* e : all){
      if(!e->build) continue;
      e->why = ""; e->maxExcPE = 0; double worst = 0;
      for(int c : chk){
        if(!e->ok[c]) continue;
        std::vector<double> g; if(!predGrid(*e, c, g)) continue;
        const double thr = std::max(REJSIGMA*std::max(1.0f, e->rms[c]), REJMINPE*kADCperPE);
        std::vector<double> r(kSamples, 0); std::vector<char> in(kSamples, 0);
        for(int k = 0; k < kSamples; k++){ const double u = 10.0*k - e->thalf;
          if(u < kRejFirst || u > kRejLast || (u >= kRejSkipFirst && u <= kRejSkipLast)) continue;
          r[k] = fabs(e->y(c, k) - Interp(g, u)); in[k] = 1; }
        for(int k = 0; k + 2 < kSamples; k++){
          if(!in[k] || !in[k+1] || !in[k+2]) continue;
          const double exc = std::min(r[k], std::min(r[k+1], r[k+2]));
          e->maxExcPE = std::max(e->maxExcPE, exc/kADCperPE);
          if(exc > thr && exc > worst){ worst = exc; e->why = Form("P%d_at_%+.0fns_%.0fADC", c, 10.0*k - e->thalf, exc); }
        }
      }
      if(!e->why.empty()) flagged.insert(e->num);
    }
    int nUsed = 0; for(auto* e : all) if(e->build && !rejected.count(e->num)) nUsed++;
    printf("iteration %d: %d build events in the templates; %zu flagged with an extra pulse\n", rejIteration, nUsed, flagged.size());
    for(auto* e : all) if(e->build && flagged.count(e->num) && !rejected.count(e->num) && !e->rejIter) e->rejIter = rejIteration;
    // STEP7FLAG (Phase 4, 2026-11-04, your decision "don't reject, flag these events to be decided on after"; 0 = off):
    // the check runs once on templates from every build event; the events it would reject are only flagged
    if(STEP7FLAG){ flagOnly = flagged; break; }
    if(lastPass || flagged == rejected) break;
    if(flagged == previous){ for(int k : flagged) rejected.insert(k); printf("  rejected set cycles; union (%zu) for a last build\n", rejected.size()); lastPass = true; continue; }
    previous = rejected; rejected = flagged;
  }
  for(auto* e : all) if(!rejected.count(e->num)){ e->rejIter = 0; if(e->build && !flagOnly.count(e->num)) e->why = ""; }
  if(STEP7FLAG){ FILE* fo = fopen(TString::Format("%s/step7_flagged.txt", outdir), "w");
    fprintf(fo, "# build events step 7 would reject (>= 3 consecutive samples beyond max(%.0f sigma, %.0f PE) after subtracting the prediction), FLAGGED ONLY, still in the templates (STEP7FLAG)\n", REJSIGMA, REJMINPE);
    fprintf(fo, "# image night file event %s largest_3sample_residual_PE where\n", "floor_run");
    for(auto* e : all) if(flagOnly.count(e->num)) fprintf(fo, "%04d %s %s %ld %d %.2f %s\n", e->num, e->night.Data(), e->file.c_str(), e->ev, e->nFloor, e->maxExcPE, e->why.c_str());
    fclose(fo); printf("STEP7FLAG: %zu build events flagged (step7_flagged.txt), none rejected\n", flagOnly.size()); }
  std::map<int, int> nRunUsed; for(auto* e : all) if(e->build && !rejected.count(e->num)) nRunUsed[e->nFloor]++;
  std::vector<int> runs; for(auto& kv : C) runs.push_back(kv.first);
  { std::vector<double> ex; for(auto* e : all) if(e->build) ex.push_back(e->maxExcPE); std::sort(ex.begin(), ex.end());
    if(!ex.empty()) printf("extra-pulse check: largest 3-sample residual per build event [PE]: median %.1f, 90%% %.1f, 99%% %.1f, max %.1f; max(%.0f sigma, %.0f PE) rejects %zu\n",
                           ex[ex.size()/2], ex[ex.size()*90/100], ex[std::min(ex.size()-1, ex.size()*99/100)], ex.back(), REJSIGMA, REJMINPE, rejected.size()); }
  printf("templates from (build events per floor run):"); for(int r : runs) printf("  %d: %d", r, nRunUsed[r]); printf("\n");

  // ---- proportionality per run and pixel ----
  struct Prop { double peak = 0, err = 0, u = 0, noise = 0, predErr = 0; int nOk = 0; bool calibrated = true; std::string flag; };
  std::map<int, std::vector<Prop>> P;
  for(int r : runs){
    auto& V = P[r]; V.resize(kPixels);
    for(int c = 0; c < kPixels; c++){
      const bool resp = cls[c] == kMate || cls[c] == kQuad;
      auto pk = Peak(C[r][c], resp); V[c].peak = pk.first; V[c].u = pk.second; V[c].err = Er[r][c][Bin(pk.second)];
      std::vector<double> nz; int nRun = 0;
      for(auto* e : all) if(e->build && !rejected.count(e->num) && e->nFloor == r){ nRun++; if(enters(*e, c, rejected)){ V[c].nOk++; nz.push_back(e->rms[c]); } }
      std::sort(nz.begin(), nz.end()); V[c].noise = nz.empty() ? 0 : nz[nz.size()/2];
      for(int b = Bin(kPeakSearchFirst); b <= Bin(kPeakSearchLast); b++) V[c].predErr = std::max(V[c].predErr, Er[r][c][b]);
      if(c == SOURCE){ V[c].flag = "source"; continue; }
      if(V[c].nOk < 0.95*nRun){ V[c].calibrated = false; V[c].flag = cls[c] == kQuad ? "used in < 95% of the run's events (unreadable or noise cut)" : "unreadable in > 5% of the run's events"; }
      else if(V[c].predErr > 0.5*V[c].noise){ V[c].calibrated = false; V[c].flag = Form("prediction error %.1f ADC > half the noise %.1f", V[c].predErr, V[c].noise); }
      if(cls[c] == kQuad && fabs(V[c].peak) < SNMIN*V[c].noise) V[c].flag += Form("%sexpected crosstalk < %.0f x noise", V[c].flag.empty() ? "" : "; ", SNMIN);
      // LOWSTAT (Phase 4, 2026-11-04; 0 = off; your choice "own events only, flag"): a run with fewer build events is kept and flagged
      if(LOWSTAT > 0 && nRunUsed[r] < LOWSTAT) V[c].flag += Form("%slow_statistics (%d build events)", V[c].flag.empty() ? "" : "; ", nRunUsed[r]);
      if(LOWSTAT > 0 && nRunUsed[r] <= 1) V[c].flag += "; not_checked (one event: no leave-one-out extra-pulse check)";
    }
  }

  // ---- per-event: class means near the template peaks, rms before / after in -50..+700 ns ----
  // Near the peak: the event's own samples within +-kNearPeak ns of each pixel's template peak, and the template AT THE SAME
  // u (first run 2026-11-04 compared a value interpolated between samples at the peak with the template's highest bin:
  // build and held-out both came out 15-90 ADC low, the bias of taking the largest noisy bin and of cutting a lobe's top).
  const double kNearPeak = 20;
  for(auto* e : all){
    if(!C.count(e->nFloor)) continue;
    const auto& V = P[e->nFloor];
    for(int cl = 0; cl < 2; cl++){
      const std::vector<int>& pix = cl == 0 ? mates : quad;
      double sb = 0, sa = 0, sn = 0, zs = 0, ms = 0; int n = 0, nz = 0;
      for(int c : pix){
        if(!e->ok[c]) continue;
        std::vector<double> g; if(!predGrid(*e, c, g)) continue;
        double b2 = 0, a2 = 0; int m = 0;
        for(int k = 0; k < kSamples; k++){ const double u = 10.0*k - e->thalf; if(u < kRmsFirst || u > kRmsLast) continue;
          const double yv = e->y(c, k); b2 += yv*yv; a2 += (yv - Interp(g, u))*(yv - Interp(g, u)); m++; }
        if(!m) continue;
        sb += sqrt(b2/m); sa += sqrt(a2/m); sn += e->rms[c]; n++;
        double zp = 0, mp = 0; int np = 0;
        for(int k = 0; k < kSamples; k++){ const double u = 10.0*k - e->thalf; if(fabs(u - V[c].u) > kNearPeak) continue; zp += e->y(c, k); mp += Interp(g, u); np++; }
        if(np){ zs += zp/np; ms += mp/np; nz++; }
      }
      if(!n) continue;
      if(cl == 0){ e->rmsMB = sb/n/kADCperPE; e->rmsMA = sa/n/kADCperPE; e->noiseM = sn/n/kADCperPE; e->zMates = zs/nz; e->mMates = ms/nz; }
      else       { e->rmsQB = sb/n/kADCperPE; e->rmsQA = sa/n/kADCperPE; e->noiseQ = sn/n/kADCperPE; e->zQuad = zs/nz; e->mQuad = ms/nz; }
    }
  }

  // ---- early mate light: per run and mate, events above 35 PE at the first/second floor sample, peak without them ----
  FILE* el = fopen(TString::Format("%s/early_light.txt", outdir), "w");
  fprintf(el, "# P%d SATURATED: SIAB mates with > %.0f PE at the source's first or second floor sample (light, most likely, not crosstalk).\n", SOURCE, kEarlyLightPE);
  fprintf(el, "# The templates INCLUDE these events (no cut until you decide). peak = largest positive C in -50..+300 ns.\n");
  fprintf(el, "# run mate events_in_template events_above peak_all_ADC peak_without_ADC change_ADC change_PE\n");
  printf("early mate light (> %.0f PE at the first/second floor sample), templates include them:\n", kEarlyLightPE);
  for(int r : runs) for(int c : mates){
    Con L; L.init(); int nAll = 0, nAbove = 0;
    for(auto* e : all){ if(e->nFloor != r || !enters(*e, c, rejected)) continue; nAll++;
      double mx = 0; for(int n = e->kf; n <= e->kf + 1; n++) mx = std::max(mx, e->y(c, n)/kADCperPE);
      if(mx > kEarlyLightPE){ nAbove++; continue; }
      for(int k = 0; k < kSamples; k++){ const int b = Bin(10.0*k - e->thalf); if(b >= 0 && b < NB) L.add(b, e->y(c, k)); } }
    if(!nAbove) continue;
    std::vector<double> T, Ee; Solve(L, T, Ee); const double pw = Peak(T, true).first, pa = P[r][c].peak;
    fprintf(el, "%d %d %d %d %.1f %.1f %+.1f %+.2f\n", r, c, nAll, nAbove, pa, pw, pw - pa, (pw - pa)/kADCperPE);
    printf("  run %d P%d: %d of %d events; peak %.0f -> %.0f ADC without them (%+.1f PE)\n", r, c, nAbove, nAll, pa, pw, (pw - pa)/kADCperPE);
  }
  fclose(el);

  // ---- files ----
  TString md5b = "unavailable", md5h = "unavailable";
  if(TMD5* m = TMD5::FileChecksum(buildindex)){ md5b = m->AsString(); delete m; } if(TMD5* m = TMD5::FileChecksum(heldindex)){ md5h = m->AsString(); delete m; }
  TString day = TDatime().AsSQLString();
  auto header = [&](FILE* o, const char* what){
    fprintf(o, "# %s\n", what);
    fprintf(o, "# Source pixel P%d, SATURATED. buildtemplates_sat.C, %s. Build: %s (md5 %s); held-out: %s (md5 %s).\n", SOURCE, day.Data(), buildindex, md5b.Data(), heldindex, md5h.Data());
    fprintf(o, "# Polarity: y = pedestal - raw ADC (primary positive). Pedestal = mean of samples %d-%d per channel per event, subtracted first.\n", PEDFIRST, PEDLAST);
    fprintf(o, "# Time u = ns after t_half = where the source's rising edge crosses half its clipped amplitude (pedestal - lowest raw), interpolated; grid %.1f ns, bin centres.\n", DU);
    fprintf(o, "# Floor run = source samples at raw <= %d ADC in samples %d-%d. Model per run n: constant z = C_n(u) = mean of z over the run's build events.\n", kFloorADC, kFloorFirst, kFloorLast);
    fprintf(o, "# Build events per floor run in the templates:"); for(int r : runs) fprintf(o, " %d:%d", r, nRunUsed[r]); fprintf(o, "; %zu rejected (extra pulse). Quadrant pixels: events with noise > %.1f x median left out.\n", rejected.size(), NOISEMAX);
  };
  auto writeSet = [&](int r, const char* fn, const char* what, const std::vector<int>& pix){
    FILE* o = fopen(TString::Format("%s/%s", outdir, fn), "w"); header(o, what);
    fprintf(o, "# unit: ADC. Columns: u_ns, then per pixel its template and error\n# u_ns");
    for(int p : pix) fprintf(o, " P%d err_P%d", p, p); fprintf(o, "\n");
    for(int b = 0; b < NB; b++){ fprintf(o, "%.2f", Centre(b)); for(int p : pix) fprintf(o, " %.6g %.3g", C[r][p][b], Er[r][p][b]); fprintf(o, "\n"); }
    fclose(o); };
  std::vector<int> allch(kPixels); std::iota(allch.begin(), allch.end(), 0);
  for(int r : runs){
    writeSet(r, Form("templates_run%d_mates_constant.txt", r), Form("Floor run %d: SIAB mates, constant z = C(u)", r), mates);
    writeSet(r, Form("templates_run%d_quadrant_constant.txt", r), Form("Floor run %d: other pixels of the source's quadrant, constant z = C(u)", r), quad);
    writeSet(r, Form("templates_run%d_all_constant.txt", r), Form("Floor run %d: every channel, the source included (its own mean trace), constant z = C(u); for inspection", r), allch);
  }
  { FILE* o = fopen(TString::Format("%s/proportionality.txt", outdir), "w"); header(o, "Template peak per floor run and pixel (largest positive C in -50..+300 ns for mates and quadrant, largest |C| otherwise)");
    fprintf(o, "# calibrated: prediction error (largest template error in -50..+300 ns, ADC) <= half the channel's noise (median pedestal rms) and used in >= 95%% of the run's build events\n");
    fprintf(o, "# run pixel SIAB camera_x camera_y class peak_ADC err_ADC u_ns events noise_ADC prediction_error_ADC calibrated\n");
    const char* cn[4] = {"source", "SIAB_mate", "quadrant", "other_quadrant"};
    for(int r : runs) for(int c = 0; c < kPixels; c++){ int x, y; CameraBin(c, &x, &y); const Prop& V = P[r][c];
      fprintf(o, "%d %d %d %d %d %s %.1f %.1f %.1f %d %.1f %.1f %s\n", r, c, c/kPixelsPerSIAB, x, y, cn[cls[c]], V.peak, V.err, V.u, V.nOk, V.noise, V.predErr,
              c == SOURCE ? "-" : V.calibrated ? (V.flag.empty() ? "yes" : ("yes (" + V.flag + ")").c_str()) : ("NO (" + V.flag + ")").c_str()); }
    fclose(o); }
  { FILE* o = fopen(TString::Format("%s/events.txt", outdir), "w"); header(o, "Every event: sample, floor run, t_half, extra-pulse result, class means within +-20 ns of the template peaks (data and template at the same samples), rms before/after");
    fprintf(o, "# rms in u = %.0f..%+.0f ns, mean over the class's pixels, PE; after = data - its run template (build events: the template without themselves). noise = mean pedestal rms, PE\n", kRmsFirst, kRmsLast);
    fprintf(o, "# image night file event sample floor_run first_floor_sample t_half_ns A_clip_ADC early_mate_PE early_mate largest_3sample_residual_PE rejected_in_iteration why"
               " mates_near_peak_ADC mates_model_ADC quad_near_peak_ADC quad_model_ADC mates_rms_before_PE mates_rms_after_PE mates_noise_PE quad_rms_before_PE quad_rms_after_PE quad_noise_PE skip\n");
    for(auto& e : E) fprintf(o, "%04d %s %s %ld %s %d %d %.2f %.1f %.1f %d %.2f %d %s %.1f %.1f %.1f %.1f %.2f %.2f %.2f %.2f %.2f %.2f %s\n", e.num, e.night.Data(), e.file.c_str(), e.ev,
                             e.build ? "build" : "heldout", e.nFloor, e.kf, e.thalf, e.Aclip, e.earlyPE, e.earlyPix, e.maxExcPE, e.rejIter, e.why.empty() ? "-" : e.why.c_str(),
                             e.zMates, e.mMates, e.zQuad, e.mQuad, e.rmsMB, e.rmsMA, e.noiseM, e.rmsQB, e.rmsQA, e.noiseQ, e.skip.empty() ? "-" : e.skip.c_str());
    fclose(o); }

  // =============================== pages ===============================
  gStyle->SetPalette(kBird); const int nPal = TColor::GetNumberOfColors();
  auto runLabel = [&](int r){ return TString::Format("floor run %d (%d build events)", r, nRunUsed[r]); };
  auto classMean = [&](int r, const std::vector<int>& pix, bool unitPeak){ std::vector<double> m(NB, 0);
    for(int p : pix){ const double sc = unitPeak ? (P[r][p].peak != 0 ? P[r][p].peak : 1) : 1; for(int b = 0; b < NB; b++) m[b] += C[r][p][b]/sc/pix.size(); } return m; };
  // 1. the source per floor run
  { TCanvas c("c1", "", 1800, 1250); c.Divide(2, 2, 0.004, 0.004);
    for(int pad = 1; pad <= 2; pad++){
      c.cd(pad); gPad->SetMargin(0.11, 0.03, 0.11, 0.09);
      const double x0 = pad == 1 ? -60 : kShowFirst, x1 = pad == 1 ? 200 : kShowLast;
      double lo = 0, hi = 0; for(int r : runs) for(int b = Bin(x0); b <= Bin(x1); b++){ lo = std::min(lo, C[r][SOURCE][b]); hi = std::max(hi, C[r][SOURCE][b]); }
      Frame(Form("s%d", pad), x0, x1, lo - 0.05*(hi-lo), hi + 0.1*(hi-lo), "u = time after the source's half-height crossing t_{half} [ns]", Form("P%d mean trace [ADC]", SOURCE));
      HLine(x0, x1, 0); VLine(0, lo, hi, kRed+1);
      TLegend* L = new TLegend(0.55, 0.60, 0.97, 0.88); L->SetBorderSize(0); L->SetFillStyle(0); L->SetTextSize(0.034); L->SetBit(kCanDelete);
      for(int r : runs){ TGraph* g = GridGraph(C[r][SOURCE], 1, FloorRunColour(r), 3, 1, x0, x1); g->Draw("L"); L->AddEntry(g, runLabel(r), "l"); }
      L->Draw(); Text(0.12, 0.93, pad == 1 ? Form("P%d (source) mean trace per floor run, zoom", SOURCE) : Form("P%d mean trace per floor run: recovery after the floor", SOURCE), 0.036);
    }
    c.cd(3); gPad->SetMargin(0.11, 0.03, 0.11, 0.09);
    TH1F* hp = new TH1F("hp", "", 20, 0, 10); hp->SetBit(kCanDelete); for(auto* e : all) if(e->build) hp->Fill(fmod(e->thalf, 10.0));
    hp->SetMinimum(0); hp->GetXaxis()->SetTitle("t_{half} modulo 10 ns (sub-sample phase)"); hp->GetYaxis()->SetTitle("build events"); hp->Draw();
    Text(0.12, 0.93, "Sub-sample phases of t_{half} (they fill the 2.5 ns grid)", 0.036);
    c.cd(4); gPad->SetMargin(0.11, 0.03, 0.11, 0.09);
    std::vector<TH1F*> hd; double ym = 0;
    for(int r : runs){ TH1F* h = new TH1F(Form("hd%d", r), "", 30, 0, 30); h->SetBit(kCanDelete); for(auto* e : all) if(e->build && e->nFloor == r) h->Fill(10.0*e->kf - e->thalf);
      h->SetLineColor(FloorRunColour(r)); h->SetLineWidth(3); hd.push_back(h); ym = std::max(ym, h->GetMaximum()); }
    for(size_t i = 0; i < hd.size(); i++){ hd[i]->SetMaximum(ym*1.2); hd[i]->GetXaxis()->SetTitle("first floor sample - t_{half} [ns]"); hd[i]->GetYaxis()->SetTitle("build events"); hd[i]->Draw(i ? "HIST SAME" : "HIST"); }
    Text(0.12, 0.93, "Where the floor starts after t_{half}, per floor run (colours as above)", 0.036);
    c.SaveAs(TString::Format("%s/source_by_floorrun.png", outdir)); }
  // 2. class-mean templates per run, absolute and unit peak
  { TCanvas c("c2", "", 1800, 1250); c.Divide(2, 2, 0.004, 0.004);
    for(int pad = 1; pad <= 4; pad++){
      const bool qd = pad % 2 == 0, unit = pad > 2; const std::vector<int>& pix = qd ? quad : mates;
      c.cd(pad); gPad->SetMargin(0.12, 0.03, 0.11, 0.09);
      std::vector<std::vector<double>> m; double lo = 0, hi = 0;
      for(int r : runs){ m.push_back(classMean(r, pix, unit)); for(int b = Bin(kShowFirst); b <= Bin(kShowLast); b++){ lo = std::min(lo, m.back()[b]); hi = std::max(hi, m.back()[b]); } }
      Frame(Form("t%d", pad), kShowFirst, kShowLast, lo*1.15, hi*1.2, "u = time after t_{half} [ns]", unit ? "mean of (template / its peak)" : "mean template C_{n}(u) [ADC]");
      HLine(kShowFirst, kShowLast, 0); VLine(0, lo*1.15, hi*1.2, kRed+1);
      TLegend* L = new TLegend(0.55, 0.66, 0.97, 0.88); L->SetBorderSize(0); L->SetFillStyle(0); L->SetTextSize(0.034); L->SetBit(kCanDelete);
      for(size_t i = 0; i < runs.size(); i++){ TGraph* g = GridGraph(m[i], 1, FloorRunColour(runs[i]), 3); g->Draw("L"); L->AddEntry(g, runLabel(runs[i]), "l"); }
      L->Draw();
      Text(0.13, 0.93, Form("%s: mean over the %zu pixels, %s", qd ? "Other quadrant pixels" : "SIAB mates", pix.size(), unit ? "each template / its peak (shape)" : "absolute, ADC"), 0.036);
    }
    c.SaveAs(TString::Format("%s/template_shapes.png", outdir)); }
  // 3. every pixel's template, mates row and quadrant row, one column per run: absolute (templates_absolute.png) and, as
  // the unsaturated template_shapes.png (your question 2026-11-04 "where are the template images like for unsaturated"),
  // each template / its peak with the mean shape in black (template_shapes_pixels.png). Pixels with no event in the run
  // (quadrant noise cut, floor run 4) have no template and are not drawn; the panel title counts them.
  for(int unit = 0; unit < 2; unit++){
    TCanvas c(Form("c3_%d", unit), "", 600*runs.size(), 1100); c.Divide(runs.size(), 2, 0.004, 0.004);
    for(int row = 0; row < 2; row++){ const std::vector<int>& pix = row == 0 ? mates : quad;
      auto val = [&](int r, int p, int b){ return unit ? C[r][p][b]/(P[r][p].peak != 0 ? P[r][p].peak : 1) : C[r][p][b]; };
      double lo = 0, hi = 0;
      for(int r : runs) for(int p : pix) if(P[r][p].nOk > 0) for(int b = Bin(kShowFirst); b <= Bin(kShowLast); b++){ lo = std::min(lo, val(r, p, b)); hi = std::max(hi, val(r, p, b)); }
      if(unit){ lo = std::max(lo, -1.5); hi = std::min(hi, 1.3); }
      for(size_t i = 0; i < runs.size(); i++){ const int r = runs[i];
        c.cd(1 + i + row*runs.size()); gPad->SetMargin(0.14, 0.03, 0.11, 0.10);
        Frame(Form("a%d_%d_%zu", unit, row, i), kShowFirst, kShowLast, lo*1.1, hi*1.15, "u = time after t_{half} [ns]", unit ? "template / its peak" : "C_{n}(u) [ADC]");
        HLine(kShowFirst, kShowLast, 0); VLine(0, lo*1.1, hi*1.15, kRed+1);
        std::vector<double> mean(NB, 0); int nDrawn = 0;
        for(size_t k = 0; k < pix.size(); k++){ const int p = pix[k]; if(P[r][p].nOk == 0) continue;
          std::vector<double> v(NB); for(int b = 0; b < NB; b++){ v[b] = val(r, p, b); mean[b] += v[b]; }
          GridGraph(v, 1, TColor::GetColorPalette(k*(nPal-1)/std::max<size_t>(1, pix.size()-1)), 1)->Draw("L"); nDrawn++; }
        if(unit && nDrawn){ for(auto& m : mean) m /= nDrawn; GridGraph(mean, 1, kBlack, 3)->Draw("L"); }
        const int nSkip = (int)pix.size() - nDrawn;
        TString ttl = TString::Format("%s, floor run %d (%d ev.)", row == 0 ? "15 SIAB mates" : "48 quadrant px", r, nRunUsed[r]);
        if(unit) ttl += "; black: mean"; if(nSkip) ttl += TString::Format("; %d px: no events", nSkip);
        Text(0.15, 0.93, ttl.Data(), ttl.Length() > 60 ? 0.035 : 0.042, FloorRunColour(r));
      } }
    c.SaveAs(TString::Format("%s/%s.png", outdir, unit ? "template_shapes_pixels" : "templates_absolute")); }
  // 4. proportionality: each pixel's peak per run
  { TCanvas c("c4", "", 1800, 900); c.Divide(1, 2, 0.004, 0.004);
    for(int row = 0; row < 2; row++){ const std::vector<int>& pix = row == 0 ? mates : quad;
      c.cd(row + 1); gPad->SetMargin(0.07, 0.02, 0.15, 0.12);
      double lo = 0, hi = 0; for(int r : runs) for(int p : pix){ lo = std::min(lo, P[r][p].peak - P[r][p].err); hi = std::max(hi, P[r][p].peak + P[r][p].err); }
      TH1F* f = new TH1F(Form("pr%d", row), "", pix.size(), -0.5, pix.size() - 0.5); f->SetBit(kCanDelete); f->SetMinimum(std::min(0.0, lo*1.1)); f->SetMaximum(hi*1.3);
      for(size_t k = 0; k < pix.size(); k++) f->GetXaxis()->SetBinLabel(k+1, Form("P%d", pix[k]));
      f->GetXaxis()->SetLabelSize(pix.size() > 20 ? 0.05 : 0.08); f->GetYaxis()->SetTitle("peak of C_{n} [ADC]"); f->GetYaxis()->SetTitleSize(0.07); f->GetYaxis()->SetLabelSize(0.06); f->GetYaxis()->SetTitleOffset(0.45);
      f->Draw("AXIS");
      TLegend* L = new TLegend(0.08, 0.70, 0.98, 0.86); L->SetNColumns(runs.size()); L->SetBorderSize(0); L->SetFillStyle(0); L->SetTextSize(0.06); L->SetBit(kCanDelete);
      for(size_t i = 0; i < runs.size(); i++){ const int r = runs[i]; std::vector<double> x, y, ex, ey; double m = 0;
        for(size_t k = 0; k < pix.size(); k++){ x.push_back(k + 0.15*(i - 0.5*(runs.size()-1))); y.push_back(P[r][pix[k]].peak); ex.push_back(0); ey.push_back(P[r][pix[k]].err); m += P[r][pix[k]].peak/pix.size(); }
        TGraphErrors* g = new TGraphErrors(x.size(), x.data(), y.data(), ex.data(), ey.data()); g->SetMarkerStyle(20); g->SetMarkerSize(0.8); g->SetMarkerColor(FloorRunColour(r)); g->SetLineColor(FloorRunColour(r)); g->SetBit(kCanDelete); g->Draw("P");
        L->AddEntry(g, Form("run %d: mean %.0f ADC (%.1f PE)", r, m, m/kADCperPE), "p"); }
      L->Draw();
      Text(0.08, 0.92, Form("%s: peak of each pixel's constant template per floor run (error of the mean at the peak)", row == 0 ? "SIAB mates" : "Other quadrant pixels"), 0.07);
    }
    c.SaveAs(TString::Format("%s/proportionality.png", outdir)); }
  // 5. held-out check: class mean at the template peaks against floor run, with the model; residuals
  TRandom3 rnd(1);
  { TCanvas c("c5", "", 1800, 1250); c.Divide(2, 2, 0.004, 0.004);
    for(int cl = 0; cl < 2; cl++){
      std::vector<double> xb, yb, xh, yh, rh, xhr;
      for(auto* e : all){ if(!C.count(e->nFloor) || (e->build && rejected.count(e->num))) continue;
        const double z = cl == 0 ? e->zMates : e->zQuad, m = cl == 0 ? e->mMates : e->mQuad;
        if(e->build){ xb.push_back(e->nFloor - 0.12 + 0.24*rnd.Rndm()); yb.push_back(z); }
        else { const double jx = e->nFloor - 0.12 + 0.24*rnd.Rndm(); xh.push_back(jx); yh.push_back(z); rh.push_back(z - m); } }
      c.cd(1 + cl); gPad->SetMargin(0.12, 0.03, 0.11, 0.09);
      double lo = 0, hi = 0; for(double v : yb){ lo = std::min(lo, v); hi = std::max(hi, v); } for(double v : yh){ lo = std::min(lo, v); hi = std::max(hi, v); }
      Frame(Form("h%d", cl), 0.5, runs.back() + 0.5, std::min(0.0, lo*1.1), hi*1.3, "floor run [samples at the ADC floor]", cl == 0 ? "mean of the 15 mates within #pm20 ns of their C_{n} peak [ADC]" : "mean of the quadrant pixels within #pm20 ns of their peak [ADC]");
      TGraph* gb = new TGraph(xb.size(), xb.data(), yb.data()); gb->SetMarkerStyle(20); gb->SetMarkerSize(0.6); gb->SetMarkerColor(kGray+1); gb->SetBit(kCanDelete); gb->Draw("P");
      TGraph* gh = new TGraph(xh.size(), xh.data(), yh.data()); gh->SetMarkerStyle(24); gh->SetMarkerSize(1.0); gh->SetMarkerColor(kOrange+7); gh->SetBit(kCanDelete); gh->Draw("P");
      TGraph* gm = nullptr;
      // model level per run: the template at each build event's own samples near the peaks (the same quantity as the points),
      // averaged over the run's build events (first version drew the templates' peak values, which sit above the +-20 ns means)
      for(int r : runs){ double s = 0; int n = 0;
        for(auto* e : all) if(e->build && !rejected.count(e->num) && e->nFloor == r){ s += cl == 0 ? e->mMates : e->mQuad; n++; }
        if(!n) continue;
        TLine* l = new TLine(r - 0.3, s/n, r + 0.3, s/n); l->SetLineColor(kBlue+1); l->SetLineWidth(3); l->SetBit(kCanDelete); l->Draw();
        if(!gm){ gm = new TGraph(1); gm->SetLineColor(kBlue+1); gm->SetLineWidth(3); gm->SetBit(kCanDelete); } }
      TLegend* L = new TLegend(0.13, 0.72, 0.62, 0.88); L->SetBorderSize(0); L->SetFillStyle(0); L->SetTextSize(0.036); L->SetBit(kCanDelete);
      L->AddEntry(gb, Form("build events (%zu)", xb.size()), "p"); L->AddEntry(gh, Form("held-out events (%zu)", xh.size()), "p"); if(gm) L->AddEntry(gm, "model at the same samples, mean of the run's build events", "l"); L->Draw();
      Text(0.13, 0.93, cl == 0 ? "SIAB mates, per floor run (points jittered in x)" : "Other quadrant pixels, per floor run (points jittered in x)", 0.04);
      c.cd(3 + cl); gPad->SetMargin(0.12, 0.03, 0.11, 0.09);
      double rlo = -50, rhi = 50; for(double v : rh){ rlo = std::min(rlo, v); rhi = std::max(rhi, v); }
      Frame(Form("hr%d", cl), 0.5, runs.back() + 0.5, rlo*1.2, rhi*1.2, "floor run [samples at the ADC floor]", "held-out: data - model [ADC]");
      TGraph* gr = new TGraph(xh.size(), xh.data(), rh.data()); gr->SetMarkerStyle(24); gr->SetMarkerSize(1.0); gr->SetMarkerColor(kOrange+7); gr->SetBit(kCanDelete); gr->Draw("P");
      HLine(0.5, runs.back() + 0.5, 0, kBlue+1, 1);
      printf("%s, held-out residual (data - model, same samples within +-20 ns of the template peaks), mean per run [ADC]:", cl == 0 ? "mates" : "quadrant");
      std::vector<double> rx, ry, ery;
      for(int r : runs){ std::vector<double> v; for(auto* e : all) if(!e->build && e->nFloor == r && C.count(r)) v.push_back((cl == 0 ? e->zMates - e->mMates : e->zQuad - e->mQuad));
        if(v.empty()) continue; double m = 0, s = 0; for(double x : v) m += x/v.size(); for(double x : v) s += (x-m)*(x-m); const double em = v.size() > 1 ? sqrt(s/(v.size()-1)/v.size()) : 0;
        printf("  run %d: %+.1f +- %.1f (n=%zu)", r, m, em, v.size()); rx.push_back(r); ry.push_back(m); ery.push_back(em); }
      printf("\n");
      std::vector<double> z(rx.size(), 0); TGraphErrors* gme = new TGraphErrors(rx.size(), rx.data(), ry.data(), z.data(), ery.data());
      gme->SetMarkerStyle(21); gme->SetMarkerSize(1.4); gme->SetBit(kCanDelete); gme->Draw("P");
      Text(0.13, 0.93, "Held-out residual per floor run (should be 0); black: mean per run (error of the mean)", 0.036);
    }
    c.SaveAs(TString::Format("%s/heldout_model.png", outdir)); }
  // 6. rms before / after per event
  { TCanvas c("c6", "", 1800, 700); c.Divide(2, 1, 0.004, 0.004);
    for(int cl = 0; cl < 2; cl++){
      c.cd(1 + cl); gPad->SetMargin(0.11, 0.03, 0.12, 0.10);
      std::vector<double> xbB, ybB, xbA, ybA, xhB, yhB, xhA, yhA; double nmean = 0; int nn = 0, hi = 0;
      for(auto* e : all){ if(!C.count(e->nFloor) || (e->build && rejected.count(e->num))) continue;
        const double b = cl == 0 ? e->rmsMB : e->rmsQB, a = cl == 0 ? e->rmsMA : e->rmsQA; nmean += cl == 0 ? e->noiseM : e->noiseQ; nn++;
        const double jx = e->nFloor - 0.15 + 0.12*rnd.Rndm();
        if(e->build){ xbB.push_back(jx); ybB.push_back(b); xbA.push_back(jx + 0.18); ybA.push_back(a); } else { xhB.push_back(jx); yhB.push_back(b); xhA.push_back(jx + 0.18); yhA.push_back(a); }
        hi = std::max(hi, (int)ceil(b)); }
      nmean /= std::max(1, nn);
      Frame(Form("rm%d", cl), 0.5, runs.back() + 0.5, 0, hi*1.25, "floor run [samples at the ADC floor]", Form("rms in %.0f..%+.0f ns, mean over the pixels [PE]", kRmsFirst, kRmsLast));
      auto dot = [&](std::vector<double>& x, std::vector<double>& y, int st, Color_t col){ TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetMarkerStyle(st); g->SetMarkerSize(st == 20 ? 0.5 : 1.0); g->SetMarkerColor(col); g->SetBit(kCanDelete); g->Draw("P"); return g; };
      TGraph* g1 = dot(xbB, ybB, 20, kGray+1); TGraph* g2 = dot(xbA, ybA, 20, kAzure+1); TGraph* g3 = dot(xhB, yhB, 24, kOrange+7); TGraph* g4 = dot(xhA, yhA, 24, kBlue+2);
      HLine(0.5, runs.back() + 0.5, nmean, kRed+1, 2);
      double mb = 0, ma = 0; for(double v : yhB) mb += v/std::max<size_t>(1, yhB.size()); for(double v : yhA) ma += v/std::max<size_t>(1, yhA.size());
      TLegend* L = new TLegend(0.40, 0.66, 0.97, 0.88); L->SetBorderSize(0); L->SetFillStyle(0); L->SetTextSize(0.030); L->SetBit(kCanDelete);
      L->AddEntry(g1, "build, data (left)", "p"); L->AddEntry(g2, "build, data - template, leave-one-out (right)", "p");
      L->AddEntry(g3, Form("held-out, data: mean %.2f PE", mb), "p"); L->AddEntry(g4, Form("held-out, data - template: mean %.2f PE", ma), "p");
      L->Draw(); Text(0.12, 0.93, Form("%s: rms before / after; dashed: mean pedestal rms %.2f PE", cl == 0 ? "15 SIAB mates" : "Quadrant pixels", nmean), 0.036);
      printf("%s rms in %.0f..%+.0f ns, held-out mean: %.2f -> %.2f PE (noise %.2f PE); build (leave-one-out):", cl == 0 ? "mates" : "quadrant", kRmsFirst, kRmsLast, mb, ma, nmean);
      { double b = 0, a = 0; for(double v : ybB) b += v/std::max<size_t>(1, ybB.size()); for(double v : ybA) a += v/std::max<size_t>(1, ybA.size()); printf(" %.2f -> %.2f PE\n", b, a); }
    }
    c.SaveAs(TString::Format("%s/rms_before_after.png", outdir)); }

  // ---- summary ----
  for(int r : runs){
    auto st = [&](const std::vector<int>& pix){ double m = 0, s = 0, u = 0; for(int p : pix){ m += P[r][p].peak; s += P[r][p].peak*P[r][p].peak; u += P[r][p].u; } m /= pix.size(); return std::make_tuple(m, sqrt(std::max(0.0, s/pix.size() - m*m)), u/pix.size()); };
    auto sm = st(mates), sq = st(quad); int unc = 0; for(int c = 0; c < kPixels; c++) if(c != SOURCE && !P[r][c].calibrated && (cls[c] == kMate || cls[c] == kQuad)) unc++;
    printf("floor run %d (%d build events): mates peak %.1f ADC = %.2f PE (rms over pixels %.1f) at %+.1f ns; quadrant %.1f ADC = %.2f PE (rms %.1f) at %+.1f ns; %d of %zu mates+quadrant not adequately calibrated\n",
           r, nRunUsed[r], std::get<0>(sm), std::get<0>(sm)/kADCperPE, std::get<1>(sm), std::get<2>(sm), std::get<0>(sq), std::get<0>(sq)/kADCperPE, std::get<1>(sq), std::get<2>(sq), unc, mates.size() + quad.size());
  }
  printf("wrote %s/: templates_run<n>_{mates,quadrant,all}_constant.txt, proportionality, events, early_light (.txt) and 7 pages (.png)\n", outdir);
}
