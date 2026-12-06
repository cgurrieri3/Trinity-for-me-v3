// =====================================================================================
//  cameraimages.C  (crosstalkremoval, new 2026-11-03)
//
//  Before / after camera images of one event corrected by applytemplates.C. Your request (2026-11-03): "create another
//  image for the 0487 that has the pre image and the post image like the make camera pretty plots with before being
//  before crosstalk removal and after being after the cross talk removal. This needs to be a script as well".
//
//  Input: <dir>/camera_pe.txt from applytemplates.C: every channel's PE before and after the correction, at its camera
//  position from CameraBin (TimeWalkCleaning/CameraOrientation.h: the raw layout turned 180 degrees, sky up, the same
//  both-axes flip PlotCamera.cpp applies to the cleaning's histograms).
//    MODE 0  each pixel's largest signal (pedestal - trace) in samples 230-250, the cleaning's pulse window and
//            crosstalkimagepng.C's own peak. The crosstalk peaks +2 samples (mates) and +7..+8 samples (quadrant) after
//            the primary, inside the window.
//    MODE 1  every pixel at the primary's peak sample, a single-sample snapshot like the cleaning's camera histograms.
//  PE = ADC / 24.1 (the template code's convention), not the flasher calibration of the cleaning.
//
//  Style copied from MakeThingsPretty/CreateCameraImageFromHist/PlotCamera.cpp (MakeCamera): each camera on a
//  1000 x 900 pad, left/right margins 0.15, COLZ, palette at x 0.86-0.90, y 0.10-0.90, axis titles "Pixels along camera
//  x/y axis", z "PE" (offset 1.4), IPlotTools::DrawSIABBoundaries (red), grey Sky/Ground line between camera rows by
//  Sofia's row ratios (12 ground : 4 sky before 20251001 -> y = 11.5; 9 : 7 from 20251001 -> y = 8.5), "Sky" / "Ground"
//  at x = 13.1, 0.75 above / 0.6 below it. Added here: a header above the two cameras, a label above each, and a black
//  solid box round the 64 pixels of the source's quadrant (the 63 that were corrected + the source).
//
//  Output <dir>/: camera_before_after[_snap].png/.pdf     both cameras on one colour scale, 0 to the brightest pixel
//                 camera_before_after[_snap]_capped.png/.pdf  scale capped at the brightest NON-source pixel of the
//                                                           before image (rounded up to 5 PE); pixels above it,
//                                                           i.e. the source, are drawn at the cap
//                 camera_before_after[_snap].root          the two histograms (sky up), hBefore and hAfter
//  floor_run= (2026-11-04, the SATURATED events of applytemplates_sat.C): when the EVENT line ends in floor_run=<n>, the
//  header says the source is saturated and names the floor-run-n templates (the "case" column then holds the floor run,
//  0 = not corrected). Without it the pages are unchanged (checked byte-identical on image 0487, 2026-11-04).
//  Usage (rootandexact.sif): ./run_cameraimages.sh <pixel> <image> [mode]
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IPlotTools.h"
#include <TFile.h>
#include <TCanvas.h>
#include <TPad.h>
#include <TH2F.h>
#include <TBox.h>
#include <TLine.h>
#include <TText.h>
#include <TLatex.h>
#include <TPaletteAxis.h>
#include <TStyle.h>
#include <TString.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {
  const int    kPixels = 256;
  const double kMinShownPE = 0.001;            // COLZ leaves a bin at or below the minimum unpainted; clamp just above 0
  const int    kNewHorizonRatioDate = 20251001; // PlotCamera.cpp: 9 ground : 7 sky rows from this night on, 12 : 4 before

  struct Pix { int id = -1, x = -1, y = -1, cs = 0; std::string cls; bool ok = false; double before = 0, after = 0; };

  void Text(double x, double y, const char* s, double size, Color_t c = kBlack){
    TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(size); t->SetTextFont(42); t->SetTextColor(c); t->SetBit(kCanDelete); t->Draw(); }

  // one camera, drawn as PlotCamera.cpp draws one (see the header), plus the quadrant box and a label above it
  void DrawCamera(TPad* pd, TH2F* h, const char* label, double zMax, double horizonY, int qx0, int qy0){
    pd->cd(); pd->SetLeftMargin(0.15); pd->SetRightMargin(0.15);
    h->SetTitle(";Pixels along camera x axis;Pixels along camera y axis;PE");
    h->GetZaxis()->SetTitleOffset(1.4);
    h->SetMinimum(0); h->SetMaximum(zMax);
    h->Draw("COLZ");
    pd->Update();
    if(TPaletteAxis* palette = (TPaletteAxis*)h->GetListOfFunctions()->FindObject("palette")){
      palette->SetX1NDC(0.86); palette->SetX2NDC(0.90); palette->SetY1NDC(0.1); palette->SetY2NDC(0.9); pd->Modified(); pd->Update(); }
    TLine* l = new TLine(-0.5, horizonY, 15.5, horizonY); l->SetLineWidth(6); l->SetLineColor(kGray); l->SetBit(kCanDelete); l->Draw();
    TText* t1 = new TText(13.1, horizonY + 0.75, "Sky");    t1->SetTextAlign(22); t1->SetTextSize(0.05); t1->SetTextColor(kGray); t1->SetBit(kCanDelete);
    TText* t2 = new TText(13.1, horizonY - 0.6, "Ground");  t2->SetTextAlign(22); t2->SetTextSize(0.05); t2->SetTextColor(kGray); t2->SetBit(kCanDelete);
    if(horizonY + 0.75 < 15.5) t1->Draw();
    if(horizonY - 0.6 > -0.5) t2->Draw();
    IPlotTools::DrawSIABBoundaries();
    TBox* q = new TBox(qx0 - 0.5, qy0 - 0.5, qx0 + 7.5, qy0 + 7.5); q->SetFillStyle(0); q->SetLineColor(kBlack); q->SetLineWidth(3); q->SetLineStyle(1); q->SetBit(kCanDelete); q->Draw();
    Text(0.15, 0.93, label, 0.045);
    pd->Update();
  }
}

void cameraimages(const char* dir = "applied157/image0487", int MODE = 0)
{
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gStyle->SetPalette(kBird);
  // ---- camera_pe.txt ----
  const TString in = TString::Format("%s/camera_pe.txt", dir);
  std::ifstream f(in.Data()); if(!f){ printf("ERROR: no %s (run applytemplates.C first)\n", in.Data()); return; }
  int image = 0, source = -1, matesCase = 0, w0 = 0, w1 = 0, peakSample = 0; int floorRun = 0; long event = 0; char night[32] = ""; double APE = 0;
  std::vector<Pix> px; std::string l;
  while(std::getline(f, l)){
    if(l.rfind("# EVENT", 0) == 0){
      sscanf(l.c_str(), "# EVENT image=%d night=%31s event=%ld source=%d A_PE=%lf mates_case=%d window=%d-%d peak_sample=%d",
             &image, night, &event, &source, &APE, &matesCase, &w0, &w1, &peakSample);
      if(l.find("floor_run=") != std::string::npos) floorRun = atoi(l.c_str() + l.find("floor_run=") + 10);
      continue; }
    if(l.empty() || l[0] == '#') continue;
    std::istringstream is(l); Pix p; int siab, ok, nb, na; std::string pb, pa, sb, sa;
    if(!(is >> p.id >> siab >> p.x >> p.y >> p.cls >> p.cs >> ok >> pb >> nb >> pa >> na >> sb >> sa)) continue;
    p.ok = ok == 1;
    if(p.ok){ p.before = atof((MODE == 0 ? pb : sb).c_str()); p.after = atof((MODE == 0 ? pa : sa).c_str()); }
    px.push_back(p);
  }
  if(source < 0 || px.size() != (size_t)kPixels){ printf("ERROR: %s: no EVENT line or %zu channels, not %d\n", in.Data(), px.size(), kPixels); return; }
  const int nightNum = atoi(night);
  const double horizonY = nightNum >= kNewHorizonRatioDate ? 8.5 : 11.5;
  int sx = -1, sy = -1, nCorrected = 0, nUnreadable = 0;
  for(auto& p : px){ if(p.id == source){ sx = p.x; sy = p.y; } if(p.cs > 0) nCorrected++; if(!p.ok) nUnreadable++; }
  const int qx0 = (sx/8)*8, qy0 = (sy/8)*8;
  if(floorRun > 0) printf("image %04d (night %s, event %ld): source P%d at camera x %d y %d, SATURATED (clipped %.2f PE), floor run %d; %d channels corrected (floor-run-%d templates); %d unreadable; horizon at y = %.1f\n",
         image, night, event, source, sx, sy, APE, floorRun, nCorrected, floorRun, nUnreadable, horizonY);
  else
  printf("image %04d (night %s, event %ld): source P%d at camera x %d y %d, %.2f PE; %d channels corrected (mates case %d, quadrant case 3); %d unreadable; horizon at y = %.1f\n",
         image, night, event, source, sx, sy, APE, nCorrected, matesCase, nUnreadable, horizonY);

  // ---- the two histograms, sky up ----
  TH2F* hB = new TH2F("hBefore", "", 16, -0.5, 15.5, 16, -0.5, 15.5); hB->SetDirectory(0);
  TH2F* hA = new TH2F("hAfter",  "", 16, -0.5, 15.5, 16, -0.5, 15.5); hA->SetDirectory(0);
  double zMax = 0, capBefore = 0; int clamped = 0;
  for(auto& p : px){
    if(!p.ok) continue;                                            // an unreadable channel stays empty (white)
    if(p.before < kMinShownPE) clamped++; if(p.after < kMinShownPE) clamped++;
    hB->SetBinContent(p.x + 1, p.y + 1, std::max(p.before, kMinShownPE));
    hA->SetBinContent(p.x + 1, p.y + 1, std::max(p.after,  kMinShownPE));
    zMax = std::max(zMax, std::max(p.before, p.after));
    if(p.id != source) capBefore = std::max(capBefore, p.before);
  }
  const double cap = 5.0*ceil(capBefore/5.0);
  // the quadrant, before and after, for the log
  double sB = 0, sA = 0; int nq = 0;
  for(auto& p : px) if(p.cs > 0 && p.ok){ sB += p.before; sA += p.after; nq++; }
  double oB = 0; int no = 0; for(auto& p : px) if(p.cls == "other" && p.ok){ oB += p.before; no++; }
  const char* what = MODE == 0 ? Form("largest signal in samples %d-%d", w0, w1) : Form("signal at P%d's peak sample %d", source, peakSample);
  printf("PE = %s: the %d corrected pixels mean %.2f -> %.2f PE; the %d pixels of the other quadrants (not corrected) mean %.2f PE; %d values below 0 shown as 0\n",
         what, nq, sB/nq, sA/nq, no, oB/no, clamped);

  // ---- pages ----
  const TString base = TString::Format("%s/camera_before_after%s", dir, MODE == 0 ? "" : "_snap");
  for(int capped = 0; capped < 2; capped++){
    const double top = capped ? cap : zMax;
    TH2F* b = (TH2F*)hB->Clone(Form("b%d", capped)); b->SetDirectory(0);
    TH2F* a = (TH2F*)hA->Clone(Form("a%d", capped)); a->SetDirectory(0);
    if(capped) for(int i = 1; i <= 16; i++) for(int j = 1; j <= 16; j++){   // above the cap: drawn at the cap
      b->SetBinContent(i, j, std::min(b->GetBinContent(i, j), cap)); a->SetBinContent(i, j, std::min(a->GetBinContent(i, j), cap)); }
    TCanvas c(Form("c%d", capped), "before / after", 2000, 1000);
    TPad head("head", "", 0, 0.9, 1, 1), left("left", "", 0, 0, 0.5, 0.9), right("right", "", 0.5, 0, 1, 0.9);
    head.Draw(); left.Draw(); right.Draw();
    head.cd();
    if(floorRun > 0)
    Text(0.01, 0.58, Form("#bf{HELD-OUT image %04d} (%s E%ld), source P%d SATURATED (clipped %.1f PE, floor run %d). P%d's floor-run-%d templates applied to %d other pixels of its quadrant (black box)",
                          image, night, event, source, APE, floorRun, source, floorRun, nCorrected), 0.24);
    else
    Text(0.01, 0.58, Form("#bf{HELD-OUT image %04d} (%s E%ld), source P%d %.1f PE. P%d's templates applied to the %d other pixels of its quadrant (black box): mates case %d, other SIABs case 3",
                          image, night, event, source, APE, source, nCorrected, matesCase), 0.24);
    Text(0.01, 0.14, Form("PE = %s, (pedestal - trace) / 24.1 ADC, pedestal = mean of samples 150-219. Same colour scale in both%s",
                          what, capped ? Form(", CAPPED at %.0f PE (P%d drawn at the cap)", cap, source) : ""), 0.24, capped ? kRed+1 : kBlack);
    DrawCamera(&left,  b, "Before crosstalk removal", top, horizonY, qx0, qy0);
    DrawCamera(&right, a, "After crosstalk removal",  top, horizonY, qx0, qy0);
    const TString name = base + (capped ? "_capped" : "");
    c.SaveAs(name + ".png"); c.SaveAs(name + ".pdf");
  }
  { TFile out(base + ".root", "RECREATE"); hB->Write(); hA->Write(); out.Close(); }
  printf("wrote %s.png/.pdf, %s_capped.png/.pdf (cap %.0f PE), %s.root\n", base.Data(), base.Data(), cap, base.Data());
}
