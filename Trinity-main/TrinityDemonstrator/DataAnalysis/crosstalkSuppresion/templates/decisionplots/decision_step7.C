// =====================================================================================
//  decision_step7.C  (crosstalkremoval Phase 4, Step 1 decision pages, new 2026-11-04)
//
//  Pages for the step-7 extra-pulse threshold (your request "can I have a plot showing this"). Step 7 (buildtemplates.C
//  header, step 7; buildtemplates_sat.C steps 2-3): after subtracting the prediction, a BUILD event is rejected when a channel
//  (the source + its 63 quadrant receivers) has >= 3 consecutive samples beyond max(REJSIGMA x its pedestal rms, REJMINPE)
//  in u = -300..+1000 ns outside -50..+150 ns; templates rebuilt until the rejected set stops changing. Now 6 sigma, 10 PE.
//  Inputs (P157 with your production settings: pedestal 0-99, 10% held-out, no hand vetoes; decisionplots/run_decision_builds.sh):
//    response157_ped0/ and response157_ped0_norej/ (unsaturated, step 7 on / off), response157sat_ped0/ and _norej/ (saturated)
//  Pages (decisionplots/step7/):
//    step7_hist.png       each build event's largest 3-sample leftover [PE]; rejected events red; lines at 8 PE, 10 PE,
//                         the 99th percentile and 6 x the median pedestal rms
//    step7_where.png      the rejected events: which channel and when (from events.txt "why")
//    step7_examples.png   3 rejected events per chain: the failing channel's data, prediction and leftover (raw re-read)
//    step7_templates.png  P156 / P201 templates built with step 7 (black) and without it (red)
//    summary.txt
//  Usage (rootandexact.sif, from templates/): root -l -b -q 'decisionplots/decision_step7.C+'
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "../../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include "decision_common.h"
#include <TCanvas.h>
#include <TPad.h>
#include <TH1F.h>
#include <TGraph.h>
#include <TBox.h>
#include <TLegend.h>
#include <TStyle.h>
#include <TSystem.h>
#include <algorithm>
#include <set>
#include <cstdio>

using namespace dc;
namespace {
  const char* kOut = "decisionplots/step7";
  const int   kSource = 157, kPedFirst = 0, kPedLast = 99;
  struct Ev { std::string img, night, file; long ev = 0; bool build = false; double A = 0, t0 = 0, res = 0; int run = 0, rej = 0; std::string why; int ch = -1; double tw = 0, adc = 0; };
  // unsaturated events.txt: image night file event sample A_ADC A_PE t0_ns peak_sample chi2ndf res rej why
  // saturated   events.txt: image night file event sample floor_run first_floor t_half A_clip early_PE early_pix res rej why ...
  std::vector<Ev> ReadEvents(const char* fn, bool sat){
    std::vector<Ev> v; std::ifstream in(fn); std::string l;
    while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream is(l); Ev e; std::string sample;
      if(!sat){ double ape, chi; int pk; is >> e.img >> e.night >> e.file >> e.ev >> sample >> e.A >> ape >> e.t0 >> pk >> chi >> e.res >> e.rej >> e.why; }
      else { int ff; double ac, ep; int epx; is >> e.img >> e.night >> e.file >> e.ev >> sample >> e.run >> ff >> e.t0 >> ac >> ep >> epx >> e.res >> e.rej >> e.why; e.A = ac;
             std::string w, last; while(is >> w) last = w; if(last == "flat_state") continue; }   // FLATSKIP: flagged, left out
      e.build = sample == "build";
      if(e.why != "-" && e.why.size() > 1){ int c; double t, a; if(sscanf(e.why.c_str(), "P%d_at_%lfns_%lfADC", &c, &t, &a) == 3){ e.ch = c; e.tw = t; e.adc = a; } }
      v.push_back(e); }
    return v; }
  // median pedestal noise of the 63 receivers (ADC) from proportionality.txt: the column named noise_ADC in its header
  double MedianNoise(const char* fn){
    std::ifstream in(fn); std::string l; int col = -1; std::vector<double> v; std::string lastHeader;
    while(std::getline(in, l)){
      if(l[0] == '#'){ lastHeader = l; continue; }
      if(col < 0){ std::istringstream h(lastHeader.substr(2)); std::string w; int k = 0; while(h >> w){ if(w == "noise_ADC") col = k; k++; } }
      std::istringstream is(l); std::string w; int k = 0, cls = -1; double val = -1; std::vector<std::string> tok; while(is >> w) tok.push_back(w);
      if(col < 0 || (int)tok.size() <= col) continue;
      const bool resp = std::find(tok.begin(), tok.end(), "mate") != tok.end() || std::find(tok.begin(), tok.end(), "quadrant") != tok.end();
      if(resp) v.push_back(atof(tok[col].c_str())); (void)k; (void)cls; (void)val; }
    if(v.empty()) return 0; std::sort(v.begin(), v.end()); return v[v.size()/2]; }
  std::vector<double> ReadPrimary(const char* fn){ std::vector<double> T; std::ifstream in(fn); std::string l;
    while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream is(l); double u, t; if(is >> u >> t) T.push_back(t); } return T; }
}

void decision_step7()
{
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gSystem->mkdir(kOut, kTRUE);
  const char* RU = "decisionplots/response157_ped0"; const char* RUn = "decisionplots/response157_ped0_norej";
  const char* RS = "decisionplots/response157sat_ped0"; const char* RSn = "decisionplots/response157sat_ped0_norej";
  std::vector<Ev> EU = ReadEvents(Form("%s/events.txt", RU), false), ES = ReadEvents(Form("%s/events.txt", RS), true);
  const double nzU = MedianNoise(Form("%s/proportionality.txt", RU)), nzS = MedianNoise(Form("%s/proportionality.txt", RS));
  FILE* sum = fopen(Form("%s/summary.txt", kOut), "w");
  fprintf(sum, "# Step-7 decision numbers (decision_step7.C, %s); P157, pedestal 0-99, 10%% held-out, no hand vetoes\n", TDatime().AsSQLString());
  fprintf(sum, "# median pedestal rms of the 63 receivers: unsaturated %.1f ADC = %.2f PE (6 sigma = %.1f PE); saturated %.1f ADC = %.2f PE (6 sigma = %.1f PE)\n",
          nzU, nzU/kADCperPE, 6*nzU/kADCperPE, nzS, nzS/kADCperPE, 6*nzS/kADCperPE);

  // ---- page 1: histograms ----
  { TCanvas c("c1", "", 1800, 750); c.Divide(2, 1);
    for(int k = 0; k < 2; k++){
      const std::vector<Ev>& E = k == 0 ? EU : ES; const double six = 6*(k == 0 ? nzU : nzS)/kADCperPE;
      c.cd(k + 1); gPad->SetMargin(0.10, 0.03, 0.11, 0.12); gPad->SetLogy();
      TH1F* ha = new TH1F(Form("ha%d", k), "", 80, 0, 20); TH1F* hr = new TH1F(Form("hr%d", k), "", 80, 0, 20); ha->SetBit(kCanDelete); hr->SetBit(kCanDelete);
      std::vector<double> r; int nb = 0;
      for(auto& e : E) if(e.build){ nb++; ha->Fill(e.res); r.push_back(e.res); if(e.rej > 0) hr->Fill(e.res); }
      std::sort(r.begin(), r.end()); const double p99 = r.empty() ? 0 : r[std::min(r.size()-1, r.size()*99/100)], p90 = r.empty() ? 0 : r[r.size()*90/100], med = r.empty() ? 0 : r[r.size()/2];
      auto above = [&](double x){ int n = 0; for(double v : r) if(v > x) n++; return n; };
      ha->SetLineColor(kBlack); ha->SetLineWidth(2); hr->SetFillColor(kRed+1); hr->SetLineColor(kRed+1);
      ha->SetMinimum(0.5); ha->SetMaximum(ha->GetMaximum()*5);
      ha->GetXaxis()->SetTitle("largest 3-sample leftover after subtracting the prediction [PE]"); ha->GetYaxis()->SetTitle("build events per 0.25 PE");
      ha->GetXaxis()->SetTitleSize(0.045); ha->GetYaxis()->SetTitleSize(0.045); ha->Draw("HIST"); hr->Draw("HIST SAME");
      const double ym = ha->GetMaximum();
      VLine(8, 0.5, ym, kOrange+7, 2, 3); VLine(10, 0.5, ym, kRed+1, 1, 3); VLine(p99, 0.5, ym, kBlue+1, 2, 3); VLine(six, 0.5, ym, kGreen+2, 3, 3);
      int nRej = 0; for(auto& e : E) if(e.build && e.rej > 0) nRej++;
      Text(0.11, 0.94, Form("%s P157: %d build events, %d rejected now (red: max(6 sigma, 10 PE))", k == 0 ? "UNSATURATED" : "SATURATED", nb, nRej), 0.04);
      Text(0.11, 0.89, Form("leftover median %.1f PE, 90%% %.1f, 99%% %.1f, max %.1f", med, p90, p99, r.empty() ? 0 : r.back()), 0.036);
      Text(0.50, 0.80, Form("orange 8 PE: %d events above", above(8)), 0.034, kOrange+7);
      Text(0.50, 0.75, Form("red 10 PE (now): %d above", above(10)), 0.034, kRed+1);
      Text(0.50, 0.70, Form("blue 99th percentile %.1f PE: %d above", p99, above(p99)), 0.034, kBlue+1);
      Text(0.50, 0.65, Form("green 6 sigma = %.1f PE (median noise)", six), 0.034, kGreen+2);
      fprintf(sum, "%s: %d build events, %d rejected; leftover median %.1f, 90%% %.1f, 99%% %.1f, max %.1f PE; above 8 PE %d, above 10 PE %d, above 12 PE %d\n",
              k == 0 ? "unsaturated" : "saturated", nb, nRej, med, p90, p99, r.empty() ? 0 : r.back(), above(8), above(10), above(12));
    }
    c.SaveAs(Form("%s/step7_hist.png", kOut)); }

  // ---- page 2: where the rejected events fail ----
  { TCanvas c("c2", "", 1800, 750); c.Divide(2, 1);
    fprintf(sum, "\n# rejected events: chain image night channel class time_ns ADC PE\n");
    for(int k = 0; k < 2; k++){
      const std::vector<Ev>& E = k == 0 ? EU : ES;
      c.cd(k + 1); gPad->SetMargin(0.10, 0.03, 0.11, 0.12);
      TH1F* fr = new TH1F(Form("w%d", k), "", 10, -350, 1050); fr->SetBit(kCanDelete); fr->SetMinimum(-5); fr->SetMaximum(260);
      fr->GetXaxis()->SetTitle(k == 0 ? "u = time after the primary's fitted peak t0 [ns]" : "u = time after t_{half} [ns]"); fr->GetYaxis()->SetTitle("channel (pixel number)");
      fr->GetXaxis()->SetTitleSize(0.045); fr->GetYaxis()->SetTitleSize(0.045); fr->Draw("AXIS");
      TBox* skip = new TBox(-50, -5, 150, 260); skip->SetFillColorAlpha(kGray, 0.35); skip->SetBit(kCanDelete); skip->Draw();
      std::map<int, int> perCls; std::vector<double> xs[3], ys[3];
      for(auto& e : E) if(e.build && e.rej > 0 && e.ch >= 0){ const int cl = Cls(kSource, e.ch); perCls[cl]++; const int g = cl == 0 ? 0 : cl == 1 ? 1 : 2; xs[g].push_back(e.tw); ys[g].push_back(e.ch);
        fprintf(sum, "%s %s %s P%d %s %+.0f %.0f %.1f\n", k == 0 ? "unsat" : "sat", e.img.c_str(), e.night.c_str(), e.ch, cl == 0 ? "source" : cl == 1 ? "mate" : cl == 2 ? "quadrant" : "other", e.tw, e.adc, e.adc/kADCperPE); }
      const Color_t col[3] = {kBlack, kRed+1, kBlue+1}; const char* nm[3] = {"source P157", "SIAB mates", "quadrant pixels"};
      TLegend* L = new TLegend(0.62, 0.70, 0.97, 0.86); L->SetBorderSize(0); L->SetFillStyle(0); L->SetBit(kCanDelete);
      for(int g = 0; g < 3; g++){ if(xs[g].empty()) continue; TGraph* gr = new TGraph(xs[g].size(), xs[g].data(), ys[g].data()); gr->SetMarkerStyle(20); gr->SetMarkerSize(1.4); gr->SetMarkerColor(col[g]); gr->SetBit(kCanDelete); gr->Draw("P");
        L->AddEntry(gr, Form("%s: %zu", nm[g], xs[g].size()), "p"); }
      L->Draw();
      Text(0.11, 0.94, Form("%s: where each rejected build event failed (its largest leftover)", k == 0 ? "UNSATURATED" : "SATURATED"), 0.04);
      Text(0.11, 0.89, "grey band -50..+150 ns: not checked (where the models are least exact)", 0.034, kGray+2);
    }
    c.SaveAs(Form("%s/step7_where.png", kOut)); }

  // ---- page 3: three rejected events per chain, raw re-read ----
  { std::vector<double> Tjj = ReadPrimary(Form("%s/primary_template.txt", RU));
    auto Tlow = ReadTemplates(Form("%s/templates_mates_low_linear.txt", RU)), Chigh = ReadTemplates(Form("%s/templates_mates_high_constant.txt", RU));
    auto Tq = ReadTemplates(Form("%s/templates_quadrant_linear.txt", RU)), Tall = ReadTemplates(Form("%s/templates_all_linear.txt", RU));
    std::map<int, std::map<int, std::vector<double>>> Csat; for(int r = 1; r <= 4; r++) Csat[r] = ReadTemplates(Form("%s/templates_run%d_all_constant.txt", RS, r));
    TCanvas c("c3", "", 1800, 1100); c.Divide(3, 2); RawReader rr;
    for(int k = 0; k < 2; k++){
      const std::vector<Ev>& E = k == 0 ? EU : ES;
      std::vector<const Ev*> pick; std::set<int> chans;                         // 3 rejected events with different failing channels
      for(auto& e : E) if(e.build && e.rej > 0 && e.ch >= 0 && !chans.count(e.ch) && pick.size() < 3){ pick.push_back(&e); chans.insert(e.ch); }
      for(size_t i = 0; i < 3; i++){
        c.cd(k*3 + i + 1); gPad->SetMargin(0.12, 0.03, 0.11, 0.14);
        if(i >= pick.size()){ Text(0.2, 0.5, "no further rejected event", 0.05); continue; }
        const Ev& e = *pick[i]; RawEvent R = rr.get(e.file, e.night, e.ev);
        if(!R.ok){ Text(0.15, 0.5, Form("image %s: raw file not readable", e.img.c_str()), 0.045); continue; }
        const int ch = e.ch, cl = Cls(kSource, ch); const std::vector<Int_t>& tr = R.tr[ch]; const double ped = Mean(tr, kPedFirst, kPedLast);
        std::vector<double> u, y, p, d;
        for(int n = 0; n < kSamples; n++){ const double uu = 10.0*n - e.t0; if(uu < -350 || uu > 1050) continue;
          double pr = 0;
          if(k == 0){ if(cl == 0) pr = e.A*Interp(Tjj, uu); else if(cl == 1) pr = e.A < 1500 ? e.A*Interp(Tlow[ch], uu) : Interp(Chigh[ch], uu);
                      else if(cl == 2) pr = e.A*Interp(Tq[ch], uu); else pr = e.A*Interp(Tall[ch], uu); }
          else pr = Csat[e.run].count(ch) ? Interp(Csat[e.run][ch], uu) : 0;
          u.push_back(uu); y.push_back(ped - tr[n]); p.push_back(pr); d.push_back(ped - tr[n] - pr); }
        double lo = 0, hi = 0; for(size_t j = 0; j < u.size(); j++){ if(cl == 0 && u[j] > -60 && u[j] < 200) continue; lo = std::min({lo, y[j], d[j], p[j]}); hi = std::max({hi, y[j], d[j], p[j]}); }
        TH1F* fr = new TH1F(Form("ex%d%zu", k, i), "", 10, -350, 1050); fr->SetBit(kCanDelete); fr->SetMinimum(lo - 0.1*(hi-lo)); fr->SetMaximum(hi + 0.25*(hi-lo));
        fr->GetXaxis()->SetTitle(k == 0 ? "u = t - t0 [ns]" : "u = t - t_{half} [ns]"); fr->GetYaxis()->SetTitle(Form("P%d: pedestal - raw [ADC]", ch));
        fr->GetXaxis()->SetTitleSize(0.045); fr->GetYaxis()->SetTitleSize(0.045); fr->Draw("AXIS");
        TBox* skip = new TBox(-50, fr->GetMinimum(), 150, fr->GetMaximum()); skip->SetFillColorAlpha(kGray, 0.3); skip->SetBit(kCanDelete); skip->Draw();
        HLine(-350, 1050, 0); HLine(-350, 1050, 10*kADCperPE, kRed+1, 3); HLine(-350, 1050, -10*kADCperPE, kRed+1, 3);
        auto gl = [&](std::vector<double>& yy, Color_t col, int w){ TGraph* g = new TGraph(u.size(), u.data(), yy.data()); g->SetLineColor(col); g->SetLineWidth(w); g->SetBit(kCanDelete); g->Draw("L"); return g; };
        TGraph* g1 = gl(y, kBlack, 2); TGraph* g2 = gl(p, kRed+1, 2); TGraph* g3 = gl(d, kMagenta+1, 2);
        TLegend* L = new TLegend(0.60, 0.70, 0.97, 0.85); L->SetBorderSize(0); L->SetFillStyle(0); L->SetTextSize(0.035); L->SetBit(kCanDelete);
        L->AddEntry(g1, "data", "l"); L->AddEntry(g2, "prediction", "l"); L->AddEntry(g3, "leftover", "l"); L->Draw();
        Text(0.12, 0.95, Form("%s image %s (%s): %s %.0f ADC", k == 0 ? "UNSAT" : "SAT", e.img.c_str(), e.night.c_str(), k == 0 ? "A" : Form("floor run %d, A_{clip}", e.run), e.A), 0.04);
        Text(0.12, 0.90, Form("failed at P%d (%s), %+.0f ns: %.0f ADC = %.1f PE; red dotted = 10 PE", ch, cl == 0 ? "source" : cl == 1 ? "mate" : cl == 2 ? "quadrant" : "other", e.tw, e.adc, e.adc/kADCperPE), 0.036);
      }
    }
    c.SaveAs(Form("%s/step7_examples.png", kOut)); }

  // ---- page 4: templates with and without step 7 ----
  { auto Lw = ReadTemplates(Form("%s/templates_mates_low_linear.txt", RU)), Ln = ReadTemplates(Form("%s/templates_mates_low_linear.txt", RUn));
    auto Hw = ReadTemplates(Form("%s/templates_mates_high_constant.txt", RU)), Hn = ReadTemplates(Form("%s/templates_mates_high_constant.txt", RUn));
    auto Qw = ReadTemplates(Form("%s/templates_quadrant_linear.txt", RU)), Qn = ReadTemplates(Form("%s/templates_quadrant_linear.txt", RUn));
    auto S1w = ReadTemplates(Form("%s/templates_run1_all_constant.txt", RS)), S1n = ReadTemplates(Form("%s/templates_run1_all_constant.txt", RSn));
    auto S2w = ReadTemplates(Form("%s/templates_run2_all_constant.txt", RS)), S2n = ReadTemplates(Form("%s/templates_run2_all_constant.txt", RSn));
    struct P { std::vector<double>* w; std::vector<double>* n; double scale; const char* unit; const char* title; };
    std::vector<P> panels = {{&Lw[156], &Ln[156], 1500, "ADC at A = 1500 ADC", "UNSAT case 1 (A < 1500), P156"},
                             {&Hw[156], &Hn[156], 1, "ADC", "UNSAT case 2 (A >= 1500), P156"},
                             {&Qw[201], &Qn[201], 2500, "ADC at A = 2500 ADC", "UNSAT case 3, P201"},
                             {&S2w[156], &S2n[156], 1, "ADC", "SAT floor run 2, P156"},
                             {&S2w[201], &S2n[201], 1, "ADC", "SAT floor run 2, P201"},
                             {&S1w[156], &S1n[156], 1, "ADC", "SAT floor run 1, P156"}};
    TCanvas c("c4", "", 1800, 1100); c.Divide(3, 2);
    fprintf(sum, "\n# templates with step 7 vs without (no rejection): largest |difference| in -50..+700 ns, PE\n");
    for(size_t i = 0; i < panels.size(); i++){
      const P& q = panels[i]; c.cd(i + 1); gPad->SetMargin(0.12, 0.03, 0.11, 0.10);
      std::vector<double> x, yw, yn; double lo = 0, hi = 0, dmax = 0;
      for(int b = 0; b < NB; b++){ const double uu = Centre(b); if(uu < -150 || uu > 800) continue; x.push_back(uu); yw.push_back((*q.w)[b]*q.scale); yn.push_back((*q.n)[b]*q.scale);
        lo = std::min({lo, yw.back(), yn.back()}); hi = std::max({hi, yw.back(), yn.back()}); if(uu >= -50 && uu <= 700) dmax = std::max(dmax, fabs(yw.back() - yn.back())); }
      TH1F* fr = new TH1F(Form("t%zu", i), "", 10, -150, 800); fr->SetBit(kCanDelete); fr->SetMinimum(lo - 0.1*(hi-lo)); fr->SetMaximum(hi + 0.2*(hi-lo));
      fr->GetXaxis()->SetTitle("u [ns]"); fr->GetYaxis()->SetTitle(q.unit); fr->GetXaxis()->SetTitleSize(0.045); fr->GetYaxis()->SetTitleSize(0.045); fr->Draw("AXIS"); HLine(-150, 800, 0);
      TGraph* gw = new TGraph(x.size(), x.data(), yw.data()); gw->SetLineWidth(3); gw->SetBit(kCanDelete); gw->Draw("L");
      TGraph* gn = new TGraph(x.size(), x.data(), yn.data()); gn->SetLineWidth(2); gn->SetLineColor(kRed+1); gn->SetLineStyle(2); gn->SetBit(kCanDelete); gn->Draw("L");
      Text(0.12, 0.94, q.title, 0.045); Text(0.40, 0.84, Form("black: with step 7; red dashed: without"), 0.036);
      Text(0.40, 0.79, Form("largest difference %.1f ADC = %.2f PE", dmax, dmax/kADCperPE), 0.036);
      fprintf(sum, "%s: %.2f PE\n", q.title, dmax/kADCperPE);
    }
    c.SaveAs(Form("%s/step7_templates.png", kOut)); }
  fclose(sum);
  printf("wrote %s/: step7_hist, step7_where, step7_examples, step7_templates (.png), summary.txt\n", kOut);
}
