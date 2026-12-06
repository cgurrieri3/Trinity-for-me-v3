// =====================================================================================
//  MakeStep5Figures.C  (crosstalkremoval/multiprimary/Writeup; Opus, 2026-11-10; plan shimmying-beaming-squirrel step 5)
//
//  The numbers, tables and plots of Part II of MultiSourceCrosstalk.tex: the +-1-sample shift delta, the quadrant factor K_Q
//  and the noise profiles, on the re-run of 9 November 2026 (pages_v4 = the result, code 79841f8b), compared with the Friday run
//  (pages/, the same 3,178 events). Everything in ADC (Friday's PE columns x 24.1, the factor the Friday code divided by).
//  Inputs:  ../pages_v4/primaryM/index.txt + event_*/summary.txt   (ADC; header token 1 = "#", so data column k = header word k+1)
//           ../pages/primaryM/index.txt                            (Friday, PE; the same columns 1-30)
//           ../noise/noise_table.txt (sigma_p = col 4), ../noise/NoiseProfiles.root (noise_pNNN)
//  Outputs: figures/numbers5.tex (\defs), figures/tab5_*.tex, figures/fig5_*.png. Nothing typed by hand.
//  Figure 2 noise (grey): per event, the mean over the same pixels of rho_noise = rms about 0 of 76 values drawn for each pixel
//    (76 = the samples in -50..+700 ns), from (MODE 0) the pixel's measured noise profile, or (MODE 1) a Gaussian of the same
//    sigma_p. TRandom3 seed 20261110. Both are written (fig5_rms.pdf / fig5_rms_gauss.pdf).
//    2026-11-10 YOUR CHOICE (DECISIONS 60): "events own noise since the before and after are from that event apples to apples" ->
//    Figure 2 = MODE 2 (grey = the event's own mean sigma_i, fig5_rms_own.png); the tables' grey rows use it too (profiles in brackets).
//  Run by make_writeup.sh step 5 (cwd = Writeup/).
// =====================================================================================
#include <TCanvas.h>
#include <TPad.h>
#include <TH1F.h>
#include <TGraph.h>
#include <TLine.h>
#include <TLatex.h>
#include <TStyle.h>
#include <TSystem.h>
#include <TString.h>
#include <TAxis.h>
#include <TFile.h>
#include <TRandom3.h>
#include <fstream>
#include <sstream>
#include <vector>
#include <map>
#include <string>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace s5 {
  const std::string MP = "..";
  const double g = 24.1;                                     // fit2primary.h kADCperPE: the Friday code printed ADC/24.1
  const char* Word[6] = {"Zero", "One", "Two", "Three", "Four", "Five"};
  const int Col[6] = {kBlack, kBlack, kAzure+2, kGreen+2, kOrange+7, kMagenta+1};
  std::vector<std::pair<std::string, std::string>> defs;
  void Def(const std::string& k, const std::string& v){ for(auto& d : defs) if(d.first == k){ d.second = v; return; } defs.push_back({k, v}); }
  void DefI(const std::string& k, long v){ Def(k, Form("%ld", v)); }
  void DefF(const std::string& k, double v, int p){ Def(k, std::isfinite(v) ? std::string(Form("%.*f", p, v)) : std::string("--")); }
  std::string Big(long v){ std::string s = Form("%ld", v), o; int n = s.size(); for(int i = 0; i < n; i++){ o += s[i]; if((n - i - 1) % 3 == 0 && i < n - 1) o += "{,}"; } return o; }
  std::vector<std::string> Split(const std::string& l){ std::istringstream ss(l); std::vector<std::string> w; std::string x; while(ss >> x) w.push_back(x); return w; }
  double D(const std::string& s){ return (s == "nan" || s == "-nan") ? NAN : atof(s.c_str()); }
  double Median(std::vector<double> v){ v.erase(std::remove_if(v.begin(), v.end(), [](double x){ return !std::isfinite(x); }), v.end()); if(v.empty()) return NAN; std::sort(v.begin(), v.end()); const size_t n = v.size(); return n % 2 ? v[n/2] : 0.5*(v[n/2-1] + v[n/2]); }
  double Quant(std::vector<double> v, double q){ v.erase(std::remove_if(v.begin(), v.end(), [](double x){ return !std::isfinite(x); }), v.end()); if(v.empty()) return NAN; std::sort(v.begin(), v.end()); const double pos = q*(v.size() - 1); const size_t i = (size_t)pos; const double f = pos - i; return i + 1 < v.size() ? v[i]*(1 - f) + v[i+1]*f : v[i]; }
  struct Ev { std::string label; int N = 0, conv = 0, nXO = 0, dS = 0, dSb = 0, dQ = 0, dQb = 0, primSat = 0, nKpix = 0, rounds = 0;
    double K = NAN, sB = NAN, sA = NAN, sN = NAN, qB = NAN, qA = NAN, qN = NAN, KQ = NAN, sum = NAN, KSd[3] = {NAN, NAN, NAN}, chS[3] = {NAN, NAN, NAN}, KQd[3] = {NAN, NAN, NAN}, chQ[3] = {NAN, NAN, NAN}, contS = NAN, contQ = NAN, qAeq6 = NAN;
    // Friday (pages/, x g) for the same label
    bool fri = false; double fK = NAN, fsA = NAN, fqA = NAN, fsB = NAN, fqB = NAN; int fconv = 0;
    std::vector<int> sPix, qPix;   // the SIAB-without-source and quadrant pixels in the rms means (corrected, readable)
    double nzS[2] = {NAN, NAN}, nzQ[2] = {NAN, NAN}, spS = NAN, spQ = NAN; };
  std::vector<Ev> Read(int M){ std::vector<Ev> v; std::ifstream in(MP + Form("/pages_v4/primary%d/index.txt", M)); std::string l;
    while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; auto w = Split(l); if(w.size() < 53) continue; Ev e; e.label = w[1]; e.N = atoi(w[5].c_str()); e.primSat = atoi(w[6].c_str());
      e.K = D(w[8]); e.nKpix = atoi(w[10].c_str()); e.rounds = atoi(w[11].c_str()); e.conv = atoi(w[12].c_str()); e.sB = D(w[13]); e.sA = D(w[14]); e.sN = D(w[15]); e.qB = D(w[16]); e.qA = D(w[17]); e.qN = D(w[18]);
      e.nXO = atoi(w[22].c_str()); e.KQ = D(w[24]); e.qAeq6 = NAN; e.sum = D(w[27]); e.dS = atoi(w[30].c_str()); e.dSb = atoi(w[31].c_str());
      for(int d = 0; d < 3; d++){ e.KSd[d] = D(w[32 + d]); e.chS[d] = D(w[35 + d]); e.KQd[d] = D(w[43 + d]); e.chQ[d] = D(w[46 + d]); }
      e.contS = D(w[38]); e.dQ = atoi(w[41].c_str()); e.dQb = atoi(w[42].c_str()); e.contQ = D(w[49]); v.push_back(e); }
    // Friday
    std::map<std::string, size_t> at; for(size_t i = 0; i < v.size(); i++) at[v[i].label] = i;
    std::ifstream fi(MP + Form("/pages/primary%d/index.txt", M));
    while(std::getline(fi, l)){ if(l.empty() || l[0] == '#') continue; auto w = Split(l); if(w.size() < 30) continue; auto it = at.find(w[1]); if(it == at.end()) continue; Ev& e = v[it->second];
      e.fri = true; e.fK = D(w[8]); e.fconv = atoi(w[12].c_str()); e.fsB = g*D(w[13]); e.fsA = g*D(w[14]); e.fqB = g*D(w[16]); e.fqA = g*D(w[17]); }
    // the pixel sets of the rms means: summary.txt per-pixel rows (class SIAB / quadrant, corrected > 0, rms finite) = applytemplatesNsource.C's mean()
    for(Ev& e : v){ std::ifstream s(MP + Form("/pages_v4/primary%d/event_%s/summary.txt", M, e.label.c_str())); bool pp = false;
      while(std::getline(s, l)){ if(l.rfind("# per pixel:", 0) == 0){ pp = true; continue; } if(!pp || l.empty() || l[0] == '#') continue; auto w = Split(l); if(w.size() < 9) continue;
        if(atoi(w[2].c_str()) <= 0 || !std::isfinite(D(w[5]))) continue; if(w[1] == "SIAB") e.sPix.push_back(atoi(w[0].c_str())); else if(w[1] == "quadrant") e.qPix.push_back(atoi(w[0].c_str())); } }
    return v; }
  void Strip(TCanvas& c, double y0, const std::vector<std::pair<std::string, int>>& items, double size = 0.42){
    c.cd(); TPad* p = new TPad(Form("strip%.3f", y0), "", 0, y0, 1, 1); p->SetBit(kCanDelete); p->Draw(); p->cd();
    double x = 0.01; for(auto& it : items){ TLatex* t = new TLatex(x, 0.35, it.first.c_str()); t->SetNDC(); t->SetTextSize(size); t->SetTextColor(it.second); t->SetTextFont(42); t->SetBit(kCanDelete); t->Draw(); x += 0.012 + 0.0105*it.first.size()*size/0.42; } }
  TH1F* Frame(const char* n, double x0, double x1, double y0, double y1, const char* xt, const char* yt){
    TH1F* f = new TH1F(n, "", 10, x0, x1); f->SetDirectory(0); f->SetBit(kCanDelete); f->SetMinimum(y0); f->SetMaximum(y1); f->SetStats(0);
    f->GetXaxis()->SetTitle(xt); f->GetYaxis()->SetTitle(yt); f->GetXaxis()->SetTitleSize(0.05); f->GetYaxis()->SetTitleSize(0.05);
    f->GetXaxis()->SetLabelSize(0.045); f->GetYaxis()->SetLabelSize(0.045); f->GetYaxis()->SetTitleOffset(1.2); f->Draw("AXIS"); return f; }
  void Title(const char* s, double size = 0.055){ TLatex* t = new TLatex(0.14, 0.94, s); t->SetNDC(); t->SetTextSize(size); t->SetTextFont(62); t->SetBit(kCanDelete); t->Draw(); }
  TH1F* H(const char* n, int nb, double lo, double hi, int col, int w = 3, int style = 1){ TH1F* h = new TH1F(n, "", nb, lo, hi); h->SetDirectory(0); h->SetBit(kCanDelete); h->SetLineColor(col); h->SetLineWidth(w); h->SetLineStyle(style); return h; }
  void Fill(TH1F* h, double x){ if(!std::isfinite(x)) return; const double lo = h->GetXaxis()->GetXmin(), hi = h->GetXaxis()->GetXmax(); h->Fill(std::max(lo + 1e-9, std::min(hi - 1e-9*(hi - lo), x))); }
}

void MakeStep5Figures()
{
  using namespace s5;
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gSystem->mkdir("figures", kTRUE);   // PNG figures: exact canvas, no PDF page margins
  std::vector<Ev> ev[6]; long tot = 0, nFri = 0; for(int M = 2; M <= 5; M++){ ev[M] = Read(M); tot += ev[M].size(); for(auto& e : ev[M]) nFri += e.fri; printf("pages_v4/primary%d: %zu events\n", M, ev[M].size()); }
  DefI("VEvAll", tot); Def("VEvAllBig", Big(tot)); DefI("VEvFri", nFri);
  // noise: sigma_p and the profiles
  std::vector<double> sigp(256, NAN); { std::ifstream in(MP + "/noise/noise_table.txt"); std::string l; while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; auto w = Split(l); if(w.size() >= 4) sigp[atoi(w[0].c_str())] = D(w[3]); } }
  { std::vector<double> s; for(double x : sigp) if(std::isfinite(x)) s.push_back(x); DefF("NzSigMed", Median(s), 1); DefF("NzSigMin", *std::min_element(s.begin(), s.end()), 1); DefF("NzSigMax", *std::max_element(s.begin(), s.end()), 1); DefI("NzPix", s.size()); }
  TFile fp((MP + "/noise/NoiseProfiles.root").c_str()); std::vector<TH1F*> prof(256, nullptr); for(int p = 0; p < 256; p++) prof[p] = (TH1F*)fp.Get(Form("noise_p%03d", p));
  TRandom3 rnd(20261110); gRandom->SetSeed(20261110); const int nSamp = 76;
  auto rhoNoise = [&](int p, int mode){ double s = 0; for(int k = 0; k < nSamp; k++){ const double y = mode == 0 ? (prof[p] ? prof[p]->GetRandom() : NAN) : rnd.Gaus(0, sigp[p]); s += y*y; } return sqrt(s/nSamp); };
  for(int M = 2; M <= 5; M++) for(Ev& e : ev[M]) for(int mode = 0; mode < 2; mode++){
    double a = 0, b = 0, sa = 0, sb = 0; for(int p : e.sPix){ a += rhoNoise(p, mode); sa += sigp[p]; } for(int p : e.qPix){ b += rhoNoise(p, mode); sb += sigp[p]; }
    e.nzS[mode] = e.sPix.empty() ? NAN : a/e.sPix.size(); e.nzQ[mode] = e.qPix.empty() ? NAN : b/e.qPix.size(); e.spS = e.sPix.empty() ? NAN : sa/e.sPix.size(); e.spQ = e.qPix.empty() ? NAN : sb/e.qPix.size(); }

  // ---------------- per M numbers + table ----------------
  std::vector<std::string> rows(30); long fBadBefore = 0; double fMaxBefore = 0;
  for(int M = 2; M <= 5; M++){ const auto& E = ev[M]; const std::string W = Word[M];
    long n = E.size(), dS[3] = {0, 0, 0}, dQ[3] = {0, 0, 0}, dSb[3] = {0, 0, 0}, conv = 0, fconv = 0, sImp = 0, qW = 0, fqW = 0, sBetter = 0, qBetter = 0, nxoEv = 0;
    std::vector<double> K, fK, KQ, sB, sA, fsA, qB, qA, fqA, nS, nQ, gS, gQ, gsS, gsQ, spS, spQ, dchi, cS, cQ;
    for(const Ev& e : E){ dS[e.dS + 1]++; dQ[e.dQ + 1]++; dSb[e.dSb + 1]++; conv += e.conv; fconv += e.fconv; K.push_back(e.K); fK.push_back(e.fK); KQ.push_back(e.KQ);
      sB.push_back(e.sB); sA.push_back(e.sA); fsA.push_back(e.fsA); qB.push_back(e.qB); qA.push_back(e.qA); fqA.push_back(e.fqA); nS.push_back(e.sN); nQ.push_back(e.qN);
      gS.push_back(e.nzS[0]); gQ.push_back(e.nzQ[0]); gsS.push_back(e.nzS[1]); gsQ.push_back(e.nzQ[1]); spS.push_back(e.spS); spQ.push_back(e.spQ);
      sImp += e.sA < e.sB; qW += e.qA > e.qB; fqW += e.fqA > e.fqB; sBetter += e.sA < e.fsA; qBetter += e.qA < e.fqA; nxoEv += e.nXO > 0;
      const double d = fabs(e.fsB - e.sB); if(d > 0.0005*g*1.01) fBadBefore++; fMaxBefore = std::max(fMaxBefore, d);
      const double cb = e.chS[e.dSb + 1], c0 = e.chS[1]; if(std::isfinite(cb) && std::isfinite(c0)) dchi.push_back(c0 - cb); cS.push_back(e.contS); cQ.push_back(e.contQ); }
    DefI("VEv" + W, n); DefI("VdSm" + W, dS[0]); DefI("VdSz" + W, dS[1]); DefI("VdSp" + W, dS[2]); DefI("VdQm" + W, dQ[0]); DefI("VdQz" + W, dQ[1]); DefI("VdQp" + W, dQ[2]);
    DefI("VConv" + W, conv); DefI("VNoConv" + W, n - conv); DefI("FNoConv" + W, n - fconv); DefF("VKmed" + W, Median(K), 2); DefF("FKmed" + W, Median(fK), 2); DefF("VKQmed" + W, Median(KQ), 2);
    DefF("VKQlo" + W, Quant(KQ, 0.25), 2); DefF("VKQhi" + W, Quant(KQ, 0.75), 2);
    DefF("VSibB" + W, Median(sB), 0); DefF("VSibA" + W, Median(sA), 0); DefF("FSibA" + W, Median(fsA), 0); DefF("VSibN" + W, Median(nS), 0); DefF("VSibG" + W, Median(gS), 0); DefF("VSibGg" + W, Median(gsS), 0); DefF("VSibSp" + W, Median(spS), 0);
    DefF("VQuaB" + W, Median(qB), 0); DefF("VQuaA" + W, Median(qA), 0); DefF("FQuaA" + W, Median(fqA), 0); DefF("VQuaN" + W, Median(nQ), 0); DefF("VQuaG" + W, Median(gQ), 0); DefF("VQuaGg" + W, Median(gsQ), 0); DefF("VQuaSp" + W, Median(spQ), 0);
    DefI("VSibImp" + W, sImp); DefI("VQuaWorse" + W, qW); DefI("FQuaWorse" + W, fqW); DefI("VSibBetter" + W, sBetter); DefI("VQuaBetter" + W, qBetter); DefI("VXoEv" + W, nxoEv);
    DefF("VdChiMed" + W, Median(dchi), 2); DefF("VContSmed" + W, Median(cS), 1); DefF("VContQmed" + W, Median(cQ), 1);
    auto add = [&](int r, const std::string& s){ rows[r] += " & " + s; };
    add(0, Big(n)); add(1, Form("%ld / %ld / %ld", dS[0], dS[1], dS[2])); add(2, Form("%ld / %ld / %ld", dQ[0], dQ[1], dQ[2])); add(3, Form("%.1f", Median(cS))); add(4, Form("%.1f", Median(cQ)));
    add(5, Form("%.2f (%.2f)", Median(K), Median(fK))); add(6, Form("%.2f", Median(KQ))); add(7, Form("%.2f--%.2f", Quant(KQ, 0.25), Quant(KQ, 0.75))); add(8, Form("%ld (%ld)", n - conv, n - fconv));
    add(9, Form("%.0f", Median(sB))); add(10, Form("%.0f", Median(fsA))); add(11, Form("%.0f", Median(sA))); add(12, Form("%.0f (%.0f)", Median(nS), Median(gS))); add(13, Form("%ld", sImp)); add(14, Form("%ld", sBetter));
    add(15, Form("%.0f", Median(qB))); add(16, Form("%.0f", Median(fqA))); add(17, Form("%.0f", Median(qA))); add(18, Form("%.0f (%.0f)", Median(nQ), Median(gQ))); add(19, Form("%ld (%ld)", qW, fqW)); add(20, Form("%ld", qBetter)); }
  DefI("FBadBefore", fBadBefore); DefF("FMaxBefore", fMaxBefore, 2);
  { FILE* o = fopen("figures/tab5_results.tex", "w");
    fprintf(o, "%% Written by MakeStep5Figures.C -- do not edit. ../pages_v4/primaryM/index.txt (9 Nov), ../pages/primaryM/index.txt (Friday, x 24.1); noise = the event's own mean sigma_i (index.txt noise columns), in brackets the noise profiles.\n");
    fprintf(o, "\\begin{tabular}{l r r r r}\n\\toprule\n & $M=2$ & $M=3$ & $M=4$ & $M=5$ \\\\\n\\midrule\n");
    const char* lab[21] = {"events", "$\\delta_S = -1 / 0 / +1$", "$\\delta_Q = -1 / 0 / +1$", "median continuous best shift, SIAB (ns)", "\\quad quadrant (ns)",
      "median $K_S$ (Friday)", "median $K_Q$ (applied)", "\\quad inter-quartile range", "loop not converged (Friday)",
      "$\\Sset$: $\\rho$ before (ADC)", "\\quad after, Friday", "\\quad after, 9 Nov", "\\quad noise (grey): own $\\bar\\sigma_i$ (profiles)", "\\quad events improved", "\\quad events better than Friday",
      "$\\Qset$: $\\rho$ before (ADC)", "\\quad after, Friday ($\\times 1$)", "\\quad after, 9 Nov ($\\times K_Q$)", "\\quad noise (grey): own $\\bar\\sigma_i$ (profiles)", "\\quad events worse (Friday)", "\\quad events better than Friday"};
    for(int r = 0; r < 21; r++){ if(r == 5 || r == 9 || r == 15) fprintf(o, "\\midrule\n"); fprintf(o, "%s%s \\\\\n", lab[r], rows[r].c_str()); }
    fprintf(o, "\\bottomrule\n\\end{tabular}\n"); fclose(o); }
  // pooled numbers
  { long n = 0, dsn = 0, dqn = 0, sw = 0, qw = 0, fqw = 0, qb = 0, sb = 0; std::vector<double> cS, cQ, gS, gsS, gQ, gsQ, spS, spQ, KQ;
    for(int M = 2; M <= 5; M++) for(auto& e : ev[M]){ n++; dsn += e.dS != 0; dqn += e.dQ != 0; sw += e.sA > e.sB; qw += e.qA > e.qB; fqw += e.fqA > e.fqB; qb += e.qA < e.fqA; sb += e.sA < e.fsA;
      cS.push_back(e.contS); cQ.push_back(e.contQ); gS.push_back(e.nzS[0]); gsS.push_back(e.nzS[1]); gQ.push_back(e.nzQ[0]); gsQ.push_back(e.nzQ[1]); spS.push_back(e.spS); spQ.push_back(e.spQ); KQ.push_back(e.KQ); }
    DefI("VdSnz", dsn); DefI("VdQnz", dqn); DefI("VSibWorseAll", sw); DefI("VQuaWorseAll", qw); DefI("FQuaWorseAll", fqw); DefI("VQuaBetterAll", qb); DefI("VSibBetterAll", sb);
    DefF("VContSAll", Median(cS), 1); DefF("VContSlo", Quant(cS, 0.25), 1); DefF("VContShi", Quant(cS, 0.75), 1); DefF("VContQAll", Median(cQ), 1); DefF("VContQlo", Quant(cQ, 0.25), 1); DefF("VContQhi", Quant(cQ, 0.75), 1);
    DefF("NzGS", Median(gS), 1); DefF("NzGgS", Median(gsS), 1); DefF("NzGQ", Median(gQ), 1); DefF("NzGgQ", Median(gsQ), 1); DefF("NzSpS", Median(spS), 1); DefF("NzSpQ", Median(spQ), 1); DefF("VKQAll", Median(KQ), 2); }

  // ---------------- plots ----------------
  const std::vector<std::pair<std::string, int>> legN = {{"#bf{M = 2}", Col[2]}, {"#bf{M = 3}", Col[3]}, {"#bf{M = 4}", Col[4]}, {"#bf{M = 5}", Col[5]}};
  // fig5_shift: (a) chi2(0) - chi2(best) SIAB, (b) K_S(0) vs K_S(used), (c) continuous shift SIAB, (d) continuous shift quadrant
  { TCanvas c("cs", "", 2000, 620); auto items = legN; items.insert(items.begin(), {"colour = number of sources:", kBlack}); Strip(c, 0.89, items, 0.45);
    const char* tt[4] = {"(a) #chi^{2}/#nu(#delta=0) #minus #chi^{2}/#nu(best), #delta_{best} #neq 0", "(b) K_{S} at #delta = 0 vs K_{S} used", "(c) continuous best shift, SIAB", "(d) continuous best shift, quadrant"};
    for(int q = 0; q < 4; q++){ c.cd(); TPad* p = new TPad(Form("ps%d", q), "", q*0.25, 0, (q + 1)*0.25, 0.89); p->SetBit(kCanDelete); p->SetMargin(0.17, 0.03, 0.15, 0.10); p->Draw(); p->cd();
      if(q == 1){ Frame("fs1", 0.2, 1.6, 0.2, 1.6, "K_{S} used (#delta_{S} applied)", "K_{S} at #delta = 0");
        TLine* d = new TLine(0.2, 0.2, 1.6, 1.6); d->SetLineColor(kGray+2); d->SetBit(kCanDelete); d->Draw();
        for(int M = 2; M <= 5; M++){ std::vector<double> x, y; for(auto& e : ev[M]) if(e.dS != 0){ x.push_back(e.K); y.push_back(e.KSd[1]); }
          TGraph* gr = new TGraph(x.size(), x.data(), y.data()); gr->SetMarkerStyle(20); gr->SetMarkerSize(0.8); gr->SetMarkerColor(Col[M]); gr->SetBit(kCanDelete); if(!x.empty()) gr->Draw("P"); }
        Title("(b) K_{S}(#delta=0) vs K_{S} used, #delta_{S} #neq 0", 0.050); continue; }
      p->SetLogy(); if(q == 0) p->SetLogx(); const double lo = q == 0 ? 0.001 : -10.125, hi = q == 0 ? 1000 : 10.125; const int nb = q == 0 ? 36 : 81; std::vector<TH1F*> hs; double top = 1;
      std::vector<double> le(nb + 1); for(int i = 0; i <= nb; i++) le[i] = q == 0 ? lo*pow(hi/lo, double(i)/nb) : lo + (hi - lo)*i/nb;
      for(int M = 2; M <= 5; M++){ TH1F* h = new TH1F(Form("hs%d%d", q, M), "", nb, le.data()); h->SetDirectory(0); h->SetBit(kCanDelete); h->SetLineColor(Col[M]); h->SetLineWidth(3);
        for(auto& e : ev[M]){ if(q == 0 && e.dSb == 0) continue; const double v = q == 0 ? e.chS[1] - e.chS[e.dSb + 1] : q == 2 ? e.contS : e.contQ; Fill(h, v); } hs.push_back(h); top = std::max(top, h->GetMaximum()); }
      Frame(Form("fsq%d", q), lo, hi, 0.5, 3*top, q == 0 ? "#Delta#chi^{2}/#nu  (end bins: under/overflow)" : "shift [ns]  (#minus10, +10 = scan edge)", "events");
      for(auto* h : hs) h->Draw("HIST SAME"); Title(tt[q], 0.050); }
    c.SaveAs("figures/fig5_shift.png"); }
  // fig5_KQ: (a) K_Q distribution, (b) K_Q vs summed raw ADC, (c) K_Q vs K_S, (d) quadrant rms after: 9 Nov vs Friday
  { TCanvas c("cq", "", 2000, 620); auto items = legN; items.insert(items.begin(), {"colour = number of sources:", kBlack}); Strip(c, 0.89, items, 0.45);
    for(int q = 0; q < 4; q++){ c.cd(); TPad* p = new TPad(Form("pq%d", q), "", q*0.25, 0, (q + 1)*0.25, 0.89); p->SetBit(kCanDelete); p->SetMargin(0.17, 0.03, 0.15, 0.10); p->Draw(); p->cd();
      if(q == 0){ std::vector<TH1F*> hs; double top = 1; for(int M = 2; M <= 5; M++){ TH1F* h = H(Form("hq%d", M), 60, 0, 1.5, Col[M]); for(auto& e : ev[M]) Fill(h, e.KQ); hs.push_back(h); top = std::max(top, h->GetMaximum()); }
        Frame("fq0", 0, 1.5, 0, 1.12*top, "K_{Q}  (end bins: overflow)", "events"); for(auto* h : hs) h->Draw("HIST SAME"); Title("(a) K_{Q} of every event", 0.050); continue; }
      if(q == 1){ p->SetLogx(); { TH1F* f = Frame("fq1", 800, 2e4, 0, 1.5, "summed raw ADC of the sources", "K_{Q}"); f->GetXaxis()->SetTitleOffset(1.2); } for(int M = 2; M <= 5; M++){ std::vector<double> x, y; for(auto& e : ev[M]){ x.push_back(e.sum); y.push_back(e.KQ); }
          TGraph* gr = new TGraph(x.size(), x.data(), y.data()); gr->SetMarkerStyle(20); gr->SetMarkerSize(0.5); gr->SetMarkerColor(Col[M]); gr->SetBit(kCanDelete); gr->Draw("P"); }
        TLine* one = new TLine(800, 1, 2e4, 1); one->SetLineStyle(2); one->SetLineColor(kGray+2); one->SetBit(kCanDelete); one->Draw(); Title("(b) K_{Q} against the summed raw light", 0.050); continue; }
      if(q == 2){ Frame("fq2", 0.2, 1.6, 0, 1.5, "K_{S}", "K_{Q}"); TLine* d = new TLine(0.2, 0.2, 1.5, 1.5); d->SetLineColor(kGray+2); d->SetBit(kCanDelete); d->Draw();
        for(int M = 2; M <= 5; M++){ std::vector<double> x, y; for(auto& e : ev[M]){ x.push_back(e.K); y.push_back(e.KQ); } TGraph* gr = new TGraph(x.size(), x.data(), y.data()); gr->SetMarkerStyle(20); gr->SetMarkerSize(0.5); gr->SetMarkerColor(Col[M]); gr->SetBit(kCanDelete); gr->Draw("P"); }
        Title("(c) K_{Q} against K_{S}", 0.050); continue; }
      p->SetLogx(); p->SetLogy(); Frame("fq3", 10, 150, 10, 150, "quadrant #rho after, Friday (#times 1) [ADC]", "quadrant #rho after, 9 Nov (#times K_{Q}) [ADC]");
      TLine* d = new TLine(10, 10, 150, 150); d->SetLineColor(kGray+2); d->SetBit(kCanDelete); d->Draw();
      for(int M = 2; M <= 5; M++){ std::vector<double> x, y; for(auto& e : ev[M]) if(e.fri){ x.push_back(e.fqA); y.push_back(e.qA); } TGraph* gr = new TGraph(x.size(), x.data(), y.data()); gr->SetMarkerStyle(20); gr->SetMarkerSize(0.5); gr->SetMarkerColor(Col[M]); gr->SetBit(kCanDelete); gr->Draw("P"); }
      Title("(d) quadrant #rho: 9 Nov vs Friday", 0.050); }
    c.SaveAs("figures/fig5_KQ.png"); }
  // fig5_rms (Figure 2 in ADC): before / after Friday / after 9 Nov / grey = noise from the profiles; mode 0 = measured profiles, 1 = Gaussian
  //   SPLIT 0 = all events; 1 = the events with >= 1 crosstalk-only secondary; 2 = the events without
  //   MODE 2 (added 2026-11-10 00:1x): grey = the event's OWN noise, the mean sigma_i (rms of samples 0-99) of the same pixels = summary/index
  //   "noise" columns. Why: sigma_p pools all nights, = sqrt(<sigma_i^2>), so it sits near 25 ADC for every event, while sigma_i of an
  //   event's pixels is 13-35 ADC (M = 2: 577 events have a quadrant rho after < 20 ADC, their own sigma_i averages 13.5 ADC).
  for(int mode = 0; mode < 3; mode++) for(int split = 0; split < 3; split++){ if(mode != 2 && split) continue;
    TCanvas c(Form("cr%d%d", mode, split), "", 2000, 1100);
    Strip(c, 0.93, {{"#bf{before}", kBlack}, {"#bf{after, Friday}", kOrange+7}, {"#bf{after, 9 Nov}", kMagenta+1},
                    {mode == 0 ? "grey: noise only (measured profiles)" : mode == 1 ? "grey: noise only (Gaussian, #sigma_{p})" : "grey: the event's own noise #sigma_{i}", kGray+2},
                    {split == 1 ? "#geq1 crosstalk-only sec." : split == 2 ? "no crosstalk-only sec." : "", kBlack}}, 0.34);
    for(int row = 0; row < 2; row++) for(int M = 2; M <= 5; M++){ c.cd(); const double x0 = (M - 2)/4.0, y1 = row == 0 ? 0.93 : 0.465, y0 = y1 - 0.465;
      TPad* p = new TPad(Form("r%d%d", row, M), "", x0, y0, x0 + 0.25, y1); p->SetBit(kCanDelete); p->SetMargin(0.18, 0.03, 0.15, 0.12); p->Draw(); p->cd();
      const double hi = row == 0 ? 300 : 150; const int nb = 60;
      TH1F* b = H(Form("b%d%d", row, M), nb, 0, hi, kBlack), *fa = H(Form("fa%d%d", row, M), nb, 0, hi, kOrange+7, 3, 2), *a = H(Form("a%d%d", row, M), nb, 0, hi, kMagenta+1), *nz = H(Form("nz%d%d", row, M), nb, 0, hi, kGray+1, 1);
      nz->SetFillColorAlpha(kGray, 0.6); long n = 0;
      for(auto& e : ev[M]){ if(split == 1 && e.nXO == 0) continue; if(split == 2 && e.nXO > 0) continue; n++;
        Fill(b, row == 0 ? e.sB : e.qB); Fill(fa, row == 0 ? e.fsA : e.fqA); Fill(a, row == 0 ? e.sA : e.qA); Fill(nz, mode == 2 ? (row == 0 ? e.sN : e.qN) : (row == 0 ? e.nzS[mode] : e.nzQ[mode])); }
      const double top = 3*std::max({b->GetMaximum(), a->GetMaximum(), fa->GetMaximum(), nz->GetMaximum()});
      p->SetLogy(); Frame(Form("fr%d%d", row, M), 0, hi, 0.5, top, "#rho per event [ADC]  (last bin: overflow)", "events");
      nz->Draw("HIST SAME"); b->Draw("HIST SAME"); fa->Draw("HIST SAME"); a->Draw("HIST SAME");
      Title(Form("M = %d: %s, %ld events", M, row == 0 ? "SIAB no source" : "quadrant", n), 0.055); }
    c.SaveAs(mode == 0 ? "figures/fig5_rms.png" : mode == 1 ? "figures/fig5_rms_gauss.png" : split == 0 ? "figures/fig5_rms_own.png" : split == 1 ? "figures/fig5_rms_xo.png" : "figures/fig5_rms_real.png"); }
  // rho after / the event's own noise (mean sigma_i of the same pixels), Friday vs 9 Nov
  { TCanvas c("crn", "", 2000, 1100); Strip(c, 0.93, {{"#bf{after, Friday}", kOrange+7}, {"#bf{after, 9 Nov}", kMagenta+1}, {"#rho after / the event's own noise (mean #sigma_{i} of the same pixels); 1 = noise", kGray+2}}, 0.36);
    for(int row = 0; row < 2; row++) for(int M = 2; M <= 5; M++){ c.cd(); const double x0 = (M - 2)/4.0, y1 = row == 0 ? 0.93 : 0.465, y0 = y1 - 0.465;
      TPad* p = new TPad(Form("rn%d%d", row, M), "", x0, y0, x0 + 0.25, y1); p->SetBit(kCanDelete); p->SetMargin(0.18, 0.03, 0.15, 0.12); p->Draw(); p->cd(); p->SetLogy();
      TH1F* fa = H(Form("rnf%d%d", row, M), 60, 0, 3, kOrange+7, 3, 2), *a = H(Form("rna%d%d", row, M), 60, 0, 3, kMagenta+1);
      for(auto& e : ev[M]){ Fill(fa, row == 0 ? e.fsA/e.sN : e.fqA/e.qN); Fill(a, row == 0 ? e.sA/e.sN : e.qA/e.qN); }
      Frame(Form("frn%d%d", row, M), 0, 3, 0.5, 3*std::max(fa->GetMaximum(), a->GetMaximum()), "#rho after / own noise  (last bin: overflow)", "events");
      TLine* one = new TLine(1, 0.5, 1, 3*std::max(fa->GetMaximum(), a->GetMaximum())); one->SetLineColor(kGray+2); one->SetLineWidth(2); one->SetBit(kCanDelete); one->Draw();
      fa->Draw("HIST SAME"); a->Draw("HIST SAME"); Title(Form("M = %d: %s", M, row == 0 ? "SIAB no source" : "quadrant"), 0.055); }
    c.SaveAs("figures/fig5_rho_over_noise.png"); }
  for(int M = 2; M <= 5; M++){ std::vector<double> rs, rq, frs, frq; long qBelow = 0; for(auto& e : ev[M]){ rs.push_back(e.sA/e.sN); rq.push_back(e.qA/e.qN); frs.push_back(e.fsA/e.sN); frq.push_back(e.fqA/e.qN); qBelow += e.qA < e.nzQ[0]; }
    const std::string W = Word[M]; DefF("VRatS" + W, Median(rs), 2); DefF("VRatQ" + W, Median(rq), 2); DefF("FRatS" + W, Median(frs), 2); DefF("FRatQ" + W, Median(frq), 2); DefI("VQuaBelowProf" + W, qBelow); }
  // split numbers
  for(int M = 2; M <= 5; M++){ std::vector<double> sx, sr, qx, qr, gx, gr, gqx, gqr; for(auto& e : ev[M]){ if(e.nXO > 0){ sx.push_back(e.sA); qx.push_back(e.qA); gx.push_back(e.nzS[0]); gqx.push_back(e.nzQ[0]); } else { sr.push_back(e.sA); qr.push_back(e.qA); gr.push_back(e.nzS[0]); gqr.push_back(e.nzQ[0]); } }
    const std::string W = Word[M]; DefI("VXoN" + W, sx.size()); DefI("VReN" + W, sr.size()); DefF("VXoSibA" + W, Median(sx), 0); DefF("VReSibA" + W, Median(sr), 0); DefF("VXoQuaA" + W, Median(qx), 0); DefF("VReQuaA" + W, Median(qr), 0);
    DefF("VXoSibG" + W, Median(gx), 0); DefF("VReSibG" + W, Median(gr), 0); DefF("VXoQuaG" + W, Median(gqx), 0); DefF("VReQuaG" + W, Median(gqr), 0); }
  { FILE* o = fopen("figures/tab5_split.tex", "w");
    fprintf(o, "%% Written by MakeStep5Figures.C -- do not edit. ../pages_v4/primaryM/index.txt col 23 (crosstalk-only secondaries) and the rms columns; noise = the event's own mean sigma_i (DECISIONS 60).\n");
    fprintf(o, "\\begin{tabular}{l r r r r}\n\\toprule\n & $M=2$ & $M=3$ & $M=4$ & $M=5$ \\\\\n\\midrule\n");
    std::string r[6]; for(int M = 2; M <= 5; M++){ const std::string W = Word[M]; std::vector<double> sx, sr, qx, qr, gx, gr, gqx, gqr; long nx = 0, nr = 0;   // g = own noise (DECISIONS 60; was nzS[0] = profiles)
      for(auto& e : ev[M]){ if(e.nXO > 0){ nx++; sx.push_back(e.sA); qx.push_back(e.qA); gx.push_back(e.sN); gqx.push_back(e.qN); } else { nr++; sr.push_back(e.sA); qr.push_back(e.qA); gr.push_back(e.sN); gqr.push_back(e.qN); } }
      r[0] += Form(" & %ld / %ld", nx, nr); r[1] += Form(" & %.0f / %s", Median(sx), nr ? Form("%.0f", Median(sr)) : "--"); r[2] += Form(" & %.0f / %s", Median(qx), nr ? Form("%.0f", Median(qr)) : "--"); r[3] += Form(" & %.0f / %s", Median(gx), nr ? Form("%.0f", Median(gr)) : "--"); r[4] += Form(" & %.0f / %s", Median(gqx), nr ? Form("%.0f", Median(gqr)) : "--"); }
    fprintf(o, "events: $\\ge 1$ crosstalk-only / none%s \\\\\n$\\Sset$: median $\\rho$ after (ADC)%s \\\\\n$\\Qset$: median $\\rho$ after (ADC)%s \\\\\n$\\Sset$: median own noise $\\bar\\sigma_i$ (grey)%s \\\\\n$\\Qset$: median own noise $\\bar\\sigma_i$ (grey)%s \\\\\n", r[0].c_str(), r[1].c_str(), r[2].c_str(), r[3].c_str(), r[4].c_str());
    fprintf(o, "\\bottomrule\n\\end{tabular}\n"); fclose(o); }

  // noise table: tails and sigma_p / sqrt(<sigma_i^2>) (noise/noise_table.txt cols 10, 11, 4, 6)
  { std::vector<double> ab, be, ra; std::ifstream in(MP + "/noise/noise_table.txt"); std::string l; while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; auto w = Split(l); if(w.size() < 11) continue;
      be.push_back(100*D(w[9])); ab.push_back(100*D(w[10])); ra.push_back(D(w[3])/D(w[5])); }
    DefF("NzAbove", Median(ab), 1); DefF("NzBelow", Median(be), 2); DefF("NzRatio", Median(ra), 3); }
  // crosstalk-only secondaries (482 ADC raw rule), pages_v4 index col 23
  { long nx = 0, nev = 0; for(int M = 2; M <= 5; M++) for(auto& e : ev[M]){ nx += e.nXO; nev += e.nXO > 0; } Def("VXoSecBig", Big(nx)); Def("VXoEvBig", Big(nev)); }
  // flat corrected pixels (errorstudy/flat_traces.txt, written by the step-5 check): "<run>: N corrected pixels; ratio < 0.5: n (p%) in e events; ... quadrant q/Q"
  { std::ifstream in(MP + "/errorstudy/flat_traces.txt"); std::string l; while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; long N, n, e, q, Q; char run[32]; double p;
      if(sscanf(l.c_str(), "%31[^:]: %ld corrected pixels; ratio < 0.5: %ld (%lf%%) in %ld events", run, &N, &n, &p, &e) == 5){ const std::string R = std::string(run) == "pages" ? "F" : "V";
        const size_t k = l.find("quadrant "); if(k != std::string::npos && sscanf(l.c_str() + k, "quadrant %ld/%ld", &q, &Q) == 2) Def(R + "FlatQuad", Big(q));
        Def(R + "FlatPix", Big(n)); Def(R + "FlatAll", Big(N)); DefF(R + "FlatPct", p, 2); Def(R + "FlatEv", Big(e)); } } }
  FILE* o = fopen("figures/numbers5.tex", "w"); fprintf(o, "%% Written by MakeStep5Figures.C -- do not edit. Every Part II number of MultiSourceCrosstalk.tex.\n");
  for(auto& d : defs) fprintf(o, "\\def\\%s{%s}\n", d.first.c_str(), d.second.c_str()); fclose(o);
  printf("== Wrote figures/numbers5.tex (%zu numbers), figures/tab5_*.tex, figures/fig5_*.png\n", defs.size());
}
