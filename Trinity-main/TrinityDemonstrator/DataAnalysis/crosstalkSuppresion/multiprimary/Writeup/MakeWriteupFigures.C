// =====================================================================================
//  MakeWriteupFigures.C  (crosstalkremoval/multiprimary/Writeup, 2026-11-08)
//
//  Every number, table and plot of MultiSourceCrosstalk.tex, read from the outputs of the runs of Friday 2026-11-06:
//    ../scan_all/                    the scan (settings.txt, logs/driver.log, nights/<night>/counts.txt)
//    ../pages/primaryN/index.txt     one row per event (applytemplatesNsource.C's applied_summary line), N = 2..5
//    ../pages/primaryN/event_*/summary.txt   per event: header numbers, one row per source, one row per corrected pixel
//    ../pages/work/driver.log        start / end of the page run
//    ../regression/regression*.txt   the N-source regression of 2026-11-06 21:19
//  and of make_writeup.sh steps 3-4 (build/example_*, logs/example_events.log, build/regression/).
//  Writes figures/numbers.tex (\defs), figures/tab_*.tex (complete tabulars), figures/fig_*.pdf. Nothing is typed by hand.
//  Run by make_writeup.sh (cwd = Writeup/).
//  2026-11-10 (step 5 of plan shimmying-beaming-squirrel, your rule "everything in ADC"): the Friday files are in PE (ADC / 24.1);
//  every PE value is multiplied by g = 24.1 when read and shown as whole ADC; the 20 PE cut is 482 ADC. Backup: .bak20261110_pe.
//  Figure 2 (fig:rms) is now drawn by MakeStep5Figures.C (Friday and 9 Nov together).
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
#include <fstream>
#include <sstream>
#include <vector>
#include <map>
#include <string>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace wu {
  const std::string MP = "..";                                  // multiprimary/
  const char* Word[8] = {"Zero", "One", "Two", "Three", "Four", "Five", "Six", "Seven"};
  const int   Col[6] = {kBlack, kBlack, kAzure+2, kGreen+2, kOrange+7, kMagenta+1};
  const double kSecPE = 20;                                      // the run's secondary cut (checked against scan_all/settings.txt)
  const double g = 24.1;                                         // ADC per PE: the Friday code printed ADC / 24.1 (fit2primary.h kADCperPE)
  const double kSecADC = kSecPE*g;                               // 482 ADC raw

  std::vector<std::pair<std::string, std::string>> defs;
  void Def(const std::string& k, const std::string& v){ for(auto& d : defs) if(d.first == k){ d.second = v; return; } defs.push_back({k, v}); }
  void DefI(const std::string& k, long v){ Def(k, Form("%ld", v)); }
  void DefF(const std::string& k, double v, int p){ Def(k, std::isfinite(v) ? std::string(Form("%.*f", p, v)) : std::string("--")); }
  std::string Esc(std::string s){ std::string o; for(char c : s){ if(c == '_' || c == '%' || c == '&' || c == '#') o += '\\'; o += c; } return o; }
  std::string Big(long v){ std::string s = Form("%ld", v), o; int n = s.size(); for(int i = 0; i < n; i++){ o += s[i]; if((n - i - 1) % 3 == 0 && i < n - 1) o += "{,}"; } return o; }
  double Median(std::vector<double> v){ v.erase(std::remove_if(v.begin(), v.end(), [](double x){ return !std::isfinite(x); }), v.end());
    if(v.empty()) return NAN; std::sort(v.begin(), v.end()); const size_t n = v.size(); return n % 2 ? v[n/2] : 0.5*(v[n/2-1] + v[n/2]); }
  double Quant(std::vector<double> v, double q){ v.erase(std::remove_if(v.begin(), v.end(), [](double x){ return !std::isfinite(x); }), v.end());
    if(v.empty()) return NAN; std::sort(v.begin(), v.end()); const double pos = q*(v.size() - 1); const size_t i = (size_t)pos; const double f = pos - i;
    return i + 1 < v.size() ? v[i]*(1 - f) + v[i+1]*f : v[i]; }
  std::vector<std::string> Split(const std::string& l){ std::istringstream ss(l); std::vector<std::string> w; std::string x; while(ss >> x) w.push_back(x); return w; }
  bool Read(const std::string& f, std::vector<std::string>& lines){ std::ifstream in(f); if(!in) return false; std::string l; lines.clear(); while(std::getline(in, l)) lines.push_back(l); return true; }
  double D(const std::string& s){ return (s == "nan" || s == "-nan") ? NAN : atof(s.c_str()); }
  bool OnWholeSample(double t){ return fabs(t/10.0 - std::round(t/10.0)) < 1e-6; }   // 10 ns grid point: no parabola step

  struct Source { std::string role; int pix = -1, sat = 0; double raw = NAN, after = NAN, A = NAN, t = NAN, A1 = NAN; };
  struct Event {
    std::string label, night, file; long entry = 0; int N = 0, primSat = 0, nKpix = 0, rounds = 0, conv = 0, nXO = 0, nSat = 0;
    double xs = NAN, K = NAN, K1 = NAN, sB = NAN, sA = NAN, sN = NAN, qB = NAN, qA = NAN, qN = NAN, qK = NAN, sumPE = NAN, primPE = NAN;
    std::string flags; double chiJ = NAN, chiS = NAN; std::vector<Source> src; int nQuadWorse = 0, nQuad = 0;
  };
  bool ReadSummary(const std::string& f, Event& e){
    std::vector<std::string> L; if(!Read(f, L)) return false;
    for(const std::string& l : L){
      if(l.rfind("# joint chi2/ndf", 0) == 0){ double a, b; int n; char fl[256] = "";
        if(sscanf(l.c_str(), "# joint chi2/ndf %lf (ndf %d), single fits %lf; flags %255s", &a, &n, &b, fl) >= 3){ e.chiJ = a; e.chiS = b; }
        else { std::vector<std::string> w = Split(l); e.chiJ = D(w[3]); std::string s = w[8]; if(!s.empty() && s.back() == ';') s.pop_back(); e.chiS = D(s); }
        continue; }
      if(l.empty() || l[0] == '#') continue;
      std::vector<std::string> w = Split(l);
      if(w[0] == "primary" || w[0] == "secondary"){ Source s; s.role = w[0]; s.pix = atoi(w[1].c_str()); s.sat = atoi(w[2].c_str()); s.raw = g*D(w[3]); s.after = g*D(w[4]);
        s.A = g*D(w[5]); s.t = D(w[6]); s.A1 = g*D(w[7]); e.src.push_back(s); continue; }
      if(w.size() >= 9 && w[1] == "quadrant"){ e.nQuad++; if(D(w[5]) > D(w[4])) e.nQuadWorse++; } }
    return true; }
  std::vector<Event> ReadIndex(int N){
    std::vector<Event> ev; std::vector<std::string> L; const std::string d = MP + Form("/pages/primary%d", N);
    if(!Read(d + "/index.txt", L)){ printf("no %s/index.txt\n", d.c_str()); return ev; }
    for(const std::string& l : L){ if(l.empty() || l[0] == '#') continue; std::vector<std::string> w = Split(l); if(w.size() < 30) continue;
      Event e; e.label = w[1]; e.night = w[2]; e.file = w[3]; e.entry = atol(w[4].c_str()); e.N = atoi(w[5].c_str()); e.primSat = atoi(w[6].c_str());
      e.xs = D(w[7]); e.K = D(w[8]); e.K1 = D(w[9]); e.nKpix = atoi(w[10].c_str()); e.rounds = atoi(w[11].c_str()); e.conv = atoi(w[12].c_str());
      e.sB = g*D(w[13]); e.sA = g*D(w[14]); e.sN = g*D(w[15]); e.qB = g*D(w[16]); e.qA = g*D(w[17]); e.qN = g*D(w[18]); e.nXO = atoi(w[22].c_str()); e.flags = w[23];
      e.qK = D(w[24]); e.sumPE = g*D(w[27]); e.nSat = atoi(w[28].c_str()); e.primPE = g*D(w[29]);   // sumPE, primPE now hold ADC
      ReadSummary(d + "/event_" + e.label + "/summary.txt", e); ev.push_back(e); }
    return ev; }

  // a strip pad with coloured legend words (kept off the data)
  void Strip(TCanvas& c, double y0, const std::vector<std::pair<std::string, int>>& items, double size = 0.42){
    c.cd(); TPad* p = new TPad(Form("strip%.3f", y0), "", 0, y0, 1, 1); p->SetBit(kCanDelete); p->Draw(); p->cd();
    double x = 0.01; for(auto& it : items){ TLatex* t = new TLatex(x, 0.35, it.first.c_str()); t->SetNDC(); t->SetTextSize(size); t->SetTextColor(it.second); t->SetTextFont(42); t->SetBit(kCanDelete); t->Draw(); x += 0.012 + 0.0105*it.first.size()*size/0.42; } }
  TH1F* Frame(const char* n, double x0, double x1, double y0, double y1, const char* xt, const char* yt){
    TH1F* f = new TH1F(n, "", 10, x0, x1); f->SetDirectory(0); f->SetBit(kCanDelete); f->SetMinimum(y0); f->SetMaximum(y1); f->SetStats(0);
    f->GetXaxis()->SetTitle(xt); f->GetYaxis()->SetTitle(yt); f->GetXaxis()->SetTitleSize(0.05); f->GetYaxis()->SetTitleSize(0.05);
    f->GetXaxis()->SetLabelSize(0.045); f->GetYaxis()->SetLabelSize(0.045); f->GetYaxis()->SetTitleOffset(1.2); f->Draw("AXIS"); return f; }
  void Title(const char* s, double size = 0.055){ TLatex* t = new TLatex(0.14, 0.94, s); t->SetNDC(); t->SetTextSize(size); t->SetTextFont(62); t->SetBit(kCanDelete); t->Draw(); }
}

void MakeWriteupFigures()
{
  using namespace wu;
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gSystem->mkdir("figures", kTRUE);
  std::vector<std::string> L;

  // ---------------- the scan ----------------
  { std::map<std::string, std::string> set; if(Read(MP + "/scan_all/settings.txt", L)) for(auto& l : L){ const size_t q = l.find('='); if(l.rfind("MP_", 0) == 0 && q != std::string::npos) set[l.substr(0, q)] = l.substr(q + 1); }
    Def("ScanSecPE", set["MP_SECPE"]); Def("ScanOutPE", set["MP_OUTPE"]); Def("ScanSecADC", Form("%.0f", g*atof(set["MP_SECPE"].c_str()))); Def("ScanOutADC", Form("%.0f", g*atof(set["MP_OUTPE"].c_str()))); Def("ScanCapOne", set["MP_CAP1"]); Def("ScanCapN", set["MP_CAPN"]); Def("ScanCapSeven", set["MP_CAP7"]);   // ScanSecADC, ScanOutADC: the cuts in ADC (482)
    Def("ScanDroop", set["MP_SELDROOPMAX"]); Def("ScanFracDroop", set["MP_FRACDROOPMAX"]); Def("ScanSigRatio", set["MP_SIGRATIOMAX"]);
    if(atof(set["MP_SECPE"].c_str()) != kSecPE) printf("WARNING: scan_all MP_SECPE %s, macro assumes %.0f\n", set["MP_SECPE"].c_str(), kSecPE); }
  if(Read(MP + "/scan_all/logs/driver.log", L) && !L.empty()){ Def("ScanStart", L.front().substr(11, 8)); for(auto& l : L) if(l.find("done:") != std::string::npos) Def("ScanEnd", l.substr(11, 8)); }
  if(Read(MP + "/pages/work/driver.log", L) && !L.empty()){ Def("PagesStart", L.front().substr(11, 8)); Def("PagesEnd", L.back().substr(11, 8)); }
  if(Read(MP + "/applied_all_v2/driver.log", L) && !L.empty()){ Def("AllStart", L.front().substr(11, 8)); Def("AllEnd", L.back().substr(11, 8)); }
  std::map<std::string, long> sc; long passN[8] = {0}, storedN[8] = {0}; int nNights = 0;
  if(Read(MP + "/scan_all/nights_order.txt", L)){ std::vector<std::string> nights = L;
    for(auto& n : nights){ std::vector<std::string> C; if(n.empty() || !Read(MP + "/scan_all/nights/" + n + "/counts.txt", C)) continue; nNights++;
      for(auto& l : C){ if(l.empty() || l[0] == '#') continue; std::vector<std::string> w = Split(l);
        if(w[0].rfind("passed_N", 0) == 0 && w.size() >= 4){ int b = w[0] == "passed_N7plus" ? 7 : atoi(w[0].substr(8).c_str()); passN[b] += atol(w[1].c_str()); storedN[b] += atol(w[3].c_str()); }
        else if(w.size() >= 2) sc[w[0]] += atol(w[1].c_str()); } } }
  DefI("ScanNights", nNights); Def("ScanFiles", Big(sc["files_read"])); Def("ScanUnreadable", Big(sc["files_unreadable"])); Def("ScanEvents", Big(sc["events_read"])); Def("ScanPassed", Big(sc["passed"]));
  for(int b = 2; b <= 5; b++){ Def(std::string("ScanPassed") + Word[b], Big(passN[b])); Def(std::string("ScanStored") + Word[b], Big(storedN[b])); }
  { FILE* o = fopen("figures/tab_scan.tex", "w");
    fprintf(o, "%% Written by MakeWriteupFigures.C -- do not edit. Sums of scan_all/nights/*/counts.txt (%d nights).\n", nNights);
    fprintf(o, "\\begin{tabular}{l r}\n\\toprule\nstep (first criterion failed) & events \\\\\n\\midrule\n");
    fprintf(o, "files read (unreadable) & %s (%s) \\\\\nevents read & %s \\\\\n", Big(sc["files_read"]).c_str(), Big(sc["files_unreadable"]).c_str(), Big(sc["events_read"]).c_str());
    const char* keys[9] = {"a_primary_below_SECPE", "b_pixel_outside_SIAB_ge_OUTPE", "c_burst_night", "d_floor_dropout", "e_drift", "e_droop", "e_noisy", "f_flat", "passed"};
    const char* text[9] = {"(a) primary below $\\theta$", "(b) a pixel outside the SIAB $\\ge 482\\ADC$", "(c) burst-night glitch", "(d) floor samples not one clean run",
                           "(e) primary baseline drift", "(e) $>5\\%$ of pixels drift", "(e) primary noisy", "(f) flat-channel state", "passed (a)--(f)"};
    for(int k = 0; k < 9; k++){ if(k == 8) fprintf(o, "\\midrule\n"); fprintf(o, "%s & %s \\\\\n", text[k], Big(sc[keys[k]]).c_str()); }
    fprintf(o, "\\bottomrule\n\\end{tabular}\n"); fclose(o); }
  { FILE* o = fopen("figures/tab_scanN.tex", "w");
    fprintf(o, "%% Written by MakeWriteupFigures.C -- do not edit. Sums of scan_all/nights/*/counts.txt.\n\\begin{tabular}{l r r}\n\\toprule\n$M$ & passed & stored \\\\\n\\midrule\n");
    for(int b = 1; b <= 7; b++) fprintf(o, "%s%s & %s & %s \\\\\n", b == 7 ? "$\\ge 7$" : Form("%d", b), (b >= 2 && b <= 5) ? " (this note)" : "", Big(passN[b]).c_str(), Big(storedN[b]).c_str());
    fprintf(o, "\\bottomrule\n\\end{tabular}\n"); fclose(o); }

  // ---------------- the corrected events, N = 2..5 ----------------
  std::vector<Event> ev[6]; for(int N = 2; N <= 5; N++){ ev[N] = ReadIndex(N); printf("primary%d: %zu events\n", N, ev[N].size()); }
  long totEv = 0;
  FILE* tr = fopen("figures/tab_results.tex", "w"); FILE* ts = fopen("figures/tab_sources.tex", "w");
  std::vector<std::string> rows(22), srow(8);
  for(int N = 2; N <= 5; N++){ const std::vector<Event>& E = ev[N]; const std::string W = Word[N]; totEv += E.size();
    std::vector<double> K, sB, sA, sN, qB, qA, qN, qK, rounds, sum; long nSat = 0, nKm = 0, nConv = 0, nR20 = 0, nImp = 0, nQW = 0, nChiW = 0, nChi = 0, nReal = 0, nRealChiW = 0;
    long nEdgeEv = 0, nFlagOK = 0, nFlip = 0, nSing = 0, nNoConv = 0, nFloorNoT = 0;
    long secT = 0, secXO = 0, secNeg = 0, secNegXO = 0, priU = 0, priUE = 0, reU = 0, reUE = 0, xoU = 0, xoUE = 0, secSat = 0;
    for(const Event& e : E){ nSat += e.primSat; if(std::isfinite(e.K)){ nKm++; K.push_back(e.K); } nConv += e.conv; if(!e.conv) nR20++; rounds.push_back(e.rounds);
      sB.push_back(e.sB); sA.push_back(e.sA); sN.push_back(e.sN); qB.push_back(e.qB); qA.push_back(e.qA); qN.push_back(e.qN); qK.push_back(e.qK); sum.push_back(e.sumPE);
      if(e.sA < e.sB) nImp++; if(e.qA > e.qB) nQW++;
      if(std::isfinite(e.chiJ) && std::isfinite(e.chiS)){ nChi++; if(e.chiJ > e.chiS) nChiW++; }
      if(e.nXO == 0){ nReal++; if(std::isfinite(e.chiJ) && std::isfinite(e.chiS) && e.chiJ > e.chiS) nRealChiW++; }
      if(e.flags.find("t_at_scan_edge") != std::string::npos) nEdgeEv++; if(e.flags == "ok") nFlagOK++; if(e.flags.find("split_flip") != std::string::npos) nFlip++;
      if(e.flags.find("singular") != std::string::npos) nSing++; if(e.flags.find("not_converged") != std::string::npos) nNoConv++; if(e.flags.find("floor_run_without") != std::string::npos) nFloorNoT++;
      for(const Source& s : e.src){ const bool xo = s.role == "secondary" && s.after < kSecADC;
        if(s.role == "secondary"){ secT++; secXO += xo; secSat += s.sat; if(std::isfinite(s.A) && s.A < 0){ secNeg++; secNegXO += xo; } }
        if(s.sat) continue; const bool edge = OnWholeSample(s.t);
        if(s.role == "primary"){ priU++; priUE += edge; } else if(xo){ xoU++; xoUE += edge; } else { reU++; reUE += edge; } } }
    const long n = E.size();
    DefI("Ev" + W, n); DefI("SatPrim" + W, nSat); DefI("Kmeas" + W, nKm); DefF("Kmed" + W, Median(K), 2); DefF("Kqlo" + W, Quant(K, 0.25), 2); DefF("Kqhi" + W, Quant(K, 0.75), 2);
    DefF("Kmin" + W, K.empty() ? NAN : *std::min_element(K.begin(), K.end()), 2); DefF("Kmax" + W, K.empty() ? NAN : *std::max_element(K.begin(), K.end()), 2);
    DefI("Conv" + W, nConv); DefI("NoConv" + W, nR20); DefF("RoundsMed" + W, Median(rounds), 0);
    DefF("SibB" + W, Median(sB), 0); DefF("SibA" + W, Median(sA), 0); DefF("SibN" + W, Median(sN), 0); DefI("SibImp" + W, nImp);
    DefF("QuaB" + W, Median(qB), 0); DefF("QuaA" + W, Median(qA), 0); DefF("QuaN" + W, Median(qN), 0); DefI("QuaWorse" + W, nQW); DefF("QuaK" + W, Median(qK), 2);
    DefI("ChiWorse" + W, nChiW); DefI("ChiN" + W, nChi); DefF("ChiWorsePct" + W, nChi ? 100.0*nChiW/nChi : NAN, 0); DefI("Real" + W, nReal); DefI("RealChiWorse" + W, nRealChiW);
    DefF("RealChiWorsePct" + W, nReal ? 100.0*nRealChiW/nReal : NAN, 0); DefI("XoEv" + W, n - nReal); DefI("XoChiWorse" + W, nChiW - nRealChiW);
    DefF("XoChiWorsePct" + W, n - nReal ? 100.0*(nChiW - nRealChiW)/(n - nReal) : NAN, 0);
    DefI("EdgeEv" + W, nEdgeEv); DefI("FlagOK" + W, nFlagOK); DefI("SecTot" + W, secT); DefI("SecXO" + W, secXO); DefF("SecXOPct" + W, secT ? 100.0*secXO/secT : NAN, 0);
    DefI("SecNeg" + W, secNeg); DefI("SecNegXO" + W, secNegXO); DefI("SecSat" + W, secSat);
    DefI("PriU" + W, priU); DefI("PriUE" + W, priUE); DefI("ReU" + W, reU); DefI("ReUE" + W, reUE); DefI("XoU" + W, xoU); DefI("XoUE" + W, xoUE);
    DefF("ReUEPct" + W, reU ? 100.0*reUE/reU : NAN, 0); DefF("XoUEPct" + W, xoU ? 100.0*xoUE/xoU : NAN, 0); DefF("SumPEMed" + W, Median(sum), 0);
    if(nFlip + nSing + nNoConv + nFloorNoT) printf("N=%d other flags: split_flip %ld singular %ld not_converged %ld floor_run_without_template %ld\n", N, nFlip, nSing, nNoConv, nFloorNoT);
    DefI("FlagOther" + W, nFlip + nSing + nNoConv + nFloorNoT);
    auto add = [&](int r, const std::string& s){ rows[r] += " & " + s; };
    add(0, Big(n)); add(1, Form("%ld", nSat)); add(2, Form("%ld", nKm)); add(3, Form("%.2f", Median(K))); add(4, Form("%.2f--%.2f", Quant(K, 0.25), Quant(K, 0.75)));
    add(5, Form("%ld", nConv)); add(6, Form("%.0f", Median(rounds)));
    add(7, Form("%.0f", Median(sB))); add(8, Form("%.0f", Median(sA))); add(9, Form("%.0f", Median(sN))); add(10, Form("%ld", nImp));
    add(11, Form("%.0f", Median(qB))); add(12, Form("%.0f", Median(qA))); add(13, Form("%.0f", Median(qN))); add(14, Form("%ld", nQW)); add(15, Form("%.2f", Median(qK)));
    add(16, Form("%ld (%.0f\\%%)", nChiW, nChi ? 100.0*nChiW/nChi : NAN)); add(17, Form("%ld", nReal)); add(18, Form("%ld of %ld", nRealChiW, nReal)); add(19, Form("%ld", nEdgeEv)); add(20, Form("%.0f", Median(sum)));
    auto adds = [&](int r, const std::string& s){ srow[r] += " & " + s; };
    adds(0, Big(secT)); adds(1, Form("%ld (%.0f\\%%)", secXO, secT ? 100.0*secXO/secT : NAN)); adds(2, Form("%ld", secNeg)); adds(3, Form("%ld", secSat));
    adds(4, Form("%ld / %ld", priUE, priU)); adds(5, Form("%ld / %ld", reUE, reU)); adds(6, Form("%ld / %ld", xoUE, xoU)); }
  DefI("EvAll", totEv); Def("EvAllBig", Big(totEv));
  { // K, the logged quadrant K_Q and the quadrant-worse events in bins of the sources' summed raw light, all four M pooled
    const double edges[7] = {0, 100*g, 150*g, 200*g, 250*g, 300*g, 1e9}; const char* bw[6] = {"A", "B", "C", "D", "E", "F"};   // edges: the Friday PE bins, in ADC
    FILE* tl = fopen("figures/tab_light.tex", "w");
    fprintf(tl, "%% Written by MakeWriteupFigures.C -- do not edit. ../pages/primary2-5/index.txt pooled, binned in column 28 (sum_sources_raw_PE x 24.1 = ADC).\n");
    fprintf(tl, "\\begin{tabular}{l r r r r r}\n\\toprule\n$\\sum$ raw ADC & events & sat.\\ primary & median $K$ & median $K_Q$ & quadrant worse \\\\\n\\midrule\n");
    for(int b = 0; b < 6; b++){ std::vector<double> k, q; long n = 0, w = 0, sp = 0;
      for(int N = 2; N <= 5; N++) for(auto& e : ev[N]) if(e.sumPE >= edges[b] && e.sumPE < edges[b+1]){ n++; if(std::isfinite(e.K)) k.push_back(e.K); q.push_back(e.qK); w += e.qA > e.qB; sp += e.primSat; }
      const std::string B = bw[b]; DefI("LightN" + B, n); DefF("LightK" + B, Median(k), 2); DefF("LightKQ" + B, Median(q), 2); DefI("LightQW" + B, w); DefI("LightSat" + B, sp);
      fprintf(tl, "%s & %ld & %ld & %.2f & %.2f & %ld \\\\\n", b == 5 ? Form("$\\ge %.0f$", edges[5]) : Form("%.0f--%.0f", edges[b], edges[b+1]), n, sp, Median(k), Median(q), w); }
    fprintf(tl, "\\bottomrule\n\\end{tabular}\n"); fclose(tl);
    std::vector<double> all; for(int N = 2; N <= 5; N++) for(auto& e : ev[N]) all.push_back(e.sumPE);
    DefF("SumPEMax", *std::max_element(all.begin(), all.end()), 0); DefF("SumPEMedAll", Median(all), 0);   // ADC
    // the quadrant-worse events below 100 PE, and the events at >= 250 PE (column 27 = quadrant rms with the logged K_Q)
    std::vector<double> lb, ln, lk, lq, lak, la, hb, ha, hn, hk; long nlw = 0, nlwTwo = 0, nh = 0, nQWall = 0;
    for(int N = 2; N <= 5; N++){ std::vector<std::string> R; Read(MP + Form("/pages/primary%d/index.txt", N), R); std::map<std::string, double> qAK;
      for(auto& l : R){ if(l.empty() || l[0] == '#') continue; std::vector<std::string> w = Split(l); if(w.size() >= 27) qAK[w[1]] = g*D(w[26]); }
      for(auto& e : ev[N]){ nQWall += e.qA > e.qB;
        if(e.sumPE < 100*g && e.qA > e.qB){ nlw++; nlwTwo += N == 2; lb.push_back(e.qB); ln.push_back(e.qN); lk.push_back(e.K); lq.push_back(e.qK); lak.push_back(qAK[e.label]); la.push_back(e.qA); }
        if(e.sumPE >= 250*g){ nh++; hb.push_back(e.qB); ha.push_back(e.qA); hn.push_back(e.qN); hk.push_back(qAK[e.label]); } } }
    DefI("QWAll", nQWall); DefI("LowQW", nlw); DefI("LowQWTwo", nlwTwo); DefF("LowQWqB", Median(lb), 0); DefF("LowQWqN", Median(ln), 0); DefF("LowQWK", Median(lk), 2); DefF("LowQWKQ", Median(lq), 2); DefF("LowQWqA", Median(la), 0); DefF("LowQWqAK", Median(lak), 0);
    DefI("HighN", nh); DefF("HighqB", Median(hb), 0); DefF("HighqA", Median(ha), 0); DefF("HighqN", Median(hn), 0); DefF("HighqAK", Median(hk), 0); }
  { const char* lab[21] = {"events", "saturated primary", "$K$ measured", "median $K$", "$K$ inter-quartile range", "$K$ loop converged", "median rounds",
      "SIAB-no-source rms before (ADC)", "\\quad after (ADC)", "\\quad noise (ADC)", "\\quad events improved",
      "quadrant rms before (ADC)", "\\quad after (ADC)", "\\quad noise (ADC)", "\\quad events worse", "\\quad median $K_Q$ (logged, not applied)",
      "joint $\\chi^2/\\nu$ $>$ single fits", "events, all secondaries real", "\\quad of them joint $>$ single", "events with a time at the scan edge", "median $\\sum$ raw source ADC"};
    fprintf(tr, "%% Written by MakeWriteupFigures.C -- do not edit. From ../pages/primaryN/index.txt and event_*/summary.txt.\n\\begin{tabular}{l r r r r}\n\\toprule\n & $M=2$ & $M=3$ & $M=4$ & $M=5$ \\\\\n\\midrule\n");
    for(int r = 0; r < 21; r++){ if(r == 7 || r == 11 || r == 16) fprintf(tr, "\\midrule\n"); fprintf(tr, "%s%s \\\\\n", lab[r], rows[r].c_str()); }
    fprintf(tr, "\\bottomrule\n\\end{tabular}\n"); fclose(tr);
    const char* sl[7] = {"secondaries", "\\quad crosstalk-only", "\\quad fitted $A_m < 0$", "\\quad saturated",
                         "time on a whole sample: unsat.\\ primaries", "\\quad real secondaries", "\\quad crosstalk-only secondaries"};
    fprintf(ts, "%% Written by MakeWriteupFigures.C -- do not edit. Source rows of ../pages/primaryN/event_*/summary.txt.\n\\begin{tabular}{l r r r r}\n\\toprule\n & $M=2$ & $M=3$ & $M=4$ & $M=5$ \\\\\n\\midrule\n");
    for(int r = 0; r < 7; r++){ if(r == 4) fprintf(ts, "\\midrule\n"); fprintf(ts, "%s%s \\\\\n", sl[r], srow[r].c_str()); }
    fprintf(ts, "\\bottomrule\n\\end{tabular}\n"); fclose(ts); }

  // ---------------- the example events (make_writeup.sh step 3) ----------------
  { std::vector<std::string> lab; Read("build/example_labels.txt", lab); std::vector<std::string> LOG; Read("logs/example_events.log", LOG);
    FILE* tx = fopen("figures/tab_examples.tex", "w"); FILE* tro = fopen("figures/tab_rounds.tex", "w");
    fprintf(tx, "%% Written by MakeWriteupFigures.C -- do not edit. From ../pages/primaryN/event_*/summary.txt of the example events.\n\\begin{tabular}{l l r l l l}\n\\toprule\n$M$ & event & $K$ & SIAB rms (ADC) & quadrant rms (ADC) & $\\chi^2/\\nu$ joint (single) \\\\\n & \\multicolumn{5}{l}{sources: pixel, raw ADC $\\to$ ADC without the other sources' crosstalk} \\\\\n\\midrule\n");
    fprintf(tro, "%% Written by MakeWriteupFigures.C -- do not edit. From logs/example_events.log (make_writeup.sh step 3).\n\\begin{tabular}{l r r r l}\n\\toprule\n$M$ & round & $\\kappa$ used in the fit & $K$ measured & log line \\\\\n\\midrule\n");
    int nSame = 0, nCmp = 0;
    for(auto& l : lab){ std::vector<std::string> w = Split(l); if(w.size() < 2) continue; const int N = atoi(w[0].c_str()); const std::string label = w[1], W = Word[N];
      Event e; ReadSummary(MP + Form("/pages/primary%d/event_", N) + label + "/summary.txt", e);
      for(auto& x : ev[N]) if(x.label == label){ e.K = x.K; e.sB = x.sB; e.sA = x.sA; e.sN = x.sN; e.qB = x.qB; e.qA = x.qA; e.qN = x.qN; e.rounds = x.rounds; e.flags = x.flags; e.qK = x.qK; }
      Def("Ex" + W, Esc(label)); DefF("ExK" + W, e.K, 3); DefI("ExRounds" + W, e.rounds); DefF("ExSibB" + W, e.sB, 0); DefF("ExSibA" + W, e.sA, 0); DefF("ExSibN" + W, e.sN, 0);
      DefF("ExQuaB" + W, e.qB, 0); DefF("ExQuaA" + W, e.qA, 0); DefF("ExQuaN" + W, e.qN, 0); DefI("ExQuaWorse" + W, e.nQuadWorse); DefI("ExQuaPix" + W, e.nQuad); DefF("ExQuaK" + W, e.qK, 2);
      DefF("ExChiJ" + W, e.chiJ, 2); DefF("ExChiS" + W, e.chiS, 2); Def("ExFlags" + W, Esc(e.flags));
      std::string sl; for(size_t i = 0; i < e.src.size(); i++){ const Source& s = e.src[i]; sl += Form("%sP%d %s%.0f$\\to$%.0f", i ? ", " : "", s.pix, s.sat ? "SAT " : "", s.raw, s.after); }
      Def("ExSources" + W, sl);
      fprintf(tx, "%s%d & \\texttt{%s} & %.3f & %.0f$\\to$%.0f (%.0f) & %.0f$\\to$%.0f (%.0f) & %.2f (%.2f) \\\\\n & \\multicolumn{5}{l}{%s} \\\\\n", N > 2 ? "\\addlinespace\n" : "", N, Esc(label).c_str(), e.K, e.sB, e.sA, e.sN, e.qB, e.qA, e.qN, e.chiJ, e.chiS, sl.c_str());
      // rounds from the verbose log
      bool in = false; int first = -1;
      for(size_t k = 0; k < LOG.size(); k++){ const std::string& g = LOG[k];
        if(g.rfind("==== ", 0) == 0){ in = g.find(label) != std::string::npos; if(in) Def("ExLogHead" + W, Form("%zu", k + 1)); continue; }
        if(!in) continue;
        double xk, Kk; int r; const size_t pa = g.find("cross terms x"), pk = g.rfind("-> K ");
        if(g.rfind("  round ", 0) == 0 && pa != std::string::npos && pk != std::string::npos && sscanf(g.c_str(), "  round %d:", &r) == 1){
          xk = atof(g.c_str() + pa + 13); Kk = atof(g.c_str() + pk + 5); if(first < 0) first = k + 1;
          fprintf(tro, "%s & %d & %.4f & %.4f & %zu \\\\\n", r == 1 ? Form("%d", N) : "", r, xk, Kk, k + 1); }
        if(g.find("converged after") != std::string::npos){ Def("ExLogConv" + W, Form("%zu", k + 1)); in = false; } }
      if(first > 0) Def("ExLogRound" + W, Form("%d", first));
      if(N < 5) fprintf(tro, "\\midrule\n");
      // reproducibility: the re-run's files against the Friday page run's
      for(const char* f : {"summary.txt", "camera_pe.txt"}){ std::vector<std::string> a, b;
        Read(Form("build/example_out/primary%d/event_%s/%s", N, label.c_str(), f), a); Read(MP + Form("/pages/primary%d/event_%s/%s", N, label.c_str(), f), b);
        auto strip = [](std::vector<std::string>& v){ if(!v.empty() && v[0].rfind("# applytemplatesNsource.C ", 0) == 0){ const size_t p = v[0].find(". "); if(p != std::string::npos) v[0] = v[0].substr(p); } };
        strip(a); strip(b); nCmp++; if(!a.empty() && a == b) nSame++; else printf("example %s %s: differs from the Friday file\n", label.c_str(), f); } }
    fprintf(tx, "\\bottomrule\n\\end{tabular}\n"); fclose(tx); fprintf(tro, "\\bottomrule\n\\end{tabular}\n"); fclose(tro);
    DefI("ExSame", nSame); DefI("ExCmp", nCmp); }

  // ---------------- regression: Friday's run and today's re-run ----------------
  { std::vector<std::string> R, R2, E1, E2; Read(MP + "/regression/regression.txt", R); Read("build/regression/regression.txt", R2);
    Read(MP + "/regression/regression_events.txt", E1); Read("build/regression/regression_events.txt", E2);
    auto body = [](const std::vector<std::string>& v){ std::vector<std::string> o; for(auto& l : v) if(!l.empty() && l[0] != '#') o.push_back(l); return o; };
    Def("RegSameSummary", body(R) == body(R2) && !body(R).empty() ? "identical" : "DIFFERENT");
    Def("RegSameEvents", body(E1) == body(E2) && !body(E1).empty() ? "identical" : "DIFFERENT"); DefI("RegEventRows", body(E1).size());
    double maxd = 0; int nl = 0;
    for(size_t k = 0; k < R.size(); k++){ const std::string& l = R[k];
      if(l.rfind("R1", 0) == 0){ int n; if(sscanf(l.c_str(), "R1 one source alone vs xtalk::FitPrimary: %d", &n) == 1) DefI("RegROne", n); Def("RegROneLine", Form("%zu", k + 1)); }
      if(l.rfind("R2 xs 1.0, category 1", 0) == 0) Def("RegRTwoLine", Form("%zu", k + 1));
      if(l.rfind("R2 ", 0) == 0){ int n; const size_t p = l.find("): "); if(p != std::string::npos && sscanf(l.c_str() + p + 3, "%d", &n) == 1 && l.find("xs 1.0") != std::string::npos){ static int tot = 0; tot += n; DefI("RegRTwoEvents", tot); } }
      if(l.rfind("R3 FindSources", 0) == 0){ int a, b; const size_t p = l.find("secondaries "); if(p != std::string::npos && sscanf(l.c_str() + p, "secondaries %d in total, %d of them", &a, &b) == 2){ DefI("RegSec", a); DefI("RegSecXO", b); DefF("RegSecXOPct", 100.0*b/a, 0); } Def("RegRThreeLine", Form("%zu", k + 1)); }
      if(l.rfind("R1", 0) == 0 || l.rfind("R2", 0) == 0){ nl++; size_t p = 0; while((p = l.find("max |", p)) != std::string::npos){ const size_t q = l.find("| ", p + 5); if(q == std::string::npos) break; maxd = std::max(maxd, fabs(atof(l.c_str() + q + 2))); p = q; } } }
    DefF("RegMaxDiff", maxd, 0); DefI("RegLines", nl);
    if(!R.empty()) Def("RegDate", R[0].size() > 38 ? R[0].substr(19, 19) : ""); }

  // ---------------- plots ----------------
  const std::vector<std::pair<std::string, int>> legN = {{"#bf{M = 2}", Col[2]}, {"#bf{M = 3}", Col[3]}, {"#bf{M = 4}", Col[4]}, {"#bf{M = 5}", Col[5]}};
  { // K: distribution and against the summed raw source PE
    TCanvas c("cK", "", 1800, 800); auto items = legN; items.insert(items.begin(), {"colour = number of sources:", kBlack}); Strip(c, 0.91, items, 0.50);
    c.cd(); TPad p1("p1", "", 0, 0, 0.5, 0.91), p2("p2", "", 0.5, 0, 1, 0.91); p1.Draw(); p2.Draw();
    p1.cd(); p1.SetMargin(0.13, 0.03, 0.15, 0.08); std::vector<TH1F*> h; double top = 0;
    for(int N = 2; N <= 5; N++){ TH1F* x = new TH1F(Form("hK%d", N), "", 60, 0.2, 1.4); x->SetDirectory(0); for(auto& e : ev[N]) if(std::isfinite(e.K)) x->Fill(e.K); x->SetLineColor(Col[N]); x->SetLineWidth(3); h.push_back(x); top = std::max(top, x->GetMaximum()); }
    Frame("fK", 0.2, 1.4, 0, 1.12*top, "K", "events"); for(auto* x : h) x->Draw("HIST SAME"); Title("(a) K of every event");
    p2.cd(); p2.SetMargin(0.13, 0.03, 0.15, 0.08); { TH1F* f = Frame("fKs", 0, 10000, 0.2, 1.4, "#sum raw ADC of the sources", "K"); f->GetXaxis()->SetTitleOffset(1.25); }
    for(int N = 2; N <= 5; N++){ std::vector<double> x, y; for(auto& e : ev[N]) if(std::isfinite(e.K)){ x.push_back(e.sumPE); y.push_back(e.K); }
      TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetMarkerStyle(20); g->SetMarkerSize(0.7); g->SetMarkerColor(Col[N]); g->SetBit(kCanDelete); g->Draw("P"); }
    TLine* one = new TLine(0, 1, 10000, 1); one->SetLineStyle(2); one->SetLineColor(kGray+2); one->SetBit(kCanDelete); one->Draw(); Title("(b) K against the sources' summed raw light");
    c.SaveAs("figures/fig_K.pdf"); for(auto* x : h) delete x; }
  { // rms before / after, SIAB pixels without a source (top) and quadrant pixels (bottom)
    TCanvas c("cR", "", 2000, 1100);
    Strip(c, 0.93, {{"#bf{before} the correction", kBlack}, {"#bf{after} the correction", kMagenta+1}, {"dashed: median noise of those pixels", kGray+2}}, 0.45);
    for(int row = 0; row < 2; row++) for(int N = 2; N <= 5; N++){ c.cd(); const double x0 = (N - 2)/4.0, y1 = row == 0 ? 0.93 : 0.465, y0 = y1 - 0.465;
      TPad* p = new TPad(Form("r%d%d", row, N), "", x0, y0, x0 + 0.25, y1); p->SetBit(kCanDelete); p->SetMargin(0.18, 0.03, 0.15, 0.12); p->Draw(); p->cd();
      const double hi = row == 0 ? 300 : 150; TH1F* b = new TH1F(Form("b%d%d", row, N), "", 60, 0, hi), *a = new TH1F(Form("a%d%d", row, N), "", 60, 0, hi); b->SetDirectory(0); a->SetDirectory(0);
      std::vector<double> nz; for(auto& e : ev[N]){ b->Fill(row == 0 ? e.sB : e.qB); a->Fill(row == 0 ? e.sA : e.qA); nz.push_back(row == 0 ? e.sN : e.qN); }
      const double top = 1.12*std::max(b->GetMaximum(), a->GetMaximum());
      Frame(Form("fr%d%d", row, N), 0, hi, 0, top, "rms per event [ADC]", "events");
      b->SetLineColor(kBlack); b->SetLineWidth(3); a->SetLineColor(kMagenta+1); a->SetLineWidth(3); b->Draw("HIST SAME"); a->Draw("HIST SAME");
      TLine* l = new TLine(Median(nz), 0, Median(nz), top); l->SetLineStyle(2); l->SetLineColor(kGray+2); l->SetLineWidth(2); l->SetBit(kCanDelete); l->Draw();
      Title(Form("M = %d: %s", N, row == 0 ? "SIAB, no source (x K)" : "quadrant (x 1)"), 0.065); b->SetBit(kCanDelete); a->SetBit(kCanDelete); }
    c.SaveAs("figures/fig_rms.pdf"); }
  { // secondaries: raw PE against PE without the other sources' crosstalk
    TCanvas c("cS", "", 2000, 620);
    Strip(c, 0.89, {{"one point per secondary;", kBlack}, {"#bf{dashed red: 482 ADC (below = crosstalk-only)}", kRed+1}, {"grey: y = x", kGray+2}}, 0.45);
    for(int N = 2; N <= 5; N++){ c.cd(); const double x0 = (N - 2)/4.0; TPad* p = new TPad(Form("s%d", N), "", x0, 0, x0 + 0.25, 0.89); p->SetBit(kCanDelete); p->SetMargin(0.19, 0.03, 0.15, 0.10); p->Draw(); p->cd();
      Frame(Form("fs%d", N), 360, 4100, -960, 4100, "raw ADC", "ADC without the others' crosstalk");
      std::vector<double> x, y; for(auto& e : ev[N]) for(auto& s : e.src) if(s.role == "secondary"){ x.push_back(s.raw); y.push_back(s.after); }
      TLine* d = new TLine(360, 360, 4100, 4100); d->SetLineColor(kGray+2); d->SetBit(kCanDelete); d->Draw();
      TLine* t = new TLine(360, kSecADC, 4100, kSecADC); t->SetLineColor(kRed+1); t->SetLineStyle(2); t->SetLineWidth(2); t->SetBit(kCanDelete); t->Draw();
      TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetMarkerStyle(20); g->SetMarkerSize(0.6); g->SetMarkerColor(Col[N]); g->SetBit(kCanDelete); g->Draw("P");
      Title(Form("M = %d: %zu secondaries", N, x.size()), 0.065); }
    c.SaveAs("figures/fig_secondaries.pdf"); }
  { // joint against single fits
    TCanvas c("cC", "", 2000, 620);
    Strip(c, 0.89, {{"one point per event;", kBlack}, {"grey: y = x (above = joint fit worse)", kGray+2}}, 0.45);
    for(int N = 2; N <= 5; N++){ c.cd(); const double x0 = (N - 2)/4.0; TPad* p = new TPad(Form("c%d", N), "", x0, 0, x0 + 0.25, 0.89); p->SetBit(kCanDelete); p->SetMargin(0.19, 0.03, 0.15, 0.10); p->Draw(); p->cd(); p->SetLogx(); p->SetLogy();
      Frame(Form("fc%d", N), 0.3, 3000, 0.3, 3000, "single fits #chi^{2}/#nu", "joint fit #chi^{2}/#nu");
      std::vector<double> x, y; for(auto& e : ev[N]) if(std::isfinite(e.chiJ) && std::isfinite(e.chiS) && e.chiS > 0 && e.chiJ > 0){ x.push_back(e.chiS); y.push_back(e.chiJ); }
      TLine* d = new TLine(0.3, 0.3, 3000, 3000); d->SetLineColor(kGray+2); d->SetBit(kCanDelete); d->Draw();
      TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetMarkerStyle(20); g->SetMarkerSize(0.6); g->SetMarkerColor(Col[N]); g->SetBit(kCanDelete); g->Draw("P");
      Title(Form("M = %d: %zu events", N, x.size()), 0.065); }
    c.SaveAs("figures/fig_chi2.pdf"); }

  // ---------------- numbers.tex ----------------
  FILE* o = fopen("figures/numbers.tex", "w");
  fprintf(o, "%% Written by MakeWriteupFigures.C -- do not edit. Every number quoted in MultiSourceCrosstalk.tex.\n");
  for(auto& d : defs) fprintf(o, "\\def\\%s{%s}\n", d.first.c_str(), d.second.c_str());
  fclose(o); printf("== Wrote figures/numbers.tex (%zu numbers), figures/tab_*.tex, figures/fig_*.pdf\n", defs.size());
}
