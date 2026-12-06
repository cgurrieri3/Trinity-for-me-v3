// =====================================================================================
//  plotSecondaries.C  (crosstalkremoval/multiprimary, new 2026-11-06) - decision plot for the 20 PE reminder
//  2026-11-09 step 3: all displayed/written values in ADC (were PE = ADC/24.1); cuts unchanged in PE
//  regression/sources_pool.txt stays in PE (regressNsource.C): read in PE (the secPE test), displayed x 24.1 = ADC. Optional 3rd argument outdir (default = dir).
//
//  Your reminder: secondaries are chosen at >= 20 PE on the RAW signal. This plots, for every secondary FindSources picked
//  on the 558 two-primary pool events (regression/sources_pool.txt, written by regressNsource.C):
//    x = its raw signal (largest y in 230-250, ADC), y = the same after the OTHER sources' fitted crosstalk is removed
//    (fitNsource FitSources, cross terms x 1 = mode A), by pool category of the event's two primaries.
//  Below the dashed 20 PE line = "crosstalk-only": the pixel is a source only because of the others' crosstalk.
//  Output <dir>/secondaries_raw_vs_after.png + <dir>/secondaries_summary.txt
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
#include <TSystem.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <cstdio>

void plotSecondaries(const char* dir = "regression", double secPE = 20, const char* outdir = "")
{
  gStyle->SetOptStat(0);
  // X, Y = PE as in sources_pool.txt (the secPE test); Xd, Yd = x 24.1 = ADC (display)
  const double ADCPE = 24.1; const TString od = (outdir && outdir[0]) ? TString(outdir) : TString(dir); gSystem->mkdir(od, kTRUE);
  printf("%s/sources_pool.txt: units: PE file, x 24.1 for display\n", dir);
  // categories coloured with the dataviz reference palette's first three slots (blue, orange, aqua) + marker shape
  const int col[4] = {0, TColor::GetColor("#2a78d6"), TColor::GetColor("#eb6834"), TColor::GetColor("#1baf7a")};
  const int mk[4] = {0, 20, 21, 22};
  const char* name[4] = {"", "both primaries unsaturated", "both saturated", "one saturated"};
  std::map<int, std::vector<double>> X, Y, Xd, Yd; std::map<int, int> nSec, nXO, nEv; std::map<int, std::map<int, int>> nN;
  std::ifstream f(Form("%s/sources_pool.txt", dir)); std::string line;
  while(std::getline(f, line)){ if(line.empty() || line[0] == '#') continue;
    std::istringstream ss(line); std::string pool, ev, list, unc; int cat, N, fa, fb; ss >> pool >> ev >> cat >> N >> fa >> fb >> list >> unc;
    nEv[cat]++; nN[cat][std::min(N, 7)]++;
    std::stringstream ls(list); std::string item; int k = 0;
    while(std::getline(ls, item, ',')){ if(k++ == 0) continue;                  // the first source is the primary
      int pix; double raw, after; if(sscanf(item.c_str(), "%d:%lf:%lf", &pix, &raw, &after) != 3) continue;
      X[cat].push_back(raw); Y[cat].push_back(after); Xd[cat].push_back(raw*ADCPE); Yd[cat].push_back(after*ADCPE); nSec[cat]++; if(after < secPE) nXO[cat]++; } }
  TCanvas c("c", "secondaries", 2000, 1500);
  TPad hd("hd", "", 0, 0.88, 1, 1); hd.Draw(); hd.cd();
  auto T = [](double x, double y, const char* s, double sz, int color = kBlack){ TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(sz); t->SetTextFont(42); t->SetTextColor(color); t->SetBit(kCanDelete); t->Draw(); };
  T(0.01, 0.70, Form("#bf{Secondaries picked at #geq %.0f ADC RAW} (connected to the primary, in its SIAB) on the 558 two-primary pool events", secPE*ADCPE), 0.20);
  T(0.01, 0.40, "x: the secondary's raw signal;  y: after removing the other sources' fitted crosstalk (cross terms x 1, mode A).  Below the dashed line: crosstalk-only", 0.17);
  int tot = 0, totXO = 0; for(auto& kv : nSec){ tot += kv.second; totXO += nXO[kv.first]; }
  T(0.01, 0.10, Form("%d secondaries, %d crosstalk-only (%.0f%%).  REMINDER: you asked to rethink the raw 482 ADC cut; this is the number for it.", tot, totXO, tot ? 100.0*totXO/tot : 0.0), 0.17, kRed+1);
  c.cd(); TPad pd("pd", "", 0, 0, 1, 0.88); pd.SetMargin(0.09, 0.30, 0.10, 0.04); pd.Draw(); pd.cd();
  double xmax = 0, ymin = 0, ymax = 0; for(auto& kv : Xd) for(size_t i = 0; i < kv.second.size(); i++){ xmax = std::max(xmax, kv.second[i]); ymin = std::min(ymin, Yd[kv.first][i]); ymax = std::max(ymax, Yd[kv.first][i]); }
  TH1F fr("fr", "", 10, (secPE - 2)*ADCPE, xmax*1.05); fr.SetMinimum(ymin - 5*ADCPE); fr.SetMaximum(ymax*1.05); fr.GetXaxis()->SetTitle("secondary's raw signal [ADC]");
  fr.GetYaxis()->SetTitle("after the other sources' crosstalk is removed [ADC]"); fr.GetXaxis()->SetTitleSize(0.04); fr.GetYaxis()->SetTitleSize(0.04); fr.GetYaxis()->SetTitleOffset(1.0); fr.Draw("AXIS");
  TLine l20((secPE - 2)*ADCPE, secPE*ADCPE, xmax*1.05, secPE*ADCPE); l20.SetLineStyle(2); l20.SetLineWidth(3); l20.SetLineColor(kRed+1); l20.Draw();
  TLine ldiag((secPE - 2)*ADCPE, (secPE - 2)*ADCPE, std::min(xmax*1.05, ymax*1.05), std::min(xmax*1.05, ymax*1.05)); ldiag.SetLineStyle(3); ldiag.SetLineColor(kGray+2); ldiag.Draw();
  TLine l0((secPE - 2)*ADCPE, 0, xmax*1.05, 0); l0.SetLineColor(kGray+1); l0.Draw();
  for(int k : {1, 3, 2}) if(X.count(k)){ TGraph* g = new TGraph(Xd[k].size(), Xd[k].data(), Yd[k].data()); g->SetMarkerStyle(mk[k]); g->SetMarkerSize(1.1); g->SetMarkerColor(col[k]); g->SetBit(kCanDelete); g->Draw("P"); }
  pd.RedrawAxis();
  // legend + counts to the right of the frame (not on the data)
  double yy = 0.92;
  for(int k : {1, 3, 2}){ TMarker* m = new TMarker(0.725, yy + 0.008, mk[k]); m->SetNDC(); m->SetMarkerColor(col[k]); m->SetMarkerSize(2.0); m->SetBit(kCanDelete); m->Draw();
    T(0.74, yy, Form("#bf{%s}", name[k]), 0.024);
    T(0.74, yy - 0.035, Form("%d events, %d secondaries", nEv[k], nSec[k]), 0.022);
    T(0.74, yy - 0.065, Form("crosstalk-only %d (%.0f%%)", nXO[k], nSec[k] ? 100.0*nXO[k]/nSec[k] : 0.0), 0.022, kRed+1);
    TString s = "N sources:"; for(auto& n : nN[k]) s += TString::Format(" %d%s:%d", n.first, n.first == 7 ? "+" : "", n.second);
    T(0.74, yy - 0.095, s, 0.020); yy -= 0.17; }
  T(0.725, yy, Form("#color[633]{dashed: %.0f ADC};  dotted: y = x", secPE*ADCPE), 0.022);
  c.SaveAs(Form("%s/secondaries_raw_vs_after.png", od.Data())); c.SaveAs(Form("%s/secondaries_raw_vs_after.pdf", od.Data()));
  FILE* o = fopen(Form("%s/secondaries_summary.txt", od.Data()), "w");
  fprintf(o, "# plotSecondaries.C: secondaries >= %.1f ADC raw on the two-primary pool events; crosstalk-only = < %.1f ADC after the other sources' crosstalk (mode A)\n", secPE*ADCPE, secPE*ADCPE);
  fprintf(o, "# category events secondaries crosstalk_only\n");
  for(int k : {1, 2, 3}) fprintf(o, "%d %d %d %d\n", k, nEv[k], nSec[k], nXO[k]);
  fclose(o); printf("%d secondaries, %d crosstalk-only; wrote %s/secondaries_raw_vs_after.png\n", tot, totXO, od.Data());
}
