// =====================================================================================
//  paircorrelation.C  (crosstalkremoval, new 2026-11-03)
//
//  One receiving pixel against the primary amplitude, all events in one panel. Your request: "the correlation plot with
//  all events in one panel, with 156 as crosstalk and 157 as primary".
//  Reads the per-event table of linearity.C (linearity<source>.txt): A = the primary's pedestal-subtracted amplitude, and
//  z<receiver>_at_dstar = the receiver's pedestal-subtracted signal (pedestal - trace) at the primary's peak + d* samples.
//  Every channel was pedestal-subtracted first (mean of samples 150-219) by linearity.C.
//  Draws the events, the mean in 250 ADC bins of A, and three fits: through the origin (proportional), a line with an
//  intercept, and a parabola. Prints the numbers.
//  AMIN_ADC, AMAX_ADC (2026-11-03, your request "two separate plots, primary amps < 1500 and > 1500 ADC"): only events with
//  AMIN_ADC <= A < AMAX_ADC are plotted and fitted; the x axis is zoomed to that range and the file name carries it.
//  Defaults keep every event and the old file name.
//  Also reads pixeloverlays.C's correlation<j>_all256_events.txt (2026-11-03): any receiver, at its own delay d (column
//  zNNN_at_dD), e.g. P201 at +8 samples.
//  COMPARE (2026-11-03, your request "put the correlation plots together so that unsaturated is grey and saturated is
//  light green dots"): a second table, e.g. the saturated build events (linearity157sat_build/linearity157.txt). Its
//  events are drawn on the same axes as light green dots with their mean (dark green), in the same A range, NOT fitted:
//  the bin means and fits stay those of the first table. The line fit turns orange so it is not mistaken for them.
//  The file name ends in "_unsat_and_sat". "" (default) = no second table, output unchanged.
//  FLOORRUNS (2026-11-04, your request "for the correlation plots add color based on how many railed bins there are"):
//  a list "file event floor_run" (floor run = the saturated source's samples at the ADC floor, from the scan's
//  saturation.txt; run_correlations_floorrun.sh writes it). Every event of either table found in it is drawn in its
//  floor run's colour (floorruncolours.h, light green = 1 sample ... dark green = 4) instead of grey / light green, and
//  each floor run gets its mean (diamond, same colour) and a legend line in a second legend on the right. Fits, bin
//  means and the overall saturated mean (now black) are unchanged. The file name ends in "_byfloorrun", so the plain
//  plots are kept. "" (default) = output unchanged (checked byte-identical 2026-11-04).
//  Usage (rootandexact.sif): root -l -b -q 'paircorrelation.C("linearity157/linearity157.txt",157,156,"linearity157")'
//                            root -l -b -q 'paircorrelation.C("linearity157/linearity157.txt",157,156,"linearity157",0,1500)'
// =====================================================================================
#include <TCanvas.h>
#include <TGraph.h>
#include <TGraphErrors.h>
#include <TProfile.h>
#include <TH1F.h>
#include <TF1.h>
#include <TLegend.h>
#include <TLatex.h>
#include <TGaxis.h>
#include <TLine.h>
#include <TStyle.h>
#include <TColor.h>
#include <TSystem.h>
#include <TString.h>
#include "floorruncolours.h"
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <set>
#include <map>
#include <algorithm>
#include <cmath>
#include <cstdio>

// XTALK_FASTMARKERS (Phase 4, 2026-11-04; unset = unchanged): event points drawn as small square dots (marker style 7)
// instead of filled circles (style 20). ROOT's batch PNG renderer (libASImage) needs ~350x longer for filled circles:
// 256 panels x 1959 events took > 45 min for one page. run_allpixels.sh sets it for the all-pixel batch.
inline int PointStyle(){ static const int s = gSystem->Getenv("XTALK_FASTMARKERS") ? 7 : 20; return s; }

// one table: the primary amplitude A and the receiver's signal (its z<RECEIVER>_at_* column), events with AMIN <= A < AMAX;
// keys = "file event" of each event (for FLOORRUNS)
void ReadPairTable(const char* table, int RECEIVER, double AMIN_ADC, double AMAX_ADC,
                   std::vector<double>& A, std::vector<double>& Z, std::set<std::string>& nights, int& dstar,
                   std::vector<std::string>& keys)
{
  std::ifstream in(table); std::string l; int colA = -1, colZ = -1, colNight = -1, colFile = -1, colEvent = -1;
  while(std::getline(in, l)){
    if(l.rfind("# image", 0) == 0){
      std::istringstream is(l.substr(2)); std::string w; int i = 0;
      const std::string pre = Form("z%d_at_", RECEIVER);
      while(is >> w){ if(w == "A_ADC") colA = i; if(w == "night") colNight = i; if(w == "file") colFile = i; if(w == "event") colEvent = i;
        if(w.rfind(pre, 0) == 0){ colZ = i; const std::string suf = w.substr(pre.size()); if(suf != "dstar" && suf.size() > 1 && suf[0] == 'd') dstar = atoi(suf.c_str()+1); }
        i++; }
      continue;
    }
    if(dstar < 0 && l.find("d* = +") != std::string::npos) sscanf(l.c_str() + l.find("d* = +") + 6, "%d", &dstar);
    if(l.empty() || l[0] == '#') continue;
    std::istringstream is(l); std::vector<std::string> w; std::string s; while(is >> s) w.push_back(s);
    if(colA < 0 || colZ < 0 || (int)w.size() <= std::max(colA, colZ) || w[colZ] == "nan") continue;
    const double a = atof(w[colA].c_str()); if(a < AMIN_ADC || a >= AMAX_ADC) continue;
    A.push_back(a); Z.push_back(atof(w[colZ].c_str())); nights.insert(w[colNight]);
    keys.push_back(colFile >= 0 && colEvent >= 0 ? w[colFile] + " " + w[colEvent] : "");
  }
}

// FLOORRUNS: "file event floor_run" per line ('#' = comment) -> map "file event" -> floor run
std::map<std::string, int> ReadFloorRuns(const char* list)
{
  std::map<std::string, int> runOf; std::ifstream in(list); std::string l;
  while(std::getline(in, l)){
    if(l.empty() || l[0] == '#') continue;
    std::istringstream is(l); std::string file, event; int run;
    if(is >> file >> event >> run) runOf[file + " " + event] = run;
  }
  return runOf;
}

// the events of one floor run (FLOORRUNS)
struct FloorRunGroup { std::vector<double> A, Z; };

// mean of v and its error of the mean
void MeanAndError(const std::vector<double>& v, double& mean, double& err, double& rms)
{
  mean = 0; for(double x : v) mean += x; mean /= v.size();
  double ss = 0; for(double x : v) ss += (x - mean)*(x - mean);
  rms = v.size() > 1 ? sqrt(ss/(v.size() - 1)) : 0; err = rms/sqrt((double)v.size());
}

void paircorrelation(const char* table = "linearity157/linearity157.txt", int SOURCE = 157, int RECEIVER = 156, const char* outdir = "linearity157",
                     double AMIN_ADC = 0, double AMAX_ADC = 1e9, const char* COMPARE = "", const char* FLOORRUNS = "")
{
  const double kADCperPE = 24.1;
  const bool ranged = AMIN_ADC > 0 || AMAX_ADC < 1e8;
  const double xlo = AMIN_ADC > 0 ? AMIN_ADC : 0, xhi = AMAX_ADC < 4000 ? AMAX_ADC : 4000;   // x axis, ADC
  const double kAmpMax = xhi;
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0);
  std::vector<double> A, Z; std::set<std::string> nights; int dstar = -1; std::vector<std::string> keys;
  ReadPairTable(table, RECEIVER, AMIN_ADC, AMAX_ADC, A, Z, nights, dstar, keys);
  std::vector<double> cA, cZ; std::set<std::string> cNights; int cD = -1; std::vector<std::string> cKeys;      // COMPARE: drawn, not fitted
  const bool compare = COMPARE && COMPARE[0];
  if(compare) ReadPairTable(COMPARE, RECEIVER, AMIN_ADC, AMAX_ADC, cA, cZ, cNights, cD, cKeys);
  if(A.size() < 4){ printf("no P%d column or too few events in %s\n", RECEIVER, table); return; }
  const int n = A.size();

  // ---- FLOORRUNS: events found in the list are coloured by floor run; the rest are drawn as before ----
  const bool byRun = FLOORRUNS && FLOORRUNS[0];
  std::map<int, FloorRunGroup> runs;                            // floor run -> its events (from either table)
  std::vector<double> gA = A, gZ = Z, lA = cA, lZ = cZ;         // the rest: grey (first table), light green (second)
  if(byRun){
    const std::map<std::string, int> runOf = ReadFloorRuns(FLOORRUNS);
    auto split = [&](const std::vector<double>& a, const std::vector<double>& z, const std::vector<std::string>& k,
                     std::vector<double>& restA, std::vector<double>& restZ){
      restA.clear(); restZ.clear(); int found = 0;
      for(size_t i = 0; i < a.size(); i++){
        auto it = runOf.find(k[i]);
        if(it == runOf.end()){ restA.push_back(a[i]); restZ.push_back(z[i]); continue; }
        runs[it->second].A.push_back(a[i]); runs[it->second].Z.push_back(z[i]); found++;
      }
      return found;
    };
    const int f1 = split(A, Z, keys, gA, gZ);
    const int f2 = compare ? split(cA, cZ, cKeys, lA, lZ) : 0;
    printf("  FLOORRUNS %s (%zu entries): first table %d of %d events have a floor run, second table %d of %zu\n",
           FLOORRUNS, runOf.size(), f1, n, f2, cA.size());
  }

  // ---- fits, every point with the scatter about the origin line as its error ----
  double sxx = 0, sxy = 0; for(int i = 0; i < n; i++){ sxx += A[i]*A[i]; sxy += A[i]*Z[i]; }
  double ss = 0; for(int i = 0; i < n; i++) ss += pow(Z[i] - sxy/sxx*A[i], 2);
  const double sig = sqrt(ss/(n-1));
  TGraphErrors ge(n); for(int i = 0; i < n; i++){ ge.SetPoint(i, A[i], Z[i]); ge.SetPointError(i, 0, sig); }
  TF1 fo("fo", "[0]*x", 0, kAmpMax), fl("fl", "[0]+[1]*x", 0, kAmpMax), fq("fq", "[0]+[1]*x+[2]*x*x", 0, kAmpMax);
  ge.Fit(&fo, "QN0"); ge.Fit(&fl, "QN0"); ge.Fit(&fq, "QN0");
  const double r = ge.GetCorrelationFactor();
  printf("P%d (crosstalk, at P%d's peak + %d samples) vs P%d amplitude: %d events, %zu nights, r = %.3f\n", RECEIVER, SOURCE, dstar, SOURCE, n, nights.size(), r);
  printf("  through origin: %.4f +- %.4f A (chi2/ndf %.2f); line: %.1f +- %.1f ADC + %.4f +- %.4f A (chi2/ndf %.2f); parabola curvature %.2e +- %.2e /ADC (chi2/ndf %.2f); scatter %.1f ADC\n",
         fo.GetParameter(0), fo.GetParError(0), fo.GetChisquare()/fo.GetNDF(), fl.GetParameter(0), fl.GetParError(0), fl.GetParameter(1), fl.GetParError(1),
         fl.GetChisquare()/fl.GetNDF(), fq.GetParameter(2), fq.GetParError(2), fq.GetChisquare()/fq.GetNDF(), sig);

  // ---- the plot ----
  TCanvas c("c", "pair", 1300, 1000); c.SetMargin(0.11, 0.09, 0.10, 0.12);
  double zlo = std::min(0.0, *std::min_element(Z.begin(), Z.end())), zhi = *std::max_element(Z.begin(), Z.end());
  for(double v : cZ){ zlo = std::min(zlo, v); zhi = std::max(zhi, v); }
  const double ytop = zhi + (byRun ? 0.65 : 0.35)*(zhi - zlo);   // FLOORRUNS: room for the two legends above the points
  TH1F fr("fr", "", 10, xlo, kAmpMax); fr.SetMinimum(zlo - 0.05*(zhi - zlo)); fr.SetMaximum(ytop);
  fr.GetXaxis()->SetTitle(Form("P%d (primary) amplitude A [ADC], pedestal-subtracted", SOURCE));
  fr.GetYaxis()->SetTitle(Form("P%d (crosstalk) at P%d's peak + %d ns [ADC]", RECEIVER, SOURCE, 10*dstar));
  fr.GetXaxis()->SetTitleSize(0.035); fr.GetYaxis()->SetTitleSize(0.033); fr.GetYaxis()->SetTitleOffset(1.3); fr.Draw("AXIS");
  TGaxis top(xlo, ytop, kAmpMax, ytop, xlo/kADCperPE, kAmpMax/kADCperPE, 510, "-"); top.SetTitle(Form("P%d amplitude [PE]", SOURCE)); top.SetLabelFont(42); top.SetTitleFont(42);
  top.SetLabelSize(0.033); top.SetTitleSize(0.033); top.SetTitleOffset(1.1); top.Draw();
  TGaxis right(kAmpMax, fr.GetMinimum(), kAmpMax, ytop, fr.GetMinimum()/kADCperPE, ytop/kADCperPE, 510, "+L"); right.SetTitle(Form("P%d signal [PE]", RECEIVER));
  right.SetLabelFont(42); right.SetTitleFont(42); right.SetLabelSize(0.033); right.SetTitleSize(0.033); right.SetTitleOffset(1.0); right.Draw();
  TLine zero(xlo, 0, kAmpMax, 0); zero.SetLineColor(kGray+1); zero.SetLineStyle(2); zero.Draw();
  TGraph g(gA.size(), gA.data(), gZ.data()); g.SetMarkerStyle(PointStyle()); g.SetMarkerSize(0.8); g.SetMarkerColor(kGray+2); if(!gA.empty()) g.Draw("P");
  TProfile prof("prof", "", ranged ? 10 : 15, ranged ? xlo : 250, kAmpMax); for(int i = 0; i < n; i++) prof.Fill(A[i], Z[i]);
  prof.SetMarkerStyle(21); prof.SetMarkerSize(1.2); prof.SetMarkerColor(kRed+1); prof.SetLineColor(kRed+1); prof.SetLineWidth(2); prof.Draw("E1 SAME");
  fo.SetLineColor(kBlue+1); fo.SetLineWidth(2); fo.Draw("SAME");
  fl.SetLineColor(compare ? kOrange+7 : kGreen+2); fl.SetLineWidth(2); fl.SetLineStyle(2); fl.Draw("SAME");
  fq.SetLineColor(kMagenta+1); fq.SetLineWidth(3); fq.SetLineStyle(3); fq.Draw("SAME");
  TLegend L(0.13, 0.66, 0.66, 0.87); L.SetBorderSize(0); L.SetFillStyle(0); L.SetTextSize(0.027);
  if(byRun){ L.SetX1NDC(0.12); L.SetX2NDC(0.55); L.SetTextSize(0.024); }
  L.AddEntry(&g, Form("%s%d events, %zu nights; correlation r = %.3f", compare ? "unsaturated: " : "", n, nights.size(), r), gA.empty() ? "" : "p");
  L.AddEntry(&prof, Form("mean in %.0f ADC bins of A (error of the mean)", (kAmpMax - (ranged ? xlo : 250))/(ranged ? 10 : 15)), "lp");
  L.AddEntry(&fo, Form("through origin: %.4f #pm %.4f A", fo.GetParameter(0), fo.GetParError(0)), "l");
  L.AddEntry(&fl, Form("line: %.0f #pm %.0f ADC + %.4f #pm %.4f A", fl.GetParameter(0), fl.GetParError(0), fl.GetParameter(1), fl.GetParError(1)), "l");
  L.AddEntry(&fq, Form("parabola: curvature %.2e #pm %.2e /ADC", fq.GetParameter(2), fq.GetParError(2)), "l");
  // FLOORRUNS: second legend, right, for the floor-run colours
  TLegend R(0.12, 0.40, 0.62, 0.66); R.SetBorderSize(0); R.SetFillStyle(0); R.SetTextSize(0.022);
  if(byRun) R.SetHeader(Form("%s colour = P%d's samples at the ADC floor", compare ? "saturated (not fitted):" : "", SOURCE));
  // COMPARE: the second table's events as light green dots at their A, with their mean (not fitted)
  TGraph gc(cA.size()); TGraphErrors gm(1);
  if(compare && !cA.empty()){
    if(!lA.empty()){                                            // FLOORRUNS: only the events without a floor run
      gc = TGraph(lA.size(), lA.data(), lZ.data());
      gc.SetMarkerStyle(PointStyle()); gc.SetMarkerSize(0.8); gc.SetMarkerColor(TColor::GetColor("#90EE90")); gc.Draw("P");   // CSS "lightgreen"
    }
    double mx = 0, mz = 0, sz = 0; for(size_t i = 0; i < cA.size(); i++){ mx += cA[i]; mz += cZ[i]; } mx /= cA.size(); mz /= cA.size();
    for(double v : cZ) sz += (v - mz)*(v - mz); sz = cA.size() > 1 ? sqrt(sz/(cA.size() - 1)) : 0;
    gm.SetPoint(0, mx, mz); gm.SetPointError(0, 0, sz/sqrt((double)cA.size()));
    const Color_t meanCol = byRun ? kBlack : kGreen+3;           // FLOORRUNS: black, the greens are the floor runs
    gm.SetMarkerStyle(byRun ? 29 : 33); gm.SetMarkerSize(byRun ? 2.6 : 2.2); gm.SetMarkerColor(meanCol); gm.SetLineColor(meanCol); gm.SetLineWidth(2);
    if(!byRun){
      gm.Draw("P");
      L.AddEntry(&gc, Form("saturated: %zu events, %zu nights, P%d at +%d ns (not fitted)", cA.size(), cNights.size(), RECEIVER, 10*cD), "p");
      L.AddEntry(&gm, Form("saturated mean: %.0f #pm %.0f ADC (%.1f PE), rms %.0f ADC", mz, sz/sqrt((double)cA.size()), mz/kADCperPE, sz), "p");
      L.SetY1NDC(0.58);
    } else if(!lA.empty())
      R.AddEntry(&gc, Form("no floor run found: %zu events", lA.size()), "p");
    printf("  COMPARE %s: %zu events, P%d at +%d samples: mean %.1f +- %.1f ADC (rms %.1f) at mean A %.0f ADC\n", COMPARE, cA.size(), RECEIVER, cD, mz, sz/sqrt((double)cA.size()), sz, mx);
  }
  // FLOORRUNS: each floor run's events in its colour, light (short run) drawn first; then each run's mean (diamond). The
  // saturated A are all ~3745 ADC, so the diamonds would sit on top of each other: they are drawn in a row of steps just
  // LEFT of the coloured points (x shifted only, 3% of the axis per step, legend says so); their y is the mean.
  double minRunA = 1e9; for(auto& kv : runs) for(double a : kv.second.A) minRunA = std::min(minRunA, a);
  const double dxMean = 0.03*(kAmpMax - xlo);
  std::vector<TGraph*> runPts; std::vector<TGraphErrors*> runMean; std::vector<TGraph*> runRing;
  for(auto& kv : runs){
    const int run = kv.first; const FloorRunGroup& G = kv.second; const int col = FloorRunColour(run);
    TGraph* gp = new TGraph(G.A.size(), G.A.data(), G.Z.data()); gp->SetMarkerStyle(PointStyle()); gp->SetMarkerSize(0.8); gp->SetMarkerColor(col); gp->Draw("P");
    runPts.push_back(gp);
    double ma, ea, ra, mz, ez, rz; MeanAndError(G.A, ma, ea, ra); MeanAndError(G.Z, mz, ez, rz);
    R.AddEntry(gp, Form("%d sample%s: %zu events, mean %.0f #pm %.0f ADC (%.1f PE)", run, run == 1 ? "" : "s", G.A.size(), mz, ez, mz/kADCperPE), "p");
    printf("  floor run %d: %zu events, P%d mean %.1f +- %.1f ADC (%.2f PE, rms %.1f) at mean A %.0f ADC; mean z/A %.4f\n",
           run, G.A.size(), RECEIVER, mz, ez, mz/kADCperPE, rz, ma, mz/ma);
    TGraphErrors* gme = new TGraphErrors(1); gme->SetPoint(0, minRunA - dxMean*(runs.size() - runMean.size()), mz); gme->SetPointError(0, 0, ez);
    gme->SetMarkerStyle(33); gme->SetMarkerSize(2.6); gme->SetMarkerColor(col); gme->SetLineColor(col); gme->SetLineWidth(2);
    runMean.push_back(gme);
    TGraph* ring = new TGraph(1); ring->SetPoint(0, minRunA - dxMean*(runs.size() - runRing.size()), mz); ring->SetMarkerStyle(27); ring->SetMarkerSize(2.6); ring->SetMarkerColor(kBlack);
    runRing.push_back(ring);
  }
  for(size_t i = 0; i < runMean.size(); i++){ runMean[i]->Draw("P"); runRing[i]->Draw("P"); }
  if(byRun && !runMean.empty()) R.AddEntry(runMean.back(), "diamonds: each floor run's mean (error of the mean), drawn left of the points", "p");
  if(byRun && compare && !cA.empty()){
    gm.Draw("P");
    R.AddEntry(&gm, Form("all %zu saturated (%zu nights): %.0f #pm %.0f ADC (%.1f PE), rms %.0f", cA.size(), cNights.size(), gm.GetY()[0], gm.GetEY()[0],
                         gm.GetY()[0]/kADCperPE, gm.GetEY()[0]*sqrt((double)cA.size())), "p");
  }
  if(byRun){
    L.SetY1NDC(0.87 - 0.036*L.GetNRows());                       // fit legend top left, floor-run legend under it
    R.SetY2NDC(L.GetY1NDC() - 0.01); R.SetY1NDC(R.GetY2NDC() - 0.034*(R.GetNRows() + 1)); R.Draw();
  }
  L.Draw();
  TLatex t; t.SetNDC(); t.SetTextSize(0.024); t.SetTextFont(42);
  if(compare && byRun) t.DrawLatex(0.02, 0.965, Form("P%d vs P%d: unsaturated grey (P%d at +%d ns), saturated coloured by floor run (at +%d ns); pedestal = samples 150-219",
                                                     RECEIVER, SOURCE, RECEIVER, 10*dstar, 10*cD));
  else if(byRun) t.DrawLatex(0.02, 0.965, Form("Crosstalk P%d vs saturated primary P%d, colour = floor run; pedestal = samples 150-219; P%d at P%d's peak + %d ns",
                                               RECEIVER, SOURCE, RECEIVER, SOURCE, 10*dstar));
  else if(compare) t.DrawLatex(0.02, 0.965, Form("P%d vs P%d: unsaturated (grey, P%d at +%d ns), saturated (light green, at +%d ns); pedestal = mean of samples 150-219",
                                            RECEIVER, SOURCE, RECEIVER, 10*dstar, 10*cD));
  else
  t.DrawLatex(0.02, 0.965, Form("Crosstalk P%d vs primary P%d: both pedestal-subtracted first (mean of samples 150-219); P%d read at P%d's peak + %d ns",
                                RECEIVER, SOURCE, RECEIVER, SOURCE, 10*dstar));
  const TString tail = TString(compare ? "_unsat_and_sat" : "") + (byRun ? "_byfloorrun" : "");
  gSystem->mkdir(outdir, kTRUE);
  if(ranged){
    TLatex rl; rl.SetNDC(); rl.SetTextSize(0.03); rl.SetTextFont(62); rl.SetTextColor(kRed+1);
    const double rly = byRun ? std::min(L.GetY1NDC(), R.GetY1NDC()) - 0.04 : 0.60;
    rl.DrawLatex(0.13, rly, AMIN_ADC > 0 ? Form("only events with A #geq %.0f ADC (%.0f PE)", AMIN_ADC, AMIN_ADC/kADCperPE)
                                         : Form("only events with A < %.0f ADC (%.0f PE)", AMAX_ADC, AMAX_ADC/kADCperPE));
    c.SaveAs(TString::Format("%s/correlation_P%d_vs_P%d_A%s%.0fADC%s.png", outdir, RECEIVER, SOURCE, AMIN_ADC > 0 ? "above" : "below", AMIN_ADC > 0 ? AMIN_ADC : AMAX_ADC, tail.Data()));
  } else
    c.SaveAs(TString::Format("%s/correlation_P%d_vs_P%d%s.png", outdir, RECEIVER, SOURCE, tail.Data()));
  for(auto* p : runPts) delete p; for(auto* p : runMean) delete p; for(auto* p : runRing) delete p;
}
