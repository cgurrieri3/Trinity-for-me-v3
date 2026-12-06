// =====================================================================================
//  pixeloverlays.C  (crosstalkremoval, new 2026-11-03)
//
//  Every pixel's response to one source pixel, event by event, for all 256 pixels of the camera.
//  Your request: "an overlay for each pixel including the primary, all traces overlaid, one plot for each pixel", and
//  "for the correlation plot each pixel in the camera (all 256) plotted individually against the primary amplitude,
//  as a new plot".
//
//  For every chosen image of the source pixel j (images<j>/index.txt from mergepulses.C) the raw event is read and EVERY
//  channel is pedestal-subtracted first: pedestal = MEAN of samples PEDFIRST..PEDLAST (150-219), the analysis note's
//  baseline (section 2). Times are relative to the PRIMARY's peak sample k0 (lowest sample of j in 230-250), never to a
//  pixel's own peak (note 3.4). A = pedestal - raw at k0 of the primary.
//
//  Output (<outdir>/):
//    overlays/overlay_PNNN.png  one per pixel, 0-255: all events' traces overlaid, coloured by the primary's amplitude.
//                               Upper panel the whole read-out, lower panel zoomed on -300..+700 ns. Drawn as in the
//                               image PNGs: the pulse goes down, and the y labels read the signal = pedestal - trace,
//                               0 at the pedestal and growing downwards.
//    correlation<j>_all256.png  NEW correlation plot: 256 panels in camera layout (CameraBin, sky up), each pixel's
//                               signal against A. Each pixel is read at its own delay d_i after the primary's peak: the
//                               delay (0..+10 samples) where its mean response R_i(d) = sum A z / sum A^2 (note eq. 3)
//                               is largest in size. d_i, the slope through the origin and r are printed on each panel.
//    correlation<j>_all256.txt  per pixel: camera x y, role, events, d_i, R_i(d_i), fits (origin, line, parabola), r
//    correlation<j>_all256_events.txt  per event: A, and every pixel's signal at its own d_i (columns zNNN_at_dD), which
//                               paircorrelation.C reads for any receiver (2026-11-03)
//  Options (2026-11-03, your request "for overlay_P156 and overlay_P157 a second version with the traces normalized to 1"):
//    PIXELS  comma list of pixels to draw ("" = all 256, the default). When given, only those overlays are drawn and the
//            256-panel correlation plot is skipped.
//    NORM    0 = ADC (default). 1 = every trace divided by the PRIMARY's amplitude A of its event (the note's
//            normalisation: the primary's peak is exactly 1, a receiver reads as crosstalk per unit A). 2 = every trace
//            divided by its OWN largest signal in -20..+50 ns of the primary's peak (shape only; for the primary the
//            same as 1). With NORM 2 a trace whose own peak is below kMinOwnADC is left out (counted in the header).
//            Files: overlay_PNNN_normA.png (1), overlay_PNNN_normpeak.png (2).
//    PIXELS = "none": no overlays, only the 256-panel correlation plot and its tables (2026-11-03, for P201).
//    NORM 2 window: -2..+5 samples of the primary's peak, shifted later by (d - 2) for a pixel whose mean response peaks
//            at d > 2 samples (P201: +8), so a late responder is normalised on its own response. d <= 2 (P156, P157):
//            unchanged, -2..+5.
//    AMIN_ADC, AMAX_ADC  (2026-11-03, your request: the 1500 ADC split also for the overlays) only events with
//            AMIN_ADC <= A < AMAX_ADC are drawn; the file name gets _Abelow<N>ADC or _Aabove<N>ADC. Defaults: all events.
//  COLOURBY (2026-11-03, for SATURATED sources, whose amplitude A is clipped at the floor and so the same for every event):
//            0 = colour by the primary's amplitude A (default, unchanged). 1 = colour by the primary's floor run, the
//            number of its samples at <= 1 ADC in 200-299 (the saturation length); the header then says "saturated".
//            COLOURBY 1 also colours the 256-panel correlation plot's points by floor run (2026-11-04, your request "for
//            the correlation plots add color based on how many railed bins there are"; floorruncolours.h, light green = 1
//            sample ... dark green = 4), written as correlation<j>_all256_byfloorrun.png so the grey one is kept. The
//            .txt tables are the same as before.
//  Usage (rootandexact.sif): ./run_pixeloverlays.sh <pixel> [index] [outdir]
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
#include <TF1.h>
#include <TBox.h>
#include <TLine.h>
#include <TLatex.h>
#include <TGaxis.h>
#include <TStyle.h>
#include <TColor.h>
#include <TSystem.h>
#include <TString.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <set>
#include <map>
#include <algorithm>
#include <cmath>
#include <cstdio>

// XTALK_FASTMARKERS (Phase 4, 2026-11-04; unset = unchanged): event points drawn as small square dots (marker style 7)
// instead of filled circles (style 20). ROOT's batch PNG renderer (libASImage) needs ~350x longer for filled circles:
// 256 panels x 1959 events took > 45 min for one page. run_allpixels.sh sets it for the all-pixel batch.
inline int PointStyle(){ static const int s = gSystem->Getenv("XTALK_FASTMARKERS") ? 7 : 20; return s; }

namespace {
  const int    kPixels = 256, kSamples = 512, kPixelsPerSIAB = 16;
  const double kADCperPE = 24.1;
  const double kZoomFirstNs = -300, kZoomLastNs = 700;   // lower overlay panel, ns after the primary's peak
  const int    kDelayFirst = -5, kDelayLast = 40;        // delays kept for the mean responses
  const int    kNDelays = kDelayLast - kDelayFirst + 1;
  const int    kReadFirst = 0, kReadLast = 10;           // where each pixel's read-out delay d_i is looked for
  const double kAmpMax = 4000;                           // ADC, x range of the correlation panels
  const int    kOwnFirst = -2, kOwnLast = 5;             // NORM 2: own peak searched in these samples of the primary's peak
  const double kMinOwnADC = 48;                          // NORM 2: traces whose own peak is below 2 PE are left out
  const double kRangeQuantile = 0.002;                   // NORM 1, 2: y range from the 0.2% and 99.8% quantiles

  struct OvEvent { int num; TString night; std::string file; long ev; double A = 0; int k0 = -1; int nFloor = 0;
                   std::vector<float> y; std::vector<char> ok; };   // y[c*kSamples+n] = raw - pedestal (pulse negative)

  double Mean(const std::vector<Int_t>& tr, int a, int b){ double s = 0; for(int k = a; k <= b; k++) s += tr[k]; return s/(b-a+1); }

  // y labels that read the signal (pedestal - trace) on a frame drawn as trace - pedestal (crosstalkimagepng.C)
  void DrawSignalAxis(TH1F& frame, double xLeft, double labelSize){
    const double yLow = frame.GetMinimum(), yHigh = frame.GetMaximum();
    TGaxis* axis = new TGaxis(xLeft, yHigh, xLeft, yLow, -yHigh, -yLow, 510, "+");
    axis->SetLabelFont(42); axis->SetLabelSize(labelSize); axis->SetLabelOffset(0.012); axis->SetTickLength(0.02);
    axis->SetBit(kCanDelete); axis->Draw();
  }
  void Text(double x, double y, const char* s, double size, Color_t c = kBlack, int align = 11){
    TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(size); t->SetTextColor(c); t->SetTextFont(42); t->SetTextAlign(align);
    t->SetBit(kCanDelete); t->Draw();
  }
  const char* Role(int c, int src){
    if(c == src) return "PRIMARY";
    if(c/kPixelsPerSIAB == src/kPixelsPerSIAB) return "SIAB mate";
    int sx, sy, x, y; CameraBin(src, &sx, &sy); CameraBin(c, &x, &y);
    if(abs(x-sx) <= 1 && abs(y-sy) <= 1) return "touching, other SIAB";
    return "other SIAB";
  }
  struct Fits { double k = 0, ek = 0, a = 0, ea = 0, b = 0, q = 0, eq = 0, r = 0; int n = 0; };
  Fits FitAll(const std::vector<double>& x, const std::vector<double>& y, TF1** fO, const char* tag){
    Fits F; F.n = x.size(); *fO = nullptr; if(F.n < 4) return F;
    double sxx = 0, sxy = 0; for(int i = 0; i < F.n; i++){ sxx += x[i]*x[i]; sxy += x[i]*y[i]; }
    double ss = 0; for(int i = 0; i < F.n; i++) ss += pow(y[i] - sxy/sxx*x[i], 2);
    const double sig = std::max(1e-6, sqrt(ss/(F.n-1)));
    TGraphErrors g(F.n); for(int i = 0; i < F.n; i++){ g.SetPoint(i, x[i], y[i]); g.SetPointError(i, 0, sig); }
    *fO = new TF1(Form("o_%s", tag), "[0]*x", 0, kAmpMax);
    TF1 l(Form("l_%s", tag), "[0]+[1]*x", 0, kAmpMax), q(Form("q_%s", tag), "[0]+[1]*x+[2]*x*x", 0, kAmpMax);
    g.Fit(*fO, "QN0"); g.Fit(&l, "QN0"); g.Fit(&q, "QN0");
    F.k = (*fO)->GetParameter(0); F.ek = (*fO)->GetParError(0); F.a = l.GetParameter(0); F.ea = l.GetParError(0); F.b = l.GetParameter(1);
    F.q = q.GetParameter(2); F.eq = q.GetParError(2); F.r = g.GetCorrelationFactor();
    return F;
  }
}

void pixeloverlays(int SOURCE = 157, const char* indexfile = "images157/index.txt", const char* outdir = "overlays157",
                   int PEDFIRST = 150, int PEDLAST = 219, int W0 = 230, int W1 = 250, const char* archive = rawpath::kArchive,
                   const char* PIXELS = "", int NORM = 0, double AMIN_ADC = 0, double AMAX_ADC = 1e9, int COLOURBY = 0)
{
  const bool ranged = AMIN_ADC > 0 || AMAX_ADC < 1e8;
  const TString rangeName = !ranged ? TString("") : AMIN_ADC > 0 ? TString::Format("_Aabove%.0fADC", AMIN_ADC) : TString::Format("_Abelow%.0fADC", AMAX_ADC);
  const TString rangeText = !ranged ? TString("") : AMIN_ADC > 0 ? TString::Format("  ONLY A >= %.0f ADC (%.0f PE).", AMIN_ADC, AMIN_ADC/24.1)
                                                                 : TString::Format("  ONLY A < %.0f ADC (%.0f PE).", AMAX_ADC, AMAX_ADC/24.1);
  const bool noOverlays = std::string(PIXELS) == "none";
  std::set<int> selected; if(!noOverlays){ std::stringstream ss(PIXELS); std::string tok; while(std::getline(ss, tok, ',')) if(!tok.empty()) selected.insert(atoi(tok.c_str())); }
  const char* normName[3] = {"", "_normA", "_normpeak"};
  const char* normAxis[3] = {"signal [ADC]", "signal / primary amplitude A", "signal / own peak"};
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gStyle->SetPalette(kBird);
  gSystem->mkdir(TString::Format("%s/overlays", outdir), kTRUE);

  // ---- the images ----
  // XTALK_OVERLAYCACHE (Phase 4, 2026-11-04; unset = unchanged): when several calls in ONE ROOT session use the same index,
  // source, pedestal window and archive (pixeloverlays_many.C), the raw events are read by the first call only and kept in
  // memory; the drawing never changes them. The reads from the krb5 NFS share were ~3 min each, 10 per pixel before.
  static std::map<std::string, std::vector<OvEvent>> sCache; static std::map<std::string, int> sMissing;
  const bool useCache = gSystem->Getenv("XTALK_OVERLAYCACHE") != nullptr;
  const std::string cacheKey = Form("%s|%d|%d|%d|%s", indexfile, SOURCE, PEDFIRST, PEDLAST, archive);
  const bool cached = useCache && sCache.count(cacheKey) > 0;
  std::vector<OvEvent> localEvents;
  std::vector<OvEvent>& events = useCache ? sCache[cacheKey] : localEvents;
  int missing = 0;
  if(!cached){
  { std::ifstream in(indexfile); std::string l;
    while(std::getline(in, l)){
      if(l.empty() || l[0] == '#') continue;
      std::istringstream is(l); OvEvent e; std::string tree, src; int ch, imin, nother; double b, amp;
      if(!(is >> e.num >> e.file >> tree >> e.ev >> ch >> b >> amp >> imin >> nother)) continue;
      if(ch != SOURCE) continue;
      if(is >> src) e.night = rawpath::nightOf(src.c_str());
      events.push_back(e);
    } }
  printf("%zu images of P%d in %s\n", events.size(), SOURCE, indexfile);

  // ---- read each event once (grouped by file), pedestal-subtract every channel ----
  std::vector<int> order(events.size()); for(size_t k = 0; k < order.size(); k++) order[k] = k;
  std::sort(order.begin(), order.end(), [&](int a, int b){ return events[a].file != events[b].file ? events[a].file < events[b].file : events[a].ev < events[b].ev; });
  std::string openFile; TFile* f = nullptr; TTree* t = nullptr; IEvent* ev = nullptr;
  for(int k : order){
    OvEvent& e = events[k];
    if(e.file != openFile){
      if(ev){ delete ev; ev = nullptr; } if(f){ f->Close(); delete f; f = nullptr; } t = nullptr; openFile = "";
      f = TFile::Open(rawpath::resolve(e.file.c_str(), e.night, archive));
      if(!f || f->IsZombie()){ f = nullptr; missing++; continue; }
      t = (TTree*)f->Get("Test"); if(!t){ f->Close(); delete f; f = nullptr; missing++; continue; }
      ev = new IEvent(); t->SetBranchAddress("Events", &ev); openFile = e.file;
    }
    if(!t) continue;
    t->GetEntry(e.ev);
    e.y.assign(kPixels*kSamples, 0); e.ok.assign(kPixels, 0);
    for(int c = 0; c < kPixels; c++){
      std::vector<Int_t> tr = ev->GetSignalValue(c);
      if((int)tr.size() < kSamples) continue;
      const double ped = Mean(tr, PEDFIRST, PEDLAST);
      if(ped < 3000 || ped > 4100) continue;                  // not a working channel in this event
      for(int n = 0; n < kSamples; n++) e.y[c*kSamples+n] = tr[n] - ped;
      e.ok[c] = 1;
      if(c == SOURCE) for(int n = 200; n <= 299; n++) if(tr[n] <= 1) e.nFloor++;   // COLOURBY 1: samples at the ADC floor
    }
    if(!e.ok[SOURCE]){ missing++; e.y.clear(); continue; }
    const float* yj = &e.y[SOURCE*kSamples];
    e.k0 = std::min_element(yj+W0, yj+W1+1) - yj;
    e.A = -yj[e.k0];
  }
  if(ev) delete ev; if(f){ f->Close(); delete f; }
  if(useCache) sMissing[cacheKey] = missing;
  } else { missing = sMissing[cacheKey]; printf("%zu images of P%d in %s (already read in this session: XTALK_OVERLAYCACHE)\n", events.size(), SOURCE, indexfile); }
  std::vector<OvEvent*> good; for(auto& e : events) if(e.k0 >= 0 && e.A >= AMIN_ADC && e.A < AMAX_ADC) good.push_back(&e);
  auto colourValue = [&](const OvEvent* e){ return COLOURBY == 1 ? (double)e->nFloor : e->A; };
  std::sort(good.begin(), good.end(), [&](OvEvent* a, OvEvent* b){ return colourValue(a) != colourValue(b) ? colourValue(a) < colourValue(b) : a->A < b->A; });   // bright traces drawn last, on top
  printf("read %zu events, %d not readable\n", good.size(), missing);
  if(good.size() < 4) return;
  double Amin = good.front()->A, Amax = good.back()->A;
  if(COLOURBY == 1){ Amin = 1e9; Amax = -1e9; for(auto* e : good){ Amin = std::min(Amin, e->A); Amax = std::max(Amax, e->A); } }   // sorted by floor run, not A
  const double Vmin = colourValue(good.front()), Vmax = colourValue(good.back());   // colour range (= Amin, Amax for COLOURBY 0)
  std::set<TString> nights; for(auto* e : good) nights.insert(e->night);
  const int nPal = TColor::GetNumberOfColors();
  auto colourOf = [&](double v){ int i = (int)((v - Vmin)/(Vmax - Vmin + 1e-9)*(nPal-1)); return TColor::GetColorPalette(std::max(0, std::min(nPal-1, i))); };

  // ---- 1. one overlay per pixel ----
  TCanvas c("c", "overlay", 1500, 1050);
  TPad head("head", "", 0, 0.92, 1, 1), full("full", "", 0, 0.58, 0.92, 0.92), zoom("zoom", "", 0, 0, 0.92, 0.58), bar("bar", "", 0.92, 0, 1, 0.92);
  head.Draw(); full.Draw(); zoom.Draw(); bar.Draw();
  // colour bar: the primary's amplitude
  bar.cd(); for(int i = 0; i < 100; i++){ TBox* b = new TBox(0.15, 0.08 + 0.84*i/100.0, 0.45, 0.08 + 0.84*(i+1)/100.0); b->SetFillColor(colourOf(Vmin + (Vmax-Vmin)*(i+0.5)/100)); b->SetLineWidth(0); b->Draw(); }
  if(COLOURBY == 1){                                            // integer floor-run lengths: one label per value
    for(int v = (int)Vmin; v <= (int)Vmax; v++){ const double fr = Vmax > Vmin ? (v - Vmin)/(Vmax - Vmin) : 0.5; Text(0.48, 0.08 + 0.84*std::min(0.97, std::max(0.0, fr)) - 0.008, Form("%d", v), 0.16); }
    Text(0.05, 0.95, "floor run", 0.17); Text(0.05, 0.93, "[samples]", 0.17);
  } else {
    for(int i = 0; i <= 5; i++){ const double A = Amin + (Amax-Amin)*i/5.0; Text(0.48, 0.08 + 0.84*i/5.0 - 0.008, Form("%.0f PE", A/kADCperPE), 0.16); }
    Text(0.05, 0.95, "primary", 0.17); Text(0.05, 0.93, "amplitude", 0.17);
  }
  for(int p = 0; p < kPixels && !noOverlays; p++){
    if(!selected.empty() && !selected.count(p)) continue;
    // NORM 2: this pixel's mean-response delay (largest |sum A z| in 0..+10 samples), to place its own-peak window
    int dMean = 0;
    if(NORM == 2 && p != SOURCE){ std::vector<double> num(kReadLast+1, 0);
      for(auto* e : good) if(e->ok[p]) for(int d = 0; d <= kReadLast; d++) num[d] += e->A * -e->y[p*kSamples + e->k0 + d];
      for(int d = 0; d <= kReadLast; d++) if(fabs(num[d]) > fabs(num[dMean])) dMean = d; }
    const int ownShift = std::max(0, dMean - 2), ownFirst = kOwnFirst + ownShift, ownLast = kOwnLast + ownShift;
    // normalisation of each event's trace of this pixel
    std::vector<OvEvent*> use; std::vector<double> scale; int tooSmall = 0;
    for(auto* e : good){
      if(!e->ok[p]) continue;
      double sc = 1;
      if(NORM == 1) sc = e->A;
      if(NORM == 2){ sc = 0; for(int n = e->k0 + ownFirst; n <= e->k0 + ownLast; n++) sc = std::max(sc, (double)-e->y[p*kSamples+n]);
                     if(sc < kMinOwnADC){ tooSmall++; continue; } }
      use.push_back(e); scale.push_back(sc);
    }
    head.cd(); head.Clear();
    int x, y; CameraBin(p, &x, &y);
    if(COLOURBY == 1)
      Text(0.01, 0.55, Form("P%d (SIAB %d, camera x %d y %d): %s.  %zu events of source P%d from %zu nights, primary SATURATED, %.0f-%.0f samples at the floor.%s",
                            p, p/kPixelsPerSIAB, x, y, Role(p, SOURCE), use.size(), SOURCE, nights.size(), Vmin, Vmax, rangeText.Data()),
           0.26, p == SOURCE ? kRed+1 : kBlack);
    else
    Text(0.01, 0.55, Form("P%d (SIAB %d, camera x %d y %d): %s.  %zu events of source P%d from %zu nights, primary %.0f-%.0f PE.%s",
                          p, p/kPixelsPerSIAB, x, y, Role(p, SOURCE), use.size(), SOURCE, nights.size(), Amin/kADCperPE, Amax/kADCperPE, rangeText.Data()),
         0.26, p == SOURCE ? kRed+1 : kBlack);
    if(NORM == 0)
      Text(0.01, 0.12, Form("Pedestal-subtracted first (mean of samples %d-%d); aligned on P%d's peak (t = 0); colour = P%d's %s; labels = pedestal - trace",
                            PEDFIRST, PEDLAST, SOURCE, SOURCE, COLOURBY == 1 ? "samples at the ADC floor" : "amplitude"), 0.23);
    else if(NORM == 1)
      Text(0.01, 0.12, Form("NORMALISED: each trace / P%d's amplitude A of its event (P%d's peak = 1). Pedestal-subtracted first (samples %d-%d); aligned on P%d's peak",
                            SOURCE, SOURCE, PEDFIRST, PEDLAST, SOURCE), 0.23, kBlue+2);
    else
      Text(0.01, 0.12, Form("NORMALISED: each trace / its own peak in %+d..%+d ns (= 1). %d traces with own peak < %.0f ADC left out. Pedestal (samples %d-%d) subtracted first",
                            10*ownFirst, 10*ownLast, tooSmall, kMinOwnADC, PEDFIRST, PEDLAST), 0.23, kBlue+2);
    for(int panel = 0; panel < 2; panel++){
      TPad& pd = panel == 0 ? full : zoom; pd.cd(); pd.Clear(); pd.SetMargin(0.08, 0.02, panel == 0 ? 0.14 : 0.10, 0.03);
      const double x0 = panel == 0 ? -10.0*W1 : kZoomFirstNs, x1 = panel == 0 ? 10.0*(kSamples - W0) : kZoomLastNs;
      double lo = 0, hi = 0; std::vector<float> all;
      for(size_t u = 0; u < use.size(); u++) for(int n = 0; n < kSamples; n++){ const double tns = 10.0*(n - use[u]->k0); if(tns < x0 || tns > x1) continue;
        const double v = use[u]->y[p*kSamples+n]/scale[u]; lo = std::min(lo, v); hi = std::max(hi, v); if(NORM > 0) all.push_back(v); }
      if(NORM > 0 && all.size() > 10){                         // robust range: a few noisy normalised traces must not set it
        std::sort(all.begin(), all.end());
        lo = std::min(0.0, (double)all[(size_t)(kRangeQuantile*all.size())]); hi = std::max(0.0, (double)all[(size_t)((1-kRangeQuantile)*(all.size()-1))]);
      }
      const double span = std::max(hi - lo, NORM > 0 ? 0.02 : 20.0);
      TH1F* fr = new TH1F(Form("fr%d_%d", p, panel), "", 10, x0, x1); fr->SetBit(kCanDelete);
      fr->SetMinimum(lo - 0.05*span); fr->SetMaximum(hi + 0.05*span);
      fr->GetXaxis()->SetTitle(Form("time after P%d's peak [ns]", SOURCE)); fr->GetYaxis()->SetTitle(normAxis[NORM]);
      const double ls = panel == 0 ? 0.06 : 0.04;
      fr->GetXaxis()->SetTitleSize(ls); fr->GetXaxis()->SetLabelSize(ls); fr->GetYaxis()->SetTitleSize(ls); fr->GetYaxis()->SetTitleOffset(panel == 0 ? 0.6 : 0.9);
      fr->GetYaxis()->SetLabelOffset(999); fr->GetYaxis()->SetTickLength(0);
      fr->Draw("AXIS");
      std::vector<double> tx(kSamples), ty(kSamples);
      for(size_t u = 0; u < use.size(); u++){
        OvEvent* e = use[u];
        int m = 0; for(int n = 0; n < kSamples; n++){ const double tns = 10.0*(n - e->k0); if(tns < x0 || tns > x1) continue; tx[m] = tns; ty[m] = e->y[p*kSamples+n]/scale[u]; m++; }
        TGraph* g = new TGraph(m, tx.data(), ty.data()); g->SetLineColor(colourOf(colourValue(e))); g->SetLineWidth(1); g->SetBit(kCanDelete); g->Draw("L");
      }
      TLine* l0 = new TLine(x0, 0, x1, 0); l0->SetLineColor(kGray+2); l0->SetLineStyle(2); l0->SetBit(kCanDelete); l0->Draw();
      TLine* lt = new TLine(0, fr->GetMinimum(), 0, fr->GetMaximum()); lt->SetLineColor(kRed+1); lt->SetLineStyle(2); lt->SetBit(kCanDelete); lt->Draw();
      DrawSignalAxis(*fr, x0, ls);
      if(panel == 0) Text(0.09, 0.85, "whole read-out", 0.07); else Text(0.09, 0.92, Form("zoom, %g to +%g ns; dashed red: P%d's peak", kZoomFirstNs, kZoomLastNs, SOURCE), 0.04);
    }
    c.SaveAs(TString::Format("%s/overlays/overlay_P%03d%s%s.png", outdir, p, normName[NORM], rangeName.Data()));
  }
  if(!selected.empty()) return;                                // a pixel list draws only those overlays
  std::vector<int> dOf(kPixels, -1);                            // each pixel's read-out delay, for the per-event table

  // ---- 2. correlation of every pixel with the primary amplitude ----
  FILE* tab = fopen(TString::Format("%s/correlation%d_all256.txt", outdir, SOURCE), "w");
  fprintf(tab, "# P%d: every pixel's signal against the primary amplitude A (pixeloverlays.C). Pedestal = mean of samples %d-%d, subtracted first.\n", SOURCE, PEDFIRST, PEDLAST);
  fprintf(tab, "# Each pixel read at delay d (samples after the primary's peak, 0..+%d) where |R(d)| = |sum A z / sum A^2| is largest. %zu events, %zu nights.\n", kReadLast, good.size(), nights.size());
  fprintf(tab, "# pixel camera_x camera_y role events d R_at_d slope_origin err line_intercept_ADC err line_slope curvature_per_ADC err r\n");
  TCanvas cc("cc", "correlation", 3200, 3300);
  TPad ch("ch", "", 0, 0.97, 1, 1); ch.Draw(); ch.cd();
  Text(0.005, 0.55, Form("P%d: each pixel's signal (pedestal - trace, ADC; pedestal = mean of samples %d-%d) at its own delay d after P%d's peak (y), against P%d's amplitude A (x, 0-%.0f ADC = 0-%.0f PE)",
                         SOURCE, PEDFIRST, PEDLAST, SOURCE, SOURCE, kAmpMax, kAmpMax/kADCperPE), 0.25);
  Text(0.005, 0.12, Form("%zu events, %zu nights. Camera layout, sky up. Red frame: the primary; thick blue: its SIAB. Blue line: fit through the origin, slope k; r = correlation%s",
                         good.size(), nights.size(), COLOURBY == 1 ? TString::Format(".  Points coloured by P%d's samples at the ADC floor:", SOURCE).Data() : ""), 0.25);
  if(COLOURBY == 1){                                            // colour key, one coloured label per floor run
    std::map<int, int> nRun; for(auto* e : good) nRun[e->nFloor]++;
    double kx = 0.735; for(auto& kv : nRun){ Text(kx, 0.12, Form("%d (%d ev.)", kv.first, kv.second), 0.25, FloorRunColour(kv.first)); kx += 0.06; }
  }
  cc.cd();
  for(int p = 0; p < kPixels; p++){
    int x, y; CameraBin(p, &x, &y);
    cc.cd();
    TPad* pd = new TPad(Form("cp%d", p), "", x/16.0, y/16.0*0.97, (x+1)/16.0, (y+1)/16.0*0.97); pd->SetBit(kCanDelete);
    pd->SetMargin(0.17, 0.03, 0.12, 0.26); pd->Draw(); pd->cd();
    // mean response and this pixel's delay
    std::vector<double> num(kNDelays, 0); double den = 0;
    for(auto* e : good) if(e->ok[p]){ for(int i = 0; i < kNDelays; i++) num[i] += e->A * -e->y[p*kSamples + e->k0 + kDelayFirst + i]; den += e->A*e->A; }
    int d = 0; if(p != SOURCE){ for(int dd = kReadFirst; dd <= kReadLast; dd++) if(fabs(num[dd-kDelayFirst]) > fabs(num[d-kDelayFirst])) d = dd; }
    std::vector<double> xs, ys;
    dOf[p] = d;
    for(auto* e : good) if(e->ok[p]){ xs.push_back(e->A); ys.push_back(-e->y[p*kSamples + e->k0 + d]); }
    if(xs.size() < 4){ Text(0.3, 0.5, Form("P%d: no data", p), 0.1); fprintf(tab, "%d %d %d \"%s\" %zu nan\n", p, x, y, Role(p, SOURCE), xs.size()); continue; }
    TF1* o; Fits F = FitAll(xs, ys, &o, Form("p%d", p));
    double lo = *std::min_element(ys.begin(), ys.end()), hi = *std::max_element(ys.begin(), ys.end());
    if(lo > 0) lo = 0; if(hi < 0) hi = 0; const double span = std::max(hi - lo, 10.0);
    TH1F* fr = new TH1F(Form("cfr%d", p), "", 10, 0, kAmpMax); fr->SetBit(kCanDelete);
    fr->SetMinimum(lo - 0.08*span); fr->SetMaximum(hi + 0.08*span);
    fr->GetXaxis()->SetLabelSize(0.075); fr->GetYaxis()->SetLabelSize(0.075); fr->GetXaxis()->SetNdivisions(504); fr->GetYaxis()->SetNdivisions(505);
    fr->Draw("AXIS");
    const Color_t frameCol = p == SOURCE ? kRed+1 : (p/kPixelsPerSIAB == SOURCE/kPixelsPerSIAB ? kAzure+1 : kBlack);
    pd->SetFrameLineColor(frameCol); pd->SetFrameLineWidth(p/kPixelsPerSIAB == SOURCE/kPixelsPerSIAB ? 3 : 1);
    if(COLOURBY != 1){
      TGraph* g = new TGraph(xs.size(), xs.data(), ys.data()); g->SetMarkerStyle(PointStyle()); g->SetMarkerSize(0.35); g->SetMarkerColor(kGray+2); g->SetBit(kCanDelete); g->Draw("P");
    } else {                                                    // COLOURBY 1: one graph per floor run, short runs first
      std::map<int, std::pair<std::vector<double>, std::vector<double>>> byRun; size_t k = 0;
      for(auto* e : good) if(e->ok[p]){ byRun[e->nFloor].first.push_back(xs[k]); byRun[e->nFloor].second.push_back(ys[k]); k++; }
      for(auto& kv : byRun){ TGraph* g = new TGraph(kv.second.first.size(), kv.second.first.data(), kv.second.second.data());
        g->SetMarkerStyle(PointStyle()); g->SetMarkerSize(0.35); g->SetMarkerColor(FloorRunColour(kv.first)); g->SetBit(kCanDelete); g->Draw("P"); }
    }
    TLine* l0 = new TLine(0, 0, kAmpMax, 0); l0->SetLineColor(kGray); l0->SetBit(kCanDelete); l0->Draw();
    o->SetLineColor(kBlue+1); o->SetLineWidth(1); o->SetBit(kCanDelete); o->Draw("SAME");
    Text(0.18, 0.89, Form("P%d  d=+%d", p, d), 0.095, frameCol);
    Text(0.18, 0.78, Form("k=%.3f  r=%.2f", F.k, F.r), 0.085, kBlue+1);
    fprintf(tab, "%d %d %d \"%s\" %zu %d %.4f %.4f %.4f %.1f %.1f %.4f %.3e %.3e %.3f\n", p, x, y, Role(p, SOURCE), xs.size(), d,
            den > 0 ? num[d-kDelayFirst]/den : 0, F.k, F.ek, F.a, F.ea, F.b, F.q, F.eq, F.r);
  }
  fclose(tab);
  { FILE* ev = fopen(TString::Format("%s/correlation%d_all256_events.txt", outdir, SOURCE), "w");
    fprintf(ev, "# P%d: every pixel's signal (pedestal - trace, ADC) at its own delay d after P%d's peak, per event (pixeloverlays.C). Pedestal = mean of samples %d-%d.\n", SOURCE, SOURCE, PEDFIRST, PEDLAST);
    fprintf(ev, "# image night file event A_ADC A_PE peak_sample");
    for(int p = 0; p < kPixels; p++) fprintf(ev, " z%d_at_d%d", p, std::max(0, dOf[p]));
    fprintf(ev, "\n");
    for(auto* e : good){
      fprintf(ev, "%04d %s %s %ld %.1f %.2f %d", e->num, e->night.Data(), e->file.c_str(), e->ev, e->A, e->A/kADCperPE, e->k0);
      for(int p = 0; p < kPixels; p++){ if(!e->ok[p] || dOf[p] < 0) fprintf(ev, " nan"); else fprintf(ev, " %.1f", -e->y[p*kSamples + e->k0 + dOf[p]]); }
      fprintf(ev, "\n");
    }
    fclose(ev); }
  cc.SaveAs(TString::Format("%s/correlation%d_all256%s.png", outdir, SOURCE, COLOURBY == 1 ? "_byfloorrun" : ""));
  printf("wrote %s/overlays/overlay_P000..255.png, %s/correlation%d_all256%s.png and .txt\n", outdir, outdir, SOURCE, COLOURBY == 1 ? "_byfloorrun" : "");
}
