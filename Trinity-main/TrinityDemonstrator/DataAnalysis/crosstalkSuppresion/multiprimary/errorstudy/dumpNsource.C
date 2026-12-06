// =====================================================================================
//  errorstudy/dumpNsource.C (Opus, 2026-11-09 23:5x, plan shimmying-beaming-squirrel step 5, error study). SCRATCH COPY, not a result code.
//  = multiprimary/applytemplatesNsource.C.bak20261109_iterdrop (md5 343ca95c, the code that made pages_v3 and pages_v3_iter) with 3 changes:
//   (a) the function is called dumpNsource;  (b) PAGES 0 writes the result files (summary.txt, camera_pe.txt, applied_summary) and no page;
//   (c) env MP_DUMP=<prefix>: tree "tr" in <prefix><tag>.root, one entry per receiver pixel (sources, SIAB, quadrant) per event with the
//       CORRECTED trace y_A(n) = pedc - rawc (ADC, pulse up), samples kDump0 .. kDump0+kDumpN-1, and the uncorrected y_B(n) = ped - raw.
//  Fitting, K, delta and correction arithmetic are untouched, so with MP_ITERDROP=0 the result files must equal pages_v4 (and pages_v3),
//  with MP_ITERDROP=1 pages_v3_iter (checked by errorstudy/run_dump.sh). MP_ITERDROP is used ONLY to measure what keeping a
//  crosstalk-only secondary as a source costs (your rule 2026-11-09: no dropping of secondaries; DECISIONS 54).
// =====================================================================================
// =====================================================================================
//  2026-11-09 step 3: all displayed/written values in ADC (were PE = ADC/24.1); cuts unchanged in PE
//  revision 2: text outputs keep the old number of decimals, pages and tex show whole ADC, no "PE" in new outputs
//  applytemplatesNsource.C  (crosstalkremoval/multiprimary, new 2026-11-06) - step N3 of the multi-source plan
//
//  The crosstalk correction with N sources in the brightest pixel's SIAB (your scheme 2026-11-06: brightest pixel = primary,
//  connected pixels of its SIAB >= 20 PE RAW = secondaries; MODE B chosen on the two-primary events). Generalises
//  ../twoprimary/applytemplates2primary.C (MATEFIT 2, XKFIT 1), which it does not change.
//   1  Event: scan_all/nights/<night>/sources.root (scanNsource.C), raw ADC of all 256 pixels. Pedestal = mean of samples
//      0-99 and its rms; readable = pedestal 3000-4100 ADC; y = pedestal - raw (signal up).
//   2  Sources: fitN::FindSources (the scan's rule, checked against the stored list), fitN::FitSources = joint fit.
//   3  K_SIAB (mode B): the SIAB pixels WITHOUT a source (16 - N, readable, not flat): average data Ybar, average summed
//      prediction Zbar; K = sum Ybar Zbar / sum Zbar^2 over -50..+700 ns after the earliest source (t_half if saturated,
//      else 10 k0). The sources are fitted again with their mutual crosstalk x K until K moves < 0.001 (<= 20 rounds).
//   4  Correction on the RAW trace (raw' = raw + scale x z, pedestal again from raw'):
//        non-source SIAB pixels: z = sum of every source's prediction, scale K (N >= 2; N = 1: 1, K only logged)
//        sources: z = the OTHER sources' predictions, scale K (the fit's factor); a saturated source's floor samples kept
//        quadrant pixels in the other 3 SIABs: z = sum of every source's prediction, scale 1 (eq. 6)
//        other quadrants: not touched
//   5  Pages (PAGES 1): camera_before_after.png (3 cameras + the trace row: light grey other quadrants, dark grey same
//      quadrant not SIAB, purple SIAB not source, green sources; SIAB and quadrant averages dark purple / black, every trace the same thin width since 2026-11-08), fit.png (one panel per
//      source: data, joint model, own pulse, others' crosstalk; data - model), ksum_explained.png (how K is found).
//      Files: summary.txt, camera_pe.txt; <outdir>/applied_summary.txt one line per event.
//      quadrant.png (2026-11-08): the primary's whole 8 x 8 quadrant, one trace panel per pixel (before / subtracted / after).
//      PAGES 5 = the fit page ONLY (2026-11-08: after-correction curve in every panel).
//      PAGES 4 = every page but NO result file (summary.txt, camera_pe.txt, applied_summary): redraws existing folders.
//      PAGES 3 = the camera pages ONLY (camera_before_after + the SPLITPNG views; 2026-11-08, thinner trace lines).
//      PAGES 2 = the quadrant page ONLY (summary.txt, camera_pe.txt, applied_summary and the other pages left untouched), to add it
//      to folders made before 2026-11-08 (run_quadpages.sh).
//  ITERDROP (2026-11-09, env MP_ITERDROP = 1; default 0 = everything as before): your iterated removal of secondaries that are
//      crosstalk. Each round: the joint fit + mode-B loop of the current sources; the corrected peak (largest of y - s z in samples
//      230-250, s = K for SIAB pixels, kappa for sources) of every secondary is compared with those of the REFERENCE pixels = the SIAB
//      pixels without a source, minus pixels >= secPE raw that are not connected to the primary (they may carry real light). If any
//      secondary is <= the largest reference value, the weakest of them (lowest corrected peak) is removed (it becomes a SIAB pixel
//      and a reference pixel), secondaries no longer connected to the primary through sources are dropped too ("secondaries must be
//      connected to primaries"), and the fit is redone. Stops when no secondary is in range (or < 4 reference pixels / only the
//      primary left). The event is then corrected and paged with the final sources as usual; iterdrop.txt logs every round.
//  SHIFT + K_Q (2026-11-09, plan ~/.claude/plans/shimmying-beaming-squirrel.md step 1; DECISIONS 45+):
//      MP_XSHIFT = 1 (default): your "the readout clock between pixels can be one time bin out of phase", one shift per average,
//      not per pixel. For delta = -1, 0, +1 samples: K(delta) = sum Ybar(n) Zbar(n - delta) / sum Zbar(n - delta)^2 and
//      chi2(delta) = sum (Ybar - K(delta) Zbar(n - delta))^2 / sigma_avg^2 over -50..+700 ns; the delta with the lowest chi2 is used.
//      delta_S (SIAB pixels without a source) also delays the cross terms of the sources' fit (fitNsource.h xshift) and the others'
//      crosstalk subtracted from each source; delta_Q (the quadrant pixels' own average) delays theirs. A continuous delay
//      (every source's origin moved, 0.25 ns grid -10..+10 ns) is only logged. Mode-B loop: until |dK| < 0.001 AND delta_S unchanged.
//      MP_QUADK = 1 (default): the quadrant pixels (other 3 SIABs of the primary's quadrant) are corrected x K_Q from their own
//      average (all of them) instead of x 1 (eq. 6); K_Q does not enter the sources' fit. N = 1: everything logged, not applied.
//      Both 0 = the method before (regression: identical files). Only when one is on: the delta scans, the new applied_summary
//      columns (appended at the END), the "# SHIFT/K_Q" line at the end of summary.txt, the chi2(delta) panels, kquad_explained.png.
//  Usage: ./run_applyNsource.sh <event list> [outdir]   (event list rows: night file entry; files = the scan's sources.root)
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IPlotTools.h"
#include "../../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include "fitNsource.h"
#include <TFile.h>
#include <TTree.h>
#include <TCanvas.h>
#include <TPad.h>
#include <TGraph.h>
#include <TH1F.h>
#include <TH2F.h>
#include <TBox.h>
#include <TLine.h>
#include <TText.h>
#include <TLatex.h>
#include <TPaletteAxis.h>
#include <TStyle.h>
#include <TSystem.h>
#include <TString.h>
#include <TDatime.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <tuple>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace an {
  const int    NPIX = fitN::kPixels, NS = fitN::kSamples, PPS = fitN::kPPS;
  const double ADCPE = fitN::kADCperPE, kFlatADC = 3;
  double SECPE = 20;                                                        // secondary cut, PE RAW (argument secPE, 2026-11-06)
  const double kResFirst = -50, kResLast = 700, kLateFirst = 50;            // as applytemplates2primary.C
  const double kXkTol = 0.001; const int kXkMaxRounds = 20;
  const int    kMinKPixels = 4;                                             // fewer non-source SIAB pixels: K not measured (flag)
  const double kTraceFirst = -150, kTraceLast = 600, kFitFirstNs = -150, kFitLastNs = 450;
  const double kQuadFirst = -150, kQuadLast = 800;                          // quadrant page (as applytemplates2primary.C:88)
  const int    kNewHorizonRatioDate = 20251001;
  enum Cls { kSrc = 0, kMate = 1, kQuad = 2, kOther = 3 };
  const Color_t colOther = kGray, colQuad = kGray+2, colSIAB = kViolet+1, colSrc = kGreen+2, colSIABavg = kViolet+3, colQuadAvg = kBlack;
  const Color_t colData = kBlack, colModel = kRed+1, colOwn = kAzure+2, colCross = kGreen+2, colAfter = kMagenta+1, colK = kOrange+7, colPred = kRed+1;

  void Text(double x, double y, const char* s, double size, Color_t c = kBlack, int align = 11){
    TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(size); t->SetTextColor(c); t->SetTextFont(42); t->SetTextAlign(align); t->SetBit(kCanDelete); t->Draw(); }
  TGraph* Line(const std::vector<double>& x, const std::vector<double>& y, Color_t c, int w, int style = 1){
    TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetLineColor(c); g->SetLineWidth(w); g->SetLineStyle(style); g->SetBit(kCanDelete); return g; }
  TGraph* Points(const std::vector<double>& x, const std::vector<double>& y, Color_t c, int style = 20, double size = 1.0){
    TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetMarkerColor(c); g->SetMarkerStyle(style); g->SetMarkerSize(size); g->SetBit(kCanDelete); return g; }
  TH1F* Frame(const char* nm, double x0, double x1, double lo, double hi, const char* xt, const char* yt, double ts = 0.045){
    TH1F* f = new TH1F(nm, "", 10, x0, x1); f->SetDirectory(0); f->SetBit(kCanDelete); const double sp = std::max(hi - lo, 0.5*ADCPE); f->SetMinimum(lo - 0.05*sp); f->SetMaximum(hi + 0.08*sp);
    f->GetXaxis()->SetTitle(xt); f->GetYaxis()->SetTitle(yt); f->GetXaxis()->SetTitleSize(ts); f->GetXaxis()->SetLabelSize(0.9*ts); f->GetYaxis()->SetTitleSize(ts); f->GetYaxis()->SetLabelSize(0.9*ts);
    f->GetYaxis()->SetTitleOffset(1.1); f->Draw("AXIS"); return f; }
  void HLine(double x0, double x1, double y, Color_t c, int style){ TLine* l = new TLine(x0, y, x1, y); l->SetLineColor(c); l->SetLineStyle(style); l->SetBit(kCanDelete); l->Draw(); }

  // one camera (applytemplates2primary.C DrawCamera): sources off the colour scale in red boxes with their fitted A (SAT)
  void DrawCamera(TPad* pd, TH2F* h, const char* label, double zMax, double horizonY, int qx0, int qy0, const std::vector<std::pair<int,int>>& xs, const std::vector<std::string>& xsLabel){
    pd->cd(); pd->SetLeftMargin(0.15); pd->SetRightMargin(0.15);
    h->SetTitle(";Pixels along camera x axis;Pixels along camera y axis;ADC"); h->GetZaxis()->SetTitleOffset(1.4);
    h->SetMinimum(0); h->SetMaximum(zMax); h->Draw("COLZ"); pd->Update();
    if(TPaletteAxis* pal = (TPaletteAxis*)h->GetListOfFunctions()->FindObject("palette")){ pal->SetX1NDC(0.86); pal->SetX2NDC(0.90); pal->SetY1NDC(0.1); pal->SetY2NDC(0.9); pd->Modified(); pd->Update(); }
    TLine* l = new TLine(-0.5, horizonY, 15.5, horizonY); l->SetLineWidth(6); l->SetLineColor(kGray); l->SetBit(kCanDelete); l->Draw();
    TText* t1 = new TText(13.1, horizonY + 0.75, "Sky"); t1->SetTextAlign(22); t1->SetTextSize(0.05); t1->SetTextColor(kGray); t1->SetBit(kCanDelete);
    TText* t2 = new TText(13.1, horizonY - 0.6, "Ground"); t2->SetTextAlign(22); t2->SetTextSize(0.05); t2->SetTextColor(kGray); t2->SetBit(kCanDelete);
    if(horizonY + 0.75 < 15.5) t1->Draw(); if(horizonY - 0.6 > -0.5) t2->Draw();
    IPlotTools::DrawSIABBoundaries();
    TBox* q = new TBox(qx0 - 0.5, qy0 - 0.5, qx0 + 7.5, qy0 + 7.5); q->SetFillStyle(0); q->SetLineColor(kBlack); q->SetLineWidth(3); q->SetBit(kCanDelete); q->Draw();
    for(size_t i = 0; i < xs.size(); i++){ const auto& xy = xs[i];
      TBox* b = new TBox(xy.first - 0.48, xy.second - 0.48, xy.first + 0.48, xy.second + 0.48); b->SetFillStyle(0); b->SetLineColor(i == 0 ? kRed+2 : kRed); b->SetLineWidth(i == 0 ? 5 : 3); b->SetBit(kCanDelete); b->Draw();
      TText* t = new TText(xy.first, xy.second, xsLabel[i].c_str()); t->SetTextAlign(22); t->SetTextFont(62); t->SetTextSize(0.022); t->SetTextColor(kWhite); t->SetBit(kCanDelete); t->Draw(); }
    Text(0.15, 0.93, label, 0.045); pd->Update(); }
}

void dumpNsource(const char* fileList, const char* eventList, const char* outdir, int PAGES = 1, int VERBOSE = 1,
                           const char* library = "../library/CrosstalkTemplates_v1.root", int XKFIT = 1, int SPLITPNG = 0, int PDFS = 0, const char* tag = "", double secPE = 20)
{
  using namespace an;
  SECPE = secPE;   // 20 = your first rule; the second set (your request 2026-11-06 "the secondary can be 10 PE") uses 10
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gStyle->SetPalette(kBird);
  // PDF line widths (2026-11-08, your "the quarent plots lines are to thick have them be like they were in the 2primary care"):
  // ROOT draws a width-w line w x LineScalePS (default 3) times heavier in a PDF than in the PNG, so the PDF pages looked far
  // thicker than the two-primary PNGs. Scale chosen so the PDF matches the PNG (env MP_LINESCALEPS overrides).
  gStyle->SetLineScalePS(gSystem->Getenv("MP_LINESCALEPS") ? atof(gSystem->Getenv("MP_LINESCALEPS")) : 0.6);   // 0.6: compared by eye with the PNG, 2026-11-08
  // line style 11 = short, close dashes for the subtracted curve on the quadrant page (2026-11-08, your "make the red dashed line
  // much closer dashes"; was style 7 = "20 20"). MP_QUADDASH overrides the pattern (dash gap, ...).
  gStyle->SetLineStyleString(11, gSystem->Getenv("MP_QUADDASH") ? gSystem->Getenv("MP_QUADDASH") : "6 4");
  xtalk::Library lib; if(!lib.Open(library)) return;
  // outdir may hold %d = the number of sources N of the event (2026-11-06: folders primary1 ... primary5)
  const bool byN = TString(outdir).Contains("%d");
  if(!byN) gSystem->mkdir(outdir, kTRUE);
  // the events wanted: "night file entry"
  std::vector<std::tuple<std::string, std::string, long>> want;
  { std::ifstream in(eventList); std::string l; while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream ss(l); std::string n, f; long e; if(ss >> n >> f >> e) want.emplace_back(n, f, e); } }
  std::vector<std::string> files; { std::ifstream in(fileList); std::string l; while(std::getline(in, l)) if(!l.empty() && l[0] != '#') files.push_back(l); }
  printf("applytemplatesNsource: %zu events wanted from %zu scan files, XKFIT %d\n", want.size(), files.size(), XKFIT);
  std::map<std::string, std::vector<std::string>> sumLines;   // per output folder
  const TString day = TDatime().AsSQLString();
  const int ITERDROP = gSystem->Getenv("MP_ITERDROP") ? atoi(gSystem->Getenv("MP_ITERDROP")) : 0;   // 2026-11-09, see header
  if(ITERDROP) printf("applytemplatesNsource: ITERDROP on (secondaries within the SIAB crosstalk pixels' corrected peaks are removed one per round)\n");
  const int XSHIFT = gSystem->Getenv("MP_XSHIFT") ? atoi(gSystem->Getenv("MP_XSHIFT")) : 1;   // 2026-11-09, see header
  const int QUADK  = gSystem->Getenv("MP_QUADK")  ? atoi(gSystem->Getenv("MP_QUADK"))  : 1;
  const bool NEWMODE = XSHIFT || QUADK;
  printf("applytemplatesNsource: MP_XSHIFT %d (whole-sample delay of the prediction), MP_QUADK %d (quadrant x K_Q)\n", XSHIFT, QUADK);

  // (c) trace dump (errorstudy, 2026-11-09)
  const int kDump0 = 200, kDumpN = 200;   // samples 200-399 = 2000-3990 ns, holds -50..+700 ns after every source time (k0 in 230-250)
  TFile* fDump = nullptr; TTree* tDump = nullptr; char dLab[64]; Int_t dNs, dPix, dCls, dSi, dSat, dOk, dCorr, dDc, dRun = gSystem->Getenv("MP_ITERDROP") ? atoi(gSystem->Getenv("MP_ITERDROP")) : 0;
  Double_t dTref, dSc, dNoise; Float_t dYA[kDumpN], dYB[kDumpN];
  if(gSystem->Getenv("MP_DUMP")){ fDump = new TFile(TString::Format("%s%s.root", gSystem->Getenv("MP_DUMP"), tag), "RECREATE"); tDump = new TTree("tr", "corrected traces per receiver pixel (errorstudy/dumpNsource.C)");
    tDump->Branch("label", dLab, "label/C"); tDump->Branch("iterdrop", &dRun, "iterdrop/I"); tDump->Branch("Ns", &dNs, "Ns/I"); tDump->Branch("pix", &dPix, "pix/I"); tDump->Branch("cls", &dCls, "cls/I");
    tDump->Branch("srcIndex", &dSi, "srcIndex/I"); tDump->Branch("sat", &dSat, "sat/I"); tDump->Branch("ok", &dOk, "ok/I"); tDump->Branch("corrected", &dCorr, "corrected/I");
    tDump->Branch("tref", &dTref, "tref/D"); tDump->Branch("scale", &dSc, "scale/D"); tDump->Branch("delay", &dDc, "delay/I"); tDump->Branch("noise", &dNoise, "noise/D");
    tDump->Branch("yA", dYA, TString::Format("yA[%d]/F", kDumpN)); tDump->Branch("yB", dYB, TString::Format("yB[%d]/F", kDumpN)); }
  for(const std::string& fn : files){
    TFile fin(fn.c_str()); TTree* t = (TTree*)fin.Get("sources"); if(!t) continue;
    char night[16], file[256]; Long64_t entry; Int_t N, prim, src[PPS]; Float_t pe[PPS]; static Short_t raw[NPIX*NS];
    t->SetBranchAddress("night", night); t->SetBranchAddress("file", file); t->SetBranchAddress("entry", &entry); t->SetBranchAddress("N", &N);
    t->SetBranchAddress("primary", &prim); t->SetBranchAddress("src", src); t->SetBranchAddress("pe", pe); t->SetBranchAddress("raw", raw);
    for(Long64_t k = 0; k < t->GetEntries(); k++){ t->GetEntry(k);
      bool wanted = false; for(auto& w : want) if(std::get<0>(w) == night && std::get<1>(w) == file && std::get<2>(w) == entry) wanted = true;
      if(!wanted) continue;
      // event label: night_hhmmss_part_E<entry> from the merged file name (..._2024-10-12T11:10:30.952_0000.root)
      TString base = file; const Ssiz_t tp = base.Index("T"); TString hms = tp > 0 ? TString(base(tp + 1, 8)).ReplaceAll(":", "") : TString("x");
      const Ssiz_t dot = base.Last('.'); TString part = dot > 4 ? TString(base(dot - 4, 4)) : TString("0");
      const TString label = TString::Format("%s_%s_%s_E%lld", night, hms.Data(), part.Data(), entry);

      // ---- 1. pedestals ----
      std::vector<double> ped(NPIX, 0), rms(NPIX, 0); std::vector<char> ok(NPIX, 0);
      for(int c = 0; c < NPIX; c++){ const short* r = &raw[c*NS]; double s = 0; for(int n = 0; n <= 99; n++) s += r[n]; const double p = s/100;
        if(p < 3000 || p > 4100) continue; double v = 0; for(int n = 0; n <= 99; n++) v += (r[n]-p)*(r[n]-p); ped[c] = p; rms[c] = sqrt(v/100); ok[c] = 1; }
      auto yB = [&](int c, int n)->double{ return ped[c] - raw[c*NS + n]; };

      // ---- 2. sources and classes ----
      fitN::Found S = fitN::FindSources(raw, ped, rms, ok, SECPE, kFlatADC, CameraBin);
      bool same = (int)S.sources.size() == N; for(int i = 0; i < N && same; i++) same = S.sources[i] == src[i];
      if(!same) printf("WARNING %s: sources differ from the scan's list (scan N %d, now %zu)\n", label.Data(), N, S.sources.size());
      int Ns = S.sources.size(); const int siab = S.sources[0]/PPS; const int NsFound = Ns;
      int ax, ay; CameraBin(S.sources[0], &ax, &ay);
      std::vector<int> cls, mates, quad, isSrc, receivers; std::vector<fitN::Src> init;
      // classes and start values of the CURRENT source list (a lambda since 2026-11-09: ITERDROP changes the list; same arithmetic)
      auto SetClasses = [&](){ Ns = S.sources.size(); cls.assign(NPIX, kOther); mates.clear(); quad.clear(); isSrc.assign(NPIX, -1);
        for(int i = 0; i < Ns; i++) isSrc[S.sources[i]] = i;
        for(int p = 0; p < NPIX; p++){ int x, y; CameraBin(p, &x, &y);
          if(isSrc[p] >= 0) cls[p] = kSrc; else if(p/PPS == siab){ cls[p] = kMate; mates.push_back(p); } else if(x/8 == ax/8 && y/8 == ay/8){ cls[p] = kQuad; quad.push_back(p); } }
        receivers = S.sources; receivers.insert(receivers.end(), mates.begin(), mates.end()); receivers.insert(receivers.end(), quad.begin(), quad.end());
        init.clear(); for(int p : S.sources) init.push_back(fitN::MakeSrc(raw, p, ped[p], rms[p])); };
      SetClasses();

      // predictions of a fit: z[r] = sum over sources s != r of Library::Predict (case by receiver: mates in the SIAB, quadrant elsewhere)
      std::vector<std::vector<double>> z(NPIX);
      std::vector<int> corrected(NPIX, 0);
      double tref = 0;
      auto Predict = [&](const fitN::Result& F){
        for(int c : receivers){ z[c].assign(NS, 0); corrected[c] = 0; if(!ok[c] || rms[c] < kFlatADC) continue;
          for(const fitN::Src& s : F.s){ if(s.pix == c) continue; const int cs = fitN::CaseFor(s, c); if(!fit2p::Row(lib, s.pix, cs, c)) continue; corrected[c]++;
            for(int n = 0; n < NS; n++) z[c][n] += lib.Predict(s.pix, cs, c, 10.0*n, s.Origin(), s.Apred()); } }
        tref = 1e300; for(const fitN::Src& s : F.s) tref = std::min(tref, s.sat ? s.thalf : 10.0*s.k0); };
      // K of the non-source SIAB pixels (average data vs average prediction), and its diagnostics
      // 2026-11-09 (NEWMODE): d = the whole-sample delay of the prediction that is used (dBest if MP_XSHIFT, else 0), dBest = the
      // lowest chi2 of delta = -1, 0, +1 (0 on a tie); Kd / chd = K and chi2/(nS - 1) at delta = -1, 0, +1. avgZ = the average
      // prediction DELAYED by d (what K, the rms and the pages use), avgZ0 = not delayed. Continuous delay (logged only): dCont, KCont,
      // chCont and the curve contD / contChi (ContScan below).
      struct KRes { double K = NAN, Kerr = NAN, Klate = NAN, sigAvg = NAN, rB = NAN, r1 = NAN, rK = NAN, ch1 = NAN, chK = NAN; int nAvg = 0, nS = 0; std::vector<double> avgY, avgZ; std::vector<int> used;
        int d = 0, dBest = 0; double Kd[3] = {NAN, NAN, NAN}, chd[3] = {NAN, NAN, NAN}; std::vector<double> avgZ0;
        double dCont = NAN, KCont = NAN, chCont = NAN; std::vector<double> contD, contChi; };
      auto zAt = [&](const std::vector<double>& v, int n, int d)->double{ const int m = n - d; return (m >= 0 && m < NS) ? v[m] : 0.0; };   // v delayed by d samples
      auto Kof = [&](const std::vector<int>& set)->KRes{ KRes k; k.avgY.assign(NS, 0); k.avgZ.assign(NS, 0); double var = 0;
        for(int c : set){ if(!ok[c] || !corrected[c]) continue; k.used.push_back(c); k.nAvg++; var += pow(std::max(1.0, rms[c]), 2); for(int n = 0; n < NS; n++){ k.avgY[n] += yB(c, n); k.avgZ[n] += z[c][n]; } }
        if(k.nAvg < kMinKPixels) return k;
        for(int n = 0; n < NS; n++){ k.avgY[n] /= k.nAvg; k.avgZ[n] /= k.nAvg; } k.sigAvg = sqrt(var)/k.nAvg;
        if(NEWMODE){ k.avgZ0 = k.avgZ;
          for(int d = -1; d <= 1; d++){ double syz = 0, szz = 0; int m = 0;
            for(int n = 0; n < NS; n++){ const double u = 10.0*n - tref; if(u < kResFirst || u > kResLast) continue; const double zz = zAt(k.avgZ0, n, d); syz += k.avgY[n]*zz; szz += zz*zz; m++; }
            if(szz <= 0 || m < 2) continue; const double Kx = syz/szz; double ch = 0;
            for(int n = 0; n < NS; n++){ const double u = 10.0*n - tref; if(u < kResFirst || u > kResLast) continue; ch += pow((k.avgY[n] - Kx*zAt(k.avgZ0, n, d))/k.sigAvg, 2); }
            k.Kd[d + 1] = Kx; k.chd[d + 1] = ch/(m - 1); }
          for(int d : {-1, 1}) if(std::isfinite(k.chd[d + 1]) && (!std::isfinite(k.chd[k.dBest + 1]) || k.chd[d + 1] < k.chd[k.dBest + 1])) k.dBest = d;
          k.d = XSHIFT ? k.dBest : 0;
          for(int n = 0; n < NS; n++) k.avgZ[n] = zAt(k.avgZ0, n, k.d); }
        double syz = 0, szz = 0, syzL = 0, szzL = 0;
        for(int n = 0; n < NS; n++){ const double u = 10.0*n - tref; if(u < kResFirst || u > kResLast) continue; syz += k.avgY[n]*k.avgZ[n]; szz += k.avgZ[n]*k.avgZ[n]; k.nS++;
          if(u >= kLateFirst){ syzL += k.avgY[n]*k.avgZ[n]; szzL += k.avgZ[n]*k.avgZ[n]; } }
        if(szz <= 0) return k;
        k.K = syz/szz; k.Klate = szzL > 0 ? syzL/szzL : NAN; double rb = 0, r1 = 0, rk = 0; k.ch1 = k.chK = 0;
        for(int n = 0; n < NS; n++){ const double u = 10.0*n - tref; if(u < kResFirst || u > kResLast) continue; const double y = k.avgY[n], zz = k.avgZ[n];
          rb += y*y; r1 += (y - zz)*(y - zz); rk += (y - k.K*zz)*(y - k.K*zz); k.ch1 += pow((y - zz)/k.sigAvg, 2); k.chK += pow((y - k.K*zz)/k.sigAvg, 2); }
        k.rB = sqrt(rb/k.nS); k.r1 = sqrt(r1/k.nS); k.rK = sqrt(rk/k.nS); k.ch1 /= k.nS; k.chK /= (k.nS - 1);
        k.Kerr = k.sigAvg/sqrt(szz)*sqrt(std::max(1.0, k.chK)); return k; };
      // continuous delay (NEWMODE, logged only): Zbar re-predicted with every source's time origin moved by dd ns (Library::Predict's
      // arithmetic: Interp(T, 10 n - origin - dd) x A for the linear cases; dd = 10 delta gives the whole-sample values), dd = -10..+10 ns
      // in 0.25 ns steps; K(dd) and chi2(dd)/(nS - 1) as for delta; the lowest chi2 is kept.
      auto ContScan = [&](const fitN::Result& Fr, KRes& k){ if(!NEWMODE || k.nAvg < kMinKPixels || !std::isfinite(k.K)) return;
        struct TR { const std::vector<float>* T; double a, o; }; std::vector<TR> tr;
        for(int c : k.used) for(const fitN::Src& s : Fr.s){ if(s.pix == c) continue; const int cs = fitN::CaseFor(s, c); const std::vector<float>* T = fit2p::Row(lib, s.pix, cs, c); if(!T) continue;
          tr.push_back({T, xtalk::Library::LinearCase(cs) ? s.Apred() : 1.0, s.Origin()}); }
        std::vector<int> win; for(int n = 0; n < NS; n++){ const double u = 10.0*n - tref; if(u >= kResFirst && u <= kResLast) win.push_back(n); }
        if(win.size() < 2) return; std::vector<double> zb(win.size()); double best = 1e300;
        for(int g = -40; g <= 40; g++){ const double dd = 0.25*g; std::fill(zb.begin(), zb.end(), 0.0);
          for(const TR& x : tr) for(size_t w = 0; w < win.size(); w++) zb[w] += x.a*xtalk::Interp(*x.T, 10.0*win[w] - (x.o + dd));
          double syz = 0, szz = 0; for(size_t w = 0; w < win.size(); w++){ zb[w] /= k.nAvg; syz += k.avgY[win[w]]*zb[w]; szz += zb[w]*zb[w]; }
          if(szz <= 0) continue; const double Kx = syz/szz; double ch = 0;
          for(size_t w = 0; w < win.size(); w++) ch += pow((k.avgY[win[w]] - Kx*zb[w])/k.sigAvg, 2); ch /= (win.size() - 1);
          k.contD.push_back(dd); k.contChi.push_back(ch); if(ch < best){ best = ch; k.dCont = dd; k.KCont = Kx; k.chCont = ch; } } };

      // ---- 2b. ITERDROP (2026-11-09): remove secondaries that look like the SIAB crosstalk pixels, one per round, refit ----
      std::vector<std::string> iterLog;      // iterdrop.txt: R / REF / SEC / ACT lines per round
      std::vector<int> removedXT, droppedConn; int iterRounds = 0; double iterLastK = NAN;
      if(ITERDROP && Ns >= 2){
        std::vector<char> excl(NPIX, 0); for(int p : S.unconnected) excl[p] = 1;      // >= secPE raw, not connected: may carry real light
        for(int it = 1; ; it++){ iterRounds = it;
          // the fit of this source list, exactly the mode-B loop of step 3 below (silent)
          fitN::Result Fi = fitN::FitSources(lib, raw, init, true, 1.0, 0); Predict(Fi); KRes Ki = Kof(mates);
          if(XKFIT && Ns >= 2){ double xk = 1; int dk = 0; for(int r = 1; r <= kXkMaxRounds; r++){ if(!std::isfinite(Ki.K) || (fabs(Ki.K - xk) < kXkTol && Ki.d == dk)) break;
              xk = Ki.K; dk = Ki.d; Fi = fitN::FitSources(lib, raw, init, true, xk, 0, fit2p::kMaxSatIter, 6, dk); Predict(Fi); Ki = Kof(mates); } }
          iterLastK = Ki.K;
          const double sK = std::isfinite(Ki.K) ? Ki.K : 1.0;                         // the SIAB pixels' scale in step 4
          // corrected peak, kept in PE for the range test (printed x 24.1 = ADC): largest of y - s z(n - d) in samples 230-250 (= peAfter for a source); d = 0 unless MP_XSHIFT
          auto cpk = [&](int c, double sc, int d){ double b = -1e9; for(int n = fit2p::kW0; n <= fit2p::kW1; n++) b = std::max(b, yB(c, n) - sc*zAt(z[c], n, d)); return b/ADCPE; };
          auto crms = [&](int c, double sc, int d){ double a = 0; int k = 0; for(int n = 0; n < NS; n++){ const double u = 10.0*n - tref; if(u < kResFirst || u > kResLast) continue; const double v = yB(c, n) - sc*zAt(z[c], n, d); a += v*v; k++; } return k ? sqrt(a/k) : NAN; };   // ADC
          { std::string rl = Form("R %d M %d kappa %.4f K %.4f", it, Ns, Fi.xscale, Ki.K); if(NEWMODE) rl += Form(" dS %d dfit %d", Ki.d, Fi.xshift); iterLog.push_back(rl); }
          double rhi = -1e9, rlo = 1e9; int nref = 0;
          for(int c : mates){ if(!ok[c] || !corrected[c] || excl[c]) continue; const double v = cpk(c, sK, Ki.d); rhi = std::max(rhi, v); rlo = std::min(rlo, v); nref++;
            iterLog.push_back(Form("REF %d %.3f %.3f", c, v*ADCPE, crms(c, sK, Ki.d))); }
          int drop = -1; double dv = 1e9; TString L = Form("round %d: M %d, kappa %.4f, K %.4f; %d reference pixels %.2f .. %.2f ADC; secondaries", it, Ns, Fi.xscale, Ki.K, nref, rlo*ADCPE, rhi*ADCPE);
          for(int i = 1; i < Ns; i++){ const double v = cpk(S.sources[i], Fi.xscale, Fi.xshift); const bool in = v <= rhi;
            iterLog.push_back(Form("SEC %d %.3f %.3f %d", S.sources[i], v*ADCPE, crms(S.sources[i], Fi.xscale, Fi.xshift), (int)in)); L += Form(" P%d %.2f%s", S.sources[i], v*ADCPE, in ? " (in range)" : "");
            if(in && v < dv){ dv = v; drop = i; } }
          if(nref < kMinKPixels){ iterLog.push_back("ACT stop too_few_reference_pixels"); if(VERBOSE) printf("  ITERDROP %s -> stop: too few reference pixels\n", L.Data()); break; }
          if(drop < 0){ iterLog.push_back("ACT stop none_in_range"); if(VERBOSE) printf("  ITERDROP %s -> none in range, stop\n", L.Data()); break; }
          const int pd = S.sources[drop]; removedXT.push_back(pd); iterLog.push_back(Form("ACT remove %d", pd)); L += Form(" -> remove P%d", pd);
          S.sources.erase(S.sources.begin() + drop); S.pe.erase(S.pe.begin() + drop);
          // secondaries must stay connected to the primary (touching incl. diagonals, directly or through other sources)
          std::vector<int> keep = {S.sources[0]}; std::vector<char> in(NPIX, 0); in[S.sources[0]] = 1;
          for(size_t k = 0; k < keep.size(); k++){ int x0, y0; CameraBin(keep[k], &x0, &y0);
            for(int c : S.sources){ if(in[c]) continue; int x, y; CameraBin(c, &x, &y); if(std::abs(x - x0) <= 1 && std::abs(y - y0) <= 1){ in[c] = 1; keep.push_back(c); } } }
          for(int i = (int)S.sources.size() - 1; i >= 1; i--) if(!in[S.sources[i]]){ const int pc = S.sources[i]; droppedConn.push_back(pc); excl[pc] = 1;
            iterLog.push_back(Form("ACT drop %d", pc)); L += Form(", drop P%d (no longer connected)", pc); S.sources.erase(S.sources.begin() + i); S.pe.erase(S.pe.begin() + i); }
          if(VERBOSE) printf("  ITERDROP %s\n", L.Data());
          SetClasses();
          if(Ns == 1){ iterLog.push_back(Form("R %d M 1", it + 1)); iterLog.push_back("ACT stop only_primary_left"); iterRounds = it + 1; if(VERBOSE) printf("  ITERDROP only the primary left, stop\n"); break; }
        }
      }

      // ---- 3. fit, mode B loop ----
      if(VERBOSE) printf("\n==== %s: N %d sources", label.Data(), Ns); if(VERBOSE) for(int i = 0; i < Ns; i++) printf(" P%d %.1f ADC%s", S.sources[i], S.pe[i]*ADCPE, init[i].sat ? " SAT" : ""); if(VERBOSE) printf("\n");
      fitN::Result F = fitN::FitSources(lib, raw, init, true, 1.0, 0); Predict(F); KRes K = Kof(mates);
      const double Kfirst = K.K; int rounds = 1; bool conv = Ns == 1 || !XKFIT;
      if(XKFIT && Ns >= 2){ double xk = 1; int dk = 0;
        for(int r = 1; r <= kXkMaxRounds; r++){ rounds = r;
          if(VERBOSE){ printf("  round %d: cross terms x %.4f ->", r, xk); if(NEWMODE) printf(" (delayed %+d)", dk); for(auto& s : F.s){ const TString av = s.sat ? TString::Format("%.2f", s.thalf - 10.0*F.s[0].k0) : TString::Format("%.2f", s.A); printf(" P%d %s %s", s.pix, s.sat ? "t_half" : "A", av.Data()); } printf(" -> K %.4f", K.K);
            if(NEWMODE) printf(", delta %+d (K / chi2 at delta -1: %.4f / %.3f, 0: %.4f / %.3f, +1: %.4f / %.3f; best %+d)", K.d, K.Kd[0], K.chd[0], K.Kd[1], K.chd[1], K.Kd[2], K.chd[2], K.dBest); printf("\n"); }
          if(!std::isfinite(K.K)) break;
          if(fabs(K.K - xk) < kXkTol && K.d == dk){ conv = true; break; }
          xk = K.K; dk = K.d; F = fitN::FitSources(lib, raw, init, true, xk, 0, fit2p::kMaxSatIter, 6, dk); Predict(F); K = Kof(mates); } }
      // The same K measured on the 48 quadrant pixels' average (decision log 11, 2026-11-06: diagnostic only). Since 2026-11-09 with
      // MP_QUADK = 1 it is APPLIED to the quadrant pixels (with its own delta_Q if MP_XSHIFT); with MP_QUADK = 0 the quadrant keeps eq. 6 (x 1).
      KRes KQ = Kof(quad);
      ContScan(F, K); ContScan(F, KQ);              // continuous delays, logged only (NEWMODE)
      // ---- 4. correction ----
      std::vector<double> sc(NPIX, 1.0); std::vector<int> dc(NPIX, 0);   // per pixel: scale and whole-sample delay of the subtracted prediction
      const bool applyK = Ns >= 2 && std::isfinite(K.K);
      if(applyK) for(int c : mates){ sc[c] = K.K; dc[c] = K.d; }
      for(int p : S.sources){ sc[p] = F.xscale; dc[p] = F.xshift; }
      const bool measKQ = Ns >= 2 && std::isfinite(KQ.K), applyKQ = QUADK && measKQ;
      if(measKQ) for(int c : quad){ if(QUADK) sc[c] = KQ.K; dc[c] = KQ.d; }     // KQ.d = 0 unless MP_XSHIFT
      const int dS = applyK ? K.d : 0, dQ = measKQ ? KQ.d : 0;
      std::vector<double> rawc(NPIX*NS), pedc(ped); std::vector<int> floorKept(NPIX, 0);
      for(int c = 0; c < NPIX; c++) for(int n = 0; n < NS; n++) rawc[c*NS + n] = raw[c*NS + n];
      for(int c : receivers){ if(!corrected[c]) continue; const bool satSrc = isSrc[c] >= 0 && F.s[isSrc[c]].sat;
        for(int n = 0; n < NS; n++){ if(satSrc && raw[c*NS + n] <= fit2p::kFloorADC){ floorKept[c]++; continue; } rawc[c*NS + n] = raw[c*NS + n] + sc[c]*zAt(z[c], n, dc[c]); }
        double s = 0; for(int n = 0; n <= 99; n++) s += rawc[c*NS + n]; pedc[c] = s/100; }
      auto yA = [&](int c, int n)->double{ return pedc[c] - rawc[c*NS + n]; };
      // metrics
      std::vector<double> rmsB(NPIX, NAN), rmsA(NPIX, NAN), camB(NPIX, NAN), camA(NPIX, NAN), camBA(NPIX, NAN);   // 2026-11-09: camB = PE (kept for the secPE test), camBA and the rest in ADC
      for(int c = 0; c < NPIX; c++){ if(!ok[c]) continue; double b = 0, a = 0; int k = 0;
        for(int n = 0; n < NS; n++){ const double u = 10.0*n - tref; if(u < kResFirst || u > kResLast) continue; b += yB(c,n)*yB(c,n); a += yA(c,n)*yA(c,n); k++; }
        rmsB[c] = sqrt(b/k); rmsA[c] = sqrt(a/k); double mb = -1e9, ma = -1e9;
        for(int n = fit2p::kW0; n <= fit2p::kW1; n++){ mb = std::max(mb, yB(c,n)); ma = std::max(ma, yA(c,n)); } camB[c] = mb/ADCPE; camBA[c] = mb; camA[c] = ma; }
      auto mean = [&](const std::vector<int>& set, const std::vector<double>& v, bool noise = false){ double s = 0; int m = 0; for(int c : set) if(ok[c] && corrected[c]){ s += noise ? rms[c] : v[c]; m++; } return m ? s/m : NAN; };
      const double mB = mean(mates, rmsB), mA = mean(mates, rmsA), mN = mean(mates, rmsB, true), qB = mean(quad, rmsB), qA = mean(quad, rmsA), qN = mean(quad, rmsB, true);
      // each secondary after the OTHER sources' crosstalk (mode B scale), for the 20 PE reminder
      std::vector<double> peAfter(Ns, NAN); for(int i = 0; i < Ns; i++){ const int p = S.sources[i]; double best = -1e9;
        for(int n = fit2p::kW0; n <= fit2p::kW1; n++) best = std::max(best, yB(p, n) - F.xscale*zAt(z[p], n, F.xshift)); peAfter[i] = best/ADCPE; }
      int nXO = 0; for(int i = 1; i < Ns; i++) if(peAfter[i] < SECPE) nXO++;
      double qAK = NAN; if(std::isfinite(KQ.K)){ double s = 0; int m = 0; for(int c : quad){ if(!ok[c] || !corrected[c]) continue; double a = 0; int k = 0;
          for(int n = 0; n < NS; n++){ const double u = 10.0*n - tref; if(u < kResFirst || u > kResLast) continue; const double v = yB(c, n) - KQ.K*zAt(z[c], n, KQ.d); a += v*v; k++; }
          s += sqrt(a/k); m++; } qAK = m ? s/m : NAN; }
      int nQBright = 0; for(int c : quad) if(ok[c] && camB[c] >= SECPE) nQBright++;   // quadrant pixels >= secPE x 24.1 ADC raw (482 ADC for 20 PE), logged
      if(tDump){ snprintf(dLab, sizeof(dLab), "%s", label.Data()); dNs = Ns; dTref = tref;
        for(int c : receivers){ dPix = c; dCls = cls[c]; dSi = isSrc[c]; dSat = dSi >= 0 ? (int)F.s[dSi].sat : 0; dOk = ok[c]; dCorr = corrected[c]; dSc = sc[c]; dDc = dc[c]; dNoise = rms[c];
          for(int j = 0; j < kDumpN; j++){ const int n = kDump0 + j; dYA[j] = ok[c] ? yA(c, n) : 0; dYB[j] = ok[c] ? yB(c, n) : 0; } tDump->Fill(); } }
      if(VERBOSE){ printf("  %s after %d rounds: fit x %.4f, K %.4f (K = 1 fit gave %.4f; K_late %.4f; %d non-source SIAB pixels)%s\n", conv ? "converged" : "NOT converged", rounds, F.xscale, K.K, Kfirst, K.Klate, K.nAvg, applyK ? "" : "  [K not applied]");
        for(int i = 0; i < Ns; i++){ const fitN::Src& s = F.s[i]; printf("  %s P%d: raw %.1f ADC, after the others' crosstalk %.1f ADC; %s\n", i == 0 ? "primary  " : "secondary", s.pix, S.pe[i]*ADCPE, peAfter[i]*ADCPE,
            s.sat ? Form("SATURATED floor run %d, t_half %+.2f ns", s.nFloor, s.thalf - 10.0*F.s[0].k0) : Form("A %.2f ADC (single %.2f), t0 %+.2f ns", s.A, s.A1, s.t - 10.0*F.s[0].k0)); }
        printf("  rms -50..+700 ns: %zu non-source SIAB pixels %.2f -> %.2f ADC (noise %.2f); %zu quadrant %.2f -> %.2f ADC (noise %.2f); joint chi2/ndf %.2f (single %.2f), flags %s\n",
               mates.size(), mB, mA, mN, quad.size(), qB, qA, qN, F.ndf ? F.chi2w/F.ndf : NAN, F.ndfSingle ? F.chi2wSingle/F.ndfSingle : NAN, F.Flags().c_str());
        if(!NEWMODE) printf("  DIAGNOSTIC (not applied): quadrant K %.3f (K_late %.3f) from the %d quadrant pixels' average; their rms would be %.2f ADC (now %.2f, noise %.2f)\n", KQ.K, KQ.Klate, KQ.nAvg, qAK, qA, qN);
        else { printf("  quadrant K_Q %.4f %s (K_late %.3f) from the %d quadrant pixels' average, delta_Q %+d (best %+d; K / chi2 at -1: %.4f / %.3f, 0: %.4f / %.3f, +1: %.4f / %.3f); rms with it %.2f ADC (applied %.2f, noise %.2f); %d quadrant pixels >= %.0f ADC raw\n",
                      KQ.K, applyKQ ? "APPLIED" : "not applied", KQ.Klate, KQ.nAvg, dQ, KQ.dBest, KQ.Kd[0], KQ.chd[0], KQ.Kd[1], KQ.chd[1], KQ.Kd[2], KQ.chd[2], qAK, qA, qN, nQBright, SECPE*ADCPE);
          printf("  SHIFT: SIAB delta_S %+d applied (best %+d), sources' cross terms delayed %+d; continuous best delay SIAB %+.2f ns (K %.4f, chi2 %.3f vs %.3f at delta 0), quadrant %+.2f ns (K %.4f, chi2 %.3f vs %.3f)\n",
                 dS, K.dBest, F.xshift, K.dCont, K.KCont, K.chCont, K.chd[1], KQ.dCont, KQ.KCont, KQ.chCont, KQ.chd[1]);
          // switchable check: the continuous scan at -10 / 0 / +10 ns must give the whole-sample chi2 at delta -1 / 0 / +1 (re-predicted vs shifted)
          auto chAt = [](const KRes& k, double dd)->double{ for(size_t i = 0; i < k.contD.size(); i++) if(fabs(k.contD[i] - dd) < 1e-9) return k.contChi[i]; return NAN; };
          printf("  CHECK continuous scan at -10/0/+10 ns vs delta -1/0/+1: SIAB %.4f %.4f %.4f vs %.4f %.4f %.4f; quadrant %.4f %.4f %.4f vs %.4f %.4f %.4f\n",
                 chAt(K, -10), chAt(K, 0), chAt(K, 10), K.chd[0], K.chd[1], K.chd[2], chAt(KQ, -10), chAt(KQ, 0), chAt(KQ, 10), KQ.chd[0], KQ.chd[1], KQ.chd[2]); } }

      // ---- files ----
      const TString odir = byN ? TString::Format(outdir, Ns) : TString(outdir);
      const TString dir = TString::Format("%s/event_%s", odir.Data(), label.Data()); gSystem->mkdir(dir, kTRUE);
      const bool writeFiles = PAGES == 1 || PAGES == 0;   // (b) errorstudy: PAGES 0 = result files, no page.   // PAGES 2 = quadrant page only, 3 = camera pages only, 4 = every page (2026-11-08): no result file is written
      if(writeFiles){ FILE* o = fopen(dir + "/summary.txt", "w");
        fprintf(o, "# applytemplatesNsource.C %s. %s %s entry %lld. N %d sources (primary first). Mode B: fit x %.4f, K %.4f (+- %.4f, %d non-source SIAB pixels, K_late %.4f, K = 1 fit gave %.4f), %d rounds, %s; K applied to the non-source SIAB pixels: %s\n",
                day.Data(), night, file, entry, Ns, F.xscale, K.K, K.Kerr, K.nAvg, K.Klate, Kfirst, rounds, conv ? "converged" : "NOT converged", applyK ? "yes" : "no (N = 1 or too few pixels)");
        fprintf(o, "# rms -50..+700 ns after %.1f ns: non-source SIAB %.3f -> %.3f ADC (noise %.3f); quadrant %.3f -> %.3f ADC (noise %.3f). Average of the non-source SIAB pixels: rms %.3f -> eq. 6 %.3f -> K %.3f ADC\n",
                tref, mB, mA, mN, qB, qA, qN, K.rB, K.r1, K.rK);
        fprintf(o, "# joint chi2/ndf %.3f (ndf %d), single fits %.3f; flags %s\n", F.ndf ? F.chi2w/F.ndf : NAN, F.ndf, F.ndfSingle ? F.chi2wSingle/F.ndfSingle : NAN, F.Flags().c_str());
        fprintf(o, "# %s: quadrant K %.4f (K_late %.4f, %d pixels); quadrant rms with it %.3f ADC (%s: %.3f)\n", applyKQ ? "APPLIED (MP_QUADK 1)" : "DIAGNOSTIC, not applied", KQ.K, KQ.Klate, KQ.nAvg, qAK, applyKQ ? "applied x K_Q" : "applied eq. 6", qA);
        fprintf(o, "# role pixel saturated raw_ADC ADC_after_others_crosstalk A_joint_ADC t0_or_thalf_ns A_single_ADC floor_run case_mates rms_before_ADC rms_after_ADC\n");
        for(int i = 0; i < Ns; i++){ const fitN::Src& s = F.s[i];
          fprintf(o, "%s %d %d %.2f %.2f %.3f %.3f %.3f %d %s %.3f %.3f\n", i == 0 ? "primary" : "secondary", s.pix, (int)s.sat, S.pe[i]*ADCPE, peAfter[i]*ADCPE, s.sat ? NAN : s.A, s.sat ? s.thalf : s.t,
                  s.sat ? NAN : s.A1, s.nFloor, s.caseM >= 0 ? xtalk::CaseName(s.caseM) : "none", rmsB[s.pix], rmsA[s.pix]); }
        fprintf(o, "# per pixel: pixel class corrected scale rms_before_ADC rms_after_ADC peak_before_ADC peak_after_ADC noise_ADC\n");
        const char* cn[4] = {"source", "SIAB", "quadrant", "other"};
        for(int c : receivers) fprintf(o, "%d %s %d %.4f %.3f %.3f %.3f %.3f %.3f\n", c, cn[cls[c]], corrected[c], sc[c], rmsB[c], rmsA[c], camBA[c], camA[c], rms[c]);
        if(ITERDROP){ TString r = "", d = ""; for(int p : removedXT) r += Form(" P%d", p); for(int p : droppedConn) d += Form(" P%d", p);
          fprintf(o, "# ITERDROP: found %d sources, kept %d after %d rounds; removed as crosstalk:%s; dropped (no longer connected):%s\n", NsFound, Ns, iterRounds, r.Length() ? r.Data() : " none", d.Length() ? d.Data() : " none"); }
        if(NEWMODE) fprintf(o, "# SHIFT/K_Q (MP_XSHIFT %d, MP_QUADK %d): SIAB delta_S %+d samples applied (best %+d), K(-1,0,+1) %.4f %.4f %.4f, chi2/ndf(-1,0,+1) %.3f %.3f %.3f, continuous best %+.2f ns (K %.4f, chi2/ndf %.3f); "
                               "sources' cross terms delayed %+d; quadrant delta_Q %+d (best %+d), K_Q %.4f %s, K_Q(-1,0,+1) %.4f %.4f %.4f, chi2/ndf(-1,0,+1) %.3f %.3f %.3f, continuous best %+.2f ns (K %.4f, chi2/ndf %.3f); %d quadrant pixels >= %.0f ADC raw\n",
                               XSHIFT, QUADK, dS, K.dBest, K.Kd[0], K.Kd[1], K.Kd[2], K.chd[0], K.chd[1], K.chd[2], K.dCont, K.KCont, K.chCont, F.xshift,
                               dQ, KQ.dBest, KQ.K, applyKQ ? "applied" : "not applied", KQ.Kd[0], KQ.Kd[1], KQ.Kd[2], KQ.chd[0], KQ.chd[1], KQ.chd[2], KQ.dCont, KQ.KCont, KQ.chCont, nQBright, SECPE*ADCPE);
        fclose(o); }
      if(writeFiles && ITERDROP){ FILE* o = fopen(dir + "/iterdrop.txt", "w");
        fprintf(o, "# ITERDROP rounds of %s (applytemplatesNsource.C %s). R round M kappa K | REF pixel corrected_peak_ADC corrected_rms_ADC (SIAB pixels without a source, not >= %.0f ADC raw, unconnected) | SEC pixel corrected_peak_ADC corrected_rms_ADC in_range | ACT remove/drop pixel or stop reason\n", label.Data(), day.Data(), SECPE*ADCPE);
        fprintf(o, "# corrected peak = largest of y - s z in samples 230-250 (s = K for SIAB pixels, kappa for sources); rms over -50..+700 ns, logged only. Final K of the step-3 fit %.4f (last round %.4f)\n", K.K, iterLastK);
        for(auto& l : iterLog) fprintf(o, "%s\n", l.c_str()); fclose(o); }
      if(writeFiles){ FILE* o = fopen(dir + "/camera_pe.txt", "w"); fprintf(o, "# pixel class readable peak_before_ADC peak_after_ADC (largest signal in samples 230-250)\n");
        const char* cn[4] = {"source", "SIAB", "quadrant", "other"}; for(int c = 0; c < NPIX; c++) fprintf(o, "%d %s %d %.3f %.3f\n", c, cn[cls[c]], (int)ok[c], camBA[c], camA[c]); fclose(o); }
      if(writeFiles){ TString s = TString::Format("%s %s %s %lld %d %d %.4f %.4f %.4f %d %d %d %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %d %s", label.Data(), night, file, entry, Ns, (int)F.s[0].sat,
          F.xscale, K.K, Kfirst, K.nAvg, rounds, (int)conv, mB, mA, mN, qB, qA, qN, K.rB, K.r1, K.rK, nXO, F.Flags().c_str());
        s += TString::Format(" %.4f %.4f %.3f", KQ.K, KQ.Klate, qAK);   // diagnostic columns (not applied)
        double sumPE = 0; int nSat = 0; for(int i = 0; i < Ns; i++){ sumPE += S.pe[i]; nSat += F.s[i].sat; }
        s += TString::Format(" %.2f %d %.2f", sumPE*ADCPE, nSat, S.pe[0]*ADCPE);
        if(NEWMODE) s += TString::Format(" %d %d %.4f %.4f %.4f %.3f %.3f %.3f %.2f %.4f %d %d %d %.4f %.4f %.4f %.3f %.3f %.3f %.2f %.4f %d %d",   // 2026-11-09, appended
          dS, K.dBest, K.Kd[0], K.Kd[1], K.Kd[2], K.chd[0], K.chd[1], K.chd[2], K.dCont, K.KCont, F.xshift,
          dQ, KQ.dBest, KQ.Kd[0], KQ.Kd[1], KQ.Kd[2], KQ.chd[0], KQ.chd[1], KQ.chd[2], KQ.dCont, KQ.KCont, (int)applyKQ, nQBright);
        sumLines[odir.Data()].push_back(s.Data()); }

      if(!PAGES) continue;
      const int k0 = F.s[0].k0; auto tns = [&](int n){ return 10.0*(n - k0); };
      auto srcLabel = [&](const fitN::Src& s){ return s.sat ? std::string("SAT") : std::string(Form("%.0f", s.A)); };
      TString srcList; for(int i = 0; i < Ns; i++) srcList += TString::Format("%s%s P%d %s", i ? "," : "", i == 0 ? "primary" : "", S.sources[i], F.s[i].sat ? "SAT" : Form("%.0f ADC", F.s[i].A));
      // what the quadrant pixels got (page titles, 2026-11-09): x K_Q with delta_Q, or x 1 (eq. 6)
      const TString quadTxt = applyKQ ? TString::Format("x K_{Q} = %.3f, #delta_{Q} = %+d", KQ.K, dQ) : (dQ ? TString::Format("x 1, #delta_{Q} = %+d", dQ) : TString("x 1"));

      // ---- quadrant page (2026-11-08, your question "why are there no whole quadrant plots per event in the folders"): ported
      //      from ../twoprimary/applytemplates2primary.C:579-609. The primary's whole 8 x 8 quadrant in camera layout, one panel per
      //      pixel: black = before, red dashed = what was subtracted (= corrected raw - raw, so a saturated source's kept floor
      //      samples show 0), magenta = after; trace - pedestal in ADC, pulse down, as on the two-primary page. Frames: red = source
      //      (thick = primary), blue = SIAB pixel without a source, black = quadrant pixel of the other 3 SIABs.
      if(PAGES == 1 || PAGES == 2 || PAGES == 4){ TCanvas c("cq", "quadrant", 2400, 2500);
        TPad hd("hd", "", 0, 0.955, 1, 1); hd.Draw(); hd.cd();
        Text(0.005, 0.72, Form("#bf{%s} (%s E%lld).  N = %d sources (secondaries #geq %.0f ADC raw):  %s", label.Data(), night, entry, Ns, SECPE*ADCPE, srcList.Data()), 0.18);
        Text(0.005, 0.10, Form("#color[%d]{Source panels (red frames, thick = primary): fitted A, then raw ADC #rightarrow ADC without the other sources' crosstalk;}  #color[%d]{#bf{orange label = crosstalk-only secondary (< %.0f ADC without the others' crosstalk)}}", kRed+1, kOrange+7, SECPE*ADCPE), 0.18);
        const TString qSub = NEWMODE ? TString::Format("SIAB x K = %.3f, #delta = %+d; a source: the others' crosstalk x %.3f, #delta = %+d; quadrant %s", applyK ? K.K : 1.0, dS, F.xscale, F.xshift, quadTxt.Data())
                                     : TString::Format("SIAB x K = %.3f; a source: the others' crosstalk x %.3f; quadrant x 1", applyK ? K.K : 1.0, F.xscale);
        Text(0.005, 0.41, Form("Trace - pedestal [ADC] (pulse down), ns after P%d's peak sample.  #color[%d]{#bf{black: before}},  #color[%d]{#bf{red: subtracted (%s)}},  #color[%d]{#bf{magenta: after}}.  Panel: rms %+.0f..%+.0f ns before #rightarrow after (n = noise), ADC",
                               S.sources[0], colData, colPred, qSub.Data(), colAfter, kResFirst, kResLast), 0.18);
        for(int p = 0; p < NPIX; p++){ if(cls[p] == kOther) continue;
          int x, y; CameraBin(p, &x, &y); const int qx = x - 8*(ax/8), qy = y - 8*(ay/8);
          c.cd(); TPad* pd = new TPad(Form("q%d", p), "", qx/8.0, qy/8.0*0.955, (qx+1)/8.0, (qy+1)/8.0*0.955); pd->SetBit(kCanDelete);
          pd->SetMargin(0.17, 0.03, 0.11, 0.20); pd->Draw(); pd->cd();
          if(!ok[p]){ Text(0.3, 0.5, Form("P%d not readable", p), 0.09); continue; }
          std::vector<double> ex, eb, ez, ea;
          for(int n = 0; n < NS; n++){ const double t = tns(n); if(t < kQuadFirst || t > kQuadLast) continue;
            ex.push_back(t); eb.push_back(-yB(p, n)); ez.push_back(-(rawc[p*NS + n] - raw[p*NS + n])); ea.push_back(-yA(p, n)); }
          double lo = 0, hi = 0; for(auto* v : {&eb, &ez, &ea}) for(double w : *v){ lo = std::min(lo, w); hi = std::max(hi, w); }
          const double span = std::max(hi - lo, 20.0);
          TH1F* fr = new TH1F(Form("qf%d", p), "", 10, kQuadFirst, kQuadLast); fr->SetDirectory(0); fr->SetBit(kCanDelete); fr->SetMinimum(lo - 0.06*span); fr->SetMaximum(hi + 0.06*span);
          fr->GetXaxis()->SetLabelSize(0.07); fr->GetYaxis()->SetLabelSize(0.07); fr->GetXaxis()->SetNdivisions(505); fr->GetYaxis()->SetNdivisions(505); fr->Draw("AXIS");
          const int si = isSrc[p];
          const Color_t frameCol = cls[p] == kSrc ? kRed+1 : cls[p] == kMate ? kAzure+1 : kBlack;
          pd->SetFrameLineColor(frameCol); pd->SetFrameLineWidth(si == 0 ? 6 : cls[p] == kQuad ? 1 : 3);
          TLine* l0 = new TLine(kQuadFirst, 0, kQuadLast, 0); l0->SetLineColor(kGray); l0->SetBit(kCanDelete); l0->Draw();
          Line(ex, eb, colData, 2)->Draw("L"); Line(ex, ez, colPred, 2, 11)->Draw("L"); Line(ex, ea, colAfter, 2)->Draw("L"); pd->RedrawAxis();
          const char* nc = (corrected[p] || si >= 0) ? "" : ", not corrected";
          if(si >= 0){ const fitN::Src& s = F.s[si]; const Color_t lc = si > 0 && peAfter[si] < SECPE ? kOrange+7 : frameCol;
            Text(0.18, 0.89, Form("P%d %s  %s", p, si == 0 ? "PRIMARY" : "secondary", s.sat ? "SAT" : Form("A %.0f", s.A)), 0.080, lc);
            Text(0.18, 0.81, Form("raw %.0f #rightarrow %.0f ADC", S.pe[si]*ADCPE, peAfter[si]*ADCPE), 0.07, lc); }
          else { Text(0.18, 0.89, Form("P%d %s%s", p, cls[p] == kMate ? "SIAB" : "quad", nc), 0.085, frameCol);
            Text(0.18, 0.81, Form("%.0f #rightarrow %.0f ADC  (n %.0f)", rmsB[p], rmsA[p], rms[p]), 0.07, kMagenta+2); } }
        c.SaveAs(dir + "/quadrant.png"); if(PDFS) c.SaveAs(dir + "/quadrant.pdf"); }
      if(PAGES == 2){ printf("wrote %s/quadrant.png\n", dir.Data()); continue; }

      // ---- camera page + trace row ----
      if(PAGES == 1 || PAGES == 3 || PAGES == 4){ const int nightNum = atoi(night); const double horizonY = nightNum >= kNewHorizonRatioDate ? 8.5 : 11.5;
        TH2F hB("hB", "", 16, -0.5, 15.5, 16, -0.5, 15.5), hA("hA", "", 16, -0.5, 15.5, 16, -0.5, 15.5); hB.SetDirectory(0); hA.SetDirectory(0);
        double topB = 0, topA = 0; std::vector<std::pair<int,int>> xs; std::vector<std::string> xsl;
        for(int i = 0; i < Ns; i++){ int x, y; CameraBin(S.sources[i], &x, &y); xs.push_back({x, y}); xsl.push_back(srcLabel(F.s[i])); }
        for(int c = 0; c < NPIX; c++){ int x, y; CameraBin(c, &x, &y); if(cls[c] == kSrc){ hB.SetBinContent(x+1, y+1, 0.001); hA.SetBinContent(x+1, y+1, 0.001); continue; }
          if(!ok[c]) continue; hB.SetBinContent(x+1, y+1, std::max(camBA[c], 0.001)); hA.SetBinContent(x+1, y+1, std::max(camA[c], 0.001)); topB = std::max(topB, camBA[c]); topA = std::max(topA, camA[c]); }
        topB = std::max(ADCPE, ceil(topB)); topA = std::max(ADCPE, ceil(topA));
        TCanvas c("cc", "camera", 3000, 1960); const double yHead = 0.925, yCam = 0.475;
        TPad head("head", "", 0, yHead, 1, 1), p1("p1", "", 0, yCam, 1.0/3, yHead), p2("p2", "", 1.0/3, yCam, 2.0/3, yHead), p3("p3", "", 2.0/3, yCam, 1, yHead);
        TPad r1("r1", "", 0, 0, 1.0/3, yCam), r2("r2", "", 1.0/3, 0, 2.0/3, yCam), r3("r3", "", 2.0/3, 0, 1, yCam);
        head.Draw(); p1.Draw(); p2.Draw(); p3.Draw(); r1.Draw(); r2.Draw(); r3.Draw(); head.cd();
        Text(0.01, 0.72, Form("#bf{%s} (%s E%lld).  #bf{N = %d sources, secondaries #geq %.0f ADC raw} (red boxes, off the colour scale, fitted A in ADC or SAT; thick box = primary):  %s", label.Data(), night, entry, Ns, SECPE*ADCPE, srcList.Data()), 0.18);
        if(!NEWMODE) Text(0.01, 0.42, Form("#color[%d]{Mode B: the sources fitted together with their mutual crosstalk x %.3f;  the %d SIAB pixels without a source x K = %.3f (measured on their average);  quadrant pixels x 1}", colK, F.xscale, K.nAvg, K.K), 0.18);
        else Text(0.01, 0.42, Form("#color[%d]{Mode B: the sources fitted together with their mutual crosstalk x %.3f, delayed %+d sample;  the %d SIAB pixels without a source x K = %.3f, #delta = %+d sample (their average);  the %d quadrant pixels %s (their average)}",
                                   colK, F.xscale, F.xshift, K.nAvg, K.K, dS, KQ.nAvg, quadTxt.Data()), 0.18);
        Text(0.01, 0.12, Form("Camera maps: largest signal in samples 230-250 [ADC]. Scale: brightest other pixel before (%.0f ADC) / after (%.0f ADC).  rms per pixel -50..+700 ns: SIAB %.0f #rightarrow %.0f ADC, quadrant %.0f #rightarrow %.0f ADC (noise %.0f / %.0f)",
                              topB, topA, mB, mA, qB, qA, mN, qN), 0.18);
        TH2F* h1 = (TH2F*)hB.Clone("h1"); TH2F* h2 = (TH2F*)hA.Clone("h2"); TH2F* h3 = (TH2F*)hA.Clone("h3"); for(TH2F* h : {h1, h2, h3}) h->SetDirectory(0);
        for(int i = 1; i <= 16; i++) for(int j = 1; j <= 16; j++){ h1->SetBinContent(i, j, std::min(h1->GetBinContent(i, j), topB)); h2->SetBinContent(i, j, std::min(h2->GetBinContent(i, j), topB)); h3->SetBinContent(i, j, std::min(h3->GetBinContent(i, j), topA)); }
        DrawCamera(&p1, h1, "Before crosstalk removal", topB, horizonY, 8*(ax/8), 8*(ay/8), xs, xsl);
        DrawCamera(&p2, h2, "After, on the before scale", topB, horizonY, 8*(ax/8), 8*(ay/8), xs, xsl);
        DrawCamera(&p3, h3, "After, on its own scale", topA, horizonY, 8*(ax/8), 8*(ay/8), xs, xsl);
        std::vector<double> tx; std::vector<int> tn; for(int n = 0; n < NS; n++){ const double tt = tns(n); if(tt >= kTraceFirst && tt <= kTraceLast){ tx.push_back(tt); tn.push_back(n); } }
        const size_t nt = tx.size(); std::vector<double> avSB(nt, 0), avSA(nt, 0), avQB(nt, 0), avQA(nt, 0); int nSav = 0, nQav = 0, cnt[4] = {0, 0, 0, 0}; double bLo = 0, bHi = 0, aLo = 0, aHi = 0;
        for(int cc = 0; cc < NPIX; cc++){ if(!ok[cc]) continue; cnt[cls[cc]]++; if(cls[cc] == kSrc) continue;
          for(size_t i = 0; i < nt; i++){ const double b = yB(cc, tn[i]), a = yA(cc, tn[i]); bLo = std::min(bLo, b); bHi = std::max(bHi, b); aLo = std::min(aLo, a); aHi = std::max(aHi, a); }
          if(rms[cc] < kFlatADC) continue;
          if(cls[cc] == kMate){ nSav++; for(size_t i = 0; i < nt; i++){ avSB[i] += yB(cc, tn[i]); avSA[i] += yA(cc, tn[i]); } }
          if(cls[cc] == kQuad){ nQav++; for(size_t i = 0; i < nt; i++){ avQB[i] += yB(cc, tn[i]); avQA[i] += yA(cc, tn[i]); } } }
        for(size_t i = 0; i < nt; i++){ if(nSav){ avSB[i] /= nSav; avSA[i] /= nSav; } if(nQav){ avQB[i] /= nQav; avQA[i] /= nQav; } }
        auto Row = [&](TPad* pd, bool after, double lo, double hi, const char* lab){
          pd->cd(); pd->SetLeftMargin(0.15); pd->SetRightMargin(0.15); pd->SetTopMargin(0.19); pd->SetBottomMargin(0.11);
          Frame(Form("tr_%s", pd->GetName()), kTraceFirst, kTraceLast, lo, hi, Form("time after P%d's peak sample [ns]", S.sources[0]), "signal [ADC]");
          HLine(kTraceFirst, kTraceLast, 0, kBlack, 2);
          for(int k : {kOther, kQuad, kMate, kSrc}) for(int cc = 0; cc < NPIX; cc++){ if(!ok[cc] || cls[cc] != k) continue;
            std::vector<double> v(nt); for(size_t i = 0; i < nt; i++) v[i] = (after ? yA(cc, tn[i]) : yB(cc, tn[i]));
            Line(tx, v, k == kOther ? colOther : k == kQuad ? colQuad : k == kMate ? colSIAB : colSrc, 1)->Draw("L"); }   // one thin width for every trace (your request 2026-11-08: "keep all lines the same smaller thickness")
          if(nQav) Line(tx, after ? avQA : avQB, colQuadAvg, 1)->Draw("L"); if(nSav) Line(tx, after ? avSA : avSB, colSIABavg, 1)->Draw("L"); pd->RedrawAxis();
          Text(0.15, 0.945, lab, 0.045);
          Text(0.15, 0.900, Form("#color[%d]{light grey: %d other quadrants}    #color[%d]{dark grey: %d same quadrant, not SIAB}", kGray+1, cnt[kOther], colQuad, cnt[kQuad]), 0.027);
          Text(0.15, 0.862, Form("#color[%d]{purple: %d SIAB, no source}    #color[%d]{green: the %d sources (off the scale)}", colSIAB, cnt[kMate], colSrc, cnt[kSrc]), 0.027);
          Text(0.15, 0.824, Form("averages: #color[%d]{#bf{SIAB (%d), dark purple}},  #color[%d]{#bf{same quadrant not SIAB (%d), black}}", colSIABavg, nSav, colQuadAvg, nQav), 0.027); pd->Update(); };
        Row(&r1, false, bLo, bHi, "Before: every channel's trace"); Row(&r2, true, bLo, bHi, "After, on the before scale"); Row(&r3, true, aLo, aHi, "After, on its own scale");
        c.SaveAs(dir + "/camera_before_after.png"); if(PDFS) c.SaveAs(dir + "/camera_before_after.pdf");
        // SPLITPNG (2026-11-06, your request: folders "storing the before correction post correction pngs"): the three views as
        // separate pictures, each one camera with its trace panel under it: before, after on the before scale, after on its own scale
        if(SPLITPNG){ const char* fname[3] = {"before", "after_same_scale", "after_own_scale"};
          const char* ttl[3] = {"Before crosstalk removal", "After, on the before scale", "After, on its own scale"};
          const char* rtl[3] = {"Before: every channel's trace", "After, on the before scale", "After, on its own scale"};
          TH2F* hh[3] = {h1, h2, h3}; const double zz[3] = {topB, topB, topA};
          for(int v = 0; v < 3; v++){
            TCanvas cv(Form("cv%d", v), "", 1100, 2150);
            TPad sh(Form("sh%d", v), "", 0, 0.89, 1, 1), sp(Form("sp%d", v), "", 0, 0.45, 1, 0.89), sr(Form("sr%d", v), "", 0, 0, 1, 0.45);
            sh.Draw(); sp.Draw(); sr.Draw(); sh.cd();
            Text(0.02, 0.78, Form("#bf{%s}   N = %d sources (secondaries #geq %.0f ADC raw)", label.Data(), Ns, SECPE*ADCPE), 0.12);
            Text(0.02, 0.56, srcList.Data(), 0.095);
            if(!NEWMODE) Text(0.02, 0.34, Form("#color[%d]{mode B: sources x %.3f;  SIAB pixels without a source x K = %.3f;  quadrant x 1}", colK, F.xscale, K.K), 0.095);
            else Text(0.02, 0.34, Form("#color[%d]{mode B: sources x %.3f #delta %+d;  SIAB x K = %.3f #delta %+d;  quadrant %s}", colK, F.xscale, F.xshift, K.K, dS, quadTxt.Data()), 0.095);
            Text(0.02, 0.12, Form("rms -50..+700 ns: SIAB %.0f #rightarrow %.0f ADC, quadrant %.0f #rightarrow %.0f ADC (noise %.0f / %.0f)", mB, mA, qB, qA, mN, qN), 0.095);
            TH2F* hv = (TH2F*)hh[v]->Clone(Form("hv%d", v)); hv->SetDirectory(0);
            DrawCamera(&sp, hv, ttl[v], zz[v], horizonY, 8*(ax/8), 8*(ay/8), xs, xsl);
            Row(&sr, v > 0, v == 2 ? aLo : bLo, v == 2 ? aHi : bHi, rtl[v]);
            cv.SaveAs(dir + "/" + fname[v] + ".png"); if(PDFS) cv.SaveAs(dir + "/" + fname[v] + ".pdf"); delete hv; } }
        delete h1; delete h2; delete h3; }
      if(PAGES == 3){ printf("wrote %s/camera pages\n", dir.Data()); continue; }

      // ---- fit page: one panel per source ----
      // 2026-11-08 (your "why no after put them in"): the after-correction trace (data - the other sources' crosstalk x the fit's
      // factor, = the corrected trace of this source) is drawn in every panel, not only for saturated sources; header on 3 lines.
      if(PAGES == 1 || PAGES == 4 || PAGES == 5){ const int ncol = std::min(Ns, 3), nrow = (Ns + 2)/3; const double HD = 230;
        const double hs = ncol == 1 ? 0.065 : ncol == 2 ? 0.115 : 0.17;
        TCanvas c("cf", "fit", 800*ncol, HD + 700*nrow); TPad hd("hd", "", 0, 1 - HD/(HD + 700*nrow), 1, 1); hd.Draw(); hd.cd();
        if(!NEWMODE) Text(0.005, 0.72, Form("#bf{%s}: %d sources fitted together, mutual crosstalk x %.3f (mode B: K of the SIAB pixels without a source)",
                               label.Data(), Ns, F.xscale), hs);
        else Text(0.005, 0.72, Form("#bf{%s}: %d sources fitted together, mutual crosstalk x %.3f delayed %+d sample (mode B: K and #delta of the SIAB pixels without a source)",
                               label.Data(), Ns, F.xscale, F.xshift), hs);
        Text(0.005, 0.42, Form("joint chi2/ndf %.2f (single fits %.2f), flags %s", F.ndf ? F.chi2w/F.ndf : NAN, F.ndfSingle ? F.chi2wSingle/F.ndfSingle : NAN, F.Flags().c_str()), hs);
        Text(0.005, 0.10, Form("#bullet data   #color[%d]{joint model}   #color[%d]{own pulse A P}   #color[%d]{others' crosstalk}   #color[%d]{#bf{after} = data #minus others' crosstalk}   yellow = fit window", colModel, colOwn, colCross, colAfter), hs);
        for(int i = 0; i < Ns; i++){ const fitN::Src& s = F.s[i]; const int col = i % 3, row = i / 3;
          const double x0 = (double)col/ncol, x1 = (double)(col + 1)/ncol, yTop = 1 - HD/(HD + 700*nrow), rowH = 700.0/(HD + 700*nrow), y1 = yTop - row*rowH, y0 = y1 - rowH;
          std::vector<double> tx, yv, cr, own, model, res, after; const std::vector<float>* P = s.sat ? nullptr : lib.Primary(s.pix);
          double lo = 0, hi = 0, rlo = 0, rhi = 0;
          for(int n = 0; n < NS; n++){ const double tt = tns(n); if(tt < kFitFirstNs || tt > kFitLastNs) continue; tx.push_back(tt);
            const double y = yB(s.pix, n), x = F.xscale*zAt(z[s.pix], n, F.xshift); yv.push_back(y); cr.push_back(x); after.push_back(yA(s.pix, n));
            lo = std::min(lo, std::min(std::min(y, x), after.back())); hi = std::max(hi, std::max(std::max(y, x), after.back()));
            if(P){ const double o = s.A*xtalk::Interp(*P, 10.0*n - s.t); own.push_back(o); model.push_back(o + x); res.push_back(y - o - x); rlo = std::min(rlo, res.back()); rhi = std::max(rhi, res.back()); } }
          c.cd(); TPad* top = new TPad(Form("t%d", i), "", x0, y0 + 0.28*rowH, x1, y1); top->SetBit(kCanDelete); top->SetMargin(0.13, 0.03, 0.03, 0.12); top->Draw(); top->cd();
          TH1F* ft = Frame(Form("ff%d", i), kFitFirstNs, kFitLastNs, lo, hi, "", "signal [ADC]", 0.05); ft->GetXaxis()->SetLabelSize(0);
          if(P){ TBox* w = new TBox(10.0*(s.k0 + fit2p::kFitFirst - k0) - 5, ft->GetMinimum(), 10.0*(s.k0 + fit2p::kFitLast - k0) + 5, ft->GetMaximum()); w->SetFillColorAlpha(kYellow, 0.25); w->SetLineWidth(0); w->SetBit(kCanDelete); w->Draw(); }
          HLine(kFitFirstNs, kFitLastNs, 0, kGray+1, 2); Line(tx, cr, colCross, 3)->Draw("L");
          if(P){ Line(tx, own, colOwn, 2)->Draw("L"); Line(tx, model, colModel, 3)->Draw("L"); } Line(tx, after, colAfter, 2)->Draw("L");
          Points(tx, yv, colData, 20, 0.9)->Draw("P"); top->RedrawAxis();
          Text(0.14, 0.90, Form("#bf{%s P%d}  raw %.0f ADC #rightarrow after %.0f ADC", i == 0 ? "PRIMARY" : "secondary", s.pix, S.pe[i]*ADCPE, peAfter[i]*ADCPE), 0.055);
          Text(0.50, 0.70, s.sat ? Form("SATURATED, floor run %d", s.nFloor) : Form("A = %.0f ADC (single %.0f)", s.A, s.A1), 0.055, colModel);
          Text(0.50, 0.62, s.sat ? Form("t_{half} %+.2f ns", s.thalf - 10.0*k0) : Form("t_{0} %+.2f ns (single %+.2f)", s.t - 10.0*k0, s.t1 - 10.0*k0), 0.050, colModel);
          c.cd(); TPad* bot = new TPad(Form("b%d", i), "", x0, y0, x1, y0 + 0.28*rowH); bot->SetBit(kCanDelete); bot->SetMargin(0.13, 0.03, 0.30, 0.04); bot->Draw(); bot->cd();
          if(P){ Frame(Form("fr%d", i), kFitFirstNs, kFitLastNs, rlo, rhi, Form("time after P%d's peak sample [ns]", S.sources[0]), "data - model", 0.11); HLine(kFitFirstNs, kFitLastNs, 0, kGray+1, 2); Line(tx, res, colModel, 2)->Draw("L"); bot->RedrawAxis(); }
          else Text(0.5, 0.5, "saturated: no amplitude fit; its half-height time is measured with the others' crosstalk removed", 0.09, kGray+2, 22); }
        c.SaveAs(dir + "/fit.png"); if(PDFS) c.SaveAs(dir + "/fit.pdf"); }
      if(PAGES == 5){ printf("wrote %s/fit\n", dir.Data()); continue; }

      // ---- ksum_explained (as applytemplates2primary.C), the SIAB pixels without a source. 2026-11-09 (NEWMODE): the same page for the
      //      quadrant pixels' average = kquad_explained, and two more panels: (e) chi2 vs the delay of the prediction, (f) the residual
      //      left at delta = -1, 0, +1. Both switches 0: the 2 x 2 page as before (same names, sizes, text).
      auto KPage = [&](const KRes& KK, bool isQ, const char* fname){
        const int ncol = NEWMODE ? 3 : 2; const char* pre = isQ ? "q" : ""; const char* kn = isQ ? "K_{Q}" : "K";
        const double noise1 = isQ ? qN : mN; const Color_t colSet = isQ ? colQuad : colSIAB; const bool applied = isQ ? applyKQ : applyK;
        TCanvas c(Form("ce%s", pre), "K explained", 1200*ncol, 1900); TPad hd(Form("hd%s", pre), "", 0, 0.915, 1, 1); hd.Draw(); hd.cd();
        if(!isQ){ Text(0.005, 0.70, Form("#bf{%s}, N = %d sources.  #bf{How the SIAB attenuation factor K is found and applied}: only the %d SIAB %d pixels WITHOUT a source", label.Data(), Ns, KK.nAvg, siab), 0.17);
          Text(0.005, 0.40, NEWMODE ? "Each of them: y^{after}(t) = y(t) #minus K #Sigma_{sources} z_{source}(t #minus 10#delta ns),  z = library templates at the sources' fitted amplitudes / times (saturated: floor-run shape at t_{half})"
                                    : "Each of them: y^{after}(t) = y(t) #minus K #Sigma_{sources} z_{source}(t),  z = library templates at the sources' fitted amplitudes / times (saturated: floor-run shape at t_{half})", 0.17); }
        else { Text(0.005, 0.70, Form("#bf{%s}, N = %d sources.  #bf{How the quadrant factor K_{Q} is found and applied}: the %d quadrant pixels of the other 3 SIABs in the primary's quadrant (all of them; %d of them #geq %.0f ADC raw)", label.Data(), Ns, KK.nAvg, nQBright, SECPE*ADCPE), 0.17);
          Text(0.005, 0.40, "Each of them: y^{after}(t) = y(t) #minus K_{Q} #Sigma_{sources} z_{source}(t #minus 10#delta_{Q} ns),  z = library templates (quadrant case) at the sources' fitted amplitudes / times;  K_{Q} does not enter the sources' fit", 0.17); }
        if(!NEWMODE) Text(0.005, 0.10, Form("K = #Sigma #bar{Y} #bar{Z} / #Sigma #bar{Z}^{2} over %+.0f..%+.0f ns after the earliest source.  #color[%d]{#bf{K = %.3f #pm %.3f}}  (%s; the sources' fit used x %.3f)", kResFirst, kResLast, colK, KK.K, KK.Kerr, applyK ? "applied" : "logged only, N = 1", F.xscale), 0.17);
        else Text(0.005, 0.10, Form("%s = #Sigma #bar{Y}(t) #bar{Z}(t #minus 10#delta) / #Sigma #bar{Z}(t #minus 10#delta)^{2} over %+.0f..%+.0f ns after the earliest source; #delta = #minus1, 0, +1 sample, lowest #chi^{2}.  #color[%d]{#bf{%s = %.3f #pm %.3f, #delta = %+d}}  (%s; the sources' fit used x %.3f, #delta %+d)",
                                    kn, kResFirst, kResLast, colK, kn, KK.K, KK.Kerr, KK.d, applied ? "applied" : (isQ && !QUADK ? "logged only, MP_QUADK 0" : "logged only, N = 1"), F.xscale, F.xshift), 0.17);
        std::vector<double> tx, vY, vZ, vK; std::vector<int> tn; for(int n = 0; n < NS; n++){ const double tt = tns(n); if(tt < kTraceFirst || tt > kTraceLast) continue; tx.push_back(tt); tn.push_back(n); vY.push_back(KK.avgY[n]); vZ.push_back(KK.avgZ[n]); vK.push_back(KK.K*KK.avgZ[n]); }
        auto rmsOf = [&](double Kx, double uFirst){ double s2 = 0; int k = 0; for(int n = 0; n < NS; n++){ const double u = 10.0*n - tref; if(u < uFirst || u > kResLast) continue; s2 += pow(KK.avgY[n] - Kx*KK.avgZ[n], 2); k++; } return k ? sqrt(s2/k) : NAN; };
        TPad* pd[6]; const double ys0[6] = {0.4575, 0.4575, 0, 0, 0.4575, 0}, ys1[6] = {0.915, 0.915, 0.4575, 0.4575, 0.915, 0.4575}; const int colOf[6] = {0, 1, 0, 1, 2, 2};
        for(int i = 0; i < (NEWMODE ? 6 : 4); i++){ c.cd(); const double x0 = (double)colOf[i]/ncol; pd[i] = new TPad(Form("ep%s%d", pre, i), "", x0, ys0[i], x0 + 1.0/ncol, ys1[i]); pd[i]->SetBit(kCanDelete); pd[i]->SetMargin(0.10, 0.03, 0.11, 0.21); pd[i]->Draw(); }
        const TString tAx = Form("time after P%d's peak sample [ns]", S.sources[0]);
        { pd[0]->cd(); double lo = 0, hi = 0; std::vector<std::vector<double>> tr(KK.used.size());
          for(size_t j = 0; j < KK.used.size(); j++) for(int n : tn){ const double v = yB(KK.used[j], n); tr[j].push_back(v); lo = std::min(lo, v); hi = std::max(hi, v); }
          Frame(Form("ea%s", pre), kTraceFirst, kTraceLast, lo, hi, tAx, "signal [ADC]"); HLine(kTraceFirst, kTraceLast, 0, kGray+2, 2); for(auto& v : tr) Line(tx, v, colSet, 1)->Draw("L"); Line(tx, vY, kBlack, 4)->Draw("L"); pd[0]->RedrawAxis();
          Text(0.10, 0.945, Form("#bf{(a) Why the average}: %d traces (#color[%d]{%s}), their average (#bf{black})", KK.nAvg, colSet, isQ ? "dark grey" : "purple"), 0.040);
          Text(0.10, 0.895, Form("noise: one pixel %.0f ADC, the average of the %d: %.0f ADC.", noise1, KK.nAvg, KK.sigAvg), 0.030);
          Text(0.10, 0.855, "The crosstalk ringing is the same in every pixel, so it stays in the average.", 0.030); }
        { pd[1]->cd(); double lo = 0, hi = 0; for(auto* v : {&vY, &vZ, &vK}) for(double w : *v){ lo = std::min(lo, w); hi = std::max(hi, w); }
          Frame(Form("eb%s", pre), kTraceFirst, kTraceLast, lo, hi, tAx, "average signal [ADC]"); HLine(kTraceFirst, kTraceLast, 0, kGray+2, 2);
          Line(tx, vZ, colPred, 3, 7)->Draw("L"); Line(tx, vK, colK, 3)->Draw("L"); Line(tx, vY, kBlack, 3)->Draw("L"); pd[1]->RedrawAxis();
          Text(0.10, 0.945, Form("#bf{(b) The over-correction}: the sum of %d sources' templates (%s = 1)", Ns, kn), 0.040);
          Text(0.10, 0.895, Form("#bf{black: average data #bar{Y}}    #color[%d]{dashed: summed prediction #bar{Z} (%s = 1)}", colPred, kn), 0.030);
          Text(0.10, 0.855, Form("#color[%d]{#bf{orange: %s #times #bar{Z} = %.3f #times #bar{Z}}}", colK, kn, KK.K), 0.030); }
        { pd[2]->cd(); std::vector<double> kx, rf, rl; double hi = 0, kMinF = 0, kMinL = 0, bF = 1e300, bL = 1e300;
          const double kStepK = NEWMODE ? std::max(1.2, 1.3*KK.K)/1200 : 0.001, kTop = NEWMODE ? 1200*kStepK : 1.2;   // NEWMODE: room for K > 1.2
          for(int i = 0; i <= 1200; i++){ const double Kx = kStepK*i, f = rmsOf(Kx, kResFirst), l = rmsOf(Kx, kLateFirst); kx.push_back(Kx); rf.push_back(f); rl.push_back(l); hi = std::max(hi, std::max(f, l));
            if(f < bF){ bF = f; kMinF = Kx; } if(l < bL){ bL = l; kMinL = Kx; } }
          Frame(Form("ec%s", pre), 0, kTop, 0, hi, isQ ? "quadrant factor K_{Q}" : "attenuation factor K", "rms of #bar{Y} #minus K #bar{Z} [ADC]");
          Line(kx, rf, kBlack, 3)->Draw("L"); Line(kx, rl, kBlack, 2, 7)->Draw("L");
          TLine* lk = new TLine(KK.K, 0, KK.K, hi); lk->SetLineColor(colAfter); lk->SetLineWidth(3); lk->SetBit(kCanDelete); lk->Draw();
          const double r0 = rmsOf(0, kResFirst), rk = rmsOf(KK.K, kResFirst), r1 = rmsOf(1, kResFirst); Points({0.0, KK.K, 1.0}, {r0, rk, r1}, colAfter, 20, 2.0)->Draw("P"); pd[2]->RedrawAxis();
          Text(0.10, 0.945, "#bf{(c) How K is tuned}: K = the minimum of the residual's rms", 0.040);
          Text(0.10, 0.895, Form("solid: %+.0f..%+.0f ns, minimum at K = %.3f (K %.3f);  dashed: ringing only, %+.0f..%+.0f ns: %.3f (K_{late} %.3f)", kResFirst, kResLast, kMinF, KK.K, kLateFirst, kResLast, kMinL, KK.Klate), 0.026);
          Text(0.10, 0.855, Form("#color[%d]{rms (dots): K = 0 (none) %.0f ADC,  #bf{K %.0f ADC},  K = 1 %.0f ADC};  noise of the average %.0f ADC", colAfter, r0, rk, r1, KK.sigAvg), 0.026); }
        { pd[3]->cd(); const std::vector<double> Ks = {0, 0.25, 0.5, KK.K, 0.75, 1.0}; const std::vector<Color_t> cols = {kBlue+2, kAzure+1, kCyan+2, colAfter, kOrange+1, kRed+1};
          std::vector<std::vector<double>> rr(Ks.size()); double lo = 0, hi = 0;
          for(size_t j = 0; j < Ks.size(); j++) for(int n : tn){ const double v = (KK.avgY[n] - Ks[j]*KK.avgZ[n]); rr[j].push_back(v); lo = std::min(lo, v); hi = std::max(hi, v); }
          Frame(Form("ed%s", pre), kTraceFirst, kTraceLast, lo, hi, tAx, "#bar{Y} #minus K #bar{Z} [ADC]");
          TBox* band = new TBox(kTraceFirst, -KK.sigAvg, kTraceLast, KK.sigAvg); band->SetFillColorAlpha(kGray, 0.35); band->SetLineWidth(0); band->SetBit(kCanDelete); band->Draw();
          for(size_t j = 0; j < Ks.size(); j++) if(j != 3) Line(tx, rr[j], cols[j], 2)->Draw("L"); Line(tx, rr[3], colAfter, 4)->Draw("L"); pd[3]->RedrawAxis();
          Text(0.10, 0.945, "#bf{(d) The ringing left for each K}: #bar{Y} #minus K #bar{Z}", 0.040);
          Text(0.10, 0.895, "K below the fitted K: ringing in phase with the data (too little removed); above: inverted (too much)", 0.030);
          TString leg = "K = "; for(size_t j = 0; j < Ks.size(); j++) leg += TString::Format("#color[%d]{%s%.2f%s}%s", cols[j], j == 3 ? "#bf{" : "", Ks[j], j == 3 ? " (fit)}" : "", j + 1 < Ks.size() ? ",  " : "");
          Text(0.10, 0.855, leg + TString::Format(";  grey band: #pm1#sigma noise (%.0f ADC)", KK.sigAvg), 0.030); }
        if(NEWMODE){ const Color_t dcol[3] = {kAzure+1, kBlack, kRed+1};
          { pd[4]->cd(); double lo = 1e300, hi = -1e300;   // (e) chi2 vs the delay
            for(double v : KK.contChi){ lo = std::min(lo, v); hi = std::max(hi, v); } for(double v : KK.chd) if(std::isfinite(v)){ lo = std::min(lo, v); hi = std::max(hi, v); }
            if(!(hi > lo)){ lo = 0; hi = 1; }
            Frame(Form("ee%s", pre), -12, 12, lo, hi, "delay of the prediction [ns]", "#chi^{2}/ndf of #bar{Y} #minus K #bar{Z}(t #minus delay)");
            if(KK.contD.size() > 1) Line(KK.contD, KK.contChi, kGray+2, 2)->Draw("L");
            if(std::isfinite(KK.dCont)){ TLine* lc = new TLine(KK.dCont, lo, KK.dCont, hi); lc->SetLineColor(kGray+1); lc->SetLineStyle(7); lc->SetBit(kCanDelete); lc->Draw(); }
            for(int d = -1; d <= 1; d++) if(std::isfinite(KK.chd[d + 1])) Points({10.0*d}, {KK.chd[d + 1]}, d == KK.d ? colAfter : dcol[d + 1], 20, d == KK.d ? 3.0 : 2.0)->Draw("P");
            pd[4]->RedrawAxis();
            Text(0.10, 0.945, "#bf{(e) The time shift #delta}: #chi^{2} at #delta = #minus1, 0, +1 sample (dots), continuous delay (line, logged only)", 0.034);
            Text(0.10, 0.895, Form("#color[%d]{#delta = #minus1: K %.3f, #chi^{2} %.2f}    #color[%d]{0: K %.3f, #chi^{2} %.2f}    #color[%d]{+1: K %.3f, #chi^{2} %.2f}", dcol[0], KK.Kd[0], KK.chd[0], dcol[1], KK.Kd[1], KK.chd[1], dcol[2], KK.Kd[2], KK.chd[2]), 0.030);
            Text(0.10, 0.855, Form("#color[%d]{#bf{used: #delta = %+d}} (%s);  continuous minimum %+.2f ns (K %.3f, #chi^{2} %.2f), dashed", colAfter, KK.d, XSHIFT ? "lowest #chi^{2}" : "MP_XSHIFT 0: #delta = 0", KK.dCont, KK.KCont, KK.chCont), 0.030); }
          { pd[5]->cd(); std::vector<std::vector<double>> rr(3); double lo = 0, hi = 0, rq[3] = {NAN, NAN, NAN};   // (f) the residual at each delta
            for(int d = -1; d <= 1; d++){ if(!std::isfinite(KK.Kd[d + 1])) continue;
              for(int n : tn){ const double v = (KK.avgY[n] - KK.Kd[d + 1]*zAt(KK.avgZ0, n, d)); rr[d + 1].push_back(v); lo = std::min(lo, v); hi = std::max(hi, v); }
              double s2 = 0; int m = 0; for(int n = 0; n < NS; n++){ const double u = 10.0*n - tref; if(u < kResFirst || u > kResLast) continue; s2 += pow(KK.avgY[n] - KK.Kd[d + 1]*zAt(KK.avgZ0, n, d), 2); m++; }
              rq[d + 1] = m ? sqrt(s2/m) : NAN; }
            Frame(Form("ef%s", pre), kTraceFirst, kTraceLast, lo, hi, tAx, "#bar{Y} #minus K(#delta) #bar{Z}(t #minus 10#delta) [ADC]");
            TBox* band = new TBox(kTraceFirst, -KK.sigAvg, kTraceLast, KK.sigAvg); band->SetFillColorAlpha(kGray, 0.35); band->SetLineWidth(0); band->SetBit(kCanDelete); band->Draw();
            for(int d = -1; d <= 1; d++) if(!rr[d + 1].empty() && d != KK.d) Line(tx, rr[d + 1], dcol[d + 1], 2)->Draw("L");
            if(!rr[KK.d + 1].empty()) Line(tx, rr[KK.d + 1], colAfter, 4)->Draw("L"); pd[5]->RedrawAxis();
            Text(0.10, 0.945, "#bf{(f) What the shift does}: the ringing left at #delta = #minus1, 0, +1 sample", 0.036);
            Text(0.10, 0.895, Form("rms %+.0f..%+.0f ns:  #color[%d]{#minus1: %.0f ADC}    #color[%d]{0: %.0f ADC}    #color[%d]{+1: %.0f ADC}    #color[%d]{#bf{thick: used, #delta = %+d}}", kResFirst, kResLast, dcol[0], rq[0], dcol[1], rq[1], dcol[2], rq[2], colAfter, KK.d), 0.030);
            Text(0.10, 0.855, Form("grey band: #pm1#sigma noise of the average (%.0f ADC)", KK.sigAvg), 0.030); } }
        c.SaveAs(dir + "/" + fname + ".png"); if(PDFS) c.SaveAs(dir + "/" + fname + ".pdf"); };
      if(K.nAvg >= kMinKPixels && std::isfinite(K.K)) KPage(K, false, "ksum_explained");
      if(NEWMODE && KQ.nAvg >= kMinKPixels && std::isfinite(KQ.K)) KPage(KQ, true, "kquad_explained");
      printf("wrote %s/\n", dir.Data());
    }
  }
  if(fDump){ fDump->cd(); tDump->Write(); fDump->Close(); printf("dumpNsource: trace dump written\n"); }
  for(auto& kv : sumLines){
  gSystem->mkdir(kv.first.c_str(), kTRUE);
  FILE* o = fopen(TString::Format("%s/applied_summary%s.txt", kv.first.c_str(), tag), "a");
  fseek(o, 0, SEEK_END); if(ftell(o) == 0)
    fprintf(o, "# label night file entry N primary_sat fit_scale K K_of_K1_fit n_K_pixels rounds converged siab_rms_before_ADC siab_rms_after_ADC siab_noise_ADC quad_rms_before_ADC quad_rms_after_ADC quad_noise_ADC avg_rms_before_ADC avg_rms_eq6_ADC avg_rms_K_ADC n_crosstalk_only_secondaries flags quadK_diag quadKlate_diag quad_rms_with_quadK_diag_ADC sum_sources_raw_ADC n_saturated_sources primary_raw_ADC%s\n",
            NEWMODE ? " dS dS_best K_S_dm1 K_S_d0 K_S_dp1 chi2ndf_S_dm1 chi2ndf_S_d0 chi2ndf_S_dp1 shift_S_cont_ns K_S_cont fit_xshift dQ dQ_best K_Q_dm1 K_Q_d0 K_Q_dp1 chi2ndf_Q_dm1 chi2ndf_Q_d0 chi2ndf_Q_dp1 shift_Q_cont_ns K_Q_cont quadK_applied n_quad_ge_secADC_raw" : "");
  for(auto& s : kv.second) fprintf(o, "%s\n", s.c_str()); fclose(o);
  printf("appended %zu events to %s/applied_summary%s.txt\n", kv.second.size(), kv.first.c_str(), tag); }
}
