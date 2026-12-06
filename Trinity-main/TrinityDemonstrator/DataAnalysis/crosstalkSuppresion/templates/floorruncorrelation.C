// =====================================================================================
//  floorruncorrelation.C  (crosstalkremoval, new 2026-11-04)
//
//  Correlation plots of a SATURATED source with the FLOOR RUN on x instead of the amplitude. Your request 2026-11-04:
//  "i would also like a plot with rail samples along the x and correlations y axis". The clipped amplitude A is ~3745 ADC
//  for every saturated event, so x = A bunches them; the floor run (the source's samples at the ADC floor, raw <= 1 ADC,
//  from the scan's saturation.txt) is what the crosstalk follows (floorrun_sat.sh, the _byfloorrun plots).
//  y = the receiver's signal (pedestal - trace, ADC; pedestal = mean of samples 150-219) at its delay after the source's
//  peak, read from the tables the correlation plots already use (no raw read):
//    linearity.C's linearity<j>.txt (z<r>_at_dstar, the mates), pixeloverlays.C's correlation<j>_all256_events.txt
//    (every pixel at its own delay d).
//  Pair plot per receiver (RECEIVERS, comma list): points coloured by floor run (floorruncolours.h) and jittered in x
//  (+-0.15, fixed seed), each run's mean (diamond, error of the mean), a straight line z = a + b n fitted to every event
//  (b = ADC per floor sample), r = correlation coefficient of z and n. File correlation_P<r>_vs_floorrun.png.
//  ALL256 = 1 (needs the all256 table): the 256-panel camera-layout version, per pixel b and r, and a table with every
//  pixel's b, its error, a, r and per-run means: correlation<j>_all256_vs_floorrun.png / .txt.
//  Usage (rootandexact.sif, ExACT include path set):
//    root -l -b -q 'floorruncorrelation.C+(157,"linearity157sat_build90/linearity157.txt","floorruns157sat.txt","linearity157sat_build90","156",0)'
//    root -l -b -q 'floorruncorrelation.C+(157,"overlays157sat_build90/correlation157_all256_events.txt","floorruns157sat.txt","overlays157sat_build90","201",1)'
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include "floorruncolours.h"
#include <TCanvas.h>
#include <TPad.h>
#include <TGraph.h>
#include <TGraphErrors.h>
#include <TH1F.h>
#include <TF1.h>
#include <TLine.h>
#include <TLatex.h>
#include <TLegend.h>
#include <TGaxis.h>
#include <TStyle.h>
#include <TSystem.h>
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

// XTALK_FASTMARKERS (Phase 4, 2026-11-04; unset = unchanged): event points drawn as small square dots (marker style 7)
// instead of filled circles (style 20). ROOT's batch PNG renderer (libASImage) needs ~350x longer for filled circles:
// 256 panels x 1959 events took > 45 min for one page. run_allpixels.sh sets it for the all-pixel batch.
inline int PointStyle(){ static const int s = gSystem->Getenv("XTALK_FASTMARKERS") ? 7 : 20; return s; }

namespace {
  const int kPixels = 256, kPixelsPerSIAB = 16;
  const double kADCperPE = 24.1;
  void Text(double x, double y, const char* s, double size, Color_t c = kBlack){
    TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(size); t->SetTextFont(42); t->SetTextColor(c); t->SetBit(kCanDelete); t->Draw(); }
  // least-squares line z = a + b n over every event; errors from the scatter about the line; Pearson r
  struct LineFit { double a = 0, b = 0, ea = 0, eb = 0, r = 0; int n = 0; };
  LineFit FitLine(const std::vector<double>& x, const std::vector<double>& y){
    LineFit F; F.n = x.size(); if(F.n < 3) return F;
    double mx = 0, my = 0; for(int i = 0; i < F.n; i++){ mx += x[i]/F.n; my += y[i]/F.n; }
    double sxx = 0, sxy = 0, syy = 0; for(int i = 0; i < F.n; i++){ sxx += (x[i]-mx)*(x[i]-mx); sxy += (x[i]-mx)*(y[i]-my); syy += (y[i]-my)*(y[i]-my); }
    if(sxx <= 0) return F;
    F.b = sxy/sxx; F.a = my - F.b*mx; F.r = syy > 0 ? sxy/sqrt(sxx*syy) : 0;
    double ss = 0; for(int i = 0; i < F.n; i++) ss += pow(y[i] - F.a - F.b*x[i], 2);
    const double s2 = ss/(F.n - 2); F.eb = sqrt(s2/sxx); F.ea = sqrt(s2*(1.0/F.n + mx*mx/sxx));
    return F;
  }
  void MeanErr(const std::vector<double>& v, double& m, double& e){ m = 0; e = 0; if(v.empty()) return; for(double x : v) m += x/v.size();
    if(v.size() > 1){ double s = 0; for(double x : v) s += (x-m)*(x-m); e = sqrt(s/(v.size()-1)/v.size()); } }
}

void floorruncorrelation(int SOURCE = 157, const char* table = "overlays157sat_build90/correlation157_all256_events.txt",
                         const char* floorruns = "floorruns157sat.txt", const char* outdir = "overlays157sat_build90",
                         const char* RECEIVERS = "201", int ALL256 = 1)
{
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0);
  gSystem->mkdir(outdir, kTRUE);
  // ---- floor runs ----
  std::map<std::string, int> runOf;
  { std::ifstream in(floorruns); std::string l; while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue;
      std::istringstream is(l); std::string f, e; int r; if(is >> f >> e >> r) runOf[f + " " + e] = r; } }
  // ---- the table: column names from the "# image" line, every event's tokens ----
  std::vector<std::string> cols; std::vector<std::vector<std::string>> rows; int dstar = -1;
  { std::ifstream in(table); std::string l;
    while(std::getline(in, l)){
      if(l.rfind("# image", 0) == 0){ std::istringstream is(l.substr(2)); std::string w; cols.clear(); while(is >> w) cols.push_back(w); continue; }
      if(dstar < 0 && l.find("d* = +") != std::string::npos) sscanf(l.c_str() + l.find("d* = +") + 6, "%d", &dstar);
      if(l.empty() || l[0] == '#') continue;
      std::istringstream is(l); std::vector<std::string> w; std::string s; while(is >> s) w.push_back(s); rows.push_back(w);
    } }
  auto colIdx = [&](const std::string& name){ for(size_t i = 0; i < cols.size(); i++) if(cols[i] == name) return (int)i; return -1; };
  const int cFile = colIdx("file"), cEvent = colIdx("event"), cNight = colIdx("night");
  if(cFile < 0 || cEvent < 0){ printf("no file/event columns in %s\n", table); return; }
  // receiver -> (column, delay in samples)
  auto receiverCol = [&](int r, int& d){ const std::string pre = Form("z%d_at_", r);
    for(size_t i = 0; i < cols.size(); i++) if(cols[i].rfind(pre, 0) == 0){ const std::string suf = cols[i].substr(pre.size());
      d = suf == "dstar" ? dstar : (suf.size() > 1 && suf[0] == 'd' ? atoi(suf.c_str() + 1) : -1); return (int)i; }
    return -1; };
  std::vector<int> run(rows.size(), 0); int found = 0; std::set<std::string> nights;
  for(size_t i = 0; i < rows.size(); i++){ auto it = runOf.find(rows[i][cFile] + " " + rows[i][cEvent]); if(it != runOf.end()){ run[i] = it->second; found++; if(cNight >= 0) nights.insert(rows[i][cNight]); } }
  printf("%s: %zu events, %d with a floor run (%s); %zu nights\n", table, rows.size(), found, floorruns, nights.size());
  std::set<int> runSet; for(int r : run) if(r > 0) runSet.insert(r);
  if(runSet.empty()){ printf("no floor runs found\n"); return; }
  const int rmax = *runSet.rbegin();
  TRandom3 rnd(1); std::vector<double> jit(rows.size()); for(auto& j : jit) j = 0.30*(rnd.Rndm() - 0.5);
  // one receiver's (n, z) and per-run values
  auto collect = [&](int col, std::vector<double>& xn, std::vector<double>& z, std::map<int, std::vector<double>>& byRun, std::vector<int>& rr, std::vector<double>& jj){
    xn.clear(); z.clear(); byRun.clear(); rr.clear(); jj.clear();
    for(size_t i = 0; i < rows.size(); i++){ if(run[i] <= 0 || col >= (int)rows[i].size() || rows[i][col] == "nan") continue;
      const double v = atof(rows[i][col].c_str()); xn.push_back(run[i]); z.push_back(v); byRun[run[i]].push_back(v); rr.push_back(run[i]); jj.push_back(jit[i]); } };

  // ---- pair plots ----
  std::stringstream ss(RECEIVERS); std::string tok;
  while(std::getline(ss, tok, ',')){
    if(tok.empty()) continue; const int R = atoi(tok.c_str()); int d = -1; const int col = receiverCol(R, d);
    if(col < 0){ printf("no P%d column in %s\n", R, table); continue; }
    std::vector<double> xn, z, jj; std::map<int, std::vector<double>> byRun; std::vector<int> rr; collect(col, xn, z, byRun, rr, jj);
    const LineFit F = FitLine(xn, z);
    printf("P%d at P%d's peak + %d samples vs floor run: %d events; line %.1f +- %.1f ADC + %.1f +- %.1f ADC per floor sample (%.2f PE); r = %.3f\n",
           R, SOURCE, d, F.n, F.a, F.ea, F.b, F.eb, F.b/kADCperPE, F.r);
    TCanvas c("c", "pair", 1300, 1000); c.SetMargin(0.11, 0.09, 0.10, 0.08);
    double zlo = std::min(0.0, *std::min_element(z.begin(), z.end())), zhi = *std::max_element(z.begin(), z.end());
    const double ytop = zhi + 0.55*(zhi - zlo), ybot = zlo - 0.05*(zhi - zlo);
    TH1F fr("fr", "", rmax, 0.5, rmax + 0.5); fr.SetMinimum(ybot); fr.SetMaximum(ytop);
    for(int b = 1; b <= rmax; b++) fr.GetXaxis()->SetBinLabel(b, Form("%d", b));
    fr.GetXaxis()->SetLabelSize(0.045); fr.GetXaxis()->SetTitle(Form("P%d floor run [samples at the ADC floor]", SOURCE)); fr.GetXaxis()->SetTitleOffset(1.1);
    fr.GetYaxis()->SetTitle(Form("P%d (crosstalk) at P%d's peak + %d ns [ADC]", R, SOURCE, 10*d));
    fr.GetXaxis()->SetTitleSize(0.035); fr.GetYaxis()->SetTitleSize(0.033); fr.GetYaxis()->SetTitleOffset(1.3); fr.Draw("AXIS");
    TGaxis right(rmax + 0.5, ybot, rmax + 0.5, ytop, ybot/kADCperPE, ytop/kADCperPE, 510, "+L"); right.SetTitle(Form("P%d signal [PE]", R));
    right.SetLabelFont(42); right.SetTitleFont(42); right.SetLabelSize(0.033); right.SetTitleSize(0.033); right.SetTitleOffset(1.0); right.Draw();
    TLine zero(0.5, 0, rmax + 0.5, 0); zero.SetLineColor(kGray+1); zero.SetLineStyle(2); zero.Draw();
    std::vector<TGraph*> keep; TLegend L(0.13, 0.62, 0.70, 0.90); L.SetBorderSize(0); L.SetFillStyle(0); L.SetTextSize(0.027);
    for(int r : runSet){ std::vector<double> x, y; for(size_t i = 0; i < xn.size(); i++) if(rr[i] == r){ x.push_back(r + jj[i]); y.push_back(z[i]); }
      TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetMarkerStyle(PointStyle()); g->SetMarkerSize(0.8); g->SetMarkerColor(FloorRunColour(r)); g->Draw("P"); keep.push_back(g);
      double m, e; MeanErr(byRun[r], m, e);
      L.AddEntry(g, Form("%d sample%s: %zu events, mean %.0f #pm %.0f ADC (%.1f PE)", r, r == 1 ? "" : "s", byRun[r].size(), m, e, m/kADCperPE), "p"); }
    TF1 fl("fl", "[0]+[1]*x", 0.5, rmax + 0.5); fl.SetParameters(F.a, F.b); fl.SetLineColor(kBlue+1); fl.SetLineWidth(2); fl.Draw("SAME");
    std::vector<TGraphErrors*> means; std::vector<TGraph*> rings;
    for(int r : runSet){ double m, e; MeanErr(byRun[r], m, e);
      TGraphErrors* gm = new TGraphErrors(1); gm->SetPoint(0, r, m); gm->SetPointError(0, 0, e); gm->SetMarkerStyle(33); gm->SetMarkerSize(2.6);
      gm->SetMarkerColor(FloorRunColour(r)); gm->SetLineColor(kBlack); gm->SetLineWidth(2); gm->Draw("P"); means.push_back(gm);
      TGraph* ring = new TGraph(1); ring->SetPoint(0, r, m); ring->SetMarkerStyle(27); ring->SetMarkerSize(2.6); ring->SetMarkerColor(kBlack); ring->Draw("P"); rings.push_back(ring); }
    L.AddEntry(means.back(), "diamonds: each floor run's mean (error of the mean)", "p");
    L.AddEntry(&fl, Form("line: %.0f #pm %.0f ADC + %.1f #pm %.1f ADC per floor sample (%.2f PE)", F.a, F.ea, F.b, F.eb, F.b/kADCperPE), "l");
    L.AddEntry((TObject*)nullptr, Form("correlation of P%d with the floor run: r = %.3f", R, F.r), "");
    L.Draw();
    TLatex t; t.SetNDC(); t.SetTextSize(0.024); t.SetTextFont(42);
    t.DrawLatex(0.02, 0.965, Form("P%d vs P%d's floor run: %d saturated events, %zu nights; points jittered in x; pedestal = samples 150-219", R, SOURCE, F.n, nights.size()));
    c.SaveAs(TString::Format("%s/correlation_P%d_vs_floorrun.png", outdir, R));
    for(auto* p : keep) delete p; for(auto* p : means) delete p; for(auto* p : rings) delete p;
  }

  // ---- 256 panels ----
  if(!ALL256) return;
  int dummy; if(receiverCol(0, dummy) < 0 || receiverCol(255, dummy) < 0){ printf("ALL256: %s does not have all 256 pixels\n", table); return; }
  FILE* tab = fopen(TString::Format("%s/correlation%d_all256_vs_floorrun.txt", outdir, SOURCE), "w");
  fprintf(tab, "# P%d SATURATED: every pixel's signal (pedestal - trace, ADC; pedestal = samples 150-219) at its own delay d after P%d's peak, against P%d's floor run n. floorruncorrelation.C\n", SOURCE, SOURCE, SOURCE);
  fprintf(tab, "# table %s, floor runs %s. Line z = a + b n over every event (b = ADC per floor sample, errors from the scatter); r = correlation coefficient of z and n\n", table, floorruns);
  fprintf(tab, "# pixel camera_x camera_y events d b_ADC_per_sample err a_ADC err r"); for(int r : runSet) fprintf(tab, " mean_run%d err", r); fprintf(tab, "\n");
  TCanvas cc("cc", "correlation", 3200, 3300);
  TPad ch("ch", "", 0, 0.97, 1, 1); ch.Draw(); ch.cd();
  Text(0.005, 0.55, Form("P%d SATURATED: each pixel's signal (pedestal - trace, ADC; pedestal = mean of samples 150-219) at its own delay d after P%d's peak (y), against P%d's floor run (x, samples at the ADC floor, jittered)",
                         SOURCE, SOURCE, SOURCE), 0.25);
  Text(0.005, 0.12, Form("%d events, %zu nights. Camera layout, sky up. Red frame: the primary; thick blue: its SIAB. Blue line: z = a + b n, b in ADC per floor sample; r = correlation.  Colour = floor run:",
                         found, nights.size()), 0.25);
  { std::map<int, int> nr; for(int r : run) if(r > 0) nr[r]++; double kx = 0.80; for(auto& kv : nr){ Text(kx, 0.12, Form("%d (%d ev.)", kv.first, kv.second), 0.25, FloorRunColour(kv.first)); kx += 0.05; } }
  cc.cd();
  int sx, sy; CameraBin(SOURCE, &sx, &sy);
  for(int p = 0; p < kPixels; p++){
    int x, y; CameraBin(p, &x, &y); cc.cd();
    TPad* pd = new TPad(Form("cp%d", p), "", x/16.0, y/16.0*0.97, (x+1)/16.0, (y+1)/16.0*0.97); pd->SetBit(kCanDelete);
    pd->SetMargin(0.17, 0.03, 0.12, 0.26); pd->Draw(); pd->cd();
    int d = -1; const int col = receiverCol(p, d);
    std::vector<double> xn, z, jj; std::map<int, std::vector<double>> byRun; std::vector<int> rr; collect(col, xn, z, byRun, rr, jj);
    if(xn.size() < 4){ Text(0.3, 0.5, Form("P%d: no data", p), 0.1); continue; }
    const LineFit F = FitLine(xn, z);
    double lo = *std::min_element(z.begin(), z.end()), hi = *std::max_element(z.begin(), z.end()); if(lo > 0) lo = 0; if(hi < 0) hi = 0;
    const double span = std::max(hi - lo, 10.0);
    TH1F* fr = new TH1F(Form("cfr%d", p), "", rmax, 0.5, rmax + 0.5); fr->SetBit(kCanDelete); fr->SetMinimum(lo - 0.08*span); fr->SetMaximum(hi + 0.08*span);
    for(int b = 1; b <= rmax; b++) fr->GetXaxis()->SetBinLabel(b, Form("%d", b));
    fr->GetXaxis()->SetLabelSize(0.11); fr->GetYaxis()->SetLabelSize(0.075); fr->GetYaxis()->SetNdivisions(505); fr->Draw("AXIS");
    const Color_t frameCol = p == SOURCE ? kRed+1 : (p/kPixelsPerSIAB == SOURCE/kPixelsPerSIAB ? kAzure+1 : kBlack);
    pd->SetFrameLineColor(frameCol); pd->SetFrameLineWidth(p/kPixelsPerSIAB == SOURCE/kPixelsPerSIAB ? 3 : 1);
    for(int r : runSet){ std::vector<double> gx, gy; for(size_t i = 0; i < xn.size(); i++) if(rr[i] == r){ gx.push_back(r + jj[i]); gy.push_back(z[i]); }
      TGraph* g = new TGraph(gx.size(), gx.data(), gy.data()); g->SetMarkerStyle(PointStyle()); g->SetMarkerSize(0.35); g->SetMarkerColor(FloorRunColour(r)); g->SetBit(kCanDelete); g->Draw("P"); }
    TLine* l0 = new TLine(0.5, 0, rmax + 0.5, 0); l0->SetLineColor(kGray); l0->SetBit(kCanDelete); l0->Draw();
    TLine* lf = new TLine(0.5, F.a + 0.5*F.b, rmax + 0.5, F.a + (rmax + 0.5)*F.b); lf->SetLineColor(kBlue+1); lf->SetLineWidth(1); lf->SetBit(kCanDelete); lf->Draw();
    Text(0.18, 0.89, Form("P%d  d=+%d", p, d), 0.095, frameCol);
    Text(0.18, 0.78, Form("b=%.1f  r=%.2f", F.b, F.r), 0.085, kBlue+1);
    fprintf(tab, "%d %d %d %d %d %.2f %.2f %.1f %.1f %.3f", p, x, y, F.n, d, F.b, F.eb, F.a, F.ea, F.r);
    for(int r : runSet){ double m, e; MeanErr(byRun[r], m, e); fprintf(tab, " %.1f %.1f", m, e); } fprintf(tab, "\n");
  }
  fclose(tab);
  cc.SaveAs(TString::Format("%s/correlation%d_all256_vs_floorrun.png", outdir, SOURCE));
  printf("wrote %s/correlation%d_all256_vs_floorrun.png and .txt\n", outdir, SOURCE);
}
