// =====================================================================================
//  riseoverlays.C  (crosstalkremoval/multiprimary, new 2026-11-09)
//  2026-11-09 step 3: all displayed/written values in ADC (were PE = ADC/24.1); cuts unchanged in PE
//  Readers: summary.txt / iterdrop.txt in ADC (header raw_ADC / corrected_peak_ADC) or in PE (old files; shown x 24.1); one 'units:' line per file.
//  Inside, rawPE/afterPE stay in PE (afterPE < kSecPE is the crosstalk-only test); ADC = PE x 24.1 at output.
//
//  Your request 2026-11-09: "For the PE 10 run can I see 10 primaries sets each with their one plot for all the primaries
//  traces plotted on top of each other for 2,3,4,5. I dont want these traces adjusted I just want to see if the rise time on
//  the traces is at the same time or if only the peaks are the same but the rise is different. I am working towards trying to
//  keep true primary pixels and removing primaries that are crosstalk".
//
//  One page per event: every source of the event (primary + secondaries of the 10 PE run, read from its summary.txt) drawn on
//  top of each other. The traces are NOT adjusted: only each channel's pedestal (mean of samples 0-99) is removed and the sign
//  flipped so the pulse points up, y = pedestal - raw in ADC. No crosstalk correction, no scaling, no shift.
//  Left: the whole pulse; right: zoom on the rising edge, every sample marked. Time = 10 ns x (sample - primary's peak sample).
//  Measured on each raw trace and only WRITTEN on the page (the traces are not changed):
//    peak  = the largest sample in 230-250 (the run's PE window, fit2primary.h kW0..kW1) -> its time and height (= raw ADC)
//    t_50  = where the rising edge first crosses half of that height, walking back from the peak, linear between the two
//            samples (as fit2p::SatEdge's t_half for a saturated pixel); open circle on the zoom panel.
//  From the 10 PE run's summary.txt (also only written): the source's value once the other sources' fitted crosstalk is removed;
//  below 10 PE (= 241 ADC) = crosstalk-only in that run.
//  Optional 7th list column (2026-11-09): the event's iterdrop.txt (applytemplatesNsource.C, MP_ITERDROP = 1). Then each
//  secondary also gets its status from the iterated removal: kept / removed in round r (corrected peak <= the reference pixels'
//  largest) / dropped in round r (no longer connected), with the numbers of that round. The traces are the same raw traces.
//  Usage (run_riseoverlays.sh): root -l -b -q 'riseoverlays.C+("<list>","<outdir>")'
//    list rows: M night file entry label summary_path [iterdrop_path]   (summary_path = ../pages_10PE/primaryM/event_<label>/summary.txt)
// =====================================================================================
#include <TFile.h>
#include <TTree.h>
#include <TCanvas.h>
#include <TPad.h>
#include <TGraph.h>
#include <TH1F.h>
#include <TLine.h>
#include <TLatex.h>
#include <TStyle.h>
#include <TColor.h>
#include <TSystem.h>
#include <TString.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ro {
  const int NPIX = 256, NS = 512, kW0 = 230, kW1 = 250;      // fit2primary.h: kPixels, kSamples, kW0, kW1
  const double ADCPE = 24.1, kFloorADC = 1;                  // fit2primary.h: kADCperPE, kFloorADC
  const double kSecPE = 10;                                  // the 10 PE run's secondary cut (pages_10PE, run_after_v2.sh)
  // primary black; secondaries in the Okabe-Ito colour-blind-safe order (blue, vermillion, bluish green, reddish purple)
  const char* kHex[5] = {"#000000", "#0072B2", "#D55E00", "#009E73", "#CC79A7"};
  const int kMarkSty[5] = {20, 21, 22, 33, 23};
  struct Source { std::string role; int pix = -1, sat = 0; double rawPE = NAN, afterPE = NAN; };
  struct Trace { std::vector<double> t, y; int kpk = -1; double tpk = NAN, ypk = NAN, t50 = NAN; };

  void Text(double x, double y, const char* s, double size, int c = kBlack, int align = 11, int font = 42){
    TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(size); t->SetTextColor(c); t->SetTextFont(font); t->SetTextAlign(align); t->SetBit(kCanDelete); t->Draw(); }
  TH1F* Frame(const char* nm, double x0, double x1, double lo, double hi, const char* xt, const char* yt, double ts){
    TH1F* f = new TH1F(nm, "", 10, x0, x1); f->SetDirectory(0); f->SetBit(kCanDelete); f->SetMinimum(lo); f->SetMaximum(hi);
    f->GetXaxis()->SetTitle(xt); f->GetYaxis()->SetTitle(yt); f->GetXaxis()->SetTitleSize(ts); f->GetYaxis()->SetTitleSize(ts);
    f->GetXaxis()->SetLabelSize(0.9*ts); f->GetYaxis()->SetLabelSize(0.9*ts); f->GetYaxis()->SetTitleOffset(1.15); f->GetXaxis()->SetTitleOffset(1.05);
    f->Draw("AXIS"); return f; }

  // summary.txt of the 10 PE run: rows "primary|secondary pixel saturated raw_ADC ADC_after_others_crosstalk ..." (old files: raw_PE PE_after_...)
  std::vector<Source> ReadSummary(const std::string& path){
    std::vector<Source> v; std::ifstream in(path); std::string l; bool adc = false, seen = false;
    while(std::getline(in, l)){ if(!seen && l.find("raw_ADC") != std::string::npos){ adc = true; seen = true; } else if(!seen && l.find("raw_PE") != std::string::npos){ adc = false; seen = true; }
      if(l.empty() || l[0] == '#') continue; std::istringstream ss(l); Source s;
      if(!(ss >> s.role)) continue; if(s.role != "primary" && s.role != "secondary") continue;
      ss >> s.pix >> s.sat >> s.rawPE >> s.afterPE; if(adc){ s.rawPE /= ADCPE; s.afterPE /= ADCPE; } v.push_back(s); }
    printf("%s: units: %s\n", path.c_str(), adc ? "ADC file" : "PE file, x 24.1 for display");
    return v; }

  // y = pedestal - raw (ADC), pedestal = mean of samples 0-99; peak in 230-250; t_50 on the rising edge
  Trace MakeTrace(const short* r, int k0){
    Trace T; double p = 0; for(int n = 0; n <= 99; n++) p += r[n]; p /= 100;
    std::vector<double> y(NS); for(int n = 0; n < NS; n++) y[n] = (p - r[n]);
    T.kpk = kW0; for(int n = kW0; n <= kW1; n++) if(y[n] > y[T.kpk]) T.kpk = n;
    T.ypk = y[T.kpk]; T.tpk = 10.0*(T.kpk - k0);
    const double half = 0.5*T.ypk;
    for(int n = T.kpk - 1; n >= 1; n--) if(y[n] < half){ T.t50 = 10.0*(n - k0) + 10.0*(half - y[n])/(y[n+1] - y[n]); break; }
    for(int n = 0; n < NS; n++){ T.t.push_back(10.0*(n - k0)); T.y.push_back(y[n]); }
    return T; }
}

void riseoverlays(const char* listFile, const char* outdir, const char* scanDir = "scan_v2/nights")
{
  using namespace ro;
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0);
  gStyle->SetLineScalePS(0.6);                                // PDF lines like the PNG (DECISIONS.md 34)
  int col[5]; for(int i = 0; i < 5; i++) col[i] = TColor::GetColor(kHex[i]);
  struct Row { int M; std::string night, file, label, summary, iter; long entry; };
  std::vector<Row> rows; { std::ifstream in(listFile); std::string l; while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream ss(l); Row r;
      if(ss >> r.M >> r.night >> r.file >> r.entry >> r.label >> r.summary){ if(!(ss >> r.iter)) r.iter = ""; rows.push_back(r); } } }
  printf("riseoverlays: %zu events\n", rows.size());
  std::map<int, FILE*> idx;    // per M: index.txt (page order + the numbers on the pages)
  std::map<int, int> page;
  for(const Row& R : rows){
    const TString odir = Form("%s/primary%d", outdir, R.M); gSystem->mkdir(odir, kTRUE);
    if(!idx.count(R.M)){ idx[R.M] = fopen(odir + "/index.txt", "w");
      fprintf(idx[R.M], "# riseoverlays.C: page event night file entry | per source: role pixel saturated raw_ADC ADC_after_others_crosstalk(241 ADC run) peak_ns t50_ns t50_minus_primary_t50_ns\n"); }
    // the event's raw traces from the scan
    TFile fin(Form("%s/%s/sources.root", scanDir, R.night.c_str())); TTree* t = (TTree*)fin.Get("sources");
    if(!t){ printf("no sources tree for %s\n", R.night.c_str()); continue; }
    char file[256]; Long64_t entry; static Short_t raw[NPIX*NS];
    t->SetBranchAddress("file", file); t->SetBranchAddress("entry", &entry); t->SetBranchAddress("raw", raw);
    bool found = false; for(Long64_t k = 0; k < t->GetEntries() && !found; k++){ t->GetEntry(k); found = R.file == file && R.entry == entry; }
    if(!found){ printf("%s: not in %s/%s/sources.root\n", R.label.c_str(), scanDir, R.night.c_str()); continue; }
    std::vector<Source> S = ReadSummary(R.summary);
    // iterated-removal status per secondary: text and colour (from iterdrop.txt; empty = no such file)
    std::map<int, std::pair<std::string, int>> status;
    if(!R.iter.empty()){ std::ifstream in(R.iter); std::string l; int round = 0; double fac = 1.0; bool isADC = true, unitSeen = false; double rmax = -1e9; std::map<int, double> val;
      while(std::getline(in, l)){ if(!unitSeen && l.find("corrected_peak_ADC") != std::string::npos){ isADC = true; unitSeen = true; }
        else if(!unitSeen && l.find("corrected_peak_PE") != std::string::npos){ isADC = false; fac = ADCPE; unitSeen = true; }
        if(l.empty() || l[0] == '#') continue; std::istringstream ss(l); std::string k; ss >> k;
        if(k == "R"){ ss >> round; rmax = -1e9; val.clear(); }
        else if(k == "REF"){ int p; double v; ss >> p >> v; v *= fac; rmax = std::max(rmax, v); }
        else if(k == "SEC"){ int p; double v; ss >> p >> v; val[p] = v*fac; }
        else if(k == "ACT"){ std::string a; int p = -1; ss >> a; if(a == "remove" || a == "drop") ss >> p;
          if(a == "remove") status[p] = {Form("NEW: removed in round %d: %.0f ADC #leq reference max %.0f ADC", round, val[p], rmax), kRed+1};
          if(a == "drop") status[p] = {Form("NEW: dropped in round %d: no longer connected (%.0f ADC, max %.0f)", round, val[p], rmax), kOrange+7};
          if(a == "stop") for(auto& q : val) if(!status.count(q.first)) status[q.first] = {Form("NEW: kept: %.0f ADC > reference max %.0f ADC", q.second, rmax), kGreen+3}; } }
      printf("%s: units: %s\n", R.iter.c_str(), isADC ? "ADC file" : "PE file, x 24.1 for display"); }
    if((int)S.size() != R.M){ printf("%s: summary has %zu sources, expected M = %d\n", R.label.c_str(), S.size(), R.M); continue; }
    // time origin = the primary's peak sample
    int k0 = kW0; { const short* r = &raw[S[0].pix*NS]; for(int n = kW0; n <= kW1; n++) if(r[n] < r[k0]) k0 = n; }
    std::vector<Trace> T; for(const Source& s : S) T.push_back(MakeTrace(&raw[s.pix*NS], k0));
    // check: the peak measured here (ADC) / 24.1 = the run's raw PE (FindSources: pedestal - min raw in 230-250)
    for(size_t i = 0; i < S.size(); i++) if(fabs(T[i].ypk/ADCPE - S[i].rawPE) > 0.006) printf("CHECK %s P%d: peak here %.1f ADC, summary raw %.1f ADC\n", R.label.c_str(), S[i].pix, T[i].ypk, S[i].rawPE*ADCPE);
    page[R.M]++;
    fprintf(idx[R.M], "%d %s %s %s %ld |", page[R.M], R.label.c_str(), R.night.c_str(), R.file.c_str(), R.entry);
    for(size_t i = 0; i < S.size(); i++) fprintf(idx[R.M], " %s %d %d %.2f %.2f %+.1f %+.2f %+.2f", S[i].role.c_str(), S[i].pix, S[i].sat, S[i].rawPE*ADCPE, S[i].afterPE*ADCPE, T[i].tpk, T[i].t50, T[i].t50 - T[0].t50);
    fprintf(idx[R.M], "\n");

    // ---- the page ----
    TCanvas c("c", "", 2700, 1000);
    TPad hd("hd", "", 0, 0.885, 1, 1); hd.Draw(); hd.cd();
    Text(0.008, 0.56, Form("#bf{%s}   M = %d sources (the %.0f ADC run: secondaries #geq %.0f ADC raw, connected, in the primary's SIAB)%s", R.label.c_str(), R.M, kSecPE*ADCPE, kSecPE*ADCPE,
                            R.iter.empty() ? "" : "   #color[633]{+ status after the iterated removal}"), 0.30);
    Text(0.008, 0.14, "Traces NOT adjusted: only each channel's pedestal (mean of samples 0-99) removed, sign flipped (pulse up), in ADC.  No crosstalk correction, no scaling, no shift.", 0.25, kGray+2);
    // left: the whole pulse
    const double x0 = -100, x1 = 400, z0 = -60, z1 = 40;
    double lo = 0, hi = 0; for(const Trace& tr : T) for(size_t n = 0; n < tr.t.size(); n++) if(tr.t[n] >= x0 && tr.t[n] <= x1){ lo = std::min(lo, tr.y[n]); hi = std::max(hi, tr.y[n]); }
    const double sp = hi - lo;
    c.cd(); TPad pl("pl", "", 0, 0, 0.345, 0.885); pl.SetMargin(0.15, 0.03, 0.12, 0.08); pl.Draw(); pl.cd();
    Frame("fl", x0, x1, lo - 0.05*sp, hi + 0.06*sp, Form("time after the primary's peak sample [ns]"), "signal [ADC]", 0.045);
    TLine* l0 = new TLine(x0, 0, x1, 0); l0->SetLineColor(kGray+1); l0->SetLineStyle(2); l0->SetBit(kCanDelete); l0->Draw();
    for(int i = (int)T.size() - 1; i >= 0; i--){ std::vector<double> xs, ys; for(size_t n = 0; n < T[i].t.size(); n++) if(T[i].t[n] >= x0 && T[i].t[n] <= x1){ xs.push_back(T[i].t[n]); ys.push_back(T[i].y[n]); }
      TGraph* g = new TGraph(xs.size(), xs.data(), ys.data()); g->SetLineColor(col[i]); g->SetLineWidth(i == 0 ? 3 : 2); g->SetBit(kCanDelete); g->Draw("L"); }
    pl.RedrawAxis(); Text(0.15, 0.935, "whole pulse", 0.05);
    // middle: zoom on the rising edge, samples marked, t_50 = open circle
    double zlo = 0, zhi = 0; for(const Trace& tr : T) for(size_t n = 0; n < tr.t.size(); n++) if(tr.t[n] >= z0 && tr.t[n] <= z1){ zlo = std::min(zlo, tr.y[n]); zhi = std::max(zhi, tr.y[n]); }
    const double zsp = zhi - zlo;
    c.cd(); TPad pm("pm", "", 0.345, 0, 0.645, 0.885); pm.SetMargin(0.15, 0.03, 0.12, 0.08); pm.Draw(); pm.cd();
    TH1F* fz = Frame("fz", z0, z1, zlo - 0.05*zsp, zhi + 0.06*zsp, "time after the primary's peak sample [ns]", "signal [ADC]", 0.05);
    fz->GetXaxis()->SetNdivisions(510);
    TLine* l1 = new TLine(z0, 0, z1, 0); l1->SetLineColor(kGray+1); l1->SetLineStyle(2); l1->SetBit(kCanDelete); l1->Draw();
    for(int i = (int)T.size() - 1; i >= 0; i--){ std::vector<double> xs, ys; for(size_t n = 0; n < T[i].t.size(); n++) if(T[i].t[n] >= z0 && T[i].t[n] <= z1){ xs.push_back(T[i].t[n]); ys.push_back(T[i].y[n]); }
      TGraph* g = new TGraph(xs.size(), xs.data(), ys.data()); g->SetLineColor(col[i]); g->SetLineWidth(i == 0 ? 3 : 2); g->SetMarkerColor(col[i]); g->SetMarkerStyle(kMarkSty[i]); g->SetMarkerSize(1.3); g->SetBit(kCanDelete); g->Draw("LP");
      if(std::isfinite(T[i].t50)){ TGraph* h = new TGraph(1); h->SetPoint(0, T[i].t50, 0.5*T[i].ypk); h->SetMarkerStyle(24); h->SetMarkerSize(2.6); h->SetMarkerColor(col[i]); h->SetBit(kCanDelete); h->Draw("P"); } }
    pm.RedrawAxis(); Text(0.15, 0.935, "rising edge (circle = 50 % of its own peak)", 0.05);
    // right strip: the key and the numbers (off the data)
    c.cd(); TPad pr("pr", "", 0.655, 0, 1, 0.885); pr.SetMargin(0, 0, 0, 0); pr.Draw(); pr.cd();
    Text(0.03, 0.95, "#bf{Measured on each raw trace}", 0.042); Text(0.03, 0.915, "(written here only, nothing applied to the traces)", 0.032, kGray+2);
    const double dy = std::min(0.20, (R.iter.empty() ? 0.87 : 0.90)/R.M);
    for(int i = 0; i < R.M; i++){ const double y = 0.85 - i*dy;
      TLine* k = new TLine(); k->SetBit(kCanDelete); k->SetLineColor(col[i]); k->SetLineWidth(i == 0 ? 3 : 2); k->DrawLineNDC(0.03, y + 0.012, 0.09, y + 0.012);
      Text(0.11, y, Form("#bf{P%d} %s%s", S[i].pix, i == 0 ? "primary" : "secondary", S[i].sat ? "  SATURATED" : ""), 0.038);
      Text(0.11, y - 0.036, Form("raw %.0f ADC, peak at %+.0f ns", T[i].ypk, T[i].tpk), 0.033, kGray+3);
      Text(0.11, y - 0.071, i == 0 ? Form("50 %% rise at %+.1f ns", T[i].t50) : Form("50 %% rise at %+.1f ns = primary %+.1f ns", T[i].t50, T[i].t50 - T[0].t50), 0.033, kGray+3);
      const bool xo = i > 0 && S[i].afterPE < kSecPE;
      Text(0.11, y - 0.106, Form("241 ADC run: %.0f ADC w/o the others' crosstalk%s", S[i].afterPE*ADCPE, xo ? " #rightarrow #bf{crosstalk-only}" : (i == 0 ? "" : " #rightarrow real")), 0.031, xo ? kRed+1 : kGray+2);
      if(i > 0 && status.count(S[i].pix)) Text(0.11, y - 0.141, status[S[i].pix].first.c_str(), 0.031, status[S[i].pix].second); }
    c.SaveAs(Form("%s/event_%s.png", odir.Data(), R.label.c_str()));
    c.SaveAs(Form("%s/event_%s.pdf", odir.Data(), R.label.c_str()));
  }
  for(auto& f : idx) fclose(f.second);
  printf("== riseoverlays done\n");
}
