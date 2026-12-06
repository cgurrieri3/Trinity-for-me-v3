// =====================================================================================
//  compareInjection.C  (crosstalkremoval/lowamp/weak100, new 2026-11-25)
//
//  Injection test with weak primaries (model copy model/, AS_WEAKADC) against the last run of the frozen model 1201fe87 on the SAME
//  injections. Rows are paired by (label, class, slot); pix, A_true and t_true must agree (the injections are drawn from the host run
//  without weak primaries, model/allsignal/injection/injectAllSignal.C), else the pair is counted as a mismatch and left out.
//  Columns (injections.txt '#' legend): 6 A_true, 21 A_before, 23 A_after, 25 A_diff, 34 primary_inj, 40 KS0, 42 KS1, 51 xt_inj_rms_mates,
//  52 left_rms_mates, 53 xt_inj_rms_quad, 54 left_rms_quad, 59 flags1.
//  Pages per class (M, Q, U, P), one plot per page, legends off the data:
//    1 median A_diff / A_true per A_true bin (doubling bins from 10 ADC), last run vs weak run, error = 1.2533 rms/sqrt(n) of the median
//    2 the same for A_after / A_true
//    3 paired change (A_diff,weak - A_diff,last) / A_true per injection, with the bin medians
//    4 K_S change made by the injection, KS1 - KS0 (p's SIAB), bin medians, both runs
//    5 collateral: left_rms / xt_inj_rms in p's mates (0 = the injected crosstalk removed and nothing else changed), bin medians
//  Dotted lines at 100 / 240 ADC (weak floor / AS_PRIMADC) and at the run's own floor (arg FLOOR) when it is not 100.
//  Text: compare_numbers.txt (every number on the pages).
//
//  Usage: root -l -b -q compareInjection.C+'("<last injections.txt>","<weak injections.txt>","<out stem>","<title tag>",FLOOR)'
// =====================================================================================
#include <TCanvas.h>
#include <TGraphErrors.h>
#include <TGraph.h>
#include <TH1F.h>
#include <TLine.h>
#include <TLatex.h>
#include <TColor.h>
#include <TStyle.h>
#include <TAxis.h>
#include <vector>
#include <string>
#include <map>
#include <fstream>
#include <sstream>
#include <cmath>
#include <cstdio>
#include <algorithm>

namespace ci {
  struct Row { std::string label; char cls; int pix, slot, prim; double A, t, Abef, Aaft, Adif, KS0, KS1, xm, lm, xq, lq; std::string flags; };
  bool Parse(const std::string& l, Row& r){ std::istringstream ss(l); std::vector<std::string> v; std::string x; while(ss >> x) v.push_back(x); if(v.size() < 59) return false;
    auto d = [&](int c){ return atof(v[c - 1].c_str()); };
    r.label = v[0]; r.cls = v[1][0]; r.pix = atoi(v[2].c_str()); r.A = d(6); r.t = d(7); r.slot = atoi(v[14].c_str()); r.Abef = d(21); r.Aaft = d(23); r.Adif = d(25);
    r.prim = atoi(v[33].c_str()); r.KS0 = d(40); r.KS1 = d(42); r.xm = d(51); r.lm = d(52); r.xq = d(53); r.lq = d(54); r.flags = v[58]; return true; }
  std::map<std::string, Row> Read(const char* f, int& n){ std::map<std::string, Row> m; std::ifstream in(f); std::string l; n = 0;
    while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; Row r; if(!Parse(l, r)) continue; m[r.label + " " + r.cls + " " + std::to_string(r.slot)] = r; n++; } return m; }
  const int kNB = 10; double kEdge[kNB + 1];
  int BinOf(double A){ for(int k = 0; k < kNB; k++) if(A >= kEdge[k] && A < kEdge[k + 1]) return k; return -1; }
  double Median(std::vector<double> v){ if(v.empty()) return NAN; std::sort(v.begin(), v.end()); const size_t n = v.size(); return n % 2 ? v[n/2] : 0.5*(v[n/2 - 1] + v[n/2]); }
  double MedErr(const std::vector<double>& v){ if(v.size() < 2) return NAN; double m = 0, q = 0; for(double x : v) m += x; m /= v.size(); for(double x : v) q += (x - m)*(x - m); return 1.2533*std::sqrt(q/(v.size() - 1))/std::sqrt(v.size()); }
  TCanvas* gC = nullptr; std::string gPdf, gTitle; int gPage = 0; double gSideY = 0.88; int kInk, kInk2, kGrid, kOld, kNew; FILE* gNum = nullptr;
  void NewPage(const std::string& t){ if(gPage++) gC->Print(gPdf.c_str()); gC->Clear(); gC->cd(); gC->SetRightMargin(0.30); gC->SetLeftMargin(0.11); gC->SetBottomMargin(0.11); gC->SetTopMargin(0.08); gC->SetLogx(1);
    gTitle = t; gSideY = 0.88; }   // title drawn in Frame(): DrawFrame clears the pad (2026-11-30, backup .bak20261130_pretitle)
  void Side(const std::string& s, int col = -1){ TLatex t; t.SetNDC(); t.SetTextSize(0.026); t.SetTextColor(col < 0 ? kInk2 : col); t.DrawLatex(0.715, gSideY, s.c_str()); gSideY -= 0.038; }
  TH1F* Frame(double y0, double y1, const char* yt){ TH1F* f = gC->DrawFrame(9.5, y0, 8000, y1); TLatex x; x.SetNDC(); x.SetTextSize(0.0235); x.SetTextColor(kInk); x.DrawLatex(0.02, 0.955, gTitle.c_str()); f->GetXaxis()->SetTitle("A_{true} (ADC)"); f->GetYaxis()->SetTitle(yt);
    f->GetXaxis()->SetTitleSize(0.04); f->GetYaxis()->SetTitleSize(0.04); f->GetYaxis()->SetTitleOffset(1.25); f->GetXaxis()->SetTitleOffset(1.25); f->GetXaxis()->SetLabelSize(0.035); f->GetYaxis()->SetLabelSize(0.035); f->GetXaxis()->SetMoreLogLabels(); return f; }
  void Lines(double y0, double y1, double yRef, double floorADC){ TLine l; l.SetLineColor(kGrid); l.SetLineStyle(1); l.DrawLine(9.5, yRef, 8000, yRef); l.SetLineStyle(3);
    l.DrawLine(100, y0, 100, y1); l.DrawLine(240, y0, 240, y1); if(floorADC > 0 && std::fabs(floorADC - 100) > 1e-6) l.DrawLine(floorADC, y0, floorADC, y1); }
}

void compareInjection(const char* OLD, const char* NEW, const char* STEM, const char* TAG, double FLOOR = 100)
{
  using namespace ci;
  gStyle->SetOptStat(0); gStyle->SetFrameLineColor(TColor::GetColor("#52514e"));
  kInk = TColor::GetColor("#0b0b0b"); kInk2 = TColor::GetColor("#52514e"); kGrid = TColor::GetColor("#a9a8a4"); kOld = TColor::GetColor("#52514e"); kNew = TColor::GetColor("#2a78d6");
  for(int k = 0; k <= kNB; k++) kEdge[k] = 10*pow(2.0, k);
  int nO, nN; auto O = Read(OLD, nO); auto N = Read(NEW, nN);
  gPdf = std::string(STEM) + ".pdf"; gNum = fopen((std::string(STEM) + "_numbers.txt").c_str(), "w");
  fprintf(gNum, "# compareInjection.C last %s (%d rows) weak %s (%d rows), tag %s, floor %g ADC\n", OLD, nO, NEW, nN, TAG, FLOOR);
  // pair
  std::vector<std::pair<Row, Row>> P; int nMiss = 0, nOnlyOld = 0, nOnlyNew = 0;
  for(auto& o : O){ auto it = N.find(o.first); if(it == N.end()){ nOnlyOld++; continue; } const Row& a = o.second; const Row& b = it->second;
    if(a.pix != b.pix || std::fabs(a.A - b.A) > 1e-3 || std::fabs(a.t - b.t) > 1e-3){ nMiss++; continue; } P.push_back({a, b}); }
  for(auto& n : N) if(!O.count(n.first)) nOnlyNew++;
  fprintf(gNum, "pairs %zu mismatched %d only_last %d only_weak %d\n", P.size(), nMiss, nOnlyOld, nOnlyNew);
  printf("compareInjection: %zu pairs, %d mismatched (pix/A/t differ), %d only in the last run, %d only in the weak run\n", P.size(), nMiss, nOnlyOld, nOnlyNew);
  gC = new TCanvas("c", "c", 1100, 700); gC->Print((gPdf + "[").c_str());
  const char* clsName[4] = {"M: SIAB mate of a primary", "Q: quadrant pixel (SIAB without primaries)", "U: untouched quadrant", "P: on top of a primary"}; const char cls[4] = {'M', 'Q', 'U', 'P'};
  for(int ic = 0; ic < 4; ic++){ const char k = cls[ic];
    std::vector<std::vector<double>> dO(kNB), dN(kNB), aO(kNB), aN(kNB), ch(kNB), kO(kNB), kN(kNB), cO(kNB), cN(kNB); std::vector<int> nPrimNew(kNB, 0), nRows(kNB, 0);
    TGraph* sc = new TGraph();
    for(auto& pr : P){ const Row& a = pr.first; const Row& b = pr.second; if(a.cls != k) continue; const int bin = BinOf(a.A); if(bin < 0) continue;
      nRows[bin]++; nPrimNew[bin] += b.prim;
      dO[bin].push_back(a.Adif/a.A); dN[bin].push_back(b.Adif/b.A); aO[bin].push_back(a.Aaft/a.A); aN[bin].push_back(b.Aaft/b.A);
      ch[bin].push_back((b.Adif - a.Adif)/a.A); sc->SetPoint(sc->GetN(), a.A, (b.Adif - a.Adif)/a.A);
      if(std::isfinite(a.KS0) && std::isfinite(a.KS1)) kO[bin].push_back(a.KS1 - a.KS0); if(std::isfinite(b.KS0) && std::isfinite(b.KS1)) kN[bin].push_back(b.KS1 - b.KS0);
      if(a.xm > 0) cO[bin].push_back(a.lm/a.xm); if(b.xm > 0) cN[bin].push_back(b.lm/b.xm); }
    auto curve = [&](const std::vector<std::vector<double>>& v, double shift){ TGraphErrors* g = new TGraphErrors();
      for(int bn = 0; bn < kNB; bn++){ if(v[bn].size() < 3) continue; const double x = std::sqrt(kEdge[bn]*kEdge[bn + 1])*shift; g->SetPoint(g->GetN(), x, Median(v[bn])); g->SetPointError(g->GetN() - 1, 0, MedErr(v[bn])); } return g; };
    auto range = [&](std::vector<TGraphErrors*> g, double& y0, double& y1, double lo, double hi){ y0 = 1e300; y1 = -1e300;
      for(auto* x : g) for(int i = 0; i < x->GetN(); i++){ y0 = std::min(y0, x->GetY()[i] - x->GetEY()[i]); y1 = std::max(y1, x->GetY()[i] + x->GetEY()[i]); }
      y0 = std::min(y0, lo); y1 = std::max(y1, hi); const double d = y1 - y0; y0 -= 0.08*d; y1 += 0.10*d; };
    auto draw2 = [&](TGraphErrors* go, TGraphErrors* gn){ go->SetMarkerStyle(24); go->SetMarkerColor(kOld); go->SetLineColor(kOld); go->Draw("P same"); gn->SetMarkerStyle(20); gn->SetMarkerColor(kNew); gn->SetLineColor(kNew); gn->Draw("P same"); };
    auto key = [&](){ Side("open grey: last run (1201fe87,", kOld); Side("  primaries >= 240 ADC)", kOld); Side(Form("filled blue: weak primaries >= %g ADC", FLOOR), kNew); Side("  (weak templates for y_{raw} < 240)", kNew);
      Side("same injections, paired", -1); Side("dotted: 100 and 240 ADC", -1); };
    // 1, 2
    for(int which = 0; which < 2; which++){ TGraphErrors* go = curve(which ? aO : dO, 0.97); TGraphErrors* gn = curve(which ? aN : dN, 1.03);
      double y0, y1; range({go, gn}, y0, y1, 0.9, 1.05);
      NewPage(Form("%s [%s]: median %s / A_{true}", clsName[ic], TAG, which ? "A_{after}" : "A_{diff}")); Frame(y0, y1, which ? "median A_{after} / A_{true}" : "median A_{diff} / A_{true}"); Lines(y0, y1, 1, FLOOR); draw2(go, gn); key();
      Side(which ? "after = injected corrected trace" : "diff = host corrected - injected corrected", -1); Side("error = 1.25 rms / #sqrt{n} (median)", -1);
      for(int bn = 0; bn < kNB; bn++) if(nRows[bn]) fprintf(gNum, "%c %s bin %.0f_%.0f n %d old %.4f err %.4f weak %.4f err %.4f\n", k, which ? "after_over_true" : "diff_over_true", kEdge[bn], kEdge[bn + 1], nRows[bn],
                                                     Median(which ? aO[bn] : dO[bn]), MedErr(which ? aO[bn] : dO[bn]), Median(which ? aN[bn] : dN[bn]), MedErr(which ? aN[bn] : dN[bn])); }
    // 3 paired change
    { TGraphErrors* gm = curve(ch, 1.0); double y0, y1; range({gm}, y0, y1, -0.02, 0.02);
      for(int i = 0; i < sc->GetN(); i++){ y0 = std::min(y0, std::max(-0.3, sc->GetY()[i])); y1 = std::max(y1, std::min(0.3, sc->GetY()[i])); }
      NewPage(Form("%s [%s]: paired change of A_{diff} per injection, (weak - last) / A_{true}", clsName[ic], TAG)); Frame(y0, y1, "(A_{diff,weak} - A_{diff,last}) / A_{true}"); Lines(y0, y1, 0, FLOOR);
      sc->SetMarkerStyle(20); sc->SetMarkerSize(0.35); sc->SetMarkerColor(TColor::GetColor("#9fc3ee")); sc->Draw("P same"); gm->SetMarkerStyle(20); gm->SetMarkerColor(kNew); gm->SetLineColor(kNew); gm->Draw("P same");
      Side("light dots: one injection each", -1); Side("blue: bin medians", kNew); Side("> 0: the weak run keeps more of p", -1); Side("dotted: 100 and 240 ADC", -1);
      for(int bn = 0; bn < kNB; bn++) if(nRows[bn]) fprintf(gNum, "%c paired_change bin %.0f_%.0f n %d median %.4f err %.4f p_primary_in_weak_run %d\n", k, kEdge[bn], kEdge[bn + 1], nRows[bn], Median(ch[bn]), MedErr(ch[bn]), nPrimNew[bn]); }
    // 4 K_S change
    { TGraphErrors* go = curve(kO, 0.97); TGraphErrors* gn = curve(kN, 1.03); if(go->GetN() + gn->GetN() > 0){ double y0, y1; range({go, gn}, y0, y1, -0.02, 0.02);
        NewPage(Form("%s [%s]: K_{S} change made by the injection (p's SIAB), median KS1 - KS0", clsName[ic], TAG)); Frame(y0, y1, "median K_{S,injected} - K_{S,host}"); Lines(y0, y1, 0, FLOOR); draw2(go, gn); key();
        for(int bn = 0; bn < kNB; bn++) if(nRows[bn]) fprintf(gNum, "%c KS_change bin %.0f_%.0f n_old %zu old %.4f n_weak %zu weak %.4f\n", k, kEdge[bn], kEdge[bn + 1], kO[bn].size(), Median(kO[bn]), kN[bn].size(), Median(kN[bn])); } }
    // 5 collateral
    { TGraphErrors* go = curve(cO, 0.97); TGraphErrors* gn = curve(cN, 1.03); double y0, y1; range({go, gn}, y0, y1, 0, 1.0);
      NewPage(Form("%s [%s]: collateral in p's SIAB mates, median left rms / injected crosstalk rms", clsName[ic], TAG)); Frame(y0, y1, "median left_rms / xt_inj_rms (mates)"); Lines(y0, y1, 0, FLOOR); draw2(go, gn); key();
      Side("0 = injected crosstalk removed,", -1); Side("  nothing else changed; 1 = not removed", -1);
      for(int bn = 0; bn < kNB; bn++) if(nRows[bn]) fprintf(gNum, "%c collateral_mates bin %.0f_%.0f old %.4f weak %.4f\n", k, kEdge[bn], kEdge[bn + 1], Median(cO[bn]), Median(cN[bn])); }
  }
  gC->Print(gPdf.c_str()); gC->Print((gPdf + "]").c_str()); fclose(gNum);
  printf("compareInjection: wrote %s and %s_numbers.txt\n", gPdf.c_str(), STEM);
}
