// =====================================================================================
//  applytemplates_sat.C  (crosstalkremoval, new 2026-11-04)
//
//  Applies the per-floor-run templates of buildtemplates_sat.C (response<j>sat/) to ONE HELD-OUT SATURATED event of
//  source pixel j, with the pages of applytemplates.C. Your request 2026-11-04: "apply the templates and produce the same
//  plots like the before predicted and after 3 panel and the 2 panel before PE and After PE plots"; "start with just one".
//  Kept SEPARATE from the unsaturated applied<j>/ (output applied<j>sat/); code copied from applytemplates.C and
//  buildtemplates_sat.C (md5 in SOURCE.md), neither changed.
//
//  1  The event: image IMAGE of <respdir>/events.txt (images<j>sat_all numbering). It must be HELD-OUT. IMAGE = 0 picks
//     one by rule: held-out, floor run PICKRUN, no SIAB mate above 35 PE at the first/second floor sample (early light),
//     and of those the MEDIAN mates rms after subtraction in events.txt (a typical event, not the best).
//  2  Raw traces of all 256 channels; pedestal = mean of samples PEDFIRST..PEDLAST, y = pedestal - raw. Floor run, first
//     floor sample and t_half recomputed as buildtemplates_sat.C does and compared with events.txt (printed).
//  3  Prediction: z = C_n(u), the event's floor run n, u = 10 n - t_half ns, templates_run<n>_all_constant.txt linearly
//     interpolated on its 2.5 ns grid. Corrected: the 15 SIAB mates and the 48 other quadrant pixels (note eq. 6); a pixel
//     with no event in the run's template (proportionality.txt events = 0) is NOT corrected and is listed. The source and
//     the 192 pixels of the other quadrants are left as they are.
//  4  On the RAW trace in ADC, before pedestal and calibration:  raw'(n) = raw(n) + z(n); the pedestal of raw' is taken
//     again from its own samples PEDFIRST..PEDLAST (shift printed per pixel).
//
//  Output <outdir>/image<NNNN>/ (as applytemplates.C):
//    over_overlay_PNNN_normpeak.png  one per DISPLAY pixel: the background is overlays<j>sat_build90/overlays/
//        overlay_PNNN_normpeak.png REDRAWN from the same events (BGINDEX) with pixeloverlays.C's code (pedestal, alignment
//        on the primary's peak sample = lowest sample in 230-250, own-peak window, 2-PE cut, colour = floor run as COLOURBY
//        1, y range). On top, the event: before (black), predicted crosstalk (red), after (magenta), all three / the
//        BEFORE trace's own peak. Third panel: the zoom with the event's three lines alone.
//    quadrant.png    the quadrant in camera layout: every channel's before / predicted / after, ADC; the source panel shows
//                    its floor run's mean trace (red) instead of a prediction.
//    summary.txt, traces.txt, camera_pe.txt (the input of cameraimages.C: the 2-panel before / after PE camera images).
//  rms window: u = -50..+700 ns after t_half, as buildtemplates_sat.C, so the mates / quadrant means can be checked
//  against that event's line in events.txt.
//  IMAGE < 0 (2026-11-04, your request "all held out images to get the saturation applied"): every held-out event, the
//  background read once; each gets its image<NNNN>/ folder as above, and <outdir>/heldout_summary.txt has one line per event
//  (mates / quadrant rms before and after, camera PE of the corrected pixels before and after, the DISPLAY pixels' rms).
//  Usage (rootandexact.sif): ./run_applytemplates_sat.sh <pixel> [image] [display pixels]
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
#include <TH1F.h>
#include <TBox.h>
#include <TLine.h>
#include <TLatex.h>
#include <TGaxis.h>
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
#include <cmath>
#include <cstdio>

namespace {
  const int    kPixels = 256, kSamples = 512, kPixelsPerSIAB = 16;
  const double kADCperPE = 24.1;
  const double DU = 2.5, UMIN = -2500, UMAX = 2800;                 // template grid, ns (buildtemplates_sat.C)
  const int    NB = (int)((UMAX - UMIN)/DU);
  const double kZoomFirstNs = -300, kZoomLastNs = 700;             // overlay pages, lower panels (pixeloverlays.C)
  const int    kOwnFirst = -2, kOwnLast = 5, kReadLast = 10;       // own-peak window, delay search (pixeloverlays.C)
  const double kMinOwnADC = 48, kRangeQuantile = 0.002;            // 2-PE cut, robust y range (pixeloverlays.C)
  const double kResFirst = -50, kResLast = 700;                    // ns after t_half: rms window (buildtemplates_sat.C)
  const double kQuadFirst = -150, kQuadLast = 800;                 // ns, quadrant page
  const int    kFloorFirst = 200, kFloorLast = 299, kFloorADC = 1, kEdgeSearch = 8;   // buildtemplates_sat.C
  const double kEarlyLightPE = 35;
  const double kFlatADC = 3;                                       // a channel with pedestal rms below this is flat: not corrected
  enum Cls { kPrimary = 0, kMate = 1, kQuad = 2, kOther = 3 };

  inline double Centre(int b){ return UMIN + (b + 0.5)*DU; }
  inline double Interp(const std::vector<double>& T, double u){
    const double x = (u - UMIN)/DU - 0.5; int b = (int)floor(x); const double f = x - b;
    if(b < 0) return T[0]; if(b >= NB - 1) return T[NB-1];
    return T[b]*(1-f) + T[b+1]*f;
  }
  double Mean(const std::vector<Int_t>& tr, int a, int b){ double s = 0; for(int k = a; k <= b; k++) s += tr[k]; return s/(b-a+1); }
  // a receivers' template file ("# u_ns P0 err_P0 P1 ...") into T[pixel] (applytemplates.C ReadGrid)
  bool ReadGrid(const char* fn, std::map<int, std::vector<double>>& T){
    std::ifstream in(fn); if(!in){ printf("ERROR: cannot open %s\n", fn); return false; }
    std::map<int,int> pixOfCol; std::string l; int row = 0;
    while(std::getline(in, l)){
      if(l.rfind("# u_ns", 0) == 0){ std::istringstream is(l.substr(1)); std::string tok; int col = 0;
        while(is >> tok){ if(col >= 1 && tok[0] == 'P') pixOfCol[col] = atoi(tok.c_str()+1); col++; } continue; }
      if(l.empty() || l[0] == '#') continue;
      std::istringstream is(l); std::vector<double> v; double x; while(is >> x) v.push_back(x);
      if(row >= NB || fabs(v[0] - Centre(row)) > 0.01){ printf("ERROR: %s row %d: u = %.2f, grid expects %.2f\n", fn, row, v[0], Centre(row)); return false; }
      for(auto& pc : pixOfCol){ auto& t = T[pc.second]; if(t.empty()) t.assign(NB, 0); t[row] = v[pc.first]; }
      row++;
    }
    if(row != NB){ printf("ERROR: %s has %d rows, the grid %d\n", fn, row, NB); return false; }
    return true;
  }
  struct AEvent {
    int num = 0; TString night; std::string file; long ev = 0; std::string sample;
    int runFile = 0, kfFile = -1; double thalfFile = 0, earlyFile = 0, rmsMAfile = 0, rmsMBfile = 0, rmsQAfile = 0, rmsQBfile = 0;   // events.txt
    int nFloor = 0, kf = -1, k0 = -1; double Aclip = 0, thalf = 0;                                                                 // here
    std::vector<short> raw; std::vector<float> ped, rms; std::vector<char> ok;
    inline double y(int c, int n) const { return ped[c] - raw[c*kSamples + n]; }
  };
  struct BgEvent { int num; TString night; std::string file; long ev; double A = 0; int k0 = -1, nFloor = 0; std::map<int, std::vector<float>> y; };
  void DrawSignalAxis(TH1F& frame, double xLeft, double labelSize){
    const double yLow = frame.GetMinimum(), yHigh = frame.GetMaximum();
    TGaxis* axis = new TGaxis(xLeft, yHigh, xLeft, yLow, -yHigh, -yLow, 510, "+");
    axis->SetLabelFont(42); axis->SetLabelSize(labelSize); axis->SetLabelOffset(0.012); axis->SetTickLength(0.02); axis->SetBit(kCanDelete); axis->Draw();
  }
  void Text(double x, double y, const char* s, double size, Color_t c = kBlack, int align = 11){
    TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(size); t->SetTextColor(c); t->SetTextFont(42); t->SetTextAlign(align); t->SetBit(kCanDelete); t->Draw();
  }
  TGraph* Line(const std::vector<double>& x, const std::vector<double>& y, Color_t c, int w, int style = 1){
    TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetLineColor(c); g->SetLineWidth(w); g->SetLineStyle(style); g->SetBit(kCanDelete); return g; }
  const Color_t kBefore = kBlack, kPred = kRed+1, kAfter = kMagenta+1;
  struct SumRow { int num = 0; TString night; long ev = 0; int run = 0, nCorr = 0;                 // one held-out event in heldout_summary.txt
                  double mB = 0, mA = 0, mN = 0, qB = 0, qA = 0, qN = 0, camB = 0, camA = 0, camO = 0; std::vector<double> dB, dA; };
}

void applytemplates_sat(int SOURCE = 157, int IMAGE = 0, const char* respdir = "response157sat",
                        const char* BGINDEX = "images157sat_all/index_build90.txt", const char* outdir = "applied157sat",
                        const char* DISPLAY = "156,201", int PEDFIRST = 150, int PEDLAST = 219, int PICKRUN = 2, int VERBOSE = 1,
                        int W0 = 230, int W1 = 250, const char* archive = rawpath::kArchive, int PAGES = 1)
{
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gStyle->SetPalette(kBird);
  int sx, sy; CameraBin(SOURCE, &sx, &sy);
  std::vector<int> cls(kPixels, kOther); std::vector<int> mates, quad;
  for(int p = 0; p < kPixels; p++){ int x, y; CameraBin(p, &x, &y);
    if(p == SOURCE) cls[p] = kPrimary; else if(p/kPixelsPerSIAB == SOURCE/kPixelsPerSIAB){ cls[p] = kMate; mates.push_back(p); }
    else if(x/8 == sx/8 && y/8 == sy/8){ cls[p] = kQuad; quad.push_back(p); } }
  std::vector<int> receivers = mates; receivers.insert(receivers.end(), quad.begin(), quad.end());

  // ---- 1. the event ----
  std::vector<AEvent> rows;
  { std::ifstream in(TString::Format("%s/events.txt", respdir).Data()); std::string l;
    while(std::getline(in, l)){
      if(l.empty() || l[0] == '#') continue;
      std::istringstream is(l); AEvent e; std::string night, why, earlyPix; double aclip, exc, zm, mm, zq, mq, nm, nq; int rej;
      if(!(is >> e.num >> night >> e.file >> e.ev >> e.sample >> e.runFile >> e.kfFile >> e.thalfFile >> aclip >> e.earlyFile >> earlyPix >> exc >> rej >> why
              >> zm >> mm >> zq >> mq >> e.rmsMBfile >> e.rmsMAfile >> nm >> e.rmsQBfile >> e.rmsQAfile >> nq)) continue;
      { std::string skip; if(is >> skip && skip == "flat_state") continue; }   // buildtemplates_sat.C FLATSKIP (2026-11-04): flagged, left out
      e.night = night; rows.push_back(e);
    } }
  // the events to do: IMAGE > 0 that image; IMAGE = 0 one by the pick rule; IMAGE < 0 every held-out event (your request
  // 2026-11-04: "all held out images to get the saturation applied"), the background read only once for all of them
  std::vector<AEvent> todo;
  if(IMAGE > 0){ for(auto& r : rows) if(r.num == IMAGE) todo.push_back(r); }
  else if(IMAGE == 0){
    std::vector<AEvent*> cand; for(auto& r : rows) if(r.sample == "heldout" && r.runFile == PICKRUN && r.earlyFile <= kEarlyLightPE) cand.push_back(&r);
    std::sort(cand.begin(), cand.end(), [](AEvent* a, AEvent* b){ return a->rmsMAfile < b->rmsMAfile; });
    if(!cand.empty()) todo.push_back(*cand[(cand.size() - 1)/2]);
    printf("pick: %zu held-out events with floor run %d and no mate above %.0f PE at the first/second floor sample:", cand.size(), PICKRUN, kEarlyLightPE);
    for(auto* c : cand) printf(" %04d(%.2f)", c->num, c->rmsMAfile); printf("  [mates rms after, PE]; median = image %04d\n", todo.empty() ? 0 : todo[0].num);
  }
  else { for(auto& r : rows) if(r.sample == "heldout") todo.push_back(r);
    std::sort(todo.begin(), todo.end(), [](const AEvent& a, const AEvent& b){ return a.num < b.num; });
    printf("all held-out events of %s/events.txt: %zu\n", respdir, todo.size()); }
  if(todo.empty()){ printf("ERROR: image %d not in %s/events.txt\n", IMAGE, respdir); return; }
  for(auto& e : todo) if(e.sample != "heldout"){ printf("ERROR: image %04d is a BUILD event (its night made the templates); choose a held-out one\n", e.num); return; }

  // ---- background (pixeloverlays.C's reading; DISPLAY pixels + source; floor run as COLOURBY 1) ----
  std::set<int> display; { std::stringstream ss(DISPLAY); std::string tok; while(std::getline(ss, tok, ',')) if(!tok.empty()) display.insert(atoi(tok.c_str())); }
  std::vector<BgEvent> bg;
  if(PAGES)
  { std::ifstream in(BGINDEX); std::string l;
    while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue;
      std::istringstream is(l); BgEvent e; std::string tree, src; int ch, imin, nother; double b, amp;
      if(!(is >> e.num >> e.file >> tree >> e.ev >> ch >> b >> amp >> imin >> nother) || ch != SOURCE) continue;
      if(is >> src) e.night = rawpath::nightOf(src.c_str()); bg.push_back(e); } }
  { std::vector<int> order(bg.size()); for(size_t k = 0; k < order.size(); k++) order[k] = k;
    std::sort(order.begin(), order.end(), [&](int a, int b){ return bg[a].file != bg[b].file ? bg[a].file < bg[b].file : bg[a].ev < bg[b].ev; });
    std::string openFile; TFile* f = nullptr; TTree* t = nullptr; IEvent* ev = nullptr; int missing = 0;
    for(int k : order){
      BgEvent& e = bg[k];
      if(e.file != openFile){
        if(ev){ delete ev; ev = nullptr; } if(f){ f->Close(); delete f; f = nullptr; } t = nullptr; openFile = "";
        f = TFile::Open(rawpath::resolve(e.file.c_str(), e.night, archive)); if(!f || f->IsZombie()){ f = nullptr; missing++; continue; }
        t = (TTree*)f->Get("Test"); if(!t){ f->Close(); delete f; f = nullptr; missing++; continue; }
        ev = new IEvent(); t->SetBranchAddress("Events", &ev); openFile = e.file;
      }
      if(!t) continue;
      t->GetEntry(e.ev);
      std::vector<int> want(display.begin(), display.end()); want.push_back(SOURCE);
      for(int c : want){
        std::vector<Int_t> tr = ev->GetSignalValue(c); if((int)tr.size() < kSamples) continue;
        const double ped = Mean(tr, PEDFIRST, PEDLAST); if(ped < 3000 || ped > 4100) continue;
        std::vector<float>& yy = e.y[c]; yy.resize(kSamples); for(int n = 0; n < kSamples; n++) yy[n] = tr[n] - ped;
        if(c == SOURCE) for(int n = kFloorFirst; n <= kFloorLast; n++) if(tr[n] <= kFloorADC) e.nFloor++;
      }
      if(!e.y.count(SOURCE)){ missing++; e.y.clear(); continue; }
      const float* yj = e.y[SOURCE].data(); e.k0 = std::min_element(yj+W0, yj+W1+1) - yj; e.A = -yj[e.k0];
    }
    if(ev) delete ev; if(f){ f->Close(); delete f; }
    printf("background: %zu events of P%d in %s, %d not readable\n", bg.size(), SOURCE, BGINDEX, missing); }


  // ---- every chosen event ----
  std::vector<SumRow> sumRows; std::vector<int> dispList(display.begin(), display.end());
  for(AEvent E : todo){
    printf("\n==== event: image %04d, night %s, %s E%ld, held-out; events.txt: floor run %d, first floor sample %d, t_half %.2f ns\n",
           E.num, E.night.Data(), E.file.c_str(), E.ev, E.runFile, E.kfFile, E.thalfFile);

    // ---- 2. raw traces, floor run, t_half ----
    { TFile* f = TFile::Open(rawpath::resolve(E.file.c_str(), E.night, archive));
      if(!f || f->IsZombie()){ printf("ERROR: cannot open %s\n", rawpath::resolve(E.file.c_str(), E.night, archive).Data()); continue; }
      TTree* t = (TTree*)f->Get("Test"); if(!t){ printf("ERROR: no Test tree\n"); continue; }
      IEvent* ev = new IEvent(); t->SetBranchAddress("Events", &ev); t->GetEntry(E.ev);
      E.raw.assign(kPixels*kSamples, 0); E.ped.assign(kPixels, 0); E.rms.assign(kPixels, 0); E.ok.assign(kPixels, 0);
      for(int c = 0; c < kPixels; c++){
        std::vector<Int_t> tr = ev->GetSignalValue(c); if((int)tr.size() < kSamples) continue;
        const double p = Mean(tr, PEDFIRST, PEDLAST); if(p < 3000 || p > 4100) continue;
        double s = 0; for(int n = PEDFIRST; n <= PEDLAST; n++) s += (tr[n]-p)*(tr[n]-p);
        E.ped[c] = p; E.rms[c] = sqrt(s/(PEDLAST-PEDFIRST+1)); E.ok[c] = 1;
        for(int n = 0; n < kSamples; n++) E.raw[c*kSamples+n] = tr[n];
      }
      delete ev; f->Close(); delete f; }
    if(!E.ok[SOURCE]){ printf("ERROR: P%d not readable in this event\n", SOURCE); continue; }
    { const short* rs = &E.raw[SOURCE*kSamples];
      for(int n = kFloorFirst; n <= kFloorLast; n++) if(rs[n] <= kFloorADC){ E.nFloor++; if(E.kf < 0) E.kf = n; }
      if(E.nFloor == 0){ printf("ERROR: no floor sample\n"); continue; }
      E.Aclip = E.ped[SOURCE] - *std::min_element(rs, rs + kSamples);
      const double L = 0.5*E.Aclip; int k = E.kf - 1; while(k > E.kf - kEdgeSearch && E.y(SOURCE, k) >= L) k--;
      if(E.y(SOURCE, k) >= L){ printf("ERROR: no rising edge\n"); continue; }
      E.thalf = 10.0*(k + (L - E.y(SOURCE, k))/(E.y(SOURCE, k+1) - E.y(SOURCE, k)));
      int k0 = W0; for(int n = W0; n <= W1; n++) if(E.y(SOURCE, n) > E.y(SOURCE, k0)) k0 = n; E.k0 = k0; }   // pixeloverlays.C's alignment sample (first lowest)
    printf("recomputed: floor run %d, first floor sample %d, t_half %.2f ns, A_clip %.1f ADC (%.1f PE), peak sample %d   [vs events.txt: run %s, t_half %+.3f ns]\n",
           E.nFloor, E.kf, E.thalf, E.Aclip, E.Aclip/kADCperPE, E.k0, E.nFloor == E.runFile ? "same" : "DIFFERENT", E.thalf - E.thalfFile);
    const int run = E.nFloor;
  
    // ---- 3. templates of the event's floor run, and which pixels have none ----
    std::map<int, std::vector<double>> C;
    const TString fAll = TString::Format("%s/templates_run%d_all_constant.txt", respdir, run);
    if(!ReadGrid(fAll, C)) continue;
    std::map<int, int> nEvents;
    { std::ifstream in(TString::Format("%s/proportionality.txt", respdir).Data()); std::string l;
      while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream is(l); int r, p, siab, x, y, n; std::string cl; double pk, er, u;
        if(is >> r >> p >> siab >> x >> y >> cl >> pk >> er >> u >> n && r == run) nEvents[p] = n; } }
    std::vector<int> noTemplate; for(int c : receivers) if(!nEvents.count(c) || nEvents[c] == 0) noTemplate.push_back(c);
    printf("templates: %s (floor run %d); %zu of %zu mates + quadrant pixels have no template (no event):", fAll.Data(), run, noTemplate.size(), receivers.size());
    for(int c : noTemplate) printf(" P%d", c); printf("\n");
    // flat channels (pedestal rms < kFlatADC): no signal to correct, so they are left alone. Correcting one only puts the
    // template into it (2026-11-04: image 0168, P134 P137 P193 P206 P212 at 0.8-1.5 ADC rms got ~2.4 PE of fake signal).
    // In the "20 flat channels" state (P6 P9 P38 P41 P65 P78 P84 P97 P110 P116 P134 P137 P166 P169 P193 P206 P212 P225
    // P238 P244) five of them are in P157's quadrant.
    std::vector<int> flat; for(int c : receivers) if(E.ok[c] && E.rms[c] < kFlatADC) flat.push_back(c);
    if(!flat.empty()){ printf("flat channels (pedestal rms < %.0f ADC), NOT corrected:", kFlatADC); for(int c : flat) printf(" P%d(%.1f)", c, E.rms[c]); printf("\n"); }

    // ---- 4. correction on the raw trace ----
    std::vector<double> z(kPixels*kSamples, 0), rawc(kPixels*kSamples, 0), pedc(kPixels, 0); std::vector<int> corrected(kPixels, 0);
    for(int c = 0; c < kPixels; c++){ for(int n = 0; n < kSamples; n++) rawc[c*kSamples+n] = E.raw[c*kSamples+n]; pedc[c] = E.ped[c]; }
    for(int c : receivers){
      if(!E.ok[c] || E.rms[c] < kFlatADC || !C.count(c) || std::find(noTemplate.begin(), noTemplate.end(), c) != noTemplate.end()) continue;
      corrected[c] = run;
      for(int n = 0; n < kSamples; n++){ const double zz = Interp(C[c], 10.0*n - E.thalf); z[c*kSamples+n] = zz; rawc[c*kSamples+n] = E.raw[c*kSamples+n] + zz; }
      double s = 0; for(int n = PEDFIRST; n <= PEDLAST; n++) s += rawc[c*kSamples+n]; pedc[c] = s/(PEDLAST-PEDFIRST+1);
    }
    auto yBefore = [&](int c, int n)->double{ return E.ped[c] - E.raw[c*kSamples+n]; };
    auto yAfter  = [&](int c, int n)->double{ return pedc[c] - rawc[c*kSamples+n]; };
  
    // ---- per-pixel comparison in u = -50..+700 ns after t_half ----
    struct Res { double rmsB = 0, rmsA = 0, maxB = 0, maxA = 0, zMax = 0, uzMax = 0, pedShift = 0; };
    std::vector<Res> R(kPixels);
    for(int c : receivers){
      if(!E.ok[c]) continue;
      Res& r = R[c]; int m = 0;
      for(int n = 0; n < kSamples; n++){ const double u = 10.0*n - E.thalf; if(u < kResFirst || u > kResLast) continue;
        const double b = yBefore(c, n), a = yAfter(c, n), zz = z[c*kSamples+n]; r.rmsB += b*b; r.rmsA += a*a; m++;
        if(fabs(b) > fabs(r.maxB)) r.maxB = b; if(fabs(a) > fabs(r.maxA)) r.maxA = a; if(fabs(zz) > fabs(r.zMax)){ r.zMax = zz; r.uzMax = u; } }
      r.rmsB = sqrt(r.rmsB/m); r.rmsA = sqrt(r.rmsA/m); r.pedShift = pedc[c] - E.ped[c];
      if(VERBOSE) printf("  P%3d %-4s %s: predicted z peak %+7.1f ADC at %+4.0f ns; pedestal shift %+5.1f ADC; rms %5.1f -> %5.1f ADC (noise %4.1f); largest |y| %+7.1f -> %+7.1f ADC\n",
                         c, cls[c] == kMate ? "mate" : "quad", corrected[c] ? Form("run %d", run) : "NOT corrected", r.zMax, r.uzMax, r.pedShift, r.rmsB, r.rmsA, E.rms[c], r.maxB, r.maxA);
    }
    for(int k = 0; k < 2; k++){
      const std::vector<int>& set = k == 0 ? mates : quad; double sb = 0, sa = 0, sn = 0; int m = 0;
      for(int c : set) if(E.ok[c] && corrected[c]){ sb += R[c].rmsB; sa += R[c].rmsA; sn += E.rms[c]; m++; }
      if(!m) continue;
      printf("%s (%d px corrected): mean rms in %+.0f..%+.0f ns after t_half %.1f -> %.1f ADC (%.2f -> %.2f PE); pedestal rms %.2f PE   [events.txt: %.2f -> %.2f PE]\n",
             k == 0 ? "SIAB mates" : "quadrant  ", m, kResFirst, kResLast, sb/m, sa/m, sb/m/kADCperPE, sa/m/kADCperPE, sn/m/kADCperPE,
             k == 0 ? E.rmsMBfile : E.rmsQBfile, k == 0 ? E.rmsMAfile : E.rmsQAfile);
    }
  
    // ---- files ----
    const TString dir = TString::Format("%s/image%04d", outdir, E.num); gSystem->mkdir(dir, kTRUE);
    auto md5of = [](const char* fn){ TString s = "unavailable"; if(TMD5* m = TMD5::FileChecksum(fn)){ s = m->AsString(); delete m; } return s; };
    const TString day = TDatime().AsSQLString();
    auto header = [&](FILE* o, const char* what){
      fprintf(o, "# %s\n", what);
      fprintf(o, "# applytemplates_sat.C, %s. Source P%d SATURATED. HELD-OUT image %04d (images%dsat_all numbering): night %s, %s, event %ld. Floor run %d, t_half %.2f ns, A_clip %.1f ADC (%.2f PE), peak sample %d.\n",
              day.Data(), SOURCE, E.num, SOURCE, E.night.Data(), E.file.c_str(), E.ev, run, E.thalf, E.Aclip, E.Aclip/kADCperPE, E.k0);
      fprintf(o, "# Templates (buildtemplates_sat.C): %s %s. Model z = C_%d(u), u = ns after t_half. Correction on the RAW trace: raw' = raw + z (ADC); pedestal = mean of samples %d-%d, taken again from raw'.\n",
              fAll.Data(), md5of(fAll).Data(), run, PEDFIRST, PEDLAST);
    };
    { FILE* o = fopen(dir + "/summary.txt", "w"); header(o, "Per pixel: prediction and the trace before and after the correction");
      fprintf(o, "# Window for rms and largest |y|: u = %+.0f..%+.0f ns after t_half. y = pedestal - trace. corrected = floor run of the template used, 0 = not corrected (no template).\n", kResFirst, kResLast);
      fprintf(o, "# pixel SIAB camera_x camera_y class corrected  z_peak_ADC z_peak_ns  pedestal_shift_ADC  noise_ADC  rms_before_ADC rms_after_ADC  maxabs_before_ADC maxabs_after_ADC  rms_before_PE rms_after_PE\n");
      for(int c : receivers){ int x, y; CameraBin(c, &x, &y);
        if(!E.ok[c]){ fprintf(o, "%d %d %d %d %s not_readable\n", c, c/kPixelsPerSIAB, x, y, cls[c] == kMate ? "SIAB_mate" : "quadrant"); continue; }
        const Res& r = R[c];
        fprintf(o, "%d %d %d %d %s %d  %.1f %.0f  %.2f  %.1f  %.1f %.1f  %.1f %.1f  %.2f %.2f\n", c, c/kPixelsPerSIAB, x, y, cls[c] == kMate ? "SIAB_mate" : "quadrant", corrected[c],
                r.zMax, r.uzMax, r.pedShift, E.rms[c], r.rmsB, r.rmsA, r.maxB, r.maxA, r.rmsB/kADCperPE, r.rmsA/kADCperPE); }
      fclose(o); }
    { FILE* o = fopen(dir + "/traces.txt", "w"); header(o, "Every sample of the quadrant's 64 channels: raw, predicted crosstalk z (signal polarity), corrected raw' = raw + z (ADC)");
      fprintf(o, "# n u_ns P%d_raw", SOURCE); for(int c : receivers) fprintf(o, " P%d_raw P%d_z P%d_corrected", c, c, c); fprintf(o, "\n");
      for(int n = 0; n < kSamples; n++){ fprintf(o, "%d %.2f %d", n, 10.0*n - E.thalf, E.raw[SOURCE*kSamples+n]);
        for(int c : receivers) fprintf(o, " %d %.2f %.2f", E.raw[c*kSamples+n], z[c*kSamples+n], rawc[c*kSamples+n]); fprintf(o, "\n"); }
      fclose(o); }
    // camera images' input, applytemplates.C's format; "case" column = the floor run of the template used (0 = not
    // corrected); the EVENT line carries floor_run= so cameraimages.C labels the page as saturated
    { FILE* o = fopen(dir + "/camera_pe.txt", "w"); header(o, "Every channel's PE before and after the correction, input of the camera images (cameraimages.C)");
      fprintf(o, "# EVENT image=%04d night=%s event=%ld source=%d A_PE=%.2f mates_case=0 window=%d-%d peak_sample=%d floor_run=%d\n", E.num, E.night.Data(), E.ev, SOURCE, E.Aclip/kADCperPE, W0, W1, E.k0, run);
      fprintf(o, "# PE = signal / %.1f ADC; signal = pedestal - trace, pedestal = mean of samples %d-%d (after: of the corrected trace). peak = largest signal in samples %d-%d; snap = signal at the primary's peak sample %d. camera x, y = CameraBin (sky up).\n",
              kADCperPE, PEDFIRST, PEDLAST, W0, W1, E.k0);
      fprintf(o, "# pixel SIAB camera_x camera_y class case readable  peak_before_PE peak_before_sample peak_after_PE peak_after_sample  snap_before_PE snap_after_PE\n");
      const char* cn[4] = {"primary", "SIAB_mate", "quadrant", "other"};
      for(int c = 0; c < kPixels; c++){ int x, y; CameraBin(c, &x, &y);
        if(!E.ok[c]){ fprintf(o, "%d %d %d %d %s %d 0  nan -1 nan -1  nan nan\n", c, c/kPixelsPerSIAB, x, y, cn[cls[c]], corrected[c]); continue; }
        int nb = W0, na = W0; for(int n = W0; n <= W1; n++){ if(yBefore(c, n) > yBefore(c, nb)) nb = n; if(yAfter(c, n) > yAfter(c, na)) na = n; }
        fprintf(o, "%d %d %d %d %s %d 1  %.3f %d %.3f %d  %.3f %.3f\n", c, c/kPixelsPerSIAB, x, y, cn[cls[c]], corrected[c],
                yBefore(c, nb)/kADCperPE, nb, yAfter(c, na)/kADCperPE, na, yBefore(c, E.k0)/kADCperPE, yAfter(c, E.k0)/kADCperPE); }
      fclose(o); }
  
    // PAGES (Phase 4, 2026-11-04; default 1 = unchanged): 0 = summary.txt, traces.txt, camera_pe.txt and heldout_summary.txt only,
    // no overlay pages, no quadrant page, and no background read (for the all-pixel batch)
    if(PAGES){
    // ---- overlay pages ----
    for(int p : display){
      if(cls[p] != kMate && cls[p] != kQuad){ printf("P%d is not a corrected class (mate or quadrant); skipped\n", p); continue; }
      if(!E.ok[p]){ printf("P%d not readable in the event; skipped\n", p); continue; }
      const TString refName = TString::Format("overlay_P%03d_normpeak.png", p);
      std::vector<BgEvent*> good; for(auto& e : bg) if(e.k0 >= 0) good.push_back(&e);
      std::sort(good.begin(), good.end(), [](BgEvent* a, BgEvent* b){ return a->nFloor != b->nFloor ? a->nFloor < b->nFloor : a->A < b->A; });   // long runs drawn last
      if(good.size() < 4){ printf("P%d: only %zu background events; skipped\n", p, good.size()); continue; }
      const double Vmin = good.front()->nFloor, Vmax = good.back()->nFloor;
      std::set<TString> nights; for(auto* e : good) nights.insert(e->night);
      const int nPal = TColor::GetNumberOfColors();
      auto colourOf = [&](double v){ int i = (int)((v - Vmin)/(Vmax - Vmin + 1e-9)*(nPal-1)); return TColor::GetColorPalette(std::max(0, std::min(nPal-1, i))); };
      int dMean = 0;
      { std::vector<double> num(kReadLast+1, 0);
        for(auto* e : good) if(e->y.count(p)) for(int d = 0; d <= kReadLast; d++) num[d] += e->A * -e->y[p][e->k0 + d];
        for(int d = 0; d <= kReadLast; d++) if(fabs(num[d]) > fabs(num[dMean])) dMean = d; }
      const int ownShift = std::max(0, dMean - 2), ownFirst = kOwnFirst + ownShift, ownLast = kOwnLast + ownShift;
      std::vector<BgEvent*> use; std::vector<double> scale; int tooSmall = 0;
      for(auto* e : good){ if(!e->y.count(p)) continue;
        double sc = 0; for(int n = e->k0 + ownFirst; n <= e->k0 + ownLast; n++) sc = std::max(sc, (double)-e->y[p][n]);
        if(sc < kMinOwnADC){ tooSmall++; continue; } use.push_back(e); scale.push_back(sc); }
      double evScale = 0; for(int n = E.k0 + ownFirst; n <= E.k0 + ownLast; n++) evScale = std::max(evScale, yBefore(p, n));
      if(evScale <= 0){ printf("P%d: the event's own peak is <= 0; skipped\n", p); continue; }
      printf("P%d: background = %s redrawn, %zu traces (%d below 2 PE left out); own-peak window %+d..%+d ns; event's own peak %.1f ADC (%.2f PE)%s\n",
             p, refName.Data(), use.size(), tooSmall, 10*ownFirst, 10*ownLast, evScale, evScale/kADCperPE, corrected[p] ? "" : "  (NOT corrected: no template)");
      TCanvas c("c", "over overlay", 1500, 1500);
      TPad head("head", "", 0, 0.915, 1, 1), full("full", "", 0, 0.67, 0.92, 0.915), zoom("zoom", "", 0, 0.335, 0.92, 0.67),
           alone("alone", "", 0, 0, 0.92, 0.335), bar("bar", "", 0.92, 0.335, 1, 0.915);
      head.Draw(); full.Draw(); zoom.Draw(); alone.Draw(); bar.Draw();
      bar.cd(); for(int i = 0; i < 100; i++){ TBox* b = new TBox(0.15, 0.08 + 0.84*i/100.0, 0.45, 0.08 + 0.84*(i+1)/100.0); b->SetFillColor(colourOf(Vmin + (Vmax-Vmin)*(i+0.5)/100)); b->SetLineWidth(0); b->SetBit(kCanDelete); b->Draw(); }
      for(int v = (int)Vmin; v <= (int)Vmax; v++){ const double fr = Vmax > Vmin ? (v - Vmin)/(Vmax - Vmin) : 0.5; Text(0.48, 0.08 + 0.84*std::min(0.97, std::max(0.0, fr)) - 0.008, Form("%d", v), 0.16); }
      Text(0.05, 0.95, "floor run", 0.17); Text(0.05, 0.93, "[samples]", 0.17);
      head.cd();
      int x, y; CameraBin(p, &x, &y);
      Text(0.01, 0.70, Form("P%d (SIAB %d, x %d y %d): %s. Background = overlays%dsat_build90 %s redrawn: %zu build events, %zu nights, primary SATURATED, %.0f-%.0f floor samples",
                            p, p/kPixelsPerSIAB, x, y, cls[p] == kMate ? "SIAB mate" : "other SIAB of the quadrant", SOURCE, refName.Data(), use.size(), nights.size(), Vmin, Vmax), 0.17);
      Text(0.01, 0.40, Form("Background: each trace / its own peak in %+d..%+d ns (= 1), %d below %.0f ADC left out; pedestal (samples %d-%d) subtracted first; aligned on P%d's peak sample",
                            10*ownFirst, 10*ownLast, tooSmall, kMinOwnADC, PEDFIRST, PEDLAST, SOURCE), 0.17, kBlue+2);
      Text(0.01, 0.09, Form("#bf{HELD-OUT image %04d} (%s E%ld), floor run %d.  #color[%d]{#bf{black: before}},  #color[%d]{#bf{red: predicted crosstalk}},  #color[%d]{#bf{magenta: after}}.  All three / before's own peak (%.0f ADC)",
                            E.num, E.night.Data(), E.ev, run, kBefore, kPred, kAfter, evScale), 0.17);
      for(int panel = 0; panel < 3; panel++){
        TPad& pd = panel == 0 ? full : panel == 1 ? zoom : alone; pd.cd(); pd.Clear(); pd.SetMargin(0.08, 0.02, panel == 0 ? 0.14 : 0.12, 0.03);
        const double x0 = panel == 0 ? -10.0*W1 : kZoomFirstNs, x1 = panel == 0 ? 10.0*(kSamples - W0) : kZoomLastNs;
        std::vector<double> ex, eb, ez, ea;
        for(int n = 0; n < kSamples; n++){ const double tns = 10.0*(n - E.k0); if(tns < x0 || tns > x1) continue;
          ex.push_back(tns); eb.push_back(-yBefore(p, n)/evScale); ez.push_back(-z[p*kSamples+n]/evScale); ea.push_back(-yAfter(p, n)/evScale); }
        double lo = 0, hi = 0;
        if(panel < 2){ std::vector<float> all;
          for(size_t u = 0; u < use.size(); u++) for(int n = 0; n < kSamples; n++){ const double tns = 10.0*(n - use[u]->k0); if(tns < x0 || tns > x1) continue; all.push_back(use[u]->y[p][n]/scale[u]); }
          std::sort(all.begin(), all.end());
          lo = std::min(0.0, (double)all[(size_t)(kRangeQuantile*all.size())]); hi = std::max(0.0, (double)all[(size_t)((1-kRangeQuantile)*(all.size()-1))]); }
        for(auto* v : {&eb, &ez, &ea}) for(double w : *v){ lo = std::min(lo, w); hi = std::max(hi, w); }
        const double span = std::max(hi - lo, 0.02);
        TH1F* fr = new TH1F(Form("fr%d_%d", p, panel), "", 10, x0, x1); fr->SetBit(kCanDelete);
        fr->SetMinimum(lo - 0.05*span); fr->SetMaximum(hi + (panel == 2 ? 0.22 : 0.05)*span);
        fr->GetXaxis()->SetTitle(Form("time after P%d's peak sample [ns]", SOURCE)); fr->GetYaxis()->SetTitle("signal / own peak");
        const double ls = panel == 0 ? 0.06 : 0.048;
        fr->GetXaxis()->SetTitleSize(ls); fr->GetXaxis()->SetLabelSize(ls); fr->GetYaxis()->SetTitleSize(ls); fr->GetYaxis()->SetTitleOffset(panel == 0 ? 0.6 : 0.75);
        fr->GetYaxis()->SetLabelOffset(999); fr->GetYaxis()->SetTickLength(0); fr->Draw("AXIS");
        std::vector<double> tx, ty;
        for(size_t u = 0; u < use.size() && panel < 2; u++){ BgEvent* e = use[u]; tx.clear(); ty.clear();
          for(int n = 0; n < kSamples; n++){ const double tns = 10.0*(n - e->k0); if(tns < x0 || tns > x1) continue; tx.push_back(tns); ty.push_back(e->y[p][n]/scale[u]); }
          Line(tx, ty, colourOf(e->nFloor), 1)->Draw("L"); }
        TLine* l0 = new TLine(x0, 0, x1, 0); l0->SetLineColor(kGray+2); l0->SetLineStyle(2); l0->SetBit(kCanDelete); l0->Draw();
        TLine* lt = new TLine(0, fr->GetMinimum(), 0, fr->GetMaximum()); lt->SetLineColor(kRed+1); lt->SetLineStyle(2); lt->SetBit(kCanDelete); lt->Draw();
        Line(ex, eb, kBefore, 3)->Draw("L"); Line(ex, ez, kPred, 3, 7)->Draw("L"); Line(ex, ea, kAfter, 3)->Draw("L");
        DrawSignalAxis(*fr, x0, ls);
        if(panel == 0) Text(0.09, 0.85, "whole read-out", 0.07);
        else if(panel == 1) Text(0.09, 0.91, Form("zoom, %g to +%g ns; dashed red vertical: P%d's peak sample (first floor sample)", kZoomFirstNs, kZoomLastNs, SOURCE), 0.048);
        else Text(0.09, 0.91, Form("image %04d alone: #color[%d]{before}, #color[%d]{predicted crosstalk}, #color[%d]{after}; / before's own peak (%.0f ADC = %.1f PE)",
                                   E.num, kBefore, kPred, kAfter, evScale, evScale/kADCperPE), 0.048);
      }
      c.SaveAs(dir + "/over_" + refName);
    }
  
    // ---- quadrant page ----
    { TCanvas c("cq", "quadrant", 2400, 2500);
      TPad hd("hd", "", 0, 0.955, 1, 1); hd.Draw(); hd.cd();
      Text(0.005, 0.58, Form("#bf{HELD-OUT image %04d} (%s E%ld): P%d SATURATED, floor run %d, A_clip %.1f PE, t_half %.2f ns. Quadrant of P%d, camera layout, sky up. Floor-run-%d templates; source not corrected (red = its run's mean trace)",
                             E.num, E.night.Data(), E.ev, SOURCE, run, E.Aclip/kADCperPE, E.thalf, SOURCE, run), 0.20);
      Text(0.005, 0.14, Form("Trace - pedestal [ADC] (pulse down), ns after P%d's peak sample. #color[%d]{#bf{black: before}}, #color[%d]{#bf{red: predicted crosstalk}}, #color[%d]{#bf{magenta: after}} (raw + z, new pedestal). Each panel: rms in %+.0f..%+.0f ns after t_half before #rightarrow after, n = noise, PE",
                             SOURCE, kBefore, kPred, kAfter, kResFirst, kResLast), 0.20);
      c.cd();
      std::vector<int> panelPix = receivers; panelPix.push_back(SOURCE);
      for(int p : panelPix){
        int x, y; CameraBin(p, &x, &y); const int qx = x - 8*(sx/8), qy = y - 8*(sy/8);
        c.cd();
        TPad* pd = new TPad(Form("q%d", p), "", qx/8.0, qy/8.0*0.955, (qx+1)/8.0, (qy+1)/8.0*0.955); pd->SetBit(kCanDelete);
        pd->SetMargin(0.17, 0.03, 0.11, 0.20); pd->Draw(); pd->cd();
        if(!E.ok[p]){ Text(0.3, 0.5, Form("P%d not readable", p), 0.09); continue; }
        std::vector<double> ex, eb, ez, ea;
        for(int n = 0; n < kSamples; n++){ const double tns = 10.0*(n - E.k0); if(tns < kQuadFirst || tns > kQuadLast) continue;
          ex.push_back(tns); eb.push_back(-yBefore(p, n));
          ez.push_back(p == SOURCE ? (C.count(SOURCE) ? -Interp(C[SOURCE], 10.0*n - E.thalf) : 0) : -z[p*kSamples+n]); ea.push_back(-yAfter(p, n)); }
        double lo = 0, hi = 0; for(auto* v : {&eb, &ez, &ea}) for(double w : *v){ lo = std::min(lo, w); hi = std::max(hi, w); }
        const double span = std::max(hi - lo, 20.0);
        TH1F* fr = new TH1F(Form("qf%d", p), "", 10, kQuadFirst, kQuadLast); fr->SetBit(kCanDelete);
        fr->SetMinimum(lo - 0.06*span); fr->SetMaximum(hi + 0.06*span);
        fr->GetXaxis()->SetLabelSize(0.07); fr->GetYaxis()->SetLabelSize(0.07); fr->GetXaxis()->SetNdivisions(505); fr->GetYaxis()->SetNdivisions(505); fr->Draw("AXIS");
        const Color_t frameCol = p == SOURCE ? kRed+1 : cls[p] == kMate ? kAzure+1 : kBlack;
        pd->SetFrameLineColor(frameCol); pd->SetFrameLineWidth(cls[p] == kQuad ? 1 : 3);
        TLine* l0 = new TLine(kQuadFirst, 0, kQuadLast, 0); l0->SetLineColor(kGray); l0->SetBit(kCanDelete); l0->Draw();
        Line(ex, eb, kBefore, 2)->Draw("L"); Line(ex, ez, kPred, 2, 7)->Draw("L");
        if(p != SOURCE) Line(ex, ea, kAfter, 2)->Draw("L");
        if(p == SOURCE){ Text(0.18, 0.89, Form("P%d PRIMARY", p), 0.085, frameCol); Text(0.18, 0.81, Form("floor run %d, not corrected", run), 0.07, frameCol); }
        else { Text(0.18, 0.89, Form("P%d %s%s", p, cls[p] == kMate ? "mate" : "quad", corrected[p] ? "" : ", NO template"), 0.085, frameCol);
               Text(0.18, 0.81, Form("%.2f #rightarrow %.2f PE  (n %.2f)", R[p].rmsB/kADCperPE, R[p].rmsA/kADCperPE, E.rms[p]/kADCperPE), 0.07, kMagenta+2); }
      }
      c.SaveAs(dir + "/quadrant.png"); }
    } // PAGES
    printf("wrote %s/: over_overlay_*.png, quadrant.png, summary.txt, traces.txt, camera_pe.txt\n", dir.Data());

    // one line of the summary over all chosen events
    { SumRow s; s.num = E.num; s.night = E.night; s.ev = E.ev; s.run = run;
      for(int k = 0; k < 2; k++){ const std::vector<int>& set = k == 0 ? mates : quad; double b = 0, a = 0, n = 0; int m = 0;
        for(int c : set) if(E.ok[c] && corrected[c]){ b += R[c].rmsB; a += R[c].rmsA; n += E.rms[c]; m++; }
        if(m){ (k ? s.qB : s.mB) = b/m/kADCperPE; (k ? s.qA : s.mA) = a/m/kADCperPE; (k ? s.qN : s.mN) = n/m/kADCperPE; } }
      double cb = 0, ca = 0, co = 0; int nc = 0, no = 0;
      for(int c = 0; c < kPixels; c++){ if(!E.ok[c] || c == SOURCE) continue;
        double pb = -1e9, pa = -1e9; for(int n = W0; n <= W1; n++){ pb = std::max(pb, yBefore(c, n)); pa = std::max(pa, yAfter(c, n)); }
        if(corrected[c]){ cb += pb; ca += pa; nc++; } else if(cls[c] == kOther){ co += pb; no++; } }
      s.nCorr = nc; s.camB = nc ? cb/nc/kADCperPE : 0; s.camA = nc ? ca/nc/kADCperPE : 0; s.camO = no ? co/no/kADCperPE : 0;
      for(int p : dispList){ s.dB.push_back(E.ok[p] ? R[p].rmsB/kADCperPE : NAN); s.dA.push_back(E.ok[p] ? R[p].rmsA/kADCperPE : NAN); }
      sumRows.push_back(s); }
  }

  // ---- summary over all chosen events (IMAGE < 0) ----
  if(IMAGE < 0 && !sumRows.empty()){
    FILE* o = fopen(TString::Format("%s/heldout_summary.txt", outdir), "w");
    fprintf(o, "# P%d SATURATED, every held-out event of %s/events.txt with its floor run's templates (applytemplates_sat.C, %s).\n", SOURCE, respdir, TDatime().AsSQLString());
    fprintf(o, "# rms in u = %+.0f..%+.0f ns after t_half, mean over the class's corrected pixels, PE; noise = mean pedestal rms. camera = largest signal in samples %d-%d (camera_pe.txt peak), mean over the corrected pixels; other = the 192 pixels of the other quadrants (not corrected)\n",
            kResFirst, kResLast, W0, W1);
    fprintf(o, "# image night event floor_run corrected mates_before mates_after mates_noise quad_before quad_after quad_noise camera_before camera_after camera_other");
    for(int p : dispList) fprintf(o, " P%d_before P%d_after", p, p); fprintf(o, "\n");
    SumRow m; int n = sumRows.size(); m.dB.assign(dispList.size(), 0); m.dA.assign(dispList.size(), 0);
    for(auto& s : sumRows){
      fprintf(o, "%04d %s %ld %d %d %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f", s.num, s.night.Data(), s.ev, s.run, s.nCorr, s.mB, s.mA, s.mN, s.qB, s.qA, s.qN, s.camB, s.camA, s.camO);
      for(size_t i = 0; i < dispList.size(); i++){ fprintf(o, " %.2f %.2f", s.dB[i], s.dA[i]); m.dB[i] += s.dB[i]/n; m.dA[i] += s.dA[i]/n; }
      fprintf(o, "\n");
      m.mB += s.mB/n; m.mA += s.mA/n; m.mN += s.mN/n; m.qB += s.qB/n; m.qA += s.qA/n; m.qN += s.qN/n; m.camB += s.camB/n; m.camA += s.camA/n; m.camO += s.camO/n;
    }
    fprintf(o, "# mean of the %d events: mates %.2f -> %.2f PE (noise %.2f), quadrant %.2f -> %.2f PE (noise %.2f), camera %.2f -> %.2f PE (other quadrants %.2f)", n, m.mB, m.mA, m.mN, m.qB, m.qA, m.qN, m.camB, m.camA, m.camO);
    for(size_t i = 0; i < dispList.size(); i++) fprintf(o, ", P%d %.2f -> %.2f", dispList[i], m.dB[i], m.dA[i]); fprintf(o, "\n");
    fclose(o);
    printf("\nall %d held-out events: mates %.2f -> %.2f PE (noise %.2f), quadrant %.2f -> %.2f PE (noise %.2f), camera (63 corrected, largest in %d-%d) %.2f -> %.2f PE, other quadrants %.2f PE",
           n, m.mB, m.mA, m.mN, m.qB, m.qA, m.qN, W0, W1, m.camB, m.camA, m.camO);
    for(size_t i = 0; i < dispList.size(); i++) printf(", P%d %.2f -> %.2f", dispList[i], m.dB[i], m.dA[i]); printf("\n");
    printf("wrote %s/heldout_summary.txt\n", outdir);
  }
}
