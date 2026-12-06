// =====================================================================================
//  receivertemplates.C  (crosstalkremoval, new 2026-11-05)  -- every template a pixel RECEIVES, one page per pixel
//
//  The library (library/CrosstalkTemplates_v1.root, packtemplates.C) is stored per SOURCE pixel. This macro turns it
//  around: for a receiver pixel R it draws the template of every other pixel S of R's 8x8 quadrant when S is the primary
//  (the source). That is 63 sources per receiver: 15 in R's SIAB and 48 in the rest of the quadrant (green). The SIAB
//  sources that touch R on the camera (8 neighbours, diagonals included; P0 -> 1, 4, 5) are purple, the other SIAB ones
//  blue (2026-11-05, user). A touching pixel in another SIAB stays green.
//  Values are read from the library, not recomputed (the same numbers as library/PrimaryPixel<S>/templates/P<R>.txt).
//
//  Nine pages per receiver, one plot per page (2026-11-05, user: finer resolution; the first 4 x 2 grid page is kept as
//  receiverpages/ReceiverTemplates_P157_grid.pdf; 7-page version = receivertemplates.C.bak20261105_7pages):
//    1 every same-SIAB-source template, all 6 cases overlaid | 2 the same for same-quadrant other-SIAB sources |
//    3 camera map (sky up) + notes | 4 unsaturated, A < 1500 ADC | 5 unsaturated, A >= 1500 ADC | 6-9 saturated floor runs 1-4
//  Unsaturated linear cases (mates_low, quadrant: T per ADC of A) are drawn as z = A T at a fixed A (A_LOW = 1000 ADC in
//  the A < 1500 panel, A_HIGH = 1500 ADC for the quadrant in the A >= 1500 panel); mates_high and the saturated runs are
//  constants C in ADC, drawn as they are. y axis in ADC counts (2026-11-05, user; was PE left + ADC right).
//  Pairs flagged low_statistics in the library's pairs tree (saturated run with < 10 build events) are dashed.
//  A missing object (a saturated run without build events for that source) is counted and listed in the notes tile.
//
//  Quadrant and SIAB from IPlotTools::FindBin (ACCESS.md: CameraBin x/8 and y/8 equal; SIAB = pixel/16). The map is drawn
//  sky up like CameraBin (TimeWalkCleaning/CameraOrientation.h: both axes 15 - bin).
//
//  Usage (rootandexact.sif, from ~/crosstalkremoval):
//    root -l -b -q 'receivertemplates.C+("library/CrosstalkTemplates_v1.root","157","receiverpages/ReceiverTemplates_P157.pdf","receiverpages/png")'
//    PIXELS: "157", "0-255", "all", or a comma list "157,181". PNGDIR "" = no PNGs; else Receiver_P<RRR>_<page 0-8>.png.
//  Diagnostics (switchable): XTALK_VERBOSE=1 prints, per receiver and panel, every source with its peak |z| in ADC (and PE = ADC / 24.1).
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IPlotTools.h"
#include <TFile.h>
#include <TH1F.h>
#include <TH2F.h>
#include <TTree.h>
#include <TCanvas.h>
#include <TPad.h>
#include <TGraph.h>
#include <TGaxis.h>
#include <TLine.h>
#include <TBox.h>
#include <TLatex.h>
#include <TLegend.h>
#include <TStyle.h>
#include <TSystem.h>
#include <TString.h>
#include <TStopwatch.h>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace rt {
  const double kUMin = -2500, kDU = 2.5; const int kNBins = 2120;      // library grid (CrosstalkTemplates.h:39)
  const double kULo = -150, kUHi = 800;                               // drawn range, as maketemplatefiles.C's pages
  const double kADCperPE = 24.1;
  const double A_LOW = 1000, A_HIGH = 1500;                           // ADC; 1500 = the mates split (CrosstalkTemplates.h:40)
  const int kNCases = 7;
  const int kPagesPerRcv = 9;                                         // pages per receiver (see the header)
  const char* kCase[kNCases] = {"mates_low", "mates_high", "quadrant", "sat_run1", "sat_run2", "sat_run3", "sat_run4"};
  const int kColSIAB = ::kBlue + 1, kColQuad = ::kGreen + 2;   // same SIAB blue, same quadrant green
  const int kColTouch = ::kMagenta + 2;                         // same SIAB and touching the receiver: purple
  const int kB0 = (int)std::floor((kULo - kUMin)/kDU), kB1 = (int)std::ceil((kUHi - kUMin)/kDU);   // bins kept

  struct Cell { int x, y; };
  Cell Bin(int p){ int x, y; IPlotTools::FindBin(p, &x, &y); return {x, y}; }                // raw layout
  Cell SkyUp(int p){ Cell c = Bin(p); return {15 - c.x, 15 - c.y}; }                          // CameraBin, ImagesSkyUp
  int Quadrant(int p){ Cell c = Bin(p); return (c.y/8)*2 + c.x/8; }
  bool Touching(int a, int b){ Cell p = Bin(a), q = Bin(b); return std::max(std::abs(p.x - q.x), std::abs(p.y - q.y)) == 1; }   // 8 neighbours

  // one source's templates: receiver -> values on the kept bins, per case (empty map = object absent)
  struct SourceData { std::map<int, std::vector<float>> rows[kNCases]; bool present[kNCases] = {}; };

  void LoadSource(TFile* f, int s, SourceData& d){
    for(int c = 0; c < kNCases; c++){
      TH2F* h = (TH2F*)f->Get(Form("P%03d/%s", s, kCase[c])); if(!h) continue;
      d.present[c] = true;
      for(int r = 1; r <= h->GetNbinsY(); r++){
        const int rcv = atoi(h->GetYaxis()->GetBinLabel(r) + 1);                              // "P176" -> 176
        std::vector<float> v; v.reserve(kB1 - kB0);
        for(int b = kB0; b < kB1; b++) v.push_back(h->GetBinContent(b + 1, r));
        d.rows[c][rcv] = std::move(v); }
      delete h; } }

  std::vector<int> ParsePixels(const std::string& s){
    std::vector<int> out;
    if(s == "all"){ for(int p = 0; p < 256; p++) out.push_back(p); return out; }
    size_t i = 0;
    while(i <= s.size()){
      size_t j = s.find(',', i); if(j == std::string::npos) j = s.size();
      std::string t = s.substr(i, j - i); size_t d = t.find('-');
      if(!t.empty()){ if(d == std::string::npos) out.push_back(atoi(t.c_str()));
        else for(int p = atoi(t.substr(0, d).c_str()); p <= atoi(t.substr(d + 1).c_str()); p++) out.push_back(p); }
      i = j + 1; }
    return out; }

  struct Curve { int source; bool mate; bool touch; bool lowStat; std::vector<double> y; };   // y in ADC counts on the kept bins
}

void receivertemplates(const char* libPath = "library/CrosstalkTemplates_v1.root", const char* pixelsArg = "157",
                       const char* outPdf = "receiverpages/ReceiverTemplates_P157.pdf", const char* pngDir = "")
{
  using namespace rt;
  const bool verbose = gSystem->Getenv("XTALK_VERBOSE") && atoi(gSystem->Getenv("XTALK_VERBOSE")) > 0;
  TStopwatch sw;
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gStyle->SetLineScalePS(1.2); gStyle->SetGridColor(kGray); gStyle->SetGridStyle(3);
  TGaxis::SetMaxDigits(4);

  TFile* f = TFile::Open(libPath, "READ");
  if(!f || f->IsZombie()){ printf("receivertemplates: cannot open %s\n", libPath); return; }

  // low_statistics flags: (source, case, receiver)
  std::set<long> lowStat;
  auto key = [](int s, int c, int r){ return (long)s*100000 + c*1000 + r; };
  if(auto* t = (TTree*)f->Get("pairs")){
    int src, cs, rcv, low; t->SetBranchAddress("source", &src); t->SetBranchAddress("case", &cs);
    t->SetBranchAddress("receiver", &rcv); t->SetBranchAddress("low_statistics", &low);
    for(Long64_t i = 0; i < t->GetEntries(); i++){ t->GetEntry(i); if(low) lowStat.insert(key(src, cs, rcv)); } }

  std::vector<int> pixels = ParsePixels(pixelsArg);
  // load every source of the requested receivers' quadrants once (only the drawn bins are kept: ~0.5 MB per source)
  std::map<int, SourceData> data;
  for(int p : pixels){ const int q = Quadrant(p); for(int s = 0; s < 256; s++) if(Quadrant(s) == q && !data.count(s)) LoadSource(f, s, data[s]); }
  if(verbose) printf("receivertemplates: %zu sources loaded (%.1f s)\n", data.size(), sw.RealTime()), sw.Continue();

  if(strlen(pngDir)) gSystem->mkdir(pngDir, kTRUE);
  gSystem->mkdir(gSystem->GetDirName(outPdf), kTRUE);
  TCanvas cv("cv", "receiver templates", 2400, 1500);
  int page = 0; const int nPages = kPagesPerRcv*(int)pixels.size();

  {
    for(int R : pixels){
      const int q = Quadrant(R);
      std::vector<int> sources; for(int s = 0; s < 256; s++) if(s != R && Quadrant(s) == q) sources.push_back(s);
      const int nMates = (int)std::count_if(sources.begin(), sources.end(), [&](int s){ return s/16 == R/16; });
      const int nTouch = (int)std::count_if(sources.begin(), sources.end(), [&](int s){ return s/16 == R/16 && Touching(s, R); });

      // the six panels: which case a mate source and a quadrant source use, and the A that multiplies a linear case
      struct Panel { TString title; const char* xt;   // TString: Form()'s shared buffer is overwritten by later Form calls
                      int caseMate, caseQuad; double aMate, aQuad; };
      Panel panels[6] = {
        {Form("Unsaturated source, A < 1500 ADC|SIAB and quadrant drawn at A = %.0f ADC (%.1f PE)", A_LOW, A_LOW/kADCperPE), "u = t - t_{0} [ns]", 0, 2, A_LOW, A_LOW},
        {Form("Unsaturated source, A #geq 1500 ADC|SIAB constant, quadrant drawn at A = %.0f ADC (%.1f PE)", A_HIGH, A_HIGH/kADCperPE), "u = t - t_{0} [ns]", 1, 2, 1, A_HIGH},
        {"Saturated source, floor run 1 (1 sample at the floor)", "u = t - t_{half} [ns]", 3, 3, 1, 1},
        {"Saturated source, floor run 2 (2 samples at the floor)", "u = t - t_{half} [ns]", 4, 4, 1, 1},
        {"Saturated source, floor run 3 (3 samples at the floor)", "u = t - t_{half} [ns]", 5, 5, 1, 1},
        {"Saturated source, floor run 4 (4 samples at the floor)", "u = t - t_{half} [ns]", 6, 6, 1, 1}};

      std::vector<Curve> curves[6]; std::vector<int> missing[6]; int nLow[6] = {};
      for(int ip = 0; ip < 6; ip++){
        for(int s : sources){
          const bool mate = s/16 == R/16; const int c = mate ? panels[ip].caseMate : panels[ip].caseQuad;
          const double a = mate ? panels[ip].aMate : panels[ip].aQuad;
          auto it = data[s].rows[c].find(R);
          if(!data[s].present[c] || it == data[s].rows[c].end()){ missing[ip].push_back(s); continue; }
          Curve cu{s, mate, mate && Touching(s, R), lowStat.count(key(s, c, R)) > 0, {}};
          for(float v : it->second) cu.y.push_back(a*v);                               // ADC counts
          if(cu.lowStat) nLow[ip]++;
          curves[ip].push_back(std::move(cu)); }
        if(verbose){ printf("  P%d panel %d (%s/%s): %zu curves, %zu missing, %d low_statistics\n", R, ip, kCase[panels[ip].caseMate],
                            kCase[panels[ip].caseQuad], curves[ip].size(), missing[ip].size(), nLow[ip]);
          for(auto& cu : curves[ip]){ double m = 0; for(double v : cu.y) m = std::max(m, std::fabs(v));
            printf("    S%-3d %s%s peak|z| %.1f ADC (%.2f PE)\n", cu.source, cu.touch ? "touching" : (cu.mate ? "SIAB    " : "quadrant"), cu.lowStat ? " low" : "    ", m, m/kADCperPE); } }
      }

      // y ranges: each unsaturated panel its own, the four saturated panels one shared range
      double lo[6], hi[6];
      for(int ip = 0; ip < 6; ip++){ lo[ip] = 0; hi[ip] = 0;
        for(auto& cu : curves[ip]) for(double v : cu.y){ lo[ip] = std::min(lo[ip], v); hi[ip] = std::max(hi[ip], v); } }
      double slo = 0, shi = 0; for(int ip = 2; ip < 6; ip++){ slo = std::min(slo, lo[ip]); shi = std::max(shi, hi[ip]); }
      for(int ip = 2; ip < 6; ip++){ lo[ip] = slo; hi[ip] = shi; }

      // ---- one plot per page (2026-11-05, user): 1 every SIAB template overlaid | 2 every quadrant template overlaid |
      //      3 camera map + notes | 4-9 the six template panels
      const char* pageName[kPagesPerRcv] = {"all SIAB templates", "all quadrant templates", "camera map and notes",
                                 "unsaturated A < 1500 ADC", "unsaturated A >= 1500 ADC",
                                 "saturated floor run 1", "saturated floor run 2", "saturated floor run 3", "saturated floor run 4"};
      auto beginPage = [&](const TString& title){
        cv.Clear(); cv.cd();
        TLatex head; head.SetNDC(); head.SetTextFont(42); head.SetTextSize(0.026);
        head.DrawLatex(0.012, 0.962, title);
        TLatex foot; foot.SetNDC(); foot.SetTextFont(42); foot.SetTextSize(0.014); foot.SetTextColor(kGray + 2);
        foot.DrawLatex(0.012, 0.008, Form("receivertemplates.C from %s (values as library/PrimaryPixel<S>/templates/P%d.txt). PE = ADC / 24.1. Polarity z = pedestal - raw. Page %d of %d.",
                                          libPath, R, page + 1, nPages));
        TPad* p = new TPad(Form("pg%d", page), "", 0, 0.03, 1, 0.945); p->Draw(); p->cd(); return p; };
      auto endPage = [&](int k){
        cv.cd();
        const char* opt = (nPages == 1) ? "" : (page == 0 ? "(" : (page == nPages - 1 ? ")" : ""));
        cv.Print(Form("%s%s", outPdf, opt), Form("Title:P%d %s", R, pageName[k]));
        if(strlen(pngDir)) cv.SaveAs(Form("%s/Receiver_P%03d_%d.png", pngDir, R, k));
        page++; };
      const TString who = Form("#bf{Receiver P%d}", R);
      

      // one template page: frame in ADC counts, zero lines, curves (green, then blue, then purple on top), counts top right
      auto drawTemplatePage = [&](const TString& title, const char* xt, const std::vector<const Curve*>& sel,
                                  double lo, double hi, const TString& extra, size_t nMissing, int k){
        TPad* p = beginPage(who + ": " + title);
        p->SetMargin(0.07, 0.03, 0.09, 0.03); p->SetTicks(1, 1); p->SetGrid(1, 1);
        double span = hi - lo; if(span <= 0) span = 1;
        const double ylo = lo - 0.05*span, yhi = hi + 0.08*span;
        TH1F* fr = new TH1F(Form("pf%d_%d", R, k), "", 100, kULo, kUHi); fr->SetDirectory(nullptr);
        fr->SetMinimum(ylo); fr->SetMaximum(yhi);
        fr->GetXaxis()->SetTitle(xt); fr->GetYaxis()->SetTitle("z [ADC counts]");
        fr->GetXaxis()->SetTitleSize(0.036); fr->GetYaxis()->SetTitleSize(0.036); fr->GetXaxis()->SetLabelSize(0.030); fr->GetYaxis()->SetLabelSize(0.030);
        fr->GetXaxis()->SetTitleOffset(1.1); fr->GetYaxis()->SetTitleOffset(0.85);
        fr->GetXaxis()->SetNdivisions(519); fr->GetYaxis()->SetNdivisions(520);             // 50 ns major ticks
        fr->Draw("axis"); fr->DrawCopy("axig same");                     // labels from "axis"; grid lines (under the curves) from a copy
        TLine* z0 = new TLine(kULo, 0, kUHi, 0); z0->SetLineColor(kGray + 2); z0->SetLineStyle(1); z0->Draw();
        TLine* u0 = new TLine(0, ylo, 0, yhi); u0->SetLineColor(kGray + 2); u0->SetLineStyle(1); u0->Draw();
        // quadrant (green) first, then SIAB not touching (blue), touching (purple, width 2 so it shows over blue) on top
        for(int pass = 0; pass < 3; pass++) for(const Curve* cu : sel){
          if((cu->touch ? 2 : (cu->mate ? 1 : 0)) != pass) continue;
          TGraph* g = new TGraph((int)cu->y.size());
          for(size_t i = 0; i < cu->y.size(); i++) g->SetPoint((int)i, kUMin + (kB0 + i + 0.5)*kDU, cu->y[i]);
          if(cu->touch) g->SetLineColor(kColTouch); else if(cu->mate) g->SetLineColor(kColSIAB); else g->SetLineColorAlpha(kColQuad, 0.6);
          g->SetLineWidth(cu->touch ? 2 : 1); g->SetLineStyle(cu->lowStat ? 2 : 1); g->SetBit(kCanDelete); g->Draw("L"); }   // freed by cv.Clear()
        fr->Draw("axis same");
        int nt = 0, nm = 0, nq = 0, nl = 0;
        for(const Curve* cu : sel){ (cu->touch ? nt : (cu->mate ? nm : nq))++; if(cu->lowStat) nl++; }
        TLatex n; n.SetNDC(); n.SetTextFont(42); n.SetTextSize(0.030); n.SetTextAlign(31);
        double y = 0.92;
        if(extra.Length()){ n.SetTextColor(kBlack); n.DrawLatex(0.955, y, extra); y -= 0.04; }
        if(nt){ n.SetTextColor(kColTouch); n.DrawLatex(0.955, y, Form("%d same SIAB, touching", nt)); y -= 0.04; }
        if(nm){ n.SetTextColor(kColSIAB);  n.DrawLatex(0.955, y, Form("%d same SIAB, not touching", nm)); y -= 0.04; }
        if(nq){ n.SetTextColor(kColQuad);  n.DrawLatex(0.955, y, Form("%d same quadrant", nq)); y -= 0.04; }
        if(nl){ n.SetTextColor(kGray + 3); n.DrawLatex(0.955, y, Form("%d dashed (low statistics)", nl)); y -= 0.04; }
        if(nMissing){ n.SetTextColor(kRed + 1); n.DrawLatex(0.955, y, Form("%zu missing (listed on the map page)", nMissing)); y -= 0.04; }
        endPage(k); };

      // pages 1-2: every template from a same-SIAB source, then every template from a quadrant (other SIAB) source,
      // all six cases overlaid on one plot (linear cases at the A of their own page)
      for(int grp = 0; grp < 2; grp++){
        const bool wantMate = grp == 0;
        std::vector<const Curve*> sel; size_t nMiss = 0; double glo = 0, ghi = 0;
        for(int ip = 0; ip < 6; ip++){
          for(auto& cu : curves[ip]) if(cu.mate == wantMate){ sel.push_back(&cu);
            for(double v : cu.y){ glo = std::min(glo, v); ghi = std::max(ghi, v); } }
          for(int s : missing[ip]) if((s/16 == R/16) == wantMate) nMiss++; }
        const int nSrc = wantMate ? nMates : (int)sources.size() - nMates;
        const TString title = wantMate
          ? Form("every template from a same-SIAB source (%d sources x 6 cases), overlaid", nSrc)
          : Form("every template from a same-quadrant, other-SIAB source (%d sources x 6 cases), overlaid", nSrc);
        const TString highHow = wantMate ? TString("constant") : TString::Format("at %.0f ADC", A_HIGH);   // no nested Form()
        const TString extra = TString::Format("%zu curves: unsaturated A < 1500 at %.0f ADC, A #geq 1500 %s, saturated floor runs 1-4",
                                              sel.size(), A_LOW, highHow.Data());
        if(verbose) printf("  P%d overview %s: %zu curves, %zu missing\n", R, wantMate ? "SIAB" : "quadrant", sel.size(), nMiss);
        drawTemplatePage(title, "u [ns]: t - t_{0} (unsaturated), t - t_{half} (saturated)", sel, glo, ghi, extra, nMiss, grp);
      }

      // page 3: camera map (sky up) on the left, legend + notes on the right
      {
        TPad* pg = beginPage(who + ": crosstalk templates it gets when each of the other 63 pixels of its quadrant is the primary");
        TPad* p = new TPad(Form("map%d", R), "", 0, 0, 0.56, 1); p->Draw(); p->cd(); p->SetMargin(0.09, 0.03, 0.08, 0.06);
        TH2F* fr = new TH2F(Form("fr%d", R), "", 16, 0, 16, 16, 0, 16); fr->SetDirectory(nullptr);
        fr->GetXaxis()->SetTitle("Pixels along camera x axis"); fr->GetYaxis()->SetTitle("Pixels along camera y axis (sky up)");
        fr->GetXaxis()->SetTitleSize(0.032); fr->GetYaxis()->SetTitleSize(0.032); fr->GetXaxis()->SetLabelSize(0.028); fr->GetYaxis()->SetLabelSize(0.028);
        fr->GetXaxis()->SetTitleOffset(1.1); fr->GetYaxis()->SetTitleOffset(1.2); fr->GetXaxis()->SetNdivisions(16); fr->GetYaxis()->SetNdivisions(16);
        fr->Draw("axis");
        TLatex num; num.SetTextFont(42); num.SetTextAlign(22); num.SetTextSize(0.022);
        for(int pix = 0; pix < 256; pix++){
          Cell c = SkyUp(pix); int col = kGray;
          if(pix == R) col = kBlack; else if(Quadrant(pix) == q) col = (pix/16 == R/16) ? (Touching(pix, R) ? kColTouch : kColSIAB) : kColQuad;
          TBox* b = new TBox(c.x, c.y, c.x + 1, c.y + 1); b->SetFillColorAlpha(col, (pix == R || Quadrant(pix) == q) ? 0.85 : 0.35); b->Draw();
          num.SetTextColor(Quadrant(pix) == q ? kWhite : kGray + 2); num.DrawLatex(c.x + 0.5, c.y + 0.5, Form("%d", pix)); }
        for(int k = 0; k <= 16; k += 4){ TLine* l = new TLine(k, 0, k, 16); l->SetLineColor(kRed); l->SetLineWidth(k % 8 ? 1 : 4); l->Draw();
                                         TLine* m = new TLine(0, k, 16, k); m->SetLineColor(kRed); m->SetLineWidth(k % 8 ? 1 : 4); m->Draw(); }
        fr->Draw("axis same");
        pg->cd();
        TPad* n = new TPad(Form("notes%d", R), "", 0.56, 0, 1, 1); n->Draw(); n->cd();
        TLatex t; t.SetNDC(); t.SetTextFont(42); t.SetTextSize(0.030); double y = 0.92; const double dy = 0.040;
        t.DrawLatex(0.03, y, Form("#bf{Receiver P%d}, SIAB %d, quadrant %d", R, R/16, q)); y -= 1.5*dy;
        t.SetTextColor(kBlack);    t.DrawLatex(0.05, y, "black: the receiver"); y -= dy;
        t.SetTextColor(kColTouch); t.DrawLatex(0.05, y, Form("purple: same SIAB, touching the receiver (%d)", nTouch)); y -= dy;
        t.SetTextColor(kColSIAB);  t.DrawLatex(0.05, y, Form("blue: same SIAB, not touching (%d)", nMates - nTouch)); y -= dy;
        t.SetTextColor(kColQuad);  t.DrawLatex(0.05, y, Form("green: source in the same quadrant, other SIAB (%d)", (int)sources.size() - nMates)); y -= dy;
        t.SetTextColor(kGray + 2); t.DrawLatex(0.05, y, "grey: other quadrants (no template for this receiver)"); y -= dy;
        t.SetTextColor(kRed);      t.DrawLatex(0.05, y, "red: SIAB boundaries (thin), quadrant boundaries (thick)"); y -= dy;
        t.SetTextColor(kBlack);
        TLine* ld = new TLine(); ld->SetLineStyle(2); ld->SetLineWidth(2); ld->SetLineColor(kGray + 3);
        ld->DrawLineNDC(0.05, y + 0.010, 0.11, y + 0.010); t.DrawLatex(0.12, y, "dashed curve: low statistics (< 10 build events)"); y -= 1.5*dy;
        t.DrawLatex(0.03, y, "#bf{Pages}"); y -= dy;
        t.SetTextSize(0.026);
        t.DrawLatex(0.05, y, "1: every SIAB-source template (all 6 cases) overlaid; 2: the same for quadrant sources"); y -= 0.034;
        t.DrawLatex(0.05, y, Form("4: unsaturated, A < 1500 ADC: SIAB (mates_low), quadrant at A = %.0f ADC", A_LOW)); y -= 0.034;
        t.DrawLatex(0.05, y, Form("5: unsaturated, A #geq 1500 ADC: SIAB constant (mates_high), quadrant at A = %.0f ADC", A_HIGH)); y -= 0.034;
        t.DrawLatex(0.05, y, "6-9: saturated source, floor runs 1-4 (sat_run1..4), one shared y range"); y -= 0.034;
        t.DrawLatex(0.05, y, "Linear cases are z = A T, so they scale with the source amplitude A."); y -= 1.5*0.034;
        t.SetTextSize(0.030);
        t.DrawLatex(0.03, y, "#bf{Missing templates} (no build events for that floor run):"); y -= dy;
        t.SetTextSize(0.026);
        bool any = false;
        for(int ip = 0; ip < 6; ip++){ if(missing[ip].empty()) continue; any = true;
          TString nm = ip == 0 ? "A < 1500" : (ip == 1 ? "A #geq 1500" : Form("floor run %d", ip - 1));
          t.DrawLatex(0.05, y, Form("%s: %zu source%s", nm.Data(), missing[ip].size(), missing[ip].size() == 1 ? "" : "s")); y -= 0.034;
          const size_t perLine = 16;                                   // pixel numbers per line
          for(size_t i0 = 0; i0 < missing[ip].size() && y > 0.02; i0 += perLine){
            TString line = "    P"; for(size_t i = i0; i < std::min(missing[ip].size(), i0 + perLine); i++) line += Form("%s%d", i > i0 ? " " : "", missing[ip][i]);
            t.DrawLatex(0.05, y, line); y -= 0.034; } }
        if(!any){ t.DrawLatex(0.05, y, "none: all 63 sources on every page"); y -= 0.034; }
        endPage(2);
      }

      // pages 4-9: one template panel per page
      for(int ip = 0; ip < 6; ip++){
        TString tt = panels[ip].title; tt.ReplaceAll("|", ": ");
        std::vector<const Curve*> sel; for(auto& cu : curves[ip]) sel.push_back(&cu);
        drawTemplatePage(tt, panels[ip].xt, sel, lo[ip], hi[ip], "", missing[ip].size(), ip + 3);
      }
      printf("receivertemplates: receiver P%d done, %d pages so far (%.1f s)\n", R, page, sw.RealTime()); sw.Continue();
    }
  }
  f->Close();
  printf("receivertemplates: wrote %s (%d pages)\n", outPdf, page);
}
