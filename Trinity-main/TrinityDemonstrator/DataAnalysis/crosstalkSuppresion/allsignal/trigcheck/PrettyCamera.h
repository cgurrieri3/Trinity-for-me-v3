// PrettyCamera.h  (event-plots skill, 2026-11-17)
//
// Draws a Trinity camera image the way MakeCamera does (MakeThingsPretty/CreateCameraImageFromHist/
// PlotCamera.cpp), for figures MakeCamera cannot make by itself: several cameras on one canvas
// (before / after, data / sim), or extra overlays on top. For ONE camera per file, use
// make_event_plots.sh instead, which runs MakeCamera itself.
//
// Each function says which PlotCamera.cpp step it copies. If PlotCamera.cpp changes, change this too.
//
// Use from a ROOT macro run in rootandexact.sif with /exact bound:
//   R__ADD_INCLUDE_PATH(/exact/dict/include)
//   R__LOAD_LIBRARY(/exact/dict/libExACT.so)
//   #include "/home/sstepanoff3/.claude/skills/event-plots/scripts/PrettyCamera.h"
//   TCanvas* c = PrettyCamera::Canvas("c");                 // 1000 x 900, one camera
//   TH2F* h = PrettyCamera::SkyUp(rawHist, "hSkyUp");        // data: flip both axes (raw is sky down)
//   PrettyCamera::Style(h, "PE");
//   PrettyCamera::Draw(h, PrettyCamera::DataHorizonY(20250125));
//   c->SaveAs("x.png");
// Several cameras: Canvas("c", 2000, 900) then c->Divide(2,1) and cd() into each pad before Draw.

#pragma once
#include <IPlotTools.h>
#include <TCanvas.h>
#include <TH2F.h>
#include <TLine.h>
#include <TPad.h>
#include <TPaletteAxis.h>
#include <TText.h>
#include <cctype>
#include <cstdlib>
#include <string>

namespace PrettyCamera {

const double kDegPerPixel = 3.87 / 16.0;     // PlotCamera.h kDegPerPixel: 3.87 deg over 16 pixels
const double kCameraCentre = 7.5;            // PlotCamera.h kCameraCentre: (16 - 1) / 2
const int kNewHorizonRatioDate = 20251001;   // PlotCamera.cpp: 9 ground : 7 sky rows from this night on

// PlotCamera.cpp extractYYYYMMDD: first 8-digit run starting with "20" in the text, else 0.
inline int NightFromText(const std::string& text) {
  for (size_t pos = 0; pos + 8 <= text.size(); pos++) {
    if (text.compare(pos, 2, "20") != 0) continue;
    bool allDigits = true;
    for (size_t d = pos; d < pos + 8; d++)
      if (!std::isdigit(static_cast<unsigned char>(text[d]))) { allDigits = false; break; }
    if (allDigits) return std::atoi(text.substr(pos, 8).c_str());
  }
  return 0;
}

// PlotCamera.cpp, data rows: Sofia's row ratios on the sky-up picture (y from -0.5 to 15.5).
// Before 20251001: 12 ground : 4 sky rows -> y = 11.5. From 20251001: 9 : 7 -> y = 8.5.
inline double DataHorizonY(int night) { return (night >= kNewHorizonRatioDate) ? -0.5 + 9.0 : -0.5 + 12.0; }

// PlotCamera.cpp HorizonRow, sim rows: the tilt horizon on a sky-up picture. Tilt 90 -> 7.5.
inline double SimHorizonY(double tiltDeg) { return kCameraCentre - (90.0 - tiltDeg) / kDegPerPixel; }

// PlotCamera.cpp makeSkyTopHistogram: flip both axes (contents and errors). Raw camera layout
// (bin nx+1, ny+1) has the sky at the BOTTOM, so the flip puts the sky on top. Do not flip an image
// that is already sky-up (TimeWalkCleaning "_su_1" output, CameraBin positions).
inline TH2F* SkyUp(const TH2F* raw, const char* name) {
  TH2F* h = (TH2F*)raw->Clone(name);
  h->SetDirectory(0);
  h->Reset("ICES");
  const int nx = raw->GetNbinsX(), ny = raw->GetNbinsY();
  for (int x = 0; x <= nx + 1; x++)
    for (int y = 0; y <= ny + 1; y++) {
      h->SetBinContent(nx + 1 - x, ny + 1 - y, raw->GetBinContent(x, y));
      h->SetBinError(nx + 1 - x, ny + 1 - y, raw->GetBinError(x, y));
    }
  h->SetEntries(raw->GetEntries());
  return h;
}

// An empty 16 x 16 camera histogram in the stills' binning (-0.5..15.5), for filling per-pixel values.
inline TH2F* NewCamera(const char* name) {
  TH2F* h = new TH2F(name, "", 16, -0.5, 15.5, 16, -0.5, 15.5);
  h->SetDirectory(0);
  return h;
}

// The display settings of the stored stills (ESplots PreN/PostN and Sim_Images.root histograms: stats off,
// minimum -1, labels 0.03, title offsets 1.1 / 1.0) plus MakeCamera's own titles (z offset 1.4, no title).
// zTitle "PE" as MakeCamera's Zaxis column; anything else is written as given.
inline void Style(TH2F* h, const char* zTitle = "PE", double minimum = -1) {
  h->SetStats(0);
  h->SetMinimum(minimum);
  h->GetXaxis()->SetLabelSize(0.03);
  h->GetYaxis()->SetLabelSize(0.03);
  h->GetXaxis()->SetTitleOffset(1.1);
  h->GetYaxis()->SetTitleOffset(1.0);
  h->SetTitle(Form("Temp;Pixels along camera x axis;Pixels along camera y axis;%s", zTitle));
  h->SetTitle("");
  h->GetZaxis()->SetTitleOffset(1.4);
}

// PlotCamera.cpp main: canvas 1000 x 900 per camera, left/right margins 0.15.
inline TCanvas* Canvas(const char* name, int w = 1000, int hgt = 900) {
  TCanvas* c = new TCanvas(name, "Event Display", w, hgt);
  c->SetLeftMargin(0.15);
  c->SetRightMargin(0.15);
  return c;
}

// PlotCamera.cpp main, one camera on the current pad: COLZ, palette at x 0.86-0.90 / y 0.10-0.90,
// grey 6-wide Sky/Ground line with "Sky" 0.75 above and "Ground" 0.6 below at x 13.1 (size 0.05),
// labels dropped when they would leave the frame, red SIAB boundaries. black = the "Cleaned" rows' colour.
inline void Draw(TH2F* hSkyUp, double horizonY, bool drawHorizon = true, bool black = false) {
  gPad->SetLeftMargin(0.15);
  gPad->SetRightMargin(0.15);
  hSkyUp->Draw("COLZ");
  gPad->Update();
  if (TPaletteAxis* p = (TPaletteAxis*)hSkyUp->GetListOfFunctions()->FindObject("palette")) {
    p->SetX1NDC(0.86); p->SetX2NDC(0.90); p->SetY1NDC(0.1); p->SetY2NDC(0.9);
    gPad->Modified(); gPad->Update();
  }
  const Color_t col = black ? kBlack : kGray;
  const double yMin = hSkyUp->GetYaxis()->GetXmin(), yMax = hSkyUp->GetYaxis()->GetXmax();
  if (drawHorizon && horizonY > yMin && horizonY < yMax) {
    TLine* l = new TLine(-0.5, horizonY, 15.5, horizonY);
    l->SetLineWidth(6); l->SetLineColor(col); l->SetBit(kCanDelete); l->Draw();
    if (horizonY + 0.75 < yMax) {
      TText* t = new TText(13.1, horizonY + 0.75, "Sky");
      t->SetTextAlign(22); t->SetTextSize(0.05); t->SetTextColor(col); t->SetBit(kCanDelete); t->Draw();
    }
    if (horizonY - 0.6 > yMin) {
      TText* t = new TText(13.1, horizonY - 0.6, "Ground");
      t->SetTextAlign(22); t->SetTextSize(0.05); t->SetTextColor(col); t->SetBit(kCanDelete); t->Draw();
    }
  }
  IPlotTools::DrawSIABBoundaries();
  gPad->Update();
}

}  // namespace PrettyCamera
