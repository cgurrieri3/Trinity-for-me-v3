// =====================================================================================
//  packweak.C  (crosstalkremoval/lowamp/weak100, new 2026-11-25)
//
//  Solves the weak-primary templates from buildweak.C's parts and writes them in the v1 library layout (library/ACCESS.md):
//    P<NNN>/mates_weak     TH2F, x = the v1 grid (2120 bins of 2.5 ns from u = -2500 ns), y = the 15 SIAB mates (labels "P<r>")
//    P<NNN>/quadrant_weak  TH2F, the 48 other quadrant pixels
//    (+ P<NNN>/mates_weak_err, quadrant_weak_err), "provenance" TNamed, "weakinfo" TTree
//  T = sum A z / sum A^2 per bin, error sqrt(sum A^2 (z - A T)^2) / sum A^2 = buildtemplates.C step 6 (Lin / Solve, :141-149),
//  z = receiver - reference (buildweak.C). Bins outside the kept u range [-500, +1500) ns and bins without entries are 0.
//  Split-half: parts of even workers vs odd workers (disjoint night groups): chi2/ndf of T_even - T_odd over the 15 mates in
//  u = -50..+300 ns (the v1 peak window, lowampplots.C FITLO/FITHI), bins with entries in both halves.
//  Peak per ADC (mates): mean over the 15 mates in the 10 ns window (4 bins) where the v1 mates_low mates-mean is largest in
//  -50..+300 ns (lowampplots.C's "at the v1 peak"), weak = sum sAz / sum sA2 over those bins and mates.
//  Pages WeakTemplates_<date>.pdf (one plot per page, ADC units, legends off the data) + weakinfo.txt + numbers.txt.
//
//  Usage: root -l -b -q packweak.C+'("out/build_nights20")'   (rootandexact.sif, run_packweak.sh)
// =====================================================================================
#include "../../library/CrosstalkTemplates.h"
#include <TFile.h>
#include <TH1D.h>
#include <TH2D.h>
#include <TH2F.h>
#include <TTree.h>
#include <TNamed.h>
#include <TCanvas.h>
#include <TGraphErrors.h>
#include <TGraph.h>
#include <TH1F.h>
#include <TLine.h>
#include <TLatex.h>
#include <TColor.h>
#include <TStyle.h>
#include <TSystem.h>
#include <TDatime.h>
#include <vector>
#include <string>
#include <map>
#include <fstream>
#include <sstream>
#include <cmath>
#include <cstdio>
#include <algorithm>

namespace pw {
  const int kPix = 256, kNRcv = 63, kNMates = 15;
  const double kU0 = -500, kU1 = 1500; const int kNW = 800;
  const int kB0 = (int)std::lround((kU0 - xtalk::kUMin)/xtalk::kDU);
  const double kPkLo = -50, kPkHi = 300;            // ns, v1 peak window (lowampplots.C FITLO/FITHI)
  const double kPreLo = -300, kPreHi = -50;         // ns, before the source (quadrant ringing check)
  const bool kVerbose = false;                      // switchable per-source cout diagnostics
  const char* kLib = "../../library/CrosstalkTemplates_v1.root";
  const char* kPhase1 = "../numbers.txt";   // Phase 1 (lowamp/lowampplots.C), not in git: lowamp.tar.zst of the home archive
  struct Sums { std::vector<double> sAz, sA2, sA2z2, sA3z, sA4, n; std::vector<int> rcv; double N = 0, SA = 0, SA2 = 0, noRef = 0, elig = 0;
    void Init(){ for(auto* v : {&sAz, &sA2, &sA2z2, &sA3z, &sA4, &n}) v->assign(kNRcv*kNW, 0); }
    bool Empty() const { return sAz.empty(); } };
  void Add(Sums& S, TDirectory* d){
    const char* nm[6] = {"sAz", "sA2", "sA2z2", "sA3z", "sA4", "n"}; std::vector<double>* v[6] = {&S.sAz, &S.sA2, &S.sA2z2, &S.sA3z, &S.sA4, &S.n};
    if(S.Empty()) S.Init();
    for(int q = 0; q < 6; q++){ TH2* h = (TH2*)d->Get(nm[q]); if(!h){ printf("missing %s\n", nm[q]); continue; }
      if(S.rcv.empty()) for(int r = 1; r <= kNRcv; r++) S.rcv.push_back(atoi(h->GetYaxis()->GetBinLabel(r) + 1));
      for(int r = 0; r < kNRcv; r++) for(int b = 0; b < kNW; b++) (*v[q])[r*kNW + b] += h->GetBinContent(b + 1, r + 1); delete h; }
    if(TH1* sc = (TH1*)d->Get("scalars")){ S.N += sc->GetBinContent(1); S.SA += sc->GetBinContent(2); S.SA2 += sc->GetBinContent(3); S.noRef += sc->GetBinContent(4); S.elig += sc->GetBinContent(5); delete sc; } }
  // T and its error per (receiver, kept bin)
  void Solve(const Sums& S, std::vector<double>& T, std::vector<double>& E){ T.assign(kNRcv*kNW, 0); E.assign(kNRcv*kNW, 0);
    for(int i = 0; i < kNRcv*kNW; i++){ if(S.sA2[i] <= 0) continue; const double t = S.sAz[i]/S.sA2[i]; T[i] = t;
      E[i] = std::sqrt(std::max(0.0, S.sA2z2[i] - 2*t*S.sA3z[i] + t*t*S.sA4[i]))/S.sA2[i]; } }
  inline double UofKept(int b){ return kU0 + (b + 0.5)*xtalk::kDU; }
  std::map<std::string, double> ReadNumbers(const char* f){ std::map<std::string, double> m; std::ifstream in(f); std::string k; double v; while(in >> k >> v) m[k] = v; return m; }

  // ---- pages ----
  TCanvas* gC = nullptr; std::string gPdf; int gPage = 0; int kInk, kInk2, kGrid, kC1, kC2, kC3, kC4;
  void Colours(){ kC1 = TColor::GetColor("#2a78d6"); kC2 = TColor::GetColor("#eb6834"); kC3 = TColor::GetColor("#1baf7a"); kC4 = TColor::GetColor("#eda100");
                  kInk = TColor::GetColor("#0b0b0b"); kInk2 = TColor::GetColor("#52514e"); kGrid = TColor::GetColor("#d9d8d4"); }
  double gSideY = 0.9;
  void NewPage(const char* title){ if(gPage++) gC->Print(gPdf.c_str()); gC->Clear(); gC->cd(); gC->SetRightMargin(0.30); gC->SetLeftMargin(0.11); gC->SetBottomMargin(0.11); gC->SetTopMargin(0.08);
    gC->SetGridy(0); gC->SetGridx(0); TLatex t; t.SetNDC(); t.SetTextSize(0.032); t.SetTextColor(kInk); t.DrawLatex(0.11, 0.95, title); gSideY = 0.88; }
  void Side(const char* s, int col = -1, double size = 0.026){ TLatex t; t.SetNDC(); t.SetTextSize(size); t.SetTextColor(col < 0 ? kInk2 : col); t.DrawLatex(0.715, gSideY, s); gSideY -= size*1.45; }
  TH1F* Frame(double x0, double x1, double y0, double y1, const char* xt, const char* yt){ TH1F* f = gC->DrawFrame(x0, y0, x1, y1); f->GetXaxis()->SetTitle(xt); f->GetYaxis()->SetTitle(yt);
    f->GetXaxis()->SetTitleSize(0.04); f->GetYaxis()->SetTitleSize(0.04); f->GetYaxis()->SetTitleOffset(1.25); f->GetXaxis()->SetLabelSize(0.035); f->GetYaxis()->SetLabelSize(0.035); return f; }
  void HLine(double x0, double x1, double y, int style = 1){ TLine l(x0, y, x1, y); l.SetLineColor(kGrid); l.SetLineStyle(style); l.DrawClone(); }
  void Range(const std::vector<TGraph*>& g, double x0, double x1, double& y0, double& y1){ y0 = 1e300; y1 = -1e300;
    for(auto* gr : g) for(int i = 0; i < gr->GetN(); i++){ const double x = gr->GetX()[i]; if(x < x0 || x > x1) continue; double e = 0; if(auto* ge = dynamic_cast<TGraphErrors*>(gr)) e = ge->GetEY()[i];
      y0 = std::min(y0, gr->GetY()[i] - e); y1 = std::max(y1, gr->GetY()[i] + e); }
    const double d = y1 - y0; y0 -= 0.08*d; y1 += 0.12*d; }
}

void packweak(const char* BUILD = "out/build_nights20", const char* OUTLIB = "CrosstalkTemplates_weak100.root", const char* DATE = "20261125")
{
  using namespace pw;
  gStyle->SetOptStat(0); gStyle->SetFrameLineColor(TColor::GetColor("#52514e")); Colours();
  // parts
  std::vector<std::string> parts; for(int w = 0; w < 64; w++){ TString p = TString::Format("%s/parts/w%02d/sums.root", BUILD, w); if(!gSystem->AccessPathName(p)) parts.push_back(p.Data()); }
  printf("packweak: %zu parts in %s\n", parts.size(), BUILD); if(parts.empty()) return;
  std::vector<TFile*> pf; for(auto& p : parts) pf.push_back(TFile::Open(p.c_str()));
  xtalk::Library lib; if(!lib.Open(kLib)) return;
  auto P1 = ReadNumbers(kPhase1);
  if(P1.empty()) printf("packweak: no Phase 1 numbers in %s - page 1 shows this build only\n", kPhase1);

  TFile out(OUTLIB, "RECREATE");
  TNamed prov("provenance", Form("lowamp/weak100 packweak.C %s: weak-primary templates (fitted A 100-240 ADC, dark quadrant, 44.0 V, Test tree, reference "
                                 "= outside-quadrant ring >= 4 subtracted per event), T = sum A z / sum A^2 (buildtemplates.C step 6), build %s (%zu parts); cases "
                                 "mates_weak (15 SIAB mates), quadrant_weak (48 quadrant pixels); 0 outside u = -500..+1500 ns", DATE, BUILD, parts.size()));
  prov.Write();
  int iSrc, iEv; double dMeanA, dPk, dPkE, dPkU, dV1Pk, dRatio, dQPk, dQPre, dChi2, dNoRef, dElig; int iNdf;
  TTree info("weakinfo", "per source: events used, mean A, mates-mean peak per ADC (weak, its error, u), v1 mates_low there, weak/v1, quadrant-mean weak at the v1 quadrant peak, quadrant-mean rms before the source, split-half chi2/ndf");
  info.Branch("source", &iSrc); info.Branch("events", &iEv); info.Branch("meanA", &dMeanA); info.Branch("mates_peak", &dPk); info.Branch("mates_peak_err", &dPkE); info.Branch("mates_peak_u", &dPkU);
  info.Branch("v1_mates_peak", &dV1Pk); info.Branch("ratio", &dRatio); info.Branch("quad_peak", &dQPk); info.Branch("quad_pre_rms", &dQPre); info.Branch("split_chi2", &dChi2); info.Branch("split_ndf", &iNdf);
  info.Branch("no_reference", &dNoRef); info.Branch("eligible", &dElig);
  FILE* ti = fopen("weakinfo.txt", "w");
  fprintf(ti, "# packweak.C %s, build %s: source events meanA_ADC mates_peak_perADC err u_ns v1_mates_low_peak_perADC weak/v1 quad_peak_perADC quad_pre_rms_perADC split_chi2 split_ndf no_reference eligible\n", DATE, BUILD);
  FILE* tn = fopen("numbers.txt", "w");

  // per source, kept for the pages
  std::vector<double> vMA(kPix, NAN), vPk(kPix, NAN), vPkE(kPix, NAN), vV1(kPix, NAN), vEv(kPix, 0), vChi(kPix, NAN), vQPre(kPix, NAN), vQPk(kPix, NAN);
  std::map<int, std::vector<double>> keepT, keepE; std::map<int, std::vector<int>> keepR;     // pixels shown on pages
  const std::vector<int> show = {157, 181, 44, 16};
  for(int s = 0; s < kPix; s++){
    Sums All, Ev, Od;
    for(size_t w = 0; w < pf.size(); w++){ TDirectory* d = pf[w] ? (TDirectory*)pf[w]->Get(Form("P%03d", s)) : nullptr; if(!d) continue;
      // parts are named wNN; the worker number decides the half
      const int wn = atoi(parts[w].substr(parts[w].find("/w") + 2, 2).c_str()); Add(All, d); Add(wn % 2 ? Od : Ev, d); }
    if(All.Empty() || All.N <= 0){ printf("P%d: no events\n", s); continue; }
    std::vector<double> T, E, Te, Ee, To, Eo; Solve(All, T, E); Solve(Ev, Te, Ee); Solve(Od, To, Eo);
    // write the two cases on the full v1 grid
    TDirectory* d = out.mkdir(Form("P%03d", s)); d->cd();
    auto write = [&](const char* nm, int r0, int nr, const std::vector<double>& V){
      TH2F h(nm, Form("P%d %s (weak primaries 100-240 ADC), per ADC of A", s, nm), xtalk::kNBins, xtalk::kUMin, xtalk::kUMin + xtalk::kNBins*xtalk::kDU, nr, -0.5, nr - 0.5);
      for(int i = 0; i < nr; i++){ h.GetYaxis()->SetBinLabel(i + 1, Form("P%d", All.rcv[r0 + i])); for(int b = 0; b < kNW; b++) h.SetBinContent(kB0 + b + 1, i + 1, V[(r0 + i)*kNW + b]); }
      h.Write(); };
    write("mates_weak", 0, kNMates, T); write("quadrant_weak", kNMates, kNRcv - kNMates, T);
    write("mates_weak_err", 0, kNMates, E); write("quadrant_weak_err", kNMates, kNRcv - kNMates, E);
    // v1 mates_low mates-mean peak window
    const xtalk::SourceCase* v1m = lib.Get(s, xtalk::kMatesLow); const xtalk::SourceCase* v1q = lib.Get(s, xtalk::kQuadrant);
    double best = -1e300; int bBest = -1;
    if(v1m) for(int m = (int)std::ceil(kPkLo/10); m <= (int)std::floor(kPkHi/10); m++){ double sum = 0; int k = 0;
      const int b0 = (int)std::floor((10.0*m - 5 + 0.01 - xtalk::kUMin)/xtalk::kDU);
      for(int i = 0; i < kNMates; i++){ const int row = v1m->Row(All.rcv[i]); if(row < 0) continue; for(int b = b0; b < b0 + 4; b++){ sum += v1m->T[row][b]; k++; } }
      if(k && sum/k > best){ best = sum/k; bBest = b0; } }
    double qBest = -1e300; int qb = -1;   // v1 quadrant-mean peak window
    if(v1q) for(int m = (int)std::ceil(kPkLo/10); m <= (int)std::floor(kPkHi/10); m++){ double sum = 0; int k = 0;
      const int b0 = (int)std::floor((10.0*m - 5 + 0.01 - xtalk::kUMin)/xtalk::kDU);
      for(int i = kNMates; i < kNRcv; i++){ const int row = v1q->Row(All.rcv[i]); if(row < 0) continue; for(int b = b0; b < b0 + 4; b++){ sum += v1q->T[row][b]; k++; } }
      if(k && sum/k > qBest){ qBest = sum/k; qb = b0; } }
    double pk = NAN, pkE = NAN, qpk = NAN;
    if(bBest >= 0){ double a = 0, c = 0, v = 0; for(int i = 0; i < kNMates; i++) for(int b = bBest - kB0; b < bBest - kB0 + 4; b++){ const int j = i*kNW + b; a += All.sAz[j]; c += All.sA2[j]; }
      if(c > 0){ pk = a/c; for(int i = 0; i < kNMates; i++) for(int b = bBest - kB0; b < bBest - kB0 + 4; b++){ const int j = i*kNW + b; v += All.sA2z2[j] - 2*pk*All.sA3z[j] + pk*pk*All.sA4[j]; } pkE = std::sqrt(std::max(0.0, v))/c; } }
    if(qb >= 0){ double a = 0, c = 0; for(int i = kNMates; i < kNRcv; i++) for(int b = qb - kB0; b < qb - kB0 + 4; b++){ const int j = i*kNW + b; a += All.sAz[j]; c += All.sA2[j]; } if(c > 0) qpk = a/c; }
    // quadrant-mean before the source (rms over 10 ns windows in -300..-50 ns)
    double qs = 0; int qn = 0;
    for(int m = (int)std::ceil(kPreLo/10); m <= (int)std::floor(kPreHi/10); m++){ const int b0 = (int)std::floor((10.0*m - 5 + 0.01 - kU0)/xtalk::kDU); double a = 0, c = 0;
      for(int i = kNMates; i < kNRcv; i++) for(int b = b0; b < b0 + 4; b++){ a += All.sAz[i*kNW + b]; c += All.sA2[i*kNW + b]; } if(c > 0){ qs += (a/c)*(a/c); qn++; } }
    // split-half chi2 over the mates in the peak window
    double chi = 0; int ndf = 0;
    for(int i = 0; i < kNMates; i++) for(int b = 0; b < kNW; b++){ const double u = UofKept(b); if(u < kPkLo || u > kPkHi) continue; const int j = i*kNW + b;
      if(Ev.sA2[j] <= 0 || Od.sA2[j] <= 0) continue; const double e2 = Ee[j]*Ee[j] + Eo[j]*Eo[j]; if(e2 <= 0) continue; chi += (Te[j] - To[j])*(Te[j] - To[j])/e2; ndf++; }
    iSrc = s; iEv = (int)All.N; dMeanA = All.SA/All.N; dPk = pk; dPkE = pkE; dPkU = bBest >= 0 ? xtalk::kUMin + (bBest + 2)*xtalk::kDU : NAN; dV1Pk = best; dRatio = pk/best;
    dQPk = qpk; dQPre = qn ? std::sqrt(qs/qn) : NAN; dChi2 = chi; iNdf = ndf; dNoRef = All.noRef; dElig = All.elig; info.Fill();
    fprintf(ti, "%d %d %.2f %.6f %.6f %.1f %.6f %.4f %.6f %.6f %.1f %d %.0f %.0f\n", s, iEv, dMeanA, pk, pkE, dPkU, best, dRatio, qpk, dQPre, chi, ndf, dNoRef, dElig);
    if(kVerbose) printf("P%d: %d events, mean A %.1f, mates peak %.4f +- %.4f per ADC at %+.0f ns (v1 %.4f, ratio %.3f), split chi2/ndf %.1f/%d\n", s, iEv, dMeanA, pk, pkE, dPkU, best, dRatio, chi, ndf);
    vMA[s] = dMeanA; vPk[s] = pk; vPkE[s] = pkE; vV1[s] = best; vEv[s] = All.N; vChi[s] = ndf ? chi/ndf : NAN; vQPre[s] = dQPre; vQPk[s] = qpk;
    if(std::find(show.begin(), show.end(), s) != show.end()){ keepT[s] = T; keepE[s] = E; keepR[s] = All.rcv;
      fprintf(tn, "P%d_weak_events %d\nP%d_weak_meanA_ADC %.2f\nP%d_weak_mates_peak_perADC %.6f\nP%d_weak_mates_peak_err %.6f\nP%d_weak_mates_peak_u_ns %.1f\nP%d_v1_mates_low_peak_perADC %.6f\nP%d_weak_over_v1 %.4f\nP%d_weak_split_chi2_ndf %.3f\n",
              s, iEv, s, dMeanA, s, pk, s, pkE, s, dPkU, s, best, s, dRatio, s, ndf ? chi/ndf : NAN); }
  }
  out.cd(); info.Write(); out.Close(); fclose(ti);
  for(auto* f : pf) if(f){ f->Close(); delete f; }

  // ---- summary numbers ----
  std::vector<double> rr, cc, ee; for(int s = 0; s < kPix; s++){ if(std::isfinite(vPk[s]/vV1[s])) rr.push_back(vPk[s]/vV1[s]); if(std::isfinite(vChi[s])) cc.push_back(vChi[s]); ee.push_back(vEv[s]); }
  auto q = [](std::vector<double> v, double f)->double{ if(v.empty()) return NAN; std::sort(v.begin(), v.end()); return v[std::min(v.size() - 1, (size_t)(f*(v.size() - 1) + 0.5))]; };
  fprintf(tn, "all_weak_over_v1_median %.4f\nall_weak_over_v1_p16 %.4f\nall_weak_over_v1_p84 %.4f\nall_split_chi2ndf_median %.3f\nall_split_chi2ndf_max %.3f\nall_events_min %.0f\nall_events_median %.0f\nall_events_max %.0f\n",
          q(rr, 0.5), q(rr, 0.16), q(rr, 0.84), q(cc, 0.5), q(cc, 1.0), q(ee, 0.0), q(ee, 0.5), q(ee, 1.0));
  fclose(tn);

  // ---- pages ----
  gPdf = Form("WeakTemplates_%s.pdf", DATE); gC = new TCanvas("c", "c", 1100, 700); gC->Print((gPdf + "[").c_str());
  // 1. closure against Phase 1 (4 pixels)
  { NewPage(P1.empty() ? "SIAB mates crosstalk per ADC at the v1 peak, this build (no Phase 1 numbers)"
                       : "Closure: SIAB mates crosstalk per ADC at the v1 peak, this build vs Phase 1 (same 20 nights)");
    TGraphErrors* gw = new TGraphErrors(); TGraph* g1 = new TGraph(); TGraph* g2 = new TGraph(); int i = 0;
    for(int s : show){ gw->SetPoint(i, i, vPk[s]); gw->SetPointError(i, 0, vPkE[s]);
      g1->SetPoint(i, i - 0.15, P1[Form("P%d_real_100_200_mates_minus_ref_peak_perADC", s)]); g2->SetPoint(i, i + 0.15, P1[Form("P%d_real_200_240_mates_minus_ref_peak_perADC", s)]); i++; }
    TH1F* f = Frame(-0.6, 3.6, 0, 0.06, "source pixel (P157, P181, P44, P16)", "SIAB mates crosstalk at the v1 peak (per ADC of A)"); f->GetXaxis()->SetLabelSize(0);
    { TLatex t; t.SetTextSize(0.032); t.SetTextAlign(21); t.SetTextColor(kInk); for(int k = 0; k < 4; k++) t.DrawLatex(k, 0.054, Form("P%d", show[k])); }
    gw->SetMarkerStyle(20); gw->SetMarkerColor(kC1); gw->SetLineColor(kC1); gw->Draw("P same");
    if(!P1.empty()){ g1->SetMarkerStyle(24); g1->SetMarkerColor(kC2); g1->Draw("P same"); g2->SetMarkerStyle(25); g2->SetMarkerColor(kC3); g2->Draw("P same"); }
    Side("filled: this build, 100-240 ADC,", kC1); Side("  #Sigma A z / #Sigma A^{2} (v1 estimator)", kC1);
    if(!P1.empty()){ Side("open circle: Phase 1, 100-200 ADC", kC2); Side("open square: Phase 1, 200-240 ADC", kC3); Side("Phase 1: mean estimator #Sigma z / #Sigma A,", -1); Side("  mates - reference (lowampplots.C)", -1);
      Side("reference subtracted in both", -1); }
    else { Side("reference subtracted", -1); Side("no Phase 1 numbers (../numbers.txt)", -1); } }
  // 2-5. P157, P181, P44, P16: mates-mean weak template vs v1 mates_low mates-mean
  for(int s : show){ if(!keepT.count(s)) continue;
    NewPage(Form("P%d: SIAB mates mean template, weak primaries (100-240 ADC) vs v1 mates_low", s));
    const xtalk::SourceCase* v1m = lib.Get(s, xtalk::kMatesLow);
    TGraphErrors* gw = new TGraphErrors(); TGraph* gv = new TGraph(); int n = 0;
    for(int m = -30; m <= 60; m++){ const int b0 = (int)std::floor((10.0*m - 5 + 0.01 - kU0)/xtalk::kDU); double a = 0, e2 = 0, v = 0; int k = 0;
      for(int i = 0; i < kNMates; i++) for(int b = b0; b < b0 + 4; b++){ a += keepT[s][i*kNW + b]; e2 += pow(keepE[s][i*kNW + b], 2); k++;
        const int row = v1m ? v1m->Row(keepR[s][i]) : -1; if(row >= 0) v += v1m->T[row][kB0 + b]; }
      gw->SetPoint(n, 10.0*m, a/k); gw->SetPointError(n, 0, std::sqrt(e2)/k); gv->SetPoint(n, 10.0*m, v/k); n++; }
    double y0, y1; Range({gw, gv}, -300, 600, y0, y1); Frame(-300, 600, y0, y1, "u = t - t_{0} (ns)", "SIAB mates mean template (per ADC of A)"); HLine(-300, 600, 0);
    gv->SetLineColor(kInk2); gv->SetLineStyle(2); gv->SetLineWidth(2); gv->Draw("L same"); gw->SetMarkerStyle(20); gw->SetMarkerSize(0.6); gw->SetMarkerColor(kC1); gw->SetLineColor(kC1); gw->Draw("P same");
    Side("points: weak template (this build),", kC1); Side("  10 ns windows, mean of 15 mates", kC1); Side("dashed: v1 mates_low (A < 1500 ADC)", kInk2);
    Side(Form("events %.0f, mean A %.0f ADC", vEv[s], vMA[s]), -1); Side(Form("peak: weak %.4f, v1 %.4f per ADC", vPk[s], vV1[s]), -1); Side(Form("weak / v1 = %.3f", vPk[s]/vV1[s]), -1); }
  // 6. P157: the 15 mates one by one (weak template, 10 ns windows) - first 8 on this page as lines
  // 7. per pixel: peak per ADC weak and weak/v1
  { NewPage("All 256 source pixels: SIAB mates crosstalk at the v1 peak, weak template / v1 mates_low");
    TGraphErrors* g = new TGraphErrors(); int n = 0; for(int s = 0; s < kPix; s++) if(std::isfinite(vPk[s]/vV1[s])){ g->SetPoint(n, s, vPk[s]/vV1[s]); g->SetPointError(n, 0, vPkE[s]/vV1[s]); n++; }
    double y0, y1; Range({g}, -1, 256, y0, y1); y0 = std::min(y0, 0.0); Frame(-2, 257, y0, y1, "source pixel", "weak / v1 mates_low at the v1 peak"); HLine(-2, 257, 0);
    g->SetMarkerStyle(20); g->SetMarkerSize(0.5); g->SetMarkerColor(kC1); g->SetLineColor(kC1); g->Draw("P same");
    Side("each point: one source pixel,", -1); Side("mean of its 15 mates in the 10 ns", -1); Side("window of the v1 mates_low peak", -1);
    Side(Form("median %.3f (16-84 %%: %.3f-%.3f)", q(rr, 0.5), q(rr, 0.16), q(rr, 0.84)), -1); Side("1 = v1 linear extrapolation", -1); }
  { NewPage("All 256 source pixels: weak-primary events used per source (20 nights)");
    TGraph* g = new TGraph(); for(int s = 0; s < kPix; s++) g->SetPoint(g->GetN(), s, vEv[s]);
    double y0, y1; Range({g}, -1, 256, y0, y1); Frame(-2, 257, 0, y1, "source pixel", "events used (fitted A 100-240 ADC)");
    g->SetMarkerStyle(20); g->SetMarkerSize(0.5); g->SetMarkerColor(kC1); g->Draw("P same");
    Side(Form("min %.0f, median %.0f, max %.0f", q(ee, 0), q(ee, 0.5), q(ee, 1)), -1); }
  { NewPage("Split-half check: chi2/ndf of T(even workers) - T(odd workers), 15 mates, u = -50..+300 ns");
    TGraph* g = new TGraph(); for(int s = 0; s < kPix; s++) if(std::isfinite(vChi[s])) g->SetPoint(g->GetN(), s, vChi[s]);
    double y0, y1; Range({g}, -1, 256, y0, y1); Frame(-2, 257, 0, std::max(2.0, y1), "source pixel", "#chi^{2}/ndf (two disjoint night groups)"); HLine(-2, 257, 1, 2);
    g->SetMarkerStyle(20); g->SetMarkerSize(0.5); g->SetMarkerColor(kC1); g->Draw("P same");
    Side(Form("median %.2f, max %.2f", q(cc, 0.5), q(cc, 1.0)), -1); Side("dashed: 1 (consistent within errors)", -1); Side("bins: 2.5 ns x 15 mates (~2100)", -1); }
  { NewPage("Quadrant pixels: weak quadrant-mean at the v1 quadrant peak vs its rms before the source (-300..-50 ns)");
    TGraph* g = new TGraph(); for(int s = 0; s < kPix; s++) if(std::isfinite(vQPk[s]) && std::isfinite(vQPre[s])) g->SetPoint(g->GetN(), vQPre[s], vQPk[s]);
    double y0, y1; Range({g}, -1, 1, y0, y1); double x1 = 0; for(int i = 0; i < g->GetN(); i++) x1 = std::max(x1, g->GetX()[i]);
    Frame(0, 1.15*x1, std::min(y0, 0.0), y1, "quadrant-mean rms before the source (per ADC)", "quadrant-mean at the v1 quadrant peak (per ADC)"); HLine(0, 1.15*x1, 0);
    TLine d(0, 0, 1.15*x1, 1.15*x1); d.SetLineColor(kGrid); d.SetLineStyle(2); d.DrawClone();
    g->SetMarkerStyle(20); g->SetMarkerSize(0.5); g->SetMarkerColor(kC2); g->Draw("P same");
    Side("each point: one source pixel", -1); Side("dashed: peak = pre-source rms", -1); Side("Phase 1: a quadrant-wide ~140 ns", -1); Side("ringing also before the source", -1); Side("(README.txt RESULTS 4.)", -1); }
  gC->Print(gPdf.c_str()); gC->Print((gPdf + "]").c_str());
  printf("packweak: wrote %s, weakinfo.txt, numbers.txt, %s\n", OUTLIB, gPdf.c_str());
}
