// =====================================================================================
//  AllSignalPages.h  (crosstalkremoval/allsignal, new 2026-11-15) - the pages of applyAllSignal.C (PAGES 1), plan
//  ~/.claude/plans/i-have-updates-on-dreamy-rain.md step 1.2. Drawing only: every number comes from xtr::Result (CrosstalkRemoval.h)
//  and the metrics applyAllSignal.C computes; nothing here changes a fit or the correction.
//
//  Pages per event (<dir>/<name>.png, + .pdf when pdfs = 1):
//   camera_before_after   = applyMultiSIAB.C:466-522 (4 panels: before, after on the before scale, after on its own scale, after with the
//                           primaries unmasked - right-most, DECISIONS 74); boxes = primaries (thick = a SIAB's brightest), orange = SIABs
//                           with primaries ("T" = trigger SIAB), black = quadrants with primaries
//   quadrant_Q<q>         = applyMultiSIAB.C:524-549: per pixel of the quadrant before / subtracted / after; + each pixel's own signal A_i
//   fit_S<s>              = applyMultiSIAB.C:551-580: the primaries' joint fit (fitNsource.h) of each SIAB with primaries
//   ksum_S<s>, kquad_Q<q> NEW: the joint K fit (CrosstalkRemoval.h JointK): (a) chi2/ndf vs delay, (b) K vs delay, (c) K after every round
//                           (stages), (d) map of the own signals A_i
//   krecv_S<s>, krecv_Q<q> NEW: every receiver of that fit: data vs A_i P_i + K Z_i, components, residual with the pixel's own noise band
//  Units: ADC (signal = pedestal - raw, pulse up) and ns; whole ADC on the pages (feedback-adc-units-precision).
//  The K pages need AS_SIGNALS 1 (the old K, AS_SIGNALS 0, is only for the regression; its pages are applyMultiSIAB.C's).
// =====================================================================================
#ifndef ALLSIGNAL_PAGES_H
#define ALLSIGNAL_PAGES_H
#include "CrosstalkRemoval.h"
#include <TCanvas.h>
#include <TPad.h>
#include <TGraph.h>
#include <TH1F.h>
#include <TH2F.h>
#include <TBox.h>
#include <TLine.h>
#include <TText.h>
#include <TLatex.h>
#include <TPaletteAxis.h>
#include <TStyle.h>
#include <TColor.h>
#include <TString.h>
#include <TStopwatch.h>
#include <map>
#include <cstring>

namespace asp {
  using namespace xtr;
  const double kTraceFirst = -150, kTraceLast = 600, kFitFirstNs = -150, kFitLastNs = 450, kQuadFirst = -150, kQuadLast = 800;   // applyMultiSIAB.C:89
  const double kSimHorizonY = 7.5;                                                                                                 // tilt 90 sims (2026-11-24)
  const int    kNewHorizonRatioDate = 20251001;                                                                                    // applyMultiSIAB.C:90
  const Color_t colOther = kGray, colQuad = kGray+2, colSIAB = kViolet+1, colSrc = kGreen+2, colSIABavg = kViolet+3, colQuadAvg = kBlack;   // applyMultiSIAB.C:93-94
  const Color_t colData = kBlack, colModel = kRed+1, colOwn = kAzure+2, colCross = kGreen+2, colAfter = kMagenta+1, colK = kOrange+7, colPred = kRed+1, colQx = kOrange+1;

  // ---- drawing helpers (= applyMultiSIAB.C:96-108) ----
  inline void Text(double x, double y, const char* s, double size, Color_t c = kBlack, int align = 11){
    TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(size); t->SetTextColor(c); t->SetTextFont(42); t->SetTextAlign(align); t->SetBit(kCanDelete); t->Draw(); }
  inline TGraph* Line(const std::vector<double>& x, const std::vector<double>& y, Color_t c, int w, int style = 1){
    TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetLineColor(c); g->SetLineWidth(w); g->SetLineStyle(style); g->SetBit(kCanDelete); return g; }
  inline TGraph* Points(const std::vector<double>& x, const std::vector<double>& y, Color_t c, int style = 20, double size = 1.0){
    TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetMarkerColor(c); g->SetMarkerStyle(style); g->SetMarkerSize(size); g->SetBit(kCanDelete); return g; }
  // minSpan: the smallest y span (ADC frames 0.5 x 24.1 ADC as applyMultiSIAB.C; K / chi2 frames pass 0)
  inline TH1F* Frame(const char* nm, double x0, double x1, double lo, double hi, const char* xt, const char* yt, double ts = 0.045, double minSpan = 0.5*kADCperPE){
    TH1F* f = new TH1F(nm, "", 10, x0, x1); f->SetDirectory(0); f->SetBit(kCanDelete); const double sp = std::max(std::max(hi - lo, minSpan), 1e-6); f->SetMinimum(lo - 0.05*sp); f->SetMaximum(hi + 0.08*sp);
    f->GetXaxis()->SetTitle(xt); f->GetYaxis()->SetTitle(yt); f->GetXaxis()->SetTitleSize(ts); f->GetXaxis()->SetLabelSize(0.9*ts); f->GetYaxis()->SetTitleSize(ts); f->GetYaxis()->SetLabelSize(0.9*ts);
    f->GetYaxis()->SetTitleOffset(1.1); f->Draw("AXIS"); return f; }
  inline void HLine(double x0, double x1, double y, Color_t c, int style, int w = 1){ TLine* l = new TLine(x0, y, x1, y); l->SetLineColor(c); l->SetLineStyle(style); l->SetLineWidth(w); l->SetBit(kCanDelete); l->Draw(); }
  inline void Shade(double x0, double x1, double y0, double y1, Color_t c, double alpha){ TBox* b = new TBox(x0, y0, x1, y1); b->SetFillColorAlpha(c, alpha); b->SetLineWidth(0); b->SetBit(kCanDelete); b->Draw(); }
  // solid (no transparency): the receivers pages draw 64-128 of these, and transparent fills made a quadrant page ~30 s of PNG rendering
  inline void Solid(double x0, double x1, double y0, double y1, Color_t c){ TBox* b = new TBox(x0, y0, x1, y1); b->SetFillColor(c); b->SetFillStyle(1001); b->SetLineWidth(0); b->SetBit(kCanDelete); b->Draw(); }

  inline std::vector<int> SiabPix(int s){ std::vector<int> v; for(int p = s*PPS; p < (s + 1)*PPS; p++) v.push_back(p); return v; }
  inline std::vector<int> QuadPix(int q){ std::vector<int> v; for(int p = 0; p < NPIX; p++) if(QuadOf(p) == q) v.push_back(p); return v; }
  inline void BoxOf(const std::vector<int>& pix, int& x0, int& x1, int& y0, int& y1){ x0 = y0 = 99; x1 = y1 = -1;
    for(int p : pix){ int x, y; CamBin(p, x, y); x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); } }

  // one camera (= applyMultiSIAB.C:112-133 DrawCamera, CamBin = CameraOrientation.h CameraBin sky up): quadrants with primaries (black),
  // SIABs with primaries (orange, "S<siab> #<order>", T = trigger SIAB), primaries in red boxes (thick = the SIAB's brightest)
  struct Box { int x, y; bool prim; std::string lab; };
  inline void DrawCamera(TPad* pd, TH2F* h, const char* label, double zMax, double horizonY, const std::vector<int>& quads, const std::vector<std::pair<int,std::string>>& siabs, const std::vector<Box>& bx){
    pd->cd(); pd->SetLeftMargin(0.15); pd->SetRightMargin(0.15);
    h->SetTitle(";Pixels along camera x axis;Pixels along camera y axis;ADC"); h->GetZaxis()->SetTitleOffset(1.4);
    h->SetMinimum(0); h->SetMaximum(zMax); h->Draw("COLZ"); pd->Update();
    if(TPaletteAxis* pal = (TPaletteAxis*)h->GetListOfFunctions()->FindObject("palette")){ pal->SetX1NDC(0.86); pal->SetX2NDC(0.90); pal->SetY1NDC(0.1); pal->SetY2NDC(0.9); pd->Modified(); pd->Update(); }
    TLine* l = new TLine(-0.5, horizonY, 15.5, horizonY); l->SetLineWidth(6); l->SetLineColor(kGray); l->SetBit(kCanDelete); l->Draw();
    TText* t1 = new TText(13.1, horizonY + 0.75, "Sky"); t1->SetTextAlign(22); t1->SetTextSize(0.05); t1->SetTextColor(kGray); t1->SetBit(kCanDelete);
    TText* t2 = new TText(13.1, horizonY - 0.6, "Ground"); t2->SetTextAlign(22); t2->SetTextSize(0.05); t2->SetTextColor(kGray); t2->SetBit(kCanDelete);
    if(horizonY + 0.75 < 15.5) t1->Draw(); if(horizonY - 0.6 > -0.5) t2->Draw();
    IPlotTools::DrawSIABBoundaries();
    for(int q : quads){ const int qx0 = 8*(q % 2), qy0 = 8*(q / 2);
      TBox* b = new TBox(qx0 - 0.5, qy0 - 0.5, qx0 + 7.5, qy0 + 7.5); b->SetFillStyle(0); b->SetLineColor(kBlack); b->SetLineWidth(3); b->SetBit(kCanDelete); b->Draw(); }
    for(auto& sl : siabs){ int x0, x1, y0, y1; BoxOf(SiabPix(sl.first), x0, x1, y0, y1);
      TBox* b = new TBox(x0 - 0.42, y0 - 0.42, x1 + 0.42, y1 + 0.42); b->SetFillStyle(0); b->SetLineColor(kOrange+1); b->SetLineWidth(4); b->SetLineStyle(1); b->SetBit(kCanDelete); b->Draw();
      TText* t = new TText(x0 - 0.35, y1 + 0.28, sl.second.c_str()); t->SetTextAlign(13); t->SetTextFont(62); t->SetTextSize(0.026); t->SetTextColor(kOrange+1); t->SetBit(kCanDelete); t->Draw(); }
    for(const Box& b : bx){
      TBox* r = new TBox(b.x - 0.48, b.y - 0.48, b.x + 0.48, b.y + 0.48); r->SetFillStyle(0); r->SetLineColor(b.prim ? kRed+2 : kRed); r->SetLineWidth(b.prim ? 5 : 3); r->SetBit(kCanDelete); r->Draw();
      TText* t = new TText(b.x, b.y, b.lab.c_str()); t->SetTextAlign(22); t->SetTextFont(62); t->SetTextSize(0.022); t->SetTextColor(kWhite); t->SetBit(kCanDelete); t->Draw(); }
    Text(0.15, 0.93, label, 0.045); pd->Update(); }

  // ---- one event: what the pages need ----
  struct Ev {
    const Result* r = nullptr; const Short_t* raw = nullptr; std::vector<double> pedc;   // pedc = pedestal of the corrected trace (applyAllSignal.C)
    std::vector<double> camBA, camA, rmsB, rmsA; std::map<int,double> after;           // after[p] = primary p's peak without the other primaries' crosstalk (ADC)
    TString label, night, dir, orderTxt; long long entry = 0; xtalk::Library* lib = nullptr; Settings set; int pdfs = 1, verbose = 1, k0 = 240, ref = -1;
    const Pixel& P(int c) const { return r->pix[c]; }
    double yB(int c, int n) const { return r->pix[c].ped - raw[c*NS + n]; }                 // before: signal, ADC
    double yA(int c, int n) const { return pedc[c] - r->corrected[c*NS + n]; }              // after the correction
    double tns(int n) const { return 10.0*(n - k0); }                                      // page time axis: ns after the reference pixel's peak sample
    double Own(int c, int n) const { const Pixel& q = r->pix[c]; if(!std::isfinite(q.A) || !std::isfinite(q.t)) return 0;   // A_i P_i(10 n - t_i)
      const std::vector<float>* T = lib->Primary(c); return T ? q.A*xtalk::Interp(*T, 10.0*n - q.t) : 0; }
    double Xo(int c, int n) const { const Pixel& q = r->pix[c]; return q.xOwn.empty() ? 0 : q.xOwn[n]; }   // own SIAB's crosstalk as subtracted
    double Xq(int c, int n) const { const Pixel& q = r->pix[c]; return q.xQ.empty() ? 0 : q.xQ[n]; }       // other SIABs' quadrant crosstalk as subtracted
    TString DS(double d) const { return TString::Format("%+.*f", set.dStep < 0.0999 ? 2 : 1, d); }
    TString Ns(double d) const { return TString::Format("%+.0f ns", 10.0*d); }
    void Save(TCanvas& c, const TString& name) const { TStopwatch w; c.SaveAs(dir + "/" + name + ".png"); const double tp = w.RealTime(); w.Start();
      if(pdfs) c.SaveAs(dir + "/" + name + ".pdf"); if(verbose >= 2) printf("  page %s: png %.1f s, pdf %.1f s\n", name.Data(), tp, w.RealTime()); }
    TString ScaleText() const { TString s;
      for(const QuadFit& Q : r->quads){ s += TString::Format("%sQ%d: K_{Q} %s", s.Length() ? ";   " : "", Q.q, Q.K.fixed ? "x 1 (fixed)" : Form("%.3f #delta_{Q} %s", Q.scQ, DS(Q.dQ).Data()));
        for(int k : Q.fits){ const SIABFit& S = r->siabs[k]; s += TString::Format(", S%d: x %.3f #delta %s, K_{S} %s", S.siab, S.F.xscale, DS(S.F.xshift).Data(), S.K.fixed ? "x 1 (fixed)" : Form("%.3f #delta_{S} %s", S.K.K, DS(S.K.d).Data())); } }
      return s; }
    TString RuleText() const { return set.primRule ? TString::Format("PI rule: trigger SIAB = its brightest + > %.0f %% of it and #geq %.0f ADC raw, other SIABs > %.0f ADC raw", 100*set.primFrac, set.primADC, set.primADC)
                                                  : TString::Format("old connected rule, %.0f ADC raw", set.cutADC); }
    TString TrigText() const { return r->trigFallback == 0 ? TString::Format("trigger cell %d #rightarrow S%d", r->trigCell, r->trigSIAB)
                                    : TString::Format("trigger S%d = brightest pixel's (fallback %d: %s)", r->trigSIAB, r->trigFallback, r->trigFallback == 1 ? "no trigger record" : Form("cell %d's SIAB < %.0f ADC", r->trigCell, set.primADC)); }
  };

  // =====================================================================================
  //  camera page + trace row (applyMultiSIAB.C:466-522, the roles of CrosstalkRemoval.h)
  // =====================================================================================
  inline void CameraPage(const Ev& e){
    // sims (listevents/extractListEvents.C names their "night" Sim...): all 20260924_taudavid runs are Tilt_90 -> HorizonRow(90) = 7.5
    // (EventGiFs PlotEventGif HorizonRow = 7.5 - (90 - tilt)/0.242); data: the row-ratio line 11.5 / 8.5 (2026-11-24)
    const Result& r = *e.r; const double horizonY = e.night.BeginsWith("Sim") ? kSimHorizonY : (atoi(e.night) >= kNewHorizonRatioDate ? 8.5 : 11.5);
    TH2F hB("hB", "", 16, -0.5, 15.5, 16, -0.5, 15.5), hA("hA", "", 16, -0.5, 15.5, 16, -0.5, 15.5), hAll("hAll", "", 16, -0.5, 15.5, 16, -0.5, 15.5);
    hB.SetDirectory(0); hA.SetDirectory(0); hAll.SetDirectory(0);
    std::vector<Box> bxB, bxA; std::vector<std::pair<int,std::string>> sl; std::vector<int> qs; double topB = 0, topA = 0, topAll = 0;
    for(const QuadFit& Q : r.quads) qs.push_back(Q.q);
    TString primList;
    for(const SIABFit& S : r.siabs){ sl.push_back({S.siab, Form("S%d #%d%s", S.siab, S.order + 1, S.trigger ? " T" : "")});
      primList += TString::Format("%sS%d:", primList.Length() ? ";  " : "", S.siab);
      for(size_t i = 0; i < S.prim.size(); i++){ const int p = S.prim[i]; int x, y; CamBin(p, x, y); const bool st = r.pix[p].sat;
        bxB.push_back({x, y, i == 0, st ? std::string("SAT") : std::string(Form("%.0f", e.camBA[p]))}); bxA.push_back({x, y, i == 0, st ? std::string("SAT") : std::string(Form("%.0f", e.camA[p]))});
        if(i < 4) primList += TString::Format(" P%d %s", p, st ? "SAT" : Form("%.0f", r.pix[p].A)); }
      if(S.prim.size() > 4) primList += TString::Format(" + %zu more", S.prim.size() - 4); }
    for(int c = 0; c < NPIX; c++){ const Pixel& q = r.pix[c]; int x, y; CamBin(c, x, y);
      if(q.ok){ hAll.SetBinContent(x+1, y+1, std::max(e.camA[c], 0.001)); topAll = std::max(topAll, e.camA[c]); }
      if(q.role == kPrimary){ hB.SetBinContent(x+1, y+1, 0.001); hA.SetBinContent(x+1, y+1, 0.001); continue; }
      if(!q.ok) continue; hB.SetBinContent(x+1, y+1, std::max(e.camBA[c], 0.001)); hA.SetBinContent(x+1, y+1, std::max(e.camA[c], 0.001)); topB = std::max(topB, e.camBA[c]); topA = std::max(topA, e.camA[c]); }
    topB = std::max(kADCperPE, ceil(topB)); topA = std::max(kADCperPE, ceil(topA)); topAll = std::max(kADCperPE, ceil(topAll));
    if(e.verbose) printf("  camera page: after-with-primaries panel scale %.0f ADC, before %.0f, after %.0f ADC (brightest pixel that is not a primary)\n", topAll, topB, topA);
    TCanvas c("cc", "camera", 4000, 1960); const double yHead = 0.925, yCam = 0.475;
    TPad head("head", "", 0, yHead, 1, 1), p1("p1", "", 0, yCam, 0.25, yHead), p2("p2", "", 0.25, yCam, 0.5, yHead), p3("p3", "", 0.5, yCam, 0.75, yHead), p0("p0", "", 0.75, yCam, 1, yHead);
    TPad r1("r1", "", 0, 0, 0.25, yCam), r2("r2", "", 0.25, 0, 0.5, yCam), r3("r3", "", 0.5, 0, 0.75, yCam), r0("r0", "", 0.75, 0, 1, yCam);
    head.Draw(); p0.Draw(); p1.Draw(); p2.Draw(); p3.Draw(); r0.Draw(); r1.Draw(); r2.Draw(); r3.Draw(); head.cd();
    Text(0.01, 0.72, Form("#bf{%s} (%s E%lld).  %s.  %s.  %d primaries (%d saturated) in %zu SIABs, %zu quadrants.  Order (orange #n): %s.  Flags %s",
                          e.label.Data(), e.night.Data(), e.entry, e.RuleText().Data(), e.TrigText().Data(), r.nPrim, r.nSat, r.siabs.size(), r.quads.size(), e.orderTxt.Data(), r.Flags().c_str()), 0.15);
    Text(0.01, 0.42, Form("#color[%d]{Joint fit: a signal A_{i} in every pixel, one K per SIAB (K_{S}, #delta_{S}) and per quadrant (K_{Q}, #delta_{Q}).  %s}", colK, e.ScaleText().Data()), 0.15);
    Text(0.01, 0.12, Form("Right: after the crosstalk removal with the primaries unmasked, one colour scale (0-%.0f ADC = the brightest pixel after the correction), no boxes.  Red boxes = primaries (thick = a SIAB's brightest; before = raw, after = corrected, ADC).  Black = quadrants with primaries, orange = SIABs with primaries (T = trigger SIAB).  Fitted A: %s",
                          topAll, primList.Length() ? primList.Data() : "none"), 0.15);
    TH2F* h0 = (TH2F*)hAll.Clone("h0"); TH2F* h1 = (TH2F*)hB.Clone("h1"); TH2F* h2 = (TH2F*)hA.Clone("h2"); TH2F* h3 = (TH2F*)hA.Clone("h3"); for(TH2F* h : {h0, h1, h2, h3}) h->SetDirectory(0);
    for(int i = 1; i <= 16; i++) for(int j = 1; j <= 16; j++){ h1->SetBinContent(i, j, std::min(h1->GetBinContent(i, j), topB)); h2->SetBinContent(i, j, std::min(h2->GetBinContent(i, j), topB)); h3->SetBinContent(i, j, std::min(h3->GetBinContent(i, j), topA)); }
    DrawCamera(&p0, h0, "After crosstalk removal, primaries included", topAll, horizonY, qs, sl, std::vector<Box>());
    DrawCamera(&p1, h1, "Before crosstalk removal", topB, horizonY, qs, sl, bxB);
    DrawCamera(&p2, h2, "After, on the before scale", topB, horizonY, qs, sl, bxA);
    DrawCamera(&p3, h3, "After, on its own scale", topA, horizonY, qs, sl, bxA);
    std::vector<double> tx; std::vector<int> tn; for(int n = 0; n < NS; n++){ const double tt = e.tns(n); if(tt >= kTraceFirst && tt <= kTraceLast){ tx.push_back(tt); tn.push_back(n); } }
    const size_t nt = tx.size(); std::vector<double> avSB(nt, 0), avSA(nt, 0), avQB(nt, 0), avQA(nt, 0); int nSav = 0, nQav = 0, cnt[4] = {0, 0, 0, 0}; double bLo = 0, bHi = 0, aLo = 0, aHi = 0, allLo = 0, allHi = 0;
    for(int cc = 0; cc < NPIX; cc++){ const Pixel& q = r.pix[cc]; if(!q.ok) continue; cnt[q.role]++;
      for(size_t i = 0; i < nt; i++){ const double a = e.yA(cc, tn[i]); allLo = std::min(allLo, a); allHi = std::max(allHi, a); }
      if(q.role == kPrimary) continue;
      for(size_t i = 0; i < nt; i++){ const double b = e.yB(cc, tn[i]), a = e.yA(cc, tn[i]); bLo = std::min(bLo, b); bHi = std::max(bHi, b); aLo = std::min(aLo, a); aHi = std::max(aHi, a); }
      if(q.rms < kFlatADC) continue;
      if(q.role == kMate){ nSav++; for(size_t i = 0; i < nt; i++){ avSB[i] += e.yB(cc, tn[i]); avSA[i] += e.yA(cc, tn[i]); } }
      if(q.role == kQuad){ nQav++; for(size_t i = 0; i < nt; i++){ avQB[i] += e.yB(cc, tn[i]); avQA[i] += e.yA(cc, tn[i]); } } }
    for(size_t i = 0; i < nt; i++){ if(nSav){ avSB[i] /= nSav; avSA[i] /= nSav; } if(nQav){ avQB[i] /= nQav; avQA[i] /= nQav; } }
    const TString tAx = e.ref >= 0 ? Form("time after P%d's peak sample [ns]", e.ref) : "time [ns]";
    auto Row = [&](TPad* pd, bool aft, double lo, double hi, const char* lab, bool primOn){
      pd->cd(); pd->SetLeftMargin(primOn ? 0.19 : 0.15); pd->SetRightMargin(0.15); pd->SetTopMargin(0.19); pd->SetBottomMargin(0.11);
      TH1F* fr = Frame(Form("tr_%s", pd->GetName()), kTraceFirst, kTraceLast, lo, hi, tAx, "signal [ADC]"); if(primOn) fr->GetYaxis()->SetTitleOffset(1.6); HLine(kTraceFirst, kTraceLast, 0, kBlack, 2);
      for(int k : {kOther, kQuad, kMate, kPrimary}) for(int cc = 0; cc < NPIX; cc++){ if(!r.pix[cc].ok || r.pix[cc].role != k) continue;
        std::vector<double> v(nt); for(size_t i = 0; i < nt; i++) v[i] = (aft ? e.yA(cc, tn[i]) : e.yB(cc, tn[i]));
        Line(tx, v, k == kOther ? colOther : k == kQuad ? colQuad : k == kMate ? colSIAB : colSrc, 1)->Draw("L"); }
      if(nQav) Line(tx, aft ? avQA : avQB, colQuadAvg, 1)->Draw("L"); if(nSav) Line(tx, aft ? avSA : avSB, colSIABavg, 1)->Draw("L"); pd->RedrawAxis();
      Text(0.15, 0.945, lab, 0.045);
      Text(0.15, 0.900, Form("#color[%d]{light grey: %d px, other quadrants}    #color[%d]{dark grey: %d px, SIABs without primaries}", kGray+1, cnt[kOther], colQuad, cnt[kQuad]), 0.027);
      Text(0.15, 0.862, Form("#color[%d]{purple: %d other px of SIABs with primaries}    #color[%d]{green: the %d primaries (%s)}", colSIAB, cnt[kMate], colSrc, cnt[kPrimary], primOn ? "on the scale" : "off the scale"), 0.027);
      Text(0.15, 0.824, Form("averages: #color[%d]{#bf{purple ones (%d), dark purple}},  #color[%d]{#bf{dark grey ones (%d), black}}", colSIABavg, nSav, colQuadAvg, nQav), 0.027); pd->Update(); };
    Row(&r0, true, allLo, allHi, "After: every trace, primaries included", true);
    Row(&r1, false, bLo, bHi, "Before: every channel's trace", false); Row(&r2, true, bLo, bHi, "After, on the before scale", false); Row(&r3, true, aLo, aHi, "After, on its own scale", false);
    e.Save(c, "camera_before_after");
    delete h0; delete h1; delete h2; delete h3; }

  // =====================================================================================
  //  quadrant page (applyMultiSIAB.C:524-549): before / subtracted (= corrected - raw) / after, + each pixel's own signal A_i
  // =====================================================================================
  inline void QuadrantPage(const Ev& e, const QuadFit& Q){
    const Result& r = *e.r; TCanvas c(Form("cq%d", Q.q), "quadrant", 2400, 2500);
    TPad hd("hd", "", 0, 0.955, 1, 1); hd.Draw(); hd.cd();
    Text(0.005, 0.72, Form("#bf{%s} Q%d.  Order %s.  %s.  K_{Q} = %s (%d receivers, %d with an own signal), %d rounds %s", e.label.Data(), Q.q, e.orderTxt.Data(), e.RuleText().Data(),
                           Q.K.fixed ? "1 (fixed)" : Form("%.3f #pm %.3f, #delta_{Q} = %s", Q.scQ, Q.K.Kerr, e.DS(Q.dQ).Data()), Q.K.nRecv, Q.K.nFree, Q.rounds, StopText(Q.converged, Q.cycled)), 0.17);
    Text(0.005, 0.41, Form("Trace - pedestal [ADC] (pulse down), ns after P%d's peak sample.  #color[%d]{#bf{black: before}},  #color[%d]{#bf{red: subtracted (own SIAB + other SIABs)}},  #color[%d]{#bf{magenta: after}}.  Panel: own signal A_{i} [ADC]; rms %+.0f..%+.0f ns before #rightarrow after (n = the pixel's own noise)",
                           e.ref, colData, colPred, colAfter, kResFirst, kResLast), 0.17);
    Text(0.005, 0.10, Form("#color[%d]{Frames: red = primary (thick = its SIAB's brightest), blue = pixel of a SIAB with primaries, black = SIAB without primaries.  Primaries: fitted A, raw #rightarrow without the other primaries' crosstalk};  #color[%d]{#bf{orange = a primary below %.0f ADC without the others' crosstalk}}",
                           kRed+1, kOrange+7, e.set.primADC), 0.17);
    for(int p : QuadPix(Q.q)){ const Pixel& q = r.pix[p]; int x, y; CamBin(p, x, y); const int qx = x % 8, qy = y % 8;
      c.cd(); TPad* pd = new TPad(Form("q%d", p), "", qx/8.0, qy/8.0*0.955, (qx+1)/8.0, (qy+1)/8.0*0.955); pd->SetBit(kCanDelete); pd->SetMargin(0.17, 0.03, 0.11, 0.20); pd->Draw(); pd->cd();
      if(!q.ok){ Text(0.3, 0.5, Form("P%d not readable", p), 0.09); continue; }
      std::vector<double> ex, eb, ez, ea;
      for(int n = 0; n < NS; n++){ const double tt = e.tns(n); if(tt < kQuadFirst || tt > kQuadLast) continue; ex.push_back(tt); eb.push_back(-e.yB(p, n)); ez.push_back(-(r.corrected[p*NS + n] - e.raw[p*NS + n])); ea.push_back(-e.yA(p, n)); }
      double lo = 0, hi = 0; for(auto* v : {&eb, &ez, &ea}) for(double w : *v){ lo = std::min(lo, w); hi = std::max(hi, w); } const double span = std::max(hi - lo, 20.0);
      TH1F* fr = new TH1F(Form("qf%d", p), "", 10, kQuadFirst, kQuadLast); fr->SetDirectory(0); fr->SetBit(kCanDelete); fr->SetMinimum(lo - 0.06*span); fr->SetMaximum(hi + 0.06*span);
      fr->GetXaxis()->SetLabelSize(0.07); fr->GetYaxis()->SetLabelSize(0.07); fr->GetXaxis()->SetNdivisions(505); fr->GetYaxis()->SetNdivisions(505); fr->Draw("AXIS");
      const Color_t frameCol = q.role == kPrimary ? kRed+1 : q.role == kMate ? kAzure+1 : kBlack;
      pd->SetFrameLineColor(frameCol); pd->SetFrameLineWidth(q.role == kPrimary && q.order == 0 ? 6 : q.role == kQuad ? 1 : 3);
      TLine* l0 = new TLine(kQuadFirst, 0, kQuadLast, 0); l0->SetLineColor(kGray); l0->SetBit(kCanDelete); l0->Draw();
      Line(ex, eb, colData, 2)->Draw("L"); Line(ex, ez, colPred, 2, 11)->Draw("L"); Line(ex, ea, colAfter, 2)->Draw("L"); pd->RedrawAxis();
      if(q.role == kPrimary){
        auto it = e.after.find(p); const double aft = it == e.after.end() ? NAN : it->second; const Color_t lc = q.order > 0 && aft < e.set.primADC ? kOrange+7 : frameCol;
        Text(0.18, 0.89, Form("P%d %s S%d  %s", p, q.order == 0 ? "PRIMARY" : "prim.", q.siab, q.sat ? "SAT" : Form("A %.0f", q.A)), 0.075, lc);
        Text(0.18, 0.81, Form("raw %.0f #rightarrow %.0f ADC", q.yRaw, aft), 0.07, lc); }
      else { Text(0.18, 0.89, Form("P%d %s%s  %s", p, q.role == kMate ? "SIAB" : "quad", (q.nOwn + q.nQ) ? "" : ", not corr.", std::isfinite(q.A) ? Form("A %.0f", q.A) : ""), 0.075, frameCol);
        Text(0.18, 0.81, Form("%.0f #rightarrow %.0f ADC  (n %.0f)", e.rmsB[p], e.rmsA[p], q.rms), 0.07, kMagenta+2); } }
    e.Save(c, Form("quadrant_Q%d", Q.q)); }

  // =====================================================================================
  //  fit page per SIAB with primaries (applyMultiSIAB.C:551-580): the primaries' joint fit (fitNsource.h) as the correction uses it
  //  data = raw signal minus the other SIABs' quadrant crosstalk as subtracted (xQ; zero with one SIAB with primaries in the quadrant)
  // =====================================================================================
  inline void FitPage(const Ev& e, const SIABFit& S){
    const Result& r = *e.r; const fitN::Result& F = S.F; const int Ns = F.s.size(); if(!Ns) return;
    const int ncol = std::min(Ns, 3), nrow = (Ns + 2)/3; const double HD = 260; const double hs = ncol == 1 ? 0.040 : ncol == 2 ? 0.075 : 0.12;
    const TString tAx = Form("time after P%d's peak sample [ns]", e.ref);
    TCanvas c(Form("cf%d", S.siab), "fit", 800*ncol, HD + 700*nrow); TPad hd("hd", "", 0, 1 - HD/(HD + 700*nrow), 1, 1); hd.Draw(); hd.cd();
    Text(0.005, 0.76, Form("#bf{%s} S%d (Q%d, #%d%s): %d primaries fitted together, mutual crosstalk x %.3f delayed %s (K_{S} = %s)", e.label.Data(), S.siab, S.quad, S.order + 1, S.trigger ? ", trigger SIAB" : "", Ns, F.xscale,
                           e.DS(F.xshift).Data(), S.K.fixed ? "fixed 1" : Form("%.3f, #delta_{S} %s", S.K.K, e.DS(S.K.d).Data())), hs);
    Text(0.005, 0.52, Form("data = raw #minus the other SIABs' quadrant crosstalk as subtracted.  Joint chi2/ndf %.2f, flags %s, %d stages, %d rounds %s", F.ndf ? F.chi2w/F.ndf : NAN, F.Flags().c_str(), S.stages, S.rounds, StopText(S.converged, S.cycled)), hs);
    Text(0.005, 0.10, Form("#bullet data the fit sees   #color[%d]{#circ raw}   #color[%d]{other SIABs' crosstalk removed}   #color[%d]{joint model}   #color[%d]{own pulse}   #color[%d]{own SIAB's crosstalk}   #color[%d]{#bf{after}}", kGray+1, colQx, colModel, colOwn, colCross, colAfter), hs);
    for(int i = 0; i < Ns; i++){ const fitN::Src& s = F.s[i]; const int p = s.pix; const int col = i % 3, row = i / 3;
      const double x0 = (double)col/ncol, x1 = (double)(col + 1)/ncol, yTop = 1 - HD/(HD + 700*nrow), rowH = 700.0/(HD + 700*nrow), y1 = yTop - row*rowH, y0 = std::max(0.0, y1 - rowH);
      std::vector<double> tx, yv, yr, qx, cr, own, model, res, aft; const std::vector<float>* PT = s.sat ? nullptr : e.lib->Primary(p);
      double lo = 0, hi = 0, rlo = 0, rhi = 0; bool anyQ = false;
      for(int n = 0; n < NS; n++){ const double tt = e.tns(n); if(tt < kFitFirstNs || tt > kFitLastNs) continue; tx.push_back(tt);
        const double xq = e.Xq(p, n), y = e.yB(p, n) - xq, x = e.Xo(p, n); yv.push_back(y); yr.push_back(e.yB(p, n)); qx.push_back(xq); cr.push_back(x); aft.push_back(e.yA(p, n));
        if(xq != 0) anyQ = true;
        for(double v : {y, x, aft.back(), yr.back(), xq}){ lo = std::min(lo, v); hi = std::max(hi, v); }
        if(PT){ const double o = s.A*xtalk::Interp(*PT, 10.0*n - s.t); own.push_back(o); model.push_back(o + x); res.push_back(y - o - x); rlo = std::min(rlo, res.back()); rhi = std::max(rhi, res.back()); } }
      c.cd(); TPad* top = new TPad(Form("t%d_%d", S.siab, i), "", x0, y0 + 0.28*rowH, x1, y1); top->SetBit(kCanDelete); top->SetMargin(0.13, 0.03, 0.03, 0.12); top->Draw(); top->cd();
      TH1F* ft = Frame(Form("ff%d_%d", S.siab, i), kFitFirstNs, kFitLastNs, lo, hi, "", "signal [ADC]", 0.05); ft->GetXaxis()->SetLabelSize(0);
      if(PT) Shade(10.0*(s.k0 + fit2p::kFitFirst - e.k0) - 5, 10.0*(s.k0 + fit2p::kFitLast - e.k0) + 5, ft->GetMinimum(), ft->GetMaximum(), kYellow, 0.25);
      HLine(kFitFirstNs, kFitLastNs, 0, kGray+1, 2); Line(tx, cr, colCross, 3)->Draw("L"); if(anyQ){ Line(tx, qx, colQx, 3, 7)->Draw("L"); Points(tx, yr, kGray+1, 24, 0.7)->Draw("P"); }
      if(PT){ Line(tx, own, colOwn, 2)->Draw("L"); Line(tx, model, colModel, 3)->Draw("L"); } Line(tx, aft, colAfter, 2)->Draw("L");
      Points(tx, yv, colData, 20, 0.9)->Draw("P"); top->RedrawAxis();
      auto it = e.after.find(p); const double af = it == e.after.end() ? NAN : it->second;
      Text(0.14, 0.90, Form("#bf{%s P%d}  raw %.0f #rightarrow %.0f ADC without the others' crosstalk", i == 0 ? "PRIMARY" : Form("primary #%d", i + 1), p, r.pix[p].yRaw, af), 0.046);
      Text(0.50, 0.70, s.sat ? Form("SATURATED, floor run %d", s.nFloor) : Form("A = %.0f ADC (alone %.0f)", s.A, s.A1), 0.050, colModel);
      Text(0.50, 0.62, s.sat ? Form("t_{half} %+.2f ns", s.thalf - 10.0*e.k0) : Form("t_{0} %+.2f ns", s.t - 10.0*e.k0), 0.046, colModel);
      c.cd(); TPad* bot = new TPad(Form("b%d_%d", S.siab, i), "", x0, y0, x1, y0 + 0.28*rowH); bot->SetBit(kCanDelete); bot->SetMargin(0.13, 0.03, 0.30, 0.04); bot->Draw(); bot->cd();
      if(PT){ Frame(Form("fr%d_%d", S.siab, i), kFitFirstNs, kFitLastNs, rlo, rhi, tAx, "data - model", 0.11); HLine(kFitFirstNs, kFitLastNs, 0, kGray+1, 2); Line(tx, res, colModel, 2)->Draw("L"); bot->RedrawAxis(); }
      else Text(0.5, 0.5, "saturated: no amplitude fit; its half-height time is measured with the others' crosstalk removed", 0.09, kGray+2, 22); }
    e.Save(c, Form("fit_S%d", S.siab)); }

  // =====================================================================================
  //  K pages (NEW): the joint fit of CrosstalkRemoval.h JointK, for a SIAB (K_S, delta_S) or a quadrant (K_Q, delta_Q)
  // =====================================================================================
  struct RoundK { int stage = 1, nStage = 1, round = 0; double K = NAN, Kerr = NAN, d = 0; bool conv = false; };
  // the K after every round, read back from the model's history lines (CrosstalkRemoval.h:444-446 SIAB, :506-507 quadrant)
  inline std::vector<RoundK> RoundsOf(const std::vector<std::string>& hist, bool isQ){ std::vector<RoundK> v;
    for(const std::string& h : hist){ RoundK k; const char* s = h.c_str();
      if(isQ){ const char* p = strstr(s, "round "); if(!p || sscanf(p, "round %d: K_Q %lf +- %lf, delta_Q %lf", &k.round, &k.K, &k.Kerr, &k.d) != 4) continue; }
      else { const char* p = strstr(s, "stage "); if(!p || sscanf(p, "stage %d/%d round %d", &k.stage, &k.nStage, &k.round) != 3) continue;
        const char* q = nullptr; for(const char* t = strstr(s, "-> K "); t; t = strstr(t + 1, "-> K ")) q = t;
        if(!q || sscanf(q, "-> K %lf +- %lf, delta %lf", &k.K, &k.Kerr, &k.d) != 3) continue; }
      k.conv = strstr(s, "CONVERGED") != nullptr; v.push_back(k); }
    return v; }

  // map of the own signals A_i of a pixel set (SIAB or quadrant): diverging colours on +-max|A| of the non-primaries; primaries and pixels
  // without an own signal in grey with their label; text per cell = A_i and its error (Q = from the quadrant step)
  inline void AMap(const Ev& e, TPad* pd, const std::vector<int>& pix, const char* title){
    const Result& r = *e.r; int x0, x1, y0, y1; BoxOf(pix, x0, x1, y0, y1); const int nx = x1 - x0 + 1, ny = y1 - y0 + 1;
    TH2F* h = new TH2F(Form("am_%s", pd->GetName()), "", nx, x0 - 0.5, x1 + 0.5, ny, y0 - 0.5, y1 + 0.5); h->SetDirectory(0); h->SetBit(kCanDelete);
    double amax = 0; for(int p : pix){ const Pixel& q = r.pix[p]; if(q.role != kPrimary && std::isfinite(q.A)) amax = std::max(amax, fabs(q.A)); }
    amax = std::max(10.0, ceil(amax));
    for(int p : pix){ const Pixel& q = r.pix[p]; if(q.role == kPrimary || !std::isfinite(q.A)) continue; int x, y; CamBin(p, x, y); h->SetBinContent(x - x0 + 1, y - y0 + 1, q.A == 0 ? 1e-6 : q.A); }
    pd->cd(); pd->SetMargin(0.10, 0.16, 0.10, 0.21);
    h->SetTitle(";Pixels along camera x axis;Pixels along camera y axis;own signal A_{i} [ADC]"); h->GetZaxis()->SetTitleOffset(1.3); h->SetMinimum(-amax); h->SetMaximum(amax);
    for(int i = 1; i <= nx; i++) h->GetXaxis()->SetBinLabel(i, Form("%d", x0 + i - 1)); for(int j = 1; j <= ny; j++) h->GetYaxis()->SetBinLabel(j, Form("%d", y0 + j - 1));   // integer pixel coordinates
    h->GetXaxis()->SetLabelSize(0.05); h->GetYaxis()->SetLabelSize(0.05); h->Draw("COLZ"); pd->Update();
    if(TPaletteAxis* pal = (TPaletteAxis*)h->GetListOfFunctions()->FindObject("palette")){ pal->SetX1NDC(0.86); pal->SetX2NDC(0.89); pal->SetY1NDC(0.10); pal->SetY2NDC(0.79); pd->Modified(); pd->Update(); }
    const double ts = std::min(0.045, 0.30/std::max(nx, ny));
    for(int p : pix){ const Pixel& q = r.pix[p]; int x, y; CamBin(p, x, y); const bool grey = q.role == kPrimary || !std::isfinite(q.A);
      if(grey){ TBox* b = new TBox(x - 0.5, y - 0.5, x + 0.5, y + 0.5); b->SetFillColor(q.role == kPrimary ? kGray+1 : kGray); b->SetLineWidth(0); b->SetBit(kCanDelete); b->Draw(); }
      TBox* fr = new TBox(x - 0.5, y - 0.5, x + 0.5, y + 0.5); fr->SetFillStyle(0); fr->SetLineColor(kGray+2); fr->SetLineWidth(1); fr->SetBit(kCanDelete); fr->Draw();
      TString l1 = Form("P%d", p), l2;
      if(q.role == kPrimary) l2 = q.sat ? "prim. SAT" : Form("prim. %.0f", q.A);
      else if(!q.ok) l2 = "unreadable"; else if(!q.use) l2 = "flat"; else if(!std::isfinite(q.A)) l2 = "no fit";
      else { l2 = Form("%.0f", q.A); l1 += Form(" #pm%.0f%s", q.Aerr, q.fitStep == 3 ? " Q" : ""); }
      TLatex* a = new TLatex(x, y + 0.18, l1); a->SetTextAlign(22); a->SetTextSize(0.75*ts); a->SetTextFont(42); a->SetBit(kCanDelete); a->Draw();
      TLatex* b = new TLatex(x, y - 0.16, l2); b->SetTextAlign(22); b->SetTextSize(ts); b->SetTextFont(62); b->SetBit(kCanDelete); b->Draw(); }
    for(const SIABFit& S : r.siabs){ int a0, a1, b0, b1; BoxOf(SiabPix(S.siab), a0, a1, b0, b1); if(a1 < x0 || a0 > x1 || b1 < y0 || b0 > y1) continue;
      TBox* b = new TBox(std::max(a0, x0) - 0.46, std::max(b0, y0) - 0.46, std::min(a1, x1) + 0.46, std::min(b1, y1) + 0.46); b->SetFillStyle(0); b->SetLineColor(kOrange+1); b->SetLineWidth(4); b->SetBit(kCanDelete); b->Draw(); }
    Text(0.10, 0.945, title, 0.040);
    Text(0.10, 0.895, Form("colour: A_{i} of non-primaries, #pm%.0f ADC; dark grey = primaries (A in text), light grey = no own fit", amax), 0.030);
    Text(0.10, 0.855, "text: P#, #pm error (Q = from the quadrant step), A_{i} [ADC]; orange = SIABs with primaries", 0.030); }

  // summary page: (a) chi2/ndf vs delay, (b) K vs delay, (c) K after every round, (d) A_i map
  inline void KSummaryPage(const Ev& e, const KFit& K, bool isQ, const std::vector<RoundK>& rk, double Klogged, double dLogged, const std::vector<int>& mapPix,
                           const TString& l1, const TString& l2, const TString& l3, const TString& fname){
    const char* kn = isQ ? "K_{Q}" : "K_{S}"; const char* dn = isQ ? "#delta_{Q}" : "#delta_{S}";
    TCanvas c(Form("ck_%s", fname.Data()), "K", 2600, 2200); TPad hd("hdk", "", 0, 0.90, 1, 1); hd.Draw(); hd.cd();
    Text(0.005, 0.72, l1, 0.13); Text(0.005, 0.42, l2, 0.13); Text(0.005, 0.12, l3, 0.13);
    TPad* pd[4]; const double xs0[4] = {0, 0.5, 0, 0.5}, ys0[4] = {0.45, 0.45, 0, 0};
    for(int i = 0; i < 4; i++){ c.cd(); pd[i] = new TPad(Form("kp%d", i), "", xs0[i], ys0[i], xs0[i] + 0.5, ys0[i] + 0.45); pd[i]->SetBit(kCanDelete); pd[i]->SetMargin(0.12, 0.04, 0.11, 0.21); pd[i]->Draw(); }
    std::vector<double> gx, gc, gk; for(size_t i = 0; i < K.gD.size(); i++){ gx.push_back(10.0*K.gD[i]); gc.push_back(K.gChi[i]); gk.push_back(K.gK[i]); }
    int ib = -1; for(size_t i = 0; i < K.gD.size(); i++) if(fabs(K.gD[i] - K.d) < 1e-9) ib = i;
    const double dlo = 10.0*(isQ ? e.set.dQmin : e.set.dSmin) - 2, dhi = 10.0*(isQ ? e.set.dQmax : e.set.dSmax) + 2;
    auto Range = [](const std::vector<double>& v, double& lo, double& hi){ lo = 1e300; hi = -1e300; for(double w : v) if(std::isfinite(w)){ lo = std::min(lo, w); hi = std::max(hi, w); } if(!(hi > lo)){ lo = (lo < 1e299 ? lo : 0) - 1; hi = lo + 2; } };
    { pd[0]->cd(); double lo, hi; Range(gc, lo, hi); TH1F* f = Frame("ka", dlo, dhi, lo, hi, Form("delay %s of the predicted crosstalk [ns]", dn), "#chi^{2}/ndf of the joint fit", 0.045, 0); f->GetYaxis()->SetTitleOffset(1.3);
      std::vector<double> x, y; for(size_t i = 0; i < gx.size(); i++) if(std::isfinite(gc[i])){ x.push_back(gx[i]); y.push_back(gc[i]); }
      if(!x.empty()){ Line(x, y, kGreen+3, 1)->Draw("L"); Points(x, y, kGreen+3, 24, x.size() > 25 ? 0.9 : 1.6)->Draw("P"); }
      if(ib >= 0 && std::isfinite(gc[ib])) Points({gx[ib]}, {gc[ib]}, colAfter, 20, 3.0)->Draw("P"); pd[0]->RedrawAxis();
      Text(0.12, 0.945, Form("#bf{(a) The delay}: whole fit redone at each %s (%g-sample grid)", dn, e.set.dStep), 0.036);
      Text(0.12, 0.895, Form("#color[%d]{#bf{used: %s = %s (%s), #chi^{2}/ndf %.3f}}%s;  ndf %d", colAfter, dn, e.DS(K.d).Data(), e.Ns(K.d).Data(), K.ndf ? K.chi2/K.ndf : NAN, K.dEdge ? "  AT THE GRID END" : "", K.ndf), 0.032);
      Text(0.12, 0.855, K.fixed ? "K fixed 1, delay 0: not fitted (lone primary with AS_LONEK1 1, or fewer than 4 receivers)" : "the last round of the last stage; lowest #chi^{2} wins (ties: smaller |delay|)", 0.030); }
    { pd[1]->cd(); double lo, hi; Range(gk, lo, hi); lo = std::min(lo, 0.0); hi = std::max(hi, 1.0);
      TH1F* f = Frame("kb", dlo, dhi, lo, hi, Form("delay %s of the predicted crosstalk [ns]", dn), Form("%s at that delay", kn), 0.045, 0); f->GetYaxis()->SetTitleOffset(1.3);
      HLine(dlo, dhi, 1.0, kGray+1, 2); HLine(dlo, dhi, 0.0, kGray+1, 3);
      std::vector<double> x, y; for(size_t i = 0; i < gx.size(); i++) if(std::isfinite(gk[i])){ x.push_back(gx[i]); y.push_back(gk[i]); }
      if(!x.empty()){ Line(x, y, colK, 1)->Draw("L"); Points(x, y, colK, 24, x.size() > 25 ? 0.9 : 1.6)->Draw("P"); }
      if(ib >= 0 && std::isfinite(gk[ib])) Points({gx[ib]}, {gk[ib]}, colAfter, 20, 3.0)->Draw("P"); pd[1]->RedrawAxis();
      Text(0.12, 0.945, Form("#bf{(b) %s at each delay} (closed form, every A_{i} eliminated)", kn), 0.036);
      Text(0.12, 0.895, Form("#color[%d]{#bf{used: %s = %.3f #pm %.3f}} (error x #sqrt{max(1, #chi^{2}/ndf)});  dashed 1, dotted 0", colAfter, kn, K.K, K.Kerr), 0.032);
      Text(0.12, 0.855, std::isfinite(K.checkK) ? Form("check: the full normal matrix gives %.6f (|dK| %.1e)", K.checkK, fabs(K.checkK - K.K)) : "check: not run (AS_VERBOSE 0 and AS_CHECK 0)", 0.030); }
    { pd[2]->cd(); std::vector<double> x, y; for(size_t i = 0; i < rk.size(); i++){ x.push_back(i + 1); y.push_back(rk[i].K); }
      double lo, hi; Range(y, lo, hi); if(std::isfinite(Klogged)){ lo = std::min(lo, Klogged); hi = std::max(hi, Klogged); } lo = std::min(lo, 0.0); hi = std::max(hi, 1.0);
      const int nr = std::max<int>(rk.size(), 1); const double xr = nr + 1;     // 0 .. N+1: integer ticks at the rounds
      TH1F* f = Frame("kc", 0, xr, lo, hi, isQ ? "round of the quadrant step" : "round (all stages in order)", Form("%s after the round", kn), 0.045, 0); f->GetYaxis()->SetTitleOffset(1.3);
      if(nr + 1 <= 20) f->GetXaxis()->SetNdivisions(nr + 1, kFALSE);
      HLine(0, xr, 1.0, kGray+1, 2); HLine(0, xr, 0.0, kGray+1, 3); HLine(0, xr, K.K, colAfter, 1, 3);
      if(std::isfinite(Klogged)) HLine(0, xr, Klogged, colK, 7, 3);
      const Color_t sc[6] = {kAzure+2, kGreen+2, kRed+1, kViolet+1, kOrange+1, kCyan+2};
      for(size_t i = 0; i < rk.size(); ){ size_t j = i; std::vector<double> sx, sy; while(j < rk.size() && rk[j].stage == rk[i].stage){ sx.push_back(j + 1); sy.push_back(rk[j].K); j++; }
        const Color_t cc = sc[(rk[i].stage - 1) % 6]; Line(sx, sy, cc, 2)->Draw("L"); Points(sx, sy, cc, 20, 1.4)->Draw("P");
        if(!isQ){ TLatex* t = new TLatex(sx[0], hi + 0.02*(hi - lo), Form("stage %d", rk[i].stage)); t->SetTextSize(0.025); t->SetTextColor(cc); t->SetTextAlign(11); t->SetBit(kCanDelete); t->Draw(); }
        i = j; }
      pd[2]->RedrawAxis();
      Text(0.12, 0.945, isQ ? "#bf{(c) K_{Q} after every round of the quadrant step}" : "#bf{(c) K_{S} after every round}, stage m = the m brightest primaries in", 0.036);
      Text(0.12, 0.895, Form("#color[%d]{#bf{solid: %s used %.3f}}%s", colAfter, kn, K.K, std::isfinite(Klogged) ? Form(";  #color[%d]{dashed: after the quadrant step (logged only) %.3f, #delta %s}", colK, Klogged, e.DS(dLogged).Data()) : ""), 0.032);
      Text(0.12, 0.855, Form("%zu rounds; stop: |dK| < %g, same delay, |dA| < %g ADC, |dt| < %g ns", rk.size(), e.set.tolK, e.set.tolA, e.set.tolT), 0.030); }
    // (d) A_i map, on a diverging palette (blue - white - red), restored afterwards
    const int nc0 = gStyle->GetNumberContours();
    { Double_t st[3] = {0, 0.5, 1}, rd[3] = {0.13, 1.0, 0.70}, gn[3] = {0.40, 1.0, 0.09}, bl[3] = {0.71, 1.0, 0.16};
      TColor::CreateGradientColorTable(3, st, rd, gn, bl, 99); gStyle->SetNumberContours(99); }
    AMap(e, pd[3], mapPix, isQ ? "#bf{(d) Own signals A_{i} in the quadrant} (final values)" : "#bf{(d) Own signals A_{i} in the SIAB} (final values)");
    e.Save(c, fname);
    gStyle->SetPalette(kBird); gStyle->SetNumberContours(nc0); }

  // receivers page: every pixel of the set in camera layout; black = the data that fit sees, red = A_i P_i + K Z_i, components, residual
  //  SIAB (isQ false): data = y - xQ (other SIABs' part as subtracted) [- own pulse for a primary], model = A_i P_i + x_own (K_S Z_i, delta_S)
  //  quadrant (isQ true): data = y - x_own (own SIAB's part, K_S fixed) [- own pulse for a primary], model = A_i P_i + x_Q (K_Q Z_i, delta_Q)
  //  residual = y - A_i P_i - x_own - x_Q in both (= the corrected signal minus its own pulse), grey band = +-1 sigma_i (the pixel's own noise)
  inline void ReceiversPage(const Ev& e, const std::vector<int>& pix, bool isQ, double tref, const TString& head1, const TString& fname){
    const Result& r = *e.r; int x0, x1, y0, y1; BoxOf(pix, x0, x1, y0, y1); const int nx = x1 - x0 + 1, ny = y1 - y0 + 1;
    const double PW = isQ ? 450 : 700, PH = isQ ? 420 : 620, HD = 230; const double W = PW*nx, H = HD + PH*ny, fH = 1 - HD/H;
    const double tlo = tref - 10.0*e.k0 + kResFirst - 60, thi = tref - 10.0*e.k0 + kResLast + 40, w0 = tref - 10.0*e.k0 + kResFirst, w1 = tref - 10.0*e.k0 + kResLast;
    TCanvas c(Form("cr_%s", fname.Data()), "receivers", W, H); TPad hd("hdr", "", 0, fH, 1, 1); hd.Draw(); hd.cd(); const double hs = isQ ? 0.13 : 0.16;
    Text(0.005, 0.74, head1, hs);
    Text(0.005, 0.44, isQ ? Form("#bullet data = y #minus own SIAB's crosstalk x K_{S} (fixed) [#minus own pulse for a primary]   #color[%d]{#bf{model = A_{i} P_{i} + K_{Q} Z_{i}}}   #color[%d]{own pulse A_{i} P_{i}}   #color[%d]{K_{Q} Z_{i} (other SIABs)}", colModel, colOwn, colQx)
                          : Form("#bullet data = y #minus other SIABs' crosstalk as subtracted [#minus own pulse for a primary]   #color[%d]{#bf{model = A_{i} P_{i} + K_{S} Z_{i}}}   #color[%d]{own pulse A_{i} P_{i}}   #color[%d]{K_{S} Z_{i} (own SIAB's primaries)}", colModel, colOwn, colCross), hs);
    Text(0.005, 0.12, Form("Bottom: #color[%d]{residual y #minus A_{i} P_{i} #minus all crosstalk subtracted}, grey #pm1#sigma_{i} (own noise).  Yellow: fit window %+.0f..%+.0f ns after the earliest primary.  x: ns after P%d's peak sample",
                           colAfter, kResFirst, kResLast, e.ref), hs);
    for(int p : pix){ const Pixel& q = r.pix[p]; int x, y; CamBin(p, x, y); const double px0 = double(x - x0)/nx, px1 = double(x - x0 + 1)/nx, py0 = fH*double(y - y0)/ny, py1 = fH*double(y - y0 + 1)/ny;
      c.cd(); TPad* top = new TPad(Form("rt%d", p), "", px0, py0 + 0.30*(py1 - py0), px1, py1); top->SetBit(kCanDelete); top->SetMargin(0.17, 0.03, 0.02, 0.22); top->Draw();
      c.cd(); TPad* bot = new TPad(Form("rb%d", p), "", px0, py0, px1, py0 + 0.30*(py1 - py0)); bot->SetBit(kCanDelete); bot->SetMargin(0.17, 0.03, 0.30, 0.03); bot->Draw();
      top->cd(); const bool prim = q.role == kPrimary;
      const bool recv = q.ok && q.use && !q.sat && (isQ ? q.nQ > 0 : q.nOwn > 0) && !(prim && !e.set.kSrc);
      const Color_t frameCol = prim ? kRed+1 : q.role == kMate ? kAzure+1 : kBlack;
      if(!recv){ TString why = !q.ok ? "not readable" : !q.use ? "flat" : q.sat ? "saturated primary: not a receiver" : prim && !e.set.kSrc ? "primary, AS_KSRC 0: not a receiver"
                               : isQ ? "no other SIAB's crosstalk: not a receiver" : prim ? "lone primary: no other primary's crosstalk" : "no crosstalk predicted: not a receiver";
        Text(0.18, 0.86, Form("P%d %s", p, prim ? (q.order == 0 ? "PRIMARY" : "primary") : q.role == kMate ? "SIAB" : "quad"), isQ ? 0.085 : 0.07, frameCol);
        Text(0.18, 0.50, why, isQ ? 0.075 : 0.06, kGray+2); continue; }
      std::vector<double> tx, dv, mv, ov, xv, rv;
      for(int n = 0; n < NS; n++){ const double tt = e.tns(n); if(tt < tlo || tt > thi) continue; tx.push_back(tt);
        const double y0v = e.yB(p, n), own = e.Own(p, n), xo = e.Xo(p, n), xq = e.Xq(p, n);
        const double d = isQ ? y0v - xo - (prim ? own : 0.0) : y0v - xq - (prim ? own : 0.0);
        const double k = isQ ? xq : xo, m = (prim ? 0.0 : own) + k;
        dv.push_back(d); mv.push_back(m); ov.push_back(prim ? 0.0 : own); xv.push_back(k); rv.push_back(y0v - own - xo - xq); }
      double lo = 0, hi = 0; for(auto* v : {&dv, &mv}) for(double w : *v){ lo = std::min(lo, w); hi = std::max(hi, w); }
      TH1F* ft = Frame(Form("rf%d", p), tlo, thi, lo, hi, "", "", isQ ? 0.075 : 0.06); ft->GetXaxis()->SetLabelSize(0); ft->GetXaxis()->SetNdivisions(505); ft->GetYaxis()->SetNdivisions(505);
      top->SetFrameLineColor(frameCol); top->SetFrameLineWidth(prim && q.order == 0 ? 5 : q.role == kQuad ? 1 : 3);
      Solid(w0, w1, ft->GetMinimum(), ft->GetMaximum(), kYellow-10); HLine(tlo, thi, 0, kGray+1, 2);
      if(!prim) Line(tx, ov, colOwn, 1)->Draw("L"); Line(tx, xv, isQ ? colQx : colCross, 2)->Draw("L"); Line(tx, mv, colModel, 2)->Draw("L");
      Points(tx, dv, colData, 7, 1.0)->Draw("P"); top->RedrawAxis();     // dots last; style 7: filled circles made this page ~35 s of PNG rendering
      const double ts = isQ ? 0.080 : 0.062;
      Text(0.18, 0.88, Form("P%d %s", p, prim ? Form("%s, own pulse A %.0f removed", q.order == 0 ? "PRIMARY" : "primary", q.A) : Form("%s  A_{i} %.0f #pm %.0f%s", q.role == kMate ? "SIAB" : "quad", q.A, q.Aerr, q.fitStep == 3 ? " (Q)" : "")), ts, frameCol);
      Text(0.18, 0.80, prim ? Form("rms %.0f #rightarrow %.0f ADC (n %.0f)", e.rmsB[p], e.rmsA[p], q.rms) : Form("t_{i} %+.1f ns, rms %.0f #rightarrow %.0f (n %.0f)", q.t - 10.0*e.k0, e.rmsB[p], e.rmsA[p], q.rms), 0.9*ts, kGray+3);
      bot->cd(); double R = 3*q.rms; for(double w : rv) R = std::max(R, fabs(w)); R = ceil(R/0.95);     // symmetric: round tick labels
      TH1F* fb = Frame(Form("rr%d", p), tlo, thi, -R, R, "", "", isQ ? 0.14 : 0.11); fb->SetMinimum(-R); fb->SetMaximum(R); fb->GetXaxis()->SetNdivisions(505); fb->GetYaxis()->SetNdivisions(504);
      Solid(tlo, thi, -q.rms, q.rms, kGray); HLine(tlo, thi, 0, kGray+2, 2); Line(tx, rv, colAfter, 1)->Draw("L"); bot->RedrawAxis(); }
    e.Save(c, fname); }

  // the K pages of one SIAB with primaries
  inline void SIABKPages(const Ev& e, const SIABFit& S){
    const std::vector<RoundK> rk = RoundsOf(S.hist, false);
    const TString l1 = Form("#bf{%s} S%d (Q%d, #%d%s), %zu primaries.  #bf{How K_{S} is found}: ONE joint fit over the SIAB's %d receivers, %d with their own A_{i}, t_{i} (%d at the time-grid end)",
                            e.label.Data(), S.siab, S.quad, S.order + 1, S.trigger ? ", trigger SIAB" : "", S.prim.size(), S.K.nRecv, S.K.nFree, S.K.nTEdge);
    const TString l2 = Form("y_{i}(t) = A_{i} P_{i}(t #minus t_{i}) + K_{S} #Sigma_{j primary #neq i} X_{ji}(t #minus 10#delta_{S} #minus t_{j}),  weights 1/max(1, #sigma_{i})^{2}, %+.0f..%+.0f ns after the earliest primary; primaries enter with their own fitted pulse removed (AS_KSRC %d); raw traces",
                            kResFirst, kResLast, e.set.kSrc);
    const TString l3 = Form("#color[%d]{#bf{K_{S} = %s}}, #chi^{2}/ndf %.2f;  %d stages, %d rounds, %s;  K of the first round %.3f;  K per stage: %s",
                            colAfter, S.K.fixed ? "1 (fixed), #delta_{S} 0" : Form("%.3f #pm %.3f, #delta_{S} = %s (%s)", S.K.K, S.K.Kerr, e.DS(S.K.d).Data(), e.Ns(S.K.d).Data()), S.K.ndf ? S.K.chi2/S.K.ndf : NAN,
                            S.stages, S.rounds, StopText(S.converged, S.cycled), S.Kfirst,
                            [&]{ TString t; for(size_t j = 0; j < S.stageK.size(); j++) t += Form("%s%.3f%s", j ? " " : "", S.stageK[j], S.stageConv[j] ? "" : (j < S.stageCycle.size() && S.stageCycle[j]) ? "(2C)" : "(NC)"); return t; }().Data());
    KSummaryPage(e, S.K, false, rk, S.KafterQ, S.dAfterQ, SiabPix(S.siab), l1, l2, l3, Form("ksum_S%d", S.siab));
    ReceiversPage(e, SiabPix(S.siab), false, S.tref, Form("#bf{%s} S%d: the K_{S} fit's receivers.  #color[%d]{K_{S} = %s}.  %d receivers, %d with own A_{i}, t_{i}.  Frames: red = primary (thick = brightest), blue = the SIAB's other pixels",
                                                          e.label.Data(), S.siab, colAfter, S.K.fixed ? "1 (fixed)" : Form("%.3f, #delta_{S} %s", S.K.K, e.DS(S.K.d).Data()), S.K.nRecv, S.K.nFree), Form("krecv_S%d", S.siab)); }

  // the K pages of one quadrant with primaries
  inline void QuadKPages(const Ev& e, const QuadFit& Q){
    const std::vector<RoundK> rk = RoundsOf(Q.hist, true);
    const TString l1 = Form("#bf{%s} Q%d, %zu SIAB(s) with primaries, %d primaries.  #bf{How K_{Q} is found}: ONE joint fit over the quadrant's %d pixels receiving another SIAB's crosstalk, %d with their own A_{i}, t_{i} (%d at the time-grid end)",
                            e.label.Data(), Q.q, Q.fits.size(), Q.nSrc, Q.K.nRecv, Q.K.nFree, Q.K.nTEdge);
    const TString l2 = Form("y_{i}(t) #minus K_{S} Z_{own SIAB, i} = A_{i} P_{i}(t #minus t_{i}) + K_{Q} #Sigma_{j primary of another SIAB} X_{ji}(t #minus 10#delta_{Q} #minus t_{j}),  #delta_{Q} %+.0f..%+.0f ns;  K_{S}, #delta_{S} fixed; with #geq 2 SIABs the primaries' A, t refit each round",
                            10*e.set.dQmin, 10*e.set.dQmax);
    const TString l3 = Form("#color[%d]{#bf{K_{Q} = %s}}, #chi^{2}/ndf %.2f;  %d rounds, %s", colAfter, Q.K.fixed ? "1 (fixed), #delta_{Q} 0" : Form("%.3f #pm %.3f, #delta_{Q} = %s (%s)", Q.scQ, Q.K.Kerr, e.DS(Q.dQ).Data(), e.Ns(Q.dQ).Data()),
                            Q.K.ndf ? Q.K.chi2/Q.K.ndf : NAN, Q.rounds, StopText(Q.converged, Q.cycled));
    KSummaryPage(e, Q.K, true, rk, NAN, NAN, QuadPix(Q.q), l1, l2, l3, Form("kquad_Q%d", Q.q));
    ReceiversPage(e, QuadPix(Q.q), true, Q.tref, Form("#bf{%s} Q%d: the K_{Q} fit's receivers.  #color[%d]{K_{Q} = %s}.  %d receivers, %d with own A_{i}, t_{i}.  Frames: red = primary, blue = SIAB with primaries, black = SIAB without",
                                                      e.label.Data(), Q.q, colAfter, Q.K.fixed ? "1 (fixed)" : Form("%.3f, #delta_{Q} %s", Q.scQ, e.DS(Q.dQ).Data()), Q.K.nRecv, Q.K.nFree), Form("krecv_Q%d", Q.q)); }

  // ---- all pages of one event ----
  inline void AllPages(Ev& e){
    const Result& r = *e.r;
    // time origin: the first SIAB's brightest primary's peak sample (applyMultiSIAB.C:456); no primaries: the brightest pixel's
    e.ref = !r.siabs.empty() ? r.siabs[0].prim[0] : r.brightest; e.k0 = 240;
    if(!r.siabs.empty() && !r.siabs[0].F.s.empty()) e.k0 = r.siabs[0].F.s[0].k0;
    else if(e.ref >= 0){ const Short_t* rr = e.raw + e.ref*NS; e.k0 = std::min_element(rr + fit2p::kW0, rr + fit2p::kW1 + 1) - rr; }
    TStopwatch sw; std::string tt; auto Lap = [&](const char* k){ tt += Form(" %s %.1f s", k, sw.RealTime()); sw.Start(); };
    CameraPage(e); Lap("camera");
    for(const QuadFit& Q : r.quads) QuadrantPage(e, Q); Lap("quadrant");
    for(const SIABFit& S : r.siabs) FitPage(e, S); Lap("fit");
    if(e.set.signals){ for(const SIABFit& S : r.siabs) SIABKPages(e, S); Lap("K_S");
      for(const QuadFit& Q : r.quads) QuadKPages(e, Q); Lap("K_Q"); }
    else if(e.verbose) printf("  pages: AS_SIGNALS 0 - no K pages (the old K's pages are applyMultiSIAB.C's)\n");
    if(e.verbose) printf("  page times:%s\n", tt.c_str()); }
}
#endif
