// =====================================================================================
//  decision_glitch.C  (crosstalkremoval Phase 4, Step 1 decision pages, new 2026-11-04)
//
//  Pages for the narrow-pulse (glitch) veto decision (your request: "again i need plots describing this, also have a plot
//  showing days when the glitch occurs"). Reads only tables that already exist (glitch_tables.sh) and the pool pulse files
//  (the scan stored each candidate's full 512-sample source trace), no raw data.
//    FWHM = the primary's full width at half its amplitude, in samples of 10 ns (buildtemplate.C:325-331: half-height
//    crossings on both sides of the deepest sample, interpolated). Candidate cut under discussion: FWHM < 3.5 samples.
//  Glitch pixels: P74, P77 (unsaturated pool), P74, P77, P78, P82 (saturated search pool). Reference: every other pixel,
//  and P181 (the fresh pixel of Step 4) for the example traces and the time line.
//  Pages (decisionplots/glitch/):
//    glitch_fwhm.png              FWHM histograms, each glitch pixel against all other pixels (scaled to its count), log y
//    glitch_fwhm_vs_amplitude.png FWHM against amplitude (PE = ADC / 24.1) per glitch pixel, black = other pixels' median
//    glitch_example_traces.png    5 narrow and 5 wide (FWHM >= 3.5) source traces per glitch pixel, P181 muons in grey
//    glitch_camera_counts.png     candidates per pixel before and after the cut, unsaturated and saturated
//    glitch_by_night.png          per night: narrow candidates and survivors per 10k events read, glitch pixels and P181
//    summary.txt                  the numbers on the pages
//  Usage (rootandexact.sif, from templates/): root -l -b -q 'decisionplots/decision_glitch.C+'
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IPlotTools.h"
#include "../../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include <TCanvas.h>
#include <TPad.h>
#include <TH1F.h>
#include <TH2F.h>
#include <TGraph.h>
#include <TLine.h>
#include <TLatex.h>
#include <TLegend.h>
#include <TStyle.h>
#include <TDatime.h>
#include <TAxis.h>
#include <TPaletteAxis.h>
#include <TString.h>
#include <TRandom3.h>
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
  const double kADCperPE = 24.1, kCut = 3.5;
  const char*  kDir = "decisionplots/glitch";
  struct Cand { std::string night, file; int pixel = -1; double adc = 0, fwhm = 0; long ev = 0; };

  std::vector<Cand> ReadCands(const char* fn){
    std::vector<Cand> v; std::ifstream in(fn); std::string l;
    while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream is(l); Cand c;
      if(is >> c.night >> c.pixel >> c.adc >> c.fwhm >> c.file >> c.ev) v.push_back(c); }
    return v; }
  std::map<std::string, double> ReadEvents(const char* fn){
    std::map<std::string, double> m; std::ifstream in(fn); std::string l;
    while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream is(l); std::string n; double e; if(is >> n >> e) m[n] = e; }
    return m; }
  double NightTime(const std::string& n){ int d = atoi(n.c_str()); TDatime t(d/10000, (d/100)%100, d%100, 12, 0, 0); return t.Convert(); }
  void Text(double x, double y, const char* s, double size, Color_t c = kBlack){
    TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(size); t->SetTextFont(42); t->SetTextColor(c); t->SetBit(kCanDelete); t->Draw(); }
  void VLine(double x, double y0, double y1, Color_t c = kRed+1, int st = 2){ TLine* l = new TLine(x, y0, x, y1); l->SetLineColor(c); l->SetLineStyle(st); l->SetLineWidth(2); l->SetBit(kCanDelete); l->Draw(); }

  // one candidate's source trace from its pool pulse file: t_ns (0 = minimum) and (raw - baseline) / amplitude
  bool PulseTrace(const std::string& pool, const Cand& c, std::vector<double>& t, std::vector<double>& y){
    std::ifstream in(Form("%s/%s/index.txt", pool.c_str(), c.night.c_str())); std::string l; std::string num;
    while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream is(l); std::string n, f, tree; long ev; int ch;
      if(is >> n >> f >> tree >> ev >> ch && f == c.file && ev == c.ev && ch == c.pixel){ num = n; break; } }
    if(num.empty()) return false;
    std::ifstream p(Form("%s/%s/pulse_%s.txt", pool.c_str(), c.night.c_str(), num.c_str())); t.clear(); y.clear();
    while(std::getline(p, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream is(l); int s; double tn, raw, norm; if(is >> s >> tn >> raw >> norm){ t.push_back(tn); y.push_back(norm); } }
    return !t.empty(); }
}

void decision_glitch()
{
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0);
  std::vector<Cand> U = ReadCands(Form("%s/fwhm_unsat.txt", kDir)), S = ReadCands(Form("%s/fwhm_sat.txt", kDir));
  std::map<std::string, double> evU = ReadEvents(Form("%s/events_unsat.txt", kDir)), evS = ReadEvents(Form("%s/events_sat.txt", kDir));
  const std::vector<int> glitch = {74, 77, 78, 82};
  const std::set<int> gset(glitch.begin(), glitch.end());
  FILE* sum = fopen(Form("%s/summary.txt", kDir), "w");
  fprintf(sum, "# Glitch decision numbers (decision_glitch.C, %s). FWHM in samples (10 ns); cut under discussion: FWHM < %.1f\n", TDatime().AsSQLString(), kCut);
  fprintf(sum, "# unsaturated = pool/ (159 nights, run_scan.sh); saturated = pool_sat_search/ (306 nights, run_search_sat.sh). The per-pixel AllSaturated scans of P74/P77/P78/P82 do not exist yet.\n");

  // ---- per-pixel counts ----
  std::vector<double> nU(256, 0), nUs(256, 0), nS(256, 0), nSs(256, 0);   // all, survivors (FWHM >= cut)
  for(auto& c : U){ nU[c.pixel]++; if(c.fwhm >= kCut) nUs[c.pixel]++; }
  for(auto& c : S){ nS[c.pixel]++; if(c.fwhm >= kCut) nSs[c.pixel]++; }
  auto median = [](std::vector<double> v){ std::sort(v.begin(), v.end()); return v[v.size()/2]; };
  std::vector<double> oU, oUs, oS, oSs; for(int p = 0; p < 256; p++) if(!gset.count(p)){ oU.push_back(nU[p]); oUs.push_back(nUs[p]); oS.push_back(nS[p]); oSs.push_back(nSs[p]); }
  const double mU = median(oU), mUs = median(oUs), mS = median(oS), mSs = median(oSs);
  fprintf(sum, "\n# typical pixel (median of the 252 others): unsaturated %.0f candidates (%.0f after the cut); saturated %.0f (%.0f)\n", mU, mUs, mS, mSs);
  fprintf(sum, "# pixel  unsat_all  unsat_narrow  unsat_survivors  survivors/typical   sat_all  sat_narrow  sat_survivors  survivors/typical\n");
  for(int p : glitch) fprintf(sum, "P%d %6.0f %6.0f %6.0f %5.1f   %6.0f %6.0f %6.0f %5.1f\n", p, nU[p], nU[p]-nUs[p], nUs[p], nUs[p]/mUs, nS[p], nS[p]-nSs[p], nSs[p], nSs[p]/mSs);
  double oNarrowU = 0, oNarrowS = 0; std::set<int> oPixU; for(auto& c : U) if(!gset.count(c.pixel) && c.fwhm < kCut){ oNarrowU++; oPixU.insert(c.pixel); }
  for(auto& c : S) if(!gset.count(c.pixel) && c.fwhm < kCut) oNarrowS++;
  fprintf(sum, "# the other 252 pixels together: unsaturated %.0f narrow (in %zu pixels), saturated %.0f narrow\n", oNarrowU, oPixU.size(), oNarrowS);

  // ---- burst nights: a night where the pixel has >= kBurst narrow candidates per 10k events read ----
  const double kBurst = 10;
  std::map<std::string, std::set<std::string>> burst;   // key "unsat74" -> nights
  auto key = [](bool sat, int px){ return std::string(sat ? "sat" : "unsat") + std::to_string(px); };
  fprintf(sum, "\n# burst nights = nights with >= %.0f narrow candidates of the pixel per 10k events read. Survivors (FWHM >= %.1f) on burst nights and on the other nights,\n", kBurst, kCut);
  fprintf(sum, "# and the survivors of the other nights against a typical pixel's (median of the 252 others, all nights)\n");
  fprintf(sum, "# kind pixel burst_nights survivors_on_burst_nights survivors_on_other_nights other_nights/typical  [burst nights]\n");
  for(int sat = 0; sat < 2; sat++){
    const std::vector<Cand>& V = sat ? S : U; const std::map<std::string, double>& EV = sat ? evS : evU;
    for(int px : glitch){
      std::map<std::string, double> nar; for(auto& x : V) if(x.pixel == px && x.fwhm < kCut) nar[x.night]++;
      std::set<std::string>& B = burst[key(sat, px)];
      for(auto& kv : nar){ auto it = EV.find(kv.first); if(it != EV.end() && it->second > 0 && kv.second*1e4/it->second >= kBurst) B.insert(kv.first); }
      double sb = 0, so = 0; for(auto& x : V) if(x.pixel == px && x.fwhm >= kCut){ if(B.count(x.night)) sb++; else so++; }
      std::string bl; for(auto& n : B) bl += " " + n;
      fprintf(sum, "%s P%d %zu %.0f %.0f %.2f  [%s ]\n", sat ? "sat" : "unsat", px, B.size(), sb, so, so/(sat ? mSs : mUs), bl.c_str());
    }
  }

  // ---- page 1: FWHM histograms ----
  { TCanvas c("c1", "", 2000, 1000); c.Divide(4, 2);
    for(int row = 0; row < 2; row++){
      const std::vector<Cand>& V = row == 0 ? U : S;
      for(int k = 0; k < 4; k++){
        const int px = glitch[k];
        c.cd(row*4 + k + 1); gPad->SetLogy(); gPad->SetMargin(0.12, 0.03, 0.12, 0.10);
        TH1F* hp = new TH1F(Form("hp%d%d", row, k), "", 80, 0, 8); TH1F* ho = new TH1F(Form("ho%d%d", row, k), "", 80, 0, 8);
        hp->SetBit(kCanDelete); ho->SetBit(kCanDelete);
        for(auto& x : V){ if(x.pixel == px) hp->Fill(x.fwhm); else if(!gset.count(x.pixel)) ho->Fill(x.fwhm); }
        const double np = hp->GetEntries(); const int nb = hp->GetXaxis()->FindBin(kCut - 1e-9);
        const double below = hp->Integral(0, nb);
        if(ho->Integral() > 0 && np > 0) ho->Scale(np/ho->Integral());
        ho->SetLineColor(kGray+2); ho->SetFillColorAlpha(kGray, 0.5); ho->SetLineWidth(1);
        hp->SetLineColor(row == 0 ? kRed+1 : kOrange+7); hp->SetLineWidth(3);
        const double ymax = std::max(1.0, std::max(hp->GetMaximum(), ho->GetMaximum()))*3;
        ho->SetMaximum(ymax); ho->SetMinimum(0.5);
        ho->GetXaxis()->SetTitle("primary FWHM [samples of 10 ns]"); ho->GetYaxis()->SetTitle("candidates per 0.1 sample");
        ho->GetXaxis()->SetTitleSize(0.05); ho->GetYaxis()->SetTitleSize(0.05); ho->GetXaxis()->SetLabelSize(0.045); ho->GetYaxis()->SetLabelSize(0.045);
        ho->Draw("HIST"); hp->Draw("HIST SAME"); VLine(kCut, 0.5, ymax);
        Text(0.13, 0.93, Form("%s P%d: %.0f cand., %.0f below %.1f (%.0f%%)", row == 0 ? "UNSAT" : "SAT", px, np, below, kCut, np > 0 ? 100*below/np : 0), 0.045);
        Text(0.50, 0.83, "grey: all other pixels,", 0.04, kGray+2); Text(0.50, 0.78, "scaled to this pixel's count", 0.04, kGray+2);
        Text(0.50, 0.72, Form("red dashed: cut at %.1f", kCut), 0.04, kRed+1);
      }
    }
    c.SaveAs(Form("%s/glitch_fwhm.png", kDir)); }

  // ---- page 2: FWHM against amplitude ----
  { TCanvas c("c2", "", 2000, 1000); c.Divide(4, 2); gStyle->SetPalette(kBird);
    for(int row = 0; row < 2; row++){
      const std::vector<Cand>& V = row == 0 ? U : S;
      // other pixels' median FWHM per amplitude bin
      const int nAb = 16; const double aMax = row == 0 ? 170 : 170;
      std::vector<std::vector<double>> per(nAb);
      for(auto& x : V) if(!gset.count(x.pixel)){ int b = (int)(x.adc/kADCperPE/aMax*nAb); if(b >= 0 && b < nAb) per[b].push_back(x.fwhm); }
      std::vector<double> gx, gy; for(int b = 0; b < nAb; b++) if(per[b].size() >= 20){ gx.push_back((b+0.5)*aMax/nAb); gy.push_back(median(per[b])); }
      for(int k = 0; k < 4; k++){
        const int px = glitch[k];
        c.cd(row*4 + k + 1); gPad->SetMargin(0.12, 0.12, 0.12, 0.10); gPad->SetLogz();
        TH2F* h = new TH2F(Form("h2%d%d", row, k), "", 68, 0, aMax, 70, 0, 7); h->SetBit(kCanDelete);
        for(auto& x : V) if(x.pixel == px) h->Fill(x.adc/kADCperPE, x.fwhm);
        h->GetXaxis()->SetTitle("primary amplitude [PE = ADC / 24.1]"); h->GetYaxis()->SetTitle("primary FWHM [samples]");
        h->GetXaxis()->SetTitleSize(0.05); h->GetYaxis()->SetTitleSize(0.05); h->Draw("COLZ");
        TGraph* g = new TGraph(gx.size(), gx.data(), gy.data()); g->SetLineWidth(3); g->SetMarkerStyle(20); g->SetMarkerSize(0.7); g->SetBit(kCanDelete); g->Draw("LP");
        TLine* l = new TLine(0, kCut, aMax, kCut); l->SetLineColor(kRed+1); l->SetLineStyle(2); l->SetLineWidth(2); l->SetBit(kCanDelete); l->Draw();
        Text(0.13, 0.93, Form("%s P%d: FWHM vs amplitude (%.0f cand.)", row == 0 ? "UNSAT" : "SAT", px, h->GetEntries()), 0.045);
        Text(0.15, 0.20, "black: median FWHM of all other pixels", 0.04);
      }
    }
    c.SaveAs(Form("%s/glitch_fwhm_vs_amplitude.png", kDir)); }

  // ---- page 3: example traces: narrow, wide on burst nights, wide on other nights (5 each, random); P181 muons grey ----
  { TCanvas c("c3", "", 1800, 2700); c.Divide(3, 6); TRandom3 rnd(181);
    struct Row { bool sat; int px; };
    std::vector<Row> rows = {{false,74},{false,77},{true,74},{true,77},{true,78},{true,82}};
    auto pickRef = [&](const std::vector<Cand>& V){ std::vector<Cand> r; std::vector<double> f; for(auto& x : V) if(x.pixel == 181) f.push_back(x.fwhm);
      if(f.empty()) return r; const double m = median(f); for(auto& x : V) if(x.pixel == 181 && fabs(x.fwhm - m) < 0.2 && r.size() < 5) r.push_back(x); return r; };
    std::vector<Cand> refU = pickRef(U), refS = pickRef(S);
    FILE* ex = fopen(Form("%s/example_traces.txt", kDir), "w");
    fprintf(ex, "# traces on glitch_example_traces.png: panel kind pixel group night file event ADC FWHM\n");
    const char* gname[3] = {"NARROW", "WIDE, burst nights", "WIDE, other nights"};
    int ip = 0;
    for(auto& R : rows) for(int grp = 0; grp < 3; grp++){
      ip++; const std::vector<Cand>& V = R.sat ? S : U; const std::string pool = R.sat ? "pool_sat_search" : "pool";
      const std::set<std::string>& B = burst[key(R.sat, R.px)];
      c.cd(ip); gPad->SetMargin(0.12, 0.03, 0.12, 0.12);
      TH1F* fr = new TH1F(Form("fr%d", ip), "", 10, -100, 300); fr->SetBit(kCanDelete); fr->SetMinimum(-1.25); fr->SetMaximum(0.5);
      fr->GetXaxis()->SetTitle("t - t(minimum) [ns]"); fr->GetYaxis()->SetTitle("(raw - baseline) / amplitude");
      fr->GetXaxis()->SetTitleSize(0.05); fr->GetYaxis()->SetTitleSize(0.05); fr->Draw("AXIS");
      for(auto& r : (R.sat ? refS : refU)){ std::vector<double> t, y; if(!PulseTrace(pool, r, t, y)) continue;
        TGraph* g = new TGraph(t.size(), t.data(), y.data()); g->SetLineColor(kGray+1); g->SetLineWidth(3); g->SetBit(kCanDelete); g->Draw("L"); }
      std::vector<const Cand*> pick;
      for(auto& x : V){ if(x.pixel != R.px) continue; const bool nar = x.fwhm < kCut, onB = B.count(x.night) > 0;
        if((grp == 0 && nar) || (grp == 1 && !nar && onB) || (grp == 2 && !nar && !onB)) pick.push_back(&x); }
      std::vector<const Cand*> shown; for(int k = 0; k < 5 && !pick.empty(); k++) shown.push_back(pick[rnd.Integer(pick.size())]);
      const Color_t cols[5] = {kRed+1, kBlue+1, kGreen+2, kMagenta+1, kOrange+7};
      for(size_t k = 0; k < shown.size(); k++){ std::vector<double> t, y; if(!PulseTrace(pool, *shown[k], t, y)) continue;
        TGraph* g = new TGraph(t.size(), t.data(), y.data()); g->SetLineColor(cols[k]); g->SetLineWidth(2); g->SetBit(kCanDelete); g->Draw("L");
        fprintf(ex, "%d %s P%d %s %s %s %ld %.0f %.2f\n", ip, R.sat ? "sat" : "unsat", R.px, grp == 0 ? "narrow" : grp == 1 ? "wide_burst" : "wide_other", shown[k]->night.c_str(), shown[k]->file.c_str(), shown[k]->ev, shown[k]->adc, shown[k]->fwhm); }
      Text(0.12, 0.94, Form("%s P%d: %s", R.sat ? "SAT" : "UNSAT", R.px, gname[grp]), 0.055);
      Text(0.12, 0.89, Form("%zu shown of %zu", shown.size(), pick.size()), 0.045);
      Text(0.45, 0.20, "grey: P181 muons", 0.045, kGray+2);
    }
    fclose(ex);
    c.SaveAs(Form("%s/glitch_example_traces.png", kDir)); }

  // ---- page 4: candidates per pixel on the camera, before and after the cut ----
  { TCanvas c("c4", "", 1600, 1400); c.Divide(2, 2); gStyle->SetPalette(kBird);
    for(int k = 0; k < 4; k++){
      const std::vector<double>& n = k == 0 ? nU : k == 1 ? nUs : k == 2 ? nS : nSs;
      TPad* pd = (TPad*)c.cd(k + 1); pd->SetLeftMargin(0.12); pd->SetRightMargin(0.16); pd->SetLogz();
      TH2F* h = new TH2F(Form("cam%d", k), ";Pixels along camera x axis;Pixels along camera y axis;candidates", 16, -0.5, 15.5, 16, -0.5, 15.5); h->SetBit(kCanDelete);
      for(int p = 0; p < 256; p++){ int x, y; CameraBin(p, &x, &y); h->SetBinContent(x + 1, y + 1, std::max(0.5, n[p])); }
      h->SetMinimum(k < 2 ? 300 : 10); h->Draw("COLZ");
      IPlotTools::DrawSIABBoundaries();
      for(int p : glitch){ int x, y; CameraBin(p, &x, &y); TLatex* t = new TLatex(x, y, Form("%d", p)); t->SetTextAlign(22); t->SetTextSize(0.025); t->SetTextColor(kRed+1); t->SetBit(kCanDelete); t->Draw(); }
      const double typ = k == 0 ? mU : k == 1 ? mUs : k == 2 ? mS : mSs;
      Text(0.12, 0.93, Form("%s candidates per pixel, %s (typical pixel %.0f)", k < 2 ? "UNSATURATED" : "SATURATED (search pool)", k % 2 == 0 ? "before the cut" : Form("after FWHM < %.1f removed", kCut), typ), 0.033);
    }
    c.SaveAs(Form("%s/glitch_camera_counts.png", kDir)); }

  // ---- page 5: by night ----
  { struct Row { bool sat; int px; };
    std::vector<Row> rows = {{false,74},{false,77},{true,74},{true,77},{true,78},{true,82}};
    TCanvas c("c5", "", 2000, 2200); c.Divide(1, rows.size());
    fprintf(sum, "\n# by night (glitch_by_night.png): kind pixel nights_with_narrow of nights_read, share of all narrow in the 10 worst nights, worst nights (narrow per 10k events)\n");
    double t0 = 1e18, t1 = 0; for(auto& kv : evU){ t0 = std::min(t0, NightTime(kv.first)); t1 = std::max(t1, NightTime(kv.first)); }
    for(auto& kv : evS){ t0 = std::min(t0, NightTime(kv.first)); t1 = std::max(t1, NightTime(kv.first)); }
    t0 -= 5*86400; t1 += 5*86400;
    for(size_t ir = 0; ir < rows.size(); ir++){
      const Row& R = rows[ir]; const std::vector<Cand>& V = R.sat ? S : U; const std::map<std::string, double>& EV = R.sat ? evS : evU;
      std::map<std::string, double> nar, sur, ref;
      for(auto& x : V){ if(x.pixel == R.px){ if(x.fwhm < kCut) nar[x.night]++; else sur[x.night]++; } if(x.pixel == 181 && x.fwhm >= kCut) ref[x.night]++; }
      c.cd(ir + 1); gPad->SetMargin(0.06, 0.02, 0.16, 0.16); gPad->SetLogy(); gPad->SetGridx();
      std::vector<double> xn, yn, xs, ys, xr, yr; int nightsWith = 0; std::vector<std::pair<double,std::string>> worst; double totNar = 0;
      for(auto& kv : EV){ if(kv.second <= 0) continue; const double tt = NightTime(kv.first), scale = 1e4/kv.second;
        if(nar.count(kv.first)){ xn.push_back(tt); yn.push_back(nar[kv.first]*scale); nightsWith++; worst.push_back({nar[kv.first]*scale, kv.first}); totNar += nar[kv.first]; }
        if(sur.count(kv.first)){ xs.push_back(tt); ys.push_back(sur[kv.first]*scale); }
        if(ref.count(kv.first)){ xr.push_back(tt); yr.push_back(ref[kv.first]*scale); } }
      double ymax = 1; for(double v : yn) ymax = std::max(ymax, v); for(double v : ys) ymax = std::max(ymax, v); for(double v : yr) ymax = std::max(ymax, v);
      TH1F* fr = new TH1F(Form("bn%zu", ir), "", 10, t0, t1); fr->SetBit(kCanDelete); fr->SetMinimum(0.05); fr->SetMaximum(ymax*3);
      fr->GetXaxis()->SetTimeDisplay(1); fr->GetXaxis()->SetTimeFormat("%Y-%m-%d%F1970-01-01 00:00:00"); fr->GetXaxis()->SetNdivisions(520);
      fr->GetXaxis()->SetLabelSize(0.07); fr->GetYaxis()->SetLabelSize(0.07); fr->GetYaxis()->SetTitle("per 10k events read"); fr->GetYaxis()->SetTitleSize(0.07); fr->GetYaxis()->SetTitleOffset(0.4);
      fr->Draw("AXIS");
      auto pts = [&](std::vector<double>& x, std::vector<double>& y, Color_t col, int st, double sz){ if(x.empty()) return; TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetMarkerColor(col); g->SetMarkerStyle(st); g->SetMarkerSize(sz); g->SetBit(kCanDelete); g->Draw("P"); };
      pts(xr, yr, kGray+1, 21, 0.8); pts(xs, ys, kBlue+1, 20, 1.0); pts(xn, yn, kRed+1, 20, 1.2);
      std::sort(worst.rbegin(), worst.rend()); double top10 = 0; std::string wl;
      for(size_t k = 0; k < worst.size() && k < 10; k++){ top10 += worst[k].first/ (1e4/EV.at(worst[k].second)); if(k < 5) wl += Form(" %s(%.0f)", worst[k].second.c_str(), worst[k].first); }
      Text(0.06, 0.93, Form("%s P%d by night, per 10k events read: red = narrow (FWHM < %.1f), blue = wide survivors, grey = P181 (FWHM >= %.1f)",
                            R.sat ? "SATURATED (search pool, nights in 2024-10..2025-12)" : "UNSATURATED (159 rank-8 nights)", R.px, kCut, kCut), 0.065);
      Text(0.06, 0.87, Form("narrow in %d of %zu nights; the 10 worst nights hold %.0f%% of them; burst nights (>= %.0f narrow per 10k): %zu", nightsWith, EV.size(), totNar > 0 ? 100*top10/totNar : 0, kBurst, burst[key(R.sat, R.px)].size()), 0.06);
      fprintf(sum, "%s P%d %d of %zu nights, %.0f%% in the 10 worst, worst:%s\n", R.sat ? "sat" : "unsat", R.px, nightsWith, EV.size(), totNar > 0 ? 100*top10/totNar : 0, wl.c_str());
    }
    c.SaveAs(Form("%s/glitch_by_night.png", kDir)); }
  fclose(sum);
  printf("wrote %s/: glitch_fwhm, glitch_fwhm_vs_amplitude, glitch_example_traces, glitch_camera_counts, glitch_by_night (.png), summary.txt, example_traces.txt\n", kDir);
}
