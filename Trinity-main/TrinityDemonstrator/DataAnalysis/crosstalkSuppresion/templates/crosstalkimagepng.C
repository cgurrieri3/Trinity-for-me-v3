// =====================================================================================
//  crosstalkimagepng.C  (made from the template's eventpng.C, see SOURCE.md)
//
//  Draws every chosen crosstalk image: one PNG per image, an animated GIF of a random subset, and the list of the
//  files and event numbers of all of them.
//
//  Each image has three parts:
//    left    the whole camera, EVERY PIXEL AT ITS OWN PEAK BIN (the lowest sample in W0..W1), in PE, log colour scale,
//            with the brightest pixel ringed in red and its SIAB boxed. The SIAB's pixels carry their PE as numbers.
//    middle  each pixel's own peak bin minus the brightest pixel's, on a fixed scale so images compare directly.
//            The SIAB's pixels carry their delay as numbers.
//    right   all 256 traces as baseline - trace in PE, pulse going down: the 240 other pixels grey, the 15 other pixels
//            of the SIAB blue, the brightest red, the window shaded. Whole read-out above, zoomed on the pulse below; the
//            zoom has a red dashed line at the brightest pixel's own peak bin (2026-11-02). The y labels read the signal,
//            baseline - trace, so they grow downwards from 0 at the baseline (2026-11-02, DrawSignalAxis).
//
//  Input:  <indexfile>  images_final/index.txt from mergepulses.C
//  Output: <outdir>/event_NNNN.png   one per image
//          <linoutdir>/event_NNNN.png the same image with the left panel on a LINEAR PE scale, 0-170 PE (2026-11-02; 0-150 until 2026-11-03);
//                                    skipped if <linoutdir> is empty. The GIF keeps the log scale.
//          <gif>                     nrandom of them; delete it first, ROOT appends. <gif>.list names them
//          <listfile>                one row per image: where it is and what it holds
//
//  Camera position comes from CameraBin (TimeWalkCleaning/CameraOrientation.h), so images are sky up like the cleaning's.
//  eventpng.C used the PMPIX lines of the CARE config, a mapping its own header calls unverified.
//
//  PE here = ADC / 24.1, the convention of the template code, and baseline = median of the trace, the same as the index.
//
//  Usage (rootandexact.sif): ./run_images.sh
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IEvent.h"
#include "../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include "rawpath.h"
#include <TFile.h>
#include <TTree.h>
#include <TCanvas.h>
#include <TPad.h>
#include <TH1F.h>
#include <TH2D.h>
#include <TGraph.h>
#include <TBox.h>
#include <TLine.h>
#include <TGaxis.h>
#include <TLatex.h>
#include <TExec.h>
#include <TStyle.h>
#include <TSystem.h>
#include <TRandom3.h>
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

// ---- Settings ------------------------------------------------------------------------------
const bool   kPrintEveryImage = true;   // one line per image: brightest pixel, SIAB lit, in time, median ratio
const double kADCperPE       = 24.1;
const int    kPixels         = 256;
const int    kPixelsPerSIAB  = 16;
const int    kSamples        = 512;
const double kLitPE          = 4;       // same as buildtemplate.C
const int    kMinDelayBins   = 1;       // same as buildtemplate.C
const int    kMaxDelayBins   = 4;
const double kCameraMinPE    = 1;       // fixed colour scale, so images compare directly
const double kCameraMaxPE    = 200;
const double kCameraLinearMaxPE = 170;  // linear copy: above the largest unsaturated primary (~166 PE); was 150, the old band top (2026-11-03)
const int    kTimeRangeBins  = 12;      // the time map runs -12 .. +12 bins from the brightest pixel
const int    kZoomFirstSample = 225;    // lower trace panel
const int    kZoomLastSample  = 300;
const double kZoomMinPE      = -30;
const double kZoomMaxPE      = 20;

namespace {
  struct Image { int num; std::string file, tree; long ev; int ch; double b, amp; int imin; TString night; };

  // One pixel in one event, as the index measures it: median baseline, lowest sample in the window
  struct PixelPeak { double baseline = 0, height = 0; int bin = -1; bool usable = false; };

  PixelPeak MeasurePixel(const std::vector<Int_t>& trace, int W0, int W1)
  {
    PixelPeak p;
    if((int)trace.size() < W1 + 1) return p;
    std::vector<Int_t> sorted(trace);
    std::nth_element(sorted.begin(), sorted.begin() + sorted.size()/2, sorted.end());
    p.baseline = sorted[sorted.size()/2];
    if(p.baseline < 3000 || p.baseline > 4100) return p;        // not a real pixel
    p.bin = std::min_element(trace.begin() + W0, trace.begin() + W1 + 1) - trace.begin();
    p.height = p.baseline - trace[p.bin];
    p.usable = true;
    return p;
  }

  // Same colours as the cleaning's timing maps: kAurora's upper half cut into exactly n colours
  // (GreenToPurplePaletteCommand, TimeWalkCleaning/EventCleaning.h). A TExec, because each pad needs its own palette.
  void SetPadPalette(const char* name, const std::string& command)
  {
    TExec* setPalette = new TExec(name, command.c_str());
    setPalette->SetBit(kCanDelete);
    gPad->GetListOfPrimitives()->AddFirst(setPalette);
  }
  std::string GreenToPurpleCommand(int n)
  {
    return Form("gStyle->SetPalette(kAurora); { const TArrayI& aurora = TColor::GetPalette(); const int n = %d;"
                " const int green = aurora.GetSize()/2, purple = aurora.GetSize() - 1; TArrayI colours(n);"
                " for (int i = 0; i < n; i++) colours[i] = aurora[green + (n > 1 ? i*(purple - green)/(n - 1) : 0)];"
                " gStyle->SetPalette(n, colours.GetArray()); }", n);
  }

  // Red ring on the brightest pixel and a box round its SIAB, on the current camera pad
  void DrawSourceMarks(int sourceX, int sourceY)
  {
    const int blockX = sourceX/4*4, blockY = sourceY/4*4;
    TBox* siab = new TBox(blockX - 0.5, blockY - 0.5, blockX + 3.5, blockY + 3.5);
    siab->SetFillStyle(0); siab->SetLineColor(kBlack); siab->SetLineWidth(2); siab->SetBit(kCanDelete); siab->Draw();
    TBox* ring = new TBox(sourceX - 0.5, sourceY - 0.5, sourceX + 0.5, sourceY + 0.5);
    ring->SetFillStyle(0); ring->SetLineColor(kRed); ring->SetLineWidth(3); ring->SetBit(kCanDelete); ring->Draw();
  }

  void DrawPixelNumber(int x, int y, const char* text, Color_t colour)
  {
    TLatex* label = new TLatex(x, y, text);
    label->SetTextAlign(22); label->SetTextSize(0.026); label->SetTextColor(colour); label->SetBit(kCanDelete); label->Draw();
  }

  void SetCameraAxes(TH2D& h)
  {
    h.GetXaxis()->SetTitle("Pixel Bin along x axis of Camera");
    h.GetYaxis()->SetTitle(CameraYAxisTitle());
    h.GetXaxis()->SetTitleSize(0.04); h.GetYaxis()->SetTitleSize(0.04);
    h.GetXaxis()->SetLabelSize(0.035); h.GetYaxis()->SetLabelSize(0.035); h.GetZaxis()->SetLabelSize(0.035);
    h.GetXaxis()->SetTitleOffset(1.0); h.GetYaxis()->SetTitleOffset(1.25);
  }

  // Signal axis of a trace panel. The traces are drawn as trace - baseline, so a pulse goes down, but the signal in PE is
  // baseline - trace: 0 at the baseline, growing downwards, negative only where the trace swings above the baseline. The
  // frame's own y labels are hidden and this axis, running top to bottom, carries the signal values instead
  // (ROOT tutorial reverseaxis.C). Call after the frame is drawn; the pad deletes the axis when it is cleared.
  void DrawSignalAxis(TH1F& frame, double xLeft)
  {
    const double yLow = frame.GetMinimum(), yHigh = frame.GetMaximum();
    TGaxis* axis = new TGaxis(xLeft, yHigh, xLeft, yLow, -yHigh, -yLow, 510, "+");
    axis->SetLabelFont(frame.GetYaxis()->GetLabelFont()); axis->SetLabelSize(frame.GetYaxis()->GetLabelSize());
    axis->SetLabelOffset(0.015); axis->SetTickLength(0.03);
    axis->SetBit(kCanDelete); axis->Draw();
  }
  void HideFrameYLabels(TH1F& frame){ frame.GetYaxis()->SetLabelOffset(999); frame.GetYaxis()->SetTickLength(0); }
}

void crosstalkimagepng(const char* indexfile = "images_final/index.txt", const char* outdir = "images_final_png",
                       const char* gif = "crosstalk_images.gif", int nrandom = 100, int seed = 1,
                       const char* listfile = "selected_images.txt", int W0 = 230, int W1 = 250, int delay = 40,
                       const char* archive = rawpath::kArchive, const char* linoutdir = "images_final_png_linear")
{
  gStyle->SetOptStat(0);
  gSystem->mkdir(outdir, kTRUE);
  const bool drawLinear = linoutdir && linoutdir[0];
  if(drawLinear) gSystem->mkdir(linoutdir, kTRUE);

  // ---- the images to draw ----
  std::vector<Image> images;
  { std::ifstream in(indexfile); std::string l;
    while(std::getline(in, l)){
      if(l.empty() || l[0] == '#') continue;
      std::istringstream is(l); Image e; int nother; std::string src;
      if(!(is >> e.num >> e.file >> e.tree >> e.ev >> e.ch >> e.b >> e.amp >> e.imin >> nother)) continue;
      if(is >> src) e.night = rawpath::nightOf(src.c_str());
      images.push_back(e);
    } }
  printf("%zu images in %s\n", images.size(), indexfile);
  if(images.empty()) return;

  // ---- the GIF's random subset (reproducible) ----
  std::set<int> inGif;
  if(nrandom > 0 && nrandom < (int)images.size()){
    std::vector<int> order(images.size()); for(size_t k = 0; k < order.size(); k++) order[k] = k;
    TRandom3 rnd(seed);
    for(int k = order.size()-1; k > 0; k--){ int j = rnd.Integer(k+1); std::swap(order[k], order[j]); }
    for(int k = 0; k < nrandom; k++) inGif.insert(images[order[k]].num);
  } else for(auto& e : images) inGif.insert(e.num);
  if(gif && gif[0]){
    FILE* lf = fopen(TString::Format("%s.list", gif), "w");
    fprintf(lf, "# images in %s (seed %d)\n", gif, seed);
    for(int v : inGif) fprintf(lf, "%04d\n", v);
    fclose(lf);
  }

  // Grouped by file so each one is opened once
  std::vector<int> idx(images.size()); for(size_t k = 0; k < idx.size(); k++) idx[k] = k;
  std::sort(idx.begin(), idx.end(), [&](int a, int b){
    if(images[a].file != images[b].file) return images[a].file < images[b].file;
    return images[a].ev < images[b].ev; });

  TCanvas c("c", "crosstalk image", 1800, 700);
  TPad header("header", "", 0, 0.93, 1, 1);
  TPad padCamera("padCamera", "", 0, 0, 0.31, 0.93);
  TPad padTime("padTime", "", 0.31, 0, 0.62, 0.93);
  TPad padFull("padFull", "", 0.62, 0.465, 1, 0.93);
  TPad padZoom("padZoom", "", 0.62, 0, 1, 0.465);
  header.Draw(); padCamera.Draw(); padTime.Draw(); padFull.Draw(); padZoom.Draw();

  std::map<int,std::string> rowOfImage;         // written at the end, in image order
  int done = 0, nGif = 0, missing = 0, heightMismatch = 0;
  std::string openFile; TFile* f = nullptr; TTree* t = nullptr; IEvent* ev = nullptr;

  for(size_t k = 0; k < idx.size(); k++){
    Image& e = images[idx[k]];
    const TString path = rawpath::resolve(e.file.c_str(), e.night, archive);
    if(e.file != openFile){
      if(ev){ delete ev; ev = nullptr; }
      if(f){ f->Close(); delete f; f = nullptr; }
      t = nullptr; openFile = "";
      f = TFile::Open(path); if(!f || f->IsZombie()){ missing++; f = nullptr; continue; }
      t = (TTree*)f->Get(e.tree.c_str()); if(!t){ missing++; f->Close(); delete f; f = nullptr; continue; }
      ev = new IEvent(); t->SetBranchAddress("Events", &ev);
      openFile = e.file;
    }
    if(!t) continue;
    t->GetEntry(e.ev);

    // ---- every pixel at its own peak ----
    std::vector<std::vector<Int_t>> traces(kPixels);
    std::vector<PixelPeak> pixels(kPixels);
    for(int ch = 0; ch < kPixels; ch++){ traces[ch] = ev->GetSignalValue(ch); pixels[ch] = MeasurePixel(traces[ch], W0, W1); }
    const PixelPeak& source = pixels[e.ch];
    if(source.height != e.amp || source.bin != e.imin) heightMismatch++;

    TH2D hCamera(TString::Format("hCamera%d", e.num), "", 16, -0.5, 15.5, 16, -0.5, 15.5);
    TH2D hCameraLinear(TString::Format("hCameraLinear%d", e.num), "", 16, -0.5, 15.5, 16, -0.5, 15.5);
    TH2D hTime(TString::Format("hTime%d", e.num), "", 16, -0.5, 15.5, 16, -0.5, 15.5);
    const int firstOfSIAB = e.ch/kPixelsPerSIAB*kPixelsPerSIAB;
    int nLit = 0, nTimed = 0; std::vector<double> ratios;
    for(int ch = 0; ch < kPixels; ch++){
      if(!pixels[ch].usable) continue;
      int x, y; CameraBin(ch, &x, &y);
      const double pe = pixels[ch].height/kADCperPE;
      const int bins = pixels[ch].bin - source.bin;
      hCamera.SetBinContent(x + 1, y + 1, std::max(pe, kCameraMinPE*1.001));   // below the scale would paint nothing
      hCameraLinear.SetBinContent(x + 1, y + 1, std::max(pe, 0.001));
      hTime.SetBinContent(x + 1, y + 1, std::min(std::max(bins, -kTimeRangeBins), kTimeRangeBins));
      if(ch/kPixelsPerSIAB == e.ch/kPixelsPerSIAB && ch != e.ch){
        ratios.push_back(pixels[ch].height/source.height);
        if(pe >= kLitPE){ nLit++; if(bins >= kMinDelayBins && bins <= kMaxDelayBins) nTimed++; }
      }
    }
    std::sort(ratios.begin(), ratios.end());
    const double medianRatio = ratios.empty() ? 0 : ratios[ratios.size()/2];
    int sourceX, sourceY; CameraBin(e.ch, &sourceX, &sourceY);

    // ---- header ----
    header.cd(); header.Clear();
    TLatex title; title.SetNDC(); title.SetTextSize(0.40); title.SetTextAlign(12);
    title.DrawLatex(0.01, 0.5, TString::Format("Image %04d   night %s   %s   %s entry E%ld   brightest pixel %d: %.0f PE, peak bin %d   SIAB %d: %d of 15 lit, %d in time, median %.3f of the brightest",
                                               e.num, e.night.Data(), e.file.c_str(), e.tree.c_str(), e.ev, e.ch, source.height/kADCperPE, source.bin,
                                               e.ch/kPixelsPerSIAB, nLit, nTimed, medianRatio));

    // ---- left: the camera at each pixel's own peak bin, log scale (linear copy drawn after the PNG is saved) ----
    TLatex panelTitle; panelTitle.SetNDC(); panelTitle.SetTextSize(0.042);
    auto drawCameraPanel = [&](TH2D& h, bool logScale) {
      padCamera.cd(); padCamera.Clear();
      gPad->SetLeftMargin(0.13); gPad->SetRightMargin(0.15); gPad->SetTopMargin(0.09); gPad->SetBottomMargin(0.11);
      gPad->SetLogz(logScale ? 1 : 0);
      SetCameraAxes(h);
      h.SetMinimum(logScale ? kCameraMinPE : 0); h.SetMaximum(logScale ? kCameraMaxPE : kCameraLinearMaxPE); h.SetContour(99);
      if(logScale) h.GetZaxis()->SetMoreLogLabels();
      h.Draw("colz");
      SetPadPalette("setCameraPalette", "gStyle->SetPalette(kBird);");
      DrawSourceMarks(sourceX, sourceY);
      for(int ch = firstOfSIAB; ch < firstOfSIAB + kPixelsPerSIAB; ch++){
        int x, y; CameraBin(ch, &x, &y);
        DrawPixelNumber(x, y, TString::Format("%.0f", pixels[ch].height/kADCperPE), kWhite);
      }
      panelTitle.DrawLatex(0.13, 0.93, logScale ? "PE at each pixel's own peak bin" : "PE at each pixel's own peak bin, linear scale");
    };
    drawCameraPanel(hCamera, true);

    // ---- middle: own peak bin relative to the brightest pixel ----
    padTime.cd(); padTime.Clear();
    gPad->SetLeftMargin(0.13); gPad->SetRightMargin(0.15); gPad->SetTopMargin(0.09); gPad->SetBottomMargin(0.11);
    SetCameraAxes(hTime);
    const int timeLevels = 2*kTimeRangeBins + 1;
    hTime.SetMinimum(-kTimeRangeBins - 0.5); hTime.SetMaximum(kTimeRangeBins + 0.5); hTime.SetContour(timeLevels);
    hTime.Draw("colz");
    SetPadPalette("setTimePalette", GreenToPurpleCommand(timeLevels));
    DrawSourceMarks(sourceX, sourceY);
    for(int ch = firstOfSIAB; ch < firstOfSIAB + kPixelsPerSIAB; ch++){
      int x, y; CameraBin(ch, &x, &y);
      DrawPixelNumber(x, y, TString::Format("%+d", pixels[ch].bin - source.bin), kBlack);
    }
    panelTitle.DrawLatex(0.13, 0.93, "Own peak bin relative to the brightest pixel");

    // ---- right: the traces ----
    std::vector<TGraph*> graphs; graphs.reserve(kPixels);
    double lowestPE = 0, highestPE = 0;
    for(int ch = 0; ch < kPixels; ch++){
      if(!pixels[ch].usable) continue;
      TGraph* g = new TGraph(traces[ch].size());
      for(size_t i = 0; i < traces[ch].size(); i++){
        const double pe = (traces[ch][i] - pixels[ch].baseline)/kADCperPE;
        g->SetPoint(i, i, pe);
        if(pe < lowestPE) lowestPE = pe;
        if(pe > highestPE && (int)i < kSamples - 12) highestPE = pe;   // the read-out's last samples can jump
      }
      if(ch == e.ch){ g->SetLineColor(kRed); g->SetLineWidth(2); }
      else if(ch/kPixelsPerSIAB == e.ch/kPixelsPerSIAB){ g->SetLineColor(kAzure + 2); g->SetLineWidth(1); }
      else { g->SetLineColorAlpha(kGray + 1, 0.35); g->SetLineWidth(1); }
      graphs.push_back(g);
    }
    // draw order: other pixels, then the SIAB, then the brightest
    auto drawTraces = [&]() {
      for(int pass = 0; pass < 3; pass++)
        for(TGraph* g : graphs){
          const bool red = (g->GetLineColor() == kRed), blue = (g->GetLineColor() == kAzure + 2);
          if((pass == 0 && !red && !blue) || (pass == 1 && blue) || (pass == 2 && red)) g->Draw("l same");
        }
    };

    padFull.cd(); padFull.Clear();
    gPad->SetLeftMargin(0.10); gPad->SetRightMargin(0.02); gPad->SetTopMargin(0.12); gPad->SetBottomMargin(0.13);
    const double fullPad = 0.05*(highestPE - lowestPE);
    TH1F frameFull(TString::Format("frameFull%d", e.num), ";sample (10 ns);signal (PE)", 1, 0, kSamples);
    frameFull.SetMinimum(lowestPE - fullPad); frameFull.SetMaximum(highestPE + fullPad);
    frameFull.GetXaxis()->SetTitleSize(0.055); frameFull.GetYaxis()->SetTitleSize(0.055);
    frameFull.GetXaxis()->SetLabelSize(0.05); frameFull.GetYaxis()->SetLabelSize(0.05);
    frameFull.GetYaxis()->SetTitleOffset(0.9); frameFull.GetXaxis()->SetTitleOffset(1.0);
    HideFrameYLabels(frameFull);
    frameFull.Draw("AXIS");
    TBox windowFull(W0, lowestPE - fullPad, W1, highestPE + fullPad); windowFull.SetFillColorAlpha(kOrange, 0.18); windowFull.SetLineColor(0); windowFull.Draw();
    drawTraces();
    frameFull.Draw("AXIS same");
    DrawSignalAxis(frameFull, 0);
    TLatex key; key.SetNDC(); key.SetTextSize(0.06);
    key.SetTextColor(kBlack);      key.DrawLatex(0.08, 0.91, "Whole read-out:");
    key.SetTextColor(kRed);        key.DrawLatex(0.29, 0.91, "brightest");
    key.SetTextColor(kAzure + 2);  key.DrawLatex(0.42, 0.91, "15 others in its SIAB");
    key.SetTextColor(kGray + 2);   key.DrawLatex(0.68, 0.91, "other pixels");
    key.SetTextColor(kOrange + 7); key.DrawLatex(0.84, 0.91, "window");

    padZoom.cd(); padZoom.Clear();
    gPad->SetLeftMargin(0.10); gPad->SetRightMargin(0.02); gPad->SetTopMargin(0.12); gPad->SetBottomMargin(0.13);
    TH1F frameZoom(TString::Format("frameZoom%d", e.num), ";sample (10 ns);signal (PE)", 1, kZoomFirstSample, kZoomLastSample);
    frameZoom.SetMinimum(kZoomMinPE); frameZoom.SetMaximum(kZoomMaxPE);
    frameZoom.GetXaxis()->SetTitleSize(0.055); frameZoom.GetYaxis()->SetTitleSize(0.055);
    frameZoom.GetXaxis()->SetLabelSize(0.05); frameZoom.GetYaxis()->SetLabelSize(0.05);
    frameZoom.GetYaxis()->SetTitleOffset(0.9); frameZoom.GetXaxis()->SetTitleOffset(1.0);
    HideFrameYLabels(frameZoom);
    frameZoom.Draw("AXIS");
    TBox windowZoom(W0, kZoomMinPE, W1, kZoomMaxPE); windowZoom.SetFillColorAlpha(kOrange, 0.18); windowZoom.SetLineColor(0); windowZoom.Draw();
    for(TGraph* g : graphs) g->SetBit(TGraph::kClipFrame);
    drawTraces();
    TLine sourcePeakLine(source.bin, kZoomMinPE, source.bin, kZoomMaxPE);    // the brightest pixel's own peak bin
    sourcePeakLine.SetLineColor(kRed); sourcePeakLine.SetLineStyle(7); sourcePeakLine.SetLineWidth(2); sourcePeakLine.Draw();
    frameZoom.Draw("AXIS same");
    DrawSignalAxis(frameZoom, kZoomFirstSample);
    TLatex zoomTitle; zoomTitle.SetNDC(); zoomTitle.SetTextSize(0.06); zoomTitle.DrawLatex(0.08, 0.91, "Zoom on the pulse");
    zoomTitle.SetTextColor(kRed); zoomTitle.DrawLatex(0.36, 0.91, TString::Format("dashed: brightest pixel's peak, bin %d", source.bin));

    c.cd(); c.Modified(); c.Update();
    const TString pngName = TString::Format("event_%04d.png", e.num);
    c.SaveAs(TString::Format("%s/%s", outdir, pngName.Data()));
    const bool isInGif = inGif.count(e.num) > 0;
    if(gif && gif[0] && isInGif){ c.Print(TString::Format("%s+%d", gif, delay)); nGif++; }
    if(drawLinear){
      drawCameraPanel(hCameraLinear, false);
      c.cd(); c.Modified(); c.Update();
      c.SaveAs(TString::Format("%s/%s", linoutdir, pngName.Data()));
    }
    for(TGraph* g : graphs) delete g;
    done++;

    rowOfImage[e.num] = Form("%04d %s %s %s %ld %d %.1f %.1f %d %d %d %d %.3f %s %d", e.num, e.night.Data(), path.Data(), e.tree.c_str(), e.ev, e.ch,
                             source.height, source.height/kADCperPE, source.bin, e.ch/kPixelsPerSIAB, nLit, nTimed, medianRatio, pngName.Data(), isInGif ? 1 : 0);
    if(kPrintEveryImage)
      printf("image %04d %s E%ld pixel %d: %.1f PE, peak bin %d, SIAB %d lit %d of 15, in time %d, median ratio %.3f%s\n", e.num, e.file.c_str(), e.ev, e.ch,
             source.height/kADCperPE, source.bin, e.ch/kPixelsPerSIAB, nLit, nTimed, medianRatio, isInGif ? ", in GIF" : "");
  }
  if(ev) delete ev;
  if(f){ f->Close(); delete f; }
  if(gif && gif[0] && nGif) c.Print(TString::Format("%s++", gif));

  // ---- the list of files and event numbers ----
  FILE* out = fopen(listfile, "w");
  fprintf(out, "# The chosen crosstalk images. event = entry of the tree named on the row, the E# of the cleaning and the event gif tools.\n");
  fprintf(out, "# PE = ADC/24.1. source = the brightest pixel. lit = other SIAB pixels >= %g PE; in_time = lit and peaking +%d..+%d bins after the source.\n", kLitPE, kMinDelayBins, kMaxDelayBins);
  fprintf(out, "# image night merged_file tree event source_pixel source_ADC source_PE source_peak_bin siab lit in_time median_ratio png in_gif\n");
  for(auto& kv : rowOfImage) fprintf(out, "%s\n", kv.second.c_str());
  fclose(out);

  printf("%d images drawn into %s, %d of them in %s; list %s\n", done, outdir, nGif, gif, listfile);
  printf("source pixel disagrees with the index: %d, images not readable: %d\n", heightMismatch, missing);
}
