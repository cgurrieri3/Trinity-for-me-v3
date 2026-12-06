// =====================================================================================
//  alltemplates.C  (crosstalkremoval, new 2026-11-05)  -- every template of every receiver on one plot, one page per case
//
//  User (2026-11-05): "put every pixel and every template on one plot for each case; colors should just be which SIAB it
//  originated from for 16 and then 4 colors in the quad".
//  One page per library case (mates_low, mates_high, quadrant, sat_run1..4). On each page every (source S, receiver R)
//  template the library holds for that case is drawn, for all 256 sources. Colour = the SIAB of the SOURCE (the pixel the
//  crosstalk originated from): 16 colours = 4 hue families (one per quadrant: blue, orange, aqua, magenta; the four hue
//  anchors pass the dataviz validator all-pairs for colour-blind separation) x 4 shades light -> dark (the quadrant's
//  4 SIABs in increasing SIAB number). A camera map on the right is the legend.
//  Values as receivertemplates.C: linear cases (mates_low, quadrant: T per ADC of A) drawn as z = A T at A = 1000 ADC;
//  mates_high and the saturated runs are constants C in ADC. y in ADC counts. Drawing order is shuffled with a fixed seed
//  so no SIAB's colour always sits on top. Low_statistics pairs are drawn like the rest (counted in the header).
//
//  Usage (rootandexact.sif, from ~/crosstalkremoval):
//    root -l -b -q 'alltemplates.C+("library/CrosstalkTemplates_v1.root","library/AllTemplates_byCase.pdf","library/alltemplates_png")'
//  Diagnostics (switchable): XTALK_VERBOSE=1 prints, per case, the curve count per source SIAB and the y range.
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
#include <TLine.h>
#include <TBox.h>
#include <TLatex.h>
#include <TColor.h>
#include <TStyle.h>
#include <TSystem.h>
#include <TString.h>
#include <TStopwatch.h>
#include <vector>
#include <set>
#include <random>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace at {
  const double kUMin = -2500, kDU = 2.5;                              // library grid (CrosstalkTemplates.h:39)
  const double kULo = -150, kUHi = 800;                               // drawn range, as receivertemplates.C
  const double A_LIN = 1000;                                          // ADC; linear cases drawn at this source amplitude
  const int kNCases = 7;
  const char* kCase[kNCases] = {"mates_low", "mates_high", "quadrant", "sat_run1", "sat_run2", "sat_run3", "sat_run4"};
  const char* kCaseText[kNCases] = {
    "unsaturated source A < 1500 ADC, SIAB template (mates_low), drawn at A = 1000 ADC",
    "unsaturated source A #geq 1500 ADC, SIAB template (mates_high), constant",
    "unsaturated source, quadrant template (other SIAB of the quadrant), drawn at A = 1000 ADC",
    "saturated source, floor run 1 (sat_run1), SIAB and quadrant templates",
    "saturated source, floor run 2 (sat_run2), SIAB and quadrant templates",
    "saturated source, floor run 3 (sat_run3), SIAB and quadrant templates",
    "saturated source, floor run 4 (sat_run4), SIAB and quadrant templates"};
  const bool kLinear[kNCases] = {true, false, true, false, false, false, false};
  const char* kXTitle[kNCases] = {"u = t - t_{0} [ns]", "u = t - t_{0} [ns]", "u = t - t_{0} [ns]",
                                  "u = t - t_{half} [ns]", "u = t - t_{half} [ns]", "u = t - t_{half} [ns]", "u = t - t_{half} [ns]"};
  const int kB0 = (int)std::floor((kULo - kUMin)/kDU), kB1 = (int)std::ceil((kUHi - kUMin)/kDU);   // bins kept

  // 4 quadrant hue families x 4 shades (light -> dark); middle-dark anchors #2a78d6 #eb6834 #1baf7a #c8338c
  const char* kHex[4][4] = {
    {"#8cbcf2", "#4a90e2", "#1f5fb0", "#0e3a75"},     // quadrant 0: blue
    {"#f7a77f", "#eb6834", "#b8461a", "#74290a"},     // quadrant 1: orange
    {"#7fd8b5", "#1baf7a", "#0f7d56", "#064a33"},     // quadrant 2: aqua
    {"#ea8cc0", "#c8338c", "#922265", "#58133c"}};    // quadrant 3: magenta

  struct Cell { int x, y; };
  Cell Bin(int p){ int x, y; IPlotTools::FindBin(p, &x, &y); return {x, y}; }                // raw layout
  Cell SkyUp(int p){ Cell c = Bin(p); return {15 - c.x, 15 - c.y}; }                          // CameraBin, ImagesSkyUp
  int Quadrant(int p){ Cell c = Bin(p); return (c.y/8)*2 + c.x/8; }

  struct Curve { int siab; bool lowStat; std::vector<float> y; };
}

void alltemplates(const char* libPath = "library/CrosstalkTemplates_v1.root",
                  const char* outPdf = "library/AllTemplates_byCase.pdf", const char* pngDir = "library/alltemplates_png")
{
  using namespace at;
  const bool verbose = gSystem->Getenv("XTALK_VERBOSE") && atoi(gSystem->Getenv("XTALK_VERBOSE")) > 0;
  TStopwatch sw;
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gStyle->SetLineScalePS(1.0); gStyle->SetGridColor(kGray); gStyle->SetGridStyle(3);

  TFile* f = TFile::Open(libPath, "READ");
  if(!f || f->IsZombie()){ printf("alltemplates: cannot open %s\n", libPath); return; }

  // SIAB -> (quadrant, shade): the quadrant's four SIABs in increasing number get shades 0..3
  int siabQuad[16], siabShade[16], siabColor[16];
  {
    std::vector<int> inQuad[4];
    for(int s = 0; s < 16; s++){ siabQuad[s] = Quadrant(16*s); inQuad[siabQuad[s]].push_back(s); }
    for(int q = 0; q < 4; q++){
      if(inQuad[q].size() != 4) printf("alltemplates: WARNING quadrant %d has %zu SIABs\n", q, inQuad[q].size());
      for(size_t i = 0; i < inQuad[q].size(); i++) siabShade[inQuad[q][i]] = (int)std::min<size_t>(i, 3); }
    for(int s = 0; s < 16; s++){
      // every pixel of a SIAB must be in the same quadrant, or the colour would be ambiguous
      for(int p = 16*s; p < 16*s + 16; p++) if(Quadrant(p) != siabQuad[s]) printf("alltemplates: WARNING P%d not in SIAB %d's quadrant\n", p, s);
      siabColor[s] = TColor::GetColor(kHex[siabQuad[s]][siabShade[s]]);
      if(verbose) printf("  SIAB %2d: quadrant %d, shade %d, %s\n", s, siabQuad[s], siabShade[s], kHex[siabQuad[s]][siabShade[s]]); }
  }

  // low_statistics flags: (source, case, receiver)
  std::set<long> lowStat;
  auto key = [](int s, int c, int r){ return (long)s*100000 + c*1000 + r; };
  if(auto* t = (TTree*)f->Get("pairs")){
    int src, cs, rcv, low; t->SetBranchAddress("source", &src); t->SetBranchAddress("case", &cs);
    t->SetBranchAddress("receiver", &rcv); t->SetBranchAddress("low_statistics", &low);
    for(Long64_t i = 0; i < t->GetEntries(); i++){ t->GetEntry(i); if(low) lowStat.insert(key(src, cs, rcv)); } }

  if(strlen(pngDir)) gSystem->mkdir(pngDir, kTRUE);
  gSystem->mkdir(gSystem->GetDirName(outPdf), kTRUE);
  TCanvas cv("cv", "all templates", 2400, 1500);

  for(int c = 0; c < kNCases; c++){
    // ---- read every (source, receiver) row of this case
    std::vector<Curve> curves; int nSrcPresent = 0, nLow = 0, perSiab[16] = {};
    double lo = 0, hi = 0;
    for(int s = 0; s < 256; s++){
      TH2F* h = (TH2F*)f->Get(Form("P%03d/%s", s, kCase[c])); if(!h) continue;
      nSrcPresent++;
      const double a = kLinear[c] ? A_LIN : 1.0;
      for(int r = 1; r <= h->GetNbinsY(); r++){
        const int rcv = atoi(h->GetYaxis()->GetBinLabel(r) + 1);                              // "P176" -> 176
        Curve cu{s/16, lowStat.count(key(s, c, rcv)) > 0, {}}; cu.y.reserve(kB1 - kB0);
        for(int b = kB0; b < kB1; b++){ const double v = a*h->GetBinContent(b + 1, r); cu.y.push_back(v); lo = std::min(lo, v); hi = std::max(hi, v); }
        if(cu.lowStat) nLow++;
        perSiab[cu.siab]++;
        curves.push_back(std::move(cu)); }
      delete h; }
    std::shuffle(curves.begin(), curves.end(), std::mt19937(20261105));   // fixed seed: no SIAB always on top
    if(verbose){ printf("  %s: %zu curves from %d sources, %d low_statistics, y %.0f..%.0f ADC\n    per source SIAB:", kCase[c], curves.size(), nSrcPresent, nLow, lo, hi);
                 for(int s = 0; s < 16; s++) printf(" %d", perSiab[s]); printf("\n"); }

    // ---- page: header, plot (left), SIAB colour map legend (right), footer
    cv.Clear(); cv.cd();
    TLatex head; head.SetNDC(); head.SetTextFont(42); head.SetTextSize(0.024);
    head.DrawLatex(0.012, 0.962, Form("#bf{All 256 receivers, %s:} %s", kCase[c], kCaseText[c]));
    TLatex foot; foot.SetNDC(); foot.SetTextFont(42); foot.SetTextSize(0.014); foot.SetTextColor(kGray + 2);
    foot.DrawLatex(0.012, 0.008, Form("alltemplates.C from %s. Colour = SIAB of the source pixel (where the crosstalk originated). Polarity z = pedestal - raw. Drawing order shuffled (seed 20261105). Page %d of %d.",
                                      libPath, c + 1, kNCases));

    TPad* p = new TPad(Form("plot%d", c), "", 0, 0.03, 0.78, 0.945); p->Draw(); p->cd();
    p->SetMargin(0.10, 0.02, 0.09, 0.03); p->SetTicks(1, 1); p->SetGrid(1, 1);
    double span = hi - lo; if(span <= 0) span = 1;
    const double ylo = lo - 0.04*span, yhi = hi + 0.12*span;
    TH1F* fr = new TH1F(Form("fr%d", c), "", 100, kULo, kUHi); fr->SetDirectory(nullptr);
    fr->SetMinimum(ylo); fr->SetMaximum(yhi);
    fr->GetXaxis()->SetTitle(kXTitle[c]); fr->GetYaxis()->SetTitle("z [ADC counts]");
    fr->GetXaxis()->SetTitleSize(0.040); fr->GetYaxis()->SetTitleSize(0.040); fr->GetXaxis()->SetLabelSize(0.030); fr->GetYaxis()->SetLabelSize(0.032);
    fr->GetXaxis()->SetTitleOffset(1.05); fr->GetYaxis()->SetTitleOffset(1.25);
    fr->GetXaxis()->SetNdivisions(519); fr->GetYaxis()->SetNdivisions(510);
    fr->Draw("axis"); fr->DrawCopy("axig same");
    for(auto& cu : curves){
      TGraph* g = new TGraph((int)cu.y.size());
      for(size_t i = 0; i < cu.y.size(); i++) g->SetPoint((int)i, kUMin + (kB0 + i + 0.5)*kDU, cu.y[i]);
      g->SetLineColorAlpha(siabColor[cu.siab], 0.5); g->SetLineWidth(1); g->SetBit(kCanDelete); g->Draw("L"); }   // freed by cv.Clear()
    TLine* z0 = new TLine(kULo, 0, kUHi, 0); z0->SetLineColor(kBlack); z0->Draw();
    TLine* u0 = new TLine(0, ylo, 0, yhi); u0->SetLineColor(kBlack); u0->Draw();
    fr->Draw("axis same");
    TLatex n; n.SetNDC(); n.SetTextFont(42); n.SetTextSize(0.034); n.SetTextAlign(31); n.SetTextColor(kBlack);
    n.DrawLatex(0.975, 0.925, Form("%zu templates from %d source pixels", curves.size(), nSrcPresent));
    n.DrawLatex(0.975, 0.880, Form("%d of them low statistics (< 10 build events)", nLow));

    // legend: camera map (sky up), each pixel coloured by its SIAB's colour, SIAB number at the block centre
    cv.cd();
    TPad* m = new TPad(Form("map%d", c), "", 0.78, 0.18, 1.0, 0.82); m->Draw(); m->cd(); m->SetMargin(0.06, 0.04, 0.06, 0.12);
    TH2F* mf = new TH2F(Form("mf%d", c), "", 16, 0, 16, 16, 0, 16); mf->SetDirectory(nullptr);
    mf->GetXaxis()->SetLabelSize(0); mf->GetYaxis()->SetLabelSize(0); mf->GetXaxis()->SetTickLength(0); mf->GetYaxis()->SetTickLength(0);
    mf->Draw("axis");
    for(int pix = 0; pix < 256; pix++){
      Cell ce = SkyUp(pix);
      TBox* b = new TBox(ce.x, ce.y, ce.x + 1, ce.y + 1); b->SetFillColor(siabColor[pix/16]); b->SetLineWidth(0); b->Draw(); }
    TLatex sl; sl.SetTextFont(62); sl.SetTextAlign(22); sl.SetTextSize(0.075); sl.SetTextColor(kWhite);
    for(int s = 0; s < 16; s++){ double x = 0, y = 0; for(int pix = 16*s; pix < 16*s + 16; pix++){ Cell ce = SkyUp(pix); x += ce.x + 0.5; y += ce.y + 0.5; }
      sl.DrawLatex(x/16, y/16, Form("%d", s)); }
    for(int k = 0; k <= 16; k += 4){ TLine* l = new TLine(k, 0, k, 16); l->SetLineColor(kWhite); l->SetLineWidth(k % 8 ? 2 : 6); l->Draw();
                                     TLine* w = new TLine(0, k, 16, k); w->SetLineColor(kWhite); w->SetLineWidth(k % 8 ? 2 : 6); w->Draw(); }
    TLatex mt; mt.SetNDC(); mt.SetTextFont(42); mt.SetTextSize(0.060); mt.SetTextAlign(21);
    mt.DrawLatex(0.5, 0.93, "Source SIAB (camera, sky up)");
    cv.cd();
    TLatex lt; lt.SetNDC(); lt.SetTextFont(42); lt.SetTextSize(0.016); lt.SetTextAlign(21); lt.SetTextColor(kGray + 3);
    lt.DrawLatex(0.89, 0.155, "hue = quadrant, shade = SIAB in the quadrant");
    lt.DrawLatex(0.89, 0.130, "(lightest = lowest SIAB number)");

    cv.Print(Form("%s%s", outPdf, c == 0 ? "(" : (c == kNCases - 1 ? ")" : "")), Form("Title:%s", kCase[c]));
    if(strlen(pngDir)) cv.SaveAs(Form("%s/AllTemplates_%d_%s.png", pngDir, c, kCase[c]));
    printf("alltemplates: page %d %s, %zu curves (%.1f s)\n", c + 1, kCase[c], curves.size(), sw.RealTime()); sw.Continue();
  }
  f->Close();
  printf("alltemplates: wrote %s (%d pages)\n", outPdf, kNCases);
}
