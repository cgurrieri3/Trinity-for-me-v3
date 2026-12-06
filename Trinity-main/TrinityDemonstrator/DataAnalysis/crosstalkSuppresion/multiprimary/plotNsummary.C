// =====================================================================================
//  plotNsummary.C  (crosstalkremoval/multiprimary, new 2026-11-06) - step N4 decision plots
//  2026-11-09 step 3: all displayed/written values in ADC (were PE = ADC/24.1); cuts unchanged in PE
//  Input applied_summary.txt in ADC (columns *_ADC) or old PE (unit-less / *_PE names; shown x 24.1); 'units:' line printed. Output folder = optional 2nd argument (default = dir).
//
//  Reads <dir>/applied_summary.txt (applytemplatesNsource.C on every stored event, run_applyall.sh) and draws one page
//  (<dir>/decision_plots.png) + <dir>/decision_summary.txt (medians per N). Colour = whether the PRIMARY is saturated
//  (blue circle = unsaturated, orange square = saturated; dataviz reference palette slots 1-2). Per event:
//   (a) K of the SIAB pixels without a source vs N      (b) K vs the sources' summed RAW signal
//   (c) SIAB pixels without a source: rms after vs before (d) quadrant pixels (eq. 6, K = 1): rms after vs before
//   (e) quadrant K (DIAGNOSTIC, not applied) vs summed raw signal
//   (f) secondaries that are crosstalk-only (< 20 PE = 482 ADC after the other sources' crosstalk), fraction per N
// =====================================================================================
#include <TCanvas.h>
#include <TPad.h>
#include <TGraph.h>
#include <TH1F.h>
#include <TLine.h>
#include <TLatex.h>
#include <TMarker.h>
#include <TStyle.h>
#include <TColor.h>
#include <TRandom3.h>
#include <TSystem.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ps {
  void Text(double x, double y, const char* s, double sz, int c = kBlack, int al = 11){ TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(sz); t->SetTextFont(42); t->SetTextColor(c); t->SetTextAlign(al); t->SetBit(kCanDelete); t->Draw(); }
  double Median(std::vector<double> v){ v.erase(std::remove_if(v.begin(), v.end(), [](double x){ return !std::isfinite(x); }), v.end()); if(v.empty()) return NAN; std::sort(v.begin(), v.end()); return v[v.size()/2]; }
}

void plotNsummary(const char* dir = "applied_all", const char* outdir = "")
{
  using namespace ps;
  const TString od = (outdir && outdir[0]) ? TString(outdir) : TString(dir); gSystem->mkdir(od, kTRUE);
  gStyle->SetOptStat(0);
  const int colU = TColor::GetColor("#2a78d6"), colS = TColor::GetColor("#eb6834");
  std::ifstream f(Form("%s/applied_summary.txt", dir)); std::string line; std::vector<std::string> names; std::vector<std::vector<std::string>> rows;
  while(std::getline(f, line)){ if(line.rfind("# label", 0) == 0){ std::istringstream ss(line.substr(2)); std::string t; while(ss >> t) names.push_back(t); continue; }
    if(line.empty() || line[0] == '#') continue; std::istringstream ss(line); std::vector<std::string> v; std::string t; while(ss >> t) v.push_back(t); rows.push_back(v); }
  auto col = [&](const char* n){ for(size_t i = 0; i < names.size(); i++) if(names[i] == n || names[i] == std::string(n) + "_ADC") return (int)i; printf("no column %s\n", n); return -1; };
  bool isADC = false; for(auto& n : names) if(n == "sum_sources_raw_ADC") isADC = true;
  const double fac = isADC ? 1.0 : 24.1;   // old PE files: x 24.1 for display
  printf("%s/applied_summary.txt: units: %s\n", dir, isADC ? "ADC file" : "PE file, x 24.1 for display");
  const int cN = col("N"), cSat = col("primary_sat"), cK = col("K"), cSB = col("siab_rms_before"), cSA = col("siab_rms_after"), cSN = col("siab_noise"),
            cQB = col("quad_rms_before"), cQA = col("quad_rms_after"), cQN = col("quad_noise"), cXO = col("n_crosstalk_only_secondaries"), cQK = col("quadK_diag"),
            cQAK = col("quad_rms_with_quadK_diag"), cSum = col(isADC ? "sum_sources_raw" : "sum_sources_raw_PE");   // ADC file: sum_sources_raw_ADC (col() adds _ADC); old file: sum_sources_raw_PE
  if(cSum < 0){ printf("old summary without sum_sources_raw\n"); return; }
  struct Ev { int N, sat, xo; double K, sb, sa, sn, qb, qa, qn, qk, qak, sum; };
  std::vector<Ev> ev; for(auto& r : rows){ auto d = [&](int c){ return c >= 0 && c < (int)r.size() ? atof(r[c].c_str()) : NAN; };
    ev.push_back({(int)d(cN), (int)d(cSat), (int)d(cXO), d(cK), fac*d(cSB), fac*d(cSA), fac*d(cSN), fac*d(cQB), fac*d(cQA), fac*d(cQN), d(cQK), fac*d(cQAK), fac*d(cSum)}); }
  printf("%zu events\n", ev.size());
  TRandom3 rnd(20261106);
  TCanvas c("c", "N4", 2700, 1800);
  TPad hd("hd", "", 0, 0.92, 1, 1); hd.Draw(); hd.cd();
  Text(0.005, 0.62, Form("#bf{Multi-source crosstalk correction (mode B) on every stored event with N #geq 2} (%zu events, scan of 159 nights, at most 5 per N per night).  Secondaries = #geq 482 ADC raw, connected, primary's SIAB.", ev.size()), 0.21);
  { TMarker* a = new TMarker(0.012, 0.25, 20); a->SetNDC(); a->SetMarkerColor(colU); a->SetMarkerSize(2); a->SetBit(kCanDelete); a->Draw();
    Text(0.02, 0.18, Form("#color[%d]{primary unsaturated}", colU), 0.20);
    TMarker* b = new TMarker(0.142, 0.25, 21); b->SetNDC(); b->SetMarkerColor(colS); b->SetMarkerSize(2); b->SetBit(kCanDelete); b->Draw();
    Text(0.15, 0.18, Form("#color[%d]{primary saturated}", colS), 0.20);
    Text(0.29, 0.18, "per event; black = median per N (panels a, f) or y = x (c, d); grey dashed = noise / K = 1 references", 0.20, kGray+2); }
  auto Pad = [&](int i){ c.cd(); const int cx = i % 3, cy = i / 3; TPad* p = new TPad(Form("p%d", i), "", cx/3.0, 0.46*(1 - cy), (cx + 1)/3.0, 0.46*(2 - cy)); p->SetBit(kCanDelete); p->SetMargin(0.13, 0.03, 0.12, 0.13); p->Draw(); p->cd(); return p; };
  auto Frame = [&](const char* nm, double x0, double x1, double y0, double y1, const char* xt, const char* yt){ TH1F* fr = new TH1F(nm, "", 10, x0, x1); fr->SetDirectory(0); fr->SetBit(kCanDelete);
    fr->SetMinimum(y0); fr->SetMaximum(y1); fr->GetXaxis()->SetTitle(xt); fr->GetYaxis()->SetTitle(yt); for(TAxis* a : {fr->GetXaxis(), fr->GetYaxis()}){ a->SetTitleSize(0.05); a->SetLabelSize(0.045); } fr->GetYaxis()->SetTitleOffset(1.2); fr->Draw("AXIS"); return fr; };
  auto Scatter = [&](const std::vector<double>& x, const std::vector<double>& y, int color, int mk){ TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetMarkerStyle(mk); g->SetMarkerSize(0.7); g->SetMarkerColorAlpha(color, 0.7); g->SetBit(kCanDelete); g->Draw("P"); };
  auto Lin = [&](double x0, double y0, double x1, double y1, int color, int style, int w){ TLine* l = new TLine(x0, y0, x1, y1); l->SetLineColor(color); l->SetLineStyle(style); l->SetLineWidth(w); l->SetBit(kCanDelete); l->Draw(); };
  FILE* o = fopen(Form("%s/decision_summary.txt", od.Data()), "w");
  fprintf(o, "# plotNsummary.C: medians per N (and per primary saturation); %zu events\n# N primary n_events K siab_rms_before_ADC siab_rms_after_ADC siab_noise_ADC quad_rms_before_ADC quad_rms_after_ADC quad_noise_ADC quadK_diag quad_rms_with_quadK_ADC crosstalk_only_fraction\n", ev.size());
  const int Nmax = 10;
  // (a) K vs N
  { Pad(0); Frame("fa", 1.5, Nmax + 0.5, 0, 1.6, "N sources (7+ as is)", "K of the SIAB pixels without a source");
    Lin(1.5, 1, Nmax + 0.5, 1, kGray+1, 2, 2);
    for(int s = 0; s < 2; s++){ std::vector<double> x, y; for(auto& e : ev) if(e.sat == s && std::isfinite(e.K)){ x.push_back(std::min(e.N, Nmax) + (s ? 0.18 : -0.18) + rnd.Uniform(-0.1, 0.1)); y.push_back(e.K); } Scatter(x, y, s ? colS : colU, s ? 21 : 20); }
    std::vector<double> mx, my; for(int n = 2; n <= Nmax; n++){ std::vector<double> v; for(auto& e : ev) if(std::min(e.N, Nmax) == n) v.push_back(e.K); const double m = Median(v); if(std::isfinite(m)){ mx.push_back(n); my.push_back(m); } }
    TGraph* g = new TGraph(mx.size(), mx.data(), my.data()); g->SetLineWidth(3); g->SetMarkerStyle(20); g->SetMarkerSize(1.3); g->SetBit(kCanDelete); g->Draw("LP");
    Text(0.13, 0.91, "#bf{(a) K vs N}  (K < 1: templates over-correct)", 0.05); }
  // (b) K vs summed raw PE
  { Pad(1); Frame("fb", 700, 36000, 0, 1.6, "sources' summed RAW signal [ADC]", "K"); gPad->SetLogx(); Lin(700, 1, 36000, 1, kGray+1, 2, 2);
    for(int s = 0; s < 2; s++){ std::vector<double> x, y; for(auto& e : ev) if(e.sat == s && std::isfinite(e.K)){ x.push_back(e.sum); y.push_back(e.K); } Scatter(x, y, s ? colS : colU, s ? 21 : 20); }
    Text(0.13, 0.91, "#bf{(b) K vs the sources' total light}", 0.05); }
  // (c) SIAB rms after vs before
  { Pad(2); Frame("fc", 0, 290, 0, 290, "SIAB pixels without a source: rms before [ADC]", "rms after [ADC]"); Lin(0, 0, 290, 290, kBlack, 1, 2);
    for(int s = 0; s < 2; s++){ std::vector<double> x, y; for(auto& e : ev) if(e.sat == s){ x.push_back(e.sb); y.push_back(e.sa); } Scatter(x, y, s ? colS : colU, s ? 21 : 20); }
    std::vector<double> nb; for(auto& e : ev) nb.push_back(e.sn); const double mn = Median(nb); Lin(0, mn, 290, mn, kGray+1, 2, 2);
    int worse = 0; for(auto& e : ev) if(e.sa > e.sb) worse++;
    Text(0.13, 0.91, Form("#bf{(c) SIAB pixels (x K)}: %d / %zu worse", worse, ev.size()), 0.05); Text(0.16, 0.80, Form("dashed: median noise %.0f ADC", mn), 0.04, kGray+2); }
  // (d) quadrant rms after vs before
  { Pad(3); Frame("fd", 0, 195, 0, 195, "48 quadrant pixels: rms before [ADC]", "rms after (eq. 6, K = 1) [ADC]"); Lin(0, 0, 195, 195, kBlack, 1, 2);
    for(int s = 0; s < 2; s++){ std::vector<double> x, y; for(auto& e : ev) if(e.sat == s){ x.push_back(e.qb); y.push_back(e.qa); } Scatter(x, y, s ? colS : colU, s ? 21 : 20); }
    std::vector<double> nb; for(auto& e : ev) nb.push_back(e.qn); const double mn = Median(nb); Lin(0, mn, 195, mn, kGray+1, 2, 2);
    int worse = 0; for(auto& e : ev) if(e.qa > e.qb) worse++;
    Text(0.13, 0.91, Form("#bf{(d) quadrant (eq. 6)}: %d / %zu worse", worse, ev.size()), 0.05); Text(0.16, 0.80, Form("dashed: median noise %.0f ADC", mn), 0.04, kGray+2); }
  // (e) quadrant K (diagnostic) vs summed raw PE
  { Pad(4); Frame("fe", 700, 36000, 0, 1.6, "sources' summed RAW signal [ADC]", "quadrant K (diagnostic, not applied)"); gPad->SetLogx(); Lin(700, 1, 36000, 1, kGray+1, 2, 2);
    for(int s = 0; s < 2; s++){ std::vector<double> x, y; for(auto& e : ev) if(e.sat == s && std::isfinite(e.qk)){ x.push_back(e.sum); y.push_back(e.qk); } Scatter(x, y, s ? colS : colU, s ? 21 : 20); }
    Text(0.13, 0.91, "#bf{(e) quadrant K} (diagnostic, not applied)", 0.05); }
  // (f) crosstalk-only fraction vs N
  { Pad(5); Frame("ff", 1.5, Nmax + 0.5, 0, 1.05, "N sources", "fraction of secondaries crosstalk-only");
    for(int s = 0; s < 2; s++){ std::vector<double> x, y; for(int n = 2; n <= Nmax; n++){ double sec = 0, xo = 0; for(auto& e : ev) if(e.sat == s && std::min(e.N, Nmax) == n){ sec += e.N - 1; xo += e.xo; }
        if(sec > 0){ x.push_back(n + (s ? 0.12 : -0.12)); y.push_back(xo/sec); } }
      TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetMarkerStyle(s ? 21 : 20); g->SetMarkerSize(1.6); g->SetMarkerColor(s ? colS : colU); g->SetLineColor(s ? colS : colU); g->SetLineWidth(2); g->SetBit(kCanDelete); g->Draw("LP"); }
    Text(0.13, 0.91, "#bf{(f) 482 ADC reminder}: crosstalk-only secondaries", 0.05); }
  c.SaveAs(Form("%s/decision_plots.png", od.Data())); c.SaveAs(Form("%s/decision_plots.pdf", od.Data()));
  for(int n = 2; n <= Nmax; n++) for(int s = -1; s < 2; s++){ std::vector<double> K, sb, sa, sn, qb, qa, qn, qk, qak; double sec = 0, xo = 0; int m = 0;
    for(auto& e : ev){ if(std::min(e.N, Nmax) != n || (s >= 0 && e.sat != s)) continue; m++; K.push_back(e.K); sb.push_back(e.sb); sa.push_back(e.sa); sn.push_back(e.sn); qb.push_back(e.qb); qa.push_back(e.qa); qn.push_back(e.qn); qk.push_back(e.qk); qak.push_back(e.qak); sec += e.N - 1; xo += e.xo; }
    if(m) fprintf(o, "%d%s %s %d %.3f %.2f %.2f %.2f %.2f %.2f %.2f %.3f %.2f %.2f\n", n, n == Nmax ? "+" : "", s < 0 ? "all" : s ? "sat" : "unsat", m, Median(K), Median(sb), Median(sa), Median(sn), Median(qb), Median(qa), Median(qn), Median(qk), Median(qak), sec > 0 ? xo/sec : NAN); }
  fclose(o); printf("wrote %s/decision_plots.png, decision_summary.txt\n", od.Data());
}
