// =====================================================================================
//  plotInjection.C  (crosstalkremoval/allsignal/injection, new 2026-11-17) - plan ~/.claude/plans/okay-create-a-plan-soft-reef.md
//  Pages of the injection test (injectAllSignal.C). One PDF per class, classes never overlaid (user 2026-11-17), one plot per page.
//    InjectionValidation_<c>.pdf   1 A reconstructed vs A_true (log-log 5-6000 ADC)   2 page 1 with EVERY fitted point (user 2026-11-24: symmetric-log
//                                  y, linear for |A_rec| < 10 ADC, so A_rec <= 0 shows)   3 t reconstructed vs t_true   (the requested scatter plots)
//                                  4 page 3 again in 10 ns cells centred on the trace samples (sample n = 10 n ns; user 2026-11-18)
//                                  5/6 the same before the correction   7/8 the other of after / difference
//                                  9 A_rec/A_true vs A_true (median + 16-84 % per log bin)   10 t_rec - t_true vs A_true
//                                  11 A_rec/A_true vs dt   12 the model's own A_i vs A_true
//                                  13/14 rms(y1 - y0) / rms(injected crosstalk) in p's SIAB mates / quadrant pixels vs A_true (only crosstalk removed?)
//      (page numbers below this list that are dated before 2026-11-24 count without page 2: their page n >= 2 is now n + 1)
//      NSB band (user 2026-11-24 "include the nsb as a light brown band ... taken from reconstruction on quadrants that have no primary signal"):
//      n = A_host (the same own-pulse fit on the host trace, no injection) of every class-U row (pixel in a quadrant with no primaries), 16-84 %
//      of all U rows of the input; drawn on page 9 (A_rec/A_true vs A_true, every class) as 1 + n/A_true, light brown, under the points,
//      and on pages 1 and 2 (A_rec vs A_true) as C + n (user 2026-11-24).
//      reconstructed = xtalk::FitPrimary of the injected pixel's corrected trace ("after") for M, Q, U; for P (pulse added to a real
//      primary) the difference trace host corrected - injected corrected ("diff"), because "after" holds the host primary too.
//    Examples_<c>.pdf   per example injection (spread over A_true) 2 pages: (a) the traces directly in raw ADC (host raw, raw + injection,
//                       injection only, corrected; raw - A P and host corrected removed 2026-11-23, the raw - A P gap is a log line),
//                       (b) difference vs truth.
//    Page 1 of every PDF carries the key of the four classes M, Q, U, P (ClassKey, user 2026-11-23).
//    2026-11-24 (user; backup plotInjection.C.bak20261124_prepoisson): photon-statistics reference lines, grey dashed. N_pe = A/g photoelectrons,
//      Poisson sigma_N = sqrt(N_pe) -> sigma_A = sqrt(A/g) g = sqrt(g A) ADC; g = ADC per photoelectron (argument adcPerPE, default 25 = the user's
//      44 V value; 41.5 V: 12.5 = 25 x 11.05/22.1, the ratio of GAIN_REF in MergedData/scripts/IncludeCalibrationData/AddSiPMInfoToEvents.cpp:50).
//      Every A vs A_true scatter page: y = A_true +- sqrt(A_true/g) g. Page 8 (A_rec/A_true vs A_true): 1 +- sqrt(g/A_true) (= the same lines
//      divided by A_true) in place of the +-10 % lines. Note text (user 2026-11-24): C +- A_error, A_error = sqrt(g C), C = A_true in ADC.
//      Perfect recovery (y = x, ratio 1, offset 0) is SOLID (dashed = Poisson); on every scatter page (Scatter, ScatterAll) both are black and drawn on top of the band and the points (2026-11-24).
//      2026-11-24 later (user; backup .bak20261124_preratiolit): page 9 dashed lines = 1 +- sqrt(1/(g C)) (the user's formula, 25x narrower than
//      page 1's lines / C); pages 6 and 8 (time before / from the other trace) coloured by A_true like page 3; NSB band kept (free-time fit) with a
//      caveat line on pages 1, 2, 9.
//      Page 3 (t_rec vs t_true; "page 2" before the all-points page): points coloured by A_true in the doubling bins of injection_numbers.txt, light -> dark = low -> high
//      (one-hue ramp of the page's quantity colour), legend in the right margin. Optional tag (e.g. "41.5 V hosts") goes into the class bracket of every title: [M | 41.5 V hosts].
//    injection_numbers.txt   per class and A_true bin: N, median and 16/84 % of A_rec/A_true, median and 16/84 % of t_rec - t_true.
//  Input <indir>/injections.txt (+ traces*.root). Usage: ./run_plotInjection.sh <indir> [examples per class]
//  Colours = one per quantity in BOTH PDFs (user 2026-11-17): before orange, after (corrected) blue, difference (host corr. - injected corr.) aqua,
//  truth (injection term A P) black dashed, model's own A_i yellow, crosstalk subtracted magenta, host context grey; medians/bands black.
//  (dataviz palette.md categorical slots 1-5); each trace also has its own line style.
// =====================================================================================
#include <TCanvas.h>
#include <TGraph.h>
#include <TH1F.h>
#include <TH2F.h>
#include <TROOT.h>
#include <TLine.h>
#include <TLatex.h>
#include <TLegend.h>
#include <TFile.h>
#include <TChain.h>
#include <TStyle.h>
#include <TColor.h>
#include <TSystem.h>
#include <TMath.h>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <map>
#include <algorithm>
#include <cmath>
#include <functional>

namespace pinj {
  struct Table {
    std::vector<std::string> cols; std::vector<std::vector<std::string>> rows; std::map<std::string, int> idx;
    int Col(const std::string& n) const { auto it = idx.find(n); return it == idx.end() ? -1 : it->second; }
    double D(size_t r, const std::string& n) const { const int c = Col(n); if(c < 0 || c >= (int)rows[r].size()) return NAN; const std::string& s = rows[r][c];
      if(s == "nan" || s == "-nan") return NAN; return atof(s.c_str()); }
    std::string S(size_t r, const std::string& n) const { const int c = Col(n); return (c < 0 || c >= (int)rows[r].size()) ? std::string() : rows[r][c]; }
  };
  inline Table Read(const std::string& fn){ Table T; std::ifstream in(fn); std::string l;
    while(std::getline(in, l)){ if(l.empty()) continue;
      if(l[0] == '#'){ if(T.cols.empty() && l.rfind("# label class", 0) == 0){ std::istringstream ss(l.substr(2)); std::string w; while(ss >> w){ T.idx[w] = T.cols.size(); T.cols.push_back(w); } } continue; }
      std::istringstream ss(l); std::vector<std::string> v; std::string w; while(ss >> w) v.push_back(w); T.rows.push_back(v); }
    return T; }
  inline const char* ClassTitle(char c){ switch(c){ case 'M': return "M: SIAB mates of a primary (non-primary pixels in a SIAB with primaries)";
      case 'Q': return "Q: quadrant pixels (a SIAB without primaries in a quadrant with primaries)"; case 'U': return "U: untouched quadrant (no primaries there, control)";
      case 'P': return "P: pulse added on top of a real primary"; } return "?"; }
  inline double Quant(std::vector<double> v, double q){ if(v.empty()) return NAN; std::sort(v.begin(), v.end()); const double x = q*(v.size() - 1); const size_t i = (size_t)x; const double f = x - i;
    return i + 1 < v.size() ? v[i]*(1 - f) + v[i + 1]*f : v[i]; }
  const int cBlue = TColor::GetColor("#2a78d6"), cOrange = TColor::GetColor("#eb6834"), cAqua = TColor::GetColor("#1baf7a"), cYellow = TColor::GetColor("#eda100"), cMagenta = TColor::GetColor("#e87ba4"),
            cGrey = TColor::GetColor("#9a9a94"), cInk = TColor::GetColor("#2b2b29"), cMuted = TColor::GetColor("#6b6b66");
  const int cBrown = TColor::GetColor("#e6d5bd");   // light brown: the NSB band (user 2026-11-24), opaque, drawn under everything
  // note line in the bottom margin (never on the data)
  inline void Note(const char* s, double y = 0.035){ TLatex t; t.SetNDC(); t.SetTextFont(42); t.SetTextSize(0.024); t.SetTextColor(cMuted); t.DrawLatex(0.08, y, s); }
  // the four classes on page 1 of every PDF (user 2026-11-23 "on the first page put what M, P, Q and U stand for"); wording = ClassTitle and
  // injectAllSignal.C:8-11 (roles kMate / kQuad / kOther / kPrimary). Four note lines (one per class), the lowest at y.
  inline void ClassKey(double y){
    Note("M = SIAB mate: a non-primary pixel in a SIAB with primaries", y + 0.09);
    Note("Q = quadrant pixel: a pixel of a SIAB without primaries, in a quadrant with primaries", y + 0.06);
    Note("U = untouched quadrant: a pixel of a quadrant with no primaries (control)", y + 0.03);
    Note("P = primary: the pulse is added on top of a real unsaturated primary", y); }
  std::string gTag;   // e.g. "41.5 V hosts": appended to every page title (plotInjection argument tag)
  inline void Title(const char* s){ TLatex t; t.SetNDC(); t.SetTextFont(42); t.SetTextSize(0.034); t.SetTextColor(cInk);
    std::string x = s; if(!gTag.empty() && x.size() > 3 && x[0] == '[' && x[2] == ']') x.insert(2, " | " + gTag);   // "[M] ..." -> "[M | 41.5 V hosts] ..."
    t.DrawLatex(0.08, 0.955, x.c_str()); }
  // reference curve y = f(x) over [x0, x1] (log-spaced points if logx), drawn grey dashed where y0 < y < y1 (2026-11-24, Poisson lines)
  // col/width: the A_rec vs A_true pages draw it in ink on top of the points (user 2026-11-24 "I can't see the solid line ... and the
  // ADC + sqrt(ADC*25)": the opaque NSB band hid y = x and the dense points hid both lines); ratio pages keep grey 3 px.
  template<class F> inline void Curve(F f, double x0, double x1, double y0, double y1, bool logx, int col = -1, int width = 3){
    TGraph* g = new TGraph(); const int n = 300;
    for(int i = 0; i <= n; i++){ const double x = logx ? x0*pow(x1/x0, (double)i/n) : x0 + (x1 - x0)*i/n, y = f(x);
      if(std::isfinite(y) && y > y0 && y < y1) g->SetPoint(g->GetN(), x, y); }
    g->SetLineColor(col < 0 ? cGrey : col); g->SetLineStyle(2); g->SetLineWidth(width); if(g->GetN() > 1) g->Draw("L SAME"); }
  // one-hue ramp of a quantity colour, k = 0 (light tint) .. n-1 (dark shade); the light end keeps 45 % of the colour (dataviz: ordinal
  // ramps start no lighter than ~2:1 on white), the dark end = the colour x 0.55 (2026-11-24, time page coloured by A_true)
  inline int Ramp(int col, int k, int n){ const TColor* c = gROOT->GetColor(col); const double t = n > 1 ? (double)k/(n - 1) : 1;
    auto mix = [](double a, double b, double f){ return a + (b - a)*f; }; double rgb[3] = {c->GetRed(), c->GetGreen(), c->GetBlue()}, o[3];
    for(int i = 0; i < 3; i++) o[i] = t < 0.5 ? mix(0.55 + 0.45*rgb[i], rgb[i], 2*t) : mix(rgb[i], 0.55*rgb[i], 2*t - 1);
    return TColor::GetColor((Float_t)o[0], (Float_t)o[1], (Float_t)o[2]); }
}

void plotInjection(const char* indir, int nEx = 5, double adcPerPE = 25, const char* tag = "")
{
  using namespace pinj;
  gTag = tag ? tag : ""; printf("plotInjection: %g ADC per photoelectron (Poisson lines), tag '%s'\n", adcPerPE, gTag.c_str());
  gStyle->SetPaperSize(28, 19.14);   // = the 1200 x 820 canvas (default A4 portrait shrank the page)
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gStyle->SetFrameLineColor(cGrey); gStyle->SetAxisColor(cGrey, "XY"); gStyle->SetLabelColor(cInk, "XY");
  gStyle->SetTitleColor(cInk, "XY"); gStyle->SetLabelFont(42, "XY"); gStyle->SetTitleFont(42, "XY"); gStyle->SetTitleSize(0.042, "XY"); gStyle->SetLabelSize(0.036, "XY");
  gStyle->SetTitleOffset(1.05, "X"); gStyle->SetTitleOffset(1.15, "Y"); gStyle->SetLineScalePS(1.0);
  const Table T = Read(Form("%s/injections.txt", indir));
  printf("plotInjection: %zu rows, %zu columns from %s/injections.txt\n", T.rows.size(), T.cols.size(), indir);
  FILE* num = fopen(Form("%s/injection_numbers.txt", indir), "w");
  fprintf(num, "# plotInjection.C: per class and A_true bin (doubling, 10-5120 ADC). rec = after (M, Q, U) / diff (P) fit. ratio = A_rec/A_true; dt_fit = t_rec - t_true (ns).\n"
               "# class A_lo A_hi N ratio_median ratio_p16 ratio_p84 frac_off_more_than_10pct dtfit_median dtfit_p16 dtfit_p84 | before: ratio_median | diff: ratio_median\n");
  const double binsA[] = {10, 20, 40, 80, 160, 320, 640, 1280, 2560, 5120}; const int nB = 9;   // doubling bins over the whole range (10 ADC .. saturation)

  // NSB from the reconstruction on quadrants with no primary signal: A_host of the class-U rows (user 2026-11-24)
  double nsbLo = NAN, nsbHi = NAN, nsbMed = NAN; int nsbN = 0;
  { std::vector<double> v; for(size_t r = 0; r < T.rows.size(); r++) if(T.S(r, "class") == "U"){ const double a = T.D(r, "A_host"); if(std::isfinite(a)) v.push_back(a); }
    nsbN = v.size(); if(nsbN){ nsbLo = Quant(v, 0.16); nsbHi = Quant(v, 0.84); nsbMed = Quant(v, 0.5); }
    printf("plotInjection: NSB (A_host of %d class-U rows): 16 %% %.2f, median %.2f, 84 %% %.2f ADC\n", nsbN, nsbLo, nsbMed, nsbHi); }
  for(char c : std::string("MQUP")){
    std::vector<size_t> R; for(size_t r = 0; r < T.rows.size(); r++) if(T.S(r, "class") == std::string(1, c)) R.push_back(r);
    if(R.empty()){ printf("  class %c: no rows\n", c); continue; }
    const std::string head = c == 'P' ? "diff" : "after", other = c == 'P' ? "after" : "diff";
    const char* headTxt = c == 'P' ? "difference trace (host corr. - injected corr.)" : "corrected trace";   // short: the title must fit the page
    const TString pdf = Form("%s/InjectionValidation_%c.pdf", indir, c);
    TCanvas cv("cv", "", 1200, 820); cv.SetLeftMargin(0.10); cv.SetRightMargin(0.04); cv.SetBottomMargin(0.21); cv.SetTopMargin(0.08);
    cv.Print(pdf + "[");
    auto Vec = [&](const std::string& n){ std::vector<double> v; for(size_t r : R) v.push_back(T.D(r, n)); return v; };
    const std::vector<double> At = Vec("A_true"), tt = Vec("t_true"), dt = Vec("dt");
    bool firstPage = true;   // page 1 gets the class key (ClassKey) in a 0.12 taller bottom margin
    // bottom notes (top to bottom), one line each 0.03 apart, the last at y = 0.015; page 1 adds the class key above them (2026-11-24: the
    // number of lines decides the bottom margin, 3 lines = the old 0.21 / 0.33)
    auto Notes = [&](const std::vector<std::string>& L){ const int n = L.size(); for(int i = 0; i < n; i++) Note(L[i].c_str(), 0.015 + 0.03*(n - 1 - i));
      if(firstPage) ClassKey(0.015 + 0.03*n); };
    auto Margin = [&](int nLines){ return 0.12 + 0.03*nLines + (firstPage ? 0.12 : 0); };
    const std::string poisTxt = Form("Poisson spread of N = C/%g photoelectrons, C = A_{true} in ADC", adcPerPE);
    // caveat line under every NSB legend line (user 2026-11-24 later: keep the free-time band, say its bias): FitOwn, injectAllSignal.C:73-77
    const std::string nsbCav = "n: the same free-time fit as A_{rec} (k_{0} = largest sample in 230-250), so on an empty pixel it picks the largest noise upswing (n biased up)";
    const std::string nsbTxt = Form("n = 16-84 %% of the fit on class-U pixels without injection: %.1f .. %.1f ADC (median %.1f, N %d)", nsbLo, nsbHi, nsbMed, nsbN);
    // NSB band on an amplitude page (user 2026-11-24 "can the nsb also be shaded on the A rec vs A true plot"): C + n for n in [nsbLo, nsbHi],
    // T = the y transform of the page (identity on page 1, symmetric log on page 2), clamped to the frame; light brown, under everything
    auto NSBBandA = [&](std::function<double(double)> T, double x0, double x1, double ylo, double yhi){
      TGraph* gb = new TGraph(); const int n = 300;
      for(int i = 0; i <= n; i++){ const double a = x0*pow(x1/x0, (double)i/n); gb->SetPoint(gb->GetN(), a, std::min(yhi, std::max(ylo, T(a + nsbHi)))); }
      for(int i = n; i >= 0; i--){ const double a = x0*pow(x1/x0, (double)i/n); gb->SetPoint(gb->GetN(), a, std::min(yhi, std::max(ylo, T(a + nsbLo)))); }
      gb->SetFillColor(cBrown); gb->SetLineColor(cBrown); gb->Draw("F SAME"); };   // notation C, A_error: user 2026-11-24
    // scatter page: x vs y, log axes for amplitude. pois: + grey dashed y = x +- sqrt(x/g) g (2026-11-24). cA: points coloured by A_true in the
    // doubling bins binsA (one-hue ramp of col, legend in the right margin; low amplitudes drawn first) instead of the single colour col.
    auto Scatter = [&](const std::vector<double>& x, const std::vector<double>& y, bool logA, const char* xt, const char* yt, const char* title, const char* note,
                       double x0, double x1, double y0, double y1, bool diag, bool thr, int col, bool pois, const std::vector<double>* cA, bool nsb){
      const bool drawNSB = nsb && nsbN > 0 && logA;
      std::vector<std::string> L = {note, ""};
      if(pois) L.push_back(Form("black dashed: C #pm A_{error}, A_{error} = #sqrt{%g C}: %s", adcPerPE, poisTxt.c_str()));
      if(drawNSB){ L.push_back("light brown: NSB = C + n, " + nsbTxt); L.push_back(nsbCav); }
      std::string last = std::string(diag ? "black solid: y = x (perfect recovery). " : "") + (thr ? "grey dotted: 240 ADC (raw amplitude rule for a primary outside the trigger SIAB)." : "")
                         + (cA ? "colour = A_{true} bin (legend at the right), low amplitudes drawn first." : "");
      if(!last.empty()) L.push_back(last);
      cv.Clear(); cv.SetBottomMargin(Margin(L.size())); cv.SetRightMargin(cA ? 0.17 : 0.04); cv.SetLogx(logA); cv.SetLogy(logA);
      TH1F fr("fr", "", 10, x0, x1); fr.SetMinimum(y0); fr.SetMaximum(y1);
      fr.GetXaxis()->SetTitle(xt); fr.GetYaxis()->SetTitle(yt); fr.GetXaxis()->SetMoreLogLabels(); fr.GetYaxis()->SetMoreLogLabels();
      fr.GetXaxis()->SetNoExponent(); fr.GetYaxis()->SetNoExponent(); fr.Draw("AXIS");
      if(drawNSB){ NSBBandA([](double v){ return v; }, x0, x1, y0, y1); fr.Draw("AXIS SAME"); }
      if(thr){ TLine l; l.SetLineColor(cGrey); l.SetLineStyle(3); l.SetLineWidth(2); l.DrawLine(240, y0, 240, y1); }
      const int nG = cA ? nB : 1; std::vector<TGraph> g(nG); int nOut = 0, nBad = 0;
      for(size_t i = 0; i < x.size(); i++){ if(!std::isfinite(x[i]) || !std::isfinite(y[i])){ nBad++; continue; }
        if(x[i] < x0 || x[i] > x1 || y[i] < y0 || y[i] > y1){ nOut++; continue; }
        int k = 0; if(cA){ const double a = (*cA)[i]; while(k + 1 < nB && a >= binsA[k + 1]) k++; }   // below 10 ADC -> bin 0, above 5120 -> last bin
        g[k].SetPoint(g[k].GetN(), x[i], y[i]); }
      int nShown = 0; for(auto& gg : g) nShown += gg.GetN();
      TLegend lg(0.835, 0.30, 0.995, 0.90); lg.SetBorderSize(0); lg.SetFillStyle(0); lg.SetTextFont(42); lg.SetTextSize(0.027); lg.SetHeader("A_{true} (ADC)");
      for(int k = 0; k < nG; k++){ const int ck = cA ? Ramp(col, k, nB) : col;
        g[k].SetMarkerStyle(20); g[k].SetMarkerSize(0.9); g[k].SetMarkerColorAlpha(ck, cA ? 0.85 : 0.75); if(g[k].GetN()) g[k].Draw("P SAME");
        if(cA) lg.AddEntry(&g[k], Form("%g-%g (%d)", binsA[k], binsA[k + 1], g[k].GetN()), "p"); }
      // reference lines ON TOP of the band and the points, in ink (2026-11-24, user could not see them under the band / points)
      if(diag){ TLine l; l.SetLineColor(cInk); l.SetLineStyle(1); l.SetLineWidth(2); l.DrawLine(std::max(x0, y0), std::max(x0, y0), std::min(x1, y1), std::min(x1, y1)); }
      if(pois){ const double g = adcPerPE; Curve([g](double a){ return a + sqrt(g*a); }, x0, x1, y0, y1, logA, cInk, 2); Curve([g](double a){ return a - sqrt(g*a); }, x0, x1, y0, y1, logA, cInk, 2); }
      if(cA) lg.Draw();
      Title(title);
      L[1] = Form("%d points shown, %d outside the axes, %d not fitted", nShown, nOut, nBad);
      Notes(L);
      cv.Print(pdf); cv.SetLogx(0); cv.SetLogy(0); cv.SetBottomMargin(0.21); cv.SetRightMargin(0.04); firstPage = false; };
    // page 2 (user 2026-11-24 "a second version of the plot that includes all points"): page 1 with every fitted injection. Page 1's log y axis
    // cannot show A_rec <= 0 (fits of faint pulses in noise). Here y is symmetric log: Y = sign(y) log10(1 + |y|/c), c = kSymC = 10 ADC
    // (linear for |y| << c, log10 for |y| >> c); the frame's own y labels are hidden and the ticks/labels are drawn at Y(value) in NDC.
    // Reference lines as page 1 (y = x, Poisson y = x +- sqrt(x/g) g, which crosses 0 at x = g), plus a grey solid line at y = 0.
    auto ScatterAll = [&](const std::vector<double>& x, const std::vector<double>& y, const char* xt, const char* yt, const char* title, const char* note, int col){
      const double kSymC = 10, x0 = 5, x1 = 6000;
      auto Y = [kSymC](double v){ return (v < 0 ? -1 : 1)*log10(1 + fabs(v)/kSymC); };
      double ymin = 0, ymax = x1; int nBad = 0, nNeg = 0, nSmall = 0, nN = 0;
      for(size_t i = 0; i < x.size(); i++){ if(!std::isfinite(x[i]) || !std::isfinite(y[i])){ nBad++; continue; } nN++;
        ymin = std::min(ymin, y[i]); ymax = std::max(ymax, y[i]); nNeg += y[i] <= 0; nSmall += y[i] > 0 && y[i] < 5; }
      const double Y0 = Y(ymin) - 0.04*(Y(ymax) - Y(ymin)), Y1 = Y(ymax) + 0.04*(Y(ymax) - Y(ymin));
      std::vector<std::string> L = {note, Form("all %d fitted injections shown: %d with A_{rec} #leq 0 and %d with 0 < A_{rec} < 5 ADC (below page 1's axis), %d not fitted", nN, nNeg, nSmall, nBad),
        Form("y axis symmetric log: linear for |A_{rec}| < %g ADC, log outside (tick labels in ADC)", kSymC),
        Form("black dashed: C #pm A_{error}, A_{error} = #sqrt{%g C}: %s", adcPerPE, poisTxt.c_str()),
        nsbN > 0 ? "light brown: NSB = C + n, " + nsbTxt : std::string("no class-U rows: no NSB band"), nsbN > 0 ? nsbCav : std::string(""),
        "black solid: y = x (perfect recovery). grey solid: y = 0. grey dotted: 240 ADC (raw amplitude rule for a primary outside the trigger SIAB)."};
      cv.Clear(); const double bm = Margin(L.size()), lm = cv.GetLeftMargin(), tm = cv.GetTopMargin(); cv.SetBottomMargin(bm); cv.SetLogx(1); cv.SetLogy(0);
      TH1F fr("fr", "", 10, x0, x1); fr.SetMinimum(Y0); fr.SetMaximum(Y1); fr.GetXaxis()->SetTitle(xt); fr.GetYaxis()->SetTitle(yt);
      fr.GetXaxis()->SetMoreLogLabels(); fr.GetXaxis()->SetNoExponent(); fr.GetYaxis()->SetLabelSize(0); fr.GetYaxis()->SetTickLength(0); fr.Draw("AXIS");
      auto Line = [&](std::function<double(double)> f, int style, int width, int lc){ TGraph* g = new TGraph(); const int n = 300;
        for(int i = 0; i <= n; i++){ const double a = x0*pow(x1/x0, (double)i/n), v = Y(f(a)); if(v > Y0 && v < Y1) g->SetPoint(g->GetN(), a, v); }
        g->SetLineColor(lc); g->SetLineStyle(style); g->SetLineWidth(width); if(g->GetN() > 1) g->Draw("L SAME"); };
      if(nsbN > 0){ NSBBandA(Y, x0, x1, Y0, Y1); fr.Draw("AXIS SAME"); }
      const double g = adcPerPE;
      Line([](double){ return 0.0; }, 1, 1, cGrey);
      { TLine l; l.SetLineColor(cGrey); l.SetLineStyle(3); l.SetLineWidth(2); l.DrawLine(240, Y0, 240, Y1); }
      TGraph gp; for(size_t i = 0; i < x.size(); i++) if(std::isfinite(x[i]) && std::isfinite(y[i])) gp.SetPoint(gp.GetN(), x[i], Y(y[i]));
      gp.SetMarkerStyle(20); gp.SetMarkerSize(0.9); gp.SetMarkerColorAlpha(col, 0.75); if(gp.GetN()) gp.Draw("P SAME");
      // y = x and the Poisson lines ON TOP of the band and the points, in ink (2026-11-24, as page 1)
      Line([](double a){ return a; }, 1, 2, cInk);
      Line([g](double a){ return a + sqrt(g*a); }, 2, 2, cInk); Line([g](double a){ return a - sqrt(g*a); }, 2, 2, cInk);
      // y ticks and labels in NDC: majors 0, +-10^k (labelled), minors +-2, 5 x 10^k
      auto ndc = [&](double v){ return bm + (Y(v) - Y0)/(Y1 - Y0)*(1 - bm - tm); };
      TLatex lab; lab.SetNDC(); lab.SetTextFont(42); lab.SetTextSize(0.036); lab.SetTextColor(cInk); lab.SetTextAlign(32);
      TLine tk; tk.SetLineColor(cGrey);
      std::vector<double> maj = {0}; for(double d = 10; d <= 1e5; d *= 10){ maj.push_back(d); maj.push_back(-d); }
      for(double v : maj){ const double yn = ndc(v); if(Y(v) < Y0 || Y(v) > Y1) continue; tk.DrawLineNDC(lm, yn, lm + 0.015, yn);
        lab.DrawLatex(lm - 0.008, yn, v == 0 ? "0" : Form("%g", v)); }
      for(double d = 1; d <= 1e4; d *= 10) for(double m : {2.0, 5.0}) for(double sgn : {1.0, -1.0}){ const double v = sgn*m*d; if(fabs(v) < kSymC || Y(v) < Y0 || Y(v) > Y1) continue;
        tk.DrawLineNDC(lm, ndc(v), lm + 0.008, ndc(v)); }
      Title(title); Notes(L);
      cv.Print(pdf); cv.SetLogx(0); cv.SetBottomMargin(0.21); firstPage = false; };
    // ratio / residual page with the median and 16-84 % band per bin of x. pois: grey dashed 1 +- sqrt(g/x) (2026-11-24, ratio vs A_true; band unused then)
    auto Band = [&](int col, const std::vector<double>& x, const std::vector<double>& y, bool logx, const double* bx, int nb, const char* xt, const char* yt, const char* title,
                    const char* note, double y0, double y1, double ref, double band, bool pois, bool nsb){
      const bool drawNSB = nsb && nsbN > 0;
      cv.Clear(); cv.SetBottomMargin(Margin(3 + (pois ? 1 : 0) + (drawNSB ? 2 : 0))); cv.SetLogx(logx); TH1F fr("fr", "", 10, bx[0], bx[nb]); fr.SetMinimum(y0); fr.SetMaximum(y1); fr.GetXaxis()->SetTitle(xt); fr.GetYaxis()->SetTitle(yt);
      fr.GetXaxis()->SetMoreLogLabels(); fr.GetXaxis()->SetNoExponent(); fr.Draw("AXIS");
      if(drawNSB){ TGraph* gb = new TGraph(); const int n = 300;   // NSB band 1 + n/A_true, n in [nsbLo, nsbHi], clamped to the frame
        for(int i = 0; i <= n; i++){ const double a = logx ? bx[0]*pow(bx[nb]/bx[0], (double)i/n) : bx[0] + (bx[nb] - bx[0])*i/n; gb->SetPoint(gb->GetN(), a, std::min(y1, std::max(y0, 1 + nsbHi/a))); }
        for(int i = n; i >= 0; i--){ const double a = logx ? bx[0]*pow(bx[nb]/bx[0], (double)i/n) : bx[0] + (bx[nb] - bx[0])*i/n; gb->SetPoint(gb->GetN(), a, std::min(y1, std::max(y0, 1 + nsbLo/a))); }
        gb->SetFillColor(cBrown); gb->SetLineColor(cBrown); gb->Draw("F SAME"); fr.Draw("AXIS SAME"); }
      TLine l; l.SetLineColor(cGrey); l.SetLineWidth(2); l.SetLineStyle(1); l.DrawLine(bx[0], ref, bx[nb], ref);
      // 2026-11-24 later (user chose, after being told it is 25x narrower than page 1's lines / C = 1 +- sqrt(g/C)): 1 +- sqrt(1/(g C)) as written
      if(pois){ const double g = adcPerPE; Curve([g, ref](double a){ return ref*(1 + sqrt(1/(g*a))); }, bx[0], bx[nb], y0, y1, logx);
        Curve([g, ref](double a){ return ref*(1 - sqrt(1/(g*a))); }, bx[0], bx[nb], y0, y1, logx); }
      else if(band > 0){ l.SetLineStyle(3); l.DrawLine(bx[0], ref*(1 + band), bx[nb], ref*(1 + band)); l.DrawLine(bx[0], ref*(1 - band), bx[nb], ref*(1 - band)); }
      TGraph g; int nOut = 0; for(size_t i = 0; i < x.size(); i++){ if(!std::isfinite(x[i]) || !std::isfinite(y[i])) continue; if(y[i] < y0 || y[i] > y1){ nOut++; continue; } g.SetPoint(g.GetN(), x[i], y[i]); }
      g.SetMarkerStyle(20); g.SetMarkerSize(0.7); g.SetMarkerColorAlpha(col, 0.45); if(g.GetN()) g.Draw("P SAME");
      TGraph med, lo, hi;
      for(int k = 0; k < nb; k++){ std::vector<double> v; for(size_t i = 0; i < x.size(); i++) if(std::isfinite(y[i]) && x[i] >= bx[k] && x[i] < bx[k + 1]) v.push_back(y[i]);
        if(v.size() < 3) continue; const double xc = logx ? sqrt(bx[k]*bx[k + 1]) : 0.5*(bx[k] + bx[k + 1]);
        med.SetPoint(med.GetN(), xc, Quant(v, 0.5)); lo.SetPoint(lo.GetN(), xc, Quant(v, 0.16)); hi.SetPoint(hi.GetN(), xc, Quant(v, 0.84)); }
      for(TGraph* gg : {&lo, &hi}){ gg->SetLineColor(cInk); gg->SetLineWidth(2); gg->SetLineStyle(7); if(gg->GetN() > 1) gg->Draw("L SAME"); }
      med.SetLineColor(cInk); med.SetLineWidth(3); med.SetMarkerStyle(21); med.SetMarkerSize(1.1); med.SetMarkerColor(cInk); if(med.GetN()) med.Draw("LP SAME");
      Title(title);
      char bt[64] = ""; if(band > 0 && !pois) snprintf(bt, sizeof bt, ", dotted: +-%g %%", 100*band);
      std::vector<std::string> L = {note, Form("%d points shown, %d outside the axes", g.GetN(), nOut)};
      if(pois) L.push_back(Form("grey dashed: 1 #pm #sqrt{1/(%g C)}, C = A_{true} in ADC", adcPerPE));
      if(drawNSB){ L.push_back("light brown: NSB = 1 + n/C, " + nsbTxt); L.push_back(nsbCav); }
      L.push_back(Form("black: median per bin (squares, solid) and 16 %% / 84 %% (dashed; >= 3 points per bin). grey solid: %g%s", ref, bt));
      Notes(L);
      cv.Print(pdf); cv.SetLogx(0); cv.SetBottomMargin(0.21); };
    // page 3 (user 2026-11-18): t_rec vs t_true in 10 ns cells centred on the trace samples. Sample n sits at 10 n ns (Examples pages,
    // injectAllSignal.C:225 round(t_true/10)), so cell n = [10 n - 5, 10 n + 5) ns and "same sample" = lround(t_rec/10) == lround(t_true/10).
    auto TimeBins = [&](const std::vector<double>& x, const std::vector<double>& y, const std::vector<double>& A, double tlo, double thi, int col,
                        const char* yt, const char* title, const char* note){
      const double aSplit = 160;   // ADC; above it the time spread is within +-3 ns for M, Q, U (injection_numbers.txt, batch250)
      const int nx = (int)lround((thi - tlo)/10) + 1, ny = nx + 4;   // y axis = x axis +- 20 ns, as on the scatter page
      cv.Clear(); cv.SetRightMargin(0.13); cv.SetBottomMargin(0.25); cv.SetLogz(1);   // taller bottom margin: 4 note lines
      TH2F h("hTB", "", nx, tlo - 5, thi + 5, ny, tlo - 25, thi + 25);
      h.GetXaxis()->SetTitle("t_{true} (ns; 10 ns cells centred on the trace samples)"); h.GetYaxis()->SetTitle(yt);
      h.GetZaxis()->SetTitle("injections per cell"); h.GetZaxis()->SetTitleOffset(0.9);
      int nOut = 0, nBad = 0, n[2] = {0, 0}, same[2] = {0, 0}, near[2] = {0, 0};   // [0] all, [1] A_true >= aSplit
      for(size_t i = 0; i < x.size(); i++){ if(!std::isfinite(x[i]) || !std::isfinite(y[i])){ nBad++; continue; }
        const long d = labs(lround(y[i]/10) - lround(x[i]/10));
        for(int k = 0; k < 2; k++) if(k == 0 || A[i] >= aSplit){ n[k]++; same[k] += d == 0; near[k] += d <= 1; }
        if(y[i] < tlo - 25 || y[i] >= thi + 25){ nOut++; continue; } h.Fill(x[i], y[i]); }
      // sequential palette: a light tint of the page's quantity colour -> the colour itself (blue = after, aqua = difference)
      const TColor* cc = gROOT->GetColor(col); double st[2] = {0, 1}, pr[2] = {0.88 + 0.12*cc->GetRed(), cc->GetRed()},
        pg[2] = {0.88 + 0.12*cc->GetGreen(), cc->GetGreen()}, pb[2] = {0.88 + 0.12*cc->GetBlue(), cc->GetBlue()};
      TColor::CreateGradientColorTable(2, st, pr, pg, pb, 99);
      h.Draw("COLZ");
      TLine l; l.SetLineColor(cGrey); l.SetLineStyle(1); l.SetLineWidth(2); l.DrawLine(tlo - 5, tlo - 5, thi + 5, thi + 5);
      Title(title);
      auto P = [](int a, int b){ return b > 0 ? 100.0*a/b : NAN; };
      Note(Form("%s", note), 0.105);
      Note(Form("%d injections shown, %d outside the axes, %d not fitted", n[0] - nOut, nOut, nBad), 0.075);
      Note(Form("t_{rec} in the same sample as t_{true}: %.1f %% of all, %.1f %% with A_{true} #geq %g ADC.  Within 1 sample: %.1f %% / %.1f %%",
                P(same[0], n[0]), P(same[1], n[1]), aSplit, P(near[0], n[0]), P(near[1], n[1])), 0.045);
      Note("grey solid: t_{rec} = t_{true}. Colour = injections per 10 ns x 10 ns cell (log scale); cell n = 10 n #pm 5 ns (sample n at 10 n ns).", 0.015);
      cv.Print(pdf); cv.SetLogz(0); cv.SetRightMargin(0.04); cv.SetBottomMargin(0.21); };

    const std::vector<double> AH = Vec("A_" + head), tH = Vec("t_" + head), AB = Vec("A_before"), tB = Vec("t_before"), AO = Vec("A_" + other), tO = Vec("t_" + other), AM = Vec("A_model");
    double tlo = 1e9, thi = -1e9; for(double v : tt) if(std::isfinite(v)){ tlo = std::min(tlo, v); thi = std::max(thi, v); } tlo = 10*floor((tlo - 20)/10); thi = 10*ceil((thi + 20)/10);
    const TString cls = ClassTitle(c);
    const int colHead = c == 'P' ? cAqua : cBlue, colOther = c == 'P' ? cBlue : cAqua;   // one colour per quantity in both PDFs: before orange, after blue, diff aqua
    Scatter(At, AH, true, "A_{true} (ADC)", "A_{rec} (ADC)", Form("[%c] reconstructed vs true amplitude; A_{rec} = own-pulse fit of the %s", c, headTxt),
            cls, 5, 6000, 5, 6000, true, true, colHead, true, nullptr, true);
    ScatterAll(At, AH, "A_{true} (ADC)", "A_{rec} (ADC, symmetric log)", Form("[%c] reconstructed vs true amplitude, ALL points; A_{rec} = own-pulse fit of the %s", c, headTxt), cls, colHead);
    Scatter(tt, tH, false, "t_{true} (ns)", "t_{rec} (ns)", Form("[%c] reconstructed vs true time; t_{rec} = own-pulse fit of the %s", c, headTxt),
            cls, tlo, thi, tlo - 20, thi + 20, true, false, colHead, false, &At, false);
    TimeBins(tt, tH, At, tlo, thi, colHead, "t_{rec} (ns; 10 ns cells)",
             Form("[%c] reconstructed vs true time in 10 ns sample cells; t_{rec} = own-pulse fit of the %s trace", c, c == 'P' ? "difference" : "corrected"), cls);
    Scatter(At, AB, true, "A_{true} (ADC)", "A_{before} (ADC)", Form("[%c] BEFORE the correction: own-pulse fit of the raw trace + injection, amplitude", c), cls, 5, 6000, 5, 6000, true, true, cOrange, true, nullptr, false);
    Scatter(tt, tB, false, "t_{true} (ns)", "t_{before} (ns)", Form("[%c] BEFORE the correction: own-pulse fit of the raw trace + injection, time", c), cls, tlo, thi, tlo - 20, thi + 20, true, false, cOrange, false, &At, false);
    Scatter(At, AO, true, "A_{true} (ADC)", Form("A_{%s} (ADC)", other.c_str()), Form("[%c] amplitude from the %s", c, other == "diff" ? "difference trace (noise and host light cancel)" : "corrected trace (holds the host primary too)"),
            cls, 5, c == 'P' ? 20000 : 6000, 5, c == 'P' ? 20000 : 6000, true, true, colOther, true, nullptr, false);
    Scatter(tt, tO, false, "t_{true} (ns)", Form("t_{%s} (ns)", other.c_str()), Form("[%c] time from the %s", c, other == "diff" ? "difference trace" : "corrected trace (holds the host primary too)"),
            cls, tlo, thi, tlo - 20, thi + 20, true, false, colOther, false, &At, false);
    std::vector<double> ratio, dtf; for(size_t i = 0; i < At.size(); i++){ ratio.push_back(AH[i]/At[i]); dtf.push_back(tH[i] - tt[i]); }
    Band(colHead, At, ratio, true, binsA, nB, "A_{true} (ADC)", "A_{rec} / A_{true}", Form("[%c] amplitude ratio vs A_{true} (%s)", c, head.c_str()), cls, 0, 2.5, 1, 0.10, true, true);
    Band(colHead, At, dtf, true, binsA, nB, "A_{true} (ADC)", "t_{rec} - t_{true} (ns)", Form("[%c] time offset vs A_{true} (%s)", c, head.c_str()), cls, -15, 15, 0, 0, false, false);
    const double binsT[] = {0, 5, 10, 15, 20, 25, 30};
    Band(colHead, dt, ratio, false, binsT, 6, "dt = t_{true} - t_{brightest pixel} (ns)", "A_{rec} / A_{true}", Form("[%c] amplitude ratio vs injection delay (%s)", c, head.c_str()), cls, 0, 2.5, 1, 0.10, false, false);
    Scatter(At, AM, true, "A_{true} (ADC)", "A_{model} (ADC)", Form("[%c] the crosstalk model's own-signal A_{i} of the pixel (pixels.txt A_ADC)", c), cls, 5, c == 'P' ? 20000 : 6000, 5, c == 'P' ? 20000 : 6000, true, true, cYellow, true, nullptr, false);
    // 11-12: the other half - only the crosstalk removed? rms of the change of the receivers' corrected traces / rms of the injected crosstalk
    for(int q = 0; q < 2; q++){ const std::vector<double> xi = Vec(q ? "xt_inj_rms_quad" : "xt_inj_rms_mates"), lf = Vec(q ? "left_rms_quad" : "left_rms_mates");
      std::vector<double> fr; for(size_t i = 0; i < At.size(); i++) fr.push_back(xi[i] > 0 ? lf[i]/xi[i] : NAN);
      Band(cAqua, At, fr, true, binsA, nB, "A_{true} (ADC)", "rms(y_{1} - y_{0}) / rms(injected crosstalk)",
           Form("[%c] crosstalk left in p's %s after the correction", c, q ? "quadrant pixels (other SIABs)" : "SIAB mates"),
           Form("%s  |  0 = the injected crosstalk removed and nothing else changed", cls.Data()), 0, 2, 0, 0, false, false); }
    cv.Print(pdf + "]");
    // numbers
    const std::vector<double> AD = Vec("A_diff");
    for(int k = 0; k < nB; k++){ std::vector<double> r, d, rb, ro; for(size_t i = 0; i < At.size(); i++) if(At[i] >= binsA[k] && At[i] < binsA[k + 1]){ if(std::isfinite(ratio[i])) r.push_back(ratio[i]);
        if(std::isfinite(dtf[i])) d.push_back(dtf[i]); rb.push_back(AB[i]/At[i]); ro.push_back(AD[i]/At[i]); }
      int off = 0; for(double v : r) off += fabs(v - 1) > 0.10;
      fprintf(num, "%c %g %g %zu %.4f %.4f %.4f %.4f %.3f %.3f %.3f | %.4f | %.4f\n", c, binsA[k], binsA[k + 1], r.size(), Quant(r, 0.5), Quant(r, 0.16), Quant(r, 0.84), r.empty() ? NAN : (double)off/r.size(),
              Quant(d, 0.5), Quant(d, 0.16), Quant(d, 0.84), Quant(rb, 0.5), Quant(ro, 0.5)); }
    printf("  class %c: %zu rows -> %s (14 pages)\n", c, R.size(), pdf.Data());
  }
  fclose(num);

  // ---- example traces ----
  TChain ch("inj"); ch.Add(Form("%s/traces*.root", indir));
  if(ch.GetEntries() == 0){ printf("plotInjection: no traces*.root, no example pages\n"); return; }
  char label[128]; Char_t cls; Int_t pix; Double_t A, t; Float_t raw[512], rawI[512], c0[512], c1[512], tru[512], x0[512], x1[512]; Double_t fit[8];
  ch.SetBranchAddress("label", label); ch.SetBranchAddress("cls", &cls); ch.SetBranchAddress("pix", &pix); ch.SetBranchAddress("A_true", &A); ch.SetBranchAddress("t_true", &t);
  ch.SetBranchAddress("raw", raw); ch.SetBranchAddress("raw_inj", rawI); ch.SetBranchAddress("corr0", c0); ch.SetBranchAddress("corr1", c1); ch.SetBranchAddress("truth", tru);
  ch.SetBranchAddress("xsub0", x0); ch.SetBranchAddress("xsub1", x1); ch.SetBranchAddress("fit", fit);
  std::map<char, std::vector<std::pair<double, Long64_t>>> byC; for(Long64_t e = 0; e < ch.GetEntries(); e++){ ch.GetEntry(e); byC[cls].push_back({A, e}); }
  auto Ped = [](const Float_t* v){ double s = 0; for(int n = 0; n <= 99; n++) s += v[n]; return s/100; };
  for(auto& kv : byC){ const char c = kv.first; auto v = kv.second; std::sort(v.begin(), v.end());
    std::vector<Long64_t> pick; const int m = std::min((int)v.size(), nEx); for(int i = 0; i < m; i++) pick.push_back(v[m == 1 ? 0 : (size_t)lround(i*(v.size() - 1.0)/(m - 1))].second);
    const TString pdf = Form("%s/Examples_%c.pdf", indir, c);
    TCanvas cv("ce", "", 1200, 820); cv.SetLeftMargin(0.09); cv.SetRightMargin(0.28); cv.SetBottomMargin(0.25); cv.SetTopMargin(0.08); cv.Print(pdf + "[");
    bool firstPage = true;   // page 1 gets the class key (ClassKey) in a 0.12 taller bottom margin
    for(Long64_t e : pick){ ch.GetEntry(e);
      const double pr = Ped(raw), pi = Ped(rawI), p1 = Ped(c1);
      const int n0 = std::max(0, (int)(t/10) - 30), n1 = std::min(511, (int)(t/10) + 50);
      TGraph gR, gB, gA, gT, gD, gJ;
      // (a) the traces directly, raw ADC as the model gets them (user 2026-11-17: "show the traces directly ... ensure everything is being added
      // correctly"): host raw, raw + injection (the model's input), injection only, corrected (after; the correction = after - (raw + injection)).
      // 2026-11-23 user "remove raw - AP from the plot and host corrected": those two lines, their legend entries and notes are gone (backup
      // plotInjection.C.bak20261123_prerawAP). The raw - A P check (largest gap to raw + injection, <= 0.5 ADC = whole-ADC rounding) is kept
      // as an EXAMPLE CHECK line in the log only.
      double ymin = 1e9, ymax = -1e9, gap = 0;
      for(int n = n0; n <= n1; n++){ const double x = 10.0*n;
        gR.SetPoint(gR.GetN(), x, raw[n]); gB.SetPoint(gB.GetN(), x, rawI[n]); gA.SetPoint(gA.GetN(), x, c1[n]);
        gJ.SetPoint(gJ.GetN(), x, pr - tru[n]);   // the injection only, drawn on the host pedestal (user 2026-11-17: "where is the injection only")
        for(double yv : {(double)raw[n], (double)rawI[n], (double)c1[n], pr - (double)tru[n]}){ ymin = std::min(ymin, yv); ymax = std::max(ymax, yv); } }
      for(int n = 0; n < 512; n++) gap = std::max(gap, fabs((double)rawI[n] - ((double)raw[n] - (double)tru[n])));
      printf("  EXAMPLE CHECK [%c] %s P%d A_true %.0f ADC: raw + injection vs raw - A P, largest gap over 512 samples %.2f ADC %s\n",
             c, label, pix, A, gap, gap <= 0.5 ? "ok (<= 0.5 rounding)" : "> 0.5 (clipped at 0/4095?)");
      const double pad = 0.08*(ymax - ymin);
      cv.Clear(); cv.SetBottomMargin(firstPage ? 0.37 : 0.25); TH1F fr("fr", "", 10, 10.0*n0, 10.0*n1); fr.SetMinimum(ymin - pad); fr.SetMaximum(ymax + pad); fr.GetXaxis()->SetTitle("time in the trace (ns, 10 ns per sample)");
      fr.GetYaxis()->SetTitle("trace (raw ADC; the pulse dips down)"); fr.GetYaxis()->SetNoExponent(); fr.Draw("AXIS");
      gR.SetLineColor(cGrey); gR.SetLineWidth(2); gR.SetLineStyle(1);
      gB.SetLineColor(cOrange); gB.SetLineWidth(4); gB.SetLineStyle(1);
      gJ.SetLineColor(cInk); gJ.SetLineWidth(3); gJ.SetLineStyle(2);
      gA.SetLineColor(cBlue); gA.SetLineWidth(3); gA.SetLineStyle(1);
      for(TGraph* g : {&gR, &gB, &gA, &gJ}) g->Draw("L SAME");
      TLegend lg(0.735, 0.59, 0.995, 0.90); lg.SetBorderSize(0); lg.SetFillStyle(0); lg.SetTextFont(42); lg.SetTextSize(0.027);
      lg.AddEntry(&gR, "raw (host, no injection)", "l"); lg.AddEntry(&gB, "raw + injection (input)", "l"); lg.AddEntry(&gJ, "injection only (ped. - A P)", "l");
      lg.AddEntry(&gA, "corrected (after)", "l"); lg.Draw();
      Title(Form("[%c] %s  P%d: A_{true} %.0f ADC, t_{true} %.1f ns - the traces", c, label, pix, A, t));
      Note(Form("injection only = host pedestal (%.1f ADC) - A P; correction = corrected - (raw + injection)", pr), 0.095);
      Note(Form("own-pulse fits (A ADC, t ns):  before %.0f / %.1f   after %.0f / %.1f   difference %.0f / %.1f   host %.0f / %.1f", fit[0], fit[1], fit[2], fit[3], fit[4], fit[5], fit[6], fit[7]), 0.065);
      Note(Form("pedestal (mean of samples 0-99): raw %.1f, raw + injection %.1f, corrected %.1f ADC", pr, pi, p1), 0.035);
      if(firstPage) ClassKey(0.125);
      cv.Print(pdf); cv.SetBottomMargin(0.25); firstPage = false;
      for(int n = n0; n <= n1; n++) gT.SetPoint(gT.GetN(), 10.0*n, tru[n]);
      gT.SetLineColor(cInk); gT.SetLineWidth(3); gT.SetLineStyle(2);
      // (b) difference vs truth
      double ds = 0; for(int n = 0; n <= 99; n++) ds += c0[n] - c1[n]; ds /= 100; double dmin = 1e9, dmax = -1e9;
      for(int n = n0; n <= n1; n++){ const double yv = (c0[n] - c1[n]) - ds; gD.SetPoint(gD.GetN(), 10.0*n, yv); dmin = std::min({dmin, yv, (double)tru[n]}); dmax = std::max({dmax, yv, (double)tru[n]}); }
      const double pd = 0.08*(dmax - dmin);
      cv.Clear(); TH1F fr2("fr2", "", 10, 10.0*n0, 10.0*n1); fr2.SetMinimum(dmin - pd); fr2.SetMaximum(dmax + pd); fr2.GetXaxis()->SetTitle("time in the trace (ns, 10 ns per sample)");
      fr2.GetYaxis()->SetTitle("signal (ADC)"); fr2.Draw("AXIS");
      gD.SetLineColor(cAqua); gD.SetLineWidth(3); gT.Draw("L SAME"); gD.Draw("L SAME");
      TLegend lg2(0.735, 0.70, 0.995, 0.90); lg2.SetBorderSize(0); lg2.SetFillStyle(0); lg2.SetTextFont(42); lg2.SetTextSize(0.027);
      lg2.AddEntry(&gD, "host corr. - injected corr.", "l"); lg2.AddEntry(&gT, "injection term A P (truth)", "l"); lg2.Draw();
      Title(Form("[%c] %s  P%d: what the correction kept of the injected pulse", c, label, pix));
      Note(Form("difference fit A %.1f ADC (A_{true} %.1f, ratio %.4f), t %.2f ns (t_{true} %.2f); the host's own light and noise cancel in the difference", fit[4], A, fit[4]/A, fit[5], t), 0.065);
      Note("a perfect correction leaves the two lines on top of each other; a gap = signal the correction removed (below) or added (above)", 0.025);
      cv.Print(pdf); }
    cv.Print(pdf + "]"); printf("  examples %c: %zu injections -> %s (%zu pages)\n", c, pick.size(), pdf.Data(), 2*pick.size()); }
}
