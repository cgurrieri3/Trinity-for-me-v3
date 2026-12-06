// =====================================================================================
//  MakeWriteupFigures.C  (crosstalkremoval/allsignal/injection/Writeup, new 2026-11-23)
//  Numbers, tables and figures of InjectionTest.tex, all read from the injection runs already made (nothing is rerun):
//    <batch>/injections.txt  (batch250: 250 hosts, model CrosstalkRemoval.h 1201fe87)  and  <pilot>/injections.txt (pilot20).
//  Writes <out>/numbers_data.tex (\def per number), <out>/tab_amp_<c>.tex, <out>/tab_coll.tex, <out>/tab_time.tex and the panels
//    <out>/ampscatter_<c>.pdf    A_rec vs A_true (rec = after for M, Q, U; difference for P = the validation pages' headline)
//    <out>/afterratio_<c>.pdf    A_after / A_true vs A_true, M, Q, U (points + median + 16/84 %)
//    <out>/diffratio_<c>.pdf     A_diff / A_true vs A_true, all classes, zoomed (points + median + 16/84 %)
//    <out>/timecells_<c>.pdf     t_rec vs t_true in 10 ns cells (= plotInjection.C page 3)
//    <out>/collateral_<c>.pdf    median rms(y1 - y0) / rms(injected crosstalk) in p's SIAB mates and quadrant pixels vs A_true
//  Definitions are those of ../plotInjection.C (bins, quantiles, "same sample"), so the numbers match injection_numbers.txt.
//  Classes are never overlaid: one panel per class (user 2026-11-17). Colours = plotInjection.C (one per quantity).
//  2026-11-24 (backup .bak20261124_pre415): one call per host set. prefix = LaTeX macro prefix ("" = 44 V batch250, "Lv" = 41.5 V
//    batch415_250), fsuf = file suffix ("" / "_415"), setlab = the set's label in tab_time, regress = optional run compared row by row with
//    the batch like the pilot (test_frozen_regress: the frozen model copy == the model batch250 ran), g = ADC per photoelectron.
//    Reference lines as ../plotInjection.C (DECISIONS 116): amplitude panels y = x black solid + C +- sqrt(g C) black dashed + NSB band C + n
//    (light brown; M, Q, U only: in the difference trace of class P the host's noise cancels, eq. diff of the note); ratio panels 1 grey solid +
//    1 +- sqrt(1/(g C)) grey dashed (the user's line) + NSB band 1 + n/C on A_after/A_true only. n = 16-84 % of A_host of the class-U rows.
//    bins<fsuf>.txt: per class and bin N, median A_after/A_true, median A_diff/A_true (make_numbers.sh joins the two sets into tab_cmp.tex).
//  Usage (make_numbers.sh): root -l -b -q 'MakeWriteupFigures.C+("../batch250","../pilot20","figures","","","44 V","../test_frozen_regress",25)'
// =====================================================================================
#include <TCanvas.h>
#include <TGraph.h>
#include <TH1F.h>
#include <TH2F.h>
#include <TROOT.h>
#include <TLine.h>
#include <TLatex.h>
#include <TLegend.h>
#include <TStyle.h>
#include <TColor.h>
#include <TChain.h>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <algorithm>

namespace wf {
  struct Table {
    std::vector<std::string> cols; std::vector<std::vector<std::string>> rows; std::map<std::string, int> idx;
    int C(const std::string& n) const { auto it = idx.find(n); if(it == idx.end()){ printf("MakeWriteupFigures: no column %s\n", n.c_str()); exit(1); } return it->second; }
    double D(size_t r, const std::string& n) const { const std::string& s = rows[r][C(n)]; return (s == "nan" || s == "-nan") ? NAN : atof(s.c_str()); }
    const std::string& S(size_t r, const std::string& n) const { return rows[r][C(n)]; }
  };
  // the column names are the "# label class ..." header line (injectAllSignal.C writes it once per file)
  inline Table Read(const std::string& path){
    Table T; std::ifstream in(path); std::string l;
    if(!in){ printf("MakeWriteupFigures: cannot read %s\n", path.c_str()); exit(1); }
    while(std::getline(in, l)){
      if(l.rfind("# label ", 0) == 0 && T.cols.empty()){ std::istringstream ss(l.substr(2)); std::string w; while(ss >> w){ T.idx[w] = T.cols.size(); T.cols.push_back(w); } continue; }
      if(l.empty() || l[0] == '#') continue;
      std::istringstream ss(l); std::vector<std::string> v; std::string w; while(ss >> w) v.push_back(w);
      if(v.size() == T.cols.size()) T.rows.push_back(v); }
    return T; }
  // quantile with linear interpolation (= plotInjection.C Quant)
  inline double Quant(std::vector<double> v, double q){ if(v.empty()) return NAN; std::sort(v.begin(), v.end()); const double x = q*(v.size() - 1); const size_t i = (size_t)x; const double f = x - i;
    return i + 1 < v.size() ? v[i]*(1 - f) + v[i + 1]*f : v[i]; }
  const double kBins[] = {10, 20, 40, 80, 160, 320, 640, 1280, 2560, 5120}; const int kNB = 9;   // = plotInjection.C binsA
  const double kSplit = 160;                                                                        // = plotInjection.C TimeBins aSplit
  inline int Bin(double A){ for(int k = 0; k < kNB; k++) if(A >= kBins[k] && A < kBins[k + 1]) return k; return -1; }
  int cBlue, cOrange, cAqua, cYellow, cMagenta, cGrey, cInk, cMuted, cBrown;
  inline void Colours(){ cBlue = TColor::GetColor("#2a78d6"); cOrange = TColor::GetColor("#eb6834"); cAqua = TColor::GetColor("#1baf7a"); cYellow = TColor::GetColor("#eda100");
    cMagenta = TColor::GetColor("#e87ba4"); cGrey = TColor::GetColor("#9a9a94"); cInk = TColor::GetColor("#2b2b29"); cMuted = TColor::GetColor("#6b6b66");
    cBrown = TColor::GetColor("#e6d5bd"); }   // light brown NSB band = plotInjection.C cBrown
  // y = f(x) over [x0, x1], log-spaced, drawn where y0 < y < y1 (= plotInjection.C Curve)
  template<class Fn> inline void Curve(Fn f, double x0, double x1, double y0, double y1, int col, int style, int width){
    TGraph* g = new TGraph(); const int n = 300;
    for(int i = 0; i <= n; i++){ const double x = x0*pow(x1/x0, (double)i/n), y = f(x); if(std::isfinite(y) && y > y0 && y < y1) g->SetPoint(g->GetN(), x, y); }
    g->SetLineColor(col); g->SetLineStyle(style); g->SetLineWidth(width); if(g->GetN() > 1) g->Draw("L SAME"); }
  // band between y = lo(x) and y = hi(x), clamped to [y0, y1], filled light brown (the NSB band)
  template<class Fl, class Fh> inline void BandFill(Fl lo, Fh hi, double x0, double x1, double y0, double y1){
    TGraph* g = new TGraph(); const int n = 300;
    for(int i = 0; i <= n; i++){ const double x = x0*pow(x1/x0, (double)i/n); g->SetPoint(g->GetN(), x, std::min(y1, std::max(y0, hi(x)))); }
    for(int i = n; i >= 0; i--){ const double x = x0*pow(x1/x0, (double)i/n); g->SetPoint(g->GetN(), x, std::min(y1, std::max(y0, lo(x)))); }
    g->SetFillColor(cBrown); g->SetLineColor(cBrown); g->Draw("F SAME"); }
  inline const char* ClassName(char c){ switch(c){ case 'M': return "M: SIAB mates"; case 'Q': return "Q: quadrant pixels"; case 'U': return "U: untouched quadrant"; case 'P': return "P: primaries"; } return "?"; }
  // label strip above the frame (never on the data)
  inline void PanelLabel(const char* s, double y = 0.925){ TLatex t; t.SetNDC(); t.SetTextFont(42); t.SetTextSize(0.055); t.SetTextColor(cInk); t.DrawLatex(0.15, y, s); }
  inline FILE* Open(const std::string& p){ FILE* f = fopen(p.c_str(), "w"); if(!f){ printf("MakeWriteupFigures: cannot write %s\n", p.c_str()); exit(1); } return f; }
  // LaTeX number formats
  inline std::string F(double v, int d){ if(!std::isfinite(v)) return "--"; char b[64]; snprintf(b, sizeof b, "%.*f", d, v); std::string s = b;
    if(s[0] == '-') s = (s.find_first_not_of("-0.") == std::string::npos ? "" : "$-$") + s.substr(1); return s; }   // minus sign, not a hyphen; -0.0 -> 0.0
  inline std::string Fs(double v, int d){ if(!std::isfinite(v)) return "--"; char b[64]; snprintf(b, sizeof b, "%+.*f", d, v); std::string s = b; if(s[0] == '-') s = "$-$" + s.substr(1); return s; }
}

void MakeWriteupFigures(const char* batch = "../batch250", const char* pilot = "../pilot20", const char* out = "figures", const char* prefix = "",
                        const char* fsuf = "", const char* setlab = "44 V", const char* regress = "", double g = 25)
{
  using namespace wf;
  Colours();
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gStyle->SetFrameLineColor(cGrey); gStyle->SetAxisColor(cGrey, "XY"); gStyle->SetLabelColor(cInk, "XYZ");
  gStyle->SetTitleColor(cInk, "XYZ"); gStyle->SetLabelFont(42, "XYZ"); gStyle->SetTitleFont(42, "XYZ"); gStyle->SetTitleSize(0.058, "XYZ"); gStyle->SetLabelSize(0.05, "XYZ");
  gStyle->SetTitleOffset(1.1, "X"); gStyle->SetTitleOffset(1.2, "Y"); gStyle->SetLineScalePS(0.6);   // ROOT PDFs: ~0.6 or lines look heavier than in the PNG (write-up rule)
  gStyle->SetPaperSize(20, 16);                                                                       // = the 800 x 640 panels

  const Table T = Read(std::string(batch) + "/injections.txt");
  const Table Pl = Read(std::string(pilot) + "/injections.txt");
  printf("MakeWriteupFigures: %zu rows from %s, %zu from %s; set '%s', macro prefix '%s', file suffix '%s', g %g ADC/pe\n", T.rows.size(), batch, Pl.rows.size(), pilot, setlab, prefix, fsuf, g);
  const std::string sf = fsuf;
  FILE* nf = Open(std::string(out) + "/numbers_data" + sf + ".tex");
  fprintf(nf, "%% numbers_data%s.tex: written by MakeWriteupFigures.C from %s/injections.txt and %s/injections.txt - do not edit\n", fsuf, batch, pilot);
  auto Def = [&](const char* name, const std::string& v){ fprintf(nf, "\\def\\%s%s{%s}\n", prefix, name, v.c_str()); };
  auto DefI = [&](const char* name, long v){ fprintf(nf, "\\def\\%s%s{%ld}\n", prefix, name, v); };

  // ---- run-level counts ----
  std::set<std::string> hosts, nights; std::map<char, long> nCls; std::vector<double> Aall, Amax, nterms; long nLow = 0, nHigh = 0, nRetry = 0;
  for(size_t r = 0; r < T.rows.size(); r++){ const std::string& lab = T.S(r, "label"); hosts.insert(lab); nights.insert(lab.substr(0, 8)); nCls[T.S(r, "class")[0]]++;
    Aall.push_back(T.D(r, "A_true")); Amax.push_back(T.D(r, "A_max")); nterms.push_back(T.D(r, "n_xt_terms"));
    if(T.S(r, "case_mates") == "mates_low") nLow++; else nHigh++; if(T.D(r, "tries") > 1) nRetry++; }
  DefI("NRows", T.rows.size()); DefI("NRowHosts", hosts.size()); DefI("NRowNights", nights.size());
  DefI("NRowsM", nCls['M']); DefI("NRowsQ", nCls['Q']); DefI("NRowsU", nCls['U']); DefI("NRowsP", nCls['P']);
  Def("AtrueMin", F(*std::min_element(Aall.begin(), Aall.end()), 1)); Def("AtrueMax", F(*std::max_element(Aall.begin(), Aall.end()), 0));
  Def("AmaxMed", F(Quant(Amax, 0.5), 0)); Def("AmaxLo", F(Quant(Amax, 0.05), 0)); Def("AmaxHi", F(Quant(Amax, 0.95), 0));
  Def("NTermsMin", F(*std::min_element(nterms.begin(), nterms.end()), 0)); Def("NTermsMax", F(*std::max_element(nterms.begin(), nterms.end()), 0));
  Def("NTermsMed", F(Quant(nterms, 0.5), 0)); DefI("NCaseLow", nLow); DefI("NCaseHigh", nHigh); DefI("NRetry", nRetry);

  // ---- pilot (and regress) rows == batch rows (all columns but the CPU times sec0, sec1) ----
  auto Compare = [&](const Table& Pl, const std::string& nm){ std::map<std::string, size_t> key; for(size_t r = 0; r < T.rows.size(); r++) key[T.S(r, "label") + " " + T.S(r, "class") + " " + T.S(r, "slot")] = r;
    long found = 0, same = 0; const int s0 = T.C("sec0"), s1 = T.C("sec1");
    for(size_t r = 0; r < Pl.rows.size(); r++){ auto it = key.find(Pl.S(r, "label") + " " + Pl.S(r, "class") + " " + Pl.S(r, "slot")); if(it == key.end()) continue; found++;
      bool eq = Pl.cols == T.cols; for(size_t c = 0; c < T.cols.size() && eq; c++) if((int)c != s0 && (int)c != s1 && Pl.rows[r][c] != T.rows[it->second][c]) eq = false; same += eq; }
    std::set<std::string> ph; for(size_t r = 0; r < Pl.rows.size(); r++) ph.insert(Pl.S(r, "label"));
    DefI(("N" + nm + "Rows").c_str(), Pl.rows.size()); DefI(("N" + nm + "Hosts").c_str(), ph.size()); DefI(("N" + nm + "Found").c_str(), found); DefI(("N" + nm + "Same").c_str(), same);
    printf("  %s: %zu rows, %zu hosts, %ld found in the batch, %ld identical but sec0/sec1\n", nm.c_str(), Pl.rows.size(), ph.size(), found, same); };
  Compare(Pl, "Pilot");
  if(regress && *regress) Compare(Read(std::string(regress) + "/injections.txt"), "Reg");

  // ---- NSB: A_host of the class-U rows (the own-pulse fit of the host's corrected trace, no injection) = plotInjection.C nsbLo/nsbHi ----
  double nsbLo = NAN, nsbHi = NAN;
  { std::vector<double> v; for(size_t r = 0; r < T.rows.size(); r++) if(T.S(r, "class") == "U"){ const double a = T.D(r, "A_host"); if(std::isfinite(a)) v.push_back(a); }
    nsbLo = Quant(v, 0.16); nsbHi = Quant(v, 0.84);
    Def("NsbLo", F(nsbLo, 1)); Def("NsbHi", F(nsbHi, 1)); Def("NsbMed", F(Quant(v, 0.5), 1)); DefI("NsbN", v.size());
    long pos = 0; for(double a : v) pos += a > 0; Def("NsbPosPct", F(100.0*pos/v.size(), 0));
    printf("  NSB (A_host of %zu class-U rows): 16 %% %.2f, median %.2f, 84 %% %.2f ADC, %.1f %% > 0\n", v.size(), nsbLo, Quant(v, 0.5), nsbHi, 100.0*pos/v.size()); }
  Def("GainPE", F(g, 0));

  // ---- never outside p's quadrant; class U below 240 ADC: the model leaves p's trace as it is (after == before) ----
  { long nOther = 0, nU = 0, nUsame = 0, nOtherTrig = 0, nOtherU = 0, nOtherSrc = 0, nOtherQuadAll = 0; double dmax = 0, aOtherMin = 1e9;
    for(size_t r = 0; r < T.rows.size(); r++){ const double oq = T.D(r, "other_quads_changed");
      if(oq > 0){ nOther++; nOtherTrig += T.S(r, "flags1").find("trig_fallback2") != std::string::npos; nOtherU += T.S(r, "class") == "U";
        nOtherSrc += T.D(r, "primary_inj") > 0; nOtherQuadAll += oq == 64*512; aOtherMin = std::min(aOtherMin, T.D(r, "A_true")); }
      if(T.S(r, "class") == "U" && T.D(r, "A_true") < 240){ nU++; nUsame += T.S(r, "A_after") == T.S(r, "A_before"); } }
    for(int k = 0; k < kNB && kBins[k + 1] <= 320; k++){ std::vector<double> a, b;
      for(size_t r = 0; r < T.rows.size(); r++) if(T.S(r, "class") == "U" && Bin(T.D(r, "A_true")) == k){ a.push_back(T.D(r, "A_after")/T.D(r, "A_true")); b.push_back(T.D(r, "A_before")/T.D(r, "A_true")); }
      dmax = std::max(dmax, fabs(Quant(a, 0.5) - Quant(b, 0.5))); }
    DefI("NOtherQuadChanged", nOther); DefI("NOtherTrig", nOtherTrig); DefI("NOtherU", nOtherU); DefI("NOtherSrc", nOtherSrc); DefI("NOtherFullQuad", nOtherQuadAll);
    Def("AOtherMin", F(aOtherMin, 0)); DefI("NUbelow", nU); DefI("NUsame", nUsame); Def("UBeforeAfterMax", F(dmax, 3));
    printf("  rows with a changed sample outside p's quadrant: %ld; class U below 240 ADC: %ld of %ld with A_after == A_before; max |median after - before| below 320 ADC %.4f\n", nOther, nUsame, nU, dmax); }

  // ---- traces of p (<batch>/traces_*.root): corrected = raw + crosstalk subtracted (both runs); samples clipped at the ADC range ----
  { TChain ch("inj"); ch.Add(Form("%s/traces_*.root", batch)); Float_t raw[512], ri[512], c0[512], c1[512], tr[512], x0[512], x1[512]; char cls;
    ch.SetBranchAddress("raw", raw); ch.SetBranchAddress("raw_inj", ri); ch.SetBranchAddress("corr0", c0); ch.SetBranchAddress("corr1", c1);
    ch.SetBranchAddress("truth", tr); ch.SetBranchAddress("xsub0", x0); ch.SetBranchAddress("xsub1", x1); ch.SetBranchAddress("cls", &cls);
    long n = 0, nClip = 0, nClipM = 0, nClipP = 0, nClipWin = 0; double dCorr = 0, dClip = 0, dRound = 0;
    for(Long64_t e = 0; e < ch.GetEntries(); e++){ ch.GetEntry(e); n++; bool clip = false, win = false;
      for(int k = 0; k < 512; k++){ dCorr = std::max(dCorr, (double)std::max(fabs(c0[k] - (raw[k] + x0[k])), fabs(c1[k] - (ri[k] + x1[k]))));
        const double want = raw[k] - tr[k], d = fabs((raw[k] - ri[k]) - tr[k]);
        if(want > 4095 || want < 0){ if(d > 0.5){ clip = true; dClip = std::max(dClip, d); if(k >= 226 && k <= 256) win = true; } } else dRound = std::max(dRound, d); }
      nClip += clip; nClipWin += win; if(clip && cls == 'M') nClipM++; if(clip && cls == 'P') nClipP++; }
    DefI("NTraces", n); Def("CorrRelMax", F(dCorr, 4)); Def("RoundMax", F(dRound, 2)); DefI("NClip", nClip); DefI("NClipM", nClipM); DefI("NClipP", nClipP);
    DefI("NClipWin", nClipWin); Def("ClipMax", F(dClip, 0));
    printf("  traces: %ld injections; max |corrected - (raw + xsub)| %.5f ADC; rounding max %.3f ADC; %ld with p clipped at the ADC range (M %ld, P %ld; %ld in samples 226-256; up to %.1f ADC)\n",
           n, dCorr, dRound, nClip, nClipM, nClipP, nClipWin, dClip); }

  // ---- per class: tables, numbers, panels ----
  FILE* tc = Open(std::string(out) + "/tab_coll" + sf + ".tex"); FILE* tt = Open(std::string(out) + "/tab_time" + sf + ".tex");
  FILE* tb = Open(std::string(out) + "/bins" + sf + ".txt"); fprintf(tb, "# bins%s.txt (MakeWriteupFigures.C, %s): class A_lo A_hi N median_after_ratio median_diff_ratio\n", fsuf, setlab);
  fprintf(tc, "%% tab_coll.tex (MakeWriteupFigures.C): median of rms(y1 - y0) / rms(injected crosstalk) per class and A_true bin\n");
  fprintf(tt, "%% tab_time.tex (MakeWriteupFigures.C): t_rec in the same 10 ns sample as t_true, per class\n");
  std::map<char, std::vector<std::vector<double>>> collM, collQ;   // [class][bin] values
  double diffQUPlo = 1e9, diffQUPhi = -1e9, diffMlowLo = 1e9, diffMlowHi = -1e9, diffMmid = NAN, diffMhiLo = 1e9, diffMhiHi = -1e9, afterMidLo = 1e9, afterMidHi = -1e9;
  double dtPmax = 0, dtMQUmax = 0, afterHiDev = 0, sameHiLo = 1e9, sameHiHi = -1e9, nearHiMin = 1e9;

  for(char c : std::string("MQUP")){
    std::vector<size_t> R; for(size_t r = 0; r < T.rows.size(); r++) if(T.S(r, "class")[0] == c) R.push_back(r);
    const std::string head = c == 'P' ? "diff" : "after";
    std::vector<double> At, Aaft, Adif, Ahead, ttru, thead, xM, lM, xQ, lQ, loss, dxs;
    for(size_t r : R){ At.push_back(T.D(r, "A_true")); Aaft.push_back(T.D(r, "A_after")); Adif.push_back(T.D(r, "A_diff")); Ahead.push_back(T.D(r, "A_" + head));
      ttru.push_back(T.D(r, "t_true")); thead.push_back(T.D(r, "t_" + head));
      xM.push_back(T.D(r, "xt_inj_rms_mates")); lM.push_back(T.D(r, "left_rms_mates")); xQ.push_back(T.D(r, "xt_inj_rms_quad")); lQ.push_back(T.D(r, "left_rms_quad"));
      // the loss of the difference trace and the change of the crosstalk the model subtracts in p at round(t_true/10) (xsub1 - xsub0, signal up):
      // difference = A P + xsub0 - xsub1 at that sample (y_D = corr0 - corr1, corr = raw + xsub), so the two agree when the fit sees the same sample
      loss.push_back((T.D(r, "A_true") - T.D(r, "A_diff"))/T.D(r, "A_true")); dxs.push_back((T.D(r, "xsub1_at_t") - T.D(r, "xsub0_at_t"))/T.D(r, "A_true")); }

    // table per class: bin, N, after median [16, 84], difference median [16, 84], t_head - t_true median [16, 84]
    FILE* ta = Open(std::string(out) + "/tab_amp_" + c + sf + ".tex");
    fprintf(ta, "%% tab_amp_%c.tex (MakeWriteupFigures.C): class %c per A_true bin\n", c, c);
    collM[c].assign(kNB, {}); collQ[c].assign(kNB, {});
    for(int k = 0; k < kNB; k++){
      std::vector<double> ra, rd, dt;
      for(size_t i = 0; i < At.size(); i++){ if(Bin(At[i]) != k) continue;
        if(std::isfinite(Aaft[i])) ra.push_back(Aaft[i]/At[i]); if(std::isfinite(Adif[i])) rd.push_back(Adif[i]/At[i]); if(std::isfinite(thead[i])) dt.push_back(thead[i] - ttru[i]);
        if(xM[i] > 0) collM[c][k].push_back(lM[i]/xM[i]); if(xQ[i] > 0) collQ[c][k].push_back(lQ[i]/xQ[i]); }
      const double am = Quant(ra, 0.5), dm = Quant(rd, 0.5);
      fprintf(tb, "%c %g %g %zu %.4f %.4f\n", c, kBins[k], kBins[k + 1], rd.size(), am, dm);
      fprintf(ta, "%g--%g & %zu & %s (%s, %s) & %s (%s, %s) & %s (%s, %s) \\\\\n", kBins[k], kBins[k + 1], rd.size(),
              c == 'P' ? "--" : F(am, 3).c_str(), c == 'P' ? "--" : F(Quant(ra, 0.16), 2).c_str(), c == 'P' ? "--" : F(Quant(ra, 0.84), 2).c_str(),
              F(dm, 3).c_str(), F(Quant(rd, 0.16), 3).c_str(), F(Quant(rd, 0.84), 3).c_str(),
              Fs(Quant(dt, 0.5), 1).c_str(), Fs(Quant(dt, 0.16), 1).c_str(), Fs(Quant(dt, 0.84), 1).c_str());
      if(c != 'M'){ diffQUPlo = std::min(diffQUPlo, dm); diffQUPhi = std::max(diffQUPhi, dm); }
      else if(kBins[k + 1] <= kSplit){ diffMlowLo = std::min(diffMlowLo, dm); diffMlowHi = std::max(diffMlowHi, dm); }
      else if(kBins[k] == kSplit) diffMmid = dm;
      else { diffMhiLo = std::min(diffMhiLo, dm); diffMhiHi = std::max(diffMhiHi, dm); }
      if(c != 'P' && kBins[k] >= 640) afterHiDev = std::max(afterHiDev, fabs(am - 1));
      if(c != 'P' && kBins[k] >= 80 && kBins[k + 1] <= 320){ afterMidLo = std::min(afterMidLo, am); afterMidHi = std::max(afterMidHi, am); }
      const double w = std::max(fabs(Quant(dt, 0.16)), fabs(Quant(dt, 0.84)));
      if(c == 'P') dtPmax = std::max(dtPmax, w); else if(kBins[k] >= kSplit) dtMQUmax = std::max(dtMQUmax, w); }
    fprintf(ta, "\\bottomrule\n"); fclose(ta);   // the table file ends with its own rule: \input then \bottomrule is a misplaced \noalign

    // where the class M loss goes: below 160 ADC, pooled
    { std::vector<double> lo, dx, rs; for(size_t i = 0; i < At.size(); i++) if(At[i] < kSplit && std::isfinite(loss[i]) && std::isfinite(dxs[i])){ lo.push_back(loss[i]); dx.push_back(dxs[i]); rs.push_back(loss[i] - dxs[i]); }
      const std::string p = std::string(1, c);
      Def(("Loss" + p + "Low").c_str(), F(100*Quant(lo, 0.5), 1)); Def(("Dxsub" + p + "Low").c_str(), F(100*Quant(dx, 0.5), 1));
      Def(("LossResid" + p + "Low").c_str(), F(100*Quant(rs, 0.5), 1)); Def(("LossResidLo" + p).c_str(), F(100*Quant(rs, 0.16), 1)); Def(("LossResidHi" + p).c_str(), F(100*Quant(rs, 0.84), 1));
      DefI(("NLow" + p).c_str(), lo.size());
      printf("  %c below %g ADC: %zu rows, median loss %.2f %%, median xsub change %.2f %%, median (loss - xsub change) %.2f %% [%.2f, %.2f]\n", c, kSplit, lo.size(),
             100*Quant(lo, 0.5), 100*Quant(dx, 0.5), 100*Quant(rs, 0.5), 100*Quant(rs, 0.16), 100*Quant(rs, 0.84)); }

    // time: same sample / within 1 sample (= plotInjection.C TimeBins), all and A_true >= 160 ADC
    { int n[2] = {0, 0}, same[2] = {0, 0}, near[2] = {0, 0};
      for(size_t i = 0; i < At.size(); i++){ if(!std::isfinite(thead[i])) continue; const long d = labs(lround(thead[i]/10) - lround(ttru[i]/10));
        for(int k = 0; k < 2; k++) if(k == 0 || At[i] >= kSplit){ n[k]++; same[k] += d == 0; near[k] += d <= 1; } }
      fprintf(tt, "%s & %c & %s & %d & %s & %s & %d & %s & %s \\\\\n", setlab, c, head == "diff" ? "difference" : "corrected", n[0], F(100.0*same[0]/n[0], 1).c_str(), F(100.0*near[0]/n[0], 1).c_str(),
              n[1], F(100.0*same[1]/n[1], 1).c_str(), F(100.0*near[1]/n[1], 1).c_str());
      sameHiLo = std::min(sameHiLo, 100.0*same[1]/n[1]); sameHiHi = std::max(sameHiHi, 100.0*same[1]/n[1]); nearHiMin = std::min(nearHiMin, 100.0*near[1]/n[1]); }

    // ---- panels ----
    TCanvas cv("cv", "", 800, 640); cv.SetLeftMargin(0.15); cv.SetRightMargin(0.04); cv.SetBottomMargin(0.15); cv.SetTopMargin(0.12);
    const int colHead = c == 'P' ? cAqua : cBlue;
    // (1) A_rec vs A_true
    { cv.Clear(); cv.SetLogx(1); cv.SetLogy(1); TH1F fr("fr1", "", 10, 5, 6000); fr.SetMinimum(5); fr.SetMaximum(6000);
      fr.GetXaxis()->SetTitle("A_{true} (ADC)"); fr.GetYaxis()->SetTitle(c == 'P' ? "A_{diff} (ADC)" : "A_{after} (ADC)");
      fr.GetXaxis()->SetNoExponent(); fr.GetYaxis()->SetNoExponent(); fr.Draw("AXIS");   // no extra log labels: "1000 2000" ran together at panel size
      if(c != 'P'){ BandFill([&](double a){ return a + nsbLo; }, [&](double a){ return a + nsbHi; }, 5, 6000, 5, 6000); fr.Draw("AXIS SAME"); }   // NSB band C + n
      TLine l; l.SetLineColor(cGrey); l.SetLineWidth(2); l.SetLineStyle(3); l.DrawLine(240, 5, 240, 6000);
      TGraph gp; for(size_t i = 0; i < At.size(); i++) if(std::isfinite(Ahead[i]) && Ahead[i] >= 5 && Ahead[i] <= 6000) gp.SetPoint(gp.GetN(), At[i], Ahead[i]);
      gp.SetMarkerStyle(20); gp.SetMarkerSize(0.6); gp.SetMarkerColorAlpha(colHead, 0.6); gp.Draw("P SAME");
      // y = x (black solid) and the Poisson lines C +- sqrt(g C) (black dashed) on top of the band and the points (= plotInjection.C page 1)
      Curve([](double a){ return a; }, 5, 6000, 5, 6000, cInk, 1, 2);
      Curve([g](double a){ return a + sqrt(g*a); }, 5, 6000, 5, 6000, cInk, 2, 2); Curve([g](double a){ return a - sqrt(g*a); }, 5, 6000, 5, 6000, cInk, 2, 2);
      PanelLabel(Form("%s - %s trace", ClassName(c), c == 'P' ? "difference" : "corrected"));
      cv.Print(Form("%s/ampscatter_%c%s.pdf", out, c, fsuf)); cv.SetLogx(0); cv.SetLogy(0); }
    // (2)/(3) ratio pages: points + median (black squares) + 16/84 % (black dashed), = plotInjection.C Band
    auto Band = [&](const std::vector<double>& y, int col, double y0, double y1, const char* yt, const char* strip, const char* file, bool nsb){
      cv.Clear(); cv.SetLogx(1); TH1F fr("frb", "", 10, kBins[0], kBins[kNB]); fr.SetMinimum(y0); fr.SetMaximum(y1);
      fr.GetXaxis()->SetTitle("A_{true} (ADC)"); fr.GetYaxis()->SetTitle(yt); fr.GetXaxis()->SetMoreLogLabels(); fr.GetXaxis()->SetNoExponent(); fr.Draw("AXIS");
      if(nsb){ BandFill([&](double a){ return 1 + nsbLo/a; }, [&](double a){ return 1 + nsbHi/a; }, kBins[0], kBins[kNB], y0, y1); fr.Draw("AXIS SAME"); }   // NSB 1 + n/C
      // ratio 1 grey solid, the user's lines 1 +- sqrt(1/(g C)) grey dashed (= plotInjection.C page 9, DECISIONS 116)
      TLine l; l.SetLineColor(cGrey); l.SetLineWidth(2); l.SetLineStyle(1); l.DrawLine(kBins[0], 1, kBins[kNB], 1);
      Curve([g](double a){ return 1 + sqrt(1/(g*a)); }, kBins[0], kBins[kNB], y0, y1, cGrey, 2, 3); Curve([g](double a){ return 1 - sqrt(1/(g*a)); }, kBins[0], kBins[kNB], y0, y1, cGrey, 2, 3);
      TGraph gp; int nOut = 0; for(size_t i = 0; i < At.size(); i++){ if(!std::isfinite(y[i])) continue; if(y[i] < y0 || y[i] > y1){ nOut++; continue; } gp.SetPoint(gp.GetN(), At[i], y[i]); }
      gp.SetMarkerStyle(20); gp.SetMarkerSize(0.75); gp.SetMarkerColorAlpha(col, 0.6); if(gp.GetN()) gp.Draw("P SAME");   // 0.5/0.35 vanished at panel size
      TGraph med, lo, hi;
      for(int k = 0; k < kNB; k++){ std::vector<double> v; for(size_t i = 0; i < At.size(); i++) if(std::isfinite(y[i]) && Bin(At[i]) == k) v.push_back(y[i]);
        if(v.size() < 3) continue; const double xc = sqrt(kBins[k]*kBins[k + 1]);
        med.SetPoint(med.GetN(), xc, Quant(v, 0.5)); lo.SetPoint(lo.GetN(), xc, Quant(v, 0.16)); hi.SetPoint(hi.GetN(), xc, Quant(v, 0.84)); }
      for(TGraph* gg : {&lo, &hi}){ gg->SetLineColor(cInk); gg->SetLineWidth(2); gg->SetLineStyle(7); gg->Draw("L SAME"); }
      med.SetLineColor(cInk); med.SetLineWidth(3); med.SetMarkerStyle(21); med.SetMarkerSize(1.1); med.SetMarkerColor(cInk); med.Draw("LP SAME");
      PanelLabel(strip); printf("  %s: %d of %zu points outside %g..%g\n", file, nOut, y.size(), y0, y1);
      cv.Print(Form("%s/%s_%c%s.pdf", out, file, c, fsuf)); cv.SetLogx(0); return nOut; };
    std::vector<double> ra, rd; for(size_t i = 0; i < At.size(); i++){ ra.push_back(Aaft[i]/At[i]); rd.push_back(Adif[i]/At[i]); }
    if(c != 'P'){ const int no = Band(ra, cBlue, 0, 2.5, "A_{after} / A_{true}", Form("%s - corrected trace", ClassName(c)), "afterratio", true);
      DefI((std::string("NOutAfter") + c).c_str(), no); }
    { const int no = Band(rd, cAqua, 0.85, 1.10, "A_{diff} / A_{true}", Form("%s - difference trace", ClassName(c)), "diffratio", false);
      DefI((std::string("NOutDiff") + c).c_str(), no); }
    // (4) time cells (= plotInjection.C TimeBins)
    { double tlo = 1e9, thi = -1e9; for(double v : ttru) if(std::isfinite(v)){ tlo = std::min(tlo, v); thi = std::max(thi, v); } tlo = 10*floor((tlo - 20)/10); thi = 10*ceil((thi + 20)/10);
      const int nx = (int)lround((thi - tlo)/10) + 1, ny = nx + 4;
      cv.Clear(); cv.SetRightMargin(0.17); cv.SetLogz(1);
      TH2F h("hTB", "", nx, tlo - 5, thi + 5, ny, tlo - 25, thi + 25);
      h.GetXaxis()->SetTitle("t_{true} (ns)"); h.GetYaxis()->SetTitle(c == 'P' ? "t_{diff} (ns)" : "t_{after} (ns)"); h.GetZaxis()->SetTitle("injections per cell");
      h.GetZaxis()->SetTitleOffset(1.05); h.GetXaxis()->SetNdivisions(505); h.GetYaxis()->SetNdivisions(505);
      for(size_t i = 0; i < At.size(); i++) if(std::isfinite(thead[i]) && std::isfinite(ttru[i])) h.Fill(ttru[i], thead[i]);
      const TColor* cc = gROOT->GetColor(colHead); double st[2] = {0, 1}, pr[2] = {0.88 + 0.12*cc->GetRed(), cc->GetRed()},
        pg[2] = {0.88 + 0.12*cc->GetGreen(), cc->GetGreen()}, pb[2] = {0.88 + 0.12*cc->GetBlue(), cc->GetBlue()};
      TColor::CreateGradientColorTable(2, st, pr, pg, pb, 99);
      h.Draw("COLZ"); TLine l; l.SetLineColor(cGrey); l.SetLineStyle(2); l.SetLineWidth(2); l.DrawLine(tlo - 5, tlo - 5, thi + 5, thi + 5);
      PanelLabel(Form("%s - %s trace", ClassName(c), c == 'P' ? "difference" : "corrected"));
      cv.Print(Form("%s/timecells_%c%s.pdf", out, c, fsuf)); cv.SetLogz(0); cv.SetRightMargin(0.04); }
    // (5) collateral: medians for p's SIAB mates (magenta, circles, solid) and quadrant pixels (ink, open squares, dashed)
    { cv.Clear(); cv.SetLogx(1); cv.SetTopMargin(0.20); TH1F fr("frc", "", 10, kBins[0], kBins[kNB]); fr.SetMinimum(0); fr.SetMaximum(1.4);
      fr.GetXaxis()->SetTitle("A_{true} (ADC)"); fr.GetYaxis()->SetTitle("rms(y_{1} - y_{0}) / rms(injected xt)"); fr.GetYaxis()->SetTitleSize(0.055);
      fr.GetXaxis()->SetMoreLogLabels(); fr.GetXaxis()->SetNoExponent(); fr.Draw("AXIS");
      TLine l; l.SetLineColor(cGrey); l.SetLineWidth(2); l.SetLineStyle(2); l.DrawLine(kBins[0], 1, kBins[kNB], 1); l.DrawLine(kBins[0], 0, kBins[kNB], 0);
      TGraph gm, gq; for(int k = 0; k < kNB; k++){ const double xc = sqrt(kBins[k]*kBins[k + 1]);
        if(collM[c][k].size() >= 3) gm.SetPoint(gm.GetN(), xc, Quant(collM[c][k], 0.5)); if(collQ[c][k].size() >= 3) gq.SetPoint(gq.GetN(), xc, Quant(collQ[c][k], 0.5)); }
      gm.SetLineColor(cMagenta); gm.SetLineWidth(3); gm.SetMarkerColor(cMagenta); gm.SetMarkerStyle(20); gm.SetMarkerSize(1.3); gm.Draw("LP SAME");
      gq.SetLineColor(cInk); gq.SetLineWidth(3); gq.SetLineStyle(7); gq.SetMarkerColor(cInk); gq.SetMarkerStyle(25); gq.SetMarkerSize(1.3); gq.Draw("LP SAME");
      PanelLabel(ClassName(c), 0.925);
      TLegend lg(0.15, 0.80, 0.96, 0.89); lg.SetNColumns(2); lg.SetBorderSize(0); lg.SetFillStyle(0); lg.SetTextFont(42); lg.SetTextSize(0.048);
      lg.AddEntry(&gm, "SIAB mates of p", "lp"); lg.AddEntry(&gq, "rest of p's quadrant", "lp"); lg.Draw();
      cv.Print(Form("%s/collateral_%c%s.pdf", out, c, fsuf)); cv.SetLogx(0); cv.SetTopMargin(0.12); }
  }
  // collateral table: rows = bins, columns M mates, M quad, Q mates, Q quad, U ..., P ...
  for(int k = 0; k < kNB; k++){ fprintf(tc, "%g--%g", kBins[k], kBins[k + 1]);
    for(char c : std::string("MQUP")) fprintf(tc, " & %s & %s", F(Quant(collM[c][k], 0.5), 2).c_str(), F(Quant(collQ[c][k], 0.5), 2).c_str());
    fprintf(tc, " \\\\\n"); }
  fprintf(tc, "\\bottomrule\n"); fprintf(tt, "\\bottomrule\n"); fclose(tc); fclose(tt); fclose(tb);
  { double mLo = 1e9, mHi = -1e9, qLo = 1e9, qHi = -1e9;   // collateral medians in the bins at and above 640 ADC, over the four classes
    for(char c : std::string("MQUP")) for(int k = 0; k < kNB; k++) if(kBins[k] >= 640){ const double m = Quant(collM[c][k], 0.5), q = Quant(collQ[c][k], 0.5);
      mLo = std::min(mLo, m); mHi = std::max(mHi, m); qLo = std::min(qLo, q); qHi = std::max(qHi, q); }
    Def("CollMatesHiLo", F(mLo, 2)); Def("CollMatesHiHi", F(mHi, 2)); Def("CollQuadHiLo", F(qLo, 2)); Def("CollQuadHiHi", F(qHi, 2)); }
  Def("AfterHiDev", F(100*afterHiDev, 1)); Def("SameHiLo", F(sameHiLo, 1)); Def("SameHiHi", F(sameHiHi, 1)); Def("NearHiMin", F(nearHiMin, 1));
  Def("DiffQUPLo", F(diffQUPlo, 3)); Def("DiffQUPHi", F(diffQUPhi, 3)); Def("DiffMLowLo", F(diffMlowLo, 3)); Def("DiffMLowHi", F(diffMlowHi, 3));
  Def("DiffMMid", F(diffMmid, 3)); Def("DiffMHighLo", F(diffMhiLo, 3)); Def("DiffMHighHi", F(diffMhiHi, 3));
  Def("AfterMidLo", F(afterMidLo, 2)); Def("AfterMidHi", F(afterMidHi, 2)); Def("DtPMax", F(dtPmax, 1)); Def("DtMQUMax", F(dtMQUmax, 1));
  Def("SplitADC", F(kSplit, 0));
  fclose(nf);
  printf("MakeWriteupFigures: wrote %s/numbers_data%s.tex, tab_amp_{M,Q,U,P}%s.tex, tab_coll%s.tex, tab_time%s.tex, bins%s.txt and the panels\n", out, fsuf, fsuf, fsuf, fsuf, fsuf);
}
