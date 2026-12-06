// =====================================================================================
//  ModeDiagram.C  (crosstalkremoval/multiprimary/Writeup, new 2026-11-09)
//  2026-11-09 step 3: all displayed/written values in ADC (were PE = ADC/24.1); cuts unchanged in PE
//
//  Mode A vs mode B on the four example events of the write-up, with the Friday code (build/code/fitNsource.h), for
//  the diagram (figures/mode_diagram_tikz.tex, your request 2026-11-09: "a diagram showing the difference between mode a
//  and mode b ... a before with the sources traces together, then ... the sources traces joined with the free parameters
//  and then show how the K is found ... then show the traces after; for mode A show how this is directly applied as K = 1
//  always") and for Appendix A ("how the mode that is not used is being calculated").
//
//  Per event, the steps of build/code/applytemplatesNsource.C (pedestals, FindSources, MakeSrc, Predict, Kof, correction,
//  rms) are repeated here with the same arithmetic, once per mode:
//    mode A (XKFIT 0): one joint fit with the other sources' crosstalk x 1 (kappa = 1); K measured once on the SIAB pixels
//                      without a source and applied to them; sources corrected x 1; quadrant x 1.
//    mode B (XKFIT 1): kappa = 1 -> fit -> K -> kappa = K -> fit ... until |K - kappa| < 0.001 (<= 20 rounds); SIAB pixels
//                      x K, sources x kappa, quadrant x 1.
//  CHECK (make_writeup.sh step 3b): the lines written to build/modes/mode{A,B}_lines.txt use the printf formats of
//  applytemplatesNsource.C VERBOSE and are compared with logs/example_events_modeA.log (applytemplatesNsource.C run with
//  XKFIT = 0) and logs/example_events.log (XKFIT = 1). They must be identical.
//
//  Output: figures/modes_*.pdf (panels of the diagram, event 0 of the list = the M = 2 example), figures/modes_numbers.tex
//  (every number in the diagram and in Appendix A), figures/tab_modes.tex (Appendix A table), build/modes/*.
//  Usage (make_writeup.sh step 3b): root -l -b -q 'ModeDiagram.C+("build/example_events.txt","build/example_labels.txt")'
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IPlotTools.h"
#include "../../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include "build/code/fitNsource.h"
#include <TFile.h>
#include <TTree.h>
#include <TCanvas.h>
#include <TGraph.h>
#include <TH1F.h>
#include <TBox.h>
#include <TLine.h>
#include <TLatex.h>
#include <TStyle.h>
#include <TColor.h>
#include <TSystem.h>
#include <TString.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <cmath>
#include <cstdio>

namespace md {
  const int    NPIX = fitN::kPixels, NS = fitN::kSamples, PPS = fitN::kPPS;
  const double ADCPE = fitN::kADCperPE, kFlatADC = 3, SECPE = 20;          // as applytemplatesNsource.C (secPE default 20)
  const double kResFirst = -50, kResLast = 700, kLateFirst = 50;            // as applytemplatesNsource.C
  const double kXkTol = 0.001; const int kXkMaxRounds = 20, kMinKPixels = 4;
  // colours as the event pages (applytemplatesNsource.C namespace an), plus two for the sources in the before / after panels
  const Color_t colData = kBlack, colModel = kRed+1, colOwn = kAzure+2, colCross = kGreen+2, colAfter = kMagenta+1, colK = kOrange+7,
                colPred = kRed+1, colSIAB = kViolet+1;
  const int colSrc[2] = {TColor::GetColor("#1b7f3b"), TColor::GetColor("#9a4a12")};   // primary green (as the pages' sources), secondary brown
  const int styleSrc[2] = {1, 2};                                                       // + solid / dashed, so colour is not the only key

  // one mode's result for one event
  struct KRes { double K = NAN, Kerr = NAN, Klate = NAN, sigAvg = NAN; int nAvg = 0, nS = 0; std::vector<double> avgY, avgZ; std::vector<int> used; };
  struct Mode {
    fitN::Result F; KRes K; double Kfirst = NAN; int rounds = 1; bool conv = false;
    std::vector<double> kappaR, KR; std::vector<std::vector<double>> AR;     // per round: factor in the fit, K after it, amplitudes (PE, kept for the 1e-9 test)
    std::vector<std::vector<double>> z; std::vector<int> corrected; double tref = 0;
    std::vector<double> sc, rmsA, peAfter; double mB = NAN, mA = NAN, mN = NAN, qB = NAN, qA = NAN, qN = NAN;
    std::vector<double> rawc, pedc;
  };

  TH1F* Frame(const char* nm, double x0, double x1, double lo, double hi, const char* xt, const char* yt, double ts = 0.06){
    TH1F* f = new TH1F(nm, "", 10, x0, x1); f->SetDirectory(0); f->SetBit(kCanDelete); const double sp = std::max(hi - lo, 0.5*ADCPE);
    f->SetMinimum(lo - 0.06*sp); f->SetMaximum(hi + 0.10*sp);
    f->GetXaxis()->SetTitle(xt); f->GetYaxis()->SetTitle(yt); f->GetXaxis()->SetTitleSize(ts); f->GetXaxis()->SetLabelSize(0.9*ts);
    f->GetYaxis()->SetTitleSize(ts); f->GetYaxis()->SetLabelSize(0.9*ts); f->GetYaxis()->SetTitleOffset(0.95); f->GetXaxis()->SetTitleOffset(1.0);
    f->GetXaxis()->SetNdivisions(505); f->GetYaxis()->SetNdivisions(505); f->Draw("AXIS"); return f; }
  TGraph* Line(const std::vector<double>& x, const std::vector<double>& y, int c, int w, int style = 1){
    TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetLineColor(c); g->SetLineWidth(w); g->SetLineStyle(style); g->SetBit(kCanDelete); return g; }
  TGraph* Points(const std::vector<double>& x, const std::vector<double>& y, int c, int style = 20, double size = 0.8){
    TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetMarkerColor(c); g->SetMarkerStyle(style); g->SetMarkerSize(size); g->SetBit(kCanDelete); return g; }
  void HLine(double x0, double x1, double y, int c, int style){ TLine* l = new TLine(x0, y, x1, y); l->SetLineColor(c); l->SetLineStyle(style); l->SetBit(kCanDelete); l->Draw(); }
  void Text(double x, double y, const char* s, double size, int c = kBlack, int align = 11){
    TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(size); t->SetTextColor(c); t->SetTextFont(42); t->SetTextAlign(align); t->SetBit(kCanDelete); t->Draw(); }
  // PDF with the page the shape of the canvas (else ROOT fits it on its 20 x 26 cm default paper, plot in a corner)
  void SavePDF(TCanvas& c, const char* path){ const double w = 20; gStyle->SetPaperSize(w, w*c.GetWh()/c.GetWw()); c.SaveAs(path); }
  // a number for numbers.tex: \def\Md<name>{value}
  std::vector<std::string> defs;
  std::vector<std::string> defNames;
  void Def(const char* name, const char* v){ for(auto& n : defNames) if(n == name) return; defNames.push_back(name); defs.push_back(Form("\\def\\Md%s{%s}", name, v)); }   // first value kept
  const char* MName(int m){ static const char* r[7] = {"Zero", "One", "Two", "Three", "Four", "Five", "Six"}; return m >= 0 && m < 7 ? r[m] : "X"; }   // TeX macro names take no digits
}

void ModeDiagram(const char* eventList = "build/example_events.txt", const char* labelList = "build/example_labels.txt",
                 const char* scanDir = "../scan_all/nights", const char* library = "../../library/CrosstalkTemplates_v1.root",
                 const char* outFig = "figures", const char* outBuild = "build/modes")
{
  using namespace md;
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0);
  gStyle->SetLineScalePS(0.6);                                  // PDF lines like the PNG pages (DECISIONS.md 34)
  gSystem->mkdir(outBuild, kTRUE); gSystem->mkdir(outFig, kTRUE);
  xtalk::Library lib; if(!lib.Open(library)) return;
  std::vector<std::string> nights, files, labels; std::vector<long> entries; std::vector<int> Ms;
  { std::ifstream in(eventList); std::string l; while(std::getline(in, l)){ std::istringstream ss(l); std::string n, f; long e; if(ss >> n >> f >> e){ nights.push_back(n); files.push_back(f); entries.push_back(e); } } }
  { std::ifstream in(labelList); std::string l; while(std::getline(in, l)){ std::istringstream ss(l); int m; std::string lab; if(ss >> m >> lab){ Ms.push_back(m); labels.push_back(lab); } } }
  if(nights.empty() || nights.size() != labels.size()){ printf("ModeDiagram: %zu events, %zu labels\n", nights.size(), labels.size()); return; }
  FILE* linesA = fopen(Form("%s/modeA_lines.txt", outBuild), "w"); FILE* linesB = fopen(Form("%s/modeB_lines.txt", outBuild), "w");
  std::vector<std::string> tab;    // rows of tab_modes.tex
  int nEv = 0, nChiLowerB = 0, nSibLowerB = 0, nQuaHigherB = 0, nSrcU = 0, nBetween = 0, nRoundOneSame = 0;   // Appendix A counts

  for(size_t ev = 0; ev < nights.size(); ev++){
    // ---- the event (as applytemplatesNsource.C reads it) ----
    TFile fin(Form("%s/%s/sources.root", scanDir, nights[ev].c_str())); TTree* t = (TTree*)fin.Get("sources"); if(!t){ printf("no tree for %s\n", nights[ev].c_str()); return; }
    char night[16], file[256]; Long64_t entry; Int_t N; static Short_t raw[NPIX*NS];
    t->SetBranchAddress("night", night); t->SetBranchAddress("file", file); t->SetBranchAddress("entry", &entry); t->SetBranchAddress("N", &N); t->SetBranchAddress("raw", raw);
    bool found = false; for(Long64_t k = 0; k < t->GetEntries() && !found; k++){ t->GetEntry(k); found = files[ev] == file && entries[ev] == entry; }
    if(!found){ printf("ModeDiagram: %s %s %ld not found\n", nights[ev].c_str(), files[ev].c_str(), entries[ev]); return; }
    const TString label = labels[ev].c_str();

    // 1. pedestals (applytemplatesNsource.C "---- 1. pedestals ----")
    std::vector<double> ped(NPIX, 0), rms(NPIX, 0); std::vector<char> ok(NPIX, 0);
    for(int c = 0; c < NPIX; c++){ const short* r = &raw[c*NS]; double s = 0; for(int n = 0; n <= 99; n++) s += r[n]; const double p = s/100;
      if(p < 3000 || p > 4100) continue; double v = 0; for(int n = 0; n <= 99; n++) v += (r[n]-p)*(r[n]-p); ped[c] = p; rms[c] = sqrt(v/100); ok[c] = 1; }
    auto yB = [&](int c, int n)->double{ return ped[c] - raw[c*NS + n]; };
    // 2. sources and classes
    fitN::Found S = fitN::FindSources(raw, ped, rms, ok, SECPE, kFlatADC, CameraBin);
    const int Ns = S.sources.size(), siab = S.sources[0]/PPS; int ax, ay; CameraBin(S.sources[0], &ax, &ay);
    std::vector<int> mates, quad, isSrc(NPIX, -1);
    for(int i = 0; i < Ns; i++) isSrc[S.sources[i]] = i;
    for(int p = 0; p < NPIX; p++){ int x, y; CameraBin(p, &x, &y);
      if(isSrc[p] >= 0) continue; else if(p/PPS == siab) mates.push_back(p); else if(x/8 == ax/8 && y/8 == ay/8) quad.push_back(p); }
    std::vector<int> receivers = S.sources; receivers.insert(receivers.end(), mates.begin(), mates.end()); receivers.insert(receivers.end(), quad.begin(), quad.end());
    std::vector<fitN::Src> init; for(int p : S.sources) init.push_back(fitN::MakeSrc(raw, p, ped[p], rms[p]));

    auto Predict = [&](Mode& M){ M.z.assign(NPIX, {}); M.corrected.assign(NPIX, 0);
      for(int c : receivers){ M.z[c].assign(NS, 0); if(!ok[c] || rms[c] < kFlatADC) continue;
        for(const fitN::Src& s : M.F.s){ if(s.pix == c) continue; const int cs = fitN::CaseFor(s, c); if(!fit2p::Row(lib, s.pix, cs, c)) continue; M.corrected[c]++;
          for(int n = 0; n < NS; n++) M.z[c][n] += lib.Predict(s.pix, cs, c, 10.0*n, s.Origin(), s.Apred()); } }
      M.tref = 1e300; for(const fitN::Src& s : M.F.s) M.tref = std::min(M.tref, s.sat ? s.thalf : 10.0*s.k0); };
    auto Kof = [&](const Mode& M, const std::vector<int>& set)->KRes{ KRes k; k.avgY.assign(NS, 0); k.avgZ.assign(NS, 0); double var = 0;
      for(int c : set){ if(!ok[c] || !M.corrected[c]) continue; k.used.push_back(c); k.nAvg++; var += pow(std::max(1.0, rms[c]), 2); for(int n = 0; n < NS; n++){ k.avgY[n] += yB(c, n); k.avgZ[n] += M.z[c][n]; } }
      if(k.nAvg < kMinKPixels) return k;
      for(int n = 0; n < NS; n++){ k.avgY[n] /= k.nAvg; k.avgZ[n] /= k.nAvg; } k.sigAvg = sqrt(var)/k.nAvg;
      double syz = 0, szz = 0, syzL = 0, szzL = 0;
      for(int n = 0; n < NS; n++){ const double u = 10.0*n - M.tref; if(u < kResFirst || u > kResLast) continue; syz += k.avgY[n]*k.avgZ[n]; szz += k.avgZ[n]*k.avgZ[n]; k.nS++;
        if(u >= kLateFirst){ syzL += k.avgY[n]*k.avgZ[n]; szzL += k.avgZ[n]*k.avgZ[n]; } }
      if(szz <= 0) return k;
      k.K = syz/szz; k.Klate = szzL > 0 ? syzL/szzL : NAN; return k; };
    auto Amps = [&](const fitN::Result& F){ std::vector<double> a; for(const fitN::Src& s : F.s) a.push_back(s.sat ? NAN : s.A/ADCPE); return a; };

    // 3. the two modes (applytemplatesNsource.C "---- 3. fit, mode B loop ----" with XKFIT = 0 and 1)
    Mode MD[2];
    for(int mode = 0; mode < 2; mode++){ Mode& M = MD[mode]; const int XKFIT = mode;
      M.F = fitN::FitSources(lib, raw, init, true, 1.0, 0); Predict(M); M.K = Kof(M, mates);
      M.kappaR.push_back(1.0); M.KR.push_back(M.K.K); M.AR.push_back(Amps(M.F));
      M.Kfirst = M.K.K; M.rounds = 1; M.conv = Ns == 1 || !XKFIT;
      if(XKFIT && Ns >= 2){ double xk = 1;
        for(int r = 1; r <= kXkMaxRounds; r++){ M.rounds = r;
          fprintf(linesB, "  round %d: cross terms x %.4f ->", r, xk); for(auto& s : M.F.s) { const TString av = s.sat ? TString::Format("%.2f", s.thalf - 10.0*M.F.s[0].k0) : TString::Format("%.2f", s.A); fprintf(linesB, " P%d %s %s", s.pix, s.sat ? "t_half" : "A", av.Data()); } fprintf(linesB, " -> K %.4f\n", M.K.K);
          if(!std::isfinite(M.K.K)) break;
          if(fabs(M.K.K - xk) < kXkTol){ M.conv = true; break; }
          xk = M.K.K; M.F = fitN::FitSources(lib, raw, init, true, xk, 0); Predict(M); M.K = Kof(M, mates);
          M.kappaR.push_back(xk); M.KR.push_back(M.K.K); M.AR.push_back(Amps(M.F)); } }
      // 4. correction ("---- 4. correction ----")
      M.sc.assign(NPIX, 1.0); const bool applyK = Ns >= 2 && std::isfinite(M.K.K);
      if(applyK) for(int c : mates) M.sc[c] = M.K.K;
      for(int p : S.sources) M.sc[p] = M.F.xscale;
      M.rawc.assign(NPIX*NS, 0); M.pedc = ped;
      for(int c = 0; c < NPIX; c++) for(int n = 0; n < NS; n++) M.rawc[c*NS + n] = raw[c*NS + n];
      for(int c : receivers){ if(!M.corrected[c]) continue; const bool satSrc = isSrc[c] >= 0 && M.F.s[isSrc[c]].sat;
        for(int n = 0; n < NS; n++){ if(satSrc && raw[c*NS + n] <= fit2p::kFloorADC) continue; M.rawc[c*NS + n] = raw[c*NS + n] + M.sc[c]*M.z[c][n]; }
        double s = 0; for(int n = 0; n <= 99; n++) s += M.rawc[c*NS + n]; M.pedc[c] = s/100; }
      auto yA = [&](int c, int n)->double{ return M.pedc[c] - M.rawc[c*NS + n]; };
      std::vector<double> rmsB(NPIX, NAN); M.rmsA.assign(NPIX, NAN);
      for(int c = 0; c < NPIX; c++){ if(!ok[c]) continue; double b = 0, a = 0; int k = 0;
        for(int n = 0; n < NS; n++){ const double u = 10.0*n - M.tref; if(u < kResFirst || u > kResLast) continue; b += yB(c,n)*yB(c,n); a += yA(c,n)*yA(c,n); k++; }
        rmsB[c] = sqrt(b/k); M.rmsA[c] = sqrt(a/k); }
      auto mean = [&](const std::vector<int>& set, const std::vector<double>& v, bool noise = false){ double s = 0; int m = 0; for(int c : set) if(ok[c] && M.corrected[c]){ s += noise ? rms[c] : v[c]; m++; } return m ? s/m : NAN; };
      M.mB = mean(mates, rmsB); M.mA = mean(mates, M.rmsA); M.mN = mean(mates, rmsB, true); M.qB = mean(quad, rmsB); M.qA = mean(quad, M.rmsA); M.qN = mean(quad, rmsB, true);
      M.peAfter.assign(Ns, NAN); for(int i = 0; i < Ns; i++){ const int p = S.sources[i]; double best = -1e9;
        for(int n = fit2p::kW0; n <= fit2p::kW1; n++) best = std::max(best, yB(p, n) - M.F.xscale*M.z[p][n]); M.peAfter[i] = best; }   // ADC
      // the VERBOSE lines of applytemplatesNsource.C (same formats), for the check against its logs
      FILE* o = mode ? linesB : linesA; const fitN::Result& F = M.F;
      fprintf(o, "  %s after %d rounds: fit x %.4f, K %.4f (K = 1 fit gave %.4f; K_late %.4f; %d non-source SIAB pixels)%s\n", M.conv ? "converged" : "NOT converged", M.rounds, F.xscale, M.K.K, M.Kfirst, M.K.Klate, M.K.nAvg, applyK ? "" : "  [K not applied]");
      for(int i = 0; i < Ns; i++){ const fitN::Src& s = F.s[i]; fprintf(o, "  %s P%d: raw %.1f ADC, after the others' crosstalk %.1f ADC; %s\n", i == 0 ? "primary  " : "secondary", s.pix, S.pe[i]*ADCPE, M.peAfter[i],
          s.sat ? Form("SATURATED floor run %d, t_half %+.2f ns", s.nFloor, s.thalf - 10.0*F.s[0].k0) : Form("A %.2f ADC (single %.2f), t0 %+.2f ns", s.A, s.A1, s.t - 10.0*F.s[0].k0)); }
      fprintf(o, "  rms -50..+700 ns: %zu non-source SIAB pixels %.2f -> %.2f ADC (noise %.2f); %zu quadrant %.2f -> %.2f ADC (noise %.2f); joint chi2/ndf %.2f (single %.2f), flags %s\n",
              mates.size(), M.mB, M.mA, M.mN, quad.size(), M.qB, M.qA, M.qN, F.ndf ? F.chi2w/F.ndf : NAN, F.ndfSingle ? F.chi2wSingle/F.ndfSingle : NAN, F.Flags().c_str());
    }
    const Mode& A = MD[0]; const Mode& B = MD[1];
    printf("%s (M = %d): mode A K %.4f, mode B kappa %.4f K %.4f (%d rounds)\n", label.Data(), Ns, A.K.K, B.F.xscale, B.K.K, B.rounds);

    // ---- table row (Appendix A) ----
    auto chi = [](const fitN::Result& F){ return F.ndf ? F.chi2w/F.ndf : NAN; };
    { TString lab = label; lab.ReplaceAll("_", "\\_");
      tab.push_back(Form("%d & \\texttt{%s} & A & 1 & %.3f & 1 & %.2f & %.0f & %.0f \\\\", Ns, lab.Data(), A.K.K, chi(A.F), A.mA, A.qA));
      tab.push_back(Form(" & %d SIAB, %d quadrant px & B & %.3f & %.3f & %d & %.2f & %.0f & %.0f \\\\", (int)mates.size(), (int)quad.size(), B.F.xscale, B.K.K, B.rounds, chi(B.F), B.mA, B.qA));
      TString src = " & \\multicolumn{8}{p{0.80\\textwidth}}{\\raggedright ";   // explained once in the table caption
      for(int i = 0; i < Ns; i++){ const fitN::Src& a = A.F.s[i]; const fitN::Src& b = B.F.s[i];
        src += Form("%sP%d %s, %.0f\\,/\\,%.0f", i ? "; " : "", a.pix, a.sat ? "SAT" : Form("%.0f\\,/\\,%.0f (%.0f)", a.A, b.A, a.A1), A.peAfter[i], B.peAfter[i]); }
      src += "} \\\\"; tab.push_back(src.Data()); if(ev + 1 < nights.size()) tab.push_back("\\addlinespace"); }
    // counts: B vs A on every example event; mode A = round 1 of mode B (same fit, same K)?
    nEv++; if(chi(B.F) < chi(A.F)) nChiLowerB++; if(B.mA < A.mA) nSibLowerB++; if(B.qA > A.qA) nQuaHigherB++;
    { bool same = fabs(B.KR[0] - A.K.K) < 1e-12; for(int i = 0; i < Ns; i++) if(!A.F.s[i].sat) same = same && fabs(B.AR[0][i] - A.F.s[i].A/ADCPE) < 1e-9; if(same) nRoundOneSame++; }
    for(int i = 0; i < Ns; i++){ const fitN::Src& a = A.F.s[i]; const fitN::Src& b = B.F.s[i]; if(a.sat) continue; nSrcU++;
      if(a.A <= b.A && b.A <= a.A1) nBetween++; }
    // numbers of every example event (Appendix A text)
    { const char* e = MName(Ns);
      Def(Form("Label%s", e), TString(label).ReplaceAll("_", "\\_").Data()); Def(Form("M%s", e), Form("%d", Ns));
      Def(Form("KA%s", e), Form("%.3f", A.K.K)); Def(Form("KB%s", e), Form("%.3f", B.K.K)); Def(Form("KappaB%s", e), Form("%.3f", B.F.xscale));
      Def(Form("Rounds%s", e), Form("%d", B.rounds)); Def(Form("ChiA%s", e), Form("%.2f", chi(A.F))); Def(Form("ChiB%s", e), Form("%.2f", chi(B.F)));
      Def(Form("ChiS%s", e), Form("%.2f", A.F.ndfSingle ? A.F.chi2wSingle/A.F.ndfSingle : NAN));
      Def(Form("SibA%s", e), Form("%.0f", A.mA)); Def(Form("SibB%s", e), Form("%.0f", B.mA)); Def(Form("SibBefore%s", e), Form("%.0f", A.mB)); Def(Form("SibN%s", e), Form("%.0f", A.mN));
      Def(Form("QuaA%s", e), Form("%.0f", A.qA)); Def(Form("QuaB%s", e), Form("%.0f", B.qA)); }

    if(ev != 0) continue;   // the diagram: the first event of the list (the M = 2 example)
    // =================================================================================================
    // ---- diagram panels, event 0 ----
    const int k0 = A.F.s[0].k0; auto tns = [&](int n){ return 10.0*(n - k0); };
    const int p1 = S.sources[0], p2 = Ns > 1 ? S.sources[1] : -1;
    const TString tAx = Form("time after P%d's peak sample [ns]", p1);
    // numbers for the diagram
    Def("Event", TString(label).ReplaceAll("_", "\\_").Data()); Def("Night", night);
    Def("PrimPix", Form("%d", p1)); Def("SecPix", Form("%d", p2)); Def("PrimRaw", Form("%.0f", S.pe[0]*ADCPE)); Def("SecRaw", Form("%.0f", S.pe[1]*ADCPE));
    Def("NSiab", Form("%d", A.K.nAvg)); Def("NQuad", Form("%d", (int)quad.size()));
    for(int mode = 0; mode < 2; mode++){ const Mode& M = MD[mode]; const char* L = mode ? "B" : "A";
      Def(Form("Aone%s", L), Form("%.0f", M.F.s[0].A)); Def(Form("Atwo%s", L), Form("%.0f", M.F.s[1].A));
      Def(Form("Tone%s", L), Form("%+.2f", M.F.s[0].t - 10.0*k0)); Def(Form("Ttwo%s", L), Form("%+.2f", M.F.s[1].t - 10.0*k0));
      Def(Form("PeOne%s", L), Form("%.0f", M.peAfter[0])); Def(Form("PeTwo%s", L), Form("%.0f", M.peAfter[1]));
      Def(Form("Kappa%s", L), Form("%.3f", M.F.xscale)); Def(Form("K%s", L), Form("%.3f", M.K.K)); Def(Form("Chi%s", L), Form("%.2f", chi(M.F)));
      Def(Form("Sib%s", L), Form("%.0f", M.mA)); Def(Form("Qua%s", L), Form("%.0f", M.qA)); }
    Def("AoneS", Form("%.0f", A.F.s[0].A1)); Def("AtwoS", Form("%.0f", A.F.s[1].A1)); Def("ChiS", Form("%.2f", A.F.ndfSingle ? A.F.chi2wSingle/A.F.ndfSingle : NAN));
    Def("SibBefore", Form("%.0f", A.mB)); Def("SibNoise", Form("%.0f", A.mN)); Def("QuaBefore", Form("%.0f", A.qB));
    Def("RoundsB", Form("%d", B.rounds));
    { TString r; for(size_t i = 0; i < B.kappaR.size(); i++) r += Form("%s$r{=}%zu$: $\\kappa = %.4f \\to K = %.4f$", i ? "; " : "", i + 1, B.kappaR[i], B.KR[i]); Def("RoundList", r.Data()); }

    const double wx0 = -150, wx1 = 450;
    std::vector<double> tx; std::vector<int> tn; for(int n = 0; n < NS; n++){ const double tt = tns(n); if(tt < wx0 || tt > wx1) continue; tx.push_back(tt); tn.push_back(n); }
    const double TS = 0.085;   // text size, fraction of the pad height (the panels are about 3.5 cm high in the note)
    // (1) before: the sources' traces together; labels in the right strip, off the data
    { TCanvas c("cb", "", 1700, 540); c.SetMargin(0.085, 0.19, 0.23, 0.05); double lo = 0, hi = 0; std::vector<std::vector<double>> v(Ns);
      for(int i = 0; i < Ns; i++) for(int n : tn){ v[i].push_back(yB(S.sources[i], n)); lo = std::min(lo, v[i].back()); hi = std::max(hi, v[i].back()); }
      TH1F* f = Frame("fb", wx0, wx1, lo, hi, tAx.Data(), "signal [ADC]", TS); f->GetYaxis()->SetTitleOffset(0.48); HLine(wx0, wx1, 0, kGray+1, 2);
      for(int i = Ns - 1; i >= 0; i--) Line(tx, v[i], colSrc[i], 3, styleSrc[i])->Draw("L"); gPad->RedrawAxis();
      for(int i = 0; i < Ns; i++){ TLine* l = new TLine(); l->SetBit(kCanDelete); l->SetLineColor(colSrc[i]); l->SetLineStyle(styleSrc[i]); l->SetLineWidth(3);
        l->DrawLineNDC(0.825, 0.845 - 0.36*i, 0.87, 0.845 - 0.36*i);
        Text(0.88, 0.82 - 0.36*i, Form("#bf{P%d}", S.sources[i]), TS); Text(0.88, 0.73 - 0.36*i, i == 0 ? "primary" : "secondary", 0.85*TS, kGray+2);
        Text(0.88, 0.645 - 0.36*i, Form("raw %.0f ADC", S.pe[i]*ADCPE), 0.85*TS, kGray+2); }
      SavePDF(c, Form("%s/modes_before.pdf", outFig)); }
    // (2) the joint fit, one canvas per mode, one pad per source: data, own pulse, kappa x the other's crosstalk, model, window.
    //     The free parameters (A, t) are written above the frame.
    const double fx0 = -100, fx1 = 250;
    double flo = 0, fhi = 0;   // common y range of both modes
    for(int mode = 0; mode < 2; mode++) for(int i = 0; i < Ns; i++) for(int n = 0; n < NS; n++){ const double tt = tns(n); if(tt < fx0 || tt > fx1) continue;
      flo = std::min(flo, std::min(yB(S.sources[i], n), MD[mode].F.xscale*MD[mode].z[S.sources[i]][n])); fhi = std::max(fhi, yB(S.sources[i], n)); }
    for(int mode = 0; mode < 2; mode++){ const Mode& M = MD[mode]; TCanvas c(Form("cf%d", mode), "", 1600, 640);
      for(int i = 0; i < Ns && i < 2; i++){ c.cd(); TPad* pd = new TPad(Form("pf%d%d", mode, i), "", 0.5*i, 0, 0.5*i + 0.5, 1); pd->SetBit(kCanDelete);
        pd->SetMargin(0.18, 0.03, 0.22, 0.27); pd->Draw(); pd->cd(); const fitN::Src& s = M.F.s[i]; const std::vector<float>* P = lib.Primary(s.pix);
        std::vector<double> x, y, cr, own, model;
        for(int n = 0; n < NS; n++){ const double tt = tns(n); if(tt < fx0 || tt > fx1) continue; x.push_back(tt); y.push_back(yB(s.pix, n));
          cr.push_back(M.F.xscale*M.z[s.pix][n]); const double o = s.A*xtalk::Interp(*P, 10.0*n - s.t); own.push_back(o); model.push_back(o + cr.back()); }
        TH1F* fr = Frame(Form("ff%d%d", mode, i), fx0, fx1, flo, fhi, "time [ns]", "signal [ADC]", TS); fr->GetYaxis()->SetTitleOffset(0.95);
        TBox* w = new TBox(10.0*(s.k0 + fit2p::kFitFirst - k0) - 5, fr->GetMinimum(), 10.0*(s.k0 + fit2p::kFitLast - k0) + 5, fr->GetMaximum());
        w->SetFillColorAlpha(kYellow, 0.30); w->SetLineWidth(0); w->SetBit(kCanDelete); w->Draw();
        HLine(fx0, fx1, 0, kGray+1, 2); Line(x, cr, colCross, 3)->Draw("L"); Line(x, own, colOwn, 2)->Draw("L"); Line(x, model, colModel, 3)->Draw("L");
        Points(x, y, colData, 20, 1.0)->Draw("P"); pd->RedrawAxis();
        Text(0.18, 0.90, Form("#bf{P%d} (%s)", s.pix, i == 0 ? "primary" : "secondary"), TS);
        Text(0.18, 0.79, Form("#color[%d]{A = %.0f ADC,  t = %+.2f ns}", colModel, s.A, s.t - 10.0*k0), TS); }
      SavePDF(c, Form("%s/modes_fit%s.pdf", outFig, mode ? "B" : "A")); }
    // (3) how K is found: Ybar, Zbar, K Zbar of the SIAB pixels without a source (as ksum_explained.png panel b)
    const double kx0 = -150, kx1 = 600;
    double klo = 0, khi = 0;
    for(int mode = 0; mode < 2; mode++) for(int n = 0; n < NS; n++){ const double tt = tns(n); if(tt < kx0 || tt > kx1) continue;
      for(double v : {MD[mode].K.avgY[n], MD[mode].K.avgZ[n]}){ klo = std::min(klo, v); khi = std::max(khi, v); } }
    for(int mode = 0; mode < 2; mode++){ const Mode& M = MD[mode]; TCanvas c(Form("ck%d", mode), "", 1600, 520); c.SetMargin(0.11, 0.03, 0.25, 0.05);
      std::vector<double> x, vY, vZ, vK; for(int n = 0; n < NS; n++){ const double tt = tns(n); if(tt < kx0 || tt > kx1) continue; x.push_back(tt);
        vY.push_back(M.K.avgY[n]); vZ.push_back(M.K.avgZ[n]); vK.push_back(M.K.K*M.K.avgZ[n]); }
      TH1F* f = Frame(Form("fk%d", mode), kx0, kx1, klo, khi, "time [ns]", "average [ADC]", TS); f->GetYaxis()->SetTitleOffset(0.55); HLine(kx0, kx1, 0, kGray+1, 2);
      Line(x, vZ, colPred, 3, 7)->Draw("L"); Line(x, vK, colK, 3)->Draw("L"); Line(x, vY, kBlack, 3)->Draw("L"); gPad->RedrawAxis();
      SavePDF(c, Form("%s/modes_K%s.pdf", outFig, mode ? "B" : "A")); }
    // (4) after: left the sources (thick light grey = before), right the SIAB pixels without a source (purple), their average
    //     before (thick grey) and after (black). Same y ranges in both modes.
    double alo = 0, ahi = 0, slo = 0, shi = 0;
    for(int mode = 0; mode < 2; mode++){ const Mode& M = MD[mode];
      for(int n : tn){ for(int i = 0; i < Ns; i++){ const int p = S.sources[i]; const double v = (M.pedc[p] - M.rawc[p*NS + n]); alo = std::min(alo, v); ahi = std::max(ahi, v); }
        for(int c : M.K.used){ const double b = yB(c, n), a = (M.pedc[c] - M.rawc[c*NS + n]); slo = std::min(slo, std::min(a, b)); shi = std::max(shi, std::max(a, b)); } } }
    for(int mode = 0; mode < 2; mode++){ const Mode& M = MD[mode]; TCanvas c(Form("ca%d", mode), "", 1600, 640);
      auto yAm = [&](int ch, int n){ return (M.pedc[ch] - M.rawc[ch*NS + n]); };
      c.cd(); TPad* pl = new TPad(Form("pal%d", mode), "", 0, 0, 0.5, 1); pl->SetBit(kCanDelete); pl->SetMargin(0.18, 0.03, 0.22, 0.27); pl->Draw(); pl->cd();
      TH1F* fa = Frame(Form("fa%d", mode), wx0, wx1, alo, ahi, "time [ns]", "signal [ADC]", TS); fa->GetYaxis()->SetTitleOffset(0.95); HLine(wx0, wx1, 0, kGray+1, 2);
      for(int i = Ns - 1; i >= 0; i--){ std::vector<double> b, a; for(int n : tn){ b.push_back(yB(S.sources[i], n)); a.push_back(yAm(S.sources[i], n)); }
        Line(tx, b, kGray, 5, 1)->Draw("L"); Line(tx, a, colSrc[i], 2, styleSrc[i])->Draw("L"); }
      pl->RedrawAxis(); Text(0.18, 0.90, "#bf{the sources}", TS);
      Text(0.18, 0.79, Form("#color[%d]{P%d %.0f ADC},  #color[%d]{P%d %.0f ADC}", colSrc[0], p1, M.peAfter[0], colSrc[1], p2, M.peAfter[1]), TS);
      c.cd(); TPad* pr = new TPad(Form("par%d", mode), "", 0.5, 0, 1, 1); pr->SetBit(kCanDelete); pr->SetMargin(0.18, 0.03, 0.22, 0.27); pr->Draw(); pr->cd();
      TH1F* fs = Frame(Form("fs%d", mode), wx0, wx1, slo, shi, "time [ns]", "signal [ADC]", TS); fs->GetYaxis()->SetTitleOffset(0.95); HLine(wx0, wx1, 0, kGray+1, 2);
      std::vector<double> avB(tn.size(), 0), avA(tn.size(), 0);
      for(int ch : M.K.used){ std::vector<double> a; for(size_t j = 0; j < tn.size(); j++){ a.push_back(yAm(ch, tn[j])); avA[j] += a.back()/M.K.nAvg; avB[j] += yB(ch, tn[j])/M.K.nAvg; }
        Line(tx, a, colSIAB, 1)->Draw("L"); }
      Line(tx, avB, kGray+1, 5)->Draw("L"); Line(tx, avA, kBlack, 3)->Draw("L"); pr->RedrawAxis();
      Text(0.18, 0.90, Form("#bf{%d SIAB pixels, no source}", M.K.nAvg), TS);
      Text(0.18, 0.79, Form("mean rms %.0f #rightarrow %.0f ADC", M.mB, M.mA), TS);
      SavePDF(c, Form("%s/modes_after%s.pdf", outFig, mode ? "B" : "A")); }
  }
  fclose(linesA); fclose(linesB);
  Def("NEv", Form("%d", nEv)); Def("NChiLowerB", Form("%d", nChiLowerB)); Def("NSibLowerB", Form("%d", nSibLowerB)); Def("NQuaHigherB", Form("%d", nQuaHigherB));
  Def("NSrcU", Form("%d", nSrcU)); Def("NBetween", Form("%d", nBetween)); Def("NRoundOneSame", Form("%d", nRoundOneSame));
  // the two-primary comparison the choice of mode B was made on (../../twoprimary/compare_modes/P116_P117/compare_summary.txt, compareXK.C):
  // joint chi2/ndf of the events with an unsaturated primary, A / B / single
  { std::ifstream in("../../twoprimary/compare_modes/P116_P117/compare_summary.txt"); std::string l; int line = 0;
    while(std::getline(in, l)){ line++; if(l.empty() || l[0] == '#') continue; std::istringstream ss(l); std::string e, m; int pix, sat; double Aq, tq, A1, cj, cs;
      if(!(ss >> e >> m >> pix >> sat >> Aq >> tq >> A1 >> cj >> cs)) continue; if(e != "0036" && e != "0031") continue;
      const char* E = e == "0036" ? "Six" : "One";   // 0036 / 0031
      Def(Form("TwoPChi%s%s", m.c_str(), E), Form("%.2f", cj)); Def(Form("TwoPChiS%s", E), Form("%.2f", cs)); Def(Form("TwoPLine%s%s", m.c_str(), E), Form("%d", line)); } }
  { FILE* o = fopen(Form("%s/tab_modes.tex", outFig), "w");
    fprintf(o, "%% Written by ModeDiagram.C -- do not edit. Mode A and mode B re-computed on the example events with the Friday code.\n");
    fprintf(o, "\\begin{tabular}{l l c r r r r r r}\n\\toprule\n$M$ & event & mode & $\\kappa$ & $K$ & rounds & joint & \\multicolumn{2}{c}{rms after (ADC)} \\\\\n");
    fprintf(o, " & & & & & & $\\chi^2/\\nu$ & SIAB & quadrant \\\\\n\\midrule\n");
    for(auto& l : tab) fprintf(o, "%s\n", l.c_str());
    fprintf(o, "\\bottomrule\n\\end{tabular}\n"); fclose(o); }
  { FILE* o = fopen(Form("%s/modes_numbers.tex", outFig), "w"); fprintf(o, "%% Written by ModeDiagram.C -- do not edit.\n"); for(auto& d : defs) fprintf(o, "%s\n", d.c_str()); fclose(o); }
  printf("== Wrote %s/modes_*.pdf, %s/tab_modes.tex, %s/modes_numbers.tex, %s/mode{A,B}_lines.txt\n", outFig, outFig, outFig, outBuild);
}
