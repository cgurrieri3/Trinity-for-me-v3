// PlotRounds.C  (2026-11-09)
// 2026-11-09 step 3: all displayed/written values in ADC (were PE = ADC/24.1); cuts unchanged in PE
// (copy of pages/not_converged/PlotRounds.C). Reads verbose logs in ADC (unit token ADC after the source value on the "====" line) or old PE logs
// (token PE: amplitudes, raw, after, rms x 24.1); the crosstalk-only count keeps its PE test (after < 20 PE).
// The mode-B loop of applytemplatesNsource.C, round by round, for the events where it did not converge.
// Input:  logs/verbose.log  = applytemplatesNsource.C run with VERBOSE = 1 on these events (make_notconverged.sh step 2)
//         events_labels.txt = "M page label" per event (page = row in ../primaryM/index.txt = page of the primaryM_*.pdf files)
// Output: figures/<tag>rounds_<label>.pdf   K, |K - kappa| and the source amplitudes after every fit
//         (tag = "" for the events that did not converge, "good_" for the converged examples; TeX macros get the prefix mp)
//         figures/tab_events.tex, figures/tab_events2.tex, figures/tab_src_<label>.tex, figures/numbers.tex
// Fit numbering: the loop prints "round r" with the cross-term scale x_r used in fit r and the K_r measured after it
// (applytemplatesNsource.C:176-180). When it stops after 20 rounds it has already refitted once more with x = K_20, and
// that fit (number 21 here) is the one the correction uses ("NOT converged after 20 rounds: fit x ..., K ...").
#include <cstdio>
#include <cmath>
#include <string>
#include <vector>
#include <sstream>
#include <fstream>
#include <map>
#include "TCanvas.h"
#include "TPad.h"
#include "TGraph.h"
#include "TH1F.h"
#include "TLine.h"
#include "TLatex.h"
#include "TStyle.h"
#include "TSystem.h"
#include "TAxis.h"

namespace pr {
  struct Src { int pix = -1; bool sat = false; bool primary = false; double raw = NAN, after = NAN, afterPE = NAN, Afinal = NAN, Asingle = NAN, t = NAN;
               std::vector<double> A; };                                  // A[f-1] = amplitude after fit f (ADC), unsaturated only
  struct Ev { int M = 0, page = 0; std::string label; double fac = 1.0; std::vector<Src> s; std::vector<double> x, K; // x[f-1], K[f-1]
              double K1 = NAN, Klate = NAN, siabB = NAN, siabA = NAN, siabN = NAN, quadB = NAN, quadA = NAN, quadN = NAN, chiJ = NAN, chiS = NAN;
              int nK = 0, rounds = 0; bool conv = false; std::string flags; };

  std::vector<std::string> Words(const std::string& l){ std::istringstream is(l); std::vector<std::string> w; std::string t; while(is >> t) w.push_back(t); return w; }
  double D(std::string s){ while(!s.empty() && (s.back() == ',' || s.back() == ';' || s.back() == ')')) s.pop_back(); if(!s.empty() && s[0] == '(') s.erase(0, 1); return atof(s.c_str()); }
  int Pix(std::string s){ if(!s.empty() && s[0] == 'P') s.erase(0, 1); if(!s.empty() && s.back() == ':') s.pop_back(); return atoi(s.c_str()); }
  std::string Tex(std::string s){ std::string o; for(char c : s){ if(c == '_') o += "\\_"; else o += c; } return o; }

  // a strip pad with coloured legend words, kept off the data
  void Strip(TCanvas& c, double y0, double y1, const std::vector<std::pair<std::string, int>>& items, double size){
    c.cd(); TPad* p = new TPad(Form("strip%.3f", y0), "", 0, y0, 1, y1); p->SetBit(kCanDelete); p->Draw(); p->cd();
    // advance per character ~ 0.5 x the text height, in units of the pad width
    const double perChar = 0.5*size*(y1 - y0)*c.GetWh()/c.GetWw();
    double x = 0.02; for(auto& it : items){ TLatex* t = new TLatex(x, 0.3, it.first.c_str()); t->SetNDC(); t->SetTextSize(size); t->SetTextColor(it.second);
      t->SetTextFont(42); t->SetBit(kCanDelete); t->Draw(); x += 0.03 + perChar*it.first.size(); } }
  TH1F* Frame(const char* n, double x0, double x1, double y0, double y1, const char* xt, const char* yt, double ls){
    TH1F* f = new TH1F(n, "", 10, x0, x1); f->SetDirectory(0); f->SetBit(kCanDelete); f->SetMinimum(y0); f->SetMaximum(y1); f->SetStats(0);
    f->GetXaxis()->SetTitle(xt); f->GetYaxis()->SetTitle(yt); f->GetXaxis()->SetTitleSize(ls*1.1); f->GetYaxis()->SetTitleSize(ls*1.1);
    f->GetXaxis()->SetLabelSize(ls); f->GetYaxis()->SetLabelSize(ls); f->GetYaxis()->SetTitleOffset(0.55); f->GetXaxis()->SetTitleOffset(1.0);
    f->GetYaxis()->SetNdivisions(505);
    // short loops (converged examples): one tick per fit number, no half-fit ticks
    const int nfits = (int)std::lround(x1 - 0.5); if(nfits <= 10){ f->GetXaxis()->SetNdivisions(nfits + 1, kFALSE); f->GetXaxis()->SetLimits(0, nfits + 1); }
    f->Draw("AXIS"); return f; }
}

void PlotRounds(const char* logFile = "logs/verbose.log", const char* labelFile = "events_labels.txt", const char* tag = "", const char* mp = "")
{
  using namespace pr;
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gSystem->mkdir("figures", kTRUE);
  // ---- events wanted, in the order of the labels file ----
  std::vector<Ev> ev; std::map<std::string, size_t> at;
  { std::ifstream in(labelFile); std::string l; while(std::getline(in, l)){ std::vector<std::string> w = Words(l); if(w.size() < 3 || w[0][0] == '#') continue;
      Ev e; e.M = atoi(w[0].c_str()); e.page = atoi(w[1].c_str()); e.label = w[2]; at[e.label] = ev.size(); ev.push_back(e); } }
  // ---- parse the verbose log ----
  { std::ifstream in(logFile); std::string l; Ev* e = nullptr;
    while(std::getline(in, l)){ std::vector<std::string> w = Words(l); if(w.empty()) continue;
      if(w[0] == "===="){ std::string lab = w[1]; if(!lab.empty() && lab.back() == ':') lab.pop_back(); e = at.count(lab) ? &ev[at[lab]] : nullptr; if(!e) continue;
        e->s.clear(); for(size_t i = 5; i + 2 < w.size() + 1; ){ if(w[i][0] != 'P') { i++; continue; } if(i + 2 < w.size() && (w[i+2] == "PE" || w[i+2] == "ADC")) e->fac = w[i+2] == "PE" ? 24.1 : 1.0;   // unit token after the source value
          Src s; s.pix = Pix(w[i]); s.raw = e->fac*D(w[i+1]);
          s.sat = (i + 3 < w.size() && w[i+3] == "SAT"); s.primary = e->s.empty(); e->s.push_back(s); i += s.sat ? 4 : 3; } continue; }
      if(!e) continue;
      if(w[0] == "round"){ // round r: cross terms x X -> P a A v ... -> K k
        e->x.push_back(D(w[5])); size_t k = 7; size_t m = 0;
        while(k + 2 < w.size() && w[k] != "->"){ const bool tHalf = w[k+1] == "t_half"; if(m < e->s.size() && !tHalf) e->s[m].A.push_back(e->fac*D(w[k+2])); m++; k += 3; }
        e->K.push_back(D(w.back())); continue; }
      if(w[0] == "NOT" || w[0] == "converged"){ // final fit: "fit x X, K Y (K = 1 fit gave Z; K_late L; n non-source SIAB pixels)"
        // converged: the loop stopped after round r without refitting, so this line repeats round r (nothing new to add);
        // NOT converged: it is the extra fit (number 21) made at the end of round 20
        e->conv = w[0] == "converged"; e->rounds = atoi(w[e->conv ? 2 : 3].c_str());
        for(size_t k = 0; k + 1 < w.size(); k++){ if(w[k] == "fit" && w[k+1] == "x" && !e->conv){ e->x.push_back(D(w[k+2])); e->K.push_back(D(w[k+4])); }
          if(w[k] == "gave") e->K1 = D(w[k+1]); if(w[k] == "K_late") e->Klate = D(w[k+1]); if(w[k] == "non-source" && k > 0) e->nK = atoi(w[k-1].c_str()); }
        continue; }
      if(w[0] == "primary" || w[0] == "secondary"){ const int p = Pix(w[1]); for(Src& s : e->s) if(s.pix == p){
          for(size_t k = 0; k + 1 < w.size(); k++){ if(w[k] == "raw") s.raw = e->fac*D(w[k+1]); if(w[k] == "crosstalk"){ const double v = D(w[k+1]); s.after = e->fac*v; s.afterPE = e->fac > 1.0 ? v : v/24.1; }
            if(w[k] == "A" && !s.sat){ s.Afinal = e->fac*D(w[k+1]); if(!e->conv) s.A.push_back(s.Afinal); } if(w[k] == "(single") s.Asingle = e->fac*D(w[k+1]);
            if((w[k] == "t0" || w[k] == "t_half")) s.t = D(w[k+1]); } }
        continue; }
      if(w[0] == "rms"){ // rms -50..+700 ns: n non-source SIAB pixels B -> A ADC (noise N); 48 quadrant B -> A ADC (noise N); joint chi2/ndf J (single S), flags F
        std::vector<double> num; for(size_t k = 0; k < w.size(); k++){ if(w[k] == "->"){ num.push_back(e->fac*D(w[k-1])); num.push_back(e->fac*D(w[k+1])); } if(w[k] == "(noise") num.push_back(e->fac*D(w[k+1])); }
        if(num.size() >= 6){ e->siabB = num[0]; e->siabA = num[1]; e->siabN = num[2]; e->quadB = num[3]; e->quadA = num[4]; e->quadN = num[5]; }
        for(size_t k = 0; k + 1 < w.size(); k++){ if(w[k] == "chi2/ndf") e->chiJ = D(w[k+1]); if(w[k] == "(single") e->chiS = D(w[k+1]); if(w[k] == "flags") e->flags = w[k+1]; }
        continue; } } }

  // ---- checks ----
  for(const Ev& e : ev){ const size_t nf = e.K.size();
    const size_t want = e.conv ? e.rounds : 21;   // converged: one fit per round; not converged: 20 rounds + the final fit
    if(nf != want || e.x.size() != want) printf("WARNING %s: %zu K values, %zu x values (expected %zu)\n", e.label.c_str(), nf, e.x.size(), want);
    // the log prints K and kappa with 4 decimals, so their difference carries up to 1e-4 of rounding
    if(e.conv && nf && fabs(e.K[nf-1] - e.x[nf-1]) >= 1e-3 + 1e-4) printf("WARNING %s: converged but last |K - x| = %.5f\n", e.label.c_str(), fabs(e.K[nf-1] - e.x[nf-1]));
    for(size_t f = 1; f < nf; f++) if(fabs(e.x[f] - e.K[f-1]) > 1.5e-4) printf("WARNING %s: x of fit %zu = %.4f but K of fit %zu = %.4f\n", e.label.c_str(), f+1, e.x[f], f, e.K[f-1]);
    for(const Src& s : e.s) if(!s.sat && s.A.size() != nf) printf("WARNING %s P%d: %zu amplitudes for %zu fits\n", e.label.c_str(), s.pix, s.A.size(), nf);
    printf("%s M %d page %d: %zu sources, %zu fits, final x %.4f K %.4f, K(1) %.4f\n", e.label.c_str(), e.M, e.page, e.s.size(), nf, nf ? e.x.back() : NAN, nf ? e.K.back() : NAN, e.K1); }

  // ---- behaviour of the loop: two-value cycle or still moving ----
  auto Behaviour = [](const Ev& e, std::string& txt, std::string& shortTxt){ const size_t n = e.K.size();
    if(e.conv && n){ txt = Form("converged after %d rounds: $K = %.4f$, last $|K - \\kappa| = %.4f$", e.rounds, e.K[n-1], fabs(e.K[n-1] - e.x[n-1]));
      shortTxt = Form("converged, %d rounds", e.rounds); return; }
    if(n < 5){ txt = shortTxt = "?"; return; }
    const double a = e.K[n-1], b = e.K[n-2], c = e.K[n-3], d = e.K[n-4];
    if(fabs(a - c) < 2e-4 && fabs(b - d) < 2e-4 && fabs(a - b) > 1e-3){
      txt = Form("cycles between two values: $K = %.4f$ and $%.4f$ in alternate fits", std::min(a, b), std::max(a, b)); shortTxt = Form("2-cycle %.4f / %.4f", std::min(a, b), std::max(a, b)); }
    else { txt = Form("still moving in one direction: $K$ changed by %+.4f, %+.4f, %+.4f between the last four fits; last $|K - \\kappa| = %.4f$", c - d, b - c, a - b, fabs(a - e.x[n-1]));
      shortTxt = Form("drifting, last step %+.4f", a - b); } };

  // ---- one figure per event ----
  const int col[6] = {kBlack, kBlue+1, kGreen+2, kMagenta+1, kOrange+7, kCyan+2};
  for(const Ev& e : ev){ const int nf = e.K.size(); if(!nf) continue;
    TCanvas c(Form("c_%s", e.label.c_str()), "", 900, 1100);
    const double yS = 0.93;
    // legend strips (off the data): title, the K panels, the sources
    Strip(c, 0.965, 1.0, {{Form("%s   (M = %d sources, page %d of primary%d_*.pdf)", e.label.c_str(), e.M, e.page, e.M), kBlack}}, 0.6);
    Strip(c, yS, 0.965, {{"black dots: K measured after fit f", kBlack}, {"red open squares: #kappa_{f} used in fit f", kRed+1}}, 0.55);
    // pad 1: K and kappa
    c.cd(); TPad* p1 = new TPad("p1", "", 0, 0.64, 1, yS); p1->SetBit(kCanDelete); p1->SetBottomMargin(0.12); p1->SetTopMargin(0.03); p1->SetLeftMargin(0.1); p1->SetRightMargin(0.03); p1->Draw(); p1->cd();
    double lo = 1e9, hi = -1e9; for(int f = 0; f < nf; f++){ lo = std::min({lo, e.K[f], e.x[f]}); hi = std::max({hi, e.K[f], e.x[f]}); }
    const double pad = 0.1*(hi - lo) + 0.01; Frame(Form("fK%s", e.label.c_str()), 0.5, nf + 0.5, lo - pad, hi + pad, "fit number f", "K,  #kappa", 0.06);
    TGraph* gx = new TGraph(); TGraph* gk = new TGraph(); gx->SetBit(kCanDelete); gk->SetBit(kCanDelete);
    for(int f = 0; f < nf; f++){ gx->SetPoint(f, f + 1, e.x[f]); gk->SetPoint(f, f + 1, e.K[f]); }
    gx->SetMarkerStyle(25); gx->SetMarkerSize(1.3); gx->SetMarkerColor(kRed+1); gx->SetLineColor(kRed+1); gx->SetLineStyle(2); gx->Draw("PL SAME");
    gk->SetMarkerStyle(20); gk->SetMarkerSize(1.0); gk->SetLineColor(kBlack); gk->Draw("PL SAME");
    // pad 2: |K - kappa| with the tolerance
    c.cd(); TPad* p2 = new TPad("p2", "", 0, 0.37, 1, 0.64); p2->SetBit(kCanDelete); p2->SetLogy(); p2->SetBottomMargin(0.14); p2->SetTopMargin(0.03); p2->SetLeftMargin(0.1); p2->SetRightMargin(0.03); p2->Draw(); p2->cd();
    double dlo = 1e-3, dhi = 1e-3; for(int f = 0; f < nf; f++){ const double d = fabs(e.K[f] - e.x[f]); if(d > 0){ dlo = std::min(dlo, d); dhi = std::max(dhi, d); } }
    Frame(Form("fD%s", e.label.c_str()), 0.5, nf + 0.5, dlo/3, dhi*3, "fit number f", "|K - #kappa|", 0.065);
    TGraph* gd = new TGraph(); gd->SetBit(kCanDelete); for(int f = 0; f < nf; f++) gd->SetPoint(f, f + 1, std::max(fabs(e.K[f] - e.x[f]), dlo/3*1.01));
    gd->SetMarkerStyle(20); gd->SetMarkerSize(1.0); gd->Draw("PL SAME");
    TLine* tl = new TLine(nf <= 10 ? 0 : 0.5, 1e-3, nf <= 10 ? nf + 1 : nf + 0.5, 1e-3); tl->SetBit(kCanDelete); tl->SetLineStyle(2); tl->SetLineColor(kGray+2); tl->SetLineWidth(2); tl->Draw();
    // strip for the sources
    Strip(c, 0.325, 0.37, {{"grey dashed line: tolerance 0.001 (the loop stops when |K - #kappa| < 0.001)", kGray+2}}, 0.5);
    std::vector<std::pair<std::string, int>> srcs2 = {{"A after fit f:", kBlack}};
    int ci = 0; for(const Src& s : e.s){ const int cc = col[ci++ % 6]; srcs2.push_back({Form("P%d%s%s", s.pix, s.primary ? " primary" : "", s.sat ? " sat. (not drawn)" : ""), cc}); }
    Strip(c, 0.285, 0.325, srcs2, 0.5);
    // pad 3: source amplitudes
    c.cd(); TPad* p3 = new TPad("p3", "", 0, 0, 1, 0.285); p3->SetBit(kCanDelete); p3->SetBottomMargin(0.16); p3->SetTopMargin(0.03); p3->SetLeftMargin(0.1); p3->SetRightMargin(0.03); p3->Draw(); p3->cd();
    double alo = 1e9, ahi = -1e9; for(const Src& s : e.s) for(double a : s.A){ alo = std::min(alo, a); ahi = std::max(ahi, a); }
    if(alo > ahi){ alo = 0; ahi = 24.1; } const double ap = 0.08*(ahi - alo) + 0.5*24.1;
    Frame(Form("fA%s", e.label.c_str()), 0.5, nf + 0.5, std::min(alo - ap, 0.0), ahi + ap, "fit number f", "A (ADC)", 0.065);
    TLine* z = new TLine(nf <= 10 ? 0 : 0.5, 0, nf <= 10 ? nf + 1 : nf + 0.5, 0); z->SetBit(kCanDelete); z->SetLineColor(kGray); z->Draw();
    ci = 0; for(const Src& s : e.s){ const int cc = col[ci++ % 6]; if(s.sat || s.A.empty()) continue; TGraph* g = new TGraph(); g->SetBit(kCanDelete);
      for(size_t f = 0; f < s.A.size(); f++) g->SetPoint(f, f + 1, s.A[f]); g->SetMarkerStyle(20); g->SetMarkerSize(0.8); g->SetMarkerColor(cc); g->SetLineColor(cc); g->Draw("PL SAME"); }
    c.SaveAs(Form("figures/%srounds_%s.pdf", tag, e.label.c_str())); }

  // ---- tables ----
  bool allConv = !ev.empty(); for(const Ev& e : ev) allConv = allConv && e.conv;
  FILE* t = fopen(Form("figures/%stab_events.tex", tag), "w"); FILE* t2 = fopen(Form("figures/%stab_events2.tex", tag), "w"); FILE* nu = fopen(Form("figures/%snumbers.tex", tag), "w");
  fprintf(t, "%% Written by PlotRounds.C -- do not edit. From %s and %s.\n\\begin{tabular}{r l r r l r r r r}\n\\toprule\n", logFile, labelFile);
  if(allConv) fprintf(t, "\\# & event & $M$ & page & sources: pixel (raw ADC) & $K$ ($\\kappa = 1$) & $\\kappa$ last fit & $K$ last fit & $|K - \\kappa|$ last fit \\\\\n\\midrule\n");
  else fprintf(t, "\\# & event & $M$ & page & sources: pixel (raw ADC) & $K$ ($\\kappa = 1$) & $\\kappa_{21}$ & $K_{21}$ & $|K_{21} - \\kappa_{21}|$ \\\\\n\\midrule\n");
  fprintf(t2, "%% Written by PlotRounds.C -- do not edit. From %s.\n", logFile); fprintf(t2, "\\begin{tabular}{r l r r r r r l}\n\\toprule\n"
              "\\# & loop & crosstalk-only & SIAB rms (ADC) & quadrant rms (ADC) & $\\chi^2/\\nu$ joint & single & flags \\\\\n"
              " & & secondaries & before $\\to$ after & before $\\to$ after & & & \\\\\n\\midrule\n");
  const char* w[7] = {"One", "Two", "Three", "Four", "Five", "Six", "Seven"};
  int i = 0; int nCycle = 0, nDrift = 0;
  for(const Ev& e : ev){ i++; std::string b, bs; Behaviour(e, b, bs); if(bs.rfind("2-cycle", 0) == 0) nCycle++; else nDrift++;
    std::string src; for(const Src& s : e.s){ if(!src.empty()) src += ", "; src += Form("%d (%.0f%s)", s.pix, s.raw, s.sat ? ", sat." : ""); }
    int nXO = 0; for(const Src& s : e.s) if(!s.primary && s.afterPE < 20.0) nXO++;   // the PE cut of the run (20 PE = 482 ADC)
    const int nf = e.K.size();
    fprintf(t, "%d & \\texttt{%s} & %d & %d & %s & %.4f & %.4f & %.4f & %.4f \\\\\n", i, Tex(e.label).c_str(), e.M, e.page, src.c_str(), e.K1, e.x[nf-1], e.K[nf-1], fabs(e.K[nf-1] - e.x[nf-1]));
    fprintf(t2, "%d & %s & %d of %zu & %.0f $\\to$ %.0f & %.0f $\\to$ %.0f & %.2f & %.2f & \\texttt{%s} \\\\\n", i, bs.c_str(), nXO, e.s.size() - 1, e.siabB, e.siabA, e.quadB, e.quadA, e.chiJ, e.chiS, Tex(e.flags).c_str());
    // per-event source table: amplitude in the last two fits = the two values of a cycle
    FILE* ts = fopen(Form("figures/%stab_src_%s.tex", tag, e.label.c_str()), "w");
    fprintf(ts, "%% Written by PlotRounds.C -- do not edit. From %s.\n\\begin{tabular}{l r l r r r r r r}\n\\toprule\n", logFile);
    if(e.conv) fprintf(ts, "role & pixel & saturated & raw ADC & ADC after the others' crosstalk & $A$ fit %d & $A$ fit %d (last) & change & $A$ single fit \\\\\n\\midrule\n", (int)e.K.size() - 1, (int)e.K.size());
    else fprintf(ts, "role & pixel & saturated & raw ADC & ADC after the others' crosstalk & $A$ fit 20 & $A$ fit 21 & swing & $A$ single fit \\\\\n\\midrule\n");
    for(const Src& s : e.s){ const size_t n = s.A.size();
      if(s.sat) fprintf(ts, "%s & %d & yes & %.0f & %.0f & \\multicolumn{3}{c}{$t_{1/2}$ fitted, %+.2f ns} & -- \\\\\n", s.primary ? "primary" : "secondary", s.pix, s.raw, s.after, s.t);
      else fprintf(ts, "%s & %d & no & %.0f & %.0f & %.0f & %.0f & %.0f & %.0f \\\\\n", s.primary ? "primary" : "secondary", s.pix, s.raw, s.after, n >= 2 ? s.A[n-2] : NAN, n ? s.A[n-1] : NAN, n >= 2 ? fabs(s.A[n-1] - s.A[n-2]) : NAN, s.Asingle); }
    fprintf(ts, "\\bottomrule\n\\end{tabular}\n"); fclose(ts);
    const std::string W = w[i-1];
    fprintf(nu, "\\def\\%sBeh%s{%s}\n\\def\\%sKone%s{%.4f}\n\\def\\%sKlate%s{%.4f}\n\\def\\%sNK%s{%d}\n", mp, W.c_str(), b.c_str(), mp, W.c_str(), e.K1, mp, W.c_str(), e.Klate, mp, W.c_str(), e.nK); }
  fprintf(t, "\\bottomrule\n\\end{tabular}\n"); fclose(t); fprintf(t2, "\\bottomrule\n\\end{tabular}\n"); fclose(t2);
  int nConv = 0; for(const Ev& e : ev) nConv += e.conv;
  fprintf(nu, "\\def\\%sNEv{%zu}\n\\def\\%sNCycle{%d}\n\\def\\%sNDrift{%d}\n\\def\\%sNConv{%d}\n", mp, ev.size(), mp, nCycle - 0, mp, nDrift - nConv, mp, nConv); fclose(nu);
  printf("events %zu: %d converged, %d two-value cycles, %d drifting\n", ev.size(), nConv, nCycle, nDrift - nConv);
}
