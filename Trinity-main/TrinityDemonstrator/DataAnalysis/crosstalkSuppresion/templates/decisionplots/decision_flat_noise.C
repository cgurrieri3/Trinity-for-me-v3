// =====================================================================================
//  decision_flat_noise.C  (crosstalkremoval Phase 4, Step 1 decision pages, new 2026-11-04)
//
//  Pages for two decisions (your requests: "I need a plot explaining this" for the "20 flat channels" state, "show me the
//  events" for the saturated quadrant noise cut). P157 with your production settings (pedestal samples 0-99, 10% held-out,
//  nights 20241001-20251231, no hand vetoes, glitch-night veto): decisionplots/run_decision_builds.sh.
//  Every event of response157_ped0/events.txt (unsaturated) and response157sat_ped0/events.txt (saturated) is read again from
//  the raw files: each channel's pedestal mean and rms over samples 0-99, and the traces y = pedestal - raw.
//
//  FLAT STATE: the 20 channels of CHECKLIST.md Phase 6 (P6 P9 P38 ... P244, dc::kFlat). An event is in the flat state when at
//    least kFlatMin of them have rms < 3 ADC (the apply macros' "flat channel" level) in samples 150-219: they are flat only
//    from about sample 100 on, so the pedestal window 0-99 does not show it (the pedestal itself stays 0-99).
//    flat_camera.png    pedestal rms on the camera: a flat-state event, a normal event of the same night, and how often each
//                       channel is below 3 ADC
//    flat_rms.png       per event, how many of the 20 are below 3 ADC; their rms in flat-state vs normal events
//    flat_by_date.png   P157 events and flat-state events per night
//    flat_response.png  P156 (mate) and P201 (quadrant) mean response, flat-state vs normal events, unsaturated (A >= 1500 ADC)
//                       and saturated, aligned on t0 / t_half
//    flat_heldout.png   held-out rms before / after the correction (mates, quadrant), flat-state events red
//  NOISE CUT (saturated quadrant pixels): buildtemplates_sat.C leaves a quadrant pixel's event out when its pedestal rms is
//    above NOISEMAX x the pixel's median over the build events (now 1.5).
//    noise_ratio.png         rms / median of every quadrant pixel in every build event, by period; mean quadrant noise by night
//    noise_kept_removed.png  the traces of KEPT and REMOVED build events (floor run 2) for P201 and the two quadrant pixels the
//                            1.5x cut removes most, with the templates at 1.5x and without the cut
//    noise_templates.png     the quadrant class-mean template per floor run with the cut at 1.5x / 3x / none
//    noise_kept_per_pixel.png  events used per quadrant pixel and floor run under each choice (proportionality.txt)
//  summary.txt with the numbers.
//  Usage (rootandexact.sif, from templates/): root -l -b -q 'decisionplots/decision_flat_noise.C+'
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IPlotTools.h"
#include "../../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include "decision_common.h"
#include <TCanvas.h>
#include <TPad.h>
#include <TH1F.h>
#include <TH2F.h>
#include <TGraph.h>
#include <TLegend.h>
#include <TStyle.h>
#include <TSystem.h>
#include <TPaletteAxis.h>
#include <algorithm>
#include <numeric>
#include <set>
#include <cstdio>

using namespace dc;
namespace {
  const int    kSource = 157, kPedFirst = 0, kPedLast = 99, kFlatMin = 15;
  // flatness is tested on the NOISE in samples 150-219, not on the pedestal window: in the flat state the 20 channels are
  // flat only from about sample 100 on (rms ~1.4 ADC in 150-219, 300-399, 400-499) and noisy before (~4.8 ADC in 0-99).
  // The pedestal itself stays samples 0-99.
  const int    kFlatFirst = 150, kFlatLast = 219;
  const double kFlatADC = 3.0;
  const char*  kOut = "decisionplots/flat_noise";
  const double kBinNs = 5.0, kU0 = -150, kU1 = 600;                       // response pages: 5 ns bins
  const int    kNb = (int)((kU1 - kU0)/kBinNs);
  const int    kPeriod = 20250701;                                       // noise groups (CHECKLIST Phase 6: low group only from 2025-07)
  struct E {
    std::string img, night, file, sample; long ev = 0; double A = 0, t = 0; int run = 0, rej = 0; bool ok = false, flat = false;
    std::vector<float> rms, rmsLate; int nFlatLow = 0;
    std::map<int, std::vector<float>> y;                                 // stored traces (pedestal - raw), selected channels
  };
  std::vector<E> ReadEv(const char* fn, bool sat){
    std::vector<E> v; std::ifstream in(fn); std::string l;
    while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream is(l); E e; std::string why;
      if(!sat){ double ape, chi, res; int pk; is >> e.img >> e.night >> e.file >> e.ev >> e.sample >> e.A >> ape >> e.t >> pk >> chi >> res >> e.rej >> why; }
      else { int ff, epx; double ac, ep, res; is >> e.img >> e.night >> e.file >> e.ev >> e.sample >> e.run >> ff >> e.t >> ac >> ep >> epx >> res >> e.rej >> why; e.A = ac; }
      v.push_back(e); }
    return v; }
  // held-out summary: image -> {mates_before, mates_after, quad_before, quad_after}
  std::map<std::string, std::vector<double>> ReadHeld(const char* fn, bool sat){
    std::map<std::string, std::vector<double>> m; std::ifstream in(fn); std::string l;
    while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream is(l); std::vector<std::string> t; std::string w; while(is >> w) t.push_back(w);
      if(t.size() < 11) continue;
      const int o = sat ? 5 : 5;                                         // mates_before is column 6 in both (0-based 5)
      m[t[0]] = {atof(t[o].c_str()), atof(t[o+1].c_str()), atof(t[o+3].c_str()), atof(t[o+4].c_str())}; }
    return m; }
  // proportionality.txt of buildtemplates_sat.C: run pixel SIAB x y class peak err u events noise predErr calibrated...
  std::map<std::pair<int,int>, int> ReadUsed(const char* fn){
    std::map<std::pair<int,int>, int> m; std::ifstream in(fn); std::string l;
    while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream is(l); int r, p, s, x, y, n; std::string cl; double pk, er, u;
      if(is >> r >> p >> s >> x >> y >> cl >> pk >> er >> u >> n) m[{r, p}] = n; }
    return m; }
  void Accum(std::vector<double>& s, std::vector<double>& n, const std::vector<float>& y, double t0, double scale){
    for(int k = 0; k < kSamples; k++){ const double u = 10.0*k - t0; if(u < kU0 || u >= kU1) continue; const int b = (int)((u - kU0)/kBinNs); s[b] += y[k]*scale; n[b] += 1; } }
  TGraph* MeanGraph(const std::vector<double>& s, const std::vector<double>& n, Color_t c, int w, int st = 1){
    std::vector<double> x, yy; for(int b = 0; b < kNb; b++) if(n[b] > 0){ x.push_back(kU0 + (b + 0.5)*kBinNs); yy.push_back(s[b]/n[b]); }
    TGraph* g = new TGraph(x.size(), x.data(), yy.data()); g->SetLineColor(c); g->SetLineWidth(w); g->SetLineStyle(st); g->SetBit(kCanDelete); return g; }
  double PeakTime(TGraph* g, double lo, double hi, bool positive){ double best = positive ? -1e30 : 1e30, at = 0;
    for(int i = 0; i < g->GetN(); i++){ double x, y; g->GetPoint(i, x, y); if(x < lo || x > hi) continue; if(positive ? y > best : y < best){ best = y; at = x; } } return at; }
}

void decision_flat_noise(int WHICH = 3)   // 1 = flat pages, 2 = noise pages (flat-state events left out), 3 = both
{
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gStyle->SetPalette(kBird); gSystem->mkdir(kOut, kTRUE);
  const char* RU = "decisionplots/response157_ped0"; const char* RS = "decisionplots/response157sat_ped0";
  std::vector<E> U = ReadEv(Form("%s/events.txt", RU), false), S = ReadEv(Form("%s/events.txt", RS), true);
  std::vector<int> quad; for(int p = 0; p < kPixels; p++) if(Cls(kSource, p) == 2) quad.push_back(p);
  std::set<int> flatSet(kFlat, kFlat + 20);
  // ---- read every event once ----
  RawReader rr; int nBad = 0;
  for(int k = 0; k < 2; k++){
    std::vector<E>& V = k == 0 ? U : S;
    std::vector<int> order(V.size()); std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](int a, int b){ return V[a].file != V[b].file ? V[a].file < V[b].file : V[a].ev < V[b].ev; });
    for(int i : order){ E& e = V[i]; RawEvent R = rr.get(e.file, e.night, e.ev); if(!R.ok){ nBad++; continue; }
      e.rms.assign(kPixels, 0); e.rmsLate.assign(kPixels, -1);
      for(int c = 0; c < kPixels; c++){ const auto& tr = R.tr[c]; if((int)tr.size() < kSamples){ e.rms[c] = -1; continue; }
        const double m = Mean(tr, kPedFirst, kPedLast); e.rms[c] = Rms(tr, kPedFirst, kPedLast, m);
        { const double ml = Mean(tr, kFlatFirst, kFlatLast); e.rmsLate[c] = Rms(tr, kFlatFirst, kFlatLast, ml); }
        const bool keep = c == 156 || c == 201 || (k == 1 && Cls(kSource, c) == 2);
        if(keep){ std::vector<float>& y = e.y[c]; y.resize(kSamples); for(int n = 0; n < kSamples; n++) y[n] = m - tr[n]; } }
      for(int c : kFlat) if(e.rmsLate[c] >= 0 && e.rmsLate[c] < kFlatADC) e.nFlatLow++;
      e.flat = e.nFlatLow >= kFlatMin; e.ok = true; }
  }
  FILE* sum = fopen(Form("%s/%s", kOut, WHICH == 2 ? "summary_noise.txt" : "summary.txt"), "w");
  fprintf(sum, "# Flat-state and noise-cut decision numbers (decision_flat_noise.C, %s). P157, pedestal 0-99. %d events not readable.\n", TDatime().AsSQLString(), nBad);
  fprintf(sum, "# flat state = >= %d of the 20 channels (%s) with rms < %.0f ADC in samples 150-219 (the pedestal stays 0-99)\n", kFlatMin, "P6 P9 P38 P41 P65 P78 P84 P97 P110 P116 P134 P137 P166 P169 P193 P206 P212 P225 P238 P244", kFlatADC);
  fprintf(sum, "# the flat-state events: chain image night file event sample(build/heldout) channels_below_3ADC\n");
  for(int k = 0; k < 2; k++) for(auto& e : (k == 0 ? U : S)) if(e.ok && e.flat) fprintf(sum, "FLAT %s %s %s %s %ld %s %d\n", k == 0 ? "unsat" : "sat", e.img.c_str(), e.night.c_str(), e.file.c_str(), e.ev, e.sample.c_str(), e.nFlatLow);
  for(int k = 0; k < 2; k++){ const std::vector<E>& V = k == 0 ? U : S; int nb = 0, nh = 0, fb = 0, fh = 0, fbRej = 0;
    for(auto& e : V){ if(!e.ok) continue; if(e.sample == "build"){ nb++; if(e.flat){ fb++; if(e.rej > 0) fbRej++; } } else { nh++; if(e.flat) fh++; } }
    fprintf(sum, "%s: build %d events, %d in the flat state (%d of them rejected by step 7); held-out %d, %d in the flat state\n", k == 0 ? "unsaturated" : "saturated", nb, fb, fbRej, nh, fh); }

  if(WHICH & 1){
  // ---------------- FLAT pages ----------------
  // flat_camera.png
  { const E* fe = nullptr; const E* ne = nullptr;
    for(auto* V : {&S, &U}) for(auto& e : *V) if(e.ok && e.flat && !fe) fe = &e;
    if(fe) for(auto* V : {&S, &U}) for(auto& e : *V) if(e.ok && !e.flat && e.night == fe->night && !ne) ne = &e;
    if(fe && !ne) for(auto& e : U) if(e.ok && !e.flat && !ne) ne = &e;
    std::vector<double> frac(kPixels, 0); int nAll = 0;
    for(auto* V : {&U, &S}) for(auto& e : *V){ if(!e.ok) continue; nAll++; for(int c = 0; c < kPixels; c++) if(e.rmsLate[c] >= 0 && e.rmsLate[c] < kFlatADC) frac[c] += 1; }
    TCanvas c("cf1", "", 2100, 700); c.Divide(3, 1);
    const E* show[2] = {fe, ne};
    for(int k = 0; k < 3; k++){
      TPad* pd = (TPad*)c.cd(k + 1); pd->SetLeftMargin(0.12); pd->SetRightMargin(0.17);
      TH2F* h = new TH2F(Form("fc%d", k), Form(";Pixels along camera x axis;Pixels along camera y axis;%s", k < 2 ? "rms, samples 150-219 [ADC]" : "fraction of events with rms < 3 ADC (150-219)"), 16, -0.5, 15.5, 16, -0.5, 15.5); h->SetBit(kCanDelete);
      for(int p = 0; p < kPixels; p++){ int x, y; CameraBin(p, &x, &y); double v = 0; if(k < 2){ if(show[k]) v = show[k]->rmsLate[p]; } else v = nAll ? frac[p]/nAll : 0; h->SetBinContent(x+1, y+1, v); }
      if(k < 2){ h->SetMinimum(0); h->SetMaximum(40); } else { h->SetMinimum(0); h->SetMaximum(std::max(0.01, *std::max_element(frac.begin(), frac.end())/std::max(1, nAll))); }
      h->GetZaxis()->SetTitleOffset(1.5); h->Draw("COLZ"); IPlotTools::DrawSIABBoundaries();
      for(int p : kFlat){ int x, y; CameraBin(p, &x, &y); TLatex* t = new TLatex(x, y, "F"); t->SetTextAlign(22); t->SetTextSize(0.03); t->SetTextColor(kRed+1); t->SetBit(kCanDelete); t->Draw(); }
      if(k < 2 && show[k]) Text(0.12, 0.93, Form("%s event: image %s (%s, %s), %d of 20 below 3 ADC", k == 0 ? "FLAT-STATE" : "NORMAL", show[k]->img.c_str(), show[k]->night.c_str(), show[k]->run ? "saturated" : "unsaturated", show[k]->nFlatLow), 0.033);
      if(k == 2) Text(0.12, 0.93, Form("fraction of all %d P157 events with rms < 3 ADC (F = the 20)", nAll), 0.033);
    }
    c.SaveAs(Form("%s/flat_camera.png", kOut)); }
  // flat_rms.png
  { TCanvas c("cf2", "", 1800, 750); c.Divide(2, 1);
    c.cd(1); gPad->SetMargin(0.10, 0.03, 0.11, 0.10); gPad->SetLogy();
    TH1F* hu = new TH1F("nfu", "", 21, -0.5, 20.5); TH1F* hs = new TH1F("nfs", "", 21, -0.5, 20.5); hu->SetBit(kCanDelete); hs->SetBit(kCanDelete);
    for(auto& e : U) if(e.ok) hu->Fill(e.nFlatLow); for(auto& e : S) if(e.ok) hs->Fill(e.nFlatLow);
    hu->SetLineWidth(3); hs->SetLineWidth(3); hs->SetLineColor(kGreen+2); hu->SetMinimum(0.5); hu->SetMaximum(std::max(hu->GetMaximum(), hs->GetMaximum())*3);
    hu->GetXaxis()->SetTitle("of the 20 channels: how many have rms < 3 ADC in samples 150-219"); hu->GetYaxis()->SetTitle("P157 events"); hu->Draw("HIST"); hs->Draw("HIST SAME");
    VLine(kFlatMin - 0.5, 0.5, hu->GetMaximum(), kRed+1, 2, 2);
    Text(0.11, 0.93, Form("black: unsaturated (%.0f events), green: saturated (%.0f); red: flat state from %d on", hu->GetEntries(), hs->GetEntries(), kFlatMin), 0.036);
    c.cd(2); gPad->SetMargin(0.10, 0.03, 0.11, 0.10); gPad->SetLogy();
    TH1F* r1 = new TH1F("r1", "", 100, 0, 50); TH1F* r2 = new TH1F("r2", "", 100, 0, 50); TH1F* r3 = new TH1F("r3", "", 100, 0, 50); r1->SetBit(kCanDelete); r2->SetBit(kCanDelete); r3->SetBit(kCanDelete);
    for(auto* V : {&U, &S}) for(auto& e : *V){ if(!e.ok) continue; for(int c2 = 0; c2 < kPixels; c2++){ if(e.rmsLate[c2] < 0) continue; if(flatSet.count(c2)) (e.flat ? r1 : r2)->Fill(e.rmsLate[c2]); else r3->Fill(e.rmsLate[c2]); } }
    r3->Scale(r2->Integral() > 0 ? r2->Integral()/std::max(1.0, r3->Integral()) : 1);
    r1->SetLineColor(kRed+1); r1->SetLineWidth(3); r2->SetLineWidth(3); r3->SetLineColor(kGray+1); r3->SetFillColorAlpha(kGray, 0.4);
    r3->SetMinimum(0.5); r3->SetMaximum(std::max({r1->GetMaximum(), r2->GetMaximum(), r3->GetMaximum()})*3);
    r3->GetXaxis()->SetTitle("rms in samples 150-219 [ADC]  (1 PE = 24.1 ADC)"); r3->GetYaxis()->SetTitle("channel-events"); r3->Draw("HIST"); r2->Draw("HIST SAME"); r1->Draw("HIST SAME");
    VLine(kFlatADC, 0.5, r3->GetMaximum(), kRed+1, 2, 2);
    Text(0.11, 0.93, "the 20 channels: red in flat-state events, black in normal events; grey: all other channels (scaled)", 0.034);
    c.SaveAs(Form("%s/flat_rms.png", kOut)); }
  // flat_by_date.png
  { std::map<std::string, int> all, fl; for(auto* V : {&U, &S}) for(auto& e : *V){ if(!e.ok) continue; all[e.night]++; if(e.flat) fl[e.night]++; }
    TCanvas c("cf3", "", 2000, 650); gPad->SetMargin(0.06, 0.02, 0.15, 0.12); gPad->SetLogy();
    std::vector<double> xa, ya, xf, yf; double t0 = 1e18, t1 = 0;
    for(auto& kv : all){ const double t = NightTime(kv.first); t0 = std::min(t0, t); t1 = std::max(t1, t); xa.push_back(t); ya.push_back(kv.second); if(fl.count(kv.first)){ xf.push_back(t); yf.push_back(fl[kv.first]); } }
    TH1F* fr = new TH1F("fd", "", 10, t0 - 5*86400, t1 + 5*86400); fr->SetBit(kCanDelete); fr->SetMinimum(0.5); fr->SetMaximum(200);
    fr->GetXaxis()->SetTimeDisplay(1); fr->GetXaxis()->SetTimeFormat("%Y-%m-%d%F1970-01-01 00:00:00"); fr->GetXaxis()->SetNdivisions(516); fr->GetYaxis()->SetTitle("P157 events per night"); fr->Draw("AXIS");
    TGraph* ga = new TGraph(xa.size(), xa.data(), ya.data()); ga->SetMarkerStyle(20); ga->SetMarkerColor(kGray+2); ga->SetBit(kCanDelete); ga->Draw("P");
    if(!xf.empty()){ TGraph* gf = new TGraph(xf.size(), xf.data(), yf.data()); gf->SetMarkerStyle(20); gf->SetMarkerSize(1.6); gf->SetMarkerColor(kRed+1); gf->SetBit(kCanDelete); gf->Draw("P"); }
    int nf = 0; for(auto& kv : fl) nf += kv.second;
    Text(0.06, 0.92, Form("grey: all P157 events (unsaturated + saturated) per night; red: those in the flat state (%d events in %zu of %zu nights)", nf, fl.size(), all.size()), 0.045);
    std::string nl; for(auto& kv : fl) nl += Form(" %s(%d)", kv.first.c_str(), kv.second);
    fprintf(sum, "flat-state nights:%s\n", nl.c_str());
    c.SaveAs(Form("%s/flat_by_date.png", kOut)); }
  // flat_response.png
  { TCanvas c("cf4", "", 1800, 1100); c.Divide(2, 2);
    fprintf(sum, "\n# responses, flat vs normal: panel n_flat n_normal peak_time_normal peak_time_flat (ns, largest positive lobe in -50..+300)\n");
    for(int k = 0; k < 4; k++){
      const bool sat = k >= 2; const int px = (k % 2 == 0) ? 156 : 201; const std::vector<E>& V = sat ? S : U;
      std::vector<double> sf(kNb, 0), nf(kNb, 0), sn(kNb, 0), nn(kNb, 0); int cf = 0, cn = 0;
      for(auto& e : V){ if(!e.ok || !e.y.count(px)) continue; if(!sat && e.A < 1500) continue;
        if(e.flat){ Accum(sf, nf, e.y.at(px), e.t, 1); cf++; } else { Accum(sn, nn, e.y.at(px), e.t, 1); cn++; } }
      c.cd(k + 1); gPad->SetMargin(0.11, 0.03, 0.11, 0.12);
      TGraph* gn = MeanGraph(sn, nn, kBlack, 3); TGraph* gf = MeanGraph(sf, nf, kRed+1, 3);
      double lo = 0, hi = 0; for(TGraph* g : {gn, gf}) for(int i = 0; i < g->GetN(); i++){ double x, y; g->GetPoint(i, x, y); lo = std::min(lo, y); hi = std::max(hi, y); }
      TH1F* fr = new TH1F(Form("fr%d", k), "", 10, kU0, kU1); fr->SetBit(kCanDelete); fr->SetMinimum(lo - 0.1*(hi-lo)); fr->SetMaximum(hi + 0.2*(hi-lo));
      fr->GetXaxis()->SetTitle(sat ? "u = t - t_{half} [ns]" : "u = t - t0 [ns]"); fr->GetYaxis()->SetTitle(Form("P%d mean: pedestal - raw [ADC]", px)); fr->Draw("AXIS"); HLine(kU0, kU1, 0);
      gn->Draw("L"); if(cf > 0) gf->Draw("L");
      const double tn = PeakTime(gn, -50, 300, true), tf = cf > 0 ? PeakTime(gf, -50, 300, true) : 0;
      Text(0.11, 0.94, Form("%s P%d (%s): black normal (%d events), red flat state (%d)", sat ? "SATURATED" : "UNSATURATED, A >= 1500 ADC,", px, px == 156 ? "SIAB mate" : "quadrant", cn, cf), 0.04);
      if(cf > 0) Text(0.45, 0.85, Form("main lobe: normal %+.0f ns, flat %+.0f ns", tn, tf), 0.038);
      fprintf(sum, "%s P%d %d %d %+.1f %+.1f\n", sat ? "sat" : "unsat", px, cf, cn, tn, tf);
    }
    c.SaveAs(Form("%s/flat_response.png", kOut)); }
  // flat_heldout.png
  { auto HU = ReadHeld("decisionplots/applied157_ped0_heldout/heldout_summary.txt", false), HS = ReadHeld("decisionplots/applied157sat_ped0/heldout_summary.txt", true);
    TCanvas c("cf5", "", 1800, 1100); c.Divide(2, 2);
    fprintf(sum, "\n# held-out rms after the correction, mean PE: chain class normal(n) flat(n)\n");
    for(int k = 0; k < 4; k++){
      const bool sat = k >= 2; const int cl = k % 2; const auto& H = sat ? HS : HU; const std::vector<E>& V = sat ? S : U;
      std::map<std::string, bool> isFlat; for(auto& e : V) if(e.ok) isFlat[e.img] = e.flat;
      std::vector<double> xn, yn, xf, yf; double mx = 1;
      for(auto& kv : H){ if(!isFlat.count(kv.first)) continue; const double b = kv.second[cl*2], a = kv.second[cl*2+1]; mx = std::max({mx, b, a});
        (isFlat[kv.first] ? xf : xn).push_back(b); (isFlat[kv.first] ? yf : yn).push_back(a); }
      c.cd(k + 1); gPad->SetMargin(0.11, 0.03, 0.11, 0.12);
      TH1F* fr = new TH1F(Form("fh%d", k), "", 10, 0, mx*1.1); fr->SetBit(kCanDelete); fr->SetMinimum(0); fr->SetMaximum(mx*1.1);
      fr->GetXaxis()->SetTitle("rms before [PE]"); fr->GetYaxis()->SetTitle("rms after [PE]"); fr->Draw("AXIS");
      TLine* d = new TLine(0, 0, mx*1.1, mx*1.1); d->SetLineStyle(2); d->SetLineColor(kGray+1); d->SetBit(kCanDelete); d->Draw();
      auto pts = [&](std::vector<double>& x, std::vector<double>& y, Color_t col, double sz){ if(x.empty()) return; TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetMarkerStyle(20); g->SetMarkerSize(sz); g->SetMarkerColor(col); g->SetBit(kCanDelete); g->Draw("P"); };
      pts(xn, yn, kBlack, 0.8); pts(xf, yf, kRed+1, 1.6);
      auto mean = [](std::vector<double>& v){ return v.empty() ? 0.0 : std::accumulate(v.begin(), v.end(), 0.0)/v.size(); };
      Text(0.11, 0.94, Form("%s held-out, %s: after = %.2f PE normal (%zu), %.2f PE flat state (%zu)", sat ? "SATURATED" : "UNSATURATED", cl == 0 ? "15 SIAB mates" : "48 quadrant pixels", mean(yn), yn.size(), mean(yf), yf.size()), 0.038);
      Text(0.11, 0.89, "rms in -50..+700 ns, mean over the class; dashed: no change", 0.034, kGray+2);
      fprintf(sum, "%s %s %.2f(%zu) %.2f(%zu)\n", sat ? "sat" : "unsat", cl == 0 ? "mates" : "quadrant", mean(yn), yn.size(), mean(yf), yf.size());
    }
    c.SaveAs(Form("%s/flat_heldout.png", kOut)); }

  } // WHICH & 1
  if(WHICH & 2){
  // ---------------- NOISE pages (saturated quadrant pixels, build events) ----------------
  std::map<int, double> med;                                              // as buildtemplates_sat.C: median over the build events
  for(int p : quad){ std::vector<double> v; for(auto& e : S) if(e.ok && !e.flat && e.sample == "build" && e.rms[p] >= 0) v.push_back(e.rms[p]); std::sort(v.begin(), v.end()); med[p] = v.empty() ? 1 : v[v.size()/2]; }
  { TCanvas c("cn1", "", 1800, 750); c.Divide(2, 1);
    c.cd(1); gPad->SetMargin(0.10, 0.03, 0.11, 0.10); gPad->SetLogy();
    TH1F* ha = new TH1F("na", "", 60, 0, 6); TH1F* hb = new TH1F("nb", "", 60, 0, 6); ha->SetBit(kCanDelete); hb->SetBit(kCanDelete);
    int nAbove15 = 0, nAbove3 = 0, nTot = 0;
    for(auto& e : S){ if(!e.ok || e.flat || e.sample != "build") continue; const bool late = atoi(e.night.c_str()) >= kPeriod;
      for(int p : quad){ if(e.rms[p] < 0) continue; const double r = e.rms[p]/med[p]; (late ? hb : ha)->Fill(r); nTot++; if(r > 1.5) nAbove15++; if(r > 3) nAbove3++; } }
    ha->SetLineColor(kBlue+1); hb->SetLineColor(kOrange+7); ha->SetLineWidth(3); hb->SetLineWidth(3);
    ha->SetMinimum(0.5); ha->SetMaximum(std::max(ha->GetMaximum(), hb->GetMaximum())*3);
    ha->GetXaxis()->SetTitle("quadrant pixel's pedestal rms / its median over the build events"); ha->GetYaxis()->SetTitle("pixel-events"); ha->Draw("HIST"); hb->Draw("HIST SAME");
    VLine(1.5, 0.5, ha->GetMaximum(), kRed+1, 1, 3); VLine(3, 0.5, ha->GetMaximum(), kRed+1, 2, 3);
    Text(0.11, 0.93, Form("blue: nights before 2025-07, orange: from 2025-07. Above 1.5x: %d of %d (%.1f%%); above 3x: %d", nAbove15, nTot, 100.0*nAbove15/std::max(1, nTot), nAbove3), 0.034);
    fprintf(sum, "\nnoise cut (saturated build events, 48 quadrant pixels): above 1.5x median %d of %d pixel-events (%.1f%%), above 3x %d\n", nAbove15, nTot, 100.0*nAbove15/std::max(1, nTot), nAbove3);
    c.cd(2); gPad->SetMargin(0.10, 0.03, 0.15, 0.10);
    std::vector<double> x, y; double t0 = 1e18, t1 = 0;
    for(auto& e : S){ if(!e.ok || e.flat) continue; double s = 0; int n = 0; for(int p : quad) if(e.rms[p] >= 0){ s += e.rms[p]; n++; } if(!n) continue;
      const double t = NightTime(e.night); x.push_back(t); y.push_back(s/n/kADCperPE); t0 = std::min(t0, t); t1 = std::max(t1, t); }
    TH1F* fr = new TH1F("nd", "", 10, t0 - 5*86400, t1 + 5*86400); fr->SetBit(kCanDelete); fr->SetMinimum(0); fr->SetMaximum(2.5);
    fr->GetXaxis()->SetTimeDisplay(1); fr->GetXaxis()->SetTimeFormat("%Y-%m%F1970-01-01 00:00:00"); fr->GetXaxis()->SetNdivisions(508); fr->GetYaxis()->SetTitle("mean quadrant pedestal rms [PE]"); fr->Draw("AXIS");
    TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetMarkerStyle(20); g->SetBit(kCanDelete); g->Draw("P");
    Text(0.11, 0.93, "every saturated P157 event: the 48 quadrant pixels' mean noise, by night", 0.036);
    c.SaveAs(Form("%s/noise_ratio.png", kOut)); }
  { // the three pixels: P201 and the two the 1.5x cut removes most
    std::map<int, int> removed; for(auto& e : S) if(e.ok && !e.flat && e.sample == "build" && e.rej == 0) for(int p : quad) if(e.rms[p] > 1.5*med[p]) removed[p]++;
    std::vector<std::pair<int,int>> rk; for(auto& kv : removed) if(kv.first != 201) rk.push_back({kv.second, kv.first}); std::sort(rk.rbegin(), rk.rend());
    std::vector<int> px = {201}; for(size_t i = 0; i < rk.size() && px.size() < 3; i++) px.push_back(rk[i].second);
    auto T15 = ReadTemplates(Form("%s/templates_run2_quadrant_constant.txt", RS)), Tno = ReadTemplates("decisionplots/response157sat_ped0_noisenone/templates_run2_quadrant_constant.txt");
    TCanvas c("cn2", "", 2000, 750); c.Divide(3, 1);
    for(size_t i = 0; i < px.size(); i++){
      const int p = px[i]; c.cd(i + 1); gPad->SetMargin(0.12, 0.03, 0.11, 0.12);
      TH1F* fr = new TH1F(Form("kr%zu", i), "", 10, -100, 500); fr->SetBit(kCanDelete); fr->SetMinimum(-500); fr->SetMaximum(600);
      fr->GetXaxis()->SetTitle("u = t - t_{half} [ns]"); fr->GetYaxis()->SetTitle(Form("P%d: pedestal - raw [ADC]", p)); fr->Draw("AXIS"); HLine(-100, 500, 0);
      int nk = 0, nr = 0;
      for(int pass = 0; pass < 2; pass++) for(auto& e : S){ if(!e.ok || e.flat || e.sample != "build" || e.run != 2 || e.rej > 0 || !e.y.count(p)) continue; const bool rem = e.rms[p] > 1.5*med[p]; if(rem != (pass == 1)) continue;
        std::vector<double> x, y; for(int k = 0; k < kSamples; k++){ const double u = 10.0*k - e.t; if(u < -100 || u > 500) continue; x.push_back(u); y.push_back(e.y.at(p)[k]); }
        TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetLineColor(rem ? kRed+1 : kGray); g->SetLineWidth(rem ? 2 : 1); g->SetBit(kCanDelete); g->Draw("L"); (rem ? nr : nk)++; }
      auto tg = [&](std::vector<double>& T, Color_t col, int st){ std::vector<double> x, y; for(int b = 0; b < NB; b++){ const double u = Centre(b); if(u < -100 || u > 500) continue; x.push_back(u); y.push_back(T[b]); }
        TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetLineColor(col); g->SetLineWidth(4); g->SetLineStyle(st); g->SetBit(kCanDelete); g->Draw("L"); };
      if(T15.count(p)) tg(T15[p], kBlack, 1); if(Tno.count(p)) tg(Tno[p], kBlue+1, 2);
      Text(0.12, 0.94, Form("P%d, floor run 2: grey = KEPT (%d), red = REMOVED by the 1.5x cut (%d)", p, nk, nr), 0.04);
      Text(0.12, 0.89, "black: template with the 1.5x cut, blue dashed: without the cut", 0.036);
    }
    c.SaveAs(Form("%s/noise_kept_removed.png", kOut)); }
  { const char* dirs[3] = {RS, "decisionplots/response157sat_ped0_noise3", "decisionplots/response157sat_ped0_noisenone"};
    const Color_t col[3] = {kBlack, kOrange+7, kBlue+1}; const int st[3] = {1, 1, 2};
    TCanvas c("cn3", "", 2000, 700); c.Divide(4, 1);
    fprintf(sum, "# quadrant class-mean template, largest |difference| to the 1.5x cut in -50..+700 ns [PE]: run 3x none\n");
    for(int r = 1; r <= 4; r++){
      c.cd(r); gPad->SetMargin(0.13, 0.03, 0.11, 0.12);
      std::vector<std::vector<double>> mean(3, std::vector<double>(NB, 0));
      for(int k = 0; k < 3; k++){ auto T = ReadTemplates(Form("%s/templates_run%d_quadrant_constant.txt", dirs[k], r)); int n = 0;
        for(auto& kv : T){ if(kv.second.size() != (size_t)NB) continue; n++; for(int b = 0; b < NB; b++) mean[k][b] += kv.second[b]; } if(n) for(auto& v : mean[k]) v /= n; }
      TH1F* fr = new TH1F(Form("nt%d", r), "", 10, -100, 600); fr->SetBit(kCanDelete); fr->SetMinimum(-150); fr->SetMaximum(250);
      fr->GetXaxis()->SetTitle("u = t - t_{half} [ns]"); fr->GetYaxis()->SetTitle("quadrant mean template [ADC]"); fr->Draw("AXIS"); HLine(-100, 600, 0);
      double d[3] = {0, 0, 0};
      for(int k = 0; k < 3; k++){ std::vector<double> x, y; for(int b = 0; b < NB; b++){ const double u = Centre(b); if(u < -100 || u > 600) continue; x.push_back(u); y.push_back(mean[k][b]); if(u >= -50 && u <= 700) d[k] = std::max(d[k], fabs(mean[k][b] - mean[0][b])); }
        TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetLineColor(col[k]); g->SetLineWidth(k == 0 ? 4 : 2); g->SetLineStyle(st[k]); g->SetBit(kCanDelete); g->Draw("L"); }
      Text(0.13, 0.94, Form("floor run %d: black 1.5x, orange 3x, blue dashed none", r), 0.045);
      Text(0.15, 0.86, Form("largest diff to 1.5x: 3x %.2f PE, none %.2f PE", d[1]/kADCperPE, d[2]/kADCperPE), 0.042);
      fprintf(sum, "%d %.3f %.3f\n", r, d[1]/kADCperPE, d[2]/kADCperPE);
    }
    c.SaveAs(Form("%s/noise_templates.png", kOut)); }
  { auto u15 = ReadUsed(Form("%s/proportionality.txt", RS)), u3 = ReadUsed("decisionplots/response157sat_ped0_noise3/proportionality.txt"), un = ReadUsed("decisionplots/response157sat_ped0_noisenone/proportionality.txt");
    TCanvas c("cn4", "", 2000, 700); c.Divide(4, 1);
    fprintf(sum, "# events used per quadrant pixel (mean over the 48) and pixels with none: run 1.5x 3x none\n");
    for(int r = 1; r <= 4; r++){
      c.cd(r); gPad->SetMargin(0.12, 0.03, 0.11, 0.12);
      TH1F* h[3]; const Color_t col[3] = {kBlack, kOrange+7, kBlue+1}; double m[3] = {0, 0, 0}; int z[3] = {0, 0, 0}; double mx = 1;
      for(int k = 0; k < 3; k++){ auto& U2 = k == 0 ? u15 : k == 1 ? u3 : un; h[k] = new TH1F(Form("ku%d%d", r, k), "", 48, -0.5, 47.5); h[k]->SetBit(kCanDelete);
        for(size_t i = 0; i < quad.size(); i++){ auto it = U2.find({r, quad[i]}); const int n = it == U2.end() ? 0 : it->second; h[k]->SetBinContent(i+1, n); m[k] += n/48.0; if(n == 0) z[k]++; mx = std::max(mx, (double)n); }
        h[k]->SetLineColor(col[k]); h[k]->SetLineWidth(k == 0 ? 3 : 2); h[k]->SetLineStyle(k == 2 ? 2 : 1); }
      h[0]->SetMaximum(mx*1.3); h[0]->SetMinimum(0); h[0]->GetXaxis()->SetTitle("quadrant pixel (index, ascending pixel number)"); h[0]->GetYaxis()->SetTitle("build events used");
      h[0]->Draw("HIST"); h[1]->Draw("HIST SAME"); h[2]->Draw("HIST SAME");
      Text(0.12, 0.94, Form("floor run %d: mean used 1.5x %.1f, 3x %.1f, none %.1f", r, m[0], m[1], m[2]), 0.042);
      Text(0.14, 0.87, Form("pixels with no event: %d / %d / %d", z[0], z[1], z[2]), 0.04);
      fprintf(sum, "%d %.1f(%d) %.1f(%d) %.1f(%d)\n", r, m[0], z[0], m[1], z[1], m[2], z[2]);
    }
    c.SaveAs(Form("%s/noise_kept_per_pixel.png", kOut)); }
  } // WHICH & 2
  fclose(sum);
  printf("wrote %s/: flat_camera, flat_rms, flat_by_date, flat_response, flat_heldout, noise_ratio, noise_kept_removed, noise_templates, noise_kept_per_pixel (.png), summary.txt\n", kOut);
}
