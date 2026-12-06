// =====================================================================================
//  heldoutdiag.C  (crosstalkremoval Phase 4, new 2026-11-04)
//
//  Held-out diagnostic per source pixel (your decision 2026-11-04 on the "adequately calibrated" rule: "flag it but the
//  templates need to run on every event, maybe create an output plot to help show maybe events will need to be removed").
//  For every held-out event: the rms left after the correction divided by the pedestal noise, mean over the 15 SIAB mates and
//  over the 48 quadrant pixels (applytemplates_camera.C / applytemplates_sat.C heldout_summary.txt, rms in -50..+700 ns).
//  1 = only noise left; the further above, the more the templates miss in that event.
//    heldout_diagnostic.png  unsaturated: after/noise against the primary amplitude A (PE); saturated: against the floor run.
//                            Mates and quadrant. Lines at 1 and at kOut = 2. Titles: pairs not adequately calibrated
//                            (proportionality.txt, the note's rule, flag only).
//    heldout_outliers.txt    the held-out events with after/noise > kOut in either class: candidates for removal (your call)
//  Usage: root -l -b -q 'heldoutdiag.C+(181,"<data>","<out folder>")'   (<data> holds applied_unsat/, applied_sat/,
//         response_unsat/, response_sat/)
// =====================================================================================
#include <TCanvas.h>
#include <TGraph.h>
#include <TH1F.h>
#include <TLine.h>
#include <TLatex.h>
#include <TStyle.h>
#include <TSystem.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <cstdio>

namespace {
  const double kOut = 2.0;
  struct Row { std::string img, night, ev; double x = 0, mb = 0, ma = 0, mn = 0, qb = 0, qa = 0, qn = 0; };
  // unsaturated: image night event A_PE mates_case mates_before mates_after mates_noise quad_before quad_after quad_noise ...
  // saturated:   image night event floor_run corrected mates_before mates_after mates_noise quad_before quad_after quad_noise ...
  std::vector<Row> Read(const char* fn){
    std::vector<Row> v; std::ifstream in(fn); std::string l;
    while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream is(l); Row r; std::string skip;
      if(is >> r.img >> r.night >> r.ev >> r.x >> skip >> r.mb >> r.ma >> r.mn >> r.qb >> r.qa >> r.qn) v.push_back(r); }
    return v; }
  int NotCalibrated(const char* fn, bool sat){
    std::ifstream in(fn); std::string l; int n = 0;
    while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue;
      const bool resp = l.find("mate") != std::string::npos || (l.find("quadrant") != std::string::npos && l.find("other_quadrant") == std::string::npos);
      if(resp && l.find(" NO") != std::string::npos) n++; (void)sat; }
    return n; }
  void Text(double x, double y, const char* s, double size, Color_t c = kBlack){
    TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(size); t->SetTextFont(42); t->SetTextColor(c); t->SetBit(kCanDelete); t->Draw(); }
}

void heldoutdiag(int SOURCE = 181, const char* data = ".", const char* outdir = ".")
{
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gSystem->mkdir(outdir, kTRUE);
  std::vector<Row> U = Read(Form("%s/applied_unsat/heldout_summary.txt", data)), S = Read(Form("%s/applied_sat/heldout_summary.txt", data));
  const int ncU = NotCalibrated(Form("%s/response_unsat/proportionality.txt", data), false), ncS = NotCalibrated(Form("%s/response_sat/proportionality.txt", data), true);
  FILE* o = fopen(Form("%s/heldout_outliers.txt", outdir), "w");
  fprintf(o, "# P%d held-out events with rms after / pedestal noise > %.1f (mates or quadrant), heldoutdiag.C. Candidates for removal, your call.\n", SOURCE, kOut);
  fprintf(o, "# chain image night event x(A_PE or floor_run) mates_after/noise quad_after/noise\n");
  TCanvas c("c", "", 1800, 1100); c.Divide(2, 2); int nOut[2] = {0, 0};
  for(int k = 0; k < 4; k++){
    const bool sat = k >= 2, quad = k % 2; const std::vector<Row>& V = sat ? S : U;
    c.cd(k + 1); gPad->SetMargin(0.10, 0.03, 0.11, 0.12);
    std::vector<double> x, y; double xmax = sat ? 5 : 10, ymax = 3;
    for(auto& r : V){ const double n = quad ? r.qn : r.mn; if(n <= 0) continue; x.push_back(r.x + (sat ? 0.15*((x.size() % 7) - 3)/3.0 : 0)); y.push_back((quad ? r.qa : r.ma)/n);
      if(!sat) xmax = std::max(xmax, r.x*1.05); ymax = std::max(ymax, y.back()*1.1); }
    TH1F* fr = new TH1F(Form("f%d", k), "", 10, sat ? 0.5 : 0, sat ? 4.5 : xmax); fr->SetBit(kCanDelete); fr->SetMinimum(0); fr->SetMaximum(ymax);
    fr->GetXaxis()->SetTitle(sat ? "floor run (samples at the ADC floor)" : "primary amplitude A [PE]"); fr->GetYaxis()->SetTitle("rms after / pedestal noise");
    fr->GetXaxis()->SetTitleSize(0.045); fr->GetYaxis()->SetTitleSize(0.045); fr->Draw("AXIS");
    for(double v : {1.0, kOut}){ TLine* l = new TLine(fr->GetXaxis()->GetXmin(), v, fr->GetXaxis()->GetXmax(), v); l->SetLineStyle(v == 1 ? 2 : 1); l->SetLineColor(v == 1 ? kGray+2 : kRed+1); l->SetBit(kCanDelete); l->Draw(); }
    if(!x.empty()){ TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetMarkerStyle(20); g->SetMarkerSize(0.8); g->SetBit(kCanDelete); g->Draw("P"); }
    int nAbove = 0; for(double v : y) if(v > kOut) nAbove++;
    Text(0.10, 0.94, Form("P%d %s held-out, %s: %zu events, %d above %.0f x the noise", SOURCE, sat ? "SATURATED" : "UNSATURATED", quad ? "48 quadrant pixels" : "15 SIAB mates", y.size(), nAbove, kOut), 0.04);
    Text(0.10, 0.89, Form("pairs not adequately calibrated (note's rule, flag only): %d", sat ? ncS : ncU), 0.035, kGray+2);
  }
  for(int k = 0; k < 2; k++) for(auto& r : (k ? S : U)){ const double m = r.mn > 0 ? r.ma/r.mn : 0, q = r.qn > 0 ? r.qa/r.qn : 0;
    if(m > kOut || q > kOut){ fprintf(o, "%s %s %s %s %.1f %.2f %.2f\n", k ? "sat" : "unsat", r.img.c_str(), r.night.c_str(), r.ev.c_str(), r.x, m, q); nOut[k]++; } }
  fclose(o);
  c.SaveAs(Form("%s/heldout_diagnostic.png", outdir));
  printf("heldoutdiag: P%d, %d unsaturated and %d saturated held-out outliers (> %.0f x noise) in %s/heldout_outliers.txt\n", SOURCE, nOut[0], nOut[1], kOut, outdir);
}
