// =====================================================================================
//  maketemplatefiles.C  (crosstalkremoval Phase 4, new 2026-11-04)
//
//  One file per RECEIVER of a source (your request: "templates/P# (all 63 pixel templates)"): the case files of
//  buildtemplates.C (response_unsat/) and buildtemplates_sat.C (response_sat/) regrouped by receiver, nothing recomputed.
//    templates/P<r>.txt   u_ns, then each case's template and error on the 2.5 ns grid:
//                         SIAB mate:     case1 (A < 1500 ADC, per ADC of A), case2 (A >= 1500 ADC, ADC), sat_run1..4 (ADC)
//                         quadrant pixel: case3 (per ADC of A), sat_run1..4 (ADC)
//                         a saturated run without events is left out (its columns are absent, the header says so)
//    templates/P<r>.png   the same cases drawn in ADC: case 1 at A = 1000 and 1499 ADC, case 2; case 3 at A = 1000 and
//                         3000 ADC; the saturated runs in floorruncolours.h's colours
//    templates/P<src>_primary.txt  the source's primary template T_jj (copy of response_unsat/primary_template.txt)
//  Usage (rootandexact.sif): root -l -b -q 'maketemplatefiles.C+(181,"<data>/response_unsat","<data>/response_sat","<out>/templates")'
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
#include "../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include "floorruncolours.h"
#include <TCanvas.h>
#include <TGraph.h>
#include <TH1F.h>
#include <TLegend.h>
#include <TLatex.h>
#include <TStyle.h>
#include <TSystem.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>

namespace {
  struct Col { std::vector<double> v, e; };
  struct File { std::vector<double> u; std::map<int, Col> px; std::string unit; bool ok = false; };
  // a case file: "# u_ns P144 err_P144 ..." then rows
  File Read(const std::string& fn){
    File F; std::ifstream in(fn); std::string l; std::vector<int> cols; if(!in) return F;
    while(std::getline(in, l)){
      if(l.rfind("# unit:", 0) == 0){ F.unit = l.substr(8); continue; }
      if(l.rfind("# u_ns", 0) == 0){ std::istringstream is(l.substr(2)); std::string w; is >> w; while(is >> w) if(w[0] == 'P') cols.push_back(atoi(w.c_str()+1)); continue; }
      if(l.empty() || l[0] == '#') continue;
      std::istringstream is(l); double u; is >> u; F.u.push_back(u);
      for(int p : cols){ double v, e; is >> v >> e; F.px[p].v.push_back(v); F.px[p].e.push_back(e); } }
    F.ok = !F.u.empty(); return F; }
  void Text(double x, double y, const char* s, double size, Color_t c = kBlack){
    TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(size); t->SetTextFont(42); t->SetTextColor(c); t->SetBit(kCanDelete); t->Draw(); }
}

void maketemplatefiles(int SOURCE = 181, const char* respU = "response_unsat", const char* respS = "response_sat", const char* outdir = "templates")
{
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gSystem->mkdir(outdir, kTRUE);
  File c1 = Read(Form("%s/templates_mates_low_linear.txt", respU)), c2 = Read(Form("%s/templates_mates_high_constant.txt", respU));
  File c3 = Read(Form("%s/templates_quadrant_linear.txt", respU));
  File sm[5], sq[5]; for(int r = 1; r <= 4; r++){ sm[r] = Read(Form("%s/templates_run%d_mates_constant.txt", respS, r)); sq[r] = Read(Form("%s/templates_run%d_quadrant_constant.txt", respS, r)); }
  gSystem->CopyFile(Form("%s/primary_template.txt", respU), Form("%s/P%d_primary.txt", outdir, SOURCE), kTRUE);
  std::vector<int> recv; for(auto& kv : c1.px) recv.push_back(kv.first); for(auto& kv : c3.px) recv.push_back(kv.first);
  const std::vector<double>& U = c1.ok ? c1.u : c3.u;
  int nFiles = 0;
  for(int r : recv){
    const bool mate = c1.px.count(r) > 0;
    struct Case { std::string name, unit; const Col* c; };
    std::vector<Case> cs;
    if(mate){ cs.push_back({"case1", "per ADC of A (A < 1500 ADC)", &c1.px.at(r)}); if(c2.px.count(r)) cs.push_back({"case2", "ADC (A >= 1500 ADC)", &c2.px.at(r)}); }
    else cs.push_back({"case3", "per ADC of A", &c3.px.at(r)});
    std::string missing;
    for(int run = 1; run <= 4; run++){ File& f = mate ? sm[run] : sq[run];
      if(f.ok && f.px.count(r) && f.u.size() == U.size()) cs.push_back({Form("sat_run%d", run), Form("ADC (saturated source, %d samples at the floor)", run), &f.px.at(r)});
      else missing += Form(" sat_run%d", run); }
    FILE* o = fopen(Form("%s/P%d.txt", outdir, r), "w");
    fprintf(o, "# Crosstalk templates of receiver P%d from source P%d (%s), maketemplatefiles.C: the case files of %s and %s regrouped, not recomputed.\n",
            r, SOURCE, mate ? "SIAB mate: cases 1, 2 and the saturated floor runs" : "quadrant pixel outside the source's SIAB: case 3 and the saturated floor runs", respU, respS);
    fprintf(o, "# Polarity: y = pedestal - raw ADC (pedestal = mean of samples 0-99); correction raw' = raw + z. Unsaturated: u = ns after the primary's fitted t0, z = A T (linear cases) or z = C (case 2). Saturated: u = ns after t_half, z = C_run. Grid 2.5 ns, bin centres.\n");
    for(auto& c : cs) fprintf(o, "# %s: %s\n", c.name.c_str(), c.unit.c_str());
    if(!missing.empty()) fprintf(o, "# saturated runs without a template for this receiver (no events):%s\n", missing.c_str());
    fprintf(o, "# u_ns"); for(auto& c : cs) fprintf(o, " %s err_%s", c.name.c_str(), c.name.c_str()); fprintf(o, "\n");
    for(size_t b = 0; b < U.size(); b++){ fprintf(o, "%.2f", U[b]); for(auto& c : cs) fprintf(o, " %g %.3g", c.c->v[b], c.c->e[b]); fprintf(o, "\n"); }
    fclose(o); nFiles++;
    // page
    TCanvas cv("cv", "", 1500, 700); cv.Divide(2, 1);
    for(int pad = 0; pad < 2; pad++){
      cv.cd(pad + 1); gPad->SetMargin(0.12, 0.03, 0.11, 0.12);
      std::vector<TGraph*> gs; std::vector<std::string> lab; double lo = 0, hi = 0;
      auto add = [&](const Col* c, double scale, Color_t col, int st, const std::string& l){ std::vector<double> x, y;
        for(size_t b = 0; b < U.size(); b++){ if(U[b] < -150 || U[b] > 800) continue; x.push_back(U[b]); y.push_back(c->v[b]*scale); lo = std::min(lo, y.back()); hi = std::max(hi, y.back()); }
        TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetLineColor(col); g->SetLineWidth(3); g->SetLineStyle(st); g->SetBit(kCanDelete); gs.push_back(g); lab.push_back(l); };
      if(pad == 0){
        if(mate){ add(&c1.px.at(r), 1000, kBlue+1, 2, "case 1 at A = 1000 ADC"); add(&c1.px.at(r), 1499, kBlue+1, 1, "case 1 at A = 1499 ADC"); if(c2.px.count(r)) add(&c2.px.at(r), 1, kRed+1, 1, "case 2 (A >= 1500 ADC)"); }
        else { add(&c3.px.at(r), 1000, kMagenta+1, 2, "case 3 at A = 1000 ADC"); add(&c3.px.at(r), 3000, kMagenta+1, 1, "case 3 at A = 3000 ADC"); }
      } else for(auto& c : cs) if(c.name.rfind("sat_run", 0) == 0){ const int run = c.name.back() - '0'; add(c.c, 1, FloorRunColour(run), 1, Form("floor run %d", run)); }
      TH1F* fr = new TH1F(Form("fr%d", pad), "", 10, -150, 800); fr->SetBit(kCanDelete); fr->SetMinimum(lo - 0.1*(hi-lo) - 1); fr->SetMaximum(hi + 0.3*(hi-lo) + 1);
      fr->GetXaxis()->SetTitle(pad == 0 ? "u = t - t0 [ns]" : "u = t - t_{half} [ns]"); fr->GetYaxis()->SetTitle("z = pedestal - raw [ADC]");
      fr->GetXaxis()->SetTitleSize(0.045); fr->GetYaxis()->SetTitleSize(0.045); fr->Draw("AXIS");
      TLegend* L = new TLegend(0.55, 0.68, 0.97, 0.87); L->SetBorderSize(0); L->SetFillStyle(0); L->SetTextSize(0.035); L->SetBit(kCanDelete);
      for(size_t i = 0; i < gs.size(); i++){ gs[i]->Draw("L"); L->AddEntry(gs[i], lab[i].c_str(), "l"); } L->Draw();
      Text(0.12, 0.94, Form("P%d from source P%d: %s", r, SOURCE, pad == 0 ? "UNSATURATED source" : "SATURATED source, per floor run"), 0.045);
      if(pad == 1 && !missing.empty()) Text(0.12, 0.89, Form("no events:%s", missing.c_str()), 0.035, kGray+2);
    }
    cv.SaveAs(Form("%s/P%d.png", outdir, r));
  }
  printf("maketemplatefiles: P%d, %d receiver files (+ .png) and P%d_primary.txt in %s/\n", SOURCE, nFiles, SOURCE, outdir);
}
