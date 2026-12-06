// =====================================================================================
//  linearity.C  (crosstalkremoval, new 2026-11-03)
//
//  Is the crosstalk proportional to the primary amplitude? The analysis note
//  (trinity_crosstalk_implementation-1.pdf, section 1) assumes "doubling the primary signal doubles its crosstalk" and
//  says it must be checked with data. This is that check, made before Phase 2 builds any template.
//
//  For every chosen image of one source pixel j (images<j>/index.txt from mergepulses.C) the raw event is read and
//    1. EVERY channel is pedestal-subtracted first: pedestal = MEAN of samples PEDFIRST..PEDLAST (150-219, before the
//       trigger window), the note's baseline (section 2). Polarity is flipped so the primary is positive:
//       y_i(t) = pedestal_i - raw_i(t), in ADC.
//    2. Primary amplitude A = largest y_j in W0..W1 (230-250), at sample k0. No fit yet (that is Phase 2, note 3.3).
//    3. Each of the 15 SIAB mates is read at fixed delays after the PRIMARY's peak: z_i(d) = y_i(k0 + d),
//       d = -5..+40 samples. Never aligned on the mate's own peak (note 3.4).
//    4. Mean response per unit A of each mate: R_i(d) = sum_e A_e z_ie(d) / sum_e A_e^2 (note eq. 3 on whole samples).
//    5. Crosstalk of each event, two ways:
//         X_peak  mean over the mates of z_i(d*), d* = delay (0..6) where the summed R peaks: the crosstalk peak, in ADC
//         X_proj  per mate the projection on its own mean shape, sum_d z_i(d) R_i(d) / sum_d R_i(d)^2 over d = -2..+30,
//                 mean over the mates. In units of A: if the crosstalk is proportional to A with one shape, X_proj = A.
//  Fits of X against A: through the origin (pure proportionality), a line with an intercept, and a parabola. Linear
//  means: intercept consistent with 0, no curvature, X/A flat against A.
//
//  Output: <outdir>/linearity<j>.png        summary: X_peak vs A, X_peak/A vs A, X_proj vs A, X_peak/A spread
//          <outdir>/linearity<j>_mates.png  one panel per mate (z_i(d*) vs A) + the 15 mean shapes R_i(d)
//          <outdir>/linearity<j>.txt        one row per event; fit numbers also on stdout
//  Usage (rootandexact.sif): ./run_linearity.sh <pixel> [index] [outdir]
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IEvent.h"
#include "rawpath.h"
#include <TFile.h>
#include <TTree.h>
#include <TCanvas.h>
#include <TPad.h>
#include <TGraph.h>
#include <TGraphErrors.h>
#include <TProfile.h>
#include <TH1F.h>
#include <TF1.h>
#include <TLine.h>
#include <TLegend.h>
#include <TLatex.h>
#include <TGaxis.h>
#include <TStyle.h>
#include <TColor.h>
#include <TSystem.h>
#include <TString.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <algorithm>
#include <cmath>
#include <cstdio>

// XTALK_FASTMARKERS (Phase 4, 2026-11-04; unset = unchanged): event points drawn as small square dots (marker style 7)
// instead of filled circles (style 20). ROOT's batch PNG renderer (libASImage) needs ~350x longer for filled circles:
// 256 panels x 1959 events took > 45 min for one page. run_allpixels.sh sets it for the all-pixel batch.
inline int PointStyle(){ static const int s = gSystem->Getenv("XTALK_FASTMARKERS") ? 7 : 20; return s; }

namespace {
  const int    kPixels        = 256;
  const int    kPixelsPerSIAB = 16;
  const double kADCperPE      = 24.1;
  const int    kDelayFirst    = -5, kDelayLast = 40;   // delays (samples after the primary's peak) kept per mate
  const int    kNDelays       = kDelayLast - kDelayFirst + 1;
  const int    kProjFirst     = -2, kProjLast = 30;    // delays used by the projection X_proj
  const int    kPeakFirst     = 0,  kPeakLast = 6;     // where the crosstalk peak d* is looked for
  const double kAmpMax        = 4000;                  // ADC, plot range
  const int    kProfileBins   = 15;                    // A bins of the profiles, 250 ADC each from 250 to 4000

  struct XtalkEvent {
    int num; TString night; std::string file; long ev;
    double A = 0, pedNoise = 0; int k0 = -1;
    std::vector<int> mates;                             // pixel IDs of the readable mates
    std::vector<std::vector<double>> z;                 // z[m][d - kDelayFirst]
    double xPeak = 0, xProj = 0;
  };

  double Mean(const std::vector<Int_t>& tr, int a, int b){ double s = 0; for(int k = a; k <= b; k++) s += tr[k]; return s/(b-a+1); }
  double Rms (const std::vector<Int_t>& tr, int a, int b, double m){ double s = 0; for(int k = a; k <= b; k++) s += (tr[k]-m)*(tr[k]-m); return sqrt(s/(b-a+1)); }

  // Fits of y against x, every point with the same error (the scatter about the line through the origin)
  struct FitResult { double k = 0, ek = 0, a = 0, ea = 0, b = 0, eb = 0, q = 0, eq = 0, chiOrigin = 0, chiLine = 0, chiQuad = 0, r = 0, sigma = 0; int n = 0; };
  FitResult FitAll(const std::vector<double>& x, const std::vector<double>& y, TF1** fO, TF1** fL, TF1** fQ, const char* tag)
  {
    FitResult R; R.n = x.size(); if(R.n < 4) return R;
    double sxx = 0, sxy = 0; for(int i = 0; i < R.n; i++){ sxx += x[i]*x[i]; sxy += x[i]*y[i]; }
    const double k0 = sxy/sxx; double ss = 0; for(int i = 0; i < R.n; i++) ss += pow(y[i]-k0*x[i], 2);
    R.sigma = sqrt(ss/(R.n-1));
    TGraphErrors g(R.n); for(int i = 0; i < R.n; i++){ g.SetPoint(i, x[i], y[i]); g.SetPointError(i, 0, R.sigma); }
    *fO = new TF1(Form("fO_%s", tag), "[0]*x", 0, kAmpMax);
    *fL = new TF1(Form("fL_%s", tag), "[0]+[1]*x", 0, kAmpMax);
    *fQ = new TF1(Form("fQ_%s", tag), "[0]+[1]*x+[2]*x*x", 0, kAmpMax);
    g.Fit(*fO, "QN0"); g.Fit(*fL, "QN0"); g.Fit(*fQ, "QN0");
    R.k = (*fO)->GetParameter(0); R.ek = (*fO)->GetParError(0); R.chiOrigin = (*fO)->GetChisquare()/std::max(1, (*fO)->GetNDF());
    R.a = (*fL)->GetParameter(0); R.ea = (*fL)->GetParError(0); R.b = (*fL)->GetParameter(1); R.eb = (*fL)->GetParError(1);
    R.chiLine = (*fL)->GetChisquare()/std::max(1, (*fL)->GetNDF());
    R.q = (*fQ)->GetParameter(2); R.eq = (*fQ)->GetParError(2); R.chiQuad = (*fQ)->GetChisquare()/std::max(1, (*fQ)->GetNDF());
    R.r = g.GetCorrelationFactor();
    return R;
  }

  // PE axis along the top of a pad whose x axis is A in ADC
  void DrawPEAxis(double y){
    TGaxis* ax = new TGaxis(0, y, kAmpMax, y, 0, kAmpMax/kADCperPE, 510, "-");
    ax->SetTitle("primary amplitude A [PE]"); ax->SetTitleSize(0.035); ax->SetLabelSize(0.035); ax->SetTitleOffset(1.1);
    ax->SetLabelFont(42); ax->SetTitleFont(42); ax->SetBit(kCanDelete); ax->Draw();
  }
  void DrawText(double x, double y, const char* s, double size = 0.033, Color_t c = kBlack){
    TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(size); t->SetTextColor(c); t->SetTextFont(42);
    t->SetBit(kCanDelete); t->Draw();
  }
}

void linearity(int SOURCE = 157, const char* indexfile = "images157/index.txt", const char* outdir = "linearity157",
               int PEDFIRST = 150, int PEDLAST = 219, int W0 = 230, int W1 = 250, const char* archive = rawpath::kArchive)
{
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0);
  gSystem->mkdir(outdir, kTRUE);
  const int firstMate = SOURCE/kPixelsPerSIAB*kPixelsPerSIAB;

  // ---- the images (mergepulses.C index format) ----
  std::vector<XtalkEvent> events;
  { std::ifstream in(indexfile); std::string l;
    while(std::getline(in, l)){
      if(l.empty() || l[0] == '#') continue;
      std::istringstream is(l); XtalkEvent e; std::string tree; int ch, imin, nother; double b, amp; std::string src;
      if(!(is >> e.num >> e.file >> tree >> e.ev >> ch >> b >> amp >> imin >> nother)) continue;
      if(ch != SOURCE) continue;
      if(is >> src) e.night = rawpath::nightOf(src.c_str());
      events.push_back(e);
    } }
  printf("%zu images of P%d in %s; pedestal = mean of samples %d-%d; primary peak in %d-%d\n",
         events.size(), SOURCE, indexfile, PEDFIRST, PEDLAST, W0, W1);
  if(events.size() < 4){ printf("too few images\n"); return; }

  // ---- read every event once, grouped by file; pedestal-subtract every channel, then measure ----
  std::vector<int> order(events.size()); for(size_t k = 0; k < order.size(); k++) order[k] = k;
  std::sort(order.begin(), order.end(), [&](int a, int b){ return events[a].file != events[b].file ? events[a].file < events[b].file : events[a].ev < events[b].ev; });
  std::string openFile; TFile* f = nullptr; TTree* t = nullptr; IEvent* ev = nullptr; int missing = 0;
  for(int k : order){
    XtalkEvent& e = events[k];
    if(e.file != openFile){
      if(ev){ delete ev; ev = nullptr; } if(f){ f->Close(); delete f; f = nullptr; } t = nullptr; openFile = "";
      f = TFile::Open(rawpath::resolve(e.file.c_str(), e.night, archive));
      if(!f || f->IsZombie()){ f = nullptr; missing++; continue; }
      t = (TTree*)f->Get("Test"); if(!t){ f->Close(); delete f; f = nullptr; missing++; continue; }
      ev = new IEvent(); t->SetBranchAddress("Events", &ev); openFile = e.file;
    }
    if(!t) continue;
    t->GetEntry(e.ev);
    std::vector<Int_t> trj = ev->GetSignalValue(SOURCE);
    if((int)trj.size() < 512){ missing++; continue; }
    const double pedj = Mean(trj, PEDFIRST, PEDLAST);
    e.pedNoise = Rms(trj, PEDFIRST, PEDLAST, pedj);
    e.k0 = std::min_element(trj.begin()+W0, trj.begin()+W1+1) - trj.begin();
    e.A  = pedj - trj[e.k0];                                       // pedestal-subtracted primary amplitude, ADC
    for(int p = firstMate; p < firstMate + kPixelsPerSIAB; p++){
      if(p == SOURCE) continue;
      std::vector<Int_t> tr = ev->GetSignalValue(p);
      if((int)tr.size() < 512) continue;
      const double ped = Mean(tr, PEDFIRST, PEDLAST);
      if(ped < 3000 || ped > 4100) continue;                       // not a working channel in this event
      std::vector<double> z(kNDelays);
      for(int d = kDelayFirst; d <= kDelayLast; d++) z[d-kDelayFirst] = ped - tr[e.k0 + d];   // pedestal-subtracted
      e.mates.push_back(p); e.z.push_back(z);
    }
  }
  if(ev) delete ev; if(f){ f->Close(); delete f; }
  std::vector<XtalkEvent> good; for(auto& e : events) if(e.k0 >= 0 && !e.mates.empty()) good.push_back(e);
  printf("read %zu events, %d not readable\n", good.size(), missing);
  if(good.size() < 4) return;

  // ---- mean response per unit A of each mate, R_i(d) = sum A z / sum A^2 ----
  std::map<int, std::vector<double>> num, R; std::map<int, double> den;
  for(auto& e : good) for(size_t m = 0; m < e.mates.size(); m++){
    auto& v = num[e.mates[m]]; if(v.empty()) v.assign(kNDelays, 0);
    for(int i = 0; i < kNDelays; i++) v[i] += e.A*e.z[m][i];
    den[e.mates[m]] += e.A*e.A;
  }
  std::vector<double> sumR(kNDelays, 0);
  for(auto& kv : num){ R[kv.first].resize(kNDelays); for(int i = 0; i < kNDelays; i++){ R[kv.first][i] = kv.second[i]/den[kv.first]; sumR[i] += R[kv.first][i]; } }
  int dStar = kPeakFirst; for(int d = kPeakFirst; d <= kPeakLast; d++) if(sumR[d-kDelayFirst] > sumR[dStar-kDelayFirst]) dStar = d;
  printf("crosstalk peak of the summed mean response at d* = +%d samples (+%d ns) after the primary's peak\n", dStar, 10*dStar);
  printf("mean response at d*, per mate (fraction of A):");
  for(auto& kv : R) printf(" P%d:%.3f", kv.first, kv.second[dStar-kDelayFirst]); printf("\n");

  // ---- crosstalk of each event ----
  for(auto& e : good){
    double sp = 0, sj = 0; int n = 0;
    for(size_t m = 0; m < e.mates.size(); m++){
      const std::vector<double>& r = R[e.mates[m]];
      sp += e.z[m][dStar-kDelayFirst];
      double a = 0, b = 0; for(int d = kProjFirst; d <= kProjLast; d++){ a += e.z[m][d-kDelayFirst]*r[d-kDelayFirst]; b += r[d-kDelayFirst]*r[d-kDelayFirst]; }
      sj += a/b; n++;
    }
    e.xPeak = sp/n; e.xProj = sj/n;
  }

  // ---- fits ----
  std::vector<double> A, XP, XJ, RP;
  for(auto& e : good){ A.push_back(e.A); XP.push_back(e.xPeak); XJ.push_back(e.xProj); RP.push_back(e.xPeak/e.A); }
  TF1 *oP, *lP, *qP, *oJ, *lJ, *qJ;
  FitResult fp = FitAll(A, XP, &oP, &lP, &qP, "peak");
  FitResult fj = FitAll(A, XJ, &oJ, &lJ, &qJ, "proj");
  std::set<TString> nights; for(auto& e : good) nights.insert(e.night);
  const double Amin = *std::min_element(A.begin(), A.end()), Amax = *std::max_element(A.begin(), A.end());
  printf("events %zu from %zu nights, A = %.0f-%.0f ADC (%.1f-%.1f PE)\n", good.size(), nights.size(), Amin, Amax, Amin/kADCperPE, Amax/kADCperPE);
  printf("X_peak (mean of 15 mates at d*): correlation r = %.3f; through origin X = %.4f(%.4f) A, chi2/ndf %.2f;\n"
         "   line X = %.1f(%.1f) ADC + %.4f(%.4f) A; parabola curvature %.2e(%.2e) /ADC; scatter about the origin line %.1f ADC\n",
         fp.r, fp.k, fp.ek, fp.chiOrigin, fp.a, fp.ea, fp.b, fp.eb, fp.q, fp.eq, fp.sigma);
  printf("X_proj (projection on the mean shapes, units of A): r = %.3f; through origin %.4f(%.4f) A; line %.1f(%.1f) ADC + %.4f(%.4f) A;"
         " curvature %.2e(%.2e) /ADC\n", fj.r, fj.k, fj.ek, fj.a, fj.ea, fj.b, fj.eb, fj.q, fj.eq);

  // ---- per-event table ----
  { FILE* o = fopen(TString::Format("%s/linearity%d.txt", outdir, SOURCE), "w");
    fprintf(o, "# P%d crosstalk against primary amplitude, linearity.C. Pedestal = mean of samples %d-%d, subtracted from every channel first;\n", SOURCE, PEDFIRST, PEDLAST);
    fprintf(o, "# A = pedestal - lowest sample of P%d in %d-%d; z = pedestal - sample at the primary's peak + d*; d* = +%d samples.\n", SOURCE, W0, W1, dStar);
    fprintf(o, "# image night file event A_ADC A_PE peak_sample pedestal_rms_ADC n_mates X_peak_ADC X_peak_over_A X_proj_ADC");
    for(int p = firstMate; p < firstMate + kPixelsPerSIAB; p++) if(p != SOURCE) fprintf(o, " z%d_at_dstar", p);
    fprintf(o, "\n");
    for(auto& e : good){
      fprintf(o, "%04d %s %s %ld %.1f %.2f %d %.1f %zu %.2f %.4f %.1f", e.num, e.night.Data(), e.file.c_str(), e.ev, e.A, e.A/kADCperPE,
              e.k0, e.pedNoise, e.mates.size(), e.xPeak, e.xPeak/e.A, e.xProj);
      for(int p = firstMate; p < firstMate + kPixelsPerSIAB; p++){
        if(p == SOURCE) continue;
        auto it = std::find(e.mates.begin(), e.mates.end(), p);
        if(it == e.mates.end()) fprintf(o, " nan"); else fprintf(o, " %.1f", e.z[it - e.mates.begin()][dStar-kDelayFirst]);
      }
      fprintf(o, "\n");
    }
    fclose(o); }

  // ---- summary page ----
  TCanvas c("c", "linearity", 1600, 1250); c.Divide(2, 2, 0.004, 0.004);
  const double yTop = 1.15*std::max(*std::max_element(XP.begin(), XP.end()), fp.k*kAmpMax);
  // 1: X_peak vs A
  c.cd(1); gPad->SetMargin(0.12, 0.04, 0.11, 0.12);
  TH1F fr1("fr1", "", 10, 0, kAmpMax); fr1.SetMinimum(std::min(0.0, 1.1*(*std::min_element(XP.begin(), XP.end())))); fr1.SetMaximum(yTop);
  fr1.GetXaxis()->SetTitle("primary amplitude A [ADC], pedestal-subtracted"); fr1.GetYaxis()->SetTitle(Form("crosstalk X_{peak} [ADC]: mean of 15 mates at +%d samples", dStar));
  fr1.GetYaxis()->SetTitleOffset(1.5); fr1.Draw("AXIS");
  TGraph* g1 = new TGraph(A.size(), A.data(), XP.data()); g1->SetMarkerStyle(PointStyle()); g1->SetMarkerSize(0.6); g1->SetMarkerColor(kGray+1); g1->Draw("P");
  TProfile* p1 = new TProfile("p1", "", kProfileBins, 250, kAmpMax); for(size_t i = 0; i < A.size(); i++) p1->Fill(A[i], XP[i]);
  p1->SetMarkerStyle(21); p1->SetMarkerColor(kRed+1); p1->SetLineColor(kRed+1); p1->Draw("E1 SAME");
  oP->SetLineColor(kBlue+1); oP->SetLineWidth(2); oP->Draw("SAME");
  lP->SetLineColor(kGreen+2); lP->SetLineStyle(2); lP->SetLineWidth(2); lP->Draw("SAME");
  qP->SetLineColor(kMagenta+1); qP->SetLineStyle(3); qP->SetLineWidth(3); qP->Draw("SAME");
  DrawPEAxis(yTop);
  TLegend* L1 = new TLegend(0.14, 0.62, 0.62, 0.86); L1->SetTextSize(0.028); L1->SetBorderSize(0);
  L1->AddEntry(g1, Form("events (%zu, %zu nights), r = %.3f", good.size(), nights.size(), fp.r), "p");
  L1->AddEntry(p1, "mean in 250 ADC bins of A", "lp");
  L1->AddEntry(oP, Form("through origin: X = %.4f #pm %.4f A", fp.k, fp.ek), "l");
  L1->AddEntry(lP, Form("line: %.1f #pm %.1f ADC + %.4f #pm %.4f A", fp.a, fp.ea, fp.b, fp.eb), "l");
  L1->AddEntry(qP, Form("parabola: curvature %.1e #pm %.1e /ADC", fp.q, fp.eq), "l");
  L1->Draw();
  // 2: X_peak / A vs A
  c.cd(2); gPad->SetMargin(0.12, 0.04, 0.11, 0.12);
  TH1F fr2("fr2", "", 10, 0, kAmpMax); fr2.SetMinimum(0); fr2.SetMaximum(std::max(0.35, 1.2*(*std::max_element(RP.begin(), RP.end()))));
  fr2.GetXaxis()->SetTitle("primary amplitude A [ADC], pedestal-subtracted"); fr2.GetYaxis()->SetTitle("X_{peak} / A"); fr2.GetYaxis()->SetTitleOffset(1.5); fr2.Draw("AXIS");
  TGraph* g2 = new TGraph(A.size(), A.data(), RP.data()); g2->SetMarkerStyle(PointStyle()); g2->SetMarkerSize(0.6); g2->SetMarkerColor(kGray+1); g2->Draw("P");
  TProfile* p2 = new TProfile("p2", "", kProfileBins, 250, kAmpMax); for(size_t i = 0; i < A.size(); i++) p2->Fill(A[i], RP[i]);
  p2->SetMarkerStyle(21); p2->SetMarkerColor(kRed+1); p2->SetLineColor(kRed+1); p2->Draw("E1 SAME");
  TLine* l2 = new TLine(0, fp.k, kAmpMax, fp.k); l2->SetLineColor(kBlue+1); l2->SetLineWidth(2); l2->Draw();
  DrawPEAxis(fr2.GetMaximum());
  DrawText(0.15, 0.82, "flat = proportional; mean per A bin in red, origin-fit slope in blue");
  // 3: X_proj vs A
  c.cd(3); gPad->SetMargin(0.12, 0.04, 0.11, 0.12);
  const double yTop3 = 1.15*std::max(*std::max_element(XJ.begin(), XJ.end()), kAmpMax);
  TH1F fr3("fr3", "", 10, 0, kAmpMax); fr3.SetMinimum(std::min(0.0, 1.1*(*std::min_element(XJ.begin(), XJ.end())))); fr3.SetMaximum(yTop3);
  fr3.GetXaxis()->SetTitle("primary amplitude A [ADC], pedestal-subtracted");
  fr3.GetYaxis()->SetTitle(Form("crosstalk X_{proj} [units of A]: mates on their mean shape, d = %d..+%d", kProjFirst, kProjLast));
  fr3.GetYaxis()->SetTitleOffset(1.5); fr3.Draw("AXIS");
  TGraph* g3 = new TGraph(A.size(), A.data(), XJ.data()); g3->SetMarkerStyle(PointStyle()); g3->SetMarkerSize(0.6); g3->SetMarkerColor(kGray+1); g3->Draw("P");
  TProfile* p3 = new TProfile("p3", "", kProfileBins, 250, kAmpMax); for(size_t i = 0; i < A.size(); i++) p3->Fill(A[i], XJ[i]);
  p3->SetMarkerStyle(21); p3->SetMarkerColor(kRed+1); p3->SetLineColor(kRed+1); p3->Draw("E1 SAME");
  TF1* diag = new TF1("diag", "x", 0, kAmpMax); diag->SetLineColor(kBlack); diag->SetLineStyle(2); diag->Draw("SAME");
  lJ->SetLineColor(kGreen+2); lJ->SetLineStyle(2); lJ->SetLineWidth(2); lJ->Draw("SAME");
  DrawPEAxis(yTop3);
  TLegend* L3 = new TLegend(0.14, 0.70, 0.62, 0.86); L3->SetTextSize(0.028); L3->SetBorderSize(0);
  L3->AddEntry(diag, "X_{proj} = A (proportional, one shape)", "l");
  L3->AddEntry(lJ, Form("line: %.0f #pm %.0f ADC + %.3f #pm %.3f A, r = %.3f", fj.a, fj.ea, fj.b, fj.eb, fj.r), "l");
  L3->Draw();
  // 4: spread of X_peak / A, lower and upper half of A
  c.cd(4); gPad->SetMargin(0.12, 0.04, 0.11, 0.12);
  std::vector<double> sortedA(A); std::sort(sortedA.begin(), sortedA.end()); const double Amed = sortedA[sortedA.size()/2];
  TH1F* hLo = new TH1F("hLo", "", 40, 0, 0.4), *hHi = new TH1F("hHi", "", 40, 0, 0.4);
  for(size_t i = 0; i < A.size(); i++) (A[i] < Amed ? hLo : hHi)->Fill(RP[i]);
  hLo->SetLineColor(kAzure+1); hHi->SetLineColor(kOrange+7); hLo->SetLineWidth(2); hHi->SetLineWidth(2);
  hLo->GetXaxis()->SetTitle("X_{peak} / A"); hLo->GetYaxis()->SetTitle("events"); hLo->GetYaxis()->SetTitleOffset(1.5);
  hLo->SetMaximum(1.3*std::max(hLo->GetMaximum(), hHi->GetMaximum())); hLo->Draw("HIST"); hHi->Draw("HIST SAME");
  TLegend* L4 = new TLegend(0.55, 0.72, 0.95, 0.86); L4->SetTextSize(0.03); L4->SetBorderSize(0);
  L4->AddEntry(hLo, Form("A < %.0f ADC (%.0f PE): mean %.3f, rms %.3f", Amed, Amed/kADCperPE, hLo->GetMean(), hLo->GetRMS()), "l");
  L4->AddEntry(hHi, Form("A #geq %.0f ADC: mean %.3f, rms %.3f", Amed, hHi->GetMean(), hHi->GetRMS()), "l");
  L4->Draw();
  c.cd(0);
  TLatex head; head.SetNDC(); head.SetTextSize(0.016); head.SetTextFont(42);
  head.DrawLatex(0.01, 0.985, Form("P%d crosstalk vs primary amplitude: %zu events, %zu nights (%s). Every channel pedestal-subtracted first: mean of samples %d-%d. "
                                   "Crosstalk read at the primary's peak + d, never at a mate's own peak.", SOURCE, good.size(), nights.size(), indexfile, PEDFIRST, PEDLAST));
  c.SaveAs(TString::Format("%s/linearity%d.png", outdir, SOURCE));

  // ---- one panel per mate + the mean shapes ----
  TCanvas cm("cm", "mates", 1800, 1500); cm.Divide(4, 4, 0.003, 0.003);
  int pad = 1; std::vector<TObject*> keep;
  for(int p = firstMate; p < firstMate + kPixelsPerSIAB; p++){
    if(p == SOURCE) continue;
    std::vector<double> x, y;
    for(auto& e : good){ auto it = std::find(e.mates.begin(), e.mates.end(), p); if(it != e.mates.end()){ x.push_back(e.A); y.push_back(e.z[it - e.mates.begin()][dStar-kDelayFirst]); } }
    cm.cd(pad++); gPad->SetMargin(0.15, 0.03, 0.13, 0.08);
    if(x.size() < 4) continue;
    TF1 *o, *l, *q; FitResult fr = FitAll(x, y, &o, &l, &q, Form("m%d", p));
    TH1F* fm = new TH1F(Form("fm%d", p), "", 10, 0, kAmpMax); keep.push_back(fm);
    fm->SetMinimum(std::min(0.0, 1.1*(*std::min_element(y.begin(), y.end())))); fm->SetMaximum(1.15*(*std::max_element(y.begin(), y.end())));
    fm->GetXaxis()->SetTitle("A [ADC]"); fm->GetYaxis()->SetTitle(Form("P%d at +%d [ADC]", p, dStar));
    fm->GetXaxis()->SetTitleSize(0.05); fm->GetYaxis()->SetTitleSize(0.05); fm->GetXaxis()->SetLabelSize(0.045); fm->GetYaxis()->SetLabelSize(0.045);
    fm->GetYaxis()->SetTitleOffset(1.4); fm->Draw("AXIS");
    TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetMarkerStyle(PointStyle()); g->SetMarkerSize(0.5); g->SetMarkerColor(kGray+2); g->Draw("P"); keep.push_back(g);
    o->SetLineColor(kBlue+1); o->SetLineWidth(2); o->Draw("SAME");
    l->SetLineColor(kGreen+2); l->SetLineStyle(2); l->Draw("SAME");
    DrawText(0.18, 0.84, Form("P%d: %.3f #pm %.3f A, r = %.2f", p, fr.k, fr.ek, fr.r), 0.055, kBlue+1);
    DrawText(0.18, 0.76, Form("line: %.0f #pm %.0f + %.3f A", fr.a, fr.ea, fr.b), 0.05, kGreen+2);
  }
  cm.cd(16); gPad->SetMargin(0.15, 0.03, 0.13, 0.08);
  double lo = 0, hi = 0; for(auto& kv : R) for(double v : kv.second){ lo = std::min(lo, v); hi = std::max(hi, v); }
  TH1F* fs = new TH1F("fs", "", 10, 10*kDelayFirst, 10*kDelayLast); fs->SetMinimum(1.1*lo); fs->SetMaximum(1.2*hi);
  fs->GetXaxis()->SetTitle("time after the primary's peak [ns]"); fs->GetYaxis()->SetTitle("mean response R_{i} per unit A");
  fs->GetXaxis()->SetTitleSize(0.05); fs->GetYaxis()->SetTitleSize(0.05); fs->GetXaxis()->SetLabelSize(0.045); fs->GetYaxis()->SetLabelSize(0.045);
  fs->GetYaxis()->SetTitleOffset(1.4); fs->Draw("AXIS");
  int col = 0;
  for(auto& kv : R){ std::vector<double> tx(kNDelays); for(int i = 0; i < kNDelays; i++) tx[i] = 10*(i + kDelayFirst);
    TGraph* g = new TGraph(kNDelays, tx.data(), kv.second.data()); g->SetLineColor(TColor::GetColorPalette(col*16)); g->SetLineWidth(2); g->Draw("L"); col++; keep.push_back(g); }
  TLine* ld = new TLine(10*dStar, 1.1*lo, 10*dStar, 1.2*hi); ld->SetLineStyle(2); ld->SetLineColor(kRed+1); ld->Draw();
  TLine* l0 = new TLine(10*kDelayFirst, 0, 10*kDelayLast, 0); l0->SetLineColor(kGray+1); l0->Draw();
  DrawText(0.18, 0.84, Form("15 mates' mean shapes; dashed: d* = +%d", dStar), 0.05);
  cm.SaveAs(TString::Format("%s/linearity%d_mates.png", outdir, SOURCE));
  printf("wrote %s/linearity%d.png, %s/linearity%d_mates.png, %s/linearity%d.txt\n", outdir, SOURCE, outdir, SOURCE, outdir, SOURCE);
}
