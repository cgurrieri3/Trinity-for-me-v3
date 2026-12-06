// MakeAllSignalPlots.C  (2026-11-15, plan i-have-updates-on-dreamy-rain step 1.7 / run R8; Opus)
// Decision plots of the PI's crosstalk method (allsignal/CrosstalkRemoval.h 1201fe87) over the R7 result set. Text inputs only, nothing is refit.
//
// Inputs (allsignal/, columns = applyAllSignal.C Append headers, 1-indexed below):
//   pages_cosmic/ (2124 events) + pages_cosmic_every4/ (1692) = 3816 cosmic; pages_hled/ (97 flashes)
//     applied_summary.txt  9 brightest pixel, 11 n_source_SIABs, 12 n_quadrants, 13 n_primaries, 8 trig_fallback, 15 n_not_converged,
//                          17.. order "Q<q>:S<s>(<n primaries>)>S..", last = flags (always 1 token)
//     siabs.txt            2 quadrant 3 siab 5 trigger 6 n_primaries 9 brightest primary raw ADC 12 K_S 14 delta_S (samples) 15 delta at grid end
//                          17 n_receivers 22 converged 30/31/32 rms before / after / own noise (mean over the SIAB's non-primary pixels)
//     quadrants.txt        2 quadrant 4 n_primaries 5 K_Q 7 delta_Q (samples) 8 at grid end 10 n_receivers 15 converged
//                          20/21/22 rms before / after / own noise (pixels of the quadrant's SIABs without primaries)
//     event_<label>/pixels.txt  4 role (source / SIAB / quadrant / other) 10 noise_ADC 11 raw_amplitude_ADC 12 A_ADC 16 fit_step
//     event_<label>/rounds.txt  "Q<q> provisional K_Q ... (<n> receivers ...) [K fixed 1: < 4 receivers] -> cleans S<s> before its fit"
//   decisionplots/uniform4_labels.txt (run script: lists/cosmic.txt sorted -k1,1 -k2,2 -k3,3n, rows NR % 4 == 1 = the uniform every-4th subset,
//     DECISIONS 93) -> global distributions use these 2192 events; by-night and the provisional-K_Q study use all 3816.
//   Old methods on the same events: ../multiprimary/pages_v5/primary*/index.txt (2 label, 9 K = K_S of the brightest pixel's SIAB, 25 quadK_diag
//     = K_Q, 15/16 SIAB rms after / noise, 18/19 quadrant rms after / noise) and ../multisiab/pages_<482|200>/set*/siabs.txt (3 siab, 13 K_S,
//     18 applied, 22/23 rms after / noise), quadrants.txt (2 quadrant, 5 K_Q, 10 applied, 16/17 rms after / noise).
// Class of an event = the scan's new set (scanAllSignal.C:140-141) recomputed from the order column: 0 = one SIAB with primaries,
//   1 = >= 2 SIABs in one quadrant, 2 = >= 2 quadrants with one SIAB each, 3 = >= 2 quadrants and >= 2 SIABs in at least one; -1 = no primaries.
// Outputs (decisionplots/): AllSignalDecisionPlots.pdf (one page per PNG), png/page<NN>_<name>.png, decision_numbers.txt.
// cout: DP_VERBOSE 0 = totals only, 1 = + per-table checks, 2 = + one line per event (class, counts, provisional cleanings).
#include <TCanvas.h>
#include <TPad.h>
#include <TH1F.h>
#include <TH2F.h>
#include <TGraph.h>
#include <TGraphAsymmErrors.h>
#include <TLatex.h>
#include <TLine.h>
#include <TStyle.h>
#include <TDatime.h>
#include <TSystem.h>
#include <TROOT.h>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <algorithm>
#include <functional>

namespace dp {
  // the allsignal folder whose outputs are read (scan_all/, pages, ...); default = the folder above decisionplots/, where
  // run_MakeAllSignalPlots.sh runs. DP_ALLSIGNAL=<folder> reads another copy (the published plots: home archive, allsignal.tar.zst).
  const std::string AS = getenv("DP_ALLSIGNAL") ? getenv("DP_ALLSIGNAL") : "..";
  int VERBOSE = 0;

  // ---------- text helpers ----------
  std::vector<std::string> Split(const std::string& l){ std::istringstream s(l); std::vector<std::string> w; std::string x; while(s >> x) w.push_back(x); return w; }
  double D(const std::string& s){ return strtod(s.c_str(), nullptr); }          // "nan" -> NaN
  int I(const std::string& s){ return atoi(s.c_str()); }
  std::vector<std::vector<std::string>> Rows(const std::string& fn, size_t minCols){
    std::vector<std::vector<std::string>> out; std::ifstream in(fn); if(!in){ printf("WARNING: cannot open %s\n", fn.c_str()); return out; }
    std::string l; long bad = 0; while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; auto w = Split(l); if(w.size() < minCols){ bad++; continue; } out.push_back(w); }
    if(bad) printf("WARNING: %s: %ld rows with fewer than %zu columns skipped\n", fn.c_str(), bad, minCols);
    if(VERBOSE >= 1) printf("read %zu rows from %s\n", out.size(), fn.c_str());
    return out; }
  double Median(std::vector<double> v){ v.erase(std::remove_if(v.begin(), v.end(), [](double x){ return !std::isfinite(x); }), v.end());
    if(v.empty()) return NAN; std::sort(v.begin(), v.end()); const size_t n = v.size(); return n % 2 ? v[n/2] : 0.5*(v[n/2 - 1] + v[n/2]); }
  double Quantile(std::vector<double> v, double q){ v.erase(std::remove_if(v.begin(), v.end(), [](double x){ return !std::isfinite(x); }), v.end());
    if(v.empty()) return NAN; std::sort(v.begin(), v.end()); const double k = q*(v.size() - 1); const size_t i = (size_t)k; return i + 1 < v.size() ? v[i] + (k - i)*(v[i + 1] - v[i]) : v[i]; }
  long CountAbove(const std::vector<double>& v, double cut){ long n = 0; for(double x : v) if(std::isfinite(x) && x > cut) n++; return n; }
  long CountFinite(const std::vector<double>& v){ long n = 0; for(double x : v) if(std::isfinite(x)) n++; return n; }
  double Ratio(double a, double b){ return (std::isfinite(a) && std::isfinite(b) && b > 0) ? a/b : NAN; }

  // ---------- the data ----------
  enum Sample { kCosmicAll = 0, kCosmicEvery4 = 1, kHLED = 2 };
  struct Ev   { std::string label, night; int sample = 0; bool uni = false; int cls = -1, nS = 0, nQ = 0, nPrim = 0, fallback = 0, notConv = 0, brightest = -1; double bADC = NAN; };
  struct Siab { int ev = -1, q = -1, s = -1, trig = 0, nPrim = 0, edge = 0, nRecv = 0, conv = 1; double primADC = NAN, K = NAN, Kerr = NAN, dS = NAN, rB = NAN, rA = NAN, rN = NAN;
                int clean = -1; int cleanRecv = -1; double cleanK = NAN;      // -1 = 1st SIAB of its quadrant (raw traces); 0 = cleaned at a fitted provisional K_Q; 1 = at K_Q fixed 1
                bool Fitted() const { return nRecv >= 4; } };                    // < 4 receivers: K 1, delta 0 (CrosstalkRemoval.h, DECISIONS 90)
  struct Quad { int ev = -1, q = -1, nPrim = 0, edge = 0, nRecv = 0, conv = 1, nFixedClean = 0, nCleanings = 0; double K = NAN, Kerr = NAN, dQ = NAN, rB = NAN, rA = NAN, rN = NAN, primADC = NAN;
                bool Fitted() const { return nRecv >= 4; } };
  struct Pix  { int ev = -1, role = 0; double A = NAN, noise = NAN, raw = NAN; };   // role 1 = SIAB mate (non-primary in a SIAB with primaries), 2 = quadrant pixel
  struct Old  { double K = NAN, rA = NAN, rN = NAN; int applied = 1; };

  struct Data {
    std::vector<Ev> ev; std::vector<Siab> siab; std::vector<Quad> quad; std::vector<Pix> pix;
    std::map<std::string, int> at;                                   // label -> ev index
    std::map<std::string, Old> v5S, v5Q;                             // label -> pages_v5 (one SIAB per event: the brightest pixel's)
    std::map<std::string, Old> mS[2], mQ[2];                         // "<label> <siab|quadrant>" -> multisiab 482 [0] / 200 [1]
  };

  // class from the order tokens "Q3:S4(6)>S0(1)" (scanAllSignal.C:140-141 rule)
  int ClassOf(const std::vector<std::string>& orderTok, int& nS, int& nQ){
    nS = 0; nQ = 0; int maxPerQ = 0;
    for(const auto& t : orderTok){ if(t == "-") continue; const int k = std::count(t.begin(), t.end(), '('); nS += k; nQ++; maxPerQ = std::max(maxPerQ, k); }
    if(nS == 0) return -1; if(nS == 1) return 0; if(nQ == 1) return 1; return maxPerQ >= 2 ? 3 : 2; }

  std::string LabelOf(const std::string& night, const std::string& file, long entry){        // = the run scripts' awk label
    const size_t t = file.find('T'); std::string hms = t == std::string::npos ? "x" : file.substr(t + 1, 8); hms.erase(std::remove(hms.begin(), hms.end(), ':'), hms.end());
    const size_t u = file.rfind('_'); const std::string part = file.substr(u + 1, 4); return night + "_" + hms + "_" + part + "_E" + std::to_string(entry); }

  void ReadSample(Data& d, const std::string& dir, int sample, const std::set<std::string>& uni, bool pixels){
    const std::string base = AS + "/" + dir;
    const size_t ev0 = d.ev.size();
    for(auto& w : Rows(base + "/applied_summary.txt", 18)){
      Ev e; e.label = w[0]; e.night = w[1]; e.sample = sample; e.uni = sample != kHLED && uni.count(e.label);
      e.fallback = I(w[7]); e.brightest = I(w[8]); e.bADC = D(w[9]); e.nPrim = I(w[12]); e.notConv = I(w[14]);
      std::vector<std::string> ord(w.begin() + 16, w.end() - 1); e.cls = ClassOf(ord, e.nS, e.nQ);
      if(e.nS != I(w[10]) || e.nQ != I(w[11])) printf("WARNING %s: order column gives %d SIABs / %d quadrants, table %s / %s\n", e.label.c_str(), e.nS, e.nQ, w[10].c_str(), w[11].c_str());
      if(d.at.count(e.label)) printf("WARNING %s: label twice (%s)\n", e.label.c_str(), dir.c_str());
      d.at[e.label] = d.ev.size(); d.ev.push_back(e); }
    std::map<std::pair<int,int>, size_t> siabAt;                     // (ev, siab) -> index
    for(auto& w : Rows(base + "/siabs.txt", 34)){
      auto it = d.at.find(w[0]); if(it == d.at.end()){ printf("WARNING siabs.txt %s: event not in applied_summary\n", w[0].c_str()); continue; }
      Siab s; s.ev = it->second; s.q = I(w[1]); s.s = I(w[2]); s.trig = I(w[4]); s.nPrim = I(w[5]); s.primADC = D(w[8]); s.K = D(w[11]); s.Kerr = D(w[12]); s.dS = D(w[13]); s.edge = I(w[14]);
      s.nRecv = I(w[16]); s.conv = I(w[21]); s.rB = D(w[29]); s.rA = D(w[30]); s.rN = D(w[31]);
      siabAt[{s.ev, s.s}] = d.siab.size(); d.siab.push_back(s); }
    std::map<std::pair<int,int>, size_t> quadAt;
    for(auto& w : Rows(base + "/quadrants.txt", 22)){
      auto it = d.at.find(w[0]); if(it == d.at.end()){ printf("WARNING quadrants.txt %s: event not in applied_summary\n", w[0].c_str()); continue; }
      Quad q; q.ev = it->second; q.q = I(w[1]); q.nPrim = I(w[3]); q.K = D(w[4]); q.Kerr = D(w[5]); q.dQ = D(w[6]); q.edge = I(w[7]); q.nRecv = I(w[9]); q.conv = I(w[14]);
      q.rB = D(w[19]); q.rA = D(w[20]); q.rN = D(w[21]);
      quadAt[{q.ev, q.q}] = d.quad.size(); d.quad.push_back(q); }
    // per event: provisional K_Q cleanings (rounds.txt) and, if asked, the non-primary pixels (pixels.txt)
    long nProv = 0, nFixed = 0, nPix = 0;
    for(size_t i = ev0; i < d.ev.size(); i++){
      const std::string ed = base + "/event_" + d.ev[i].label;
      { std::ifstream in(ed + "/rounds.txt"); if(!in) printf("WARNING: no %s/rounds.txt\n", ed.c_str()); std::string l;
        while(std::getline(in, l)){ if(l.size() < 3 || l[0] != 'Q' || l.find(" provisional K_Q ") == std::string::npos) continue;
          int q = -1, s = -1, recv = -1; double K = NAN; sscanf(l.c_str(), "Q%d provisional K_Q %lf", &q, &K);
          const size_t pr = l.find(" receivers"); if(pr != std::string::npos){ size_t b = l.rfind('(', pr); if(b != std::string::npos) recv = atoi(l.c_str() + b + 1); }
          const size_t pc = l.find("-> cleans S"); if(pc != std::string::npos) s = atoi(l.c_str() + pc + 11);
          const bool fixed = l.find("[K fixed 1") != std::string::npos;
          auto si = siabAt.find({(int)i, s}); if(si == siabAt.end()){ printf("WARNING %s: provisional line cleans S%d, not in siabs.txt\n", d.ev[i].label.c_str(), s); continue; }
          Siab& S = d.siab[si->second]; S.clean = fixed ? 1 : 0; S.cleanRecv = recv; S.cleanK = K; nProv++; nFixed += fixed;
          auto qi = quadAt.find({(int)i, q}); if(qi != quadAt.end()){ d.quad[qi->second].nCleanings++; d.quad[qi->second].nFixedClean += fixed; } } }
      if(pixels){ std::ifstream in(ed + "/pixels.txt"); if(!in) printf("WARNING: no %s/pixels.txt\n", ed.c_str()); std::string l;
        while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; auto w = Split(l); if(w.size() < 27) continue;
          const int role = w[3] == "SIAB" ? 1 : w[3] == "quadrant" ? 2 : 0; if(!role) continue;
          Pix p; p.ev = i; p.role = role; p.noise = D(w[9]); p.raw = D(w[10]); p.A = D(w[11]); d.pix.push_back(p); nPix++; } }
      if(VERBOSE >= 2){ const Ev& e = d.ev[i]; printf("  %s class %d: %d SIABs %d quadrants %d primaries, fallback %d, not converged %d%s\n", e.label.c_str(), e.cls, e.nS, e.nQ, e.nPrim, e.fallback, e.notConv, e.uni ? " [uniform]" : ""); } }
    printf("%s: %zu events, %zu SIAB rows total, %zu quadrant rows total; provisional cleanings %ld (K_Q fixed 1: %ld); non-primary pixels %ld\n",
           dir.c_str(), d.ev.size() - ev0, d.siab.size(), d.quad.size(), nProv, nFixed, nPix); }

  void ReadOld(Data& d){
    for(int M = 2; M <= 5; M++) for(auto& w : Rows(AS + Form("/../multiprimary/pages_v5/primary%d/index.txt", M), 50)){
      Old s; s.K = D(w[8]); s.rA = D(w[14]); s.rN = D(w[15]); d.v5S[w[1]] = s;
      Old q; q.K = D(w[24]); q.rA = D(w[17]); q.rN = D(w[18]); d.v5Q[w[1]] = q; }
    const char* cut[2] = {"482", "200"};
    for(int c = 0; c < 2; c++) for(int set = 1; set <= 3; set++){
      for(auto& w : Rows(AS + Form("/../multisiab/pages_%s/set%d/siabs.txt", cut[c], set), 30)){ Old s; s.K = D(w[12]); s.applied = I(w[17]); s.rA = D(w[21]); s.rN = D(w[22]); d.mS[c][w[0] + " " + w[2]] = s; }
      for(auto& w : Rows(AS + Form("/../multisiab/pages_%s/set%d/quadrants.txt", cut[c], set), 17)){ Old q; q.K = D(w[4]); q.applied = I(w[9]); q.rA = D(w[15]); q.rN = D(w[16]); d.mQ[c][w[0] + " " + w[1]] = q; } }
    printf("old: pages_v5 %zu events; multisiab 482 %zu SIABs %zu quadrants; 200 %zu SIABs %zu quadrants\n", d.v5S.size(), d.mS[0].size(), d.mQ[0].size(), d.mS[1].size(), d.mQ[1].size()); }

  // ---------- drawing helpers (as ../multiprimary/Writeup/MakeStep5Figures.C:75-84) ----------
  const int kBefore = kBlack, kAfter = kMagenta + 1, kOldCol = kOrange + 7, kLone = kAzure + 1;
  const int ClassCol[4] = {kAzure + 1, kGreen + 2, kOrange + 7, kRed + 1};
  const char* ClassName[4] = {"class 0: 1 SIAB", "class 1: >= 2 SIABs, 1 quadrant", "class 2: >= 2 quadrants, 1 SIAB each", "class 3: >= 2 quadrants, >= 2 SIABs in one"};
  const char* ClassShort[4] = {"class 0: 1 SIAB", "class 1: 1 quadrant", "class 2: quadrants, 1 SIAB each", "class 3: quadrants, >= 2 SIABs"};
  int gId = 0;
  // visible characters of a ROOT latex string (#bf, #sigma, #color[..], braces, _ and ^ not counted; a greek letter = 1)
  int VisLen(const std::string& s){ int n = 0; for(size_t i = 0; i < s.size(); i++){ const char ch = s[i];
      if(ch == '#'){ size_t j = i + 1; while(j < s.size() && isalpha((unsigned char)s[j])) j++; const std::string w = s.substr(i + 1, j - i - 1);
        if(j < s.size() && s[j] == '['){ while(j < s.size() && s[j] != ']') j++; j++; } if(w != "bf" && w != "color" && w != "it") n++; i = j - 1; continue; }
      if(ch == '{' || ch == '}' || ch == '_' || ch == '^') continue; n++; } return n; }
  // largest text size <= size so that s spans at most frac of the current pad's width (Helvetica ~0.52 em per character)
  double FitSize(const std::string& s, double size, double frac){ const double W = gPad->GetWw()*gPad->GetAbsWNDC(), Hh = gPad->GetWh()*gPad->GetAbsHNDC();
    const int n = std::max(1, VisLen(s)); return std::min(size, frac*W/(0.52*n*std::min(W, Hh))); }
  double FitSizeY(const std::string& s, double size, double frac){ const double W = gPad->GetWw()*gPad->GetAbsWNDC(), Hh = gPad->GetWh()*gPad->GetAbsHNDC();   // a vertical text (y-axis title)
    const int n = std::max(1, VisLen(s)); return std::min(size, frac*Hh/(0.52*n*std::min(W, Hh))); }
  std::string Id(const char* p){ return Form("%s_%d", p, gId++); }
  void Strip(TCanvas& c, double y0, const std::vector<std::pair<std::string, int>>& items, double size = 0.42){
    c.cd(); TPad* p = new TPad(Id("strip").c_str(), "", 0, y0, 1, 1); p->SetBit(kCanDelete); p->Draw(); p->cd();
    double need = 0.01; for(auto& it : items) need += 0.012 + 0.0105*VisLen(it.first)*size/0.42;       // shrink the strip text when it would not fit the width
    if(need > 0.99) size *= (0.99 - 0.01 - 0.012*items.size())/(need - 0.01 - 0.012*items.size());
    double x = 0.01; for(auto& it : items){ TLatex* t = new TLatex(x, 0.35, it.first.c_str()); t->SetNDC(); t->SetTextSize(size); t->SetTextColor(it.second); t->SetTextFont(42); t->SetBit(kCanDelete); t->Draw();
      x += 0.012 + 0.0105*VisLen(it.first)*size/0.42; } }
  // source line(s) at the bottom; split in two at the "; " nearest the middle when one line would need a text smaller than 0.012
  void Footer(TCanvas& c, std::string s, bool hist = true){ c.cd(); if(hist) s += " Histogram edge bins hold the overflow.";
    std::vector<std::string> lines = {s};
    if(FitSize(s, 0.016, 0.99) < 0.014){ size_t best = std::string::npos; for(size_t k = s.find("; "); k != std::string::npos; k = s.find("; ", k + 1)) if(best == std::string::npos || fabs((double)k - s.size()/2.0) < fabs((double)best - s.size()/2.0)) best = k;
      if(best != std::string::npos) lines = {s.substr(0, best + 1), s.substr(best + 2)}; }
    double size = 0.016; for(auto& l : lines) size = std::min(size, FitSize(l, 0.016, 0.99));
    for(size_t k = 0; k < lines.size(); k++){ TLatex* t = new TLatex(0.005, lines.size() == 1 ? 0.012 : (k == 0 ? 0.021 : 0.004), lines[k].c_str()); t->SetNDC(); t->SetTextSize(size); t->SetTextColor(kGray + 2); t->SetTextFont(42); t->SetBit(kCanDelete); t->Draw(); } }
  std::vector<TVirtualPad*> Grid(TCanvas& c, int nx, int ny, double yTop = 0.93){
    c.cd(); TPad* m = new TPad(Id("main").c_str(), "", 0, 0.035, 1, yTop); m->SetBit(kCanDelete); m->Draw(); m->Divide(nx, ny, 0.002, 0.002);
    std::vector<TVirtualPad*> v; for(int i = 1; i <= nx*ny; i++){ TVirtualPad* p = m->cd(i); p->SetLeftMargin(0.13); p->SetRightMargin(0.05); p->SetBottomMargin(0.15); p->SetTopMargin(0.16); v.push_back(p); } return v; }
  TH1F* Frame(double x0, double x1, double y0, double y1, const char* xt, const char* yt){
    TH1F* f = new TH1F(Id("frame").c_str(), "", 10, x0, x1); f->SetDirectory(0); f->SetBit(kCanDelete); f->SetMinimum(y0); f->SetMaximum(y1); f->SetStats(0);
    f->GetXaxis()->SetTitle(xt); f->GetYaxis()->SetTitle(yt); f->GetXaxis()->SetTitleSize(FitSize(xt, 0.05, 0.80)); f->GetYaxis()->SetTitleSize(FitSizeY(yt, 0.05, 0.80));
    f->GetXaxis()->SetLabelSize(0.045); f->GetYaxis()->SetLabelSize(0.045); f->GetYaxis()->SetTitleOffset(1.2); f->Draw("AXIS"); return f; }
  void Title(const std::string& s, const std::string& sub = "", double size = 0.050){
    TLatex* t = new TLatex(0.13, 0.945, s.c_str()); t->SetNDC(); t->SetTextSize(FitSize(s, size, 0.85)); t->SetTextFont(62); t->SetBit(kCanDelete); t->Draw();
    if(!sub.empty()){ TLatex* u = new TLatex(0.13, 0.885, sub.c_str()); u->SetNDC(); u->SetTextSize(FitSize(sub, 0.042, 0.85)); u->SetTextFont(42); u->SetBit(kCanDelete); u->Draw(); } }
  TH1F* H(int nb, double lo, double hi, int col, int w = 3, int style = 1){ TH1F* h = new TH1F(Id("h").c_str(), "", nb, lo, hi); h->SetDirectory(0); h->SetBit(kCanDelete); h->SetLineColor(col); h->SetLineWidth(w); h->SetLineStyle(style); return h; }
  void Fill(TH1* h, double x){ if(!std::isfinite(x)) return; const double lo = h->GetXaxis()->GetXmin(), hi = h->GetXaxis()->GetXmax(); h->Fill(std::max(lo + 1e-9*(hi - lo), std::min(hi - 1e-9*(hi - lo), x))); }
  void VLine(double x, double y0, double y1, int col = kGray + 2, int style = 2){ TLine* l = new TLine(x, y0, x, y1); l->SetLineColor(col); l->SetLineStyle(style); l->SetLineWidth(2); l->SetBit(kCanDelete); l->Draw(); }
  void HLine(double x0, double x1, double y, int col = kGray + 2, int style = 2){ TLine* l = new TLine(x0, y, x1, y); l->SetLineColor(col); l->SetLineStyle(style); l->SetLineWidth(2); l->SetBit(kCanDelete); l->Draw(); }

  struct Curve { std::vector<double> v; int col; int style = 1; bool fill = false; int width = 3; };
  // one histogram panel: curves overlaid, values outside [lo, hi] go to the edge bins ("edge bins: overflow" in the axis title)
  void Panel(TVirtualPad* p, const std::vector<Curve>& cs, int nb, double lo, double hi, bool logy, const std::string& title, const std::string& xt, const char* yt = "entries",
             const std::vector<double>& vlines = {}, const std::string& sub = ""){
    p->cd(); p->SetLogy(logy); std::vector<TH1F*> hs; double top = 1;
    for(const Curve& c : cs){ TH1F* h = H(nb, lo, hi, c.fill ? kGray + 1 : c.col, c.fill ? 1 : c.width, c.style); if(c.fill) h->SetFillColorAlpha(kGray, 0.6); for(double x : c.v) Fill(h, x); hs.push_back(h); top = std::max(top, h->GetMaximum()); }
    Frame(lo, hi, logy ? 0.5 : 0, logy ? 3*top : 1.15*top, xt.c_str(), yt);
    for(TH1F* h : hs) h->Draw("HIST SAME");
    for(double x : vlines) VLine(x, logy ? 0.5 : 0, logy ? 3*top : 1.15*top);
    gPad->RedrawAxis(); Title(title, sub); }
  struct Pts { std::vector<double> x, y; int col; int marker = 20; double size = 0.7; };
  void Scatter(TVirtualPad* p, const std::vector<Pts>& ps, double x0, double x1, double y0, double y1, const std::string& title, const char* xt, const char* yt, bool diag, bool logx = false, const std::string& sub = ""){
    p->cd(); p->SetLogx(logx); TH1F* fr = Frame(x0, x1, y0, y1, xt, yt); if(logx){ fr->GetXaxis()->SetMoreLogLabels(); fr->GetXaxis()->SetNoExponent(); }
    if(diag){ TLine* l = new TLine(std::max(x0, y0), std::max(x0, y0), std::min(x1, y1), std::min(x1, y1)); l->SetLineColor(kGray + 2); l->SetLineWidth(2); l->SetBit(kCanDelete); l->Draw(); }
    for(const Pts& s : ps){ std::vector<double> x, y;                        // finite points only, clamped to the frame edge
      for(size_t i = 0; i < s.x.size(); i++){ if(!std::isfinite(s.x[i]) || !std::isfinite(s.y[i])) continue; x.push_back(std::max(x0, std::min(x1, s.x[i]))); y.push_back(std::max(y0, std::min(y1, s.y[i]))); }
      if(x.empty()) continue;
      TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetBit(kCanDelete); g->SetMarkerStyle(s.marker); g->SetMarkerSize(s.size); g->SetMarkerColor(s.col); g->Draw("P"); }
    gPad->RedrawAxis(); Title(title, sub); }

  // ---------- the PDF ----------
  struct Book { std::string pdf, pngdir; int n = 0;
    void Add(TCanvas& c, const char* name, bool last = false){ n++; c.SaveAs(Form("%s/page%02d_%s.png", pngdir.c_str(), n, name)); c.Print((pdf + (n == 1 ? "(" : last ? ")" : "")).c_str(), Form("Title:%s", name)); } };

  std::string F(double x, int p = 3){ return std::isfinite(x) ? std::string(Form("%.*f", p, x)) : std::string("-"); }
}

void MakeAllSignalPlots(){
  using namespace dp;
  if(gSystem->Getenv("DP_VERBOSE")) VERBOSE = atoi(gSystem->Getenv("DP_VERBOSE"));
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gROOT->SetBatch(kTRUE); gStyle->SetPalette(kBird);
  const std::string OUT = AS + "/decisionplots";
  gSystem->mkdir((OUT + "/png").c_str(), kTRUE);

  // ---------- read ----------
  Data d;
  std::set<std::string> uni; { std::ifstream in(OUT + "/uniform4_labels.txt"); std::string l; while(std::getline(in, l)) if(!l.empty() && l[0] != '#') uni.insert(Split(l)[0]); }
  printf("uniform every-4th subset: %zu labels (DECISIONS 93: 2192)\n", uni.size());
  ReadSample(d, "pages_cosmic", kCosmicAll, uni, true);           // pixels read for every event, used only for uniform ones
  ReadSample(d, "pages_cosmic_every4", kCosmicEvery4, uni, true);
  ReadSample(d, "pages_hled", kHLED, uni, true);
  ReadOld(d);
  long nUniFound = 0; for(auto& e : d.ev) nUniFound += e.uni; printf("uniform labels found in the results: %ld of %zu\n", nUniFound, uni.size());

  { std::map<std::pair<int,int>, double> mx; for(auto& s : d.siab){ double& m = mx[{s.ev, s.q}]; m = std::max(m, s.primADC); }
    for(auto& q : d.quad){ auto it = mx.find({q.ev, q.q}); if(it != mx.end()) q.primADC = it->second; } }
  std::vector<int> brightQ(d.ev.size(), -1);                       // quadrant of the brightest pixel's SIAB (pages_v5 had that SIAB only)
  for(auto& s : d.siab) if(s.s == d.ev[s.ev].brightest/16) brightQ[s.ev] = s.q;
  auto isCos = [&](int ev){ return d.ev[ev].sample != kHLED; };
  auto isUni = [&](int ev){ return d.ev[ev].uni; };
  auto isHled = [&](int ev){ return d.ev[ev].sample == kHLED; };
  auto clsOf = [&](int ev){ return d.ev[ev].cls; };

  FILE* num = fopen((OUT + "/decision_numbers.txt").c_str(), "w");
  fprintf(num, "# MakeAllSignalPlots.C %s: numbers behind AllSignalDecisionPlots.pdf. Sources: allsignal/pages_cosmic, pages_cosmic_every4, pages_hled\n"
               "# (applied_summary.txt, siabs.txt, quadrants.txt, event_*/rounds.txt, event_*/pixels.txt; columns in the macro header). ADC; delays in ns (table: samples x 10).\n"
               "# rms = rms of the pedestal-subtracted trace, -50..+700 ns after the quadrant's earliest primary (applyAllSignal.C:80-83), before = raw, after = corrected;\n"
               "# own noise = the same pixels' pedestal rms (samples 0-99). SIAB rows: the SIAB's non-primary pixels; quadrant rows: pixels of its SIABs without primaries.\n",
          TDatime().AsSQLString());

  Book book; book.pdf = OUT + "/AllSignalDecisionPlots.pdf"; book.pngdir = OUT + "/png";

  // ========== page 1: overview table ==========
  {
    TCanvas c("c1", "", 2000, 1100); c.cd();
    long nCos = 0, nUni = 0, nH = 0, nUniCls[5] = {0}, nAllCls[5] = {0}, fb[3] = {0}, fbU[3] = {0};
    for(auto& e : d.ev){ if(e.sample == kHLED){ nH++; continue; } nCos++; nAllCls[e.cls + 1]++; if(e.fallback >= 0 && e.fallback <= 2) fb[e.fallback]++;
      if(e.uni){ nUni++; nUniCls[e.cls + 1]++; if(e.fallback >= 0 && e.fallback <= 2) fbU[e.fallback]++; } }
    auto siabCount = [&](std::function<bool(const Siab&)> sel, long& n, long& lone, long& nc, long& edge, long& fixed){ n = lone = nc = edge = fixed = 0;
      for(auto& s : d.siab){ if(!sel(s)) continue; n++; lone += s.nPrim == 1; nc += !s.conv; edge += s.edge != 0; fixed += !s.Fitted(); } };
    auto quadCount = [&](std::function<bool(const Quad&)> sel, long& n, long& nc, long& edge, long& fixed){ n = nc = edge = fixed = 0;
      for(auto& q : d.quad){ if(!sel(q)) continue; n++; nc += !q.conv; edge += q.edge != 0; fixed += !q.Fitted(); } };
    long sn[3], sl[3], snc[3], se[3], sf[3], qn[3], qnc[3], qe[3], qf[3];
    for(int k = 0; k < 3; k++){
      std::function<bool(int)> evSel = k == 0 ? std::function<bool(int)>(isUni) : k == 1 ? std::function<bool(int)>(isCos) : std::function<bool(int)>(isHled);
      siabCount([&](const Siab& s){ return evSel(s.ev); }, sn[k], sl[k], snc[k], se[k], sf[k]); quadCount([&](const Quad& q){ return evSel(q.ev); }, qn[k], qnc[k], qe[k], qf[k]);
      fprintf(num, "%s: events %ld SIABs %ld lone %ld not_converged %ld dS_edge %ld KS_fixed1 %ld | quadrants %ld not_converged %ld dQ_edge %ld KQ_fixed1 %ld\n", k == 0 ? "uniform" : k == 1 ? "all cosmic" : "HLED",
              k == 0 ? nUni : k == 1 ? nCos : nH, sn[k], sl[k], snc[k], se[k], sf[k], qn[k], qnc[k], qe[k], qf[k]); }
    auto T3 = [](const long* v){ return std::string(Form("%ld / %ld / %ld", v[0], v[1], v[2])); };
    long pc = 0, pf = 0; for(auto& s : d.siab) if(isCos(s.ev) && s.clean >= 0){ pc++; pf += s.clean == 1; }
    struct Line { std::string t; int col; bool bold; };
    std::vector<Line> LL = {
      {"PI method (CrosstalkRemoval.h 1201fe87): result set R7, 15 Nov 2026", kBlack, true},
      {Form("cosmic events %ld = pages_cosmic 2124 (every stored event of nights 20241012..~20250418) + pages_cosmic_every4 1692;  HLED flashes %ld", nCos, nH), kBlack, false},
      {Form("uniform every-4th subset (all 159 nights; the distributions on pages 2, 3, 5, 6, 8, 9): %ld events", nUni), kBlack, false},
      {Form("     classes (uniform): 0: %ld | 1: %ld | 2: %ld | 3: %ld | no primaries: %ld        (all cosmic: %ld | %ld | %ld | %ld | %ld)", nUniCls[1], nUniCls[2], nUniCls[3], nUniCls[4], nUniCls[0],
            nAllCls[1], nAllCls[2], nAllCls[3], nAllCls[4], nAllCls[0]), kBlack, false},
      {"     class 0 = 1 SIAB with primaries; 1 = >= 2 SIABs in 1 quadrant; 2 = >= 2 quadrants, 1 SIAB each; 3 = >= 2 quadrants, >= 2 SIABs in one (scanAllSignal.C:140-141)", kGray + 2, false},
      {Form("     trigger SIAB (uniform): from the trigger cell %ld | fallback 1 (no record) %ld | fallback 2 (cell SIAB < 240 ADC) %ld", fbU[0], fbU[1], fbU[2]), kBlack, false},
      {"counts below: uniform / all cosmic / HLED", kGray + 2, false},
      {"SIABs with primaries " + T3(sn) + ";  lone (1 primary) " + T3(sl) + ";  not converged " + T3(snc), kBlack, false},
      {"     #delta_{S} at the grid end (-10 or +10 ns) " + T3(se) + ";  K_{S} fixed 1 (< 4 receivers) " + T3(sf), kBlack, false},
      {"quadrants with primaries " + T3(qn) + ";  not converged " + T3(qnc) + ";  #delta_{Q} at the grid end (-20 or +10 ns) " + T3(qe) + ";  K_{Q} fixed 1 " + T3(qf), kBlack, false},
      {Form("provisional K_{Q} cleanings (all cosmic): %ld, of them at K_{Q} fixed 1 (0 receivers after the quadrant's 1st SIAB) %ld  (page 11)", pc, pf), kBlack, false},
      {"pages: 2 rms before / after | 3 rms / own noise | 4 new vs old rms | 5 K per class | 6 K vs brightness | 7 K new vs old | 8 own signals A_{i} | 9 delays | 10 by night | 11 K_{Q} = 1 cleanings | 12 HLED", kGray + 2, false} };
    fprintf(num, "classes uniform none/0/1/2/3 %ld %ld %ld %ld %ld; all cosmic %ld %ld %ld %ld %ld; trigger fallback uniform 0/1/2 %ld %ld %ld, all cosmic %ld %ld %ld; provisional cleanings %ld fixed1 %ld\n",
            nUniCls[0], nUniCls[1], nUniCls[2], nUniCls[3], nUniCls[4], nAllCls[0], nAllCls[1], nAllCls[2], nAllCls[3], nAllCls[4], fbU[0], fbU[1], fbU[2], fb[0], fb[1], fb[2], pc, pf);
    double body = 0.024; for(auto& l : LL) if(!l.bold) body = std::min(body, FitSize(l.t, 0.024, 0.96));       // one size for every body line
    double y = 0.92; for(auto& l : LL){ TLatex* t = new TLatex(0.02, y, l.t.c_str()); t->SetNDC(); t->SetTextSize(l.bold ? 0.034 : body); t->SetTextFont(l.bold ? 62 : 42); t->SetTextColor(l.col); t->SetBit(kCanDelete); t->Draw(); y -= l.bold ? 0.09 : 0.068; }
    Footer(c, "Sources: allsignal/pages_cosmic, pages_cosmic_every4, pages_hled: applied_summary.txt, siabs.txt (17 n_receivers, 15 delta_at_grid_end, 22 converged), quadrants.txt (10, 8, 15), event_*/rounds.txt; decisionplots/uniform4_labels.txt", false);
    book.Add(c, "overview");
  }

  // per-class vectors helper
  auto siabV = [&](std::function<bool(const Siab&)> sel, std::function<double(const Siab&)> val){ std::vector<double> v; for(auto& s : d.siab) if(sel(s)) v.push_back(val(s)); return v; };
  auto quadV = [&](std::function<bool(const Quad&)> sel, std::function<double(const Quad&)> val){ std::vector<double> v; for(auto& q : d.quad) if(sel(q)) v.push_back(val(q)); return v; };

  // ========== page 2: rms before / after with own noise, per class (uniform) ==========
  {
    TCanvas c("c2", "", 2000, 1100);
    Strip(c, 0.93, {{"#bf{before}", kBefore}, {"#bf{after (PI method)}", kAfter}, {"grey: the same pixels' own noise #sigma_{i} (pedestal rms)", kGray + 2}, {"uniform every-4th subset", kGray + 2}}, 0.36);
    auto pads = Grid(c, 4, 2);
    fprintf(num, "\n## page 2/3 (uniform): per class  SIAB rows: n, median rms before / after / own noise, median after/noise, n after/noise > 1.3 | quadrant rows: same\n");
    for(int k = 0; k < 4; k++){
      auto sS = [&](const Siab& s){ return isUni(s.ev) && clsOf(s.ev) == k; }; auto sQ = [&](const Quad& q){ return isUni(q.ev) && clsOf(q.ev) == k; };
      auto b = siabV(sS, [](const Siab& s){ return s.rB; }), a = siabV(sS, [](const Siab& s){ return s.rA; }), n = siabV(sS, [](const Siab& s){ return s.rN; });
      Panel(pads[k], {{n, kGray, 1, true}, {b, kBefore}, {a, kAfter}}, 60, 0, 300, true, ClassShort[k], "rms of the SIAB's non-primary pixels [ADC]", "SIABs", {}, Form("%ld SIABs with primaries (and non-primaries)", CountFinite(a)));
      auto qb = quadV(sQ, [](const Quad& q){ return q.rB; }), qa = quadV(sQ, [](const Quad& q){ return q.rA; }), qn = quadV(sQ, [](const Quad& q){ return q.rN; });
      Panel(pads[4 + k], {{qn, kGray, 1, true}, {qb, kBefore}, {qa, kAfter}}, 60, 0, 150, true, ClassShort[k], "rms of the SIABs without primaries [ADC]", "quadrants", {}, Form("%ld quadrants", CountFinite(qa)));
      auto rs = siabV(sS, [](const Siab& s){ return Ratio(s.rA, s.rN); }); auto rq = quadV(sQ, [](const Quad& q){ return Ratio(q.rA, q.rN); });
      fprintf(num, "class %d: SIAB %ld %.1f / %.1f / %.1f ratio %.3f >1.3 %ld | quadrant %ld %.1f / %.1f / %.1f ratio %.3f >1.3 %ld\n", k, CountFinite(a), Median(b), Median(a), Median(n), Median(rs), CountAbove(rs, 1.3),
              CountFinite(qa), Median(qb), Median(qa), Median(qn), Median(rq), CountAbove(rq, 1.3)); }
    Footer(c, "Sources: siabs.txt cols 30/31/32 (one entry per SIAB with primaries), quadrants.txt cols 20/21/22 (one per quadrant with primaries); rms window -50..+700 ns after the quadrant's earliest primary (applyAllSignal.C:80-83). After keeps each pixel's own light.");
    book.Add(c, "rms_per_class");
  }

  // ========== page 3: rms after / own noise per class (uniform), lone vs >= 2 primaries ==========
  {
    TCanvas c("c3", "", 2000, 1100);
    Strip(c, 0.93, {{"#bf{after / own noise: SIABs with >= 2 primaries}", kAfter}, {"#bf{SIABs with 1 primary (lone)}", kLone}, {"#bf{quadrants}", kAfter}, {"1 = noise only (dashed)", kGray + 2}}, 0.36);
    auto pads = Grid(c, 4, 2);
    for(int k = 0; k < 4; k++){
      auto sS = [&](const Siab& s){ return isUni(s.ev) && clsOf(s.ev) == k; };
      auto rm = siabV([&](const Siab& s){ return sS(s) && s.nPrim >= 2; }, [](const Siab& s){ return Ratio(s.rA, s.rN); });
      auto rl = siabV([&](const Siab& s){ return sS(s) && s.nPrim == 1; }, [](const Siab& s){ return Ratio(s.rA, s.rN); });
      Panel(pads[k], {{rm, kAfter}, {rl, kLone}}, 60, 0, 4, true, ClassShort[k], "rms after / own noise", "SIABs", {1.0}, Form("SIABs: median %s (>= 2 primaries), %s (lone)", F(Median(rm)).c_str(), F(Median(rl)).c_str()));
      auto rq = quadV([&](const Quad& q){ return isUni(q.ev) && clsOf(q.ev) == k; }, [](const Quad& q){ return Ratio(q.rA, q.rN); });
      Panel(pads[4 + k], {{rq, kAfter}}, 60, 0, 4, true, ClassShort[k], "rms after / own noise", "quadrants", {1.0}, Form("quadrants: median %s, > 1.3: %ld of %ld", F(Median(rq)).c_str(), CountAbove(rq, 1.3), CountFinite(rq))); }
    Footer(c, "Sources: siabs.txt cols 31/32 and 6 (n_primaries), quadrants.txt cols 21/22. Values > 1 include the non-primary pixels' own light (a shower image is wider than its primaries), not only left-over crosstalk.");
    book.Add(c, "rms_over_noise");
  }

  // ========== page 4: new vs old rms after / own noise on the same SIAB / quadrant ==========
  {
    TCanvas c("c4", "", 2000, 1100);
    Strip(c, 0.93, {{"#bf{old method, same SIAB / quadrant}", kOldCol}, {"#bf{PI method (new)}", kAfter}, {"rms after / own noise; 1 = noise (dashed); all cosmic events that both runs did", kGray + 2}}, 0.36);
    auto pads = Grid(c, 3, 2);
    fprintf(num, "\n## page 4 (all cosmic, matched): SIAB / quadrant  n, median after/noise old / new, n new better (by > 0.05) / same / worse\n");
    const char* oldName[3] = {"pages_v5", "multisiab 482", "multisiab 200"};
    for(int m = 0; m < 3; m++) for(int row = 0; row < 2; row++){
      std::vector<double> o, n; long better = 0, same = 0, worse = 0;
      if(row == 0) for(auto& s : d.siab){ if(!isCos(s.ev)) continue; const Ev& e = d.ev[s.ev]; const Old* p = nullptr;
          if(m == 0){ if(s.s != e.brightest/16) continue; auto it = d.v5S.find(e.label); if(it != d.v5S.end()) p = &it->second; }
          else { auto it = d.mS[m - 1].find(e.label + " " + std::to_string(s.s)); if(it != d.mS[m - 1].end()) p = &it->second; }
          if(!p) continue; const double ro = Ratio(p->rA, p->rN), rn = Ratio(s.rA, s.rN); if(!std::isfinite(ro) || !std::isfinite(rn)) continue;
          o.push_back(ro); n.push_back(rn); if(rn < ro - 0.05) better++; else if(rn > ro + 0.05) worse++; else same++; }
      else for(auto& q : d.quad){ if(!isCos(q.ev)) continue; const Ev& e = d.ev[q.ev]; const Old* p = nullptr;
          if(m == 0){ if(q.q != brightQ[q.ev]) continue; auto it = d.v5Q.find(e.label); if(it != d.v5Q.end()) p = &it->second; }
          else { auto it = d.mQ[m - 1].find(e.label + " " + std::to_string(q.q)); if(it != d.mQ[m - 1].end()) p = &it->second; }
          if(!p) continue; const double ro = Ratio(p->rA, p->rN), rn = Ratio(q.rA, q.rN); if(!std::isfinite(ro) || !std::isfinite(rn)) continue;
          o.push_back(ro); n.push_back(rn); if(rn < ro - 0.05) better++; else if(rn > ro + 0.05) worse++; else same++; }
      Panel(pads[row*3 + m], {{o, kOldCol, 2}, {n, kAfter}}, 60, 0, 4, true,
            Form("%s: new vs %s", row ? "quadrants" : "SIABs", oldName[m]), "rms after / own noise", row ? "quadrants" : "SIABs", {1.0},
            Form("%zu; median old %s -> new %s; new better / same / worse %ld / %ld / %ld", n.size(), F(Median(o), 2).c_str(), F(Median(n), 2).c_str(), better, same, worse));
      fprintf(num, "%s vs %s: %zu, median %.3f -> %.3f, better %ld same %ld worse %ld\n", row ? "quadrant" : "SIAB", oldName[m], n.size(), Median(o), Median(n), better, same, worse); }
    Footer(c, "Old: pages_v5 (12 Nov; 1 SIAB, connected >= 482 ADC) index.txt cols 15/16 (SIAB), 18/19 (quadrant), its SIAB = the brightest pixel's; multisiab (13 Nov) pages_<482|200>/set*/siabs.txt cols 22/23, quadrants.txt 16/17; better/worse = by more than 0.05; the pixel sets differ (old: non-sources of the old rule, new: non-primaries of the PI rule).");
    book.Add(c, "rms_new_vs_old");
  }

  // ========== page 5: K_S and K_Q per class (uniform) ==========
  {
    TCanvas c("c5", "", 2000, 1100);
    Strip(c, 0.93, {{"#bf{K_{S}: SIABs with >= 2 primaries}", kAfter}, {"#bf{lone (1 primary)}", kLone}, {"#bf{K_{Q}}", kAfter}, {"fitted only (>= 4 receivers); 1 = library as built (dashed); uniform subset", kGray + 2}}, 0.36);
    auto pads = Grid(c, 4, 2);
    fprintf(num, "\n## page 5 (uniform): per class K_S median (>=2 / lone), central 90%% range, n outside -1..3; K_Q median, range\n");
    for(int k = 0; k < 4; k++){
      auto km = siabV([&](const Siab& s){ return isUni(s.ev) && clsOf(s.ev) == k && s.Fitted() && s.nPrim >= 2; }, [](const Siab& s){ return s.K; });
      auto kl = siabV([&](const Siab& s){ return isUni(s.ev) && clsOf(s.ev) == k && s.Fitted() && s.nPrim == 1; }, [](const Siab& s){ return s.K; });
      long out = 0; for(double x : km) out += (x < -1 || x > 3); for(double x : kl) out += (x < -1 || x > 3);
      Panel(pads[k], {{km, kAfter}, {kl, kLone}}, 80, -1, 3, true, Form("%s: K_{S}", ClassShort[k]), "K_{S}", "SIABs", {1.0}, Form("median %s (>= 2), %s (lone); outside: %ld", F(Median(km)).c_str(), F(Median(kl)).c_str(), out));
      auto kq = quadV([&](const Quad& q){ return isUni(q.ev) && clsOf(q.ev) == k && q.Fitted(); }, [](const Quad& q){ return q.K; });
      long oq = 0; for(double x : kq) oq += (x < -1 || x > 3);
      Panel(pads[4 + k], {{kq, kAfter}}, 80, -1, 3, true, Form("%s: K_{Q}", ClassShort[k]), "K_{Q}", "quadrants", {1.0}, Form("%ld quadrants, median %s; outside: %ld", CountFinite(kq), F(Median(kq)).c_str(), oq));
      fprintf(num, "class %d: K_S >=2 %ld median %.3f (5-95%% %.3f..%.3f) lone %ld median %.3f (%.3f..%.3f) outside %ld | K_Q %ld median %.3f (%.3f..%.3f) outside %ld\n", k,
              CountFinite(km), Median(km), Quantile(km, 0.05), Quantile(km, 0.95), CountFinite(kl), Median(kl), Quantile(kl, 0.05), Quantile(kl, 0.95), out, CountFinite(kq), Median(kq), Quantile(kq, 0.05), Quantile(kq, 0.95), oq); }
    Footer(c, "Sources: siabs.txt cols 12 (K_S), 6 (n_primaries), 17 (n_receivers); quadrants.txt cols 5 (K_Q), 10. K_S, K_Q = the fitted factor on the library crosstalk templates (mode B).");
    book.Add(c, "K_per_class");
  }

  // ========== page 6: K against the primaries' brightness (uniform) ==========
  {
    TCanvas c("c5b", "", 2000, 1100);
    Strip(c, 0.93, {{"#bf{lone (1 primary)}", kLone}, {"#bf{>= 2 primaries}", kAfter}, {"#bf{black: median of all points per brightness bin, bars 25-75 %}", kBlack}, {"fitted only; uniform subset; 1 = library as built (dashed)", kGray + 2}}, 0.34);
    auto pads = Grid(c, 3, 2);
    const std::vector<double> edges = {240, 300, 400, 500, 700, 1000, 1500, 2000, 3000, 4100};
    // binned medians of y(x), drawn as black squares with 25-75 % bars; also written to the numbers file
    auto Binned = [&](const std::vector<double>& x, const std::vector<double>& y, const std::string& tag, bool draw = true){
      std::vector<double> bx, by, e0, e1, z; for(size_t b = 0; b + 1 < edges.size(); b++){ std::vector<double> v;
        for(size_t i = 0; i < x.size(); i++) if(x[i] >= edges[b] && x[i] < edges[b + 1]) v.push_back(y[i]);
        if(CountFinite(v) < 3) continue; const double m = Median(v); bx.push_back(sqrt(edges[b]*edges[b + 1])); by.push_back(m); e0.push_back(m - Quantile(v, 0.25)); e1.push_back(Quantile(v, 0.75) - m); z.push_back(0);
        fprintf(num, "page 6 %s %.0f-%.0f ADC: n %ld median %.3f (25-75%% %.3f..%.3f)\n", tag.c_str(), edges[b], edges[b + 1], CountFinite(v), m, Quantile(v, 0.25), Quantile(v, 0.75)); }
      if(!draw) return;
      TGraphAsymmErrors* g = new TGraphAsymmErrors(bx.size(), bx.data(), by.data(), z.data(), z.data(), e0.data(), e1.data()); g->SetBit(kCanDelete); g->SetMarkerStyle(21); g->SetMarkerSize(1.2); g->SetLineWidth(3); g->Draw("P"); };
    auto LogLabels = [](){ TH1* f = (TH1*)gPad->GetListOfPrimitives()->At(0); if(f){ f->GetXaxis()->SetMoreLogLabels(); f->GetXaxis()->SetNoExponent(); } };
    fprintf(num, "\n## page 6 (uniform): K and its fit error vs the brightest primary (raw ADC), per bin; trigger SIAB vs the other SIABs, lone vs >= 2 primaries\n");
    for(int trig = 1; trig >= 0; trig--){
      Pts pl, pm, el, em; pl.col = el.col = kLone; pm.col = em.col = kAfter; pl.size = pm.size = el.size = em.size = 0.5;
      for(auto& s : d.siab){ if(!isUni(s.ev) || !s.Fitted() || (s.trig != 0) != (bool)trig) continue; Pts& p = s.nPrim == 1 ? pl : pm; Pts& e = s.nPrim == 1 ? el : em;
        p.x.push_back(s.primADC); p.y.push_back(s.K); e.x.push_back(s.primADC); e.y.push_back(s.Kerr); }
      const char* who = trig ? "trigger SIAB" : "the other SIABs";
      Scatter(pads[trig ? 0 : 1], {pm, pl}, 240, 4100, -2, 4, Form("K_{S}, %s", who), "the SIAB's brightest primary, raw [ADC]", "K_{S}", false, true,
              Form("%zu lone + %zu with >= 2 primaries (frame edge: outside)", pl.x.size(), pm.x.size()));
      LogLabels(); HLine(240, 4100, 1.0);
      std::vector<double> ax = pl.x, ay = pl.y; ax.insert(ax.end(), pm.x.begin(), pm.x.end()); ay.insert(ay.end(), pm.y.begin(), pm.y.end()); Binned(ax, ay, Form("K_S %s all", who));
      Binned(pl.x, pl.y, Form("K_S %s lone", who), false); Binned(pm.x, pm.y, Form("K_S %s >=2", who), false);
      pads[trig ? 3 : 4]->cd(); gPad->SetLogy();
      Scatter(pads[trig ? 3 : 4], {em, el}, 240, 4100, 1e-3, 10, Form("fit error of K_{S}, %s", who), "the SIAB's brightest primary, raw [ADC]", "#sigma(K_{S})", false, true);
      LogLabels(); std::vector<double> bx = el.x, by = el.y; bx.insert(bx.end(), em.x.begin(), em.x.end()); by.insert(by.end(), em.y.begin(), em.y.end()); Binned(bx, by, Form("sigma(K_S) %s all", who)); }
    { Pts p; p.col = kAfter; p.size = 0.5; Pts e = p; for(auto& q : d.quad) if(isUni(q.ev) && q.Fitted()){ p.x.push_back(q.primADC); p.y.push_back(q.K); e.x.push_back(q.primADC); e.y.push_back(q.Kerr); }
      Scatter(pads[2], {p}, 240, 4100, -2, 4, "K_{Q}", "the quadrant's brightest primary, raw [ADC]", "K_{Q}", false, true, Form("%zu quadrants (frame edge: outside)", p.x.size()));
      LogLabels(); HLine(240, 4100, 1.0); Binned(p.x, p.y, "K_Q");
      pads[5]->cd(); gPad->SetLogy(); Scatter(pads[5], {e}, 240, 4100, 1e-3, 10, "fit error of K_{Q}", "the quadrant's brightest primary, raw [ADC]", "#sigma(K_{Q})", false, true);
      LogLabels(); Binned(e.x, e.y, "sigma(K_Q)"); }
    Footer(c, "Uniform subset, fitted only (>= 4 receivers). Sources: siabs.txt cols 9 (brightest primary raw ADC), 12 (K_S), 13 (K_S_err), 5 (trigger), 6 (n_primaries); quadrants.txt cols 5 (K_Q), 6 (K_Q_err); the quadrant's brightest = largest col 9 of its SIABs; medians in decision_numbers.txt.", false);
    book.Add(c, "K_vs_brightness");
  }

  // ========== page 7: K new vs old (scatter), coloured by class ==========
  {
    TCanvas c("c6", "", 2000, 1100);
    std::vector<std::pair<std::string, int>> leg; for(int k = 0; k < 4; k++) leg.push_back({Form("#bf{%s}", ClassName[k]), ClassCol[k]});
    Strip(c, 0.93, leg, 0.28);
    auto pads = Grid(c, 3, 2);
    fprintf(num, "\n## page 7 (all cosmic, matched, old K applied, new K fitted): n, median new/old, median |new-old|\n");
    const char* oldName[3] = {"pages_v5", "multisiab 482 ADC", "multisiab 200 ADC"};
    for(int row = 0; row < 2; row++) for(int m = 0; m < 3; m++){
      std::vector<Pts> ps(4); for(int k = 0; k < 4; k++) ps[k].col = ClassCol[k];
      std::vector<double> rat, dif;
      if(row == 0) for(auto& s : d.siab){ if(!isCos(s.ev) || !s.Fitted() || clsOf(s.ev) < 0) continue; const Ev& e = d.ev[s.ev]; const Old* p = nullptr;
          if(m == 0){ if(s.s != e.brightest/16) continue; auto it = d.v5S.find(e.label); if(it != d.v5S.end()) p = &it->second; }
          else { auto it = d.mS[m - 1].find(e.label + " " + std::to_string(s.s)); if(it != d.mS[m - 1].end() && it->second.applied) p = &it->second; }
          if(!p || !std::isfinite(p->K) || !std::isfinite(s.K)) continue; ps[clsOf(s.ev)].x.push_back(p->K); ps[clsOf(s.ev)].y.push_back(s.K); rat.push_back(Ratio(s.K, p->K)); dif.push_back(fabs(s.K - p->K)); }
      else for(auto& q : d.quad){ if(!isCos(q.ev) || !q.Fitted() || clsOf(q.ev) < 0) continue; const Ev& e = d.ev[q.ev]; const Old* p = nullptr;
          if(m == 0){ if(q.q != brightQ[q.ev]) continue; auto it = d.v5Q.find(e.label); if(it != d.v5Q.end()) p = &it->second; }
          else { auto it = d.mQ[m - 1].find(e.label + " " + std::to_string(q.q)); if(it != d.mQ[m - 1].end() && it->second.applied) p = &it->second; }
          if(!p || !std::isfinite(p->K) || !std::isfinite(q.K)) continue; ps[clsOf(q.ev)].x.push_back(p->K); ps[clsOf(q.ev)].y.push_back(q.K); rat.push_back(Ratio(q.K, p->K)); dif.push_back(fabs(q.K - p->K)); }
      const char* KK = row ? "K_{Q}" : "K_{S}";
      Scatter(pads[row*3 + m], ps, -0.5, 2.5, -0.5, 2.5, Form("%s new vs %s", KK, oldName[m]), Form("%s old (%s)  (frame edge: outside)", KK, oldName[m]), Form("%s new (PI method)", KK), true, false,
              Form("%zu %s, median new/old %s, |new - old| > 0.2: %ld", dif.size(), row ? "quadrants" : "SIABs", F(Median(rat)).c_str(), CountAbove(dif, 0.2)));
      fprintf(num, "%s vs %s: %zu, median new/old %.3f, median |new-old| %.3f, |new-old| > 0.2: %ld\n", row ? "K_Q" : "K_S", oldName[m], dif.size(), Median(rat), Median(dif), CountAbove(dif, 0.2)); }
    Footer(c, "All cosmic; grey diagonal = new equals old. Old: pages_v5 index.txt col 9 (K_S of the brightest pixel's SIAB), col 25 (quadK_diag); multisiab siabs.txt col 13 (K_S) where col 18 applied, quadrants.txt col 5 where col 10 applied; new: siabs.txt col 12, quadrants.txt col 5 (fitted, >= 4 receivers).", false);
    book.Add(c, "K_new_vs_old");
  }

  // ========== page 8: own signals A_i of the non-primary pixels (uniform) ==========
  {
    TCanvas c("c7", "", 2000, 1100);
    std::vector<std::pair<std::string, int>> leg; for(int k = 0; k < 4; k++) leg.push_back({Form("#bf{%s}", ClassName[k]), ClassCol[k]});
    Strip(c, 0.93, leg, 0.28);
    auto pads = Grid(c, 3, 2);
    fprintf(num, "\n## page 8 (uniform): non-primary pixels: n, median A/sigma, fraction |A| < 3 sigma, fraction A < -3 sigma, per class (SIAB mates | quadrant pixels)\n");
    for(int row = 0; row < 2; row++){
      const int role = row + 1; std::vector<Curve> cs; std::vector<Curve> csr;
      TH2F* h2 = new TH2F(Id("a2").c_str(), "", 60, 0, 600, 70, -200, 500); h2->SetDirectory(0); h2->SetBit(kCanDelete);
      for(int k = 0; k < 4; k++){ Curve cv; cv.col = ClassCol[k]; Curve cr; cr.col = ClassCol[k]; long nIn = 0, nNeg = 0;
        for(auto& p : d.pix){ if(p.role != role || !isUni(p.ev) || clsOf(p.ev) != k) continue; if(!std::isfinite(p.A) || !(p.noise > 0)) continue;
          cv.v.push_back(p.A/p.noise); cr.v.push_back(p.raw > 0 ? p.A/p.raw : NAN); nIn += fabs(p.A/p.noise) < 3; nNeg += p.A/p.noise < -3;
          h2->Fill(std::max(0.1, std::min(599.9, p.raw)), std::max(-199.9, std::min(499.9, p.A))); }
        fprintf(num, "%s class %d: %zu median A/sigma %.2f |A|<3sigma %.3f A<-3sigma %.3f\n", row ? "quadrant" : "SIAB mate", k, cv.v.size(), Median(cv.v), cv.v.empty() ? NAN : (double)nIn/cv.v.size(), cv.v.empty() ? NAN : (double)nNeg/cv.v.size());
        cs.push_back(cv); csr.push_back(cr); }
      const char* who = row ? "quadrant pixels (SIABs without primaries)" : "SIAB mates (non-primaries in SIABs with primaries)";
      Panel(pads[row*3 + 0], cs, 75, -10, 20, true, Form("%s", who), "A_{i} / own noise #sigma_{i}", "pixels", {-3, 0, 3});
      Panel(pads[row*3 + 1], csr, 60, -1, 2, true, Form("%s: own share of the raw peak", row ? "quadrant pixels" : "SIAB mates"), "A_{i} / raw amplitude (0 = all crosstalk, 1 = all own light)", "pixels", {0, 1});
      pads[row*3 + 2]->cd(); gPad->SetLogz(); gPad->SetRightMargin(0.12); Frame(0, 600, -200, 500, "raw amplitude (230-250) [ADC]", "A_{i} [ADC]"); h2->Draw("COLZ SAME");
      { TLine* l = new TLine(0, 0, 500, 500); l->SetLineColor(kGray + 2); l->SetLineWidth(2); l->SetLineStyle(2); l->SetBit(kCanDelete); l->Draw(); HLine(0, 600, 0); }
      Title(Form("%s, all classes: A_{i} vs raw (dashed: A = raw, A = 0)", row ? "quadrant pixels" : "SIAB mates")); }
    Footer(c, "Uniform subset. A_i = the pixel's own pulse amplitude in the joint fit. Sources: event_*/pixels.txt cols 4 (role SIAB / quadrant), 10 (noise_ADC = pedestal rms), 11 (raw_amplitude_ADC, includes crosstalk), 12 (A_ADC, free in sign); crosstalk-only pixels sit at A ~ 0 (within ~3 sigma).");
    book.Add(c, "own_signals_A");
  }

  // ========== page 9: delays and grid-end hits (uniform) ==========
  {
    TCanvas c("c8", "", 2000, 1100);
    std::vector<std::pair<std::string, int>> leg; for(int k = 0; k < 4; k++) leg.push_back({Form("#bf{%s}", ClassName[k]), ClassCol[k]});
    Strip(c, 0.93, leg, 0.28);
    auto pads = Grid(c, 2, 2);
    std::vector<Curve> cS, cQ; for(int k = 0; k < 4; k++){
      Curve a; a.col = ClassCol[k]; a.v = siabV([&](const Siab& s){ return isUni(s.ev) && clsOf(s.ev) == k && s.Fitted(); }, [](const Siab& s){ return 10*s.dS; }); cS.push_back(a);
      Curve b; b.col = ClassCol[k]; b.v = quadV([&](const Quad& q){ return isUni(q.ev) && clsOf(q.ev) == k && q.Fitted(); }, [](const Quad& q){ return 10*q.dQ; }); cQ.push_back(b); }
    long eS = 0, nS = 0, eQ = 0, nQ = 0; for(auto& s : d.siab) if(isUni(s.ev) && s.Fitted()){ nS++; eS += s.edge != 0; } for(auto& q : d.quad) if(isUni(q.ev) && q.Fitted()){ nQ++; eQ += q.edge != 0; }
    Panel(pads[0], cS, 23, -11.5, 11.5, true, Form("delta_{S}: at the grid end %ld of %ld SIABs", eS, nS), "delta_{S} [ns]", "SIABs", {-10, 10});
    Panel(pads[1], cQ, 33, -21.5, 11.5, true, Form("delta_{Q}: at the grid end %ld of %ld quadrants", eQ, nQ), "delta_{Q} [ns]", "quadrants", {-20, 10});
    // grid-end fraction vs the SIAB's brightest primary (raw ADC) and vs the quadrant's number of primaries
    { pads[2]->cd(); gPad->SetLogx(); const std::vector<double> edges = {240, 300, 400, 500, 700, 1000, 1500, 2000, 3000, 4100};
      std::vector<double> x, y, ex0, ex1, ey; for(size_t b = 0; b + 1 < edges.size(); b++){ long n = 0, e = 0;
        for(auto& s : d.siab) if(isUni(s.ev) && s.Fitted() && s.primADC >= edges[b] && s.primADC < edges[b + 1]){ n++; e += s.edge != 0; }
        if(!n) continue; const double xm = sqrt(edges[b]*edges[b + 1]); x.push_back(xm); y.push_back((double)e/n); ex0.push_back(xm - edges[b]); ex1.push_back(edges[b + 1] - xm); ey.push_back(sqrt(std::max(1L, e))/n);
        fprintf(num, "page 9 dS edge vs brightest primary %.0f-%.0f ADC: %ld of %ld\n", edges[b], edges[b + 1], e, n); }
      TH1F* fr = Frame(240, 4100, 0, 1, "the SIAB's brightest primary, raw [ADC]", "fraction of SIABs with delta_{S} at the grid end"); fr->GetXaxis()->SetMoreLogLabels(); fr->GetXaxis()->SetNoExponent();
      TGraphAsymmErrors* g = new TGraphAsymmErrors(x.size(), x.data(), y.data(), ex0.data(), ex1.data(), ey.data(), ey.data()); g->SetBit(kCanDelete); g->SetMarkerStyle(20); g->SetLineWidth(2); g->Draw("P");
      Title("delta_{S} grid-end hits vs primary brightness (all classes)"); }
    { pads[3]->cd(); const std::vector<int> lo = {1, 2, 3, 5, 9, 17, 33}, hi = {1, 2, 4, 8, 16, 32, 999};
      std::vector<double> x, y, ex, ey; for(size_t b = 0; b < lo.size(); b++){ long n = 0, e = 0;
        for(auto& q : d.quad) if(isUni(q.ev) && q.Fitted() && q.nPrim >= lo[b] && q.nPrim <= hi[b]){ n++; e += q.edge != 0; }
        if(!n) continue; x.push_back(b + 1); y.push_back((double)e/n); ex.push_back(0.4); ey.push_back(sqrt(std::max(1L, e))/n);
        fprintf(num, "page 9 dQ edge vs quadrant primaries %d-%d: %ld of %ld\n", lo[b], hi[b], e, n); }
      TH1F* f = new TH1F(Id("fq").c_str(), "", lo.size(), 0.5, lo.size() + 0.5); f->SetDirectory(0); f->SetBit(kCanDelete); f->SetMinimum(0); f->SetMaximum(1); f->SetStats(0);
      for(size_t b = 0; b < lo.size(); b++) f->GetXaxis()->SetBinLabel(b + 1, hi[b] == lo[b] ? Form("%d", lo[b]) : hi[b] == 999 ? Form("%d+", lo[b]) : Form("%d-%d", lo[b], hi[b]));
      f->GetXaxis()->SetTitle("primaries in the quadrant"); f->GetYaxis()->SetTitle("fraction of quadrants with delta_{Q} at the grid end");
      f->GetXaxis()->SetTitleSize(0.05); f->GetYaxis()->SetTitleSize(0.045); f->GetXaxis()->SetLabelSize(0.06); f->GetYaxis()->SetLabelSize(0.045); f->Draw("AXIS");
      TGraphAsymmErrors* g = new TGraphAsymmErrors(x.size(), x.data(), y.data(), ex.data(), ex.data(), ey.data(), ey.data()); g->SetBit(kCanDelete); g->SetMarkerStyle(20); g->SetLineWidth(2); g->Draw("P");
      Title("delta_{Q} grid-end hits vs primaries in the quadrant"); }
    Footer(c, "Uniform subset, fitted only (>= 4 receivers); dashed = grid ends (delta_S -10..+10 ns, delta_Q -20..+10 ns). Sources: siabs.txt cols 14 (delta_S, samples x 10 ns), 15 (at grid end), 9 (brightest primary raw ADC); quadrants.txt cols 7, 8, 4; error bars sqrt(hits)/n.");
    book.Add(c, "delays");
  }

  // ========== page 10: by night (all cosmic) ==========
  {
    TCanvas c("c9", "", 2000, 1100);
    Strip(c, 0.93, {{"#bf{per night: median, bars = 25-75 %}", kBlack}, {"all 3816 cosmic events (pages_cosmic = every stored event up to ~20250418, then every 4th)", kGray + 2}}, 0.36);
    auto pads = Grid(c, 3, 2);
    std::map<std::string, std::vector<int>> evOf; for(size_t i = 0; i < d.ev.size(); i++) if(isCos(i)) evOf[d.ev[i].night].push_back(i);
    auto tOf = [](const std::string& n){ TDatime t(atoi(n.substr(0, 4).c_str()), atoi(n.substr(4, 2).c_str()), atoi(n.substr(6, 2).c_str()), 12, 0, 0); return (double)t.Convert(); };
    struct Series { std::string title, yt; double y0, y1, ref; std::function<std::vector<double>(const std::string&)> vals; bool frac; };
    std::vector<Series> ser = {
      {"K_{S} of the trigger SIAB (fitted)", "K_{S}", -0.5, 2.5, 1, [&](const std::string& n){ std::vector<double> v; for(auto& s : d.siab) if(isCos(s.ev) && d.ev[s.ev].night == n && s.trig && s.Fitted()) v.push_back(s.K); return v; }, false},
      {"K_{Q} (fitted)", "K_{Q}", -0.5, 2.5, 1, [&](const std::string& n){ std::vector<double> v; for(auto& q : d.quad) if(isCos(q.ev) && d.ev[q.ev].night == n && q.Fitted()) v.push_back(q.K); return v; }, false},
      {"SIABs: rms after / own noise", "rms after / own noise", 0, 4, 1, [&](const std::string& n){ std::vector<double> v; for(auto& s : d.siab) if(isCos(s.ev) && d.ev[s.ev].night == n) v.push_back(Ratio(s.rA, s.rN)); return v; }, false},
      {"quadrants: rms after / own noise", "rms after / own noise", 0, 4, 1, [&](const std::string& n){ std::vector<double> v; for(auto& q : d.quad) if(isCos(q.ev) && d.ev[q.ev].night == n) v.push_back(Ratio(q.rA, q.rN)); return v; }, false},
      {"events with >= 1 fit not converged", "fraction of the night's events", 0, 1, -1, [&](const std::string& n){ std::vector<double> v; for(int i : evOf[n]) v.push_back(d.ev[i].notConv > 0); return v; }, true},
      {"trigger fallback 2 (cell SIAB < 240 ADC)", "fraction of the night's events", 0, 1, -1, [&](const std::string& n){ std::vector<double> v; for(int i : evOf[n]) v.push_back(d.ev[i].fallback == 2); return v; }, true} };
    const double t0 = tOf("20241001"), t1 = tOf("20251201");
    fprintf(num, "\n## page 10 (all cosmic): nights %zu\n", evOf.size());
    for(size_t k = 0; k < ser.size(); k++){ pads[k]->cd(); TH1F* f = Frame(t0, t1, ser[k].y0, ser[k].y1, "night", ser[k].yt.c_str());
      f->GetXaxis()->SetTimeDisplay(1); f->GetXaxis()->SetTimeFormat("%y-%m%F1970-01-01 00:00:00"); f->GetXaxis()->SetNdivisions(510);
      std::vector<double> x, y, e0, e1, z;
      for(auto& kv : evOf){ auto v = ser[k].vals(kv.first); if(CountFinite(v) == 0) continue; x.push_back(tOf(kv.first)); z.push_back(0);
        if(ser[k].frac){ double s = 0; for(double a : v) s += a; y.push_back(s/v.size()); e0.push_back(0); e1.push_back(0); }
        else { const double m = Median(v); y.push_back(m); e0.push_back(m - Quantile(v, 0.25)); e1.push_back(Quantile(v, 0.75) - m); } }
      for(auto& a : y) a = std::max(ser[k].y0, std::min(ser[k].y1, a));
      if(ser[k].ref >= 0) HLine(t0, t1, ser[k].ref);
      TGraphAsymmErrors* g = new TGraphAsymmErrors(x.size(), x.data(), y.data(), z.data(), z.data(), e0.data(), e1.data()); g->SetBit(kCanDelete); g->SetMarkerStyle(20); g->SetMarkerSize(0.8); g->SetLineColor(kGray + 2); g->Draw("P");
      Title(ser[k].title); }
    Footer(c, "Sources: siabs.txt cols 5 (trigger), 12, 17, 31/32; quadrants.txt cols 5, 10, 21/22; applied_summary.txt cols 15 (n_not_converged), 8 (trig_fallback). One point per night with events (x = night, yy-mm).");
    book.Add(c, "by_night");
  }

  // ========== page 11: provisional K_Q cleanings - fixed 1 (0-3 receivers) vs fitted (DECISIONS 92 reminder) ==========
  {
    TCanvas c("c10", "", 2000, 1100);
    const int colFirst = kGray + 2, colFit = kGreen + 2, colFix = kRed + 1;
    Strip(c, 0.93, {{"#bf{1st SIAB of its quadrant (raw traces)}", colFirst}, {"#bf{later SIAB, cleaned at a fitted provisional K_{Q}}", colFit}, {"#bf{later SIAB, cleaned at K_{Q} fixed 1 (0-3 receivers)}", colFix}, {"all cosmic", kGray + 2}}, 0.32);
    auto pads = Grid(c, 3, 2);
    auto grp = [&](int g){ return [&, g](const Siab& s){ return isCos(s.ev) && s.clean == g; }; };
    std::vector<double> rF = siabV(grp(-1), [](const Siab& s){ return Ratio(s.rA, s.rN); }), rC = siabV(grp(0), [](const Siab& s){ return Ratio(s.rA, s.rN); }), rX = siabV(grp(1), [](const Siab& s){ return Ratio(s.rA, s.rN); });
    Panel(pads[0], {{rF, colFirst}, {rC, colFit}, {rX, colFix}}, 60, 0, 6, true, "SIAB rms after / own noise", "SIAB rms after / own noise", "SIABs", {1.0}, Form("medians %s / %s / %s; > 2: %ld / %ld / %ld", F(Median(rF)).c_str(), F(Median(rC)).c_str(), F(Median(rX)).c_str(), CountAbove(rF, 2), CountAbove(rC, 2), CountAbove(rX, 2)));
    auto kF = siabV([&](const Siab& s){ return grp(-1)(s) && s.Fitted(); }, [](const Siab& s){ return s.K; }), kC = siabV([&](const Siab& s){ return grp(0)(s) && s.Fitted(); }, [](const Siab& s){ return s.K; }),
         kX = siabV([&](const Siab& s){ return grp(1)(s) && s.Fitted(); }, [](const Siab& s){ return s.K; });
    Panel(pads[1], {{kF, colFirst}, {kC, colFit}, {kX, colFix}}, 80, -3, 5, true, "K_{S}", "K_{S}", "SIABs", {1.0}, Form("medians %s / %s / %s", F(Median(kF)).c_str(), F(Median(kC)).c_str(), F(Median(kX)).c_str()));
    // later SIABs: their brightest primary raw ADC (how much of their own light they have)
    auto aF = siabV(grp(-1), [](const Siab& s){ return s.primADC; }), aC = siabV(grp(0), [](const Siab& s){ return s.primADC; }), aX = siabV(grp(1), [](const Siab& s){ return s.primADC; });
    Panel(pads[2], {{aF, colFirst}, {aC, colFit}, {aX, colFix}}, 39, 200, 4100, true, "the SIAB's brightest primary (raw)", "brightest primary, raw [ADC]", "SIABs", {240});
    // quadrants with >= 1 fixed-1 cleaning vs with cleanings all fitted: final K_Q, rms after / noise
    auto qX = quadV([&](const Quad& q){ return isCos(q.ev) && q.nFixedClean > 0 && q.Fitted(); }, [](const Quad& q){ return q.K; });
    auto qC = quadV([&](const Quad& q){ return isCos(q.ev) && q.nCleanings > 0 && q.nFixedClean == 0 && q.Fitted(); }, [](const Quad& q){ return q.K; });
    Panel(pads[3], {{qC, colFit}, {qX, colFix}}, 60, -1, 3, true, "final K_{Q} of the quadrant", "final K_{Q}", "quadrants", {1.0}, Form("with a fixed-1 cleaning %zu (median %s), without %zu (median %s)", qX.size(), F(Median(qX)).c_str(), qC.size(), F(Median(qC)).c_str()));
    auto qrX = quadV([&](const Quad& q){ return isCos(q.ev) && q.nFixedClean > 0; }, [](const Quad& q){ return Ratio(q.rA, q.rN); });     // mostly nan: every SIAB of such a quadrant has primaries
    auto qrC = quadV([&](const Quad& q){ return isCos(q.ev) && q.nCleanings > 0 && q.nFixedClean == 0; }, [](const Quad& q){ return Ratio(q.rA, q.rN); });
    // a cleaned SIAB's rms after / noise against its quadrant's FINAL K_Q: cleaning at 1 over-cleans by ~1/K_Q when the final K_Q is well below 1
    { std::map<std::pair<int,int>, double> kqOf; for(auto& q : d.quad) if(q.Fitted()) kqOf[{q.ev, q.q}] = q.K;
      Pts pX; pX.col = colFix; Pts pC; pC.col = colFit;
      for(auto& s : d.siab){ if(!isCos(s.ev) || s.clean < 0) continue; auto it = kqOf.find({s.ev, s.q}); if(it == kqOf.end()) continue; Pts& p = s.clean ? pX : pC; p.x.push_back(it->second); p.y.push_back(Ratio(s.rA, s.rN)); }
      Scatter(pads[4], {pC, pX}, -0.5, 2, 0, 8, "later SIABs: rms after / noise vs the quadrant's final K_{Q}", "final K_{Q} of the quadrant", "SIAB rms after / own noise", false); HLine(-0.5, 2, 1.0); VLine(1.0, 0, 8); }
    // rms after / noise vs brightest primary for the fixed-1 group
    { Pts pX; pX.col = colFix; Pts pC; pC.col = colFit; for(auto& s : d.siab){ if(!isCos(s.ev) || s.clean < 0) continue; Pts& p = s.clean ? pX : pC; p.x.push_back(s.primADC); p.y.push_back(Ratio(s.rA, s.rN)); }
      Scatter(pads[5], {pC, pX}, 200, 4100, 0, 8, "later SIABs: rms after / noise vs brightest primary", "brightest primary, raw [ADC]", "SIAB rms after / own noise", false, true); HLine(200, 4100, 1.0); }
    fprintf(num, "\n## page 11 (all cosmic): SIABs first/fitted-clean/fixed1-clean: n %ld/%ld/%ld; rms after/noise median %.3f/%.3f/%.3f, > 2: %ld/%ld/%ld; K_S median %.3f/%.3f/%.3f, |K_S| > 3: %ld/%ld/%ld\n",
            CountFinite(aF), CountFinite(aC), CountFinite(aX), Median(rF), Median(rC), Median(rX), CountAbove(rF, 2), CountAbove(rC, 2), CountAbove(rX, 2), Median(kF), Median(kC), Median(kX),
            (long)std::count_if(kF.begin(), kF.end(), [](double k){ return fabs(k) > 3; }), (long)std::count_if(kC.begin(), kC.end(), [](double k){ return fabs(k) > 3; }), (long)std::count_if(kX.begin(), kX.end(), [](double k){ return fabs(k) > 3; }));
    fprintf(num, "quadrants with a fixed-1 cleaning %zu (final K_Q fitted %ld, median %.3f; quadrant rms defined in %ld, median after/noise %.3f), with fitted cleanings only %zu (K_Q %ld, %.3f; rms %ld, %.3f)\n",
            qrX.size(), CountFinite(qX), Median(qX), CountFinite(qrX), Median(qrX), qrC.size(), CountFinite(qC), Median(qC), CountFinite(qrC), Median(qrC));
    // the worst fixed-1 SIABs by rms after / noise, for the user to look at
    std::vector<std::pair<double, int>> worst; for(size_t i = 0; i < d.siab.size(); i++){ const Siab& s = d.siab[i]; if(isCos(s.ev) && s.clean == 1 && std::isfinite(Ratio(s.rA, s.rN))) worst.push_back({-Ratio(s.rA, s.rN), (int)i}); }
    std::sort(worst.begin(), worst.end()); fprintf(num, "worst 10 fixed-1-cleaned SIABs (label S rms/noise K_S brightest_ADC):");
    for(size_t j = 0; j < std::min<size_t>(10, worst.size()); j++){ const Siab& s = d.siab[worst[j].second]; fprintf(num, " %s S%d %.2f %.2f %.0f;", d.ev[s.ev].label.c_str(), s.s, -worst[j].first, s.K, s.primADC); }
    fprintf(num, "\n");
    Footer(c, "Sources: event_*/rounds.txt 'Q<q> provisional K_Q ... (<n> receivers) [K fixed 1: < 4 receivers] -> cleans S<s>' (CrosstalkRemoval.h:519); siabs.txt cols 9, 12, 31/32; quadrants.txt 5, 21/22. DECISIONS 88 (3), 92.");
    book.Add(c, "provisional_KQ1");
  }

  // ========== page 12: HLED (flashes) ==========
  {
    TCanvas c("c11", "", 2000, 1100);
    Strip(c, 0.93, {{"#bf{before}", kBefore}, {"#bf{after}", kAfter}, {"grey: own noise", kGray + 2}, {"#bf{HLED flashes, 97 events (28 nights 20241012..20250128); every pixel is a primary in most}", kBlack}}, 0.34);
    auto pads = Grid(c, 3, 2);
    auto sH = [&](const Siab& s){ return isHled(s.ev); }; auto qH = [&](const Quad& q){ return isHled(q.ev); };
    auto b = siabV(sH, [](const Siab& s){ return s.rB; }), a = siabV(sH, [](const Siab& s){ return s.rA; }), n = siabV(sH, [](const Siab& s){ return s.rN; });
    Panel(pads[0], {{n, kGray, 1, true}, {b, kBefore}, {a, kAfter}}, 60, 0, 600, true, Form("SIABs with primaries %ld (with non-primaries)", CountFinite(a)), "rms of the SIAB's non-primary pixels [ADC]");
    auto qb = quadV(qH, [](const Quad& q){ return q.rB; }), qa = quadV(qH, [](const Quad& q){ return q.rA; }), qn = quadV(qH, [](const Quad& q){ return q.rN; });
    Panel(pads[1], {{qn, kGray, 1, true}, {qb, kBefore}, {qa, kAfter}}, 60, 0, 600, true, Form("quadrants %ld (with SIABs without primaries)", CountFinite(qa)), "rms of the SIABs without primaries [ADC]");
    auto rs = siabV(sH, [](const Siab& s){ return Ratio(s.rA, s.rN); }), rq = quadV(qH, [](const Quad& q){ return Ratio(q.rA, q.rN); });
    Panel(pads[2], {{rs, kAfter}, {rq, kLone}}, 60, 0, 10, true, "rms after / own noise", "rms after / own noise", "entries", {1.0}, Form("SIABs (magenta) median %s, quadrants (blue) %s", F(Median(rs)).c_str(), F(Median(rq)).c_str()));
    auto ks = siabV([&](const Siab& s){ return sH(s) && s.Fitted(); }, [](const Siab& s){ return s.K; }); auto kq = quadV([&](const Quad& q){ return qH(q) && q.Fitted(); }, [](const Quad& q){ return q.K; });
    long runS = std::count_if(ks.begin(), ks.end(), [](double k){ return !(fabs(k) <= 10); }), runQ = std::count_if(kq.begin(), kq.end(), [](double k){ return !(fabs(k) <= 10); });
    long ncS = 0, ncQ = 0; for(auto& s : d.siab) if(sH(s)) ncS += !s.conv; for(auto& q : d.quad) if(qH(q)) ncQ += !q.conv;
    Panel(pads[3], {{ks, kAfter}}, 70, -2, 5, true, "K_{S}", "K_{S}", "SIABs", {1.0}, Form("%zu SIABs, median %s, |K| > 10: %ld, not converged %ld", ks.size(), F(Median(ks)).c_str(), runS, ncS));
    Panel(pads[4], {{kq, kAfter}}, 70, -2, 5, true, "K_{Q}", "K_{Q}", "quadrants", {1.0}, Form("%zu quadrants, median %s, |K| > 10: %ld, not converged %ld", kq.size(), F(Median(kq)).c_str(), runQ, ncQ));
    { std::vector<double> np; for(auto& e : d.ev) if(e.sample == kHLED) np.push_back(e.nPrim);
      Panel(pads[5], {{np, kBlack}}, 52, 0, 260, false, Form("primaries per flash: median %s", F(Median(np), 0).c_str()), "primaries in the event", "events"); }
    fprintf(num, "\n## page 12 HLED: SIABs %ld (rms after/noise median %.3f), quadrants %ld (%.3f); K_S fitted %zu median %.3f |K|>10 %ld not converged %ld; K_Q %zu median %.3f |K|>10 %ld not converged %ld\n",
            CountFinite(a), Median(rs), CountFinite(qa), Median(rq), ks.size(), Median(ks), runS, ncS, kq.size(), Median(kq), runQ, ncQ);
    Footer(c, "Sources: pages_hled/siabs.txt cols 12, 17, 22, 30/31/32; quadrants.txt 5, 10, 15, 20/21/22; applied_summary.txt col 13. SIABs whose 16 pixels are all primaries have no non-primary rms (nan, not drawn).");
    book.Add(c, "HLED", true);
  }

  fclose(num);
  printf("MakeAllSignalPlots: %d pages -> %s, numbers -> %s/decision_numbers.txt\n", book.n, book.pdf.c_str(), OUT.c_str());
}
